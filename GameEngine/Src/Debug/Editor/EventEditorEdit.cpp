#include "EventEditorInternal.h"

#ifdef _DEBUG

// イベントの編集（結果・選択肢・本体）

namespace EventEditorDetail
{
    // ==================================================================
    // 中央：イベントの中身
    // ==================================================================
    void DrawOutcome(ojson& o)
    {
        if (ComboKey("type", o, "type", OutcomeNames(), "", false, 130)) s.dirty = true;
        const OutcomeInfo* info = FindOutcome(o.value("type", std::string()));
        if (!info) return;

        if (info->usesValue)
        {
            ImGui::SameLine();
            if (InputIntKey("value", o, "value", 0, 90)) s.dirty = true;
        }
        if (info->param != ParamKind::None)
        {
            ImGui::SameLine();
            bool optional = (info->param == ParamKind::Relic || info->param == ParamKind::PickCard);
            if (ComboKey("param", o, "param", ParamOptions(info->param), "", optional, 170)) s.dirty = true;
        }
        ImGui::SameLine();
        if (o.contains("chance"))
        {
            if (InputIntKey("chance%", o, "chance", 100, 80)) s.dirty = true;
            ImGui::SameLine();
            if (ImGui::SmallButton("always")) { o.erase("chance"); s.dirty = true; }   // 省略＝100＝必ず
        }
        else if (ImGui::SmallButton("+ chance")) { o["chance"] = 50; s.dirty = true; }
        ImGui::TextDisabled("%s", info->hint);
    }

    void DrawChoices(ojson& ev)
    {
        if (!ev.contains("choices")) ev["choices"] = ojson::array();
        ojson& choices = ev["choices"];

        int moveFrom = -1, moveTo = -1, removeAt = -1;
        for (int c = 0; c < (int)choices.size(); c++)
        {
            ojson& ch = choices[c];
            ImGui::PushID(c);
            std::string title = "#" + std::to_string(c) + "  " + ch.value("label", std::string());
            if (ImGui::CollapsingHeader((title + "###choice").c_str(), ImGuiTreeNodeFlags_DefaultOpen))
            {
                ImGui::Indent();
                if (ImGui::SmallButton("Up") && c > 0) { moveFrom = c; moveTo = c - 1; }
                ImGui::SameLine();
                if (ImGui::SmallButton("Down") && c + 1 < (int)choices.size()) { moveFrom = c; moveTo = c + 1; }
                ImGui::SameLine();
                if (ImGui::SmallButton("Delete choice")) removeAt = c;

                if (InputTextKey("label", ch, "label", 420)) s.dirty = true;
                ImGui::TextDisabled(u8"ボタンの文字。効果は（）で書いておくと親切");
                if (InputTextMultilineKey("result", ch, "result", 420, 44)) s.dirty = true;
                ImGui::TextDisabled(u8"選んだ後に出る文");

                if (!ch.contains("outcomes")) ch["outcomes"] = ojson::array();
                ojson& outs = ch["outcomes"];
                int rmO = -1;
                for (int i = 0; i < (int)outs.size(); i++)
                {
                    ImGui::PushID(100 + i);
                    ImGui::Text("[%d]", i);
                    ImGui::SameLine();
                    ImGui::BeginGroup();
                    DrawOutcome(outs[i]);
                    ImGui::EndGroup();
                    ImGui::SameLine();
                    if (ImGui::SmallButton("x")) rmO = i;
                    ImGui::PopID();
                }
                if (rmO >= 0) { outs.erase(outs.begin() + rmO); s.dirty = true; }
                if (ImGui::SmallButton("+ outcome"))
                {
                    outs.push_back(ojson{ { "type", "gold" }, { "value", 10 } });
                    s.dirty = true;
                }
                ImGui::Unindent();
            }
            ImGui::PopID();
        }
        if (moveFrom >= 0) { std::swap(choices[moveFrom], choices[moveTo]); s.dirty = true; }
        if (removeAt >= 0) { choices.erase(choices.begin() + removeAt); s.dirty = true; }
        if (ImGui::Button("+ Choice"))
        {
            choices.push_back(ojson{ { "label", u8"新しい選択肢" }, { "result", "" }, { "outcomes", ojson::array() } });
            s.dirty = true;
        }
    }

    void DrawEvent(ojson& ev)
    {
        if (InputTextKey("id", ev, "id", 200)) s.dirty = true;
        ImGui::SameLine(); ImGui::TextDisabled(u8"(変えると、コードから id 指定で開いているイベントが見つからなくなる)");
        if (InputTextKey("title", ev, "title", 300)) s.dirty = true;

        int layer = ev.value("layer", 0);
        ImGui::SetNextItemWidth(120);
        if (ImGui::SliderInt("layer", &layer, 0, 3)) { ev["layer"] = layer; s.dirty = true; }
        ImGui::SameLine(); ImGui::TextDisabled(u8"0 = どの層でも");
        ImGui::SameLine();
        bool random = ev.value("random", true);
        if (ImGui::Checkbox("random", &random)) { ev["random"] = random; s.dirty = true; }
        ImGui::SameLine(); ImGui::TextDisabled(u8"OFF = ランダムには出ない（財宝など、コードから開く用）");

        if (InputTextMultilineKey("desc", ev, "desc", 520, 70)) s.dirty = true;

        ImGui::SeparatorText("choices");
        DrawChoices(ev);
    }
}

#endif
