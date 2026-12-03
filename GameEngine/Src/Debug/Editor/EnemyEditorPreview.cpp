#include "EnemyEditorInternal.h"

#ifdef _DEBUG

// 右のプレビュー盤面（敵とプレイヤーのドラッグ・範囲・演出の再生）

namespace EnemyEditorDetail
{
    // ==================================================================
    // 右：プレビュー盤面
    // ==================================================================
    void DrawPreview(ojson& en)
    {
        ImGui::SeparatorText("Preview");
        if (g_fxReqAct >= 0) s.act = g_fxReqAct;   // 再生を押した行動の範囲を表示する
        ImGui::TextDisabled(u8"敵とプレイヤー(P)はドラッグで移動");
        ImGui::Checkbox("show approach", &s.showMove);

        auto shape = ShapeOf(en);
        const ojson* act = nullptr;
        if (en.contains("actions") && s.act >= 0 && s.act < (int)en["actions"].size()) act = &en["actions"][s.act];

        GridCanvas g;
        g.Begin("preview", CELL);
        g.DrawBoard();

        if (act)
        {
            // 接近後の位置と、そこからの範囲（薄く）
            std::vector<std::pair<int, int>> path;
            if (s.showMove) path = ApproachPath(*act, shape);
            if (!path.empty())
            {
                auto [mc, mr] = path.back();
                for (int r = 0; r < GRID_ROWS; r++)
                    for (int c = 0; c < GRID_COLS; c++)
                        if (Threatens(c, r, *act, mc, mr, shape)) g.FillCell(c, r, IM_COL32(230, 120, 60, 70));
                for (int i = 0; i < (int)path.size(); i++)
                {
                    auto [c, r] = path[i];
                    g.OutlineCell(c, r, IM_COL32(255, 170, 60, 255), 2.0f);
                    char n[8]; snprintf(n, sizeof(n), "%d", i + 1);
                    g.dl->AddText(ImVec2(g.Min(c, r).x + 4, g.Min(c, r).y + 2), IM_COL32(255, 200, 120, 255), n);
                }
            }
            // 今の位置からの範囲
            for (int r = 0; r < GRID_ROWS; r++)
                for (int c = 0; c < GRID_COLS; c++)
                    if (Threatens(c, r, *act, s.ec, s.er, shape)) g.FillCell(c, r, IM_COL32(230, 40, 40, 140));

            // 固定アンカーの中心
            if (act->contains("target") && (*act)["target"].value("anchor", std::string()) == "fixed")
            {
                int ac = (*act)["target"].value("anchorCol", 0), ar = (*act)["target"].value("anchorRow", 0);
                g.OutlineCell(ac, ar, IM_COL32(255, 255, 0, 255), 3.0f);
            }
        }

        // 敵（占有マス＋画像）
        std::vector<std::pair<int, int>> cells;
        for (auto& [dc, dr] : shape) cells.push_back({ s.ec + dc, s.er + dr });
        for (auto& [c, r] : cells) g.OutlineCell(c, r, IM_COL32(255, 255, 255, 120), 1.0f);
        ImVec2 b0, b1;
        g.Bounds(cells, b0, b1);
        DrawTextureFit(g.dl, TextureManager::Get(en.value("texture", std::string())), b0, b1,
            IM_COL32(255, 255, 255, 255), en.value("id", std::string()).c_str());

        // プレイヤー
        g.FillCell(s.pc, s.pr, IM_COL32(60, 110, 200, 200));
        g.dl->AddText(ImVec2(g.Min(s.pc, s.pr).x + CELL * 0.4f, g.Min(s.pc, s.pr).y + CELL * 0.3f), IM_COL32(255, 255, 255, 255), "P");

        // 再生の要求：演出の種類ごとに、ゲームと同じ場所・タイミングで出す
        if (!g_fxReqId.empty())
        {
            auto center = [&](int c, int r) { return ImVec2(g.Min(c, r).x + CELL / 2, g.Min(c, r).y + CELL / 2); };
            if (g_fxReqKey == "areaVfx" && act)
            {
                for (int r = 0; r < GRID_ROWS; r++)
                    for (int c = 0; c < GRID_COLS; c++)
                        if (Threatens(c, r, *act, s.ec, s.er, shape))
                            SpawnFx(g_fxReqId, center(c, r), 0.04f * (abs(c - s.ec) + abs(r - s.er)));
            }
            else if (g_fxReqKey == "selfVfx" || g_fxReqKey == "originVfx" || g_fxReqKey == "aroundVfx" || g_fxReqKey == "allyVfx") SpawnFx(g_fxReqId, center(s.ec, s.er), 0.0f);
            else SpawnFx(g_fxReqId, center(s.pc, s.pr), 0.0f);
            g_fxReqId.clear(); g_fxReqAct = -1;
        }
        UpdateAndDrawFx(g.dl, ImGui::GetIO().DeltaTime);

        // ---- ドラッグ ----
        if (g.HoverCell() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            bool onEnemy = false;
            for (auto& [c, r] : cells) if (c == g.hc && r == g.hr) onEnemy = true;
            s.drag = (g.hc == s.pc && g.hr == s.pr) ? 2 : onEnemy ? 1 : 0;
        }
        if (s.drag != 0 && ImGui::IsMouseDown(ImGuiMouseButton_Left) && g.HoverCell())
        {
            if (s.drag == 1)
            {
                bool ok = true;
                for (auto& [dc, dr] : shape)
                    if (!InBounds(g.hc + dc, g.hr + dr) || (g.hc + dc == s.pc && g.hr + dr == s.pr)) ok = false;
                if (ok) { s.ec = g.hc; s.er = g.hr; }
            }
            else
            {
                bool onEnemy = false;
                for (auto& [dc, dr] : shape) if (s.ec + dc == g.hc && s.er + dr == g.hr) onEnemy = true;
                if (!onEnemy) { s.pc = g.hc; s.pr = g.hr; }
            }
        }
        if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) s.drag = 0;

        if (act)
        {
            bool hit = Threatens(s.pc, s.pr, *act, s.ec, s.er, shape);
            ImGui::TextColored(hit ? ImVec4(1, 0.4f, 0.4f, 1) : ImVec4(0.6f, 0.9f, 0.6f, 1),
                hit ? u8"プレイヤーに当たる" : u8"プレイヤーに当たらない");
            ImGui::TextDisabled(u8"赤=今の位置から / 橙=接近後（他の敵は無視した目安）");
        }
        ImGui::TextDisabled(u8"enemy (%d,%d)  player (%d,%d)   ※画面右端が col 0", s.ec, s.er, s.pc, s.pr);
    }
}

#endif
