#include "CraftEditorInternal.h"

#ifdef _DEBUG

// 土台・素材の編集

namespace CraftEditorDetail
{
    // ==================================================================
    // 中身の編集
    // ==================================================================
    void DrawCommon(ojson& e)
    {
        if (InputTextKey("id", e, "id", 200)) s.dirty = true;
        ImGui::SameLine(); ImGui::TextDisabled(u8"(変えると所持品・ドロップ・イベントの参照が切れる)");
        if (InputTextKey("name", e, "name", 200)) s.dirty = true;
        if (InputTextMultilineKey("desc", e, "desc", 460, 44)) s.dirty = true;
        int layer = e.value("layer", 0);
        ImGui::SetNextItemWidth(110);
        if (ImGui::SliderInt("layer", &layer, 0, 3)) { e["layer"] = layer; s.dirty = true; }
        ImGui::SameLine(); ImGui::TextDisabled(u8"0 = 全層");
        if (InputIntKey("cost", e, "cost", 0, 80)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("buyPrice", e, "buyPrice", 0, 90)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("sellPrice", e, "sellPrice", 0, 90)) s.dirty = true;
    }

    void DrawBase(ojson& b)
    {
        std::vector<std::string> err;
        ValidateBase(b, err);
        DrawProblems(err);

        DrawCommon(b);
        ImGui::SeparatorText(u8"合成カードの元");
        if (ComboKey("type", b, "type", TypeNames(), "Attack", false, 100)) s.dirty = true;
        ImGui::SameLine();
        if (ComboKey("rangeType", b, "rangeType", RangeNames(), "Adjacent", false, 120)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("range", b, "range", 0, 80)) s.dirty = true;
        if (ComboKey("mainType", b, "mainType", EffectNames(), "None", false, 130)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("mainValue", b, "mainValue", 0, 80)) s.dirty = true;
        int slots = b.value("modSlots", 2);
        ImGui::SetNextItemWidth(110);
        if (ImGui::SliderInt("modSlots", &slots, 0, MAX_SLOTS)) { b["modSlots"] = slots; s.dirty = true; }
        ImGui::SameLine(); ImGui::TextDisabled(u8"素材を付けられる数");
        if (ComboKey("vfx", b, "vfx", VfxNames(), "", true, 140)) s.dirty = true;
    }

    void DrawMaterial(ojson& m)
    {
        std::vector<std::string> err, warn;
        ValidateMat(m, err, warn);
        DrawProblems(err);
        for (auto& w : warn) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "? %s", w.c_str());

        DrawCommon(m);
        if (InputTextKey("tag", m, "tag", 120)) s.dirty = true;
        ImGui::SameLine(); ImGui::TextDisabled(u8"合成カードの名前の【】に入る");

        ImGui::SeparatorText(u8"土台の種類ごとの効果（無い種類は all を使う）");
        for (const char* key : EnumNames::CraftEntryKeys)
        {
            ImGui::PushID(key);
            bool has = m.contains(key);
            if (ImGui::Checkbox(key, &has))
            {
                if (has) m[key] = ojson{ { "slot", "amplifyMain" }, { "value", 1 } };
                else m.erase(key);
                s.dirty = true;
            }
            if (has)
            {
                ojson& e = m[key];
                ImGui::Indent();
                if (ComboKey("slot", e, "slot", SlotNames(), "none", false, 130)) s.dirty = true;
                const SlotInfo* info = FindSlot(e.value("slot", std::string("none")));
                if (info)
                {
                    ImGui::SameLine(); ImGui::TextDisabled("%s", info->hint);
                    if (info->usesType)
                    {
                        if (ComboKey("type", e, "type", EffectNames(), "", false, 130)) s.dirty = true;
                        ImGui::SameLine();
                    }
                    if (info->usesValue)
                    {
                        if (InputIntKey("value", e, "value", 0, 80)) s.dirty = true;
                        ImGui::SameLine();
                    }
                    if (info->usesDuration)
                    {
                        if (InputIntKey("duration", e, "duration", 0, 80)) s.dirty = true;
                        ImGui::SameLine();
                    }
                    ImGui::NewLine();
                    std::string type = e.value("type", std::string());
                    if (type == "ApplyBuff" || type == "ApplyDebuff" || e.contains("buffType"))
                        if (ComboKey("buffType", e, "buffType", BuffNames(), "", false, 130)) s.dirty = true;
                }
                if (ComboKey("vfx", e, "vfx", VfxNames(), "", true, 140)) s.dirty = true;
                ImGui::Unindent();
            }
            ImGui::PopID();
        }
    }
}

#endif
