#include "EncounterEditorInternal.h"

#ifdef _DEBUG

// 読み書きと検証（敵を置けるか・敵の形）

namespace EncounterEditorDetail
{
    void LoadAll()
    {
        ReloadIdLists();
        if (!s.file.Load(ENCOUNTER_PATH) || !s.file.doc.contains("encounters") || !s.file.doc["encounters"].is_array())
        {
            s.loaded = false;
            s.status = s.file.error.empty() ? "encounters.json has no \"encounters\" array" : s.file.error;
            return;
        }
        s.loaded = true;
        s.dirty = false;
        s.placed = s.drag = -1;
        if (s.sel >= (int)Encounters().size()) s.sel = -1;
        s.status = "Loaded " + std::to_string(Encounters().size()) + " encounters, "
            + std::to_string(EnemyDefs().size()) + " enemies";
    }

    // ==================================================================
    // 補助
    // ==================================================================
    // 配置済みの敵1体が占めるマス
    std::vector<std::pair<int, int>> CellsOf(const ojson& e)
    {
        std::vector<std::pair<int, int>> cells;
        int col = e.value("col", 0), row = e.value("row", 0);
        const EnemyDef* d = FindEnemy(e.value("id", std::string()));
        if (!d) { cells.push_back({ col, row }); return cells; }
        for (auto& [dc, dr] : d->shape) cells.push_back({ col + dc, row + dr });
        return cells;
    }

    std::vector<std::pair<int, int>> ShapeOf(const std::string& id)
    {
        const EnemyDef* d = FindEnemy(id);
        return d ? d->shape : std::vector<std::pair<int, int>>{ { 0, 0 } };
    }

    // id の敵を (col,row) に置けるか。ignore は判定から外す配置済みの敵（移動中の自分）
    bool CanPlace(const ojson& enemies, const std::string& id, int col, int row, int ignore)
    {
        std::set<std::pair<int, int>> used;
        for (int i = 0; i < (int)enemies.size(); i++)
        {
            if (i == ignore) continue;
            for (auto& c : CellsOf(enemies[i])) used.insert(c);
        }
        for (auto& [dc, dr] : ShapeOf(id))
        {
            int c = col + dc, r = row + dr;
            if (!InBounds(c, r)) return false;
            if (c == PLAYER_COL && r == PLAYER_ROW) return false;
            if (used.count({ c, r })) return false;
        }
        return true;
    }

    // 1つのエンカウントの問題点
    std::vector<std::string> Validate(int index)
    {
        std::vector<std::string> out;
        const ojson& enc = Encounters()[index];
        std::string encId = enc.value("id", std::string());

        if (encId.empty()) out.push_back("id is empty");
        for (int i = 0; i < (int)Encounters().size(); i++)
            if (i != index && !encId.empty() && Encounters()[i].value("id", std::string()) == encId)
            { out.push_back("duplicate id: " + encId); break; }

        if (!enc.contains("enemies") || enc["enemies"].empty())
        {
            out.push_back("no enemies");
            return out;
        }

        std::set<std::pair<int, int>> used;
        const ojson& enemies = enc["enemies"];
        for (int i = 0; i < (int)enemies.size(); i++)
        {
            std::string id = enemies[i].value("id", std::string());
            if (!FindEnemy(id)) out.push_back("unknown enemy: " + id);
            for (auto& [c, r] : CellsOf(enemies[i]))
            {
                if (!InBounds(c, r))
                    out.push_back(id + " is out of the grid (" + std::to_string(c) + "," + std::to_string(r) + ")");
                else if (c == PLAYER_COL && r == PLAYER_ROW)
                    out.push_back(id + " is on the player start cell");
                else if (!used.insert({ c, r }).second)
                    out.push_back(id + " overlaps another enemy at (" + std::to_string(c) + "," + std::to_string(r) + ")");
            }
        }
        return out;
    }

    bool Save()
    {
        // 問題があるエンカウントが1つでもあれば保存しない（壊れたデータをゲームに渡さない）
        for (int i = 0; i < (int)Encounters().size(); i++)
            if (!Validate(i).empty())
            {
                s.sel = i;
                s.status = "Save blocked: fix the problems of " + Encounters()[i].value("id", std::string("?"));
                return false;
            }

        if (!s.file.Save(ENCOUNTER_PATH, BACKUP_PATH))
        {
            s.status = s.file.error;
            return false;
        }
        EncounterDataBase::Reload();
        s.dirty = false;
        s.status = "Saved (backup: encounters.json.bak)";
        return true;
    }

    std::string UniqueId(const std::string& base)
    {
        for (int n = 1;; n++)
        {
            std::string id = base + "_" + std::to_string(n);
            bool used = false;
            for (auto& e : Encounters()) if (e.value("id", std::string()) == id) { used = true; break; }
            if (!used) return id;
        }
    }
}

#endif
