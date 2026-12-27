#ifdef _DEBUG
#include "BattleScene.h"
#include "DebugLog.h"
#include "Faith.h"
#include "AnimTune.h"
#include "External/imgui/imgui.h"
#include "EncounterDataBase.h"
#include "EnemyDataBase.h"
#include "EditorHub.h" 

void BattleScene::DrawImGui()
{
    // カードエディタの保存を反映（手札の Card は CardDataBase の中を指しているので、読み直したら手札も作り直す）
    std::string editorAddCard;
    if (EditorHub::ConsumeCardReload(editorAddCard))
    {
        std::vector<std::string> handIds;
        for (auto c : m_hand.GetCards()) handIds.push_back(c->GetId());

        CardDataBase::Reload();

        m_battleUI->ClearCardAnimations();
        m_hand.Clear();
        for (auto& id : handIds)
            if (CardDataBase::Get(id)) m_hand.AddCard(id);       // 消したカードは手札から外す
        if (!editorAddCard.empty() && CardDataBase::Get(editorAddCard))
        {
            m_hand.AddCard(editorAddCard);
            m_battleUI->StartDrawCardEffect(editorAddCard);
        }
    }

    ImGui::Text("Hand:%d  Anims:%d  Hover:%d  Sel:%d",
        (int)m_hand.GetCards().size(),
        m_battleUI->GetCardAnimCount(),
        m_hoveredCardIndex,
        m_selectedCardIndex);

    if (ImGui::Button("Faith +3 (feet)"))   // 足元のマスに信仰+3（聖地型の確認用）
        Faith::Engrave(m_gridMap, m_playerCol, m_playerRow, 3);
    ImGui::SameLine();
    ImGui::Text("Faith:%d", Faith::At(m_gridMap, m_playerCol, m_playerRow));

    if (ImGui::Button("Faith +1 (up)"))     // 1つ上のマスに信仰+1（録画用：1ずつ刻んで育つ様子を撮る）
        Faith::Engrave(m_gridMap, m_playerCol, m_playerRow - 1, 1);
    ImGui::SameLine();
    ImGui::Text("Up:%d", Faith::At(m_gridMap, m_playerCol, m_playerRow - 1));

    ImGui::Checkbox("Shadow map", &m_useShadowMap);   // 落ち影 ⇔ 前のにせ影（課題の動画で見比べる用）
    if (ImGui::Button("Instant Win"))
        for (auto enemy : m_enemies)
            enemy->SetHp(0);

    ImGui::Separator();
    ImGui::Text("Hand costs:");
    for (auto c : m_hand.GetCards())
    {
        const CardData* d = c->GetData();
        ImGui::Text("%s : cost=%d", c->GetId().c_str(), d ? d->cost : -1);
    }

    // --- エンカウンター選択 ---
    ImGui::Text("Encounter");
    ImGui::SliderInt("Template", &m_debugEncounterIndex, -1, EncounterDataBase::GetCount() - 1);
    ImGui::SliderInt("Rank", &m_debugRank, 1, 3);
    std::vector<EncounterEnemy> editorEnemies;
    bool playFromEditor = EditorHub::ConsumeBattleRequest(editorEnemies);

    if (ImGui::Button("Reload & Reset") || playFromEditor)
    {

        // 手札IDを退避（GetId()はDBポインタ参照なので、Reload前に取る）
        std::vector<std::string> handIds;
        for (auto c : m_hand.GetCards())
            handIds.push_back(c->GetId());

        CardDataBase::Reload();
        EnemyDataBase::Reload();
        EncounterDataBase::Reload();

        // 手札を新データで作り直す（ダングリング回避）
        m_battleUI->ClearCardAnimations();
        m_hand.Clear();
        for (auto& id : handIds)
            m_hand.AddCard(id);

        for (auto enemy : m_enemies)
        {
            for (auto& [dc, dr] : enemy->GetGridShape())
                m_gridMap->SetCellType(enemy->gridCol + dc, enemy->gridRow + dr, CellType::Empty);
            delete enemy;
        }
        m_enemies.clear();

        if (playFromEditor)
        {
            for (auto& ee : editorEnemies)          // エディタから届いた敵の並びで作り直す
                AddEnemy(ee.col, ee.row, ee.id);
        }
        else
        {
            const EncounterData* encounter = (m_debugEncounterIndex < 0)
                ? EncounterDataBase::GetEncounter(m_debugRank, EncCategory::Normal, m_battleTier, rand())
                : EncounterDataBase::GetByIndex(m_debugEncounterIndex);

            if (encounter)
            {
                for (auto& ee : encounter->enemies)
                    AddEnemy(ee.col, ee.row, ee.id);
            }
        }
        for (auto enemy : m_enemies)
            enemy->DecideNextAction(m_playerCol, m_playerRow, m_turnCount);
    }

    ImGui::Separator();

    // --- プレイヤー ---
    ImGui::Text("Player");
    int hp = m_player->GetHp();
    int maxHp = m_player->GetMaxHp();
    if (ImGui::SliderInt("Player HP", &hp, 0, maxHp))
        m_player->SetHp(hp);
    int mana = m_player->GetManaHp();
    if (ImGui::SliderInt("Mana HP", &mana, 0, maxHp - m_player->GetHp()))   // 魔力（払ったHP）
        m_player->SetManaHp(mana);

    int energy = m_player->GetEnergy();
    if (ImGui::SliderInt("Energy", &energy, 0, m_player->GetMaxEnergy() + 5))
        m_player->SetEnergy(energy);

    int block = m_player->GetBlock();
    if (ImGui::SliderInt("Player Block", &block, 0, 50))
        m_player->SetBlock(block);

    ImGui::Separator();

    // --- 敵 ---
    ImGui::Text("Enemies");
    for (int i = 0; i < (int)m_enemies.size(); i++)
    {
        ImGui::PushID(i);
        Enemy* e = m_enemies[i];
        int eHp = e->GetHp();
        char label[64];
        std::snprintf(label, std::size(label), "%s (%d,%d)", e->GetId().c_str(), e->gridCol, e->gridRow);
        if (ImGui::SliderInt(label, &eHp, 0, e->GetMaxHp()))
            e->SetHp(eHp);
        ImGui::PopID();
    }

    ImGui::Separator();

    // --- カード追加 ---
    ImGui::Text("Add Card");
    {
        static int selectedCard = 0;
        static std::vector<std::string> cardIds;

        if (cardIds.empty())
        {
            for (auto& [id, data] : CardDataBase::GetAll())
                cardIds.push_back(id);
            std::sort(cardIds.begin(), cardIds.end());
        }

        if (!cardIds.empty())
        {
            if (ImGui::BeginCombo("Card", cardIds[selectedCard].c_str()))
            {
                for (int i = 0; i < (int)cardIds.size(); i++)
                {
                    bool isSelected = (i == selectedCard);
                    if (ImGui::Selectable(cardIds[i].c_str(), isSelected))
                        selectedCard = i;
                    if (isSelected)
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }

            if (ImGui::Button("Add to Hand"))
                m_hand.AddCard(cardIds[selectedCard]);
        }
}

    ImGui::Separator();

    // --- バフ/デバフ付与 ---
    ImGui::Text("Buff / Debuff");
    {
        static int targetType = 0;
        static int targetEnemy = 0;
        static int buffIndex = 0;
        static int buffValue = 3;
        static int buffDuration = 3;

        const char* targets[] = { "Player", "Enemy" };
        ImGui::Combo("Target", &targetType, targets, 2);

        if (targetType == 1 && !m_enemies.empty())
        {
            ImGui::SliderInt("Enemy Index", &targetEnemy, 0, (int)m_enemies.size() - 1);
        }

        const char* buffNames[] = {
        "AttackUp", "DefenseUp", "Barricade", "Thorns", "Momentum",
        "MoveUp", "Charge", "HitAndRun", "Reposition",
        "AttackDown", "Weak", "DefenseDown", "Frail", "Vulnerable",
        "Root", "Slow", "Burn", "Poison"
        };
        BuffType buffTypes[] = {
            BuffType::AttackUp, BuffType::DefenseUp, BuffType::Barricade, BuffType::Thorns, BuffType::Momentum,
            BuffType::MoveUp, BuffType::Charge, BuffType::HitAndRun, BuffType::Reposition,
            BuffType::AttackDown, BuffType::Weak, BuffType::DefenseDown, BuffType::Frail, BuffType::Vulnerable,
            BuffType::Root, BuffType::Slow, BuffType::Burn, BuffType::Poison
        };
        const wchar_t* buffDisplayNames[] = {
            L"AttackUP", L"DefenseUP", L"Barricade", L"Thorns", L"Momentum",
            L"MoveUP", L"Charge", L"HitAndRun", L"Reposition",
            L"AttackDOWN", L"Weak", L"DefenseDOWN", L"Frail", L"Vulnerable",
            L"Root", L"Slow", L"Burn", L"Poison"
        };

        ImGui::Combo("Buff Type", &buffIndex, buffNames, 18);
        ImGui::SliderInt("Value", &buffValue, 1, 20);
        ImGui::SliderInt("Duration", &buffDuration, -1, 10);

        if (ImGui::Button("Apply Buff"))
        {
            Buff buff;
            buff.type = buffTypes[buffIndex];
            buff.value = buffValue;
            buff.duration = buffDuration;
            buff.name = buffDisplayNames[buffIndex];
            buff.description = L"Debug";

            if (targetType == 0)
                m_player->GetBuffManager().AddBuff(buff);
            else if (!m_enemies.empty())
                m_enemies[targetEnemy]->GetBuffManager().AddBuff(buff);
        }
    }

    ImGui::Separator();

    // --- 手札操作 ---
    ImGui::Text("Hand");
    {
        const auto& cards = m_hand.GetCards();
        for (int i = 0; i < (int)cards.size(); i++)
        {
            ImGui::PushID(i + 1000);
            char label[256];
            std::snprintf(label, std::size(label), "Discard: %s", cards[i]->GetId().c_str());
            if (ImGui::Button(label))
            {
                m_deck.DiscardCard(cards[i]->GetId());
                m_hand.RemoveCard(i);
                m_battleUI->OnCardRemoved(i);
                ImGui::PopID();
                break;
            }
            ImGui::PopID();
        }
    }

    ImGui::Separator();

    // --- 手札リセット ---
    if (ImGui::Button("Reset Hand"))
    {
        for (auto card : m_hand.GetCards())
            m_deck.DiscardCard(card->GetId());
        m_hand.Clear();
        m_battleUI->ClearCardAnimations();

        for (int i = 0; i < 5; i++)
        {
            std::string id = m_deck.DrawCard();
            if (!id.empty())
                m_hand.AddCard(id);
        }
    }

    ImGui::Separator();
    ImGui::Text("Animation: Card Play");
    ImGui::SliderFloat("Center Y", &g_animTune.playCenterY, -100.0f, 300.0f);
    ImGui::SliderFloat("Approach", &g_animTune.playApproach, 0.05f, 0.60f);
    ImGui::SliderFloat("Hold end", &g_animTune.playHold, 0.30f, 0.95f);
    ImGui::SliderFloat("Center scale", &g_animTune.playScale, 1.0f, 2.2f);
    ImGui::SliderFloat("Exit arc", &g_animTune.playArc, 0.0f, 200.0f);
    if (ImGui::Button("Log values (copy to code)"))
    {
        char b[192];
        std::snprintf(b, std::size(b), "[AnimTune] centerY=%.1f approach=%.2f hold=%.2f scale=%.2f arc=%.1f\n",
            g_animTune.playCenterY, g_animTune.playApproach, g_animTune.playHold,
            g_animTune.playScale, g_animTune.playArc);
        DebugLog(b);
    }

    ImGui::Separator();
    ImGui::Text("Hand spring");
    ImGui::Checkbox("Spring on", &g_animTune.battleSpring.on);
    ImGui::SliderFloat("Pos damping", &g_animTune.battleSpring.pos, 0.15f, 1.0f);
    ImGui::SliderFloat("Scale damping", &g_animTune.battleSpring.scale, 0.15f, 1.0f);
    ImGui::SliderFloat("Tilt damping", &g_animTune.battleSpring.rot, 0.10f, 1.0f);
    ImGui::SliderFloat("Hover kick", &g_animTune.battleSpring.kick, 0.0f, 4.0f);
}
#else
#include "BattleScene.h"
void BattleScene::DrawImGui() {}
#endif