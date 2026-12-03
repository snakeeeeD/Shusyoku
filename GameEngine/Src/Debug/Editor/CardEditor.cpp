#include "CardEditor.h"
#include "CardEditorInternal.h"

#ifdef _DEBUG

#include "CardDataBase.h"
#include "CardVisual.h"
#include "EditorCardOverlay.h"
#include "EditorCommon.h"
#include "EditorHub.h"
#include "EnumNames.h"
#include "RangeShape.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace EditorCommon;
using namespace CardEditorDetail;   // 中身は CardEditorData・List・Edit・Preview .cpp（共有は CardEditorInternal.h）

// ======================================================================
// 公開関数
// ======================================================================
void CardEditor::Toggle()
{
    s.open = !s.open;
    if (s.open && !s.loaded) LoadAll();
}

bool CardEditor::IsOpen() { return s.open; }

void CardEditor::Draw()
{
    if (!s.open) return;

    ImGui::SetNextWindowSize(ImVec2(1250, 780), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Card Editor", &s.open))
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

    UpdateParsed();

    // ---- 上部：保存まわり ----
    if (ImGui::Button("Save") && Save()) EditorHub::RequestCardReload("");
    ImGui::SameLine();
    if (ImGui::Button("Revert")) LoadAll();
    ImGui::SameLine();
    ImGui::BeginDisabled(s.sel < 0);
    if (ImGui::Button("Save & Add to Hand") && Save())
        EditorHub::RequestCardReload(Cards()[s.sel].value("id", std::string()));
    ImGui::SameLine();
    if (ImGui::Button("Save & Add Upgraded") && Save())
        EditorHub::RequestCardReload(Cards()[s.sel].value("id", std::string()) + "+");
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (s.dirty) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "* unsaved");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", s.status.c_str());

    ImGui::Checkbox(u8"ゲーム画面にカードを表示", &s.overlay);
    ImGui::SameLine();
    ImGui::Checkbox(u8"左側に出す", &s.overlayLeft);
    if (EditorHub::IsCardReloadPending())   // 保存したが、まだゲーム側で読み直していない
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f),
            u8"保存済み：戦闘中に Debug の Battle タブを開くとゲームに反映（手札も作り直す）");
    }
    ImGui::Separator();

    // ---- 3列 ----
    ImGui::BeginChild("Left", ImVec2(320, 0), ImGuiChildFlags_ResizeX);
    DrawList();
    ImGui::EndChild();
    ImGui::SameLine();

    float rightW = GRID_COLS * CELL + 24;
    ImGui::BeginChild("Center", ImVec2(ImGui::GetContentRegionAvail().x - rightW - 8, 0), ImGuiChildFlags_Borders);
    if (s.sel >= 0 && s.sel < (int)Cards().size())
    {
        std::vector<std::string> err, warn;
        Validate(s.sel, err, warn);
        DrawProblems(err);
        for (auto& w : warn) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "? %s", w.c_str());
        DrawCard(Cards()[s.sel]);
    }
    else ImGui::TextDisabled("Select a card on the left");
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("Right", ImVec2(0, 0));
    if (s.sel >= 0) DrawRangePreview();
    ImGui::EndChild();

    ImGui::End();
}

void CardEditor::DrawGameOverlay(SpriteRenderer* sprite, TextRenderer* text)
{
    if (!s.open || !s.overlay || !s.loaded || !s.parseOk) return;
    EditorCardOverlay::Item items[2] = {
        { &s.base,     L"編集中", false },
        { &s.upgraded, L"強化後", true },
    };
    EditorCardOverlay::Draw(sprite, text, items, s.hasUpgrade ? 2 : 1, s.overlayLeft);
}

#else   // Release ではすべて何もしない

void CardEditor::Toggle() {}
bool CardEditor::IsOpen() { return false; }
void CardEditor::Draw() {}
void CardEditor::DrawGameOverlay(SpriteRenderer*, TextRenderer*) {}

#endif
