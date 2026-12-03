#include "RelicEditorInternal.h"

#ifdef _DEBUG

// 左のレリックの一覧

namespace RelicEditorDetail
{
    // ==================================================================
    // 左：一覧
    // ==================================================================
    void DrawList()
    {
        static char filter[32] = "";
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##find", "search id / name / kind", filter, sizeof(filter));

        std::vector<std::string> rars = { "All" };
        for (const char* r : EnumNames::RelicRarities) rars.push_back(r);
        int ri = s.rarityFilter + 1;
        ImGui::SetNextItemWidth(110);
        if (ImGui::BeginCombo("##rarity", rars[ri].c_str()))
        {
            for (int i = 0; i < (int)rars.size(); i++)
                if (ImGui::Selectable(rars[i].c_str(), ri == i)) s.rarityFilter = i - 1;
            ImGui::EndCombo();
        }

        if (ImGui::Button("New"))
        {
            ojson r;
            r["id"] = UniqueId("new_relic");
            r["name"] = u8"新しいレリック";
            r["kind"] = "startBlock";
            r["value"] = 5;
            r["rarity"] = "common";
            r["desc"] = u8"戦闘開始時、ブロック+5";
            Relics().push_back(r);
            s.sel = (int)Relics().size() - 1;
            s.dirty = true;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(s.sel < 0);
        if (ImGui::Button("Duplicate"))
        {
            ojson r = Relics()[s.sel];
            r["id"] = UniqueId(r.value("id", std::string("relic")));
            Relics().push_back(r);
            s.sel = (int)Relics().size() - 1;
            s.dirty = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Delete")) ImGui::OpenPopup("ConfirmDeleteRelic");
        ImGui::EndDisabled();

        if (ImGui::BeginPopupModal("ConfirmDeleteRelic", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Delete %s ?", Relics()[s.sel].value("id", std::string("?")).c_str());
            ImGui::TextDisabled(u8"イベントや所持品から参照されていると見つからなくなる（Check References で確認）");
            if (ImGui::Button("Delete"))
            {
                Relics().erase(Relics().begin() + s.sel);
                s.sel = -1;
                s.dirty = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        ImGui::BeginChild("RelicList", ImVec2(0, 0), ImGuiChildFlags_Borders);
        for (int i = 0; i < (int)Relics().size(); i++)
        {
            const ojson& r = Relics()[i];
            std::string id = r.value("id", std::string("?"));
            std::string name = r.value("name", std::string());
            std::string kind = r.value("kind", std::string());
            std::string rarity = r.value("rarity", std::string("common"));
            if (s.rarityFilter >= 0 && rarity != EnumNames::RelicRarities[s.rarityFilter]) continue;
            if (filter[0] && id.find(filter) == std::string::npos && name.find(filter) == std::string::npos
                && kind.find(filter) == std::string::npos) continue;

            std::vector<std::string> err, warn;
            Validate(i, err, warn);

            ImGui::PushID(i);
            ImVec2 p = ImGui::GetCursorScreenPos();
            bool clicked = ImGui::Selectable("##pick", s.sel == i, 0, ImVec2(0, 20));
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(ImVec2(p.x + 2, p.y + 3), ImVec2(p.x + 16, p.y + 17), ImGui::GetColorU32(RarityColor(rarity)));
            ImU32 col = !err.empty() ? IM_COL32(255, 110, 110, 255) : !warn.empty() ? IM_COL32(255, 210, 90, 255) : IM_COL32(225, 225, 225, 255);
            char label[200];
            snprintf(label, sizeof(label), "%s%s  %s%s", err.empty() ? "" : "! ", name.c_str(), kind.c_str(), Owned(id) ? "  [owned]" : "");
            dl->AddText(ImVec2(p.x + 22, p.y + 2), col, label);
            if (clicked) s.sel = i;
            ImGui::PopID();
        }
        ImGui::EndChild();
    }
}

#endif
