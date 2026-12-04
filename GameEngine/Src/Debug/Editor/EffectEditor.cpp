#include "EffectEditor.h"
#include "EffectEditorInternal.h"

#ifdef _DEBUG

using namespace EditorCommon;
using namespace EffectEditorDetail;   // 中身は EffectEditorData・List・Tree .cpp（共有は EffectEditorInternal.h）

namespace
{
    // エフェクトのタブ：左に一覧、右に選んだ演出の木
    void DrawEffectsTab()
    {
        ImGui::BeginChild("Left", ImVec2(320, 0), ImGuiChildFlags_ResizeX);
        DrawList();
        ImGui::EndChild();
        ImGui::SameLine();

        ImGui::BeginChild("Center", ImVec2(0, 0), ImGuiChildFlags_Borders);
        if (s.sel >= 0 && s.sel < (int)Effects().size())
        {
            ojson& e = Effects()[s.sel];
            bool changed = EditGlow(e);
            ImGui::Separator();
            changed |= EditObject(e, "glow");   // glow は上の専用の行で
            if (changed) { s.fxDirty = true; s.fxPending = s.sel; }
        }
        else ImGui::TextDisabled(u8"左の一覧から演出を選ぶ（ダブルクリックで再生）");
        ImGui::EndChild();
    }

    // 画面の仕上げのタブ：層を選んで、その層の値を編集（動かした瞬間に反映）
    void DrawPostTab()
    {
        for (int i = 0; i < (int)Layers().size(); i++)
        {
            if (i > 0) ImGui::SameLine();
            const ojson& L = Layers()[i];
            const std::string name = u8"層" + std::to_string(L.value("layer", i + 1)) + " " + L.value("name", std::string());
            if (ImGui::RadioButton(name.c_str(), s.postSel == i)) s.postSel = i;
        }
        ImGui::SameLine();
        ImGui::TextDisabled(u8"（見えるのは今いる層の戦闘だけ。層は Run タブで移れる）");
        ImGui::Separator();
        if (s.postSel < 0 || s.postSel >= (int)Layers().size()) return;
        ImGui::BeginChild("Post", ImVec2(0, 0), ImGuiChildFlags_Borders);
        if (EditObject(Layers()[s.postSel])) { s.postDirty = true; ApplyPost(); }
        ImGui::EndChild();
    }
}

// ======================================================================
// 公開関数
// ======================================================================
void EffectEditor::Toggle()
{
    s.open = !s.open;
    if (s.open && !s.loaded) LoadAll();
}

bool EffectEditor::IsOpen() { return s.open; }

void EffectEditor::Draw()
{
    if (!s.open)
    {
        if (s.mute) SetMute(false);   // 閉じたら効果音を戻す
        return;
    }

    ImGui::SetNextWindowSize(ImVec2(920, 640), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Effect Editor", &s.open))
    {
        ImGui::End();
        return;
    }

    if (!s.loaded)
    {
        ImGui::TextUnformatted(s.status.c_str());
        if (ImGui::Button("Retry")) LoadAll();
        ImGui::End();
        return;
    }

    if (ImGui::Button("Save")) Save();
    ImGui::SameLine();
    if (ImGui::Button("Revert")) LoadAll();
    ImGui::SameLine();
    if (s.fxDirty || s.postDirty)
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "* unsaved%s%s", s.fxDirty ? " effects" : "", s.postDirty ? " post_look" : "");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", s.status.c_str());
    DrawPlayBar();
    UpdatePlay(ImGui::GetIO().DeltaTime);
    ImGui::Separator();

    if (ImGui::BeginTabBar("Tabs"))
    {
        if (ImGui::BeginTabItem(u8"エフェクト"))   { DrawEffectsTab(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem(u8"画面の仕上げ")) { DrawPostTab();    ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

#else   // Release ではすべて何もしない

void EffectEditor::Toggle() {}
bool EffectEditor::IsOpen() { return false; }
void EffectEditor::Draw() {}

#endif
