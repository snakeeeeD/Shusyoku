#include "RelicEditor.h"
#include "RelicEditorInternal.h"

#ifdef _DEBUG

#include "EditorCommon.h"
#include "EnumNames.h"
#include "PlayerDataManager.h"
#include "RelicManager.h"
#include "TextureManager.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace EditorCommon;
using namespace RelicEditorDetail;   // 中身は RelicEditorData・List・Edit .cpp（共有は RelicEditorInternal.h）

// ======================================================================
// 公開関数
// ======================================================================
void RelicEditor::Toggle()
{
    s.open = !s.open;
    if (s.open && !s.loaded) LoadAll();
}

bool RelicEditor::IsOpen() { return s.open; }

void RelicEditor::Draw()
{
    if (!s.open) return;

    ImGui::SetNextWindowSize(ImVec2(1050, 640), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Relic Editor", &s.open))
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

    ImGui::BeginChild("Left", ImVec2(340, 0), ImGuiChildFlags_ResizeX);
    DrawList();
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("Center", ImVec2(0, 0), ImGuiChildFlags_Borders);
    if (s.sel >= 0 && s.sel < (int)Relics().size()) DrawRelic(Relics()[s.sel]);
    else ImGui::TextDisabled("Select a relic on the left");
    ImGui::EndChild();

    ImGui::End();
}

#else   // Release ではすべて何もしない

void RelicEditor::Toggle() {}
bool RelicEditor::IsOpen() { return false; }
void RelicEditor::Draw() {}

#endif
