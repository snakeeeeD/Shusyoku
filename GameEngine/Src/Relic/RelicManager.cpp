#include "RelicManager.h"
#include "PlayerDataManager.h"
#include "TextureManager.h"

#include <fstream>
#include <algorithm>
#include <windows.h>
#include <vector>
#include <cstdlib>

#include <nlohmann/json.hpp>
using json = nlohmann::json;

std::unordered_map<std::string, RelicDef> RelicManager::s_defs;
std::unordered_map<std::string, unsigned long long> RelicManager::s_firedAt;


void RelicManager::Load(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) { OutputDebugStringA("[Relic] file not found\n"); return; }
    try {
        json j; f >> j;
        for (auto& r : j["relics"]) {
            RelicDef d;
            d.id = r["id"]; d.name = r.value("name", "");
            d.desc = r.value("desc", ""); d.kind = r.value("kind", "");
            d.param = r.value("param", "");
            d.value = r.value("value", 0);
            d.count = r.value("count", 0);
            d.effect = r.value("effect", "block");
            d.perTurn = r.value("perTurn", false);
            d.rarity = r.value("rarity", "common");
            d.icon = r.value("icon", "");
            if (r.contains("tags")) d.tags = r["tags"].get<std::vector<std::string>>();
            if (r.contains("extra"))
                for (auto& e : r["extra"]) d.extra.push_back({ e.value("kind", ""), e.value("value", 0), e.value("param", "") });
            s_defs[d.id] = d;
        }
        char buf[64]; sprintf_s(buf, "[Relic] loaded %d\n", (int)s_defs.size());
        OutputDebugStringA(buf);
    }
    catch (const std::exception& e) {
        OutputDebugStringA("[Relic] parse error: "); OutputDebugStringA(e.what()); OutputDebugStringA("\n");
    }
}

void RelicManager::Reload(const std::string& path)
{
    s_defs.clear();
    Load(path);
}

void RelicManager::LoadIcons()
{
    std::vector<TextureManager::TextureFile> files;
    for (auto& kv : s_defs)
    {
        const std::string& icon = kv.second.icon;
        if (icon.empty() || TextureManager::Get(icon)) continue;
        files.push_back({ icon, L"Assets/UI/" + std::wstring(icon.begin(), icon.end()) + L".png" });   // アイコン名は英数字のみ
    }
    TextureManager::LoadMany(files);   // まとめて読む（複数のコアで同時に）
}

DirectX::XMFLOAT4 RelicManager::RarityColor(const std::string& r)
{
    if (r == "uncommon") return { 0.2f, 0.6f, 0.9f, 1 };
    if (r == "rare")     return { 0.95f, 0.8f, 0.2f, 1 };
    if (r == "boss")     return { 0.9f, 0.3f, 0.3f, 1 };
    if (r == "event")    return { 0.3f, 0.8f, 0.4f, 1 };
    if (r == "shop")     return { 0.7f, 0.4f, 0.9f, 1 };
    if (r == "starter")  return { 1.0f, 0.55f, 0.75f, 1 };   // ピンク（最初のレリック・旅立ちの軸のレリック）
    return { 0.85f, 0.85f, 0.88f, 1 };   // common（明るい銀色）
}

const RelicDef* RelicManager::Get(const std::string& id) {
    auto it = s_defs.find(id); return it != s_defs.end() ? &it->second : nullptr;
}

bool RelicManager::Owns(const std::string& id) {
    auto& v = PlayerDataManager::GetData().relics;
    return std::find(v.begin(), v.end(), id) != v.end();
}

int RelicManager::SumValue(const std::string& kind) {
    int sum = 0;
    for (auto& id : PlayerDataManager::GetData().relics)
        if (auto d = Get(id)) sum += d->ValueOf(kind);   // 追加効果（代償）も合算
    return sum;
}
std::vector<std::string> RelicManager::OwnedTags() {
    std::vector<std::string> v;
    for (auto& id : PlayerDataManager::GetData().relics)
        if (auto d = Get(id)) v.insert(v.end(), d->tags.begin(), d->tags.end());
    return v;
}

std::vector<const RelicDef*> RelicManager::OwnedByKind(const std::string& kind) {
    std::vector<const RelicDef*> out;
    for (auto& id : PlayerDataManager::GetData().relics) {
        auto it = s_defs.find(id);
        if (it != s_defs.end() && it->second.kind == kind) out.push_back(&it->second);
    }
    return out;
}

bool RelicManager::HasKind(const std::string& kind) {
    for (auto& id : PlayerDataManager::GetData().relics)
        if (auto d = Get(id)) if (d->Has(kind)) return true;
    return false;
}

std::string RelicManager::RandomUnowned(const std::string& tier)
{
    std::vector<std::string> pool;
    for (auto& kv : s_defs)
        if (!Owns(kv.first) && (tier.empty() || kv.second.rarity == tier))
            pool.push_back(kv.first);
    if (pool.empty()) return "";
    return pool[rand() % pool.size()];
}

std::vector<std::string> RelicManager::RandomUnownedMany(const std::string& tier, int n)
{
    std::vector<std::string> pool;
    for (auto& kv : s_defs)
        if (!Owns(kv.first) && kv.second.rarity == tier) pool.push_back(kv.first);
    for (int i = (int)pool.size() - 1; i > 0; i--) std::swap(pool[i], pool[rand() % (i + 1)]);   // シャッフル
    if ((int)pool.size() > n) pool.resize(n);
    return pool;
}

std::string RelicManager::RandomDrop()   // レア度を先に確率で決めて、その中から選ぶ（common 70%・uncommon 25%・rare 5%）
{
    struct W { const char* t; int w; }; W tiers[] = { {"common",70},{"uncommon",25},{"rare",5} };
    int roll = rand() % 100, k = 0;
    for (int acc = 0; k < 2; k++) { acc += tiers[k].w; if (roll < acc) break; }
    for (int n = 0; n < 3; n++)   // そのレア度を全部持っていたら、別のレア度から
    {
        std::string id = RandomUnowned(tiers[(k + n) % 3].t);
        if (!id.empty()) return id;
    }
    return "";
}

std::vector<std::string> RelicManager::ShopPool()
{
    std::vector<std::string> pool;
    for (auto& kv : s_defs)
    {
        if (Owns(kv.first)) continue;
        const std::string& r = kv.second.rarity;
        if (r == "boss" || r == "event" || r == "starter") continue;   // ショップでは売らない（最初のレリック・旅立ちの軸のレリックも）
        pool.push_back(kv.first);
    }
    return pool;
}

std::vector<std::string> RelicManager::AllIds()
{
    std::vector<std::string> v;
    for (auto& kv : s_defs) v.push_back(kv.first);
    return v;
}

static std::vector<RelicManager::Fired> s_firedList;

void RelicManager::NotifyFired(const std::string& id, float delay, bool label)
{
    s_firedAt[id] = GetTickCount64() + (unsigned long long)(delay * 1000.0f);
    s_firedList.push_back({ id, delay, label });
}

void RelicManager::NotifyKind(const std::string& kind, float delay, bool label)
{
    for (auto& id : PlayerDataManager::GetData().relics)
        if (auto d = Get(id); d && d->Has(kind)) NotifyFired(id, delay, label);
}

std::vector<RelicManager::Fired> RelicManager::TakeFired()
{
    std::vector<Fired> v;
    v.swap(s_firedList);
    return v;
}

float RelicManager::FiredAge(const std::string& id)
{
    auto it = s_firedAt.find(id);
    unsigned long long now = GetTickCount64();
    return (it == s_firedAt.end() || now < it->second) ? -1.0f : (now - it->second) / 1000.0f;
}

int RelicManager::BarPerRow(int screenW)
{
    const float W = 48.0f, GAP = 4.0f, X0 = 10.0f;
    int per = (int)((screenW - X0) / (W + GAP));
    return per < 1 ? 1 : per;
}

float RelicManager::BarExtraHeight(int screenW)
{
    int n = (int)PlayerDataManager::GetData().relics.size();
    if (n <= 0) return 0.0f;
    int per = BarPerRow(screenW);
    int rows = (n + per - 1) / per;
    const float ROWH = 38.0f;   // h(34)+間隔(4)
    return (rows > 1) ? (rows - 1) * ROWH : 0.0f;
}

float RelicManager::BarTotalHeight(int screenW)
{
    int n = (int)PlayerDataManager::GetData().relics.size();
    int per = BarPerRow(screenW);
    int rows = (n > 0) ? (n + per - 1) / per : 0;
    if (rows < 1) rows = 1;      // 初期から最低1行分は下げる
    return rows * 38.0f;         // h(34)+間隔(4)
}