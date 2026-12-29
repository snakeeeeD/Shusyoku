#include "CardDataBase.h"
#include "Random.h"
#include "DebugLog.h"
#include "MaterialDataBase.h" 
#include "GameUtils.h"
#include "RelicManager.h"
#include "BuffInfo.h"

#include <nlohmann/json.hpp>
#include <fstream>
#include <algorithm>
#include "PlayerDataManager.h"   // 今のキャラ（報酬をキャラで絞る）
#include "CharacterDataBase.h"   // キャラが共有する種類・タグ

using json = nlohmann::json;

std::unordered_map<std::string, CardData> CardDataBase::m_data;

// cards.json のカード1枚分を CardData にする（Init とエディタのプレビューで共通）
static void ParseCard(const json& c, CardData& data, CardData& up, bool& hasUp)
{
    data.id = c["id"];
    data.name = ToWString(c["name"]);
    data.type = StringToCardType(c["type"]);
    data.cost = c["cost"];
    data.range = c["range"];
    data.minRange = c.value("minRange", 0);
    data.rangeType = StringToRangeType(c["rangeType"]);
    data.description = ToWString(c["description"]);
    data.generated = c.value("generated", false);
    data.starter = c.value("starter", false);
    data.chars = c.value("chars", std::vector<std::string>{});
    data.mana = c.value("mana", 0);
    data.vfx.clear();
    if (c.contains("vfx"))
    {
        auto& v = c["vfx"];
        if (v.is_array())       for (auto& s : v) data.vfx.push_back(s.get<std::string>());
        else if (v.is_string()) data.vfx.push_back(v.get<std::string>());
    }
    if (c.contains("vfxColor"))
    {
        auto& vc = c["vfxColor"];
        data.vfxColor[0] = vc[0]; data.vfxColor[1] = vc[1]; data.vfxColor[2] = vc[2];
        data.vfxColor[3] = vc.size() > 3 ? (float)vc[3] : 1.0f;
    }
    data.scaleByTrapCount = c.value("scaleByTrapCount", false);
    data.scaleByFaith = c.value("scaleByFaith", false);
    data.movedBonus = c.value("movedBonus", 0);
    data.sanctuaryHits = c.value("sanctuaryHits", 0);

    std::string rarityStr = c.value("rarity", "Common");
    if (rarityStr == "Uncommon") data.rarity = CardRarity::Uncommon;
    else if (rarityStr == "Rare") data.rarity = CardRarity::Rare;
    else data.rarity = CardRarity::Common;
    if (c.contains("tags"))
    {
        for (auto& t : c["tags"])
            data.tags.push_back(t);
    }

    data.exhaust = c.value("exhaust", false);
    data.unplayable = c.value("unplayable", false);
    data.ethereal = c.value("ethereal", false);
    data.retain = c.value("retain", false);
    data.endTurnDamage = c.value("endTurnDamage", 0);
    data.endTurnAddCard = c.value("endTurnAddCard", "");
    data.hideIntent = c.value("hideIntent", false);
    data.permanent = c.value("permanent", false);
    data.pierce = c.value("pierce", false);
    data.hitAll = c.value("hitAll", false);
    data.ifTargetBuffs.clear();   // 文字1つ（熱を吸う "Burn"）か配列（解凍 ["Slow","Root"]）
    if (c.contains("ifTargetBuff"))
    {
        auto& v = c["ifTargetBuff"];
        if (v.is_array())       for (auto& s : v) data.ifTargetBuffs.push_back(s.get<std::string>());
        else if (v.is_string()) data.ifTargetBuffs.push_back(v.get<std::string>());
    }
    data.ifTargetBonus = c.value("ifTargetBonus", 0);
    data.blast = c.value("blast", 0);
    if (c.contains("blastType")) data.blastType = StringToRangeType(c["blastType"]);
    data.needTargetBuff = c.value("needTargetBuff", "");
    data.windupVfx = c.value("windupVfx", "");
    data.windup = c.value("windup", 0.0f);
    data.chant = c.value("chant", 0);
    data.chantVfx = c.value("chantVfx", "");
    data.echo = c.value("echo", 0);
    data.echoGrow = c.value("echoGrow", 0);
    data.areaVfx.clear();
    if (c.contains("areaVfx"))   // vfx と同じく、文字列1つか配列
    {
        auto& v = c["areaVfx"];
        if (v.is_array())       for (auto& s : v) data.areaVfx.push_back(s.get<std::string>());
        else if (v.is_string()) data.areaVfx.push_back(v.get<std::string>());
    }
    data.dash = c.value("dash", false);
    data.stepBack = c.value("stepBack", 0);
    data.drawBeforeDiscard = c.value("drawBeforeDiscard", false);
    data.selfDamage = c.value("selfDamage", 0);
    data.chain = c.value("chain", 0);
    data.selfHitNearEnemy = c.value("selfHitNearEnemy", 0);
    data.ifStill = c.value("ifStill", false);
    data.perCrystal = c.value("perCrystal", false);
    data.perTargetBuff = c.value("perTargetBuff", std::string());
    data.perTargetMul = c.value("perTargetMul", 0);
    data.ifTargetAll = c.value("ifTargetAll", false);
    data.manaDamage = c.value("manaDamage", false);
    data.fireChants = c.value("fireChants", false);
    data.chantMul = c.value("chantMul", 0);
    data.doubleCrystals = c.value("doubleCrystals", false);
    data.bankEnergy = c.value("bankEnergy", false);
    data.allHpMul = c.value("allHpMul", 0);
    data.needAllElements = c.value("needAllElements", false);
    data.perEnemyBuff = c.value("perEnemyBuff", std::string());
    data.crystalCost = c.value("crystalCost", 0);
    data.hastenChants = c.value("hastenChants", false);
    data.floorTurns = c.value("floorTurns", 0);
    data.crystalBonus = c.value("crystalBonus", 0);
    data.spendCrystals = c.value("spendCrystals", false);
    data.teleport = c.value("teleport", false);
    data.blockPerChant = c.value("blockPerChant", 0);
    data.preBlock = c.value("preBlock", 0);
    data.missingHpPct = c.value("missingHpPct", 0);
    data.perExhaust = c.value("perExhaust", 0);
    data.requireTag = c.value("requireTag", "");
    data.requireCount = c.value("requireCount", 1);
    data.hits = c.value("hits", 1);

    // mainEffect
    data.mainEffect.hasEffect = true;
    data.mainEffect.type = StringToCardEffectType(c["mainEffect"]["type"]);
    data.mainEffect.value = c["mainEffect"]["value"];
    data.mainEffect.duration = c["mainEffect"].value("duration", 0);
    data.mainEffect.buffType = c["mainEffect"].value("buffType", "");
    data.mainEffect.cardId = c["mainEffect"].value("cardId", "");
    data.mainEffect.trapType = c["mainEffect"].value("trapType", "");
    data.mainEffect.random = c["mainEffect"].value("random", false);
    data.mainEffect.pool = c["mainEffect"].value("pool", "");
    data.mainEffect.costThisTurn = c["mainEffect"].value("costThisTurn", -1);


    if (c.contains("onHitEffect"))
    {
        data.onHitEffect.hasEffect = true;
        data.onHitEffect.type = StringToCardEffectType(c["onHitEffect"]["type"]);
        data.onHitEffect.value = c["onHitEffect"]["value"];
        data.onHitEffect.duration = c["onHitEffect"].value("duration", 0);
        data.onHitEffect.buffType = c["onHitEffect"].value("buffType", "");
        data.onHitEffect.cardId = c["onHitEffect"].value("cardId", "");
    }
    else
    {
        data.onHitEffect.hasEffect = false;
    }

    if (c.contains("onHitEffect2"))
    {
        data.onHitEffect2.hasEffect = true;
        data.onHitEffect2.type = StringToCardEffectType(c["onHitEffect2"]["type"]);
        data.onHitEffect2.value = c["onHitEffect2"]["value"];
        data.onHitEffect2.duration = c["onHitEffect2"].value("duration", 0);
        data.onHitEffect2.buffType = c["onHitEffect2"].value("buffType", "");
    }
    else data.onHitEffect2.hasEffect = false;

    if (c.contains("onDiscardEffect"))
    {
        data.onDiscardEffect.hasEffect = true;
        data.onDiscardEffect.type = StringToCardEffectType(c["onDiscardEffect"]["type"]);
        data.onDiscardEffect.value = c["onDiscardEffect"]["value"];
        data.onDiscardEffect.cardId = c["onDiscardEffect"].value("cardId", "");
        data.onDiscardEffect.buffType = c["onDiscardEffect"].value("buffType", "");
    }
    else data.onDiscardEffect.hasEffect = false;

    if (c.contains("onBurnEffect"))
    {
        data.onBurnEffect.hasEffect = true;
        data.onBurnEffect.type = StringToCardEffectType(c["onBurnEffect"]["type"]);
        data.onBurnEffect.value = c["onBurnEffect"]["value"];
        data.onBurnEffect.cardId = c["onBurnEffect"].value("cardId", "");
        data.onBurnEffect.buffType = c["onBurnEffect"].value("buffType", "");
    }
    else data.onBurnEffect.hasEffect = false;

    if (c.contains("burnEffect"))   // このカードで燃やした1枚ごとの効果
    {
        data.burnEffect.hasEffect = true;
        data.burnEffect.type = StringToCardEffectType(c["burnEffect"]["type"]);
        data.burnEffect.value = c["burnEffect"]["value"];
        data.burnEffect.duration = c["burnEffect"].value("duration", 0);
        data.burnEffect.cardId = c["burnEffect"].value("cardId", "");
        data.burnEffect.buffType = c["burnEffect"].value("buffType", "");
    }
    else data.burnEffect.hasEffect = false;

    if (c.contains("subEffect"))
    {
        data.subEffect.hasEffect = true;
        data.subEffect.type = StringToCardEffectType(c["subEffect"]["type"]);
        data.subEffect.value = c["subEffect"]["value"];
        data.subEffect.duration = c["subEffect"].value("duration", 0);
        data.subEffect.buffType = c["subEffect"].value("buffType", "");
        data.subEffect.cardId = c["subEffect"].value("cardId", "");
        data.subEffect.random = c["subEffect"].value("random", false);
        data.subEffect.pool = c["subEffect"].value("pool", "");
        data.subEffect.costThisTurn = c["subEffect"].value("costThisTurn", -1);
    }
    else
    {
        data.subEffect.hasEffect = false;
    }

    // allEnemyEffect は upgrade の前（基本のカードの一部）
    if (c.contains("allEnemyEffect"))
    {
        data.allEnemyEffect.hasEffect = true;
        data.allEnemyEffect.value = c["allEnemyEffect"]["value"];
        data.allEnemyEffect.duration = c["allEnemyEffect"].value("duration", 0);
        data.allEnemyEffect.buffType = c["allEnemyEffect"].value("buffType", "");
    }
    else
    {
        data.allEnemyEffect.hasEffect = false;
    }

    // 基本のカードが全部できてから、強化版を作る
    hasUp = c.contains("upgrade");
    if (hasUp)
    {
        const auto& u = c["upgrade"];
        up = data;
        up.id = data.id + "+";
        up.name = data.name + L"+";

        up.cost += u.value("cost", 0);
        up.hits += u.value("hits", 0);
        up.range += u.value("range", 0);
        up.preBlock += u.value("preBlock", 0);
        up.missingHpPct += u.value("missingHpPct", 0);
        up.perExhaust += u.value("perExhaust", 0);
        up.mainEffect.value += u.value("mainValue", 0);
        up.mainEffect.duration += u.value("duration", 0);
        if (up.onHitEffect.hasEffect) up.onHitEffect.value += u.value("onHitValue", 0);
        if (up.onHitEffect.hasEffect)  up.onHitEffect.duration += u.value("onHitDuration", 0);
        if (up.onHitEffect2.hasEffect) up.onHitEffect2.duration += u.value("onHitDuration", 0);
        if (up.subEffect.hasEffect)   up.subEffect.value += u.value("subValue", 0);
        if (up.allEnemyEffect.hasEffect) up.allEnemyEffect.duration += u.value("allEnemyDuration", 0);   // 全敵への効果の持続
        if (up.cost < 0) up.cost = 0;
        up.mana += u.value("mana", 0);
        if (up.mana < 0) up.mana = 0;
        if (u.contains("rangeType"))
            up.rangeType = StringToRangeType(u["rangeType"]);
        if (u.contains("description"))
            up.description = ToWString(u["description"]);
        if (up.onDiscardEffect.hasEffect) up.onDiscardEffect.value += u.value("onDiscardValue", 0);
        if (u.contains("mainRandom")) up.mainEffect.random = u["mainRandom"];   // 焼却：強化でランダム→選べる
        if (u.contains("exhaust")) up.exhaust = u["exhaust"];                    // 閃きの刃・術：強化で廃棄が外れる
        if (up.onBurnEffect.hasEffect) up.onBurnEffect.value += u.value("onBurnValue", 0);
        if (up.burnEffect.hasEffect) up.burnEffect.value += u.value("burnValue", 0);
    }
}

void CardDataBase::Init()
{
    std::ifstream file("Assets/Data/cards.json");
    if (!file.is_open())
    {
        DebugLog(L"★ cards.json 読み込み失敗\n");
        return;
    }

    DebugLog(L"★ cards.json 読み込み成功\n");

    try
    {
        json j;
        file >> j;

        for (const auto& c : j["cards"])
        {
            CardData data, up;
            bool hasUp = false;
            ParseCard(c, data, up, hasUp);
            m_data[data.id] = data;
            if (hasUp) m_data[up.id] = up;   // 強化版（id + "+"）は ParseCard が作る


            wchar_t buf[256];
            std::swprintf(buf, std::size(buf), L"★ カード読み込み: %ls\n", data.name.c_str());
            DebugLog(buf);
        }

        DebugLog(L"★ CardDataBase 初期化完了\n");
    }
    catch (const json::exception& e)
    {
        char buf[512];
        std::snprintf(buf, std::size(buf), "★ JSONエラー: %s\n", e.what());
        DebugLog(buf);
    }
}

void CardDataBase::Reload()
{
    m_data.clear();   // 古い定義（"+"版・CRAFT含む）を全消去
    Init();           // cards.json から読み直し
}

bool CardDataBase::ParseCardText(const std::string& jsonText, CardData& base, CardData& upgraded, bool& hasUpgrade)
{
    try
    {
        hasUpgrade = false;
        ParseCard(json::parse(jsonText), base, upgraded, hasUpgrade);
        return true;
    }
    catch (const json::exception&) { return false; }
}

int CardDataBase::s_craftDiscount = 0;

// レリックの「合成カードのコスト-」が前と変わっていたら、覚えている合成カードのコストだけ計算し直す
//（データは作り直さず cost だけ上書き＝手札などが持っているポインタはそのまま使える）
void CardDataBase::SyncCraftCosts()
{
    int now = RelicManager::SumValue("craftCostDown");
    if (now == s_craftDiscount) return;
    s_craftDiscount = now;
    for (auto& [id, c] : m_data)
        if (id.rfind("CRAFT:", 0) == 0) c.cost = BuildCrafted(id).cost;
}

const CardData* CardDataBase::Get(const std::string& id)
{
    SyncCraftCosts();   // レリックで割引が変わっていたら、合成カードのコストを合わせる
    auto it = m_data.find(id);
    if (it != m_data.end()) return &it->second;

    if (id.rfind("CRAFT:", 0) == 0)
    {
        m_data[id] = BuildCrafted(id);
        return &m_data[id];
    }
    return nullptr;
}

static void applyEntry(CardData& c, const MaterialDef& m, const std::string& baseType)
{
    const MatEntry* e = m.entryFor(baseType);
    if (!e) return;
    if (!e->vfx.empty()) c.vfx.push_back(e->vfx);
    CardEffectType et = StringToCardEffectType(e->type);

    if (e->slot == "amplifyMain") c.mainEffect.value += e->value;
    else if (e->slot == "hits")   c.hits += e->value;
    else if (e->slot == "main")
    {
        c.mainEffect.hasEffect = true; c.mainEffect.type = et;
        c.mainEffect.value = e->value; c.mainEffect.duration = e->duration; c.mainEffect.buffType = e->buffType;
    }
    else if (e->slot == "sub")   // 同じ種類なら加算 → 空いている枠へ（2枠まで）→ 両方埋まっていたら1つ目に加算
    {
        for (CardEffectData* s : { &c.subEffect, &c.subEffect2 })
            if (s->hasEffect && s->type == et && s->buffType == e->buffType)
            { s->value += e->value; s->duration += e->duration; return; }
        CardEffectData* s = !c.subEffect.hasEffect ? &c.subEffect : (!c.subEffect2.hasEffect ? &c.subEffect2 : nullptr);
        if (!s) { c.subEffect.value += e->value; return; }
        s->hasEffect = true; s->type = et; s->value = e->value; s->duration = e->duration; s->buffType = e->buffType;
    }
    else if (e->slot == "onHit")
    {
        if (c.onHitEffect.hasEffect && c.onHitEffect.type == et && c.onHitEffect.buffType == e->buffType)
        {
            c.onHitEffect.value += e->value; c.onHitEffect.duration += e->duration; return;
        }
        if (c.onHitEffect2.hasEffect && c.onHitEffect2.type == et && c.onHitEffect2.buffType == e->buffType)
        {
            c.onHitEffect2.value += e->value; c.onHitEffect2.duration += e->duration; return;
        }
        CardEffectData* slot = !c.onHitEffect.hasEffect ? &c.onHitEffect
            : (!c.onHitEffect2.hasEffect ? &c.onHitEffect2 : nullptr);
        if (!slot) { c.onHitEffect.value += e->value; return; }   // 両方埋→値だけ加算
        slot->hasEffect = true; slot->type = et;
        slot->value = e->value; slot->duration = e->duration; slot->buffType = e->buffType;
    }
    else if (e->slot == "pierce")   c.pierce = true;
    else if (e->slot == "dash") {
        c.dash = true;
        if (c.rangeType == RangeType::Adjacent) c.rangeType = RangeType::Cross; // 近接→直線dash化
        c.range += e->value;                    // 突進距離
    }
    else if (e->slot == "range") {
        if (c.rangeType == RangeType::Adjacent) { c.rangeType = RangeType::Area; c.range = 1; } // 近接→範囲化
        c.range += e->value;                    // 範囲/射程+
    }
    else if (e->slot == "exhaust") { c.exhaust = true; c.mainEffect.value += e->value; }
    else if (e->slot == "reckless") { c.mainEffect.value += e->value; c.selfDamage += e->duration; }
    // none / onArrival は据え置き
}

CardData CardDataBase::BuildCrafted(const std::string& id)
{
    // "CRAFT:core|m1|m2" を分解
    std::string body = id.substr(6);
    std::vector<std::string> parts;
    size_t pos = 0, bar;
    while ((bar = body.find('|', pos)) != std::string::npos) {
        parts.push_back(body.substr(pos, bar - pos)); pos = bar + 1;
    }
    parts.push_back(body.substr(pos));

    const BaseDef* base = parts.empty() ? nullptr : MaterialDataBase::GetBase(parts[0]);
    if (!base) { CardData c; c.id = id; return c; }

    std::vector<const MaterialDef*> mats;
    for (size_t i = 1; i < parts.size(); i++)
        mats.push_back(MaterialDataBase::GetMaterial(parts[i]));   // 見つからない素材は nullptr（計算本体で飛ばす）
    return BuildCraftedFrom(id, *base, mats);
}

CardData CardDataBase::BuildCraftedFrom(const std::string& id, const BaseDef& baseDef, const std::vector<const MaterialDef*>& mats)
{
    CardData c;
    c.id = id;
    const BaseDef* base = &baseDef;

    c.type = StringToCardType(base->type);
    c.rangeType = StringToRangeType(base->rangeType);
    c.range = base->range;
    c.cost = base->cost;
    c.mainEffect.hasEffect = true;
    c.mainEffect.type = StringToCardEffectType(base->mainType);
    c.mainEffect.value = base->mainValue;
    if (!base->vfx.empty()) c.vfx.push_back(base->vfx);

    std::wstring nm = ToWString(base->name);
    std::wstring tags;

    for (const MaterialDef* m : mats) {
        if (!m) continue;
        c.cost += m->cost;
        applyEntry(c, *m, base->type);
        if (!m->vfx.empty()) c.vfx.push_back(m->vfx);
        if (!tags.empty()) tags += L"・";
        tags += ToWString(m->tag);
    }
    // 「付いている効果すべて+」は最後にまとめて（選ぶ順番に関係なく、全部の素材の効果に効く）
    for (const MaterialDef* m : mats)
        if (const MatEntry* e = m ? m->entryFor(base->type) : nullptr; e && e->slot == "amplifyAll")
            for (CardEffectData* fx : { &c.mainEffect, &c.subEffect, &c.subEffect2, &c.onHitEffect, &c.onHitEffect2 })
                if (fx->hasEffect && fx->value > 0) fx->value += e->value;
    if (!tags.empty()) nm += L"【" + tags + L"】";
    c.cost -= RelicManager::SumValue("craftCostDown");
    if (c.cost < 0) c.cost = 0;
    c.name = nm;

    // 効果を具体的な文言にするヘルパー
    auto fxText = [](const CardEffectData& e) -> std::wstring
        {
            switch (e.type)
            {
            case CardEffectType::Damage:     return std::to_wstring(e.value) + L"ダメージ";
            case CardEffectType::Block:      return L"ブロック+" + std::to_wstring(e.value);
            case CardEffectType::Draw:       return L"ドロー" + std::to_wstring(e.value);
            case CardEffectType::AddEnergy:  return L"エナジー+" + std::to_wstring(e.value);
            case CardEffectType::Heal:       return L"回復" + std::to_wstring(e.value);
            case CardEffectType::Knockback:  return L"ノックバック";
            case CardEffectType::Pull:       return L"引き寄せ";
            case CardEffectType::Engrave:    return L"信仰" + std::to_wstring(e.value);
            case CardEffectType::ApplyBuff:
            case CardEffectType::ApplyDebuff:
            {
                std::wstring nm = BuffInfo::Get(StringToBuffType(e.buffType)).name;
                return (e.value > 0) ? nm + std::to_wstring(e.value) : nm;
            }
            default: return L"効果";
            }
        };

    // 説明生成
    std::wstring hitSuffix = (c.hits > 1) ? (L"×" + std::to_wstring(c.hits)) : L"";
    switch (c.mainEffect.type)
    {
    case CardEffectType::Damage:    c.description = L"{value}ダメージ" + hitSuffix; break;
    case CardEffectType::Block:     c.description = L"{value}ブロック"; break;
    case CardEffectType::ApplyBuff: c.description = fxText(c.mainEffect); break;
    default:                        c.description = L"特殊カード"; break;
    }
    if (c.pierce)         c.description += L" / 貫通";
    if (c.dash)           c.description += L" / 移動";
    if (c.exhaust)        c.description += L" / 消耗";
    if (c.selfDamage > 0) c.description += L" / 自傷" + std::to_wstring(c.selfDamage);
    if (c.subEffect.hasEffect)   c.description += L" / " + fxText(c.subEffect);
    if (c.subEffect2.hasEffect)  c.description += L" / " + fxText(c.subEffect2);
    if (c.onHitEffect.hasEffect) c.description += L" / 命中時" + fxText(c.onHitEffect);
    return c;
}

std::vector<std::string> CardDataBase::RewardPool()
{
    return RewardPoolFor(PlayerDataManager::GetData().character);
}

std::vector<std::string> CardDataBase::RewardPoolFor(const std::string& ch)
{
    std::vector<std::string> v;
    for (auto& kv : m_data)
    {
        const std::string& id = kv.first;
        if (!id.empty() && id.back() == '+') continue;   // 強化版は除外
        if (id.rfind("CRAFT:", 0) == 0) continue;         // 合成カード除外
        if (kv.second.generated) continue;                // 生成専用除外
        if (kv.second.starter && kv.second.type != CardType::Move) continue;   // 初期カード(移動以外)を除外
        if (!ForCharacter(kv.second, ch)) continue;                            // 今のキャラが使えないカードを除外
        v.push_back(id);
    }

    return v;
}

// そのキャラが使えるカードか（chars が空＝剣士だけ）
bool CardDataBase::ForCharacter(const CardData& d, const std::string& ch)
{
    if (!d.chars.empty()) return std::find(d.chars.begin(), d.chars.end(), ch) != d.chars.end();
    if (ch == "knight") return true;   // chars が空＝剣士のカード
    // 剣士のカードのうち、そのキャラと共有する種類・タグ（characters.json の sharedTypes / sharedTags）
    const CharacterDef& c = CharacterDataBase::Get(ch);
    if (std::find(c.sharedIds.begin(), c.sharedIds.end(), d.id) != c.sharedIds.end()) return true;   // 1枚ずつ選んだ共有
    for (auto& t : d.tags)   // 外すタグ（剣士の軸のカードは、移動・捨てるでも出さない）
        if (std::find(c.excludeTags.begin(), c.excludeTags.end(), t) != c.excludeTags.end()) return false;
    if (std::find(c.sharedTypes.begin(), c.sharedTypes.end(), d.type) != c.sharedTypes.end()) return true;
    for (auto& t : d.tags)
        if (std::find(c.sharedTags.begin(), c.sharedTags.end(), t) != c.sharedTags.end()) return true;
    return false;
}

// 報酬に出るカードからランダムに1枚。type＝"Attack" など（空なら種類を問わない）。exclude と同じカード・状態異常・呪い・初期カードは除く
// 変容・閃きの刃・閃きの術で共通
std::string CardDataBase::RandomPoolCard(const std::string& exclude, const std::string& type)
{
    std::string ex = exclude;
    if (!ex.empty() && ex.back() == '+') ex.pop_back();
    std::vector<std::string> v;
    for (auto& id : RewardPool())
    {
        const CardData* c = Get(id);
        if (!c || id == ex) continue;                                                  // 元と同じカードは出さない
        if (c->type == CardType::Status || c->type == CardType::Curse) continue;      // 状態異常・呪いは出さない
        if (c->starter) continue;                                                      // 初期カード（基本の移動など）は出さない
        if (!type.empty() && c->type != StringToCardType(type)) continue;             // 種類で絞る
        v.push_back(id);
    }
    if (v.empty()) return "";
    return v[rand() % (int)v.size()];
}

std::string CardDataBase::RandomCard()
{
    auto pool = RewardPool();
    if (pool.empty()) return "";
    return pool[rand() % (int)pool.size()];
}

static int RarityBaseWeight(CardRarity r, bool rareBias)
{
    if (rareBias)
        return (r == CardRarity::Rare) ? 12 : (r == CardRarity::Uncommon) ? 6 : 1;
    return (r == CardRarity::Rare) ? 0 : (r == CardRarity::Uncommon) ? 3 : 10;
}

std::vector<std::string> CardDataBase::PickRewardCards(int count, bool rareBias,
    const std::vector<std::string>& deck, bool rareOnly, bool upgradableOnly)
{
    const CharacterDef& ch = CharacterDataBase::Get(PlayerDataManager::GetData().character);
    // デッキのタグ枚数を集計
    std::unordered_map<std::string, int> tagCounts;
    for (const auto& id : deck)
    {
        const CardData* c = Get(id);
        if (!c) continue;
        for (const auto& t : c->tags) if (t != ch.lifelineTag) tagCounts[t]++;   // 吸収は軸として数えない
    }
    // 軸のレリック（タグ付き）は、1個でその軸のカード2枚分と数える
    const int RELIC_TAG_CARDS = 2;
    for (const auto& t : RelicManager::OwnedTags()) tagCounts[t] += RELIC_TAG_CARDS;

    const float K = 0.5f;   // タグ1枚あたりの出やすさ係数

    struct WC { std::string id; float w; };
    std::vector<WC> pool;
    for (const auto& id : RewardPool())
    {
        const CardData* c = Get(id);
        if (!c) continue;
        if (rareOnly && c->rarity != CardRarity::Rare) continue;      // レアのみ
        if (upgradableOnly && !Get(id + "+")) continue;               // 強化版がある札のみ
        if (!c->requireTag.empty())   // 軸のカードが一定枚数ないと出ない（吸血斬：自傷軸のデッキだけ）
        {
            auto it = tagCounts.find(c->requireTag);
            if (it == tagCounts.end() || it->second < c->requireCount) continue;
        }
        int aff = 0;
        for (const auto& t : c->tags)
        {
            auto it = tagCounts.find(t);
            if (it != tagCounts.end() && it->second > aff) aff = it->second;
        }
        float w = RarityBaseWeight(c->rarity, rareBias) * (1.0f + K * aff);
        pool.push_back({ id, w });
    }

    // 重み付き・重複なしで count 枚
    std::vector<std::string> result;
    for (int n = 0; n < count && !pool.empty(); ++n)
    {
        float total = 0.0f;
        for (const auto& p : pool) total += p.w;

        float roll = Random::Unit() * total;
        int picked = 0;
        for (int i = 0; i < (int)pool.size(); ++i)
        {
            roll -= pool[i].w;
            if (roll <= 0.0f) { picked = i; break; }
        }
        result.push_back(pool[picked].id);
        pool.erase(pool.begin() + picked);
    }

    // 吸収のカード（どの軸にも要る）：報酬に1枚もなければ、lifelineChance の確率で最後の1枚を入れかえる（レアの重みはそのまま）
    auto isLife = [&](const std::string& id) { const CardData* c = Get(id); return c && std::find(c->tags.begin(), c->tags.end(), ch.lifelineTag) != c->tags.end(); };
    if (!ch.lifelineTag.empty() && !rareOnly && result.size() >= 2
        && std::none_of(result.begin(), result.end(), isLife) && Random::Unit() < ch.lifelineChance)
    {
        float total = 0.0f;
        for (const auto& p : pool) if (isLife(p.id)) total += (float)RarityBaseWeight(Get(p.id)->rarity, rareBias);
        float roll = Random::Unit() * total;
        for (const auto& p : pool)
        {
            if (!isLife(p.id)) continue;
            roll -= (float)RarityBaseWeight(Get(p.id)->rarity, rareBias);
            if (roll <= 0.0f && total > 0.0f) { result.back() = p.id; break; }
        }
    }
    return result;
}