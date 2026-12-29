#include "RunDebug.h"

#ifdef _DEBUG

#include "FieldMap.h"
#include "PlayerDataManager.h"
#include "EventDataBase.h"
#include "MaterialDataBase.h"
#include "RunSetup.h"
#include "QuickPlay.h"
#include "EditorHub.h"
#include "CardDataBase.h"
#include "External/imgui/imgui.h"
#include <set>
#include <algorithm>

void RunDebug::Draw(const std::function<void(SceneType)>& changeScene)
{
    auto& pd = PlayerDataManager::GetData();
    ImGui::InputInt("Steps", &pd.fieldSteps);
    ImGui::Checkbox("Free Move (teleport)", &FieldMap::g_freeMove);
    ImGui::Text("Overflow: %d", FieldMap::Overflow());

    ImGui::Separator();
    ImGui::Text("Events (click to open)");
    if (EditorHub::IsOpenEventPending()) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), u8"待機中：報酬の窓を閉じるか、ゲームを始めると開く");
    for (const auto& id : EventDataBase::AllIds())
        if (ImGui::Button(id.c_str()))
            EditorHub::RequestOpenEvent(id);   // 今の画面の上に試しに開く（終わったら元の画面に戻る）

    ImGui::Separator();
    ImGui::Text("Jump to Layer (test)");
    ImGui::BeginDisabled(QuickPlay::Active());   // クイックプレイにはマップが無い
    {
        static int archetype = 0;
        const char* tags[] = { "Strike", "Poison", "Bulwark", "Knife", "Berserk", "Trap", "Faith" };
        ImGui::Combo("Archetype", &archetype, tags, IM_ARRAYSIZE(tags));

        auto jumpTo = [&](int layer, int relicsPer, int archN, int suppN, int randN)
            {
                RunSetup::BuildArchetypeDeck(tags[archetype], archN, suppN, randN);
                RunSetup::GrantRandomRelics(relicsPer);
                pd.layer = layer;
                pd.hp = pd.maxHp;
                pd.fieldNodeTypes.clear();      // マップを作り直させる
                pd.fieldNodeEnemyIds.clear();
                pd.fieldNodeVisited.clear();
                PlayerDataManager::Save();
                changeScene(SceneType::Field);
            };

        if (ImGui::Button("Go Layer 2 (relics x1)")) jumpTo(2, 1, 5, 3, 2);   // 基本4+軸5+補助3+乱2=14
        ImGui::SameLine();
        if (ImGui::Button("Go Layer 3 (relics x2)")) jumpTo(3, 2, 7, 4, 4);   // 基本4+軸7+補助4+乱4=19
    }
    ImGui::EndDisabled();

    ImGui::Separator();
    if (ImGui::Button(u8"魔法使いで始める（1層・説明と旅立ちなし）"))
    {
        PlayerDataManager::StartNewGame("mage");
        pd.tutorialField = pd.tutorialBattle = pd.tutorialCamera = true;   // 剣士のカードで説明する物は出さない
        pd.startBlessing = false;                                           // 旅立ちの4択は剣士の軸なので出さない
        PlayerDataManager::Save();
        changeScene(SceneType::Field);
    }

    ImGui::Separator();
    ImGui::Text(u8"軸のデッキで始める（1層・初期デッキ＋その軸の報酬のカード全部）");
    ImGui::BeginDisabled(QuickPlay::Active());   // クイックプレイ中は、本編を始め直さない
    {
        auto startAxis = [&](const std::string& ch, const std::string& tag)
            {
                PlayerDataManager::StartNewGame(ch);
                pd.tutorialField = pd.tutorialBattle = pd.tutorialCamera = true;   // 説明は出さない
                pd.startBlessing = false;                                           // 旅立ちの4択も出さない（デッキはここで決める）
                for (auto& id : CardDataBase::RewardPoolFor(ch))
                {
                    const auto& tags = CardDataBase::GetAll().at(id).tags;
                    if (std::find(tags.begin(), tags.end(), tag) != tags.end()) pd.deck.push_back(id);
                }
                PlayerDataManager::Save();
                changeScene(SceneType::Field);
            };
        for (const char* ch : { "mage", "knight" })
        {
            std::set<std::string> tags;   // そのキャラの報酬のカードにあるタグ（名前順）
            for (auto& id : CardDataBase::RewardPoolFor(ch))
                for (auto& t : CardDataBase::GetAll().at(id).tags) tags.insert(t);
            ImGui::TextDisabled("%s", ch);
            ImGui::PushID(ch);
            int n = 0;
            for (auto& tag : tags)
            {
                if (n++ % 5 != 0) ImGui::SameLine();
                if (ImGui::Button(tag.c_str())) startAxis(ch, tag);
            }
            ImGui::PopID();
        }
    }
    ImGui::EndDisabled();

    ImGui::Separator();
    ImGui::Text("Grant Cores / Materials");
    {
        ImGui::TextDisabled("Cores");
        int n = 0;
        for (auto& kv : MaterialDataBase::AllBases()) {
            if (ImGui::Button(kv.first.c_str())) PlayerDataManager::AddMaterial(kv.first, 1);
            if (++n % 3 != 0) ImGui::SameLine();
        }
        ImGui::NewLine();

        ImGui::TextDisabled("Materials");
        n = 0;
        for (auto& kv : MaterialDataBase::AllMaterials()) {
            if (ImGui::Button(kv.first.c_str())) PlayerDataManager::AddMaterial(kv.first, 1);
            if (++n % 3 != 0) ImGui::SameLine();
        }
        ImGui::NewLine();

        if (ImGui::Button("Add ALL x3")) {
            for (auto& kv : MaterialDataBase::AllBases())     PlayerDataManager::AddMaterial(kv.first, 3);
            for (auto& kv : MaterialDataBase::AllMaterials()) PlayerDataManager::AddMaterial(kv.first, 3);
        }
    }
}

#else   // Release では何もしない

void RunDebug::Draw(const std::function<void(SceneType)>&) {}

#endif
