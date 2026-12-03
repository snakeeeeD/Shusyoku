#include "CraftEditorInternal.h"

#ifdef _DEBUG

// 合成のプレビュー（土台＋素材で作られるカード）

namespace CraftEditorDetail
{
    // ==================================================================
    // 合成プレビュー（ゲームと同じ計算で CardData を作る）
    // ==================================================================
    void UpdatePreview()
    {
        const ojson* base = s.pvBase.empty() ? nullptr : FindById(Bases(), s.pvBase);
        std::string key = base ? base->dump() : "";
        std::vector<const ojson*> mats;
        for (auto& id : s.pvMats)
        {
            if (id.empty()) continue;
            const ojson* m = FindById(Mats(), id);
            if (m) { mats.push_back(m); key += m->dump(); }
        }
        if (key == s.pvKey) return;   // 変わっていなければ作り直さない
        s.pvKey = key;
        s.pvOk = false;
        s.pvError.clear();

        if (!base) { s.pvError = u8"土台を選んでください"; return; }

        // ゲームの読み込みは項目が無いと assert で落ちるので、検証を通ったものだけ読む
        std::vector<std::string> err, warn;
        ValidateBase(*base, err);
        for (auto* m : mats) ValidateMat(*m, err, warn);
        if (!err.empty()) { s.pvError = u8"赤い「!」の問題を直すとプレビューが出ます"; return; }

        BaseDef bd;
        if (!MaterialDataBase::ParseBaseText(base->dump(), bd)) { s.pvError = "base parse error"; return; }
        std::vector<MaterialDef> defs(mats.size());   // 先に全部作ってからポインタを取る（作りながらだと並びが動く）
        for (size_t i = 0; i < mats.size(); i++)
            if (!MaterialDataBase::ParseMaterialText(mats[i]->dump(), defs[i])) { s.pvError = "material parse error"; return; }
        std::vector<const MaterialDef*> ptrs;
        s.pvId = "CRAFT:" + bd.id;
        for (auto& d : defs) { ptrs.push_back(&d); s.pvId += "|" + d.id; }

        s.pvCard = CardDataBase::BuildCraftedFrom(s.pvId, bd, ptrs);
        s.pvOk = true;
    }

    void DrawPreviewPanel()
    {
        ImGui::SeparatorText(u8"合成プレビュー");
        std::vector<std::string> baseIds, matIds;
        for (auto& b : Bases()) baseIds.push_back(b.value("id", std::string()));
        for (auto& m : Mats()) matIds.push_back(m.value("id", std::string()));

        ojson tmp = { { "v", s.pvBase } };
        if (ComboKey(u8"土台", tmp, "v", baseIds, "", false, 170)) s.pvBase = tmp["v"].get<std::string>();

        const ojson* base = s.pvBase.empty() ? nullptr : FindById(Bases(), s.pvBase);
        int slots = base ? (std::min)(MAX_SLOTS, (std::max)(0, base->value("modSlots", 2))) : 0;   // () で windows.h の min/max マクロを避ける
        std::string baseType = base ? base->value("type", std::string()) : "";
        for (int i = 0; i < slots; i++)
        {
            ImGui::PushID(i);
            ojson t = s.pvMats[i].empty() ? ojson::object() : ojson{ { "v", s.pvMats[i] } };
            char label[32]; snprintf(label, sizeof(label), u8"素材 %d", i + 1);
            if (ComboKey(label, t, "v", matIds, "", true, 170)) s.pvMats[i] = t.value("v", std::string());

            // この土台の種類で、どの効果が使われるか（MaterialDef::entryFor と同じ順：種類 → all）
            if (const ojson* m = s.pvMats[i].empty() ? nullptr : FindById(Mats(), s.pvMats[i]))
            {
                const char* used = m->contains(baseType) ? baseType.c_str() : m->contains("all") ? "all" : nullptr;
                ImGui::SameLine();
                if (used) ImGui::TextDisabled("-> %s: %s", used, (*m)[used].value("slot", std::string("none")).c_str());
                else      ImGui::TextDisabled(u8"-> この種類では効果なし");
            }
            ImGui::PopID();
        }
        for (int i = slots; i < MAX_SLOTS; i++) s.pvMats[i].clear();   // 枠より後ろは使わない
        if (ImGui::SmallButton("clear")) for (auto& m : s.pvMats) m.clear();

        UpdatePreview();
        if (!s.pvOk) { ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1), "%s", s.pvError.c_str()); return; }

        ImGui::Text("%s", ToUtf8(s.pvCard.name).c_str());
        ImGui::Text("cost %d   %s", s.pvCard.cost, s.pvId.c_str());
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 330.0f);
        ImGui::TextDisabled("%s", ToUtf8(s.pvCard.description).c_str());
        ImGui::PopTextWrapPos();

        ImGui::Checkbox(u8"ゲーム画面に表示", &s.overlay);
        ImGui::SameLine();
        ImGui::Checkbox(u8"左側に出す", &s.overlayLeft);
        if (ImGui::Button("Save & Add to Hand") && Save())
            EditorHub::RequestCardReload(s.pvId);   // 合成カードは id から作られるので、そのまま手札に足せる
        ImGui::TextDisabled(u8"戦闘中に Battle タブを開くと手札に入る");
    }
}

#endif
