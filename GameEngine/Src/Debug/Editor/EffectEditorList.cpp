#include "EffectEditorInternal.h"

#ifdef _DEBUG

#include <cctype>
#include <utility>
#include <vector>

// 演出の一覧（名前で絞り込み・部品の種類の要約・ダブルクリックで再生）と、再生の帯

namespace EffectEditorDetail
{
    namespace
    {
        // 部品の種類の要約（例："burst x3 flash"）。出た瞬間の光がある演出には "*light"、ブルームを変えた演出には "*glow" を足す
        std::string Summary(const ojson& e)
        {
            std::vector<std::pair<std::string, int>> kinds;
            auto add = [&](const std::string& k)
            {
                for (auto& p : kinds) if (p.first == k) { p.second++; return; }
                kinds.push_back({ k, 1 });
            };
            if (e.contains("bursts") && e["bursts"].is_array()) for (size_t i = 0; i < e["bursts"].size(); i++) add("burst");
            if (e.contains("sheets") && e["sheets"].is_array()) for (size_t i = 0; i < e["sheets"].size(); i++) add("sheet");
            if (e.contains("parts") && e["parts"].is_array())
                for (const ojson& p : e["parts"]) add(p.contains("type") && p["type"].is_string() ? p["type"].get<std::string>() : "?");
            std::string out;
            for (auto& [k, n] : kinds)
            {
                if (!out.empty()) out += ' ';
                out += k;
                if (n > 1) out += " x" + std::to_string(n);
            }
            if (e.contains("light")) out += " *light";
            if (e.contains("glow")) out += " *glow";
            return out;
        }

        bool Match(const std::string& id, const char* q)
        {
            if (!q[0]) return true;
            std::string a = id, b = q;
            for (char& c : a) c = (char)tolower((unsigned char)c);
            for (char& c : b) c = (char)tolower((unsigned char)c);
            return a.find(b) != std::string::npos;
        }
    }

    void DrawList()
    {
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##search", u8"名前で絞り込み", s.search, sizeof(s.search));
        ImGui::BeginChild("List");
        for (int i = 0; i < (int)Effects().size(); i++)
        {
            const ojson& e = Effects()[i];
            const std::string id = e.value("id", std::string());
            if (!Match(id, s.search)) continue;
            ImGui::PushID(i);
            if (ImGui::Selectable(id.c_str(), s.sel == i, ImGuiSelectableFlags_AllowDoubleClick))
            {
                s.sel = i;
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) Play();
            }
            ImGui::SameLine();
            ImGui::TextDisabled("%s", Summary(e).c_str());
            ImGui::PopID();
        }
        ImGui::EndChild();
    }

    // 再生の帯：再生・くり返し・高さ・飛ばす・変えたら出し直す・音なし
    void DrawPlayBar()
    {
        ImGui::BeginDisabled(s.sel < 0);
        if (ImGui::Button(u8"再生")) Play();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::Checkbox(u8"くり返す", &s.loop);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(90);
        ImGui::SliderFloat("##loopSec", &s.loopSec, 0.3f, 5.0f, u8"%.1f 秒ごと");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(90);
        ImGui::SliderFloat(u8"高さ", &s.height, 0.0f, 2.0f, "%.2f");
        ImGui::SameLine();
        ImGui::Checkbox(u8"飛ばす", &s.fly);
        ImGui::SetItemTooltip(u8"飛び道具・つなぐ物：画面の左3マスから盤面の中央へ");
        ImGui::SameLine();
        ImGui::Checkbox(u8"変えたら出し直す", &s.replayOnEdit);
        ImGui::SameLine();
        bool mute = s.mute;
        if (ImGui::Checkbox(u8"音なし", &mute)) SetMute(mute);
        ImGui::TextDisabled(u8"盤面の中央に出す（戦闘中に使う）。エフェクトの値は手を離した時に、画面の仕上げは動かした瞬間に反映");
    }

    void UpdatePlay(float dt)
    {
        // 変えた値は、手を離した時（何も操作していない時）にゲームへ入れる。ドラッグの間ずっと入れると、出した演出が毎フレーム消えるため
        if (s.fxPending >= 0 && !ImGui::IsAnyItemActive())
        {
            ApplyEffect(s.fxPending);
            s.fxPending = -1;
            if (s.replayOnEdit) Play();
        }
        if (!s.loop) return;
        s.loopTimer += dt;
        if (s.loopTimer >= s.loopSec) Play();
    }
}

#endif
