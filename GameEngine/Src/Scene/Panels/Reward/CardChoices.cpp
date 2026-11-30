#include "CardChoices.h"
#include "CardDataBase.h"
#include "PlayerDataManager.h"
#include "RelicManager.h"
#include <algorithm>

std::vector<std::string> CardChoices::Make(const std::string& mode)
{
    const int COUNT = 3 + RelicManager::SumValue("rewardChoices");   // 四つ葉の栞
    auto& pd = PlayerDataManager::GetData();
    if (mode == "rare") return CardDataBase::PickRewardCards(COUNT, true, pd.deck, /*rareOnly*/true);
    if (mode == "upgraded")
    {
        std::vector<std::string> c = CardDataBase::PickRewardCards(COUNT, false, pd.deck, false, /*upgradableOnly*/true);
        for (auto& id : c)
            if (CardDataBase::Get(id + "+")) id += "+";
        return c;
    }
    bool rare = pd.rewardRare || RelicManager::HasKind("rewardRare");
    pd.rewardRare = false;
    return CardDataBase::PickRewardCards(COUNT, rare, pd.deck);
}

std::vector<std::string> CardChoices::Reroll(const std::string& mode, const std::vector<std::string>& old)
{
    std::vector<std::string> c;
    for (int t = 0; t < 12; t++)   // 重ならない組が出るまで（出なければ最後の組）
    {
        c = Make(mode);
        bool same = false;
        for (auto& id : c) if (std::find(old.begin(), old.end(), id) != old.end()) same = true;
        if (!same) break;
    }
    return c;
}
