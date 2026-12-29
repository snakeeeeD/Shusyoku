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

// 時間を置いて1つずつ進める処理（連撃の追撃・敵の多段・罠の連鎖など）

// カードを使った後の順番待ちを始める（カードを使う経路が2つあるので共通に）
void BattleScene::StartCardSequences(const CardExecutor::ExecuteResult& r)
{
    if (r.startChainDetonate)
        m_chain.Start({ ChainWave{ { { r.chainCol, r.chainRow } }, r.chainFull } });
    if (r.startSeqDetonate)
    {
        std::vector<TrapFire> fires;
        for (auto& [c, rr] : r.seqDetonateCells) fires.push_back({ c, rr, r.seqFull });
        m_detonate.Start(std::move(fires));   // すぐ1個目
    }
    if (r.cardUsed && r.multiHitRemain > 0)
    {
        std::vector<PlayerHit> hits(r.multiHitRemain,
            PlayerHit{ r.multiHitTargets, r.multiHitDamage, r.multiHitOnHit, r.multiHitOnHit2 });
        const bool windup = r.multiHitFirstDelay > 0.0f;   // 隕石など：1発目から順番待ち。落ちてから当たる
        if (windup) hits.front().first = true;
        m_playerHits.Start(std::move(hits), windup ? r.multiHitFirstDelay : MULTI_HIT_INTERVAL);
    }
}

// 自分の連撃の追撃1発
float BattleScene::StepPlayerHit(PlayerHit& h)
{
    bool anyAlive = false;
    for (auto t : h.targets)
    {
        bool alive = false;
        for (auto e : m_enemies) if (e == t && e->GetHp() > 0) alive = true;   // もう消えた敵には触らない
        if (!alive) continue;
        t->ReuseHitPart(); t->TakeDamage(h.damage); t->StartJump(0.5f, 0.2f); anyAlive = true;
        if (h.first) CardExecutor::ReflectThorns(t, m_player);   // 遅れて当たる1発目は、その場で当てた時と同じくトゲが返る
        CardEffect::ApplyOnHitEffect(h.onHit, t->GetBuffManager());    // 命中時の効果もヒットごとに（弱体1×2回＝弱体2）
        CardEffect::ApplyOnHitEffect(h.onHit2, t->GetBuffManager());
    }
    return anyAlive ? MULTI_HIT_INTERVAL : -1.0f;   // 全員倒れたら残りは打たない
}

// 詠唱：残りが0になった物を、置いた順に順番待ちへ（落ちてくる演出がある物は、その分の1つを先に）
bool BattleScene::StartChants(bool tick)   // tick=true：敵のターンの終わり（数を1減らす）。false：置いた時（0のものだけ）
{
    std::vector<ChantStep> steps;
    for (auto& ch : m_chants)
    {
        if (tick) --ch.turns;
        if (ch.turns > 0) continue;
        if (m_chantFires.Any([&](const ChantStep& s) { return s.id == ch.id; })) continue;   // もう順番待ちにいる
        if (!ch.data.windupVfx.empty() && ch.data.windup > 0.0f) steps.push_back({ ch.id, false });
        steps.push_back({ ch.id, true });
    }
    if (steps.empty()) return false;
    if (m_chantFires.Empty()) m_chantFires.Start(std::move(steps), 0.2f);
    else for (auto& s : steps) m_chantFires.Push(s);   // 続けて使った時に、前の分を捨てない
    return true;
}

// 詠唱の1段：hit=false は落ちてくる演出だけ（windup 秒待つ）、true は着弾の演出とダメージ（発動した詠唱は消す）
float BattleScene::StepChantFire(ChantStep& st)
{
    auto it = std::find_if(m_chants.begin(), m_chants.end(), [&](const Chant& c) { return c.id == st.id; });
    if (it == m_chants.end()) return 0.0f;
    const float tx = CellWX(it->col), tz = CellWZ(it->row);
    if (!st.hit)
    {
        EffectManager::PlayFrom(it->data.windupVfx, XMFLOAT3(m_player->worldX, m_player->worldY + m_player->height * 0.5f, m_player->worldZ),
            XMFLOAT3(tx, 0.5f, tz));
        return it->data.windup;
    }
    Chant ch = *it;
    m_chants.erase(it);
    CardExecutor::PlayBlastVfx(ch.data, ch.col, ch.row, m_gridMap);
    for (auto enemy : CardExecutor::EnemiesInBlast(ch.data, ch.col, ch.row, m_enemies, true))
    {
        bool alive = enemy->GetHp() > 0;
        CardExecutor::ApplyBlastHit(ch.data, ch.damage, enemy, m_player, m_gridMap);
        if (alive && enemy->GetHp() <= 0)   // 余韻：詠唱で倒したら結晶
            if (int h = m_player->GetBuffManager().GetBuffValue(BuffType::ChantHarvest); h > 0)
            {
                m_player->GetBuffManager().AddBuff({ BuffType::Crystal, h, -1 });
                BuffPopupManager::Fired(*m_player, BuffType::ChantHarvest);
            }
    }
    if (int cd = m_player->GetBuffManager().GetBuffValue(BuffType::ChantDraw); cd > 0)   // 詠唱の連鎖：発動するたび引く
    {
        CardEffectData e; e.hasEffect = true; e.type = CardEffectType::Draw; e.value = cd;
        ApplyDiscardEffect(e);
        BuffPopupManager::Fired(*m_player, BuffType::ChantDraw);
    }
    return 0.35f;
}

// 敵の多段攻撃の1発
float BattleScene::StepEnemyHit(EnemyHit& h)
{
    int hpBefore = m_player->GetHp(), blockBefore = m_player->GetBlock();
    XMFLOAT3 from = h.enemy ? XMFLOAT3(h.enemy->worldX, 0.0f, h.enemy->worldZ) : XMFLOAT3(m_player->worldX, 0.0f, m_player->worldZ + 1.0f);
    m_player->TakeDamage(h.damage, DamageFeel::Hit, &from);   // 1発（数字はTakeDamage内で出る）。盾は攻撃してきた敵の方へ
    if (!h.vfx.empty()) PlayEnemyHitFx(h.vfx);
    bool fullyBlocked = (m_player->GetHp() == hpBefore);
    int blocked = blockBefore - m_player->GetBlock();   // ブロックで防いだ量
    if (h.enemy && h.enemy->GetHp() > 0)
    {
        ApplyCounterDamage(h.enemy, blocked);   // トゲ・受け返し（単発と同じ）
    }
    // 最後の1発の後に状態異常（単発と同じく、完全に防いだら付かない。ブロックは前の発から減るので＝1発でも通ったら付く）
    if (h.last && h.enemy)
    {
        if (!fullyBlocked)
            for (auto& b : h.enemy->PendingPlayerBuffs())
                m_player->GetBuffManager().AddBuff(b);
        h.enemy->PendingPlayerBuffs().clear();
    }
    return MULTI_HIT_INTERVAL;
}

// 大蛇のとぐろ：通ったマスの罠を1つ
float BattleScene::StepCoilTrap(CoilTrap& t)
{
    auto& cell = m_gridMap->GetCell(t.c, t.r);
    if (cell.tileEffect.active && t.enemy->GetHp() > 0)
        CardExecutor::TriggerTrap(cell, t.enemy, t.c, t.r, m_gridMap, m_enemies);
    return 0.15f;
}

// レリック：戦闘開始時に全敵へ毒（1回だけ）
float BattleScene::StepStartPoison(int& amount)
{
    RelicManager::NotifyKind("startPoison");
    for (auto enemy : m_enemies)
    {
        if (enemy->GetHp() <= 0) continue;
        Buff b; b.type = BuffType::Poison;
        b.value = amount + RelicManager::SumValue("poisonAdd");
        b.duration = b.value;
        b.name = BuffInfo::Get(BuffType::Poison).name; b.description = L"";
        enemy->GetBuffManager().AddBuff(b);
        float wx = (enemy->gridCol - m_gridMap->GetCols() / 2.0f) * 1.1f;
        float wz = (enemy->gridRow - m_gridMap->GetRows() / 2.0f) * 1.1f;
        EffectManager::Play("poison_apply", wx, 0.5f, wz);
    }
    return -1.0f;
}

// 連鎖起爆：今の波を起爆し、隣の罠を次の波に
float BattleScene::StepChainWave(ChainWave& w)
{
    ChainWave next{ {}, w.full };
    for (auto& [c, r] : w.cells)
    {
        auto& cell = m_gridMap->GetCell(c, r);
        if (!cell.tileEffect.active || cell.tileEffect.enemyOwned) continue;   // 敵床は除外
        CardExecutor::DetonateTrap(cell, c, r, m_gridMap, m_enemies, w.full, false);
        for (int dr = -1; dr <= 1; dr++)
            for (int dc = -1; dc <= 1; dc++)
            {
                if (dc == 0 && dr == 0) continue;
                int nc = c + dc, nr = r + dr;
                if (nc < 0 || nc >= m_gridMap->GetCols() || nr < 0 || nr >= m_gridMap->GetRows()) continue;
                auto& ncell = m_gridMap->GetCell(nc, nr);
                if (ncell.tileEffect.active && !ncell.tileEffect.enemyOwned)   // 敵床に連鎖しない
                    next.cells.push_back({ nc, nr });
            }
    }
    if (!next.cells.empty()) m_chain.Push(next);
    ScreenShake::Add(0.3f);
    ProcessDeadEnemies();
    return 0.12f;   // 波の間隔（大きいほどゆっくり連鎖）
}

// 一斉起爆・導火線：罠を1つ
float BattleScene::StepDetonate(TrapFire& f)
{
    auto& cell = m_gridMap->GetCell(f.c, f.r);
    if (cell.tileEffect.active)
    {
        CardExecutor::DetonateTrap(cell, f.c, f.r, m_gridMap, m_enemies, f.full, false);
        ScreenShake::Add(0.2f);
        ProcessDeadEnemies();
    }
    return 0.08f;   // 1個ずつの間隔（大きいほどゆっくり）
}

// 時間を置いて1つずつ進める処理（どれも同じ形：1件処理して、返した秒数だけ待つ。中身は Step〜）
void BattleScene::UpdateSequences(float deltaTime)
{
    m_playerHits.Update(deltaTime,  [&](PlayerHit& h) { return StepPlayerHit(h); });
    m_enemyHits.Update(deltaTime,   [&](EnemyHit& h)  { return StepEnemyHit(h); });
    m_coilTraps.Update(deltaTime,   [&](CoilTrap& c)  { return StepCoilTrap(c); });
    m_startPoison.Update(deltaTime, [&](int& amount)  { return StepStartPoison(amount); });
    m_chain.Update(deltaTime,       [&](ChainWave& w) { return StepChainWave(w); });
    m_detonate.Update(deltaTime,    [&](TrapFire& f)  { return StepDetonate(f); });
    m_chantFires.Update(deltaTime,  [&](ChantStep& c) { return StepChantFire(c); });
    m_shockWaves.Update(deltaTime,  [&](ShockWave& w) { return StepShockWave(w); });
    UpdateShock();
}

// 感電で次へ伝わるダメージ：半分（最低1）。伝導があれば半分にしない
int BattleScene::ShockNext(int dmg) const
{
    return m_player->GetBuffManager().HasBuff(BuffType::Conduction) ? (std::max)(1, dmg) : (std::max)(1, dmg / 2);
}

// 感電：ダメージを受けた感電の敵から、隣へ半分（最低1）で伝わり始める
void BattleScene::UpdateShock()
{
    for (auto src : m_enemies)
    {
        int got = src ? src->TakeShockPending() : 0;
        if (got <= 0) continue;
        m_shockWaves.Push({ src->OccupiedCells(), { src }, ShockNext(got) });
    }
}

// 感電の1段：伝える敵の隣で、まだ伝わっていない敵に damage。そこからさらに半分（最低1）で次の段へ
float BattleScene::StepShockWave(ShockWave& w)
{
    ShockWave next{ {}, w.seen, ShockNext(w.damage) };
    for (auto e : m_enemies)
    {
        if (!e || e->GetHp() <= 0 || e->IsDying()) continue;
        if (std::find(w.seen.begin(), w.seen.end(), e) != w.seen.end()) continue;   // 一度伝わった敵には、もう伝わらない
        bool adj = false; std::pair<int, int> fc{};
        for (auto& c : e->OccupiedCells())
            for (auto& f : w.from)
                if (abs(c.first - f.first) + abs(c.second - f.second) == 1) { adj = true; fc = f; }
        if (!adj) continue;
        e->TakeDamageNoShock(w.damage);
        XMFLOAT3 to = e->SpritePoint(0.0f, 0.5f);
        float fx, fz; GridToWorld(fc.first, fc.second, fx, fz);
        EffectManager::PlayFrom("lightning_arc", XMFLOAT3(fx, to.y, fz), to);   // 伝えた敵のマスから跳ねる
        EffectManager::Play("shock_hit", e->worldX, e->worldY + 0.4f, e->worldZ);
        BuffPopupManager::Fired(*e, BuffType::Shock);
        next.seen.push_back(e);
        for (auto& c : e->OccupiedCells()) next.from.push_back(c);
    }
    if (!next.from.empty()) m_shockWaves.Push(next);
    ProcessDeadEnemies();
    return 0.1f;   // 1段の間隔（大きいほどゆっくり伝わる）
}
