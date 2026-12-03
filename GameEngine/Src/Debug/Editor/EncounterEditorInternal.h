#pragma once
// EncounterEditor の中だけで使う共有（EncounterEditor*.cpp から include）。外から呼ぶのは EncounterEditor.h の関数だけ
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

namespace EncounterEditorDetail
{
    using namespace EditorCommon;

    inline constexpr float CELL = 64.0f;   // エディタ上の1マスの大きさ(px)

    inline const char* ENCOUNTER_PATH = "Assets/Data/encounters.json";

    inline const char* BACKUP_PATH    = "Assets/Data/encounters.json.bak";

    inline const char* CATEGORIES[] = { "normal", "elite", "event", "boss" };

    inline constexpr int CATEGORY_COUNT = 4;

    // ---- エディタの状態 ----
    struct State
    {
        bool open = false;
        bool loaded = false;
        bool dirty = false;           // 未保存の変更あり

        JsonFile file;                // encounters.json そのもの

        int sel = -1;                 // 選択中のエンカウント（doc["encounters"] の添字）
        int layerFilter = 0;          // 0 = すべて
        int catFilter = -1;           // -1 = すべて
        int palette = -1;             // 置く敵（EnemyDefs の添字）
        int placed = -1;              // 選択中の配置済み敵（enemies の添字）
        int drag = -1;                // ドラッグ中の配置済み敵

        std::string status;
    };

    inline State s;

    inline ojson& Encounters() { return s.file.doc["encounters"]; }

    // ---- 関数（定義は EncounterEditorData.cpp / EncounterEditorList.cpp / EncounterEditorGrid.cpp） ----
    void LoadAll();
    std::vector<std::pair<int, int>> CellsOf(const ojson& e);
    std::vector<std::pair<int, int>> ShapeOf(const std::string& id);
    bool CanPlace(const ojson& enemies, const std::string& id, int col, int row, int ignore);
    std::vector<std::string> Validate(int index);
    bool Save();
    std::string UniqueId(const std::string& base);
    bool PassFilter(const ojson& enc);
    void DrawEnemyImage(ImDrawList* dl, const std::string& id, ImVec2 p0, ImVec2 p1, ImU32 tint);
    void DrawList();
    void DrawProperties(ojson& enc);
    void DrawGrid(ojson& enc);
    void DrawPlacedList(ojson& enc);
    void DrawPalette();
}

#endif
