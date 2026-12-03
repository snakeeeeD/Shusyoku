#include "EventEditor.h"
#include "EventEditorInternal.h"

#ifdef _DEBUG

#include "EditorCommon.h"
#include "EditorHub.h"
#include "EventDataBase.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace EditorCommon;
using namespace EventEditorDetail;   // 中身は EventEditorData・List・Edit・Preview .cpp（共有は EventEditorInternal.h）

// ======================================================================
// 公開関数
// ======================================================================
void EventEditor::Toggle()
{
    s.open = !s.open;
    if (s.open && !s.loaded) LoadAll();
}

bool EventEditor::IsOpen() { return s.open; }

void EventEditor::Draw()
{
    if (!s.open) return;

    ImGui::SetNextWindowSize(ImVec2(1250, 760), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Event Editor", &s.open))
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
    ImGui::BeginDisabled(s.sel < 0);
    if (ImGui::Button("Save & Open in Game") && Save())
        EditorHub::RequestOpenEvent(Events()[s.sel].value("id", std::string()));
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (s.dirty) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "* unsaved");
    ImGui::SameLine();
    if (EditorHub::IsOpenEventPending())
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), u8"待機中：報酬の窓を閉じるか、ゲームを始めると開く");
    else
        ImGui::TextDisabled("%s", s.status.c_str());
    ImGui::Separator();

    ImGui::BeginChild("Left", ImVec2(300, 0), ImGuiChildFlags_ResizeX);
    DrawList();
    ImGui::EndChild();
    ImGui::SameLine();

    float previewW = 400.0f;
    ImGui::BeginChild("Center", ImVec2(ImGui::GetContentRegionAvail().x - previewW - 8, 0), ImGuiChildFlags_Borders);
    if (s.sel >= 0 && s.sel < (int)Events().size())
    {
        std::vector<std::string> err, warn;
        Validate(s.sel, err, warn);
        DrawProblems(err);
        for (auto& w : warn) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "? %s", w.c_str());
        DrawEvent(Events()[s.sel]);
    }
    else ImGui::TextDisabled("Select an event on the left");
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("Right", ImVec2(0, 0));
    if (s.sel >= 0 && s.sel < (int)Events().size()) DrawPreview(Events()[s.sel]);
    ImGui::EndChild();

    ImGui::End();
}

#else   // Release ではすべて何もしない

void EventEditor::Toggle() {}
bool EventEditor::IsOpen() { return false; }
void EventEditor::Draw() {}

#endif
