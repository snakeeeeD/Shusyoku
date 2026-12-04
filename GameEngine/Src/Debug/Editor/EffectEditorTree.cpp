#include "EffectEditorInternal.h"

#ifdef _DEBUG

#include "PlayerDataManager.h"
#include "PostLook.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// JSON の木をそのまま編集する部品（エフェクト・画面の仕上げの両方で使う）
// - 値を変えるだけ。キーを足す・消す・名前を変えることはしない（保存は値だけ書き換えるので、元の書式が残る）
// - 数＝ドラッグ（Ctrl+クリックで直接入力）、色のキー＝色の小窓＋数、文字＝入力欄、true/false＝チェック

namespace EffectEditorDetail
{
    namespace
    {
        constexpr float LABEL_W = 130.0f;   // キーの名前の幅

        // 整数のままにするキー（粒の数・コマ割り）。ほかの整数は、小数も入れられるように小数でいじる
        bool IsIntKey(const std::string& k)
        {
            static const char* KEYS[] = { "count", "breakCount", "cols", "rows", "frames", "startFrame", "strands" };
            for (const char* x : KEYS) if (k == x) return true;
            return false;
        }

        // 変えると壊れるキー（名前・種類・層の番号）は表示だけ
        bool IsReadOnly(const std::string& k) { return k == "id" || k == "type" || k == "layer"; }

        // 色の小窓を出すキー（[r,g,b] / [r,g,b,a] / light の先頭3つ）
        bool IsColorKey(const std::string& k)
        {
            std::string l = k;
            for (char& c : l) c = (char)tolower((unsigned char)c);
            for (const char* x : { "color", "tint", "light", "ambient" }) if (l.find(x) != std::string::npos) return true;
            return false;
        }

        bool IsNumberArray(const ojson& v)
        {
            if (!v.is_array() || v.empty() || v.size() > 8) return false;
            for (const ojson& x : v) if (!x.is_number()) return false;
            return true;
        }

        // キーの説明（名前にマウスを乗せると出る）。obj = true は {..} の見出しの説明
        const char* Hint(const std::string& k, bool obj)
        {
            struct Row { const char* key; bool obj; const char* text; };
            static const Row ROWS[] = {
                { "light",      false, u8"出た瞬間の光：r, g, b, 届く距離, 強さ, 秒（秒が 0 なら光らない）" },
                { "glow",       false, u8"光る物の倍率（1＝層の倍率そのまま、0＝光らせない。大きい炎は下げて白く飛ばさない）" },
                { "bloom",      true,  u8"ブルーム（明るい所のにじみ）" },
                { "threshold",  false, u8"光り始める明るさ" },
                { "knee",       false, u8"光り始めのやわらかさ" },
                { "strength",   false, u8"強さ（bloom＝にじみ／vignette＝四隅の暗さ）" },
                { "wide",       false, u8"広いにじみの強さ" },
                { "grade",      true,  u8"色の掛け算と彩度" },
                { "saturation", false, u8"彩度" },
                { "tone",       true,  u8"明るさ" },
                { "exposure",   false, u8"露出（全体の明るさ）" },
                { "contrast",   false, u8"コントラスト" },
                { "shoulder",   false, u8"これより明るい所をやわらかく 1 へ（白飛びを防ぐ）" },
                { "vignette",   true,  u8"四隅を暗くする（盤面の中央は暗くしない）" },
                { "inner",      false, u8"暗くし始める距離（端＝1）" },
                { "outer",      false, u8"一番暗い距離（四隅＝1.41）" },
                { "glow",       true,  u8"光る物（エフェクト・光る飾りを 1 より明るく描いて、ブルームを乗せる）" },
                { "effects",    false, u8"エフェクトを何倍の明るさで描くか" },
                { "decoName",   false, u8"光る飾り（テクスチャ名に含む文字）" },
                { "deco",       false, u8"光る飾りの明るさの倍率" },
                { "lights",     true,  u8"点光源（書いた層だけ）" },
                { "ambient",    false, u8"背景（地面・光らない飾り）の明るさ。マスとキャラは暗くしない" },
                { "cap",        false, u8"足し合わせた光の上限（大量の爆発でも白く飛ばさない）" },
                { "decoColor",  false, u8"光る飾りの光：色×強さ" },
                { "decoRadius", false, u8"光る飾りの光が届く距離" },
            };
            for (const Row& r : ROWS) if (r.obj == obj && k == r.key) return r.text;
            return nullptr;
        }

        // 小数を短く丸める（0.1f をそのまま入れると 0.10000000149011612 と保存されるため。有効6桁）
        double Tidy(float f)
        {
            char b[32];
            snprintf(b, sizeof(b), "%.6g", f);
            return atof(b);
        }

        // キーの名前（入れ子でも値の列がそろうように、今の字下げから LABEL_W だけ右に値を置く）
        void Label(const std::string& k)
        {
            const float x0 = ImGui::GetCursorPosX();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(k.c_str());
            if (const char* h = Hint(k, false)) ImGui::SetItemTooltip("%s", h);
            if (ImGui::CalcTextSize(k.c_str()).x + ImGui::GetStyle().ItemSpacing.x > LABEL_W) ImGui::SameLine();
            else ImGui::SameLine(x0 + LABEL_W);
        }

        bool EditNumber(const std::string& k, ojson& v)
        {
            if (v.is_number_integer() && IsIntKey(k))
            {
                int i = v.get<int>();
                if (!ImGui::DragInt("##v", &i, 0.2f)) return false;
                v = i;
                return true;
            }
            float f = v.get<float>();
            if (!ImGui::DragFloat("##v", &f, (std::max)(0.005f, std::fabs(f) * 0.01f), 0.0f, 0.0f, "%.4g")) return false;
            v = Tidy(f);
            return true;
        }

        bool EditNumberArray(const std::string& k, ojson& a)
        {
            bool changed = false;
            const int n = (int)a.size();
            if (n >= 3 && IsColorKey(k))
            {
                const int m = (n == 4) ? 4 : 3;   // 4つなら a まで、それ以外（light など）は先頭の3つが色
                float c[4] = { a[0].get<float>(), a[1].get<float>(), a[2].get<float>(), m == 4 ? a[3].get<float>() : 1.0f };
                const ImGuiColorEditFlags fl = ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel
                                             | ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR;
                if (m == 4 ? ImGui::ColorEdit4("##c", c, fl | ImGuiColorEditFlags_AlphaBar) : ImGui::ColorEdit3("##c", c, fl))
                {
                    for (int i = 0; i < m; i++) a[i] = Tidy(c[i]);
                    changed = true;
                }
                ImGui::SameLine();
            }
            const float sp = ImGui::GetStyle().ItemSpacing.x;
            const float w = (std::max)(36.0f, (ImGui::GetContentRegionAvail().x - sp * (n - 1)) / n);
            for (int i = 0; i < n; i++)
            {
                if (i > 0) ImGui::SameLine();
                ImGui::PushID(i);
                ImGui::SetNextItemWidth(w);
                changed |= EditNumber(k, a[i]);
                ImGui::PopID();
            }
            return changed;
        }

        bool EditString(ojson& v)
        {
            char buf[256];
            strncpy_s(buf, v.get<std::string>().c_str(), _TRUNCATE);
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (!ImGui::InputText("##v", buf, sizeof(buf))) return false;
            v = std::string(buf);
            return true;
        }

        bool EditValue(const std::string& k, ojson& v);

        // {..} と [..] の中身を並べる
        bool EditChildren(ojson& v)
        {
            bool changed = false;
            if (v.is_object())
            {
                for (auto it = v.begin(); it != v.end(); ++it) changed |= EditValue(it.key(), it.value());
                return changed;
            }
            for (size_t i = 0; i < v.size(); i++)
            {
                std::string name = "[" + std::to_string(i) + "]";
                if (v[i].is_object() && v[i].contains("type") && v[i]["type"].is_string()) name += " " + v[i]["type"].get<std::string>();
                changed |= EditValue(name, v[i]);
            }
            return changed;
        }

        bool EditValue(const std::string& k, ojson& v)
        {
            if (v.is_structured() && !IsNumberArray(v))   // 入れ子は開け閉めできる見出しに
            {
                const bool open = ImGui::TreeNodeEx(k.c_str(), ImGuiTreeNodeFlags_DefaultOpen);
                if (const char* h = Hint(k, true)) ImGui::SetItemTooltip("%s", h);
                if (!open) return false;
                const bool changed = EditChildren(v);
                ImGui::TreePop();
                return changed;
            }
            ImGui::PushID(k.c_str());
            Label(k);
            bool changed = false;
            if (IsReadOnly(k))         ImGui::TextDisabled("%s", v.is_string() ? v.get<std::string>().c_str() : v.dump().c_str());
            else if (v.is_boolean())   { bool b = v.get<bool>(); if (ImGui::Checkbox("##v", &b)) { v = b; changed = true; } }
            else if (v.is_number())    { ImGui::SetNextItemWidth(160); changed = EditNumber(k, v); }
            else if (v.is_string())    changed = EditString(v);
            else if (IsNumberArray(v)) changed = EditNumberArray(k, v);
            else                       ImGui::TextDisabled("%s", v.dump().c_str());   // null など
            ImGui::PopID();
            return changed;
        }
    }

    bool EditObject(ojson& obj, const char* skipKey)
    {
        if (!skipKey) return EditChildren(obj);
        bool changed = false;
        for (auto it = obj.begin(); it != obj.end(); ++it)
            if (it.key() != skipKey) changed |= EditValue(it.key(), it.value());
        return changed;
    }

    // 演出ごとのブルーム。光る物の明るさ（層の glow.effects）にこの倍率を掛ける：1 + (層 - 1) × glow（EffectManager::Draw と同じ式）
    // 書いていない演出は 1。動かすとキーを足す（保存では、その演出の id の次に入る）
    bool EditGlow(ojson& e)
    {
        const bool has = e.contains("glow") && e["glow"].is_number();
        float g = has ? e["glow"].get<float>() : 1.0f;
        const float x0 = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(u8"ブルーム（glow）");
        ImGui::SetItemTooltip(u8"この演出をどれだけ光らせるか（層の倍率に掛ける）\n"
                              u8"0＝光らせない（ふつうの明るさ。とても明るい色だけ少しにじむ）\n"
                              u8"1＝層の倍率そのまま\n"
                              u8"1より上＝もっと強く（Ctrl+クリックで 3 より上も入れられる）");
        ImGui::SameLine(x0 + LABEL_W);
        ImGui::SetNextItemWidth(220);
        bool changed = false;
        if (ImGui::SliderFloat("##glow", &g, 0.0f, 3.0f, "%.2f")) { e["glow"] = Tidy(g); changed = true; }
        const float layer = PostLook::ForLayer(PlayerDataManager::GetData().layer).fxGlow;
        ImGui::SameLine();
        ImGui::TextDisabled(u8"%s今の層 x%.1f → この演出 x%.2f", has ? "" : u8"（未設定＝1）", layer, 1.0f + (layer - 1.0f) * g);
        return changed;
    }
}

#endif
