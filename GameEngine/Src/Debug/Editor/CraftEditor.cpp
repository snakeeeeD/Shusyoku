#include "CraftEditor.h"
#include "CraftEditorInternal.h"

#ifdef _DEBUG

#include "CardDataBase.h"
#include "EditorCardOverlay.h"
#include "EditorCommon.h"
#include "EditorHub.h"
#include "EnumNames.h"
#include "MaterialDataBase.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace EditorCommon;
using namespace CraftEditorDetail;   // 中身は CraftEditorData・Preview・List・Edit .cpp（共有は CraftEditorInternal.h）

// ======================================================================
// 公開関数
// ======================================================================
void CraftEditor::Toggle()
{
    s.open = !s.open;
    if (s.open && !s.loaded) LoadAll();
}

bool CraftEditor::IsOpen() { return s.open; }

void CraftEditor::Draw()
{
    if (!s.open) return;

    ImGui::SetNextWindowSize(ImVec2(1250, 760), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Craft Editor", &s.open))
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
    if (s.dirty) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "* unsaved");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", s.status.c_str());
    ImGui::Separator();

    // ---- 左：一覧（素材／土台のタブ）----
    ImGui::BeginChild("Left", ImVec2(300, 0), ImGuiChildFlags_ResizeX);
    if (ImGui::BeginTabBar("CraftTabs"))
    {
        if (ImGui::BeginTabItem(u8"素材")) { s.tab = 0; DrawList(Mats(), s.selMat, false); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem(u8"土台")) { s.tab = 1; DrawList(Bases(), s.selBase, true); ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }
    ImGui::EndChild();
    ImGui::SameLine();

    // ---- 中央：選んだものの中身 ----
    float rightW = 360.0f;
    ImGui::BeginChild("Center", ImVec2(ImGui::GetContentRegionAvail().x - rightW - 8, 0), ImGuiChildFlags_Borders);
    if (s.tab == 0 && s.selMat >= 0 && s.selMat < (int)Mats().size()) DrawMaterial(Mats()[s.selMat]);
    else if (s.tab == 1 && s.selBase >= 0 && s.selBase < (int)Bases().size()) DrawBase(Bases()[s.selBase]);
    else ImGui::TextDisabled("Select a material / base on the left");
    ImGui::EndChild();
    ImGui::SameLine();

    // ---- 右：合成プレビュー ----
    ImGui::BeginChild("Right", ImVec2(0, 0));
    DrawPreviewPanel();
    ImGui::EndChild();

    ImGui::End();
}

void CraftEditor::DrawGameOverlay(SpriteRenderer* sprite, TextRenderer* text)
{
    if (!s.open || !s.overlay || !s.loaded || !s.pvOk) return;
    EditorCardOverlay::Item item = { &s.pvCard, L"合成結果", false };
    EditorCardOverlay::Draw(sprite, text, &item, 1, s.overlayLeft);
}

#else   // Release ではすべて何もしない

void CraftEditor::Toggle() {}
bool CraftEditor::IsOpen() { return false; }
void CraftEditor::Draw() {}
void CraftEditor::DrawGameOverlay(SpriteRenderer*, TextRenderer*) {}

#endif
