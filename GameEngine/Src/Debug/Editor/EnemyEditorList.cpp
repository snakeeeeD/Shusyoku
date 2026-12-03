#include "EnemyEditorInternal.h"

#ifdef _DEBUG

// 左の敵の一覧と、敵の基本情報

namespace EnemyEditorDetail
{
    // ==================================================================
    // 左：敵の一覧
    // ==================================================================
    void DrawList()
    {
        static char filter[32] = "";
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##find", "search", filter, sizeof(filter));

        ImGui::BeginDisabled(s.sel < 0);
        if (ImGui::Button("Duplicate"))
        {
            ojson e = Enemies()[s.sel];
            std::string base = e.value("id", std::string("enemy")) + "_copy";
            std::string id = base;
            for (int n = 2;; n++)
            {
                bool used = false;
                for (auto& o : Enemies()) if (o.value("id", std::string()) == id) { used = true; break; }
                if (!used) break;
                id = base + std::to_string(n);
            }
            e["id"] = id;
            Enemies().push_back(e);
            s.sel = (int)Enemies().size() - 1;
            s.act = 0;
            s.dirty = true;
        }
        ImGui::EndDisabled();

        ImGui::BeginChild("EnemyList", ImVec2(0, 0), ImGuiChildFlags_Borders);
        for (int i = 0; i < (int)Enemies().size(); i++)
        {
            const ojson& en = Enemies()[i];
            std::string id = en.value("id", std::string("?"));
            if (filter[0] && id.find(filter) == std::string::npos) continue;

            std::vector<std::string> err, warn;
            Validate(i, err, warn);

            ImGui::PushID(i);
            ImVec2 p = ImGui::GetCursorScreenPos();
            if (ImGui::Selectable("##pick", s.sel == i, 0, ImVec2(0, 34))) { s.sel = i; s.act = 0; }
            DrawTextureFit(ImGui::GetWindowDrawList(), TextureManager::Get(en.value("texture", std::string())),
                ImVec2(p.x + 2, p.y + 2), ImVec2(p.x + 32, p.y + 32), IM_COL32(255, 255, 255, 255));
            ImU32 col = !err.empty() ? IM_COL32(255, 110, 110, 255) : IM_COL32(230, 230, 230, 255);
            char info[96];
            snprintf(info, sizeof(info), "%s%s  hp%d", err.empty() ? "" : "! ", id.c_str(), en.value("hp", 0));
            ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + 40, p.y + 9), col, info);
            ImGui::PopID();
        }
        ImGui::EndChild();
    }

    void DrawBasics(ojson& en)
    {
        if (InputTextKey("id", en, "id", 160)) s.dirty = true;
        ImGui::SameLine();
        ImGui::TextDisabled(u8"(idを変えると encounters.json の参照が切れる)");
        if (InputTextKey("texture", en, "texture", 160)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("hp", en, "hp", 10, 90)) s.dirty = true;
        if (InputFloatKey("width", en, "width", 1.0f, 90)) s.dirty = true;
        ImGui::SameLine();
        if (InputFloatKey("height", en, "height", 1.0f, 90)) s.dirty = true;
        if (CheckboxKey("isBoss", en, "isBoss")) s.dirty = true;
        ImGui::SameLine();
        if (CheckboxKey("immovable", en, "immovable")) s.dirty = true;
        ImGui::SameLine();
        if (CheckboxKey("sequential", en, "sequential")) s.dirty = true;
        ImGui::SameLine();
        ImGui::TextDisabled(u8"sequential = 無条件の行動を上から順に");
    }
}

#endif
