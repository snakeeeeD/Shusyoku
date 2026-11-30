#include "CardEffect.h"
#include "BattleScene.h"
#include "CardTooltip.h"
#include "TextureLoader.h"
#include "EffectManager.h"
#include "RelicManager.h"
#include "CardExecutor.h"
#include "TerrainDataBase.h"
#include "MaterialDataBase.h"
#include "HighlightPalette.h"
#include "FloatingText.h"
#include "BuffPopup.h"
#include "PileFx.h"
#include "ScreenShake.h"
#include "HitStop.h"
#include "TurnBanner.h"
#include "DamageFeedback.h"
#include "RangeShape.h"
#include "UiNotice.h"
#include "Cursor.h"
#include "Se.h"
#include "Audio.h"
#include "Hint.h"
#include "Telemetry.h"
#include "EnemyIntentVisual.h"
#include "Faith.h"

#include <algorithm>
#include <random>
#include <cstdio>
#include <queue>
#include <map>
#include <set>

#ifdef _DEBUG
#include "External/imgui/imgui.h"
#endif

// 盤面の空気とバフの演出（バフが付いた時・足元の信仰）

// バフ・デバフが付いた／増えた時の演出。増やす時は1行。ここに無いもの（表示用など）は何も出さない
//   fx     ＝体の所の演出（プレイヤーも敵も。nullptr なら無し）
//   screen ＝画面のふちのオーラ（プレイヤーだけ。バフは左右から立ちのぼる・デバフは上からアーチ状に落ちる）
//   popup  ＝頭の上にアイコンを出すか（聖地のように、歩くたびに付いたり消えたりするものは false）
static const struct { BuffType type; const char* fx; const char* screen; bool popup = true; } BUFF_GAIN_FX[] = {
    // 攻撃が上がる（ふち：赤）
    { BuffType::AttackUp, "buff_attack", "aura_buff_attack" },     { BuffType::AttackUpTurn, "buff_attack", "aura_buff_attack" },
    { BuffType::AttackGrowth, "buff_attack", "aura_buff_attack" }, { BuffType::Frenzy, "buff_attack", "aura_buff_attack" },
    { BuffType::LastStand, "buff_attack", "aura_buff_attack" },    { BuffType::DeepStand, "buff_attack", "aura_buff_attack" },
    { BuffType::KnifePower, "buff_attack", "aura_buff_attack" },   { BuffType::HolyGround, "buff_attack", nullptr, false },
    { BuffType::Charge, "buff_attack", "aura_buff_attack" },       { BuffType::TrapPower, "buff_attack", "aura_buff_attack" },
    { BuffType::Berserker, "buff_attack", "aura_buff_attack" },
    // 守りが上がる（ふち：青）
    { BuffType::DefenseUp, "buff_defense", "aura_buff_defense" },  { BuffType::Barricade, "buff_defense", "aura_buff_defense" },
    { BuffType::Thorns, "buff_defense", "aura_buff_defense" },     { BuffType::Momentum, "buff_defense", "aura_buff_defense" },
    { BuffType::Riposte, "buff_defense", "aura_buff_defense" },    { BuffType::CardBlock, "buff_defense", "aura_buff_defense" },
    { BuffType::Sanctuary, "buff_defense", "aura_buff_defense" },  { BuffType::GuardianVow, "buff_defense", "aura_buff_defense" },
    { BuffType::Invincible, "buff_defense", "aura_buff_defense" }, { BuffType::HalfCarry, "buff_defense", "aura_buff_defense" },
    { BuffType::StandFirm, "buff_defense", "aura_buff_defense" },  { BuffType::BurnGuard, "buff_defense", "aura_buff_defense" },
    // そのほかの強化（ふち：金）
    { BuffType::RangeUp, "buff_up", "aura_buff_up" },      { BuffType::MoveUp, "buff_up", "aura_buff_up" },
    { BuffType::HitAndRun, "buff_up", "aura_buff_up" },    { BuffType::Reposition, "buff_up", "aura_buff_up" },
    { BuffType::NoxiousFumes, "buff_up", "aura_buff_up" }, { BuffType::ToxicRhythm, "buff_up", "aura_buff_up" },
    { BuffType::KnifeThrow, "buff_up", "aura_buff_up" },   { BuffType::KnifeGen, "buff_up", "aura_buff_up" },
    { BuffType::EmberTrail, "buff_up", "aura_buff_up" },   { BuffType::DrawPerTurn, "buff_up", "aura_buff_up" },
    { BuffType::Cathedral, "buff_up", "aura_buff_up" },    { BuffType::BloodThirst, "buff_up", "aura_buff_up" },
    { BuffType::BloodFlash, "buff_up", "aura_buff_up" },   { BuffType::BurnStrike, "buff_up", "aura_buff_up" },
    // デバフ（体の所の演出は、付けた側のカード・攻撃が出しているので無し）
    { BuffType::Weak, nullptr, "aura_debuff_weak" },       { BuffType::AttackDown, nullptr, "aura_debuff_weak" },
    { BuffType::Vulnerable, nullptr, "aura_debuff_vuln" }, { BuffType::Frail, nullptr, "aura_debuff_vuln" },
    { BuffType::DefenseDown, nullptr, "aura_debuff_vuln" },
    { BuffType::Root, nullptr, "aura_debuff_bind" },       { BuffType::Slow, nullptr, "aura_debuff_bind" },
    { BuffType::Poison, nullptr, "aura_debuff_poison" },   { BuffType::Burn, nullptr, "aura_debuff_burn" },
};

// 付いた／増えた時の音：毒は毒の音、ほかはバフかデバフかで分ける（同じ音が同じ瞬間に重なっても Se::Play が1回に間引く）
static const char* BuffGainSe(BuffType t)
{
    if (t == BuffType::Poison) return Se::Poison;
    return IsDebuff(t) ? Se::Debuff : Se::Buff;
}

// 毎フレーム、前のフレームのバフの値と比べて、付いた／増えたものにエフェクト（どこで付いても拾える）
void BattleScene::UpdateBuffGainFx()
{
    std::unordered_map<const void*, std::map<int, BuffSnap>> next;
    // y＝体の真ん中（体の所の演出）、headY＝頭の上（アイコンと文字）、feetY〜halfW＝線の範囲。画面のふちはプレイヤーだけ
    auto check = [&](const void* key, const BuffManager& bm, float x, float y, float z, float headY, float feetY, float halfW, bool isPlayer) {
        std::map<int, BuffSnap> cur;
        for (auto& b : bm.GetBuffs())
        {
            BuffSnap& s = cur[(int)b.type];
            s.value += (b.value > 0) ? b.value : 1;           // 値の無いバフも「付いた」で拾う
            if (!b.isPermanent()) s.turns += b.duration;      // 重ねがけで残りターンだけ延びた時も拾う
        }
        auto get = [](const std::map<int, BuffSnap>& m, BuffType t) { auto f = m.find((int)t); return f == m.end() ? BuffSnap{} : f->second; };
        auto it = m_buffSnap.find(key);
        if (it != m_buffSnap.end())   // 初めて見た時（戦闘開始・召喚直後）は出さない
        {
            std::vector<const char*> played;   // 同じフレームに同じ演出は1回
            auto playOnce = [&](const char* id, float px, float py, float pz) {
                if (!id || std::find(played.begin(), played.end(), id) != played.end()) return;
                EffectManager::Play(id, px, py, pz);
                played.push_back(id);
            };
            for (auto& e : BUFF_GAIN_FX)
            {
                BuffSnap now = get(cur, e.type), before = get(it->second, e.type);
                bool more = now.value > before.value;         // 値が増えた（毒・攻撃UPなど）
                bool longer = now.turns > before.turns;       // 残りターンが延びた（脱力・弱体の重ねがけなど）
                if (!more && !longer) continue;
                playOnce(e.fx, x, y, z);
                if (isPlayer) playOnce(e.screen, 0.0f, 0.0f, 0.0f);   // 画面の演出なので、場所は使わない
                if (e.popup)   // 頭の上にアイコンと文字（値のあるものは増えた数、残りターンで数えるものはターン数も）、体のまわりに縦の線
                {
                    std::wstring text = BuffInfo::Get(e.type).name;
                    if (BuffInfo::IsDurationBased(e.type)) { if (longer) text += L" " + std::to_wstring(now.turns - before.turns) + L"ターン"; }
                    else if (more && bm.GetBuffValue(e.type) > 0 && !BuffInfo::HidesValue(e.type)) text += L" +" + std::to_wstring(now.value - before.value);
                    BuffPopupManager::Spawn(e.type, text, x, feetY, headY, z, halfW);
                    Se::Play(BuffGainSe(e.type));   // 付いた音（歩くたびに付いたり消えたりする聖地などは、アイコンと同じく鳴らさない）
                }
            }
        }
        next[key] = std::move(cur);
    };
    check(m_player, m_player->GetBuffManager(), m_player->worldX, m_player->worldY + 0.5f, m_player->worldZ,
        m_player->worldY + m_player->height + 0.15f, m_player->worldY, m_player->width * 0.5f, true);
    for (auto e : m_enemies)
        if (e && e->GetHp() > 0)
            check(e, e->GetBuffManager(), e->worldX, e->worldY + e->height * 0.5f, e->worldZ,
                e->worldY + e->height + 0.15f, e->worldY, e->width * 0.5f, false);
    m_buffSnap.swap(next);   // いなくなった敵の分は自然に消える
}

// 立っているマスの信仰を、プレイヤーのバフとして反映する（毎フレーム）
// バフにしておくと、攻撃の加算がカードの数値表示（強化で緑）とバフ一覧にそのまま出る
void BattleScene::SyncFaithBuffs()
{
    if (!m_player) return;
    m_player->SetExhaustCount(m_deck.GetExhaustPileCount());   // 灰燼撃のダメージ（表示と実際）
    auto& bm = m_player->GetBuffManager();
    bm.RemoveBuff(BuffType::HolyGround);
    bm.RemoveBuff(BuffType::Sanctuary);

    int f = Faith::At(m_gridMap, m_playerCol, m_playerRow);
    m_player->SetFeetFaith(f);
    auto add = [&](BuffType t, int v) {
        Buff b; b.type = t; b.value = v; b.duration = -1;   // 永続（離れたら外す）
        b.name = BuffInfo::Get(t).name; b.description = L"";
        bm.AddBuff(b);
        };
    if (Faith::AttackBonus(f) > 0) add(BuffType::HolyGround, Faith::AttackBonus(f));
    if (Faith::IsSanctuary(f))     add(BuffType::Sanctuary, 1);

    bm.RemoveBuff(BuffType::Mire);                                  // 沼は上にいる間だけ
    const auto& tile = m_gridMap->GetCell(m_playerCol, m_playerRow).tileEffect;
    const TerrainDef* def = tile.active ? TerrainDataBase::Get(tile.id) : nullptr;
    if (def && def->effect == "WhileOn" && !RelicManager::HasKind("floorImmune"))
        add(StringToBuffType(def->buffType), tile.value);
}

// 前の戦闘の文字・数字・山札の光・お知らせ・演出・画面の揺れを消す
void BattleScene::ClearBattleEffects()
{
    FloatingTextManager::Clear();
    BuffPopupManager::Clear();
    PileFx::Clear();
    UiNotice::Clear();
    EffectManager::Clear();
    ScreenShake::Clear();   // 前の戦闘の揺れを持ち越さない
}

// 背景の飾り（盤面の外側・後方と左右だけに少数。手前には置かずグリッドに被らせない）
void BattleScene::PlaceDecos()
{
    m_decos.clear();
    unsigned s = 20240820u;
    auto rnd = [&s]() { s = s * 1103515245u + 12345u; return (int)((s >> 16) & 0x7fff); };
    float gw = m_gridMap->GetCols() * 1.1f * 0.5f;   // 盤面半幅 ~6.6
    float gh = m_gridMap->GetRows() * 1.1f * 0.5f;   // 盤面半奥 ~3.85
    int placed = 0;
    for (int i = 0; i < 200 && placed < 14; i++)     // 最大14個まで（新しい絵は細かく目立つので控えめに）
    {
        float ang = ((rnd() % 1000) / 1000.0f) * 6.2832f;
        float m = 2.0f + ((rnd() % 1000) / 1000.0f) * 4.0f;   // フチから 2..6 外側
        float x = cosf(ang) * (gw + m);
        float z = sinf(ang) * (gh + m);
        if (z > gh - 0.5f) continue;                 // ★手前(カメラ側)には置かない＝グリッドに被らない
        Deco d; d.x = x; d.z = z;
        int r = rnd() % 100;
        d.type = (r < 45) ? 0 : (r < 75) ? 1 : 2;
        d.scale = 0.8f + (rnd() % 100) / 100.0f * 0.6f;
        m_decos.push_back(d); placed++;
    }
    // 描く順：奥（z が小さい＝画面の上）から手前へ。足元が画面の下にある物ほど後に描いて、手前に見せる
    std::sort(m_decos.begin(), m_decos.end(), [](const Deco& a, const Deco& b) { return a.z < b.z; });
}

// 呪い・目隠しが手札にある間は、敵の予告を隠す（配っている途中は、山札・捨て札に目隠しがあれば伏せておく）
void BattleScene::UpdateIntentVisibility()
{
        auto isBlind = [](const std::string& id) { const CardData* d = CardDataBase::Get(id); return d && d->hideIntent; };
    bool blind = false;
    for (auto* c : m_hand.GetCards())
        if (isBlind(c->GetId())) { blind = true; break; }
    // 配っている途中（ターン開始〜配り終わり）は、目隠しを引く可能性があれば伏せておく
    // （敵の次の行動はターン開始時に決まるので、引く前の一瞬に新しい予告が見えてしまうのを防ぐ）
    if (!blind && (m_drawSeqRemaining > 0 || m_reshuffleFxTimer > 0.0f))
    {
        for (auto& id : m_deck.GetDrawPile())    if (isBlind(id)) { blind = true; break; }
        if (!blind)
            for (auto& id : m_deck.GetDiscardPile()) if (isBlind(id)) { blind = true; break; }
    }
    EnemyIntentVisual::SetHidden(blind);
}

// 盤面の空気：信仰のマスの光の粒と、背景テーマの粒（ドラゴンのステージの火の粉など）
void BattleScene::SpawnAmbientParticles(float deltaTime)
{
    // 信仰のマスから、ときどき光の粒が昇る（信仰が多いほど多い。見た目は effects.json の faith_mote）
    for (int r = 0; r < m_gridMap->GetRows(); r++)
        for (int c = 0; c < m_gridMap->GetCols(); c++)
        {
            int f = m_gridMap->GetCell(c, r).faith;
            if (f <= 0) continue;
            float chance = deltaTime * (0.4f + 0.12f * f);            // 1秒あたり 信仰1→約0.5回、10→約1.6回
            if ((float)rand() / RAND_MAX >= chance) continue;
            float ox = ((float)rand() / RAND_MAX - 0.5f) * 0.8f;      // マスの中のどこか
            float oz = ((float)rand() / RAND_MAX - 0.5f) * 0.8f;
            EffectManager::Play("faith_mote",
                (c - m_gridMap->GetCols() / 2.0f) * 1.1f + ox, 0.05f,
                (r - m_gridMap->GetRows() / 2.0f) * 1.1f + oz);
        }
    // 背景テーマの空気に舞う粒（ドラゴンのステージの火の粉など）。盤面より少し広い範囲の地面から、1秒に ambientRate 個くらい
    {
        const BattleTheme th = CurrentTheme();
        if (th.ambientFx && (float)rand() / RAND_MAX < deltaTime * th.ambientRate)
        {
            float hx = m_gridMap->GetCols() * 1.1f * 0.5f + 1.5f, hz = m_gridMap->GetRows() * 1.1f * 0.5f + 1.0f;
            float x = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * hx;
            float z = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * hz;
            EffectManager::Play(th.ambientFx, x, 0.05f, z);
        }
    }
}

// 演出の更新（お知らせ・画面の揺れ・ターンのバナー・エフェクト・引き寄せの線・床の演出・床の落下）
void BattleScene::UpdatePresentation(float deltaTime)
{
    UiNotice::Update(deltaTime);
    if (UiNotice::ConsumeTriggered())
        m_battleUI->StartOverflowDiscardEffect();
    ScreenShake::Update(deltaTime);
    TurnBanner::Update(deltaTime);
    EffectManager::Update(deltaTime);
    UpdatePullTether();   // 引き寄せの「つなぐ物」をプレイヤーに付いていかせる
    UpdateFloorStepFx();  // 敵の床を踏んだら、足が着いた瞬間に床の演出
    m_tileDrop.Update(deltaTime, m_gridMap);   // 床・罠が新しく置かれたら、上から落とす
}
