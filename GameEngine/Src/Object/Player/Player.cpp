#include "Player.h"
#include "CardData.h"
#include "Renderer3D.h"
#include "TextureManager.h"
#include "EffectManager.h"
#include "FloatingText.h"
#include "ScreenShake.h"
#include "HitStop.h"
#include "RelicManager.h"
#include "Audio.h"
#include "BuffPopup.h"
#include "CharacterDataBase.h"
#include "PlayerDataManager.h"
#include <algorithm>

// シートは 4列 × (ANIM_FRAMES/4)行。コマの表示時間（各 ANIM_FRAMES コマ）
static const int   ANIM_FRAMES = 16;
static const int   SHEET_COLS = 4, SHEET_ROWS = ANIM_FRAMES / SHEET_COLS;
static const float ATK_DUR[ANIM_FRAMES]  = { 0.030f, 0.035f, 0.040f, 0.045f, 0.050f, 0.060f, 0.070f, 0.025f,      // 溜め長く
                                             0.020f, 0.020f, 0.025f, 0.040f, 0.060f, 0.050f, 0.045f, 0.060f };    // 振り下ろし一瞬→余韻
static const float SKL_DUR[ANIM_FRAMES]  = { 0.035f, 0.040f, 0.045f, 0.035f, 0.030f, 0.030f, 0.035f, 0.040f,
                                             0.050f, 0.060f, 0.070f, 0.060f, 0.045f, 0.040f, 0.035f, 0.050f };    // 最大の光で一拍止める
static const float HURT_DUR[ANIM_FRAMES] = { 0.025f, 0.030f, 0.035f, 0.040f, 0.040f, 0.040f, 0.035f, 0.035f,
                                             0.035f, 0.035f, 0.035f, 0.035f, 0.035f, 0.040f, 0.050f, 0.080f };    // 一瞬で反ってよろけて戻る
static const float IDLE_STEP = 0.10f;                                                                              // アイドル1コマ（ループ1.6秒）

// アニメの種類ごとの設定（Player::Anim と同じ順番。dur が nullptr ＝ループ）
struct AnimDef { const char* suffix; const float* dur; };
static const AnimDef ANIMS[] = {
    { "_idle",   nullptr  },   // Idle
    { "_attack", ATK_DUR  },   // Attack
    { "_skill",  SKL_DUR  },   // Skill
    { "_hurt",   HURT_DUR },   // Hurt
};

static int FrameAt(const float* dur, float t)
{
    for (int i = 0; i < ANIM_FRAMES; i++) { if (t < dur[i]) return i; t -= dur[i]; }
    return -1;   // 再生終了
}

static const int ATK_READY_END = 7;   // 構え＝0～6コマ（6コマ目で止める）
static const int ATK_STRIKE    = 9;   // 使った瞬間はここから（ヒットストップの間このコマが見える）

static float FrameStart(const float* dur, int f) { float t = 0.0f; for (int i = 0; i < f; i++) t += dur[i]; return t; }

void Player::StartAttack() { m_anim = Anim::Attack; m_ready = false; m_animTime = FrameStart(ATK_DUR, ATK_STRIKE); }

void Player::FaceToward(int dc, int dr)
{
    if (dc == 0 && dr == 0) return;
    if (abs(dc) >= abs(dr)) SetFacing((dc > 0) ? 1 : -1, 0);
    else                    SetFacing(0, (dr > 0) ? 1 : -1);
}

void Player::SetReady(bool on)
{
    if (on == m_ready) return;
    m_ready = on;
    if (on) { m_anim = Anim::Attack; m_animTime = 0.0f; }                                                   // 振りかぶり始め
    else if (m_anim == Anim::Attack && m_animTime < FrameStart(ATK_DUR, ATK_STRIKE)) m_anim = Anim::Idle;   // 使わずにやめた
}

Player::Player()
    : m_hp(50), m_maxHp(50)
    , m_energy(5), m_maxEnergy(5)
    , m_block(0)
{
    width = 1.15f;    // 少し大きく（頭上のアイコン・移動先の残像もこの大きさに合わせて動く）
    height = 1.15f;
    worldY = 0.0f;
    m_BillboardRotation = 0.0f;
    m_displayHp = (float)m_maxHp;

}

void Player::Update(float deltaTime)
{
    // アニメの進行（ループ以外は終わったらアイドルへ戻る）
    if (m_flowT < 1.0f) m_flowT = (std::min)(1.0f, m_flowT + deltaTime / 0.5f);   // ビッグバン：バーを流す
    m_idleTime += deltaTime;
    const AnimDef& ad = ANIMS[(int)m_anim];
    if (ad.dur)
    {
        m_animTime += deltaTime;
        if (m_ready && m_anim == Anim::Attack)                  // 構え：振りかぶった所で止めて待つ
        {
            float hold = FrameStart(ATK_DUR, ATK_READY_END) - 0.001f;
            if (m_animTime > hold) m_animTime = hold;
        }
        if (FrameAt(ad.dur, m_animTime) < 0) m_anim = Anim::Idle;
    }

    // 移動の差分から向きを更新（動いている間だけ）
    float dx = worldX - m_prevX, dz = worldZ - m_prevZ;
    if ((fabsf(dx) > 0.0015f || fabsf(dz) > 0.0015f) && !m_feel.Dashing())   // 飛ばされ・引きずられの間は向きを変えない（敵の方を向いたまま）
    {
        if (fabsf(dx) >= fabsf(dz)) { m_faceDx = (dx > 0.0f) ? 1 : -1; m_faceDz = 0; }
        else { m_faceDx = 0; m_faceDz = (dz > 0.0f) ? 1 : -1; }
    }
    m_prevX = worldX; m_prevZ = worldZ;
}

void Player::Draw3D(Renderer3D* renderer)
{
    if (!isActive) return;
    SpriteFrame f = GetSprite();
    for (auto& g : m_feel.Ghosts())   // 残像（2マス以上続けて動いた時。絵と向きは今と同じで、少し前の位置に薄く）
    {
        XMFLOAT4 gc = GetDrawColor(); gc.w *= g.alpha;
        renderer->DrawBillboard(f.tex, f.x + (g.x - worldX), f.y, f.z + (g.z - worldZ), f.w, f.h, f.rot, gc, f.uv);
    }
    // 飛ばされ・引きずられの間は、敵の突進と同じブラー（元いた方向へ伸びて薄れる）
    float bx = m_feel.BlurX(), bz = m_feel.BlurZ();
    if (bx * bx + bz * bz > MoveFeel::BLUR_MIN * MoveFeel::BLUR_MIN)
        renderer->DrawMotionBlurBillboard(f.tex, f.x, f.y, f.z, f.w, f.h, f.rot, GetDrawColor(), f.uv, bx, bz, MoveFeel::BLUR_STRENGTH);
    else
        renderer->DrawBillboard(f.tex, f.x, f.y, f.z, f.w, f.h, f.rot, GetDrawColor(), f.uv);
}

// 落ち影：今のコマの絵を、地面に立てて光の方へ向けた板で描く
void Player::DrawShadowCaster(Renderer3D* renderer)
{
    if (!isActive) return;
    SpriteFrame f = GetSprite();
    float pad = (f.uv.w < 1.0f) ? height * 1.5f / 6.0f : 0.0f;   // シートのコマは下に余白（1/6）がある → 足元を地面に合わせる
    renderer->DrawShadowCaster(f.tex, worldX, worldY - pad, worldZ + 0.4f, f.w, f.h, f.uv);
}

// 今の向き・アニメのコマの絵と置き場所。scale は残像などで大きくする時（足元の位置は合わせたまま）
Player::SpriteFrame Player::GetSprite(float scale) const
{
    // 向き → シート名の頭
    const char* dir; bool mirror = false;
    if (m_faceDx != 0) { dir = "_side";  mirror = (m_faceDx < 0); }
    else if (m_faceDz > 0) { dir = "_front"; }
    else { dir = "_back"; }

    // 再生するアニメと今のコマ
    const AnimDef& ad = ANIMS[(int)m_anim];
    int af = ad.dur ? FrameAt(ad.dur, m_animTime) : (int)(m_idleTime / IDLE_STEP) % ANIM_FRAMES;

    float x = worldX, y = worldY, z = worldZ + 0.4f;
    float w = width * scale, h = height * scale;
    XMFLOAT4 uv = mirror ? XMFLOAT4(1, 0, -1, 1) : XMFLOAT4(0, 0, 1, 1);

    auto tex = SpriteTex(std::string(dir) + ad.suffix);
    if (tex && af >= 0)
    {
        w = width * 1.5f * scale; h = height * 1.5f * scale;                 // 正方形コマ＝立ち絵の1.5倍の範囲
        const float cw = 1.0f / SHEET_COLS, ch = 1.0f / SHEET_ROWS;   // 4列×(ANIM_FRAMES/4)行
        float u = (af % SHEET_COLS) * cw, v = (af / SHEET_COLS) * ch;
        uv = mirror ? XMFLOAT4(u + cw, v, -cw, ch) : XMFLOAT4(u, v, cw, ch);

        // コマ下の余白(1/6)ぶん基点を下げて、足元を立ち絵に揃える
        float pad = h / 6.0f;
        float pitch = XMConvertToRadians(Renderer3D::GetBillboardPitch());
        x -= pad * sinf(pitch) * sinf(m_BillboardRotation);
        y -= pad * cosf(pitch);
        z -= pad * sinf(pitch) * cosf(m_BillboardRotation);
    }
    else
    {
        tex = SpriteTex(dir);                            // シートが無ければ立ち絵
        if (!tex) tex = SpriteTex("");
        if (!tex) tex = TextureManager::Get("player");   // そのキャラの絵が何も無ければ剣士
    }
    return { tex, x, y, z, w, h, m_BillboardRotation, uv };
}

// 今のキャラの絵（characters.json の sprite ＋ suffix）。剣士は "player_front_idle"、魔法使いは "player_mage_front_idle" など
TextureRef Player::SpriteTex(const std::string& suffix)
{
    return TextureManager::Get(CharacterDataBase::Get(PlayerDataManager::GetData().character).sprite + suffix);
}

// カードが実際に使われた時：攻撃は対象の方を向いて振る、スキル／パワーは力を溜める
void Player::OnCardUsed(CardType type, int dc, int dr)
{
    if (type == CardType::Attack)
    {
        FaceToward(dc, dr);
        StartAttack();
    }
    else if (type == CardType::Skill || type == CardType::Power)
        StartSkill();
}

void Player::TakeDamage(int damage, DamageFeel feel, const XMFLOAT3* from)
{
    if (feel == DamageFeel::Poison)
    {
        ReduceHp(damage);
        DamageFeedback::Play(feel, worldX, worldY + height * 0.5f, worldZ, damage, 0);
        return;
    }

    // Vulnerable: 50%増
    if (m_buffManager.HasBuff(BuffType::Vulnerable))
        damage = damage * 150 / 100;
    if (int fr = m_buffManager.GetBuffValue(BuffType::Frenzy))
        damage = damage * (100 + 50 * fr) / 100;   // 狂乱：1枚ごとに被ダメ+50%
    if (m_buffManager.HasBuff(BuffType::Sanctuary)) damage /= 2;   // 聖域：受けるダメージ半分

    // ブロックで先に受ける
    int blocked = 0;
    if (m_block > 0)
    {
        blocked = (std::min)(m_block, damage);
        m_block -= blocked;
        damage -= blocked;
    }
    ReduceHp(damage);
    Se::Play(damage > 0 ? Se::PlayerHurt : Se::Shield);   // 通ったら被弾の音、全部防いだら盾の音
    if (blocked > 0) PlayBlockFx(m_block == 0, from);       // ブロックを削り切られたら盾が割れる

    if (damage > 0 && feel == DamageFeel::Hit)
    {
        StartHitFlash();
        StartHurt();
        ScreenShake::Add(ScreenShake::PowerForDamage(damage));
        HitStop::Add(0.05f);
    }
    DamageFeedback::Play(feel, worldX, worldY + height * 0.5f, worldZ, damage, blocked);
}

void Player::PlayBlockFx(bool broken, const XMFLOAT3* from)
{
    float dx = 0.0f, dz = 1.0f;                     // 来た向きが分からない時は手前（カメラの側）
    if (from)
    {
        float x = from->x - worldX, z = from->z - worldZ;
        float len = sqrtf(x * x + z * z);
        if (len > 0.01f) { dx = x / len; dz = z / len; }
    }
    const float OFFSET = 0.35f;                     // 体の中心から盾までの距離
    float rot = atan2f(dx, dz);                     // 演出の向き（(sin rot, 0, cos rot) が来た向き）
    EffectManager::Play(broken ? "block_break" : "block_deflect",
        worldX + dx * OFFSET, worldY + height * 0.5f, worldZ + dz * OFFSET, rot);
}

// HPが減る（敵の攻撃・毒・自傷で共通）。魔力も同じだけ消える（魔力のまま殴られると、取り戻せなくなる）
void Player::ReduceHp(int n)
{
    if (n <= 0) return;
    m_hp -= n;
    if (m_hp < 0) m_hp = 0;
    m_manaHp = (std::max)(0, m_manaHp - n);
}

void Player::PayMana(int mana)
{
    if (mana <= 0 || !CanPayMana(mana)) return;
    if (m_buffManager.HasBuff(BuffType::ManaFree)) return;   // 魔力の奔流：払わない
    if (int cr = Crystals(); cr > 0)   // 結晶があれば、先に結晶で払う（1つで魔力1。HPには戻らない）
    {
        int use = (std::min)(cr, mana);
        m_buffManager.RemoveBuff(BuffType::Crystal);
        if (cr - use > 0) m_buffManager.AddBuff({ BuffType::Crystal, cr - use, -1 });
        mana -= use;
        if (mana <= 0) return;
    }
    m_hp -= mana;
    m_manaHp += mana;
    SnapDisplayHp();   // 減るアニメ（オレンジ）を出さずに、すぐ魔力を見せる
}

int Player::PayAllHpAsMana()
{
    int n = m_hp - 1;
    if (n <= 0) return 0;
    m_flowFrom = (float)m_hp; m_flowT = 0.0f;   // バーを 0.5秒かけて流す
    m_hp -= n;
    m_manaHp += n;
    SnapDisplayHp();
    return n;
}

float Player::GetFlowHp() const
{
    if (m_flowT >= 1.0f) return 0.0f;
    float k = m_flowT * m_flowT * (3.0f - 2.0f * m_flowT);   // ゆっくり始まり、ゆっくり終わる
    return m_flowFrom + ((float)m_hp - m_flowFrom) * k;
}

// 吸収：魔力をHPに戻す（戻せるのは魔力の分だけ）。戻った数を水色で出す
int Player::AbsorbMana(int n)
{
    int back = (std::min)(n, m_manaHp);
    if (back <= 0) return 0;
    m_manaHp -= back;
    m_hp += back;
    SnapDisplayHp();
    EffectManager::Play("heal", worldX, worldY + 0.5f, worldZ, 0.0f, 0.0f, XMFLOAT4(0.45f, 0.85f, 1.0f, 1.0f));   // 回復の十字を水色に（専用の演出は後で）
    FloatingTextManager::Spawn(worldX, worldY + height * 0.5f, worldZ,
        L"+" + std::to_wstring(back), DirectX::XMFLOAT4(0.45f, 0.85f, 1.0f, 1.0f), 40.0f);   // 水色
    if (int g = m_buffManager.GetBuffValue(BuffType::AbsorbGuard); g > 0)   // 血の契約：吸収するたびブロック
    {
        AddBlock(m_buffManager.GetFinalBlock(g));
        BuffPopupManager::Fired(*this, BuffType::AbsorbGuard);
    }
    return back;
}

void Player::Heal(int amount)
{
    int before = m_hp;
    m_hp = (std::min)(m_hp + amount, m_maxHp);
    m_manaHp = (std::min)(m_manaHp, m_maxHp - m_hp);   // HPが魔力の所まで増えたら、その分の魔力は消える
    int healed = m_hp - before;                 // 実際に回復した量（オーバーヒール除外）
    if (healed > 0)
    {
        EffectManager::Play("heal", worldX, worldY + 0.5f, worldZ);   // 緑の十字
        FloatingTextManager::Spawn(
            worldX, worldY + height * 0.5f, worldZ,
            L"+" + std::to_wstring(healed),
            DirectX::XMFLOAT4(0.4f, 1.0f, 0.4f, 1.0f), 40.0f);   // 緑
    }
}

void Player::RestoreEnergy()
{
    m_energy = m_maxEnergy;
}

int Player::CostOf(const CardData& d, int costOverride) const
{
    int base = costOverride >= 0 ? costOverride : d.cost;   // この1枚だけ上書き（灰からの再生など）
    if (!CanPayMana(d.mana)) base = (base == 0) ? 1 : base * 2;   // HPが足りない：魔力を払わず、エナジーが2倍（0なら1）
    return base + (d.type == CardType::Move ? m_buffManager.GetBuffValue(BuffType::Mire) : 0);
}

bool Player::UseEnergy(int cost)
{
    if (m_energy < cost) return false;
    m_energy -= cost;
    return true;
}

void Player::AddBlock(int amount)
{
    if (amount > 0)
    {
        Audio::PlaySE("Assets/Sound/se/shield.mp3");
        EffectManager::Play("defend", worldX, worldY + 0.4f, worldZ);
    }
    m_block += amount;
}

int Player::GetMoveRange(int baseRange) const
{
    return m_buffManager.GetFinalMoveRange(baseRange) + RelicManager::SumValue("moveRange");
}