#include "EncounterEditorInternal.h"

#ifdef _DEBUG

// 盤面（敵を置く・動かす）・置いた敵の一覧・敵のパレット

namespace EncounterEditorDetail
{
    void DrawGrid(ojson& enc)
    {
        if (!enc.contains("enemies")) enc["enemies"] = ojson::array();
        ojson& enemies = enc["enemies"];

        ImGui::TextDisabled("Left: place / drag   Right: remove   P: player start");

        GridCanvas g;
        g.Begin("grid", CELL);
        g.DrawBoard();
        g.FillCell(PLAYER_COL, PLAYER_ROW, IM_COL32(60, 110, 200, 160));
        g.dl->AddText(ImVec2(g.Min(PLAYER_COL, PLAYER_ROW).x + CELL * 0.4f, g.Min(PLAYER_COL, PLAYER_ROW).y + CELL * 0.35f),
            IM_COL32(255, 255, 255, 255), "P");

        // 配置済みの敵（占有マス → 画像）
        for (int i = 0; i < (int)enemies.size(); i++)
        {
            std::string id = enemies[i].value("id", std::string());
            const EnemyDef* d = FindEnemy(id);
            auto cells = CellsOf(enemies[i]);

            ImU32 fill = !d ? IM_COL32(255, 160, 0, 140)              // 未知の敵
                : d->boss ? IM_COL32(150, 70, 190, 110) : IM_COL32(200, 60, 60, 110);
            for (auto& [c, r] : cells) g.FillCell(c, r, fill);

            ImVec2 b0, b1;
            g.Bounds(cells, b0, b1);
            DrawEnemyImage(g.dl, id, ImVec2(b0.x + 2, b0.y + 2), ImVec2(b1.x - 2, b1.y - 2),
                (i == s.drag) ? IM_COL32(255, 255, 255, 90) : IM_COL32(255, 255, 255, 255));
            if (i == s.placed) g.dl->AddRect(b0, b1, IM_COL32(255, 220, 60, 255), 0, 0, 3.0f);
        }

        // どの敵がこのマスにいるか
        auto enemyAt = [&](int c, int r) {
            for (int i = (int)enemies.size() - 1; i >= 0; i--)
                for (auto& cell : CellsOf(enemies[i]))
                    if (cell.first == c && cell.second == r) return i;
            return -1;
        };

        int hc = g.hc, hr = g.hr;

        // ゴースト（置く予定・ドラッグ中の位置）
        if (g.HoverCell())
        {
            std::string ghostId;
            int ignore = -1;
            if (s.drag >= 0) { ghostId = enemies[s.drag].value("id", std::string()); ignore = s.drag; }
            else if (s.palette >= 0 && enemyAt(hc, hr) < 0) ghostId = EnemyDefs()[s.palette].id;

            if (!ghostId.empty())
            {
                bool ok = CanPlace(enemies, ghostId, hc, hr, ignore);
                std::vector<std::pair<int, int>> cells;
                for (auto& [dc, dr] : ShapeOf(ghostId)) cells.push_back({ hc + dc, hr + dr });
                for (auto& [c, r] : cells) g.FillCell(c, r, ok ? IM_COL32(80, 220, 120, 120) : IM_COL32(255, 60, 60, 120));
                ImVec2 b0, b1;
                g.Bounds(cells, b0, b1);
                DrawEnemyImage(g.dl, ghostId, b0, b1, IM_COL32(255, 255, 255, 140));
            }
            g.OutlineCell(hc, hr, IM_COL32(255, 255, 255, 200));
        }

        // ---- 操作 ----
        if (g.HoverCell() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            int hit = enemyAt(hc, hr);
            if (hit >= 0) { s.placed = hit; s.drag = hit; }                 // 掴む
            else if (s.palette >= 0)                                        // 置く
            {
                const std::string& id = EnemyDefs()[s.palette].id;
                if (CanPlace(enemies, id, hc, hr, -1))
                {
                    ojson e;
                    e["id"] = id; e["col"] = hc; e["row"] = hr;
                    enemies.push_back(e);
                    s.placed = (int)enemies.size() - 1;
                    s.dirty = true;
                }
                else s.status = "Cannot place " + id + " there";
            }
            else s.placed = -1;
        }
        if (s.drag >= 0 && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
        {
            if (g.HoverCell())
            {
                ojson& e = enemies[s.drag];
                bool moved = e.value("col", 0) != hc || e.value("row", 0) != hr;
                if (moved && CanPlace(enemies, e.value("id", std::string()), hc, hr, s.drag))
                {
                    e["col"] = hc; e["row"] = hr;
                    s.dirty = true;
                }
                else if (moved) s.status = "Cannot move there";
            }
            s.drag = -1;
        }
        if (g.HoverCell() && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        {
            int hit = enemyAt(hc, hr);
            if (hit >= 0)
            {
                enemies.erase(enemies.begin() + hit);
                s.placed = -1;
                s.dirty = true;
            }
        }
    }

    // 配置済みの敵を数値でも編集できる一覧
    void DrawPlacedList(ojson& enc)
    {
        ojson& enemies = enc["enemies"];
        ImGui::SeparatorText("Placed (col: right edge = 0)");
        int removeAt = -1;
        for (int i = 0; i < (int)enemies.size(); i++)
        {
            ImGui::PushID(i);
            ojson& e = enemies[i];
            if (ImGui::Selectable(e.value("id", std::string("?")).c_str(), s.placed == i, 0, ImVec2(130, 0))) s.placed = i;
            ImGui::SameLine();
            if (InputIntKey("col", e, "col", 0, 80)) s.dirty = true;
            ImGui::SameLine();
            if (InputIntKey("row", e, "row", 0, 80)) s.dirty = true;
            ImGui::SameLine();
            if (ImGui::SmallButton("x")) removeAt = i;
            ImGui::PopID();
        }
        if (removeAt >= 0) { enemies.erase(enemies.begin() + removeAt); s.placed = -1; s.dirty = true; }
    }

    // ==================================================================
    // 右：敵パレット
    // ==================================================================
    void DrawPalette()
    {
        static char filter[32] = "";
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##find", "search enemy", filter, sizeof(filter));

        ImGui::BeginChild("Palette", ImVec2(0, 0), ImGuiChildFlags_Borders);
        const auto& defs = EnemyDefs();
        for (int i = 0; i < (int)defs.size(); i++)
        {
            const EnemyDef& d = defs[i];
            if (filter[0] && d.id.find(filter) == std::string::npos) continue;
            ImGui::PushID(i);
            ImVec2 p = ImGui::GetCursorScreenPos();
            if (ImGui::Selectable("##pick", s.palette == i, 0, ImVec2(0, 40)))
                s.palette = (s.palette == i) ? -1 : i;   // もう一度押すと解除
            DrawEnemyImage(ImGui::GetWindowDrawList(), d.id, ImVec2(p.x + 2, p.y + 2), ImVec2(p.x + 38, p.y + 38),
                IM_COL32(255, 255, 255, 255));
            char info[96];
            snprintf(info, sizeof(info), "%s%s  %dcell", d.id.c_str(), d.boss ? " [boss]" : "", (int)d.shape.size());
            ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + 46, p.y + 12), IM_COL32(230, 230, 230, 255), info);
            ImGui::PopID();
        }
        ImGui::EndChild();
    }
}

#endif
