#include "CardEditorInternal.h"

#ifdef _DEBUG

// カードの編集（効果・演出・タグ・強化・本体）

namespace CardEditorDetail
{
    // ==================================================================
    // JSON 編集の小さな部品（既定値なら項目ごと消して、JSON を散らかさない）
    // ==================================================================
    bool FlagKey(const char* label, ojson& obj, const char* key)
    {
        bool v = obj.value(key, false);
        if (!ImGui::Checkbox(label, &v)) return false;
        if (v) obj[key] = true; else obj.erase(key);
        return true;
    }

    bool IntKeyOmitZero(const char* label, ojson& obj, const char* key, float width)
    {
        int v = obj.value(key, 0);
        ImGui::SetNextItemWidth(width);
        if (!ImGui::InputInt(label, &v)) return false;
        if (v != 0) obj[key] = v; else obj.erase(key);
        return true;
    }

    // ==================================================================
    // 中央：カードの中身
    // ==================================================================
    // 効果ブロック1つ（mainEffect / subEffect / onHitEffect ...）
    void DrawEffectBlock(ojson& card, const char* key, const char* hint, bool required)
    {
        ImGui::PushID(key);
        bool isAllEnemy = std::string(key) == "allEnemyEffect";   // 種類なし・全敵へバフ/デバフ

        if (!card.contains(key))
        {
            if (ImGui::SmallButton((std::string("+ ") + key).c_str()))
            {
                card[key] = isAllEnemy
                    ? ojson{ { "buffType", "Weak" }, { "value", 1 }, { "duration", 1 } }
                    : ojson{ { "type", "Damage" }, { "value", 1 } };
                s.dirty = true;
            }
            ImGui::SameLine(); ImGui::TextDisabled("%s", hint);
            ImGui::PopID();
            return;
        }

        ojson& e = card[key];
        ImGui::SeparatorText(key);
        ImGui::TextDisabled("%s", hint);

        CardEffectType t = CardEffectType::None;
        if (!isAllEnemy)
        {
            if (ComboKey("type", e, "type", EffectNames(), "None", false, 140)) s.dirty = true;
            t = EnumNames::Parse(EnumNames::CardEffectTypes, e.value("type", std::string()), CardEffectType::None);
            ImGui::SameLine();
        }
        if (InputIntKey("value", e, "value", 0, 90)) s.dirty = true;

        bool buff = isAllEnemy || t == CardEffectType::ApplyBuff || t == CardEffectType::ApplyDebuff;
        if (buff)
        {
            ImGui::SameLine();
            if (ComboKey("buffType", e, "buffType", BuffNames(), "", false, 130)) s.dirty = true;
        }
        if (buff || e.contains("duration"))
        {
            ImGui::SameLine();
            if (IntKeyOmitZero("duration", e, "duration")) s.dirty = true;
        }
        if (t == CardEffectType::CreateCard || e.contains("cardId"))
        {
            if (ComboKey("cardId", e, "cardId", CardIds(), "", true, 180)) s.dirty = true;
        }
        if (t == CardEffectType::PlaceTrap || t == CardEffectType::PlaceTrapArea || e.contains("trapType"))
        {
            if (ComboKey("trapType", e, "trapType", TerrainIds(), "", true, 140)) s.dirty = true;
        }

        if (!required && ImGui::SmallButton((std::string("remove ") + key).c_str()))
        {
            card.erase(key);
            s.dirty = true;
        }
        ImGui::PopID();
    }

    // vfx は文字列1つか配列。元の形を保って書き戻す
    void DrawVfx(ojson& c)
    {
        std::vector<std::string> list;
        bool wasString = c.contains("vfx") && c["vfx"].is_string();
        if (wasString) list.push_back(c["vfx"].get<std::string>());
        else if (c.contains("vfx") && c["vfx"].is_array())
            for (auto& v : c["vfx"]) if (v.is_string()) list.push_back(v.get<std::string>());

        bool changed = false;
        int removeAt = -1;
        auto names = VfxNames();
        for (int i = 0; i < (int)list.size(); i++)
        {
            ImGui::PushID(i);
            ojson tmp = { { "v", list[i] } };
            if (ComboKey("##vfx", tmp, "v", names, "", false, 160)) { list[i] = tmp["v"].get<std::string>(); changed = true; }
            ImGui::SameLine();
            if (ImGui::SmallButton("x")) removeAt = i;
            ImGui::SameLine();
            ImGui::PopID();
        }
        if (removeAt >= 0) { list.erase(list.begin() + removeAt); changed = true; }
        if (ImGui::SmallButton("+ vfx")) { list.push_back(names.empty() ? "slash" : names.front()); changed = true; }
        ImGui::SameLine(); ImGui::TextDisabled(u8"使用時の演出（複数可）");
        // 当たる前に出す演出（隕石が落ちてくる）と、当たるまでの秒（敵の windupVfx / windup と同じ）
        if (ComboKey("windupVfx", c, "windupVfx", names, "", true, 160)) s.dirty = true;
        if (c.contains("windupVfx")) { ImGui::SameLine(); if (InputFloatKey("windup(sec)", c, "windup", 0.0f, 90)) s.dirty = true; }
        // 詠唱：置いて、この数の敵のターンの終わりに発動。置いた時の演出と、当たるマスごとの演出
        if (IntKeyOmitZero("chant", c, "chant")) s.dirty = true;
        ImGui::SameLine();
        if (ComboKey("chantVfx", c, "chantVfx", names, "", true, 140)) s.dirty = true;
        ImGui::SameLine();
        if (ComboKey("areaVfx", c, "areaVfx", names, "", true, 140)) s.dirty = true;
        // 残響：同じマスに、後のターンの詠唱も置く数と、1つごとに増えるダメージ
        if (IntKeyOmitZero("echo", c, "echo")) s.dirty = true;
        ImGui::SameLine();
        if (IntKeyOmitZero("echoGrow", c, "echoGrow")) s.dirty = true;

        if (!changed) return;
        if (list.empty()) c.erase("vfx");
        else if (list.size() == 1 && (wasString || !c.contains("vfx"))) c["vfx"] = list[0];
        else c["vfx"] = list;
        s.dirty = true;
    }

    // tags はカンマ区切りで編集
    void DrawTags(ojson& c)
    {
        std::string joined;
        if (c.contains("tags"))
        {
            if (c["tags"].is_array())
                for (auto& t : c["tags"]) { if (!joined.empty()) joined += ", "; if (t.is_string()) joined += t.get<std::string>(); }
            else if (c["tags"].is_string()) joined = c["tags"].get<std::string>();
        }
        char buf[256];
        snprintf(buf, sizeof(buf), "%s", joined.c_str());
        ImGui::SetNextItemWidth(260);
        if (ImGui::InputText("tags", buf, sizeof(buf)))
        {
            ojson arr = ojson::array();
            std::string cur;
            for (const char* p = buf;; p++)
            {
                if (*p == ',' || *p == '\0')
                {
                    size_t a = cur.find_first_not_of(' '), b = cur.find_last_not_of(' ');
                    if (a != std::string::npos) arr.push_back(cur.substr(a, b - a + 1));
                    cur.clear();
                    if (*p == '\0') break;
                }
                else cur += *p;
            }
            c["tags"] = arr;
            s.dirty = true;
        }
        ImGui::SameLine(); ImGui::TextDisabled(u8"カンマ区切り（報酬の出やすさに使う軸）");
    }

    void DrawUpgrade(ojson& c)
    {
        ImGui::SeparatorText("upgrade (+)");
        if (!c.contains("upgrade"))
        {
            if (ImGui::SmallButton("+ upgrade")) { c["upgrade"] = ojson{ { "mainValue", 1 } }; s.dirty = true; }
            ImGui::SameLine(); ImGui::TextDisabled(u8"強化版（id+）を作らない");
            return;
        }
        ojson& u = c["upgrade"];
        ImGui::TextDisabled(u8"元の値に足す量（0 は書かない）");
        if (IntKeyOmitZero("mainValue", u, "mainValue")) s.dirty = true;
        ImGui::SameLine();
        if (IntKeyOmitZero("subValue", u, "subValue")) s.dirty = true;
        ImGui::SameLine();
        if (IntKeyOmitZero("onHitValue", u, "onHitValue")) s.dirty = true;
        if (IntKeyOmitZero("onHitDuration", u, "onHitDuration")) s.dirty = true;
        ImGui::SameLine();
        if (IntKeyOmitZero("onDiscardValue", u, "onDiscardValue")) s.dirty = true;
        ImGui::SameLine();
        if (IntKeyOmitZero("duration", u, "duration")) s.dirty = true;
        if (IntKeyOmitZero("cost", u, "cost")) s.dirty = true;
        ImGui::SameLine();
        if (IntKeyOmitZero("mana", u, "mana")) s.dirty = true;
        ImGui::SameLine();
        if (IntKeyOmitZero("hits", u, "hits")) s.dirty = true;
        ImGui::SameLine();
        if (IntKeyOmitZero("range", u, "range")) s.dirty = true;
        if (ComboKey("rangeType", u, "rangeType", RangeNames(), "", true, 130)) s.dirty = true;

        bool overrideDesc = u.contains("description");
        if (ImGui::Checkbox(u8"説明文を差し替える", &overrideDesc))
        {
            if (overrideDesc) u["description"] = c.value("description", std::string());
            else u.erase("description");
            s.dirty = true;
        }
        if (overrideDesc && InputTextMultilineKey("description##up", u, "description", 360, 50)) s.dirty = true;   // 改行を含む説明も編集できるよう複数行

        if (ImGui::SmallButton("remove upgrade")) { c.erase("upgrade"); s.dirty = true; }
    }

    void DrawCard(ojson& c)
    {
        // ---- 基本 ----
        if (InputTextKey("id", c, "id", 200)) s.dirty = true;
        ImGui::SameLine(); ImGui::TextDisabled(u8"(変えるとデッキ・合成素材などの参照が切れる)");
        if (InputTextKey("name", c, "name", 200)) s.dirty = true;
        if (ComboKey("type", c, "type", TypeNames(), "Attack", false, 100)) s.dirty = true;
        ImGui::SameLine();
        if (ComboKey("rarity", c, "rarity", RarityNames(), "Common", false, 110)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("cost", c, "cost", 1, 80)) s.dirty = true;
        ImGui::SameLine();
        if (IntKeyOmitZero("mana", c, "mana")) s.dirty = true;          // 魔力のコスト（HPを魔力にして払う）

        if (ComboKey("rangeType", c, "rangeType", RangeNames(), "None", false, 130)) s.dirty = true;
        ImGui::SameLine();
        if (InputIntKey("range", c, "range", 0, 80)) s.dirty = true;
        ImGui::SameLine();
        if (IntKeyOmitZero("minRange", c, "minRange")) s.dirty = true;  // これより近いマスは狙えない（隣は撃てない＝2）
        ImGui::SameLine();
        if (IntKeyOmitZero("blast", c, "blast")) s.dirty = true;        // 爆風：狙ったマスの周りにも当たる（1＝3×3）
        ImGui::SameLine();
        if (ComboKey("needTargetBuff", c, "needTargetBuff", BuffNames(), "", true, 110)) s.dirty = true;   // 狙うマスの敵に要るデバフ（延焼＝Burn）
        ImGui::SameLine();
        if (IntKeyOmitZero("hits", c, "hits")) s.dirty = true;

        if (InputTextMultilineKey("description", c, "description", 420, 60)) s.dirty = true;   // 改行を含む説明文も編集できるよう複数行
        {
            std::string ph;
            for (const char* p : EnumNames::CardPlaceholders) { ph += p; ph += " "; }
            ImGui::TextDisabled(u8"差し込み: %s", ph.c_str());
        }
        DrawTags(c);
        DrawVfx(c);

        // ---- フラグ ----
        ImGui::SeparatorText("flags");
        if (FlagKey("exhaust", c, "exhaust")) s.dirty = true;               ImGui::SameLine();
        if (FlagKey("pierce", c, "pierce")) s.dirty = true;                 ImGui::SameLine();
        if (FlagKey("hitAll", c, "hitAll")) s.dirty = true;                 ImGui::SameLine();
        if (FlagKey("dash", c, "dash")) s.dirty = true;                     ImGui::SameLine();
        if (IntKeyOmitZero("stepBack", c, "stepBack")) s.dirty = true;      ImGui::SameLine();
        if (FlagKey("retain", c, "retain")) s.dirty = true;                 ImGui::SameLine();
        if (FlagKey("ethereal", c, "ethereal")) s.dirty = true;
        if (FlagKey("unplayable", c, "unplayable")) s.dirty = true;         ImGui::SameLine();
        if (FlagKey("starter", c, "starter")) s.dirty = true;               ImGui::SameLine();
        if (FlagKey("generated", c, "generated")) s.dirty = true;           ImGui::SameLine();
        if (FlagKey("drawBeforeDiscard", c, "drawBeforeDiscard")) s.dirty = true;
        if (FlagKey("scaleByTrapCount", c, "scaleByTrapCount")) s.dirty = true; ImGui::SameLine();
        if (FlagKey("scaleByFaith", c, "scaleByFaith")) s.dirty = true;     ImGui::SameLine();
        if (IntKeyOmitZero("sanctuaryHits", c, "sanctuaryHits")) s.dirty = true; ImGui::SameLine();
        if (IntKeyOmitZero("movedBonus", c, "movedBonus")) s.dirty = true;  ImGui::SameLine();
        if (IntKeyOmitZero("selfDamage", c, "selfDamage")) s.dirty = true;  ImGui::SameLine();
        if (IntKeyOmitZero("endTurnDamage", c, "endTurnDamage")) s.dirty = true;
        // 呪い用：手札にある間、敵の予告を隠す／ターン終了時に手札にあると捨て札へカードを加える
        if (FlagKey("hideIntent", c, "hideIntent")) s.dirty = true;         ImGui::SameLine();
        if (FlagKey("permanent", c, "permanent")) s.dirty = true;           ImGui::SameLine();
        if (ComboKey("endTurnAddCard", c, "endTurnAddCard", CardIds(), "", true, 180)) s.dirty = true;

        // ---- 効果の部品 ----
        DrawEffectBlock(c, "mainEffect", u8"メインの効果（必須）", true);
        DrawEffectBlock(c, "subEffect", u8"サブ効果（ドロー・エナジー・自己バフなど）", false);
        DrawEffectBlock(c, "onHitEffect", u8"敵に当たった時の効果", false);
        DrawEffectBlock(c, "onHitEffect2", u8"当たった時の2つ目の効果", false);
        DrawEffectBlock(c, "onDiscardEffect", u8"捨てられた時の効果", false);
        DrawEffectBlock(c, "allEnemyEffect", u8"使った時に全ての敵へバフ／デバフ", false);

        DrawUpgrade(c);
    }
}

#endif
