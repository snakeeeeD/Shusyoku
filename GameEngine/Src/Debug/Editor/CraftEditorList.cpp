#include "CraftEditorInternal.h"

#ifdef _DEBUG

// 土台・素材の一覧

namespace CraftEditorDetail
{
    // ==================================================================
    // 一覧（素材・土台で共通）
    // ==================================================================
    void DrawList(ojson& list, int& sel, bool isBase)
    {
        static char filter[32] = "";
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##find", "search id / name", filter, sizeof(filter));

        if (ImGui::Button("New"))
        {
            ojson e = isBase
                ? ojson::parse(u8R"({"name":"新しい土台","desc":"","type":"Attack","layer":1,"rangeType":"Adjacent",
                    "range":1,"cost":1,"buyPrice":120,"sellPrice":20,"modSlots":2,"mainType":"Damage","mainValue":3,"vfx":"slash"})")
                : ojson::parse(u8R"({"name":"新しい素材","tag":"新","layer":1,"desc":"","cost":0,"buyPrice":120,"sellPrice":10,
                    "Attack":{"slot":"amplifyMain","value":2}})");
            ojson withId;
            withId["id"] = UniqueId(isBase ? "core_new" : "mat_new");   // id を先頭に
            for (auto it = e.begin(); it != e.end(); ++it) withId[it.key()] = it.value();
            list.push_back(withId);
            sel = (int)list.size() - 1;
            s.dirty = true;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(sel < 0);
        if (ImGui::Button("Duplicate"))
        {
            ojson e = list[sel];
            e["id"] = UniqueId(e.value("id", std::string(isBase ? "core" : "mat")));
            list.push_back(e);
            sel = (int)list.size() - 1;
            s.dirty = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Delete")) ImGui::OpenPopup("ConfirmDeleteCraft");
        ImGui::EndDisabled();

        if (ImGui::BeginPopupModal("ConfirmDeleteCraft", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Delete %s ?", list[sel].value("id", std::string("?")).c_str());
            ImGui::TextDisabled(u8"敵のドロップ・イベント・所持品から参照されていると見つからなくなる（Check References で確認）");
            if (ImGui::Button("Delete"))
            {
                list.erase(list.begin() + sel);
                sel = -1;
                s.dirty = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        ImGui::BeginChild("List", ImVec2(0, 0), ImGuiChildFlags_Borders);
        for (int i = 0; i < (int)list.size(); i++)
        {
            const ojson& e = list[i];
            std::string id = e.value("id", std::string("?"));
            std::string name = e.value("name", std::string());
            if (filter[0] && id.find(filter) == std::string::npos && name.find(filter) == std::string::npos) continue;

            std::vector<std::string> err, warn;
            if (isBase) ValidateBase(e, err); else ValidateMat(e, err, warn);
            char label[200];
            snprintf(label, sizeof(label), "%s%s  %s  L%d##%d", err.empty() ? "" : "! ", name.c_str(), id.c_str(), e.value("layer", 0), i);
            ImU32 col = !err.empty() ? IM_COL32(255, 110, 110, 255) : !warn.empty() ? IM_COL32(255, 210, 90, 255) : IM_COL32(225, 225, 225, 255);
            ImGui::PushStyleColor(ImGuiCol_Text, col);
            if (ImGui::Selectable(label, sel == i)) sel = i;
            ImGui::PopStyleColor();
        }
        ImGui::EndChild();
    }
}

#endif
