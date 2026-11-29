#include "CardChoices.h"
#include "CardDataBase.h"
#include "PlayerDataManager.h"
#include "RelicManager.h"

std::vector<std::string> CardChoices::Make(const std::string& mode)
{
    const int COUNT = 3;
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
