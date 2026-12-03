#include "EncounterEditorInternal.h"

#ifdef _DEBUG

// 左の一覧（絞り込み）と、エンカウントの設定

namespace EncounterEditorDetail
{
    bool PassFilter(const ojson& enc)
    {
        if (s.layerFilter != 0 && enc.value("layer", 1) != s.layerFilter) return false;
        if (s.catFilter >= 0 && enc.value("category", std::string("normal")) != CATEGORIES[s.catFilter]) return false;
        return true;
    }

    void DrawEnemyImage(ImDrawList* dl, const std::string& id, ImVec2 p0, ImVec2 p1, ImU32 tint)
    {
        const EnemyDef* d = FindEnemy(id);
        DrawTextureFit(dl, d ? TextureManager::Get(d->texture) : nullptr, p0, p1, tint, id.c_str());
    }

    // ==================================================================
    // 左：エンカウント一覧
    // ==================================================================
    void DrawList()
    {
        const char* layers[] = { "All", "L1", "L2", "L3" };
        ImGui::SetNextItemWidth(70);
        ImGui::Combo("##layer", &s.layerFilter, layers, 4);
        ImGui::SameLine();
        const char* cats[] = { "All", "normal", "elite", "event", "boss" };
        int ci = s.catFilter + 1;
        ImGui::SetNextItemWidth(90);
        if (ImGui::Combo("##cat", &ci, cats, 5)) s.catFilter = ci - 1;

        if (ImGui::Button("New"))
        {
            ojson e;
            e["id"] = UniqueId("enc_new");
            e["layer"] = s.layerFilter != 0 ? s.layerFilter : 1;
            e["tier"] = 1;
            e["category"] = s.catFilter >= 0 ? CATEGORIES[s.catFilter] : "normal";
            e["weight"] = 10;
            e["enemies"] = ojson::array();
            Encounters().push_back(e);
            s.sel = (int)Encounters().size() - 1;
            s.placed = -1;
            s.dirty = true;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(s.sel < 0);
        if (ImGui::Button("Duplicate"))
        {
            ojson e = Encounters()[s.sel];
            e["id"] = UniqueId(e.value("id", std::string("enc")));
            Encounters().push_back(e);
            s.sel = (int)Encounters().size() - 1;
            s.placed = -1;
            s.dirty = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Delete")) ImGui::OpenPopup("ConfirmDelete");
        ImGui::EndDisabled();

        if (ImGui::BeginPopupModal("ConfirmDelete", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Delete %s ?", Encounters()[s.sel].value("id", std::string("?")).c_str());
            if (ImGui::Button("Delete"))
            {
                Encounters().erase(Encounters().begin() + s.sel);
                s.sel = -1;
                s.placed = -1;
                s.dirty = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        ImGui::BeginChild("EncList", ImVec2(0, 0), ImGuiChildFlags_Borders);
        for (int i = 0; i < (int)Encounters().size(); i++)
        {
            const ojson& enc = Encounters()[i];
            if (!PassFilter(enc)) continue;
            bool bad = !Validate(i).empty();
            char label[160];
            snprintf(label, sizeof(label), "%s%s  L%d %s w%d (%d)##%d",
                bad ? "! " : "",
                enc.value("id", std::string("?")).c_str(),
                enc.value("layer", 1),
                enc.value("category", std::string("normal")).c_str(),
                enc.value("weight", 0),
                enc.contains("enemies") ? (int)enc["enemies"].size() : 0, i);
            if (bad) ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
            if (ImGui::Selectable(label, s.sel == i)) { s.sel = i; s.placed = -1; }
            if (bad) ImGui::PopStyleColor();
        }
        ImGui::EndChild();
    }

    // ==================================================================
    // 中央：プロパティと盤面
    // ==================================================================
    void DrawProperties(ojson& enc)
    {
        if (InputTextKey("id", enc, "id", 160)) s.dirty = true;
        ImGui::SameLine();
        int layer = enc.value("layer", 1), tier = enc.value("tier", 1);
        ImGui::SetNextItemWidth(80);
        if (ImGui::SliderInt("layer", &layer, 1, 3)) { enc["layer"] = layer; s.dirty = true; }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(80);
        if (ImGui::SliderInt("tier", &tier, 1, 3)) { enc["tier"] = tier; s.dirty = true; }

        std::vector<std::string> cats(CATEGORIES, CATEGORIES + CATEGORY_COUNT);
        if (ComboKey("category", enc, "category", cats, "normal", false, 100)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("weight", enc, "weight", 0, 100))
        {
            enc["weight"] = (std::max)(0, enc["weight"].get<int>());
            s.dirty = true;
        }
    }
}

#endif
