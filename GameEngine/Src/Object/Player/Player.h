#pragma once
#include "GameObject.h"
#include "BuffManager.h"
#include "DamageFeedback.h"
#include "CardType.h"
#include "GpuTypes.h"   // TextureRef（画像の持ち手）

struct CardData;

class Player : public GameObject
{
public:
    Player();
    void Update(float deltaTime) override;
    void Draw3D(class Renderer3D* renderer) override;
    void DrawShadowCaster(class Renderer3D* renderer);   // 落ち影：今のコマを立てた板で深さの絵に描く
    struct SpriteFrame { TextureRef tex; float x, y, z, w, h, rot; XMFLOAT4 uv; };
    SpriteFrame GetSprite(float scale = 1.0f) const;   // 今の向き・アニメのコマ（本体・残像・オーラで共通）
    static TextureRef SpriteTex(const std::string& suffix);   // 今のキャラの絵（"_front_idle" など。"" は1枚絵）。無ければ nullptr

    // ゲッター
    int GetHp() const override { return m_hp; }
    int GetMaxHp() const { return m_maxHp; }
    int GetEnergy() const { return m_energy; }
    int GetBlock() const { return m_block; }
    int GetMaxEnergy() const { return m_maxEnergy; }
    BuffManager& GetBuffManager() { return m_buffManager; }
    const BuffManager& GetBuffManager() const { return m_buffManager; }
    int GetMoveRange(int baseRange) const;   // バフ＋レリック込みの移動範囲
    int  GetManaHp() const { return m_manaHp; }   // 魔力（払ったHP。HPの右に並ぶ。吸収でHPに戻せる）
    int  Crystals() const { return m_buffManager.GetBuffValue(BuffType::Crystal); }   // 結晶の数
    bool CanPayMana(int mana) const { return mana <= 0 || m_buffManager.HasBuff(BuffType::ManaFree) || m_hp - (mana > Crystals() ? mana - Crystals() : 0) >= 1; }   // 結晶で払えない分を、HPで払った後も赤が1残るか
    void PayMana(int mana);                        // HPを mana 減らして、魔力にする
    int  PayAllHpAsMana();                         // ビッグバン：HPを1まで全部魔力にする（結晶は使わない）。払った量を返す
    float GetFlowHp() const;                       // ビッグバン：バーの見た目のHP（流れていない時は0）
    int  AbsorbMana(int n);                        // 吸収：魔力を n までHPに戻す。戻した量を返す
    void LoseMana() { m_manaHp = 0; }   // 魔力の暴発：魔力を全部なくす（HPには戻らない）
    void SetManaHp(int v) { m_manaHp = (std::max)(0, (std::min)(v, m_maxHp - m_hp)); }   // デバッグ用

    // セッター
    void SetHp(int hp) { m_hp = hp; if (m_manaHp > m_maxHp - m_hp) m_manaHp = (std::max)(0, m_maxHp - m_hp); }
    void SetMaxHp(int hp) { m_maxHp = hp; }
    void SetEnergy(int energy) { m_energy = energy; }
    void SetBlock(int block) { m_block = block; }
    void SetFeetFaith(int f) { m_feetFaith = f; }     // 足元の信仰（毎フレーム BattleScene が入れる）
    int  GetFeetFaith() const { return m_feetFaith; }
    void SetExhaustCount(int n) { m_exhaustCount = n; }   // 廃棄札の枚数（毎フレーム BattleScene が入れる。灰燼撃）
    int  GetExhaustCount() const { return m_exhaustCount; }
    void AddMoved(int n) { m_movedThisTurn += n; }    // このターンに移動したマス数
    int  GetMoved() const { return m_movedThisTurn; }
    void ResetMoved() { m_movedThisTurn = 0; }

    void AddBlock(int amount);
    // from＝攻撃してきた所（ブロックの盾をそちらに向ける。無ければ手前＝カメラの側）
    void TakeDamage(int damage, DamageFeel feel = DamageFeel::Hit, const XMFLOAT3* from = nullptr);

    void Heal(int amount);
    void AddEnergy(int amount) { m_energy += amount; }

    void RestoreEnergy();          // ターン開始時に回復
    int  CostOf(const CardData& d, int costOverride = -1) const;   // 実際のコスト（沼の上は移動カード+N）。costOverride＝手札のこの1枚のこのターンのコスト（-1＝いつも）
    bool UseEnergy(int cost);      // エネルギー消費（足りなければfalse）

    void ResetBlock() { if (!m_buffManager.HasBuff(BuffType::Barricade)) m_block = 0; }

    // 0まで許可＝自傷で死ぬ。失った分は数えておく（止血帯：勝ったあとに一部が戻る）
    void LoseHp(int amount)
    {
        int lost = amount < m_hp ? amount : m_hp;
        ReduceHp(lost);
        m_selfLost += lost;
    }
    int GetSelfLost() const { return m_selfLost; }

    void SetFacing(int dx, int dz) { m_faceDx = dx; m_faceDz = dz; }   // 攻撃時などに明示指定
    // その場に置く（移動扱いにしない＝向きが変わらない）。戦闘開始時は正面を向いて立つ
    void PlaceAt(float x, float z)
    {
        worldX = x; worldZ = z;
        m_prevX = x; m_prevZ = z;
        m_faceDx = 0; m_faceDz = 1;   // 正面（顔が見える向き）
    }
    enum class Anim { Idle, Attack, Skill, Hurt };
    void StartAttack();          // 攻撃：振り下ろしのコマから再生（ダメージと同時に剣が当たって見える）
    void SetReady(bool on);      // 攻撃カードを選んでいる間：振りかぶって構えたまま待つ
    void FaceToward(int dc, int dr);   // (dc,dr) の方を向く（上下左右のうち近いほう）
    void StartSkill() { m_anim = Anim::Skill;  m_animTime = 0.0f; }   // スキル／パワーのモーション
    void StartHurt() { m_anim = Anim::Hurt;   m_animTime = 0.0f; }   // 被弾
    void OnCardUsed(CardType type, int dc, int dr);   // カードが実際に使われた時の動き（dc,dr＝対象への差分）

private:
    void PlayBlockFx(bool broken, const XMFLOAT3* from);   // ブロックで受けた：盾（割れたら破片）
    void ReduceHp(int n);   // HPが減る（敵の攻撃・毒・自傷で共通）。魔力も同じだけ消える
    int m_manaHp = 0;       // 魔力（払ったHP。戦闘ごとに0から）

    int m_hp;
    int m_maxHp;
    int m_selfLost = 0;   // この戦闘で自傷で失ったHP（Player は戦闘ごとに作り直すので、戦闘ごとに0から）
    int m_energy;
    float m_flowFrom = 0.0f, m_flowT = 1.0f;   // ビッグバン：HPから魔力へ流す見せ方（流れ始めのHP・進み0→1）
    int m_maxEnergy;
    int m_block;
    int m_feetFaith = 0;
    int m_exhaustCount = 0;
    int m_movedThisTurn = 0;
    float m_BillboardRotation = 0.0;

    BuffManager m_buffManager;

    int   m_faceDx = 0, m_faceDz = 1;        // 既定は手前向き(正面)
    float m_prevX = 0.0f, m_prevZ = 0.0f;    // 移動差分の判定用
    float m_atkTime = 0.0f;                  // 攻撃モーションの経過時間
    Anim  m_anim = Anim::Idle;      // 再生中のアニメ
    float m_animTime = 0.0f;        // 攻撃／スキルの経過時間
    float m_idleTime = 0.0f;        // アイドルの経過時間（ループ）
    bool  m_ready = false;          // 構え中（攻撃カードを選んでいる）
};