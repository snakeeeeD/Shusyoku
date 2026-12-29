#pragma once

enum class BuffType
{
    // < --- バフ --- >

    // 攻撃系
    AttackUp,       // 攻撃力アップ
    RangeUp,        // 攻撃範囲+

    // 防御系
    DefenseUp,      // 防御力アップ
    Barricade,      // ブロック持ち越し
    Thorns,         // 隣接攻撃に反射ダメージ
    Momentum,       // 移動するたびにブロック+

    // 移動系
    MoveUp,         // 移動アップ
    Charge,         // 移動距離に応じて攻撃ダメージ+
    HitAndRun,      // 移動時に隣接敵にダメージ
    Reposition,     // 移動後、射程+1

    // < --- デバフ --- >

    // 攻撃系
    AttackDown,     // 攻撃系ダウン
    Weak,           // 与ダメージ割合減

    // 防御系
    DefenseDown,    // 防御力ダウン
    Frail,          // ブロック割合減
    Vulnerable,     // 受けるダメージ増加

    // 移動系
    Root,           // 移動不可
    Slow,           // 移動距離減少
    Burn,           // 移動するたびダメージ

    // 毒
    Poison,         // 毎ターンダメージ、スタック制

    AttackUpTurn,   // このターンのみの攻撃UP（恒久AttackUpと分離）
    AttackGrowth,   // 毎ターン開始時、攻撃力が上昇（成長）
    Frenzy,         // 狂乱：与ダメ+value／被ダメ+50%／移動-1

    NoxiousFumes,   // 毎ターン開始時、全敵に毒
    ToxicRhythm,    // 毒の発動回数追加

    MoveLock,       // 移動不可
    Riposte,        // 反射

    KnifePower,     // ナイフ強化
    KnifeThrow,     // ナイフ投げ
    CardBlock,      // カード使うたびにブロック
    KnifeGen,       // 自動ナイフ生成

    LastStand,      // HP1/2で攻撃アップ
    DeepStand,      // HP1/4で攻撃アップ
    EmberTrail,     // 移動した通り道に炎ハザードを残す
    DrawPerTurn,    // 毎ターン開始時、追加でカードを引く
    Invincible,     // 無敵：ダメージ完全無効（3層ボス）
    HeadWeak,       // 頭は弱点：頭に攻撃で2倍（表示用）
    HolyGround,     // 聖地の加護：攻撃+value（立っているマスの信仰から毎フレーム付け外し）
    Sanctuary,      // 聖域の加護：受けるダメージ半分（同上）
    GuardianVow,    // 守護の誓い：ターン終了時、聖地に立っていればブロック+value
    Cathedral,      // 大聖堂：ターン開始時、聖地に立っていれば周り8マスに信仰+value
    Molt,           // 脱皮まで：カードの攻撃であと value ダメージ（オロチ）
    Mire,           // 沼：移動距離-value（沼の上にいる間）
    Immovable,      // 移動不可：押し出し・引き寄せで動かない（表示用・永続）
    TrapPower,      // 罠術：罠のダメージ+value（罠職人の心得）
    HalfCarry,      // 残心：ターンの始めにブロックを半分持ち越す
    StandFirm,      // 不退転：ターンの終わりに、隣の敵全員に残ったブロックのvalue%ダメージ
    BloodThirst,    // 血の渇望：敵を倒すたびHP+value
    Berserker,      // 狂戦士：カードで自傷するたび、このターンの攻撃+value
    BloodFlash,     // 血の閃き：カードで自傷するたび、value枚引く
    BurnStrike,     // 炉心：カードを燃やすたび、ランダムな敵に value ダメージ
    BurnGuard,      // 残り火の盾：カードを燃やすたび、ブロック+value
    AbsorbGuard,    // 血の契約：吸収するたび、ブロック+value
    ColdAura,       // 冷気の衣：ターンの始めに、隣の敵全員に value ダメージと脱力1ターン
    Frostbite,      // 凍傷：自分のターンに動かなかったら、ターンの終わりに value ダメージ（やけど＝動くと痛い、の逆）
    Shock,          // 感電：ダメージを受けると、隣の敵にも半分（伝わった先からもさらに半分・最低1）
    Static,         // 静電気：魔法（魔力のコストがあるカード）を使うたび、ランダムな敵1体に value ダメージ
    Thunderstorm,   // 天雷：ターンの始めに、盤面のどこか1マス（自分のマス以外）に value ダメージ
    Crystal,        // 結晶：魔力の代わりに払える（1つで魔力1。HPには戻らない）
    CrystalForge,   // 魔力炉：ターンの始めに結晶+value
    ManaSurge,      // 満ちる魔力：魔力が10以上の間、攻撃のダメージ+value
    ManaSpring,     // 魔力の泉：ターンの始めに、魔力を value だけHPに戻す
    Trinity,        // 三つの元素：1ターンに炎・氷・雷を全部使うと、エナジー+value
    ChantGuard,     // 詠唱の守り：詠唱を置くたび、ブロック value
    LongChant,      // 長い詠唱：詠唱が1ターン遅くなる代わりに、ダメージ2倍
    CrystalGlow,    // 結晶の輝き：ターンの終わりに、結晶1つにつきブロック value
    Conduction,     // 伝導：感電で伝わるダメージが半分にならない
    Freeze,         // 凍結：この敵の番を1回とばす（行動の番号は進まない＝予告した行動は次のターンに来る）
    DoubleChant,    // 二重詠唱：このターン、次に置く詠唱を1ターン後にもう1つ置く
    ChantHarvest,   // 余韻：詠唱で敵を倒すたび、結晶+value
    Charging,       // 充電中：次のターンの始めに、エナジー+value（受け取ったら消える）
    BurnBoost,      // 燃え盛る：敵のやけどのダメージ+value（動いた1マスにつき）
    HeatWave,       // 熱波：ターンの始めに、全ての敵にやけどvalue
    FireSpread,     // 燃え移り：やけどの敵が倒れると、周りの敵に同じやけど
    AbsorbBoost,    // 貪欲：吸収の攻撃で戻す量+value（敵1体ごと）
    ShockHunter,    // 雷の化身：感電の敵へのダメージ+value
    ChantDraw,      // 詠唱の連鎖：詠唱が発動するたび、value枚引く
    ChillWind,      // 凍える風：ターンの始めに、全ての敵に鈍化value
    CrystalMight,   // 結晶の力：攻撃のダメージ+結晶の数×value
    ManaFree,       // 魔力の奔流：このターン、魔力を払わない
};

// バフの一覧・頭の上のアイコンに出さない（別の場所に出す物。結晶はエナジーのオーブの横）
inline bool HiddenInList(BuffType t) { return t == BuffType::Crystal; }

// デバフか（残りターンの減る時を分ける：デバフ＝持ち主のターンの終わり、バフ＝持ち主のターンの始め）
inline bool IsDebuff(BuffType t)
{
    switch (t)
    {
    case BuffType::AttackDown: case BuffType::Weak: case BuffType::DefenseDown: case BuffType::Frail:
    case BuffType::Vulnerable: case BuffType::Root: case BuffType::Slow: case BuffType::Burn:
    case BuffType::Poison: case BuffType::Mire: case BuffType::Frostbite: case BuffType::Shock:
    case BuffType::Freeze:
        return true;
    default:
        return false;
    }
}
