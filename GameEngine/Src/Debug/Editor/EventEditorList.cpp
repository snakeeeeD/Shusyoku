#include "EventEditorInternal.h"

#ifdef _DEBUG

// 左のイベントの一覧（要約）

namespace EventEditorDetail
{
    // 結果1つを短い文にする（プレビュー用）
    std::string Summary(const ojson& o)
    {
        std::string type = o.value("type", std::string("?"));
        int v = o.value("value", 0);
        std::string p = o.value("param", std::string());
        char buf[160];
        if (type == "hp" || type == "maxHp" || type == "gold") snprintf(buf, sizeof(buf), "%s %+d", type.c_str(), v);
        else if (type == "material") snprintf(buf, sizeof(buf), "material %s x%d", p.c_str(), v > 0 ? v : 1);
        else if (type == "randomMaterial") snprintf(buf, sizeof(buf), "randomMaterial (layer %d)", v);
        else if (!p.empty()) snprintf(buf, sizeof(buf), "%s %s", type.c_str(), p.c_str());
        else snprintf(buf, sizeof(buf), "%s", type.c_str());
        std::string out = buf;
        if (o.contains("chance")) out += " (" + std::to_string(o.value("chance", 100)) + "%)";
        return out;
    }

    // ==================================================================
    // 左：イベント一覧
    // ==================================================================
    void DrawList()
    {
        static char filter[32] = "";
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##find", "search id / title", filter, sizeof(filter));

        const char* layers[] = { "All", "L0(all)", "L1", "L2", "L3" };
        int li = s.layerFilter + 1;
        ImGui::SetNextItemWidth(100);
        if (ImGui::Combo("##layer", &li, layers, 5)) s.layerFilter = li - 1;

        if (ImGui::Button("New"))
        {
            ojson e;
            e["id"] = UniqueId("new_event");
            e["title"] = u8"新しいイベント";
            e["desc"] = u8"何かが起きた……";
            e["choices"] = ojson::array({
                ojson{ { "label", u8"受け取る（+50G）" }, { "result", u8"ゴールドを得た。" },
                       { "outcomes", ojson::array({ ojson{ { "type", "gold" }, { "value", 50 } } }) } },
                ojson{ { "label", u8"立ち去る" }, { "result", u8"何も起きなかった。" }, { "outcomes", ojson::array() } } });
            e["layer"] = s.layerFilter > 0 ? s.layerFilter : 1;
            Events().push_back(e);
            s.sel = (int)Events().size() - 1;
            s.dirty = true;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(s.sel < 0);
        if (ImGui::Button("Duplicate"))
        {
            ojson e = Events()[s.sel];
            e["id"] = UniqueId(e.value("id", std::string("event")));
            Events().push_back(e);
            s.sel = (int)Events().size() - 1;
            s.dirty = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Delete")) ImGui::OpenPopup("ConfirmDeleteEvent");
        ImGui::EndDisabled();

        if (ImGui::BeginPopupModal("ConfirmDeleteEvent", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::Text("Delete %s ?", Events()[s.sel].value("id", std::string("?")).c_str());
            if (ImGui::Button("Delete"))
            {
                Events().erase(Events().begin() + s.sel);
                s.sel = -1;
                s.dirty = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        ImGui::BeginChild("EventList", ImVec2(0, 0), ImGuiChildFlags_Borders);
        for (int i = 0; i < (int)Events().size(); i++)
        {
            const ojson& e = Events()[i];
            std::string id = e.value("id", std::string("?"));
            std::string title = e.value("title", std::string());
            int layer = e.value("layer", 0);
            if (s.layerFilter >= 0 && layer != s.layerFilter) continue;
            if (filter[0] && id.find(filter) == std::string::npos && title.find(filter) == std::string::npos) continue;

            std::vector<std::string> err, warn;
            Validate(i, err, warn);
            bool fixed = !e.value("random", true);
            char label[200];
            snprintf(label, sizeof(label), "%s%s  %s  L%d%s##%d", err.empty() ? "" : "! ",
                title.c_str(), id.c_str(), layer, fixed ? " [fixed]" : "", i);
            ImU32 col = !err.empty() ? IM_COL32(255, 110, 110, 255)
                : !warn.empty() ? IM_COL32(255, 210, 90, 255) : IM_COL32(225, 225, 225, 255);
            ImGui::PushStyleColor(ImGuiCol_Text, col);
            if (ImGui::Selectable(label, s.sel == i)) s.sel = i;
            ImGui::PopStyleColor();
        }
        ImGui::EndChild();
    }
}

#endif
