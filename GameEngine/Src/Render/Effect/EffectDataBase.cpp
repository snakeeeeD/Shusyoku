#include "EffectDataBase.h"
#include <cstdlib>
#include "EffectKinds.h"
#include "Se.h"
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

std::unordered_map<std::string, EffectDef> EffectDataBase::s_effects;
std::unordered_map<std::string, FxMaterial> EffectDataBase::s_materials;

void EffectDataBase::Load(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open()) return;
    LoadText(std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()));
}

void EffectDataBase::LoadText(const std::string& text)
{
    json j = json::parse(text);

    for (auto& e : j["effects"])
    {
        EffectDef def;
        def.id = e["id"];
        def.then = e.value("then", "");
        def.thenDelay = e.value("thenDelay", 0.0f);
        def.shake = e.value("shake", 0.0f);
        def.randomSide = e.value("randomSide", false);
        def.glow = e.value("glow", 1.0f);
        if (e.contains("light") && e["light"].is_array())
            for (int i = 0; i < 6 && i < (int)e["light"].size(); i++) def.light[i] = e["light"][i].get<float>();
        def.seVol = e.value("seVol", 1.0f);
        if (e.contains("se") && e["se"].is_array())     // 複数：出すたびにランダム
            for (auto& s : e["se"]) def.seList.push_back(s.get<std::string>());
        else
            def.se = e.value("se", "");                 // sound effect file in Assets/Sound/se/
        if (!def.se.empty()) Audio::SetSeVolume(Se::Path(def.se), def.seVol);
        for (auto& s : def.seList) Audio::SetSeVolume(Se::Path(s), def.seVol);
        // 部品：今までの "bursts" "sheets" は、それぞれ "burst" "sheet" の種類の並び。新しい種類は "parts" に "type" を付けて書く
        auto addParts = [&](const char* key, const std::string& fixedType)
        {
            if (!e.contains(key)) return;
            for (auto& p : e[key])
            {
                std::string type = fixedType.empty() ? p.value("type", "") : fixedType;
                if (auto d = EffectKinds::Load(type, p)) def.parts.push_back(std::move(d));
            }
        };
        addParts("bursts", "burst");
        addParts("sheets", "sheet");
        addParts("parts", "");
        std::string id = def.id;
        s_effects[id] = std::move(def);
    }
    // エフェクト用シェーダーの材質（形・ノイズ・色の帯と、消え方などの数字）
    if (j.contains("materials"))
        for (auto& [id, m] : j["materials"].items())
        {
            FxMaterial fm;
            fm.shape = m.value("shape", ""); fm.noise = m.value("noise", ""); fm.ramp = m.value("ramp", "");
            fm.erodeStart = m.value("erodeStart", 0.5f); fm.erodeEnd = m.value("erodeEnd", 1.0f);
            fm.glow = m.value("glow", 1.0f); fm.noiseScale = m.value("noiseScale", 1.0f);
            if (m.contains("scroll")) fm.scroll = XMFLOAT2(m["scroll"][0], m["scroll"][1]);
            fm.additive = m.value("additive", false);
            fm.appear = m.value("appear", 0.0f);
            s_materials[id] = fm;
        }
}

// 鳴らす音を選ぶ：複数あればランダム（直前と同じものは避ける）、1つならそれ
const std::string& EffectDef::PickSe() const
{
    if (seList.empty()) return se;
    int n = (int)seList.size();
    int k = rand() % n;
    if (n > 1 && k == lastSe) k = (k + 1 + rand() % (n - 1)) % n;
    lastSe = k;
    return seList[k];
}

const EffectDef* EffectDataBase::Get(const std::string& id)
{
    auto it = s_effects.find(id);
    return it != s_effects.end() ? &it->second : nullptr;
}

const FxMaterial* EffectDataBase::GetMaterial(const std::string& id)
{
    auto it = s_materials.find(id);
    return it != s_materials.end() ? &it->second : nullptr;
}
