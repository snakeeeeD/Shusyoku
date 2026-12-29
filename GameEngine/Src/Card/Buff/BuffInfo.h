#pragma once
#include "BuffType.h"
#include "BuffManager.h"
#include <string>
#include <DirectXMath.h>

using namespace DirectX;

struct BuffInfo
{
    std::wstring name;
    std::wstring description;
    XMFLOAT4 color;
    std::string texture;

    static const BuffInfo& Get(BuffType type)
    {
        static const BuffInfo infos[] = {
            // バフ
        { L"攻撃UP",                  L"攻撃力を{value}上昇させる",                   {0.9f, 0.3f, 0.1f, 1.0f}, "buff_attackup" },     // AttackUp
            { L"射程UP",              L"攻撃範囲が{value}広がる",                     {0.9f, 0.7f, 0.2f, 1.0f}, "buff_rangeup" },      // RangeUp
  { L"防御UP",                        L"ブロック値を{value}上昇させる",               {0.2f, 0.5f, 0.9f, 1.0f}, "buff_defenseup" },    // DefenseUp
            { L"バリケード",          L"ブロックが減らずに 次のターンへ持ち越される",  {0.3f, 0.4f, 0.8f, 1.0f}, "buff_barricade" },    // Barricade
            { L"棘",                  L"隣接攻撃を受けた時{value}の反射ダメージ",     {0.7f, 0.5f, 0.2f, 1.0f}, "buff_thorns" },       // Thorns
            { L"モメンタム",          L"移動1マスにつきブロック+{value}",             {0.3f, 0.6f, 0.9f, 1.0f}, "buff_momentum" },     // Momentum
            { L"移動UP",              L"移動距離が{value}増加する",                   {0.2f, 0.8f, 0.2f, 1.0f}, "buff_moveup" },       // MoveUp
            { L"チャージ",            L"移動1マスにつき このターン攻撃力+{value}",     {0.9f, 0.6f, 0.1f, 1.0f}, "buff_charge" },       // Charge
            { L"ヒットアンドラン",    L"移動時に隣接する敵に{value}ダメージ",         {0.9f, 0.2f, 0.2f, 1.0f}, "buff_hitandrun" },    // HitAndRun
            { L"リポジション",        L"移動後、次の攻撃の射程+{value}",              {0.4f, 0.7f, 0.4f, 1.0f}, "buff_reposition" },   // Reposition
            // デバフ
            { L"攻撃DOWN",            L"攻撃力が{value}低下する",                     {0.6f, 0.2f, 0.2f, 1.0f}, "buff_attackdown" },   // AttackDown
            { L"脱力",                L"与ダメージが25%減少（残り{value}ターン）",    {0.5f,0.3f,0.3f,1.0f},    "buff_weak" },         // Weak
            { L"防御DOWN",            L"ブロック値が{value}低下する",                 {0.3f, 0.3f, 0.6f, 1.0f},	"buff_defensedown" },  // DefenseDown
            { L"虚弱",                L"ブロック値が25%減少する（残り{value}ターン）",{0.4f, 0.4f, 0.6f, 1.0f}, "buff_frail" },        // Frail
            { L"弱体",                L"受けるダメージが50%増加（残り{value}ターン）",{0.8f,0.2f,0.2f,1.0f},    "buff_vulnerable" },   // Vulnerable
            { L"拘束",                L"移動できない（残り{value}ターン）",           {0.4f, 0.2f, 0.1f, 1.0f}, "buff_root" },         // Root
            { L"鈍化",                L"移動距離が{value}減少する",                   {0.5f, 0.5f, 0.3f, 1.0f},	"buff_slow" },         // Slow
            { L"火傷",                L"移動するたび{value}ダメージを受ける",         {0.9f,0.4f,0.1f,1.0f},    "buff_burn" },         // Burn
            { L"毒",                  L"毎ターン{value}ダメージを受け、1ずつ減少",    {0.5f,0.0f,0.8f,1.0f},    "buff_poison" },       // Poison

            { L"攻撃UP(今)",          L"このターン攻撃力が{value}上昇する",                      {0.9f, 0.45f, 0.15f, 1.0f},  "buff_attackupturn" },  // AttackUpTurn
            { L"闘気",                L"2ターンに一度、攻撃力が{value}上昇する",                 {0.95f, 0.35f, 0.05f, 1.0f}, "buff_attackgrowth" },  // AttackGrowth
            { L"狂乱",                L"与ダメージ+{pct}%／被ダメージ+{pct}%／移動で自傷{self}", {0.85f, 0.15f, 0.15f, 1.0f}, "buff_frenzy" },        // Frenzy
            { L"毒の瘴気",            L"2ターンに一度 全ての敵に毒{value}",                      {0.6f, 0.3f, 0.9f, 1.0f},    "buff_noxiousfumes" },  // NoxiousFumes
            { L"毒の脈動",            L"毒のダメージ回数+{value}",                               {0.65f, 0.4f, 0.95f, 1.0f},  "buff_toxicrhythm" },   // ToxicRhythm
            { L"踏ん張り",            L"このターン移動できない。そのかわり、敵のノックバックや引き寄せで動かない", {0.5f, 0.5f, 0.6f, 1.0f},    "buff_movelock" },      // MoveLock
            { L"受け返し",            L"ブロックで防いだダメージの{value}%を 攻撃した敵に返す",                 {0.4f, 0.7f, 1.0f, 1.0f}, 	  "buff_riposte" },       // Riposte
            { L"研磨",                L"ナイフのダメージ+{value}",                               {0.7f, 0.7f, 0.8f, 1.0f},	  "buff_knifepower" },    // KnifePower
            { L"投擲術",              L"ナイフが遠距離攻撃になる",                               {0.6f, 0.75f, 0.9f, 1.0f},   "buff_knifethrow" },    // KnifeThrow
            { L"刃の守り",            L"カードを使うたび ブロック{value}",                       {0.3f, 0.6f, 0.9f, 1.0f},    "buff_cardblock" },     // CardBlock
            { L"刃の心得",            L"毎ターン ナイフを{value}枚生成",                         {0.7f, 0.7f, 0.8f, 1.0f},	  "buff_knifegen" },      // KnifeGen
            { L"火事場の力",          L"HP半分以下で攻撃+{value}",                               {0.9f, 0.4f, 0.2f, 1.0f},	  "buff_laststand" },     // LastStand
            { L"決死の覚悟",          L"HP1/4以下で攻撃+{value}",                                {0.9f, 0.2f, 0.2f, 1.0f},	  "buff_deepstand" },     // DeepStand
            { L"炎の軌跡",            L"移動した通り道に炎を残す",                               {1.0f, 0.4f, 0.1f, 1.0f},	  "buff_embertrail" },    // EmberTrail
            { L"追加ドロー+",         L"毎ターン開始時 カードを{value}枚多く引く",               {0.4f, 0.8f, 0.9f, 1.0f},    "buff_drawperturn" },      // DrawPerTurn
            { L"無敵",                L"ダメージを完全に無効化する",                             {0.55f, 0.8f, 1.0f, 1.0f},   "buff_invincible" },     // Invincible
            { L"弱点",                L"頭と光るウロコへの攻撃は{value}倍、体へは半分。毒は半減",                     {0.9f, 0.3f, 0.3f, 1.0f},    "buff_headweak" },   // HeadWeak
            { L"聖地の加護",          L"聖地に立っている間 攻撃力+{value}",                      {1.0f, 0.85f, 0.35f, 1.0f},  "buff_holyground" }, // HolyGround
            { L"聖域の加護",          L"聖域に立っている間 受けるダメージ半分",                  {1.0f, 0.95f, 0.6f, 1.0f},   "buff_sanctuary" },  // Sanctuary
            { L"守護の誓い",          L"ターン終了時 聖地に立っていれば ブロック+{value}",       {1.0f, 0.85f, 0.35f, 1.0f},  "buff_guardianvow" }, // GuardianVow
            { L"大聖堂",              L"ターン開始時 聖地に立っていれば 周りのマスに信仰+{value}", {1.0f, 0.85f, 0.35f, 1.0f},  "buff_cathedral" },   // Cathedral
            { L"脱皮",                L"カードの攻撃であと{value}ダメージ受けると脱皮し、巻きつきと攻撃力が上がる。毒・罠・聖地では脱皮しない", {0.5f, 1.0f, 0.4f, 1.0f}, "buff_molt" },   // Molt
            { L"沼",                  L"移動カードのコスト+{value}（沼の上にいる間）",  {0.5f, 0.5f, 0.3f, 1.0f},	"buff_mire" },         // Mire
            { L"移動不可",            L"押し出しや引き寄せで動かない。引き寄せると自分のほうが寄っていく", {0.75f, 0.7f, 0.6f, 1.0f}, "buff_immovable" }, // Immovable
            { L"罠術",                L"罠のダメージ+{value}",                                   {1.0f, 0.55f, 0.15f, 1.0f},  "buff_trappower" },   // TrapPower
            { L"残心",                L"ターンの始めに、ブロックを半分持ち越す",                 {0.45f, 0.6f, 0.9f, 1.0f},   "buff_halfcarry" },   // HalfCarry
            { L"不退転",              L"ターンの終わりに、隣の敵全員に残ったブロックの{value}%のダメージ", {0.95f, 0.75f, 0.3f, 1.0f}, "buff_standfirm" },   // StandFirm
            { L"血の渇望",            L"敵を倒すたびHP+{value}",                                 {0.85f, 0.2f, 0.25f, 1.0f},  "buff_bloodthirst" },   // BloodThirst
            { L"狂戦士",              L"カードで自傷するたび、このターンの攻撃+{value}",         {0.95f, 0.3f, 0.2f, 1.0f},   "buff_berserker" },     // Berserker
            { L"血の閃き",            L"カードで自傷するたび、カードを{value}枚引く",            {0.9f, 0.45f, 0.55f, 1.0f},  "buff_bloodflash" },    // BloodFlash
            { L"炉心",                L"カードを廃棄するたび、ランダムな敵に{value}ダメージ",       {1.0f, 0.5f, 0.15f, 1.0f},   "buff_burnstrike" },    // BurnStrike
            { L"残り火の盾",          L"カードを廃棄するたび、ブロック+{value}",                    {1.0f, 0.6f, 0.3f, 1.0f},    "buff_burnguard" },     // BurnGuard
            { L"血の契約",            L"吸収するたび、ブロック+{value}",                            {0.6f, 0.4f, 0.9f, 1.0f},    "buff_burnguard" },     // AbsorbGuard（アイコンは仮）
            { L"冷気の衣",            L"ターンの始めに、隣の敵全員に{value}ダメージと脱力1ターン",   {0.55f, 0.85f, 1.0f, 1.0f},  "buff_weak" },          // ColdAura（アイコンは仮）
            { L"凍傷",                L"自分のターンに動かなかったら、ターンの終わりに{value}ダメージ", {0.55f, 0.85f, 1.0f, 1.0f}, "buff_burn" },        // Frostbite（アイコンは仮）
            { L"感電",                L"ダメージを受けると、隣の敵にも半分（残り{value}ターン）",     {1.0f, 0.9f, 0.35f, 1.0f},   "buff_vulnerable" },  // Shock（アイコンは仮）
            { L"静電気",              L"魔法を使うたび、ランダムな敵1体に{value}ダメージ",           {1.0f, 0.9f, 0.35f, 1.0f},   "buff_burnstrike" },  // Static（アイコンは仮）
            { L"天雷",                L"ターンの始めに、盤面のどこか1マス（自分以外）に雷。{value}ダメージ", {1.0f, 0.9f, 0.35f, 1.0f}, "buff_burnstrike" },  // Thunderstorm（アイコンは仮）
            { L"結晶",                L"魔力の代わりに払える（1つで魔力1。HPには戻らない）",          {0.7f, 0.55f, 1.0f, 1.0f},   "buff_charge" },      // Crystal（アイコンは仮）
            { L"魔力炉",              L"ターンの始めに、結晶+{value}",                                  {0.7f, 0.55f, 1.0f, 1.0f},   "buff_charge" },      // CrystalForge（アイコンは仮）
            { L"満ちる魔力",          L"魔力が10以上の間、攻撃のダメージ+{value}",                       {0.45f, 0.7f, 1.0f, 1.0f},   "buff_charge" },      // ManaSurge（アイコンは仮）
            { L"魔力の泉",            L"ターンの始めに、魔力を{value}HPに戻す",                          {0.45f, 0.85f, 1.0f, 1.0f},  "buff_charge" },      // ManaSpring（アイコンは仮）
            { L"三つの元素",          L"1ターンに炎・氷・雷のカードを全部使うと、エナジー+{value}",       {1.0f, 0.85f, 0.5f, 1.0f},   "buff_charge" },      // Trinity（アイコンは仮）
            { L"詠唱の守り",          L"詠唱を置くたび、ブロック{value}",                                {0.6f, 0.8f, 1.0f, 1.0f},    "buff_charge" },      // ChantGuard（アイコンは仮）
            { L"長い詠唱",            L"詠唱が1ターン遅くなる代わりに、ダメージ2倍",                     {0.8f, 0.6f, 1.0f, 1.0f},    "buff_charge" },      // LongChant（アイコンは仮）
            { L"結晶の輝き",          L"ターンの終わりに、結晶1つにつきブロック{value}",                 {0.7f, 0.55f, 1.0f, 1.0f},   "buff_charge" },      // CrystalGlow（アイコンは仮）
            { L"伝導",                L"感電で伝わるダメージが、半分にならない",                         {1.0f, 0.9f, 0.35f, 1.0f},   "buff_charge" },      // Conduction（アイコンは仮）
            { L"凍結",                L"この敵の番を1回とばす。予告した行動は次のターンに来る（残り{value}ターン）", {0.6f, 0.9f, 1.0f, 1.0f}, "buff_vulnerable" },  // Freeze（アイコンは仮）
            { L"二重詠唱",            L"このターン、次に置く詠唱を、1ターン後にもう1つ置く",            {0.8f, 0.6f, 1.0f, 1.0f},    "buff_charge" },      // DoubleChant（アイコンは仮）
            { L"余韻",                L"詠唱で敵を倒すたび、結晶+{value}",                              {0.7f, 0.55f, 1.0f, 1.0f},   "buff_charge" },      // ChantHarvest（アイコンは仮）
            { L"充電中",              L"次のターンの始めに、エナジー+{value}",                           {1.0f, 0.9f, 0.35f, 1.0f},   "buff_charge" },      // Charging（アイコンは仮）
            { L"燃え盛る",            L"敵のやけどのダメージ+{value}（動いた1マスにつき）",              {1.0f, 0.5f, 0.2f, 1.0f},    "buff_burn" },        // BurnBoost（アイコンは仮）
            { L"熱波",                L"ターンの始めに、全ての敵にやけど{value}",                        {1.0f, 0.45f, 0.15f, 1.0f},  "buff_burn" },        // HeatWave（アイコンは仮）
            { L"燃え移り",            L"やけどの敵が倒れると、周りの敵に同じやけどが移る",               {1.0f, 0.4f, 0.1f, 1.0f},    "buff_burn" },        // FireSpread（アイコンは仮）
            { L"貪欲",                L"吸収の攻撃で戻す量+{value}（敵1体ごと）",                        {0.45f, 0.85f, 1.0f, 1.0f},  "buff_charge" },      // AbsorbBoost（アイコンは仮）
            { L"雷の化身",            L"感電の敵へのダメージ+{value}",                                  {1.0f, 0.9f, 0.35f, 1.0f},   "buff_charge" },      // ShockHunter（アイコンは仮）
            { L"詠唱の連鎖",          L"詠唱が発動するたび、{value}枚引く",                              {0.8f, 0.6f, 1.0f, 1.0f},    "buff_charge" },      // ChantDraw（アイコンは仮）
            { L"凍える風",            L"ターンの始めに、全ての敵に鈍化{value}",                          {0.6f, 0.9f, 1.0f, 1.0f},    "buff_charge" },      // ChillWind（アイコンは仮）
            { L"結晶の力",            L"攻撃のダメージ+結晶の数×{value}",                               {0.7f, 0.55f, 1.0f, 1.0f},   "buff_charge" },      // CrystalMight（アイコンは仮）
            { L"魔力の奔流",          L"このターン、魔力を払わずに魔法を使える",                         {0.45f, 0.85f, 1.0f, 1.0f},  "buff_charge" },      // ManaFree（アイコンは仮）
        };
        return infos[static_cast<int>(type)];
    }

    static std::wstring GetDescription(BuffType type, int value)
    {
        std::wstring desc = Get(type).description;

        std::wstring placeholder = L"{value}";
        size_t pos = desc.find(placeholder);
        if (pos != std::wstring::npos)
            desc.replace(pos, placeholder.size(), std::to_wstring(value));

        // {pct} = value × 50（スタック%表示・全て置換）
        std::wstring pct = L"{pct}";
        std::wstring pctVal = std::to_wstring(value * 50);
        size_t pp;
        while ((pp = desc.find(pct)) != std::wstring::npos)
            desc.replace(pp, pct.size(), pctVal);

        // {self} = 移動自傷の実値（基準1 × 被ダメ倍率）
        std::wstring self = L"{self}";
        std::wstring selfVal = std::to_wstring(1 * (100 + 50 * value) / 100);
        size_t ps;
        while ((ps = desc.find(self)) != std::wstring::npos)
            desc.replace(ps, self.size(), selfVal);

        return desc;
    }

    // 二値デバフ（値でなく残りターンで表示するもの）
    static bool IsDurationBased(BuffType t)
    {
        return t == BuffType::Weak || t == BuffType::Vulnerable
            || t == BuffType::Frail || t == BuffType::Root || t == BuffType::Shock || t == BuffType::Freeze;
    }

    // アイコンだけで数字を出さないバフ（状態を示すだけのもの）
    static bool HidesValue(BuffType t) { return t == BuffType::Immovable; }

    // 残りターンの文（値を足す種類のバフ用。表示はすべてこれを使う）
    //   全部が期限つき（1つ）→「あと2ターン」／永続と混ざる・期限つきが複数 →「+2はあと2ターン」（「、」でつなぐ）／全部永続 → 空
    static std::wstring TurnsNote(const BuffManager& bm, BuffType t)
    {
        if (IsDurationBased(t) || t == BuffType::Poison || HidesValue(t)) return L"";
        auto parts = bm.TimedParts(t);
        if (parts.empty()) return L"";
        if (parts.size() == 1 && parts[0].value == bm.GetBuffValue(t))
            return L"あと" + std::to_wstring(parts[0].turns) + L"ターン";
        std::wstring s;
        for (auto& p : parts)
        {
            if (!s.empty()) s += L"、";
            s += (p.value >= 0 ? L"+" : L"") + std::to_wstring(p.value) + L"はあと" + std::to_wstring(p.turns) + L"ターン";
        }
        return s;
    }
    // 名前と値の後ろにつける形：「 あと2ターン」または「（+2はあと2ターン）」
    static std::wstring TurnsSuffix(const std::wstring& note)
    {
        if (note.empty()) return L"";
        return (note.rfind(L"あと", 0) == 0) ? L" " + note : L"（" + note + L"）";
    }

};