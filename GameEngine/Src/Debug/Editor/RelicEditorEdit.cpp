#include "RelicEditorInternal.h"

#ifdef _DEBUG

// レリックの編集

namespace RelicEditorDetail
{
    // ==================================================================
    // 中央：中身
    // ==================================================================
    void DrawRelic(ojson& r)
    {
        std::vector<std::string> err, warn;
        Validate(s.sel, err, warn);
        DrawProblems(err);
        for (auto& w : warn) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "? %s", w.c_str());

        if (InputTextKey("id", r, "id", 200)) s.dirty = true;
        ImGui::SameLine(); ImGui::TextDisabled(u8"(変えるとイベント・所持品の参照が切れる)");
        if (InputTextKey("name", r, "name", 200)) s.dirty = true;

        if (ComboKey("rarity", r, "rarity", RarityNames(), "common", false, 120)) s.dirty = true;
        ImGui::SameLine(); ImGui::TextDisabled("%s", RarityHint(r.value("rarity", std::string("common"))));
        if (InputTextKey("icon", r, "icon", 200)) s.dirty = true;
        ImGui::SameLine(); ImGui::TextDisabled(u8"(Assets/UI/<icon>.png。保存で読み込み。空なら名前の文字で表示)");

        ImGui::SeparatorText(u8"効果");
        if (ComboKey("kind", r, "kind", KindNames(), "", false, 150)) s.dirty = true;
        const EnumNames::RelicKindInfo* info = EnumNames::FindRelicKind(r.value("kind", std::string()));
        if (info) { ImGui::SameLine(); ImGui::TextDisabled("%s", info->hint); }
        if (InputIntKey("value", r, "value", 0, 90)) s.dirty = true;

        if (info && info->counting)
        {
            ImGui::SameLine();
            if (InputIntKey("count", r, "count", 0, 90)) s.dirty = true;
            if (ComboKey("effect", r, "effect", EffectNames(), "block", false, 100)) s.dirty = true;
            ImGui::SameLine();
            if (CheckboxKey(u8"perTurn（毎ターン数え直す）", r, "perTurn")) s.dirty = true;
            std::string effect = r.value("effect", std::string("block"));
            ImGui::TextDisabled(u8"→ %s、%s を %d", info->hint, effect == "energy" ? u8"エナジー" : u8"ブロック", r.value("value", 0));
        }

        // 追加効果（extra）：同じフックに合算される。マイナスの値で代償（ボスレリック用）
        ImGui::SeparatorText(u8"追加効果（extra。マイナスで代償）");
        if (r.contains("extra") && r["extra"].is_array())
        {
            ojson& ex = r["extra"];
            for (int i = 0; i < (int)ex.size(); i++)
            {
                ImGui::PushID(1000 + i);
                if (ComboKey("kind", ex[i], "kind", KindNames(), "", false, 150)) s.dirty = true;
                ImGui::SameLine();
                if (InputIntKey("value", ex[i], "value", 0, 90)) s.dirty = true;
                ImGui::SameLine();
                if (ex[i].value("kind", std::string()) == "addCard")   // 加えるカード
                {
                    if (ComboKey("card", ex[i], "param", CardIds(), "", false, 180)) s.dirty = true;
                    ImGui::SameLine();
                }
                bool del = ImGui::Button("x");
                ImGui::PopID();
                if (del) { ex.erase(ex.begin() + i); s.dirty = true; break; }
            }
            if (ex.empty()) r.erase("extra");
        }
        if (ImGui::Button("+ extra"))
        {
            ojson e;
            e["kind"] = "maxHp";
            e["value"] = -10;
            r["extra"].push_back(e);   // 無ければ配列が作られる
            s.dirty = true;
        }
        ImGui::SameLine();
        ImGui::TextDisabled(u8"例：kind=steps value=-5 →「代償：歩数-5」。説明文にも書くこと");

        ImGui::SeparatorText(u8"説明文");
        if (InputTextMultilineKey("desc", r, "desc", 460, 50)) s.dirty = true;
        ImGui::TextDisabled(u8"説明文は手書き（数字が value / count と合っているかは自動でチェック）");

        // バーでの見た目（色つきの枠＋名前＋説明）
        ImGui::SeparatorText(u8"見た目（レリック帯のホバー説明）");
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImU32 frame = ImGui::GetColorU32(RarityColor(r.value("rarity", std::string("common"))));
        dl->AddRectFilled(p, ImVec2(p.x + 48, p.y + 34), frame, 4.0f);
        dl->AddRectFilled(ImVec2(p.x + 3, p.y + 3), ImVec2(p.x + 45, p.y + 31), IM_COL32(20, 20, 28, 255), 3.0f);
        if (auto tex = TextureManager::Get(r.value("icon", std::string())))   // アイコン（レア度の色で染める＝ゲームと同じ）
            dl->AddImage((ImTextureID)Gfx::NativeHandle(tex), ImVec2(p.x + 10, p.y + 3), ImVec2(p.x + 38, p.y + 31),
                ImVec2(0, 0), ImVec2(1, 1), frame);
        ImGui::Dummy(ImVec2(52, 34));
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::TextColored(RarityColor(r.value("rarity", std::string("common"))), "%s", r.value("name", std::string()).c_str());
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 400.0f);
        ImGui::TextUnformatted(r.value("desc", std::string()).c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndGroup();

        // ---- 試す ----
        ImGui::SeparatorText(u8"試す");
        std::string id = r.value("id", std::string());
        bool owned = Owned(id);
        ImGui::Text(owned ? u8"所持中" : u8"未所持");
        ImGui::SameLine();
        if (!owned && ImGui::Button("Save & Give") && Save())
            PlayerDataManager::AddRelic(id);   // 取得時の効果（maxHp / steps）も普通に入手した時と同じく適用される
        if (owned && ImGui::Button("Remove"))
            PlayerDataManager::RemoveRelic(id);
        ImGui::TextDisabled(u8"戦闘開始時の効果は、次の戦闘（または Battle タブの Reload & Reset）から");
    }
}

#endif
