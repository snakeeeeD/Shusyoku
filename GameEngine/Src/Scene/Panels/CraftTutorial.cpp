#include "CraftTutorial.h"
#include "RewardListPanel.h"
#include "ItemPanel.h"
#include "PlayerDataManager.h"
#include <algorithm>

namespace
{
    enum class Goal { TakeRewards, OpenItems, OpenCraft, PickCore, AddModA, AddModB, Craft };
    struct Step { const wchar_t* text; const wchar_t* note; Goal goal; };   // note＝何のための操作か（指示の下に出す）

    // 手順の表。増やす時は1行足す（できたかの判定は Update、照らす場所は Spots の switch に1つずつ）
    const Step STEPS[] = {
        { L"報酬の「斬核」「剣の破片」「鉄片」を受け取ろう", L"コア（カードの土台）と素材を組み合わせると、新しいカードが作れる", Goal::TakeRewards },
        { L"上の帯の「アイテム」を開こう",                   L"持っているコアと素材は、ここで見られる",                           Goal::OpenItems },
        { L"「合成する」を押そう",                           L"コアと素材を組み合わせる画面へ",                                   Goal::OpenCraft },
        { L"コアの「斬核」を選ぼう",                         L"コア＝カードの土台。斬核は3ダメージのアタック（上の枠に入る）",     Goal::PickCore },
        { L"素材の「剣の破片」を入れよう",                   L"素材＝コアに足す効果。剣の破片はダメージ+5",                       Goal::AddModA },
        { L"素材の「鉄片」を入れよう",                       L"鉄片はブロック+4。入れられる素材の数は、コアの枠の数まで",           Goal::AddModB },
        { L"「合成する」でカードを作ろう",                   L"8ダメージ＋ブロック4のカードが、デッキに加わる",                     Goal::Craft },
    };
    constexpr int STEP_N = (int)(sizeof(STEPS) / sizeof(STEPS[0]));

    bool HasRewardRow(const char* id)
    {
        for (auto& r : PlayerDataManager::GetData().rewards) if (r.id == id) return true;
        return false;
    }
    bool HasMod(const ItemPanel& items, const char* id)
    {
        const auto& m = items.Mods();
        return std::find(m.begin(), m.end(), id) != m.end();
    }
}

void CraftTutorial::Start()
{
    m_made = false;
    m_guide.Start(STEP_N);
}

void CraftTutorial::Update(float dt, const ItemPanel& items)
{
    const int i = m_guide.Step();
    if (i >= 0 && i < STEP_N)
    {
        bool done = false;
        switch (STEPS[i].goal)
        {
        case Goal::TakeRewards: done = !HasRewardRow(CORE) && !HasRewardRow(MOD_A) && !HasRewardRow(MOD_B); break;
        case Goal::OpenItems:   done = items.IsInventory() || items.IsCraft(); break;
        case Goal::OpenCraft:   done = items.IsCraft(); break;
        case Goal::PickCore:    done = items.IsCraft() && items.SelectedCore() == CORE; break;
        case Goal::AddModA:     done = items.IsCraft() && HasMod(items, MOD_A); break;
        case Goal::AddModB:     done = items.IsCraft() && HasMod(items, MOD_B); break;
        case Goal::Craft:       done = m_made; break;
        }
        if (done) m_guide.Pass();   // OK を見せている間は何もしない
    }
    m_guide.Update(dt);
}

std::vector<URect> CraftTutorial::Spots(const RewardListPanel& rewards, const ItemPanel& items, const URect& itemsBtn, bool clickable) const
{
    std::vector<URect> s;
    const int i = m_guide.Step();
    if (i < 0 || i >= STEP_N) return s;
    URect r;
    auto dest = [&](int slot) { if (!clickable && items.IsCraft()) s.push_back(items.SlotRect(slot)); };   // 選んだ物が入る上の枠（押させない）
    switch (STEPS[i].goal)
    {
    case Goal::TakeRewards:
        for (const char* id : { CORE, MOD_A, MOD_B }) if (rewards.RowRectOf(id, r)) s.push_back(r);
        break;
    case Goal::OpenItems: s.push_back(itemsBtn); break;
    case Goal::OpenCraft: if (items.IsInventory()) s.push_back(items.CraftButtonRect()); break;
    case Goal::PickCore:  if (items.CoreRect(CORE, r)) s.push_back(r);  dest(0); break;
    case Goal::AddModA:   if (items.ModRect(MOD_A, r)) s.push_back(r); dest(1); break;
    case Goal::AddModB:   if (items.ModRect(MOD_B, r)) s.push_back(r); dest(2); break;
    case Goal::Craft:     if (items.IsCraft()) s.push_back(items.CraftButtonRect()); break;
    }
    return s;
}

bool CraftTutorial::AllowsClick(POINT p, const std::vector<URect>& clickSpots) const
{
    return !m_guide.ShowingOk() && m_guide.InSpots(p, clickSpots);
}

void CraftTutorial::Draw(UiContext& ui, const std::vector<URect>& spots, const std::vector<URect>& clickSpots) const
{
    const int i = m_guide.Step();
    if (i < 0 || i >= STEP_N) return;
    ActionGuide::Demo d;
    if (!clickSpots.empty())   // 手本：押す所（最初の1つ）を押す
    {
        const URect& s = clickSpots.front();
        d.on = true;
        d.to = DirectX::XMFLOAT2(s.x + s.w * 0.5f, s.y + s.h * 0.5f);
        d.from = DirectX::XMFLOAT2(d.to.x + 70.0f, d.to.y + 60.0f);
    }
    m_guide.Draw(ui, STEPS[i].text, spots, true, d, nullptr, STEPS[i].note);
}
