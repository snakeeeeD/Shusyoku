#include "EnemyEditorInternal.h"

#ifdef _DEBUG

// 行動の編集（範囲・効果・説明文・アイコン・選ばれ方・演出）

namespace EnemyEditorDetail
{
    // ==================================================================
    // 中央：敵の基本情報と行動
    // ==================================================================
    void DrawTargetEditor(ojson& t)
    {
        if (ComboKey("rangeType", t, "rangeType", RangeNames(), "Adjacent", false, 130)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("range", t, "range", 1, 80)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("minRange", t, "minRange", 0, 80)) s.dirty = true;

        if (ComboKey("approach", t, "approach", ApproachNames(), "None", true, 100)) s.dirty = true;
        if (t.contains("approach"))
        {
            ImGui::SameLine();
            if (InputIntKey("moveRange", t, "moveRange", 1, 80)) s.dirty = true;
        }
        ImGui::SameLine();
        if (CheckboxKey("unavoidable", t, "unavoidable")) s.dirty = true;

        if (ComboKey("anchor", t, "anchor", AnchorNames(), "self", true, 100)) s.dirty = true;
        if (t.value("anchor", std::string()) == "fixed")
        {
            ImGui::SameLine();
            if (InputIntKey("anchorCol", t, "anchorCol", 0, 80)) s.dirty = true;
            ImGui::SameLine();
            if (InputIntKey("anchorRow", t, "anchorRow", 0, 80)) s.dirty = true;
        }
    }

    // 効果1つ。種類ごとに必要な項目だけ出す
    void DrawEffectEditor(ojson& e)
    {
        if (ComboKey("kind", e, "kind", KindNames(), "Damage", false, 130)) s.dirty = true;
        EffectKind k = EnumNames::Parse(EnumNames::EffectKinds, e.value("kind", std::string("Damage")), EffectKind::Damage);
        ImGui::SameLine();
        if (InputIntKey("value", e, "value", 0, 80)) s.dirty = true;

        switch (k)
        {
        case EffectKind::Damage:
            ImGui::SameLine();
            if (InputIntKey("hits", e, "hits", 1, 80)) s.dirty = true;
            break;
        case EffectKind::Block:
            ImGui::SameLine();
            if (ComboKey("applyTo", e, "applyTo", ApplyToNames(), "Self", true, 90)) s.dirty = true;
            break;
        case EffectKind::Buff:
        case EffectKind::Debuff:
            if (ComboKey("buff", e, "buff", BuffNames(), "", false, 130)) s.dirty = true;
            ImGui::SameLine();
            if (InputIntKey("duration", e, "duration", 0, 80)) s.dirty = true;
            ImGui::SameLine();
            if (ComboKey("applyTo", e, "applyTo", ApplyToNames(), k == EffectKind::Buff ? "Self" : "Player", true, 90)) s.dirty = true;
            break;
        case EffectKind::Summon:
            if (ComboKey("summonId", e, "summonId", EnemyIds(), "", false, 160)) s.dirty = true;
            ImGui::SameLine(); ImGui::TextDisabled(u8"value = 体数");
            break;
        case EffectKind::Hatch:
            if (ComboKey("summonId", e, "summonId", EnemyIds(), "", false, 160)) s.dirty = true;
            ImGui::SameLine(); ImGui::TextDisabled(u8"その場でこの敵になる");
            break;
        case EffectKind::AddCard:
            if (ComboKey("card", e, "summonId", CardIds(), "", false, 160)) s.dirty = true;
            ImGui::SameLine();
            if (ComboKey("to", e, "buff", DestNames(), "deck", true, 90)) s.dirty = true;
            ImGui::SameLine(); ImGui::TextDisabled(u8"value = 枚数");
            break;
        case EffectKind::Hazard:
            ImGui::SameLine();
            if (ComboKey("floor", e, "buff", TerrainIds(), "fire", true, 110)) s.dirty = true;
            ImGui::SameLine();
            if (InputIntKey("duration", e, "duration", 0, 80)) s.dirty = true;
            ImGui::TextDisabled(u8"範囲のマスに炎の床。value = やけどの強さ / duration = 残るターン");
            break;
        case EffectKind::Heal:
            ImGui::SameLine(); ImGui::TextDisabled(u8"value 0 = 与ダメージ分を吸収");
            break;
        case EffectKind::MoveToward: case EffectKind::MoveAway:
        case EffectKind::PullPlayer: case EffectKind::KnockbackPlayer: case EffectKind::Coil:
            ImGui::SameLine(); ImGui::TextDisabled(u8"value = マス数");
            break;
        }
    }

    // 説明文の {0} {1} を効果の値に置き換えたもの（ゲームの GetActionText と同じ）
    std::string DescriptionPreview(const ojson& act)
    {
        std::string d = act.value("description", std::string());
        if (!act.contains("effects")) return d;
        for (int i = 0; i < (int)act["effects"].size(); i++)
        {
            std::string key = "{" + std::to_string(i) + "}";
            std::string val = std::to_string(act["effects"][i].value("value", 0));
            size_t pos;
            while ((pos = d.find(key)) != std::string::npos) d.replace(pos, key.size(), val);
        }
        return d;
    }

    // 行動の効果アイコン（ゲームの予告と同じテクスチャ）
    void DrawIntentIcons(const ojson& act)
    {
        if (!act.contains("effects")) return;
        for (auto& j : act["effects"])
        {
            Effect e = ToEffect(j);
            if (!EnemyIntentVisual::ShouldShow(e)) continue;
            ID3D11ShaderResourceView* tex = TextureManager::Get(EnemyIntentVisual::GetIconTexture(e));
            ImGui::SameLine();
            if (tex) ImGui::Image(ImTextureRef((ImTextureID)(intptr_t)tex), ImVec2(18, 18));
            if (EnemyIntentVisual::HasValue(e))
            {
                BuffManager none;
                std::wstring w = EnemyIntentVisual::GetDisplayText(e, none);
                ImGui::SameLine(0, 2); ImGui::Text("%s", ToUtf8(w).c_str());
            }
        }
    }

    void DrawActions(ojson& en)
    {
        if (!en.contains("actions")) en["actions"] = ojson::array();
        ojson& actions = en["actions"];

        int moveFrom = -1, moveTo = -1, removeAt = -1, dupAt = -1;
        for (int a = 0; a < (int)actions.size(); a++)
        {
            ojson& act = actions[a];
            ImGui::PushID(a);

            bool previewing = (s.act == a);
            if (previewing) ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(120, 70, 40, 255));
            std::string title = "#" + std::to_string(a) + "  " + DescriptionPreview(act);
            const ojson sel = act.value("select", ojson::object());
            if (sel.contains("condition")) title += "   [if " + sel.value("condition", std::string()) + "]";
            bool open = ImGui::CollapsingHeader((title + "###act").c_str(), ImGuiTreeNodeFlags_AllowOverlap);
            if (previewing) ImGui::PopStyleColor();
            if (ImGui::IsItemClicked()) s.act = a;     // 開閉したらその行動をプレビュー
            DrawIntentIcons(act);

            if (open)
            {
                ImGui::Indent();
                // ---- 並べ替え・複製・削除（順番モードの敵は並び順＝行動順）----
                if (ImGui::SmallButton("Up") && a > 0) { moveFrom = a; moveTo = a - 1; }
                ImGui::SameLine();
                if (ImGui::SmallButton("Down") && a + 1 < (int)actions.size()) { moveFrom = a; moveTo = a + 1; }
                ImGui::SameLine();
                if (ImGui::SmallButton("Duplicate")) dupAt = a;
                ImGui::SameLine();
                if (ImGui::SmallButton("Delete")) removeAt = a;
                ImGui::SameLine();
                if (ImGui::SmallButton("Preview")) s.act = a;

                if (InputTextKey("description", act, "description", 320)) s.dirty = true;
                ImGui::TextDisabled(u8"{0} {1} ... = effects[0] [1] ... の value");

                DrawActionSelect(act);
                DrawActionTargets(act);
                DrawActionEffects(act);
                DrawActionVfx(act, a);

                ImGui::Unindent();
            }
            ImGui::PopID();
        }

        if (moveFrom >= 0)
        {
            std::swap(actions[moveFrom], actions[moveTo]);
            if (s.act == moveFrom) s.act = moveTo;
            s.dirty = true;
        }
        if (dupAt >= 0)
        {
            actions.insert(actions.begin() + dupAt + 1, actions[dupAt]);
            s.act = dupAt + 1;
            s.dirty = true;
        }
        if (removeAt >= 0)
        {
            actions.erase(actions.begin() + removeAt);
            s.act = 0;
            s.dirty = true;
        }
        if (ImGui::Button("+ Action"))
        {
            actions.push_back(ojson{
                { "description", u8"攻撃、{0}ダメージ" },
                { "target", { { "rangeType", "Adjacent" }, { "range", 1 } } },
                { "effects", ojson::array({ ojson{ { "kind", "Damage" }, { "value", 5 } } }) },
                { "select", { { "chance", 50 } } } });
            s.act = (int)actions.size() - 1;
            s.dirty = true;
        }
    }

    // 行動の選ばれ方（条件・確率・1戦で使える回数）
    void DrawActionSelect(ojson& act)
    {
        ImGui::SeparatorText("select");
        if (!act.contains("select")) act["select"] = ojson::object();
        ojson& sl = act["select"];
        if (ComboKey("condition", sl, "condition", ConditionNames(), "", true, 120)) s.dirty = true;
        if (sl.contains("condition"))
        {
            ImGui::SameLine();
            if (InputIntKey("conditionValue", sl, "conditionValue", 0, 80)) s.dirty = true;
        }
        ImGui::SameLine();
        if (InputIntKey("chance", sl, "chance", 100, 80)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("maxUses", sl, "maxUses", 0, 80)) s.dirty = true;   // 1戦で使える回数（0=無制限）
    }

    // 行動の範囲（追加の範囲も。足す・消す）
    void DrawActionTargets(ojson& act)
    {
        ImGui::SeparatorText("target");
        if (!act.contains("target")) act["target"] = ojson::object();
        ImGui::PushID("target");
        DrawTargetEditor(act["target"]);
        ImGui::PopID();

        if (act.contains("extraTargets"))
        {
            int rm = -1;
            for (int t = 0; t < (int)act["extraTargets"].size(); t++)
            {
                ImGui::PushID(100 + t);
                ImGui::SeparatorText(("extraTarget " + std::to_string(t)).c_str());
                DrawTargetEditor(act["extraTargets"][t]);
                if (ImGui::SmallButton("remove extra")) rm = t;
                ImGui::PopID();
            }
            if (rm >= 0)
            {
                act["extraTargets"].erase(act["extraTargets"].begin() + rm);
                if (act["extraTargets"].empty()) act.erase("extraTargets");
                s.dirty = true;
            }
        }
        if (ImGui::SmallButton("+ extra target"))
        {
            if (!act.contains("extraTargets")) act["extraTargets"] = ojson::array();
            act["extraTargets"].push_back(ojson{ { "rangeType", "Row" }, { "range", 1 } });
            s.dirty = true;
        }
    }

    // 行動の効果の一覧（足す・消す）
    void DrawActionEffects(ojson& act)
    {
        ImGui::SeparatorText("effects");
        if (!act.contains("effects")) act["effects"] = ojson::array();
        int rmE = -1;
        for (int i = 0; i < (int)act["effects"].size(); i++)
        {
            ImGui::PushID(200 + i);
            ImGui::Text("[%d]", i);
            ImGui::SameLine();
            DrawEffectEditor(act["effects"][i]);
            ImGui::SameLine();
            if (ImGui::SmallButton("x")) rmE = i;
            ImGui::PopID();
        }
        if (rmE >= 0) { act["effects"].erase(act["effects"].begin() + rmE); s.dirty = true; }
        if (ImGui::SmallButton("+ effect"))
        {
            act["effects"].push_back(ojson{ { "kind", "Damage" }, { "value", 1 } });
            s.dirty = true;
        }
    }

    // 行動の演出（種類ごとに1行。再生は右の盤面）
    void DrawActionVfx(ojson& act, int a)
    {
        ImGui::SeparatorText("vfx");
        if (VfxRow(act, a, "vfx", "", u8"命中した時、プレイヤーの位置（未指定なら smash）")) s.dirty = true;
        if (VfxRow(act, a, "selfVfx", "", u8"行動した時、敵自身の位置（バフ・構えなど）")) s.dirty = true;
        if (VfxRow(act, a, "originVfx", "", u8"行動した時、敵の口から攻撃の向きへ（ブレス・吐く攻撃）")) s.dirty = true;
        if (VfxRow(act, a, "aroundVfx", "", u8"周り全体の攻撃で、衝撃波の代わりに1つ（なぎ払いなど）")) s.dirty = true;
        if (VfxRow(act, a, "allyVfx", "", u8"行動した時、自分から味方の1体ずつへ飛ばす（楔を強化する）")) s.dirty = true;
        if (VfxRow(act, a, "summonVfx", "", u8"召喚した敵が出たマス（書かなければ summon）")) s.dirty = true;
        if (VfxRow(act, a, "startVfx", "", u8"行動が始まった瞬間、敵の位置（予備動作より前。咆哮など）")) s.dirty = true;
        if (VfxRow(act, a, "missVfx", "", u8"攻撃が外れた時だけ、敵の位置（悔しがる咆哮など）")) s.dirty = true;
        if (InputFloatKey("startLead(sec)", act, "startLead", 0.0f, 90)) s.dirty = true;
        ImGui::SameLine(); ImGui::TextDisabled(u8"startVfx を出してから行動までに待つ秒数（0＝すぐ）");
        if (VfxRow(act, a, "impactVfx", "", u8"着弾点（当たり外れに関係なし）")) s.dirty = true;
        if (VfxRow(act, a, "hitVfx", "", u8"1発当たるたび、プレイヤーの位置（当たったら vfx・範囲の演出の代わり）")) s.dirty = true;
        if (VfxRow(act, a, "areaVfx", "area_burst", u8"範囲の各マス（未指定なら area_burst）")) s.dirty = true;
        if (VfxRow(act, a, "windupVfx", "", u8"着弾の前に飛ばす演出")) s.dirty = true;
        if (act.contains("windupVfx") || act.contains("windupShake"))
        {
            ImGui::SameLine();
            if (InputFloatKey("windup(sec)", act, "windup", 0.0f, 90)) s.dirty = true;
            ImGui::SameLine(); ImGui::TextDisabled(u8"着弾までダメージを待つ");
        }
        if (InputFloatKey("windupShake", act, "windupShake", 0.0f, 90)) s.dirty = true;
        ImGui::SameLine(); ImGui::TextDisabled(u8"タメ（windup 秒）の間ぶるぶる震える幅（0.06 くらい）");
    }
}

#endif
