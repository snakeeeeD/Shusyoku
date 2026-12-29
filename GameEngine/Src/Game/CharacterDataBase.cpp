#include "CharacterDataBase.h"
#include "TextConv.h"
#include "DebugLog.h"
#include "GameUtils.h"   // StringToCardType
#include <fstream>
#include <nlohmann/json.hpp>
using json = nlohmann::json;

namespace
{
    std::vector<CharacterDef> s_chars;

    // json が読めなかった時の剣士（ゲームが止まらないように）
    CharacterDef FallbackKnight()
    {
        CharacterDef d;
        d.id = "knight"; d.name = L"剣士"; d.maxHp = 50;
        d.deck = { "ATK_strike", "ATK_strike", "ATK_strike", "ATK_Spin Slash",
                   "SKL_defend", "SKL_defend", "SKL_defend", "SKL_defend",
                   "MOV_move", "MOV_move", "MOV_dash" };
        return d;
    }
}

void CharacterDataBase::Load(const std::string& path)
{
    s_chars.clear();
    std::ifstream file(path);
    if (file.is_open())
    {
        try
        {
            json j; file >> j;
            for (auto& c : j["characters"])
            {
                CharacterDef d;
                d.id = c.value("id", std::string());
                d.name = ToWString(c.value("name", std::string()));
                d.maxHp = c.value("maxHp", 50);
                d.deck = c.value("deck", std::vector<std::string>{});
                d.manaReturnPct = c.value("manaReturnPct", 0);
                d.sprite = c.value("sprite", std::string("player"));
                for (auto& t : c.value("sharedTypes", std::vector<std::string>{})) d.sharedTypes.push_back(StringToCardType(t));
                d.sharedTags = c.value("sharedTags", std::vector<std::string>{});
                d.sharedIds = c.value("sharedIds", std::vector<std::string>{});
                d.excludeTags = c.value("excludeTags", std::vector<std::string>{});
                d.lifelineTag = c.value("lifelineTag", std::string());
                d.lifelineChance = c.value("lifelineChance", 0.0f);
                if (!d.id.empty()) s_chars.push_back(std::move(d));
            }
        }
        catch (const json::exception& e) { DebugLog((std::string("characters.json: ") + e.what() + "\n").c_str()); }
    }
    if (s_chars.empty()) s_chars.push_back(FallbackKnight());
}

const CharacterDef& CharacterDataBase::Get(const std::string& id)
{
    for (auto& c : s_chars) if (c.id == id) return c;
    return s_chars.front();
}
