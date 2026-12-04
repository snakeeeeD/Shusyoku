#pragma once
#include <string>
#include <vector>

#include "CardType.h"

// カード効果の種類
enum class CardEffectType
{
    None,
    Damage,      // ダメージ
    Block,       // ブロック
    Draw,        // ドロー
    AddEnergy,   // エネルギー追加
    ApplyBuff,   // バフ付与（プレイヤー）
    ApplyDebuff, // デバフ付与（敵）
    Heal,        // HP回復
    CreateCard,  // カード生成
    Knockback,   // ノックバック
    Pull,        // 引き寄せ
    Search,      // 山札検索
    Salvage,     // 捨て札回収
    PlaceTrap,   // 罠セット
    PlaceTrapArea,//罠を複数セット
    Detonate,    // 罠を即起爆
    RecallTraps, // 罠の回収
    DetonateAt,  // 指定した罠を即起爆
    DetonateChain,//連鎖
    PlaceDecoy,  // デコイ
    UpgradeHand, // 手札を強化（この戦闘中のみ）
    Discard,     // 手札からランダムに捨てる
    Catalyst,    // 毒を倍化
    DrainPoison, // 毒を吸収
    PoisonBurst, // 毒を即発動
    BlockDamage, // ブロック分ダメージ
    Engrave,     // 信仰を刻む（射程0=自分のマス／射程あり=選んだマス／サブ=自分のマス／命中時=敵のマス）
    EngraveArea, // 自分の周りの範囲すべてに信仰を刻む
    Judgement,   // 聖地に立つ敵すべてに、そのマスの信仰×value のダメージ
    Miracle,     // 自分のマスの信仰を全て払い、範囲の敵に 払った信仰×value のダメージ
    Purify,      // 自分のマスの信仰を value 払い、手札の呪いを全て廃棄
    ClearFloors, // 敵の床を消す（範囲なし＝盤面の全部）。value>0 なら1つにつきブロック+value
    Incinerate,  // 手札を燃やす（value 枚。random なら勝手に、そうでなければ選ぶ）。燃やす＝手札から効果で廃棄
    DamageByCost, // 燃やしたカードのコスト×value を、カードで狙った敵へ（生贄の刃。burnEffect 用）
    ByCardType,   // 燃やしたカードの種類で分かれる（焼き直し。burnEffect 用。value＝攻撃・スキルの数字）
    Reclaim,      // 廃棄札から1枚選んで手札に戻す。このターンコスト0（灰からの再生）
    Transform,    // ランダムなカード（種類も問わない）を手札に（変容。burnEffect 用。value>0 なら強化済み）
    CreateRandom, // ランダムなカードを value 枚手札に（pool＝種類、costThisTurn＝このターンのコスト）。閃きの刃・閃きの術
};

// カードレアリティ
enum class CardRarity
{
    Common,
    Uncommon,
    Rare,
};

// カード効果
struct CardEffectData
{
    CardEffectType type = CardEffectType::None;
    int            value = 0;
    int            duration = 0;      // バフ・デバフ用
    std::string    buffType = "";     // "Poison", "AttackUp"など
    std::string    cardId = "";       // CreateCard用
    std::string trapType = "";  // "Explosion", "Root", "Poison"
    bool           random = false;    // Incinerate：true ならランダムに燃やす（false なら選ぶ）
    std::string    pool = "";         // CreateRandom：出すカードの種類（"Attack" など。空なら種類を問わない）
    int            costThisTurn = -1; // 手札に加えたカードの、このターンだけのコスト（-1＝いつものコスト）
    bool           hasEffect = false;
};

struct CardData
{
    std::string  id;                                // カードのID
    std::wstring name;                              // カードの名前
    CardType     type;                              // カードの種類
    int          cost;                              // カードのコスト
    int          range;                             // 射程距離
    RangeType    rangeType;                         // 効果範囲の種類
    std::wstring description;                       // カードの説明文
    std::vector<std::string> vfx;                   // 使用時に再生するエフェクト名（effects.json）
    CardRarity rarity = CardRarity::Common;         // レアリティ
    std::vector<std::string> tags;                  // カードの軸用のタグ
    bool generated = false;                         // 生成専用（ナイフ等）＝報酬/店/変化に出さない

    CardEffectData   mainEffect;   // メイン効果（ダメージ量やブロック量など）
    CardEffectData   onHitEffect;  // ヒット時効果（攻撃カードのみ）
    CardEffectData onHitEffect2;   // 2つ目のonHit（複数デバフ攻撃用）
    CardEffectData onDiscardEffect;
    CardEffectData onBurnEffect;   // 燃やされた時（手札から効果で廃棄された時）に発動。使って廃棄では発動しない
    CardEffectData burnEffect;     // このカードで燃やした1枚ごとに出す効果（燃やした後）。引く・ブロック・DamageByCost・ByCardType など
    CardEffectData   subEffect;    // サブ効果（ドロー/エネルギー/回復/自己バフ）
    CardEffectData  subEffect2;    // 2つ目のサブ効果（合成で種類の違うサブ素材を付けた時）
    CardEffectData allEnemyEffect; // 使用時に全敵へ付与（バフ/デバフ共用）

    bool starter = false;   // 初期デッキ用（移動以外は報酬/店/変化に出さない）

    bool exhaust = false;   // 廃棄カードフラグ
    bool pierce = false;    // 貫通フラグ
    bool dash = false;      // moveカード以外に移動効果があるかフラグ
    bool drawBeforeDiscard = false;   // 捨てる前に1ドローする（攻撃＋捨て系の救済）
    int selfDamage = 0;     // 自傷ダメージ
    int preBlock = 0;       // 効果の前に得るブロック（盾打ち：先にブロックを得てから、ブロック分で殴る）
    int missingHpPct = 0;   // 失ったHPの何%をダメージに足すか（血刃）
    int perExhaust = 0;     // 廃棄札1枚につきダメージ+（灰燼撃）
    std::string requireTag; // このタグのカードがデッキに requireCount 枚以上ないと報酬・ショップに出ない（吸血斬＝自傷軸だけ）
    int requireCount = 1;
    int hits = 1;         // 攻撃回数（マルチヒット）
    bool unplayable = false;   // 使用不可（妨害/呪い）
    bool ethereal = false;     // ターン終了時、手札にあると廃棄（消滅）
    bool retain = false;       // ターン終了時に捨てず手札に保持
    int  endTurnDamage = 0;    // ターン終了時、手札にあると受けるダメージ
    std::string endTurnAddCard;   // ターン終了時、手札にあると捨て札に加えるカード（呪い・増殖）
    bool hideIntent = false;      // 手札にある間、敵の行動予告を隠す（呪い・目隠し）
    bool permanent = false;       // 削除・変化できない（強い呪い）。判定は CardDataBase::CanRemove

    bool scaleByTrapCount = false;
    bool scaleByFaith = false;    // 足元の信仰1につきダメージ+1
    int  movedBonus = 0;          // このターンの移動1マスにつきダメージ+N
    int  sanctuaryHits = 0;       // 聖域に立っている時に増える攻撃回数

    float vfxColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };   // vfxの色(tint)。既定は白=無着色
};

// マスを選んで使うスキルか（罠・灯火・起爆など）
inline bool PicksCell(const CardData& d)
{
    auto t = d.mainEffect.type;
    return t == CardEffectType::PlaceTrap || t == CardEffectType::DetonateAt
        || t == CardEffectType::DetonateChain || t == CardEffectType::PlaceDecoy
        || (t == CardEffectType::Engrave && d.range > 0);
}
// 選んだ時にカメラを真上へ傾けるカード：マスを狙うもの＋盤面の罠を全部見たいもの（一斉起爆）
inline bool WantsTopView(const CardData& d)
{
    return d.type == CardType::Attack || d.type == CardType::Move || PicksCell(d)
        || d.mainEffect.type == CardEffectType::Detonate;
}
// 自分のマスも範囲に含むカードか（足元に置く・刻む・起爆する）
inline bool CanPickOwnCell(const CardData& d)
{
    auto t = d.mainEffect.type;
    return t == CardEffectType::PlaceTrap || t == CardEffectType::Detonate
        || t == CardEffectType::DetonateAt || t == CardEffectType::DetonateChain
        || t == CardEffectType::ClearFloors
        || (t == CardEffectType::Engrave && d.range > 0);
}
