#include "EventEditorInternal.h"

#ifdef _DEBUG

// 見た目のプレビュー

namespace EventEditorDetail
{
    // ==================================================================
    // 右：プレビュー（選択肢と結果のまとめ）
    // ==================================================================
    void DrawPreview(const ojson& ev)
    {
        ImGui::SeparatorText("Preview");
        ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.6f, 1.0f), "%s", ev.value("title", std::string()).c_str());
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 380.0f);
        ImGui::TextUnformatted(ev.value("desc", std::string()).c_str());
        ImGui::PopTextWrapPos();

        ImGui::SetNextItemWidth(100);
        ImGui::InputInt(u8"所持ゴールド(仮)", &s.previewGold);

        if (!ev.contains("choices")) return;
        for (auto& ch : ev["choices"])
        {
            // 必要なゴールド（SceneManager::ChoiceEnabled と同じ計算）
            int need = 0;
            if (ch.contains("outcomes"))
                for (auto& o : ch["outcomes"])
                    if (o.value("type", std::string()) == "gold" && o.value("value", 0) < 0) need += -o.value("value", 0);
            bool enabled = s.previewGold >= need;

            ImGui::Separator();
            ImGui::TextColored(enabled ? ImVec4(1, 1, 1, 1) : ImVec4(0.45f, 0.45f, 0.45f, 1), "[ %s ]",
                ch.value("label", std::string()).c_str());
            if (!enabled) { ImGui::SameLine(); ImGui::TextDisabled(u8"(%dG 必要)", need); }
            if (ch.contains("outcomes"))
                for (auto& o : ch["outcomes"]) ImGui::BulletText("%s", Summary(o).c_str());
            ImGui::TextColored(ImVec4(0.7f, 1.0f, 0.7f, 1), "-> %s", ch.value("result", std::string()).c_str());
        }
        ImGui::Separator();
        ImGui::TextDisabled(u8"見た目の確認は「Save & Open in Game」で本物のイベント画面を開く");
        ImGui::TextDisabled(u8"（選ぶと結果は実際にセーブデータへ反映されます）");
    }
}

#endif
