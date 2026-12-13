#include "CardEditorInternal.h"

#ifdef _DEBUG

// 左のカードの一覧（絞り込み・テンプレから作る・複製・削除）

namespace CardEditorDetail
{
    // ==================================================================
    // 左：カード一覧
    // ==================================================================
    void DrawList()
    {
        static char filter[32] = "";
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##find", "search id / name", filter, sizeof(filter));

        const char* types[] = { "All", "Attack", "Skill", "Move", "Power", "Status", "Curse" };
        int ti = s.typeFilter + 1;
        ImGui::SetNextItemWidth(90);
        if (ImGui::Combo("##type", &ti, types, 7)) s.typeFilter = ti - 1;
        ImGui::SameLine();
        const char* rars[] = { "All", "Common", "Uncommon", "Rare" };
        int ri = s.rarityFilter + 1;
        ImGui::SetNextItemWidth(90);
        if (ImGui::Combo("##rarity", &ri, rars, 4)) s.rarityFilter = ri - 1;

        if (ImGui::Button("New...")) ImGui::OpenPopup("NewCardMenu");
        if (ImGui::BeginPopup("NewCardMenu"))
        {
            ImGui::TextDisabled(u8"テンプレートから作る");
            for (auto& t : TEMPLATES)
                if (ImGui::Selectable(t.label))
                {
                    ojson body = ojson::parse(t.json);
                    ojson c;
                    c["id"] = UniqueId(t.prefix);   // id を先頭に（JSON の並びを既存カードとそろえる）
                    for (auto it = body.begin(); it != body.end(); ++it) c[it.key()] = it.value();
                    Cards().push_back(c);
                    s.sel = (int)Cards().size() - 1;
                    s.dirty = true;
                }
            ImGui::EndPopup();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(s.sel < 0);
        if (ImGui::Button("Duplicate"))
        {
            ojson c = Cards()[s.sel];
            c["id"] = UniqueId(c.value("id", std::string("card")));
            Cards().push_back(c);
            s.sel = (int)Cards().size() - 1;
            s.dirty = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Delete")) ImGui::OpenPopup("ConfirmDeleteCard");
        ImGui::EndDisabled();

        if (ImGui::BeginPopupModal("ConfirmDeleteCard", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Delete %s ?", Cards()[s.sel].value("id", std::string("?")).c_str());
            ImGui::TextDisabled(u8"デッキ・合成素材・イベントなどから参照されていると、そこで見つからなくなります");
            if (ImGui::Button("Delete"))
            {
                Cards().erase(Cards().begin() + s.sel);
                s.sel = -1;
                s.parsedText.clear();
                s.dirty = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        ImGui::BeginChild("CardList", ImVec2(0, 0), ImGuiChildFlags_Borders);
        if (s.listStale || s.listErr.size() != Cards().size()) RefreshListErrors();   // 新規・複製・削除は枚数で気づく
        for (int i = 0; i < (int)Cards().size(); i++)
        {
            const ojson& c = Cards()[i];
            std::string id = c.value("id", std::string("?"));
            std::string name = c.value("name", std::string());
            std::string type = c.value("type", std::string());
            std::string rar = c.value("rarity", std::string("Common"));
            if (s.typeFilter >= 0 && type != types[s.typeFilter + 1]) continue;
            if (s.rarityFilter >= 0 && rar != rars[s.rarityFilter + 1]) continue;
            if (filter[0] && id.find(filter) == std::string::npos && name.find(filter) == std::string::npos) continue;

            const bool hasErr = s.listErr[i];
            ImU32 col = hasErr ? IM_COL32(255, 110, 110, 255)
                : rar == "Rare" ? IM_COL32(255, 215, 80, 255)
                : rar == "Uncommon" ? IM_COL32(90, 210, 220, 255) : IM_COL32(225, 225, 225, 255);
            char label[200];
            snprintf(label, sizeof(label), "%s%s  %s  [%s %d]##%d", hasErr ? "! " : "",
                name.c_str(), id.c_str(), type.c_str(), c.value("cost", 0), i);
            ImGui::PushStyleColor(ImGuiCol_Text, col);
            if (ImGui::Selectable(label, s.sel == i)) s.sel = i;
            ImGui::PopStyleColor();
        }
        ImGui::EndChild();
    }
}

#endif
