#include "EnemyEditor.h"
#include "EnemyEditorInternal.h"

#ifdef _DEBUG

// 敵エディタ（窓・保存）。中身は EnemyEditorFx / Range / Validate / List / Actions / Preview .cpp（共有は EnemyEditorInternal.h）

using namespace EnemyEditorDetail;

namespace EnemyEditorDetail
{
    void LoadAll()
    {
        ReloadIdLists();
        if (!s.file.Load(ENEMY_PATH) || !s.file.doc.contains("enemies") || !s.file.doc["enemies"].is_array())
        {
            s.loaded = false;
            s.status = s.file.error.empty() ? "enemies.json has no \"enemies\" array" : s.file.error;
            return;
        }
        s.loaded = true;
        s.dirty = false;
        if (s.sel >= (int)Enemies().size()) s.sel = -1;
        s.status = "Loaded " + std::to_string(Enemies().size()) + " enemies";
    }

    bool Save()
    {
        for (int i = 0; i < (int)Enemies().size(); i++)
        {
            std::vector<std::string> err, warn;
            Validate(i, err, warn);
            if (!err.empty())
            {
                s.sel = i;
                s.status = "Save blocked: fix the problems of " + Enemies()[i].value("id", std::string("?"));
                return false;
            }
        }
        if (!s.file.Save(ENEMY_PATH, BACKUP_PATH)) { s.status = s.file.error; return false; }
        EnemyDataBase::Reload();
        ReloadIdLists();
        s.dirty = false;
        s.status = "Saved (backup: enemies.json.bak)";
        return true;
    }
}


// ======================================================================
// 公開関数
// ======================================================================
void EnemyEditor::Toggle()
{
    s.open = !s.open;
    if (s.open && !s.loaded) LoadAll();
}

bool EnemyEditor::IsOpen() { return s.open; }

void EnemyEditor::Draw()
{
    if (!s.open) return;

    ImGui::SetNextWindowSize(ImVec2(1320, 780), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Enemy Editor", &s.open))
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
    if (ImGui::Button("Save & Test in Battle") && Save())
    {
        // プレビューの位置に、この敵1体だけで戦闘をやり直してもらう
        EditorHub::RequestBattle({ { Enemies()[s.sel].value("id", std::string()), s.ec, s.er } });
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (s.dirty) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "* unsaved");
    ImGui::SameLine();
    ImGui::TextDisabled("%s", s.status.c_str());
    ImGui::Separator();

    // ---- 3列 ----
    ImGui::BeginChild("Left", ImVec2(230, 0), ImGuiChildFlags_ResizeX);
    DrawList();
    ImGui::EndChild();
    ImGui::SameLine();

    float previewW = GRID_COLS * CELL + 24;
    ImGui::BeginChild("Center", ImVec2(ImGui::GetContentRegionAvail().x - previewW - 8, 0), ImGuiChildFlags_Borders);
    if (s.sel >= 0 && s.sel < (int)Enemies().size())
    {
        ojson& en = Enemies()[s.sel];
        std::vector<std::string> err, warn;
        Validate(s.sel, err, warn);
        DrawProblems(err);
        for (auto& w : warn) ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "? %s", w.c_str());
        DrawBasics(en);
        ImGui::SeparatorText("actions");
        DrawActions(en);
    }
    else ImGui::TextDisabled("Select an enemy on the left");
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("Right", ImVec2(0, 0));
    if (s.sel >= 0 && s.sel < (int)Enemies().size()) DrawPreview(Enemies()[s.sel]);
    ImGui::EndChild();

    ImGui::End();
}

#else   // Release ではすべて何もしない

void EnemyEditor::Toggle() {}
bool EnemyEditor::IsOpen() { return false; }
void EnemyEditor::Draw() {}

#endif

