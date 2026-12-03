#include "EncounterEditor.h"
#include "EncounterEditorInternal.h"

#ifdef _DEBUG

#include "EditorCommon.h"
#include "EditorHub.h"
#include "EncounterDataBase.h"
#include "TextureManager.h"
#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace EditorCommon;
using namespace EncounterEditorDetail;   // 中身は EncounterEditorData・List・Grid .cpp（共有は EncounterEditorInternal.h）

// ======================================================================
// 公開関数
// ======================================================================
void EncounterEditor::Toggle()
{
    s.open = !s.open;
    if (s.open && !s.loaded) LoadAll();
}

bool EncounterEditor::IsOpen() { return s.open; }

void EncounterEditor::Draw()
{
    if (!s.open) return;

    ImGui::SetNextWindowSize(ImVec2(1180, 680), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Encounter Editor", &s.open))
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

    // ---- 上部：保存まわり ----
    if (ImGui::Button("Save")) Save();
    ImGui::SameLine();
    if (ImGui::Button("Revert")) LoadAll();
    ImGui::SameLine();
    ImGui::BeginDisabled(s.sel < 0);
    if (ImGui::Button("Save & Play in Battle") && Save())
    {
        // 保存した敵の並びで、戦闘をやり直してもらう
        std::vector<EncounterEnemy> list;
        for (auto& e : Encounters()[s.sel]["enemies"])
            list.push_back({ e.value("id", std::string()), e.value("col", 0), e.value("row", 0) });
        EditorHub::RequestBattle(list);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (s.dirty) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "* unsaved");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", s.status.c_str());
    ImGui::Separator();

    // ---- 3列 ----
    ImGui::BeginChild("Left", ImVec2(300, 0), ImGuiChildFlags_ResizeX);
    DrawList();
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("Center", ImVec2(GRID_COLS * CELL + 24, 0));
    if (s.sel >= 0 && s.sel < (int)Encounters().size())
    {
        ojson& enc = Encounters()[s.sel];
        DrawProperties(enc);
        DrawGrid(enc);
        DrawProblems(Validate(s.sel));
        DrawPlacedList(enc);
    }
    else ImGui::TextDisabled("Select an encounter on the left");
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("Right", ImVec2(0, 0));
    DrawPalette();
    ImGui::EndChild();

    ImGui::End();
}

#else   // Release ではすべて何もしない

void EncounterEditor::Toggle() {}
bool EncounterEditor::IsOpen() { return false; }
void EncounterEditor::Draw() {}

#endif
