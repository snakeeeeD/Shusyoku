#include "CardEditorInternal.h"

#ifdef _DEBUG

// 範囲のプレビュー盤面

namespace CardEditorDetail
{
    // ==================================================================
    // 右：射程のプレビュー（プレイヤーは盤面中央）
    // ==================================================================
    void DrawRangePreview()
    {
        ImGui::SeparatorText("Range");
        if (!s.parseOk) { ImGui::TextColored(ImVec4(1, 0.45f, 0.45f, 1), u8"赤い「!」の問題を直すとプレビューが出ます"); return; }
        if (s.hasUpgrade) ImGui::Checkbox(u8"強化後で見る", &s.gridUpgraded);
        const CardData& d = (s.gridUpgraded && s.hasUpgrade) ? s.upgraded : s.base;

        GridCanvas g;
        g.Begin("range", CELL);
        g.DrawBoard();

        // 扇形などの向き：マウスのあるマスの方向
        int ax = 0, ay = -1;
        if (g.HoverCell() && !(g.hc == PLAYER_COL && g.hr == PLAYER_ROW))
            RangeShape::CardinalAim(PLAYER_COL, PLAYER_ROW, g.hc, g.hr, ax, ay);

        int count = 0;
        for (int r = 0; r < GRID_ROWS; r++)
            for (int c = 0; c < GRID_COLS; c++)
                if (RangeShape::Contains(PLAYER_COL, PLAYER_ROW, c, r, d.rangeType, d.range, 0, ax, ay))
                {
                    g.FillCell(c, r, IM_COL32(80, 160, 255, 130));
                    count++;
                }
        g.FillCell(PLAYER_COL, PLAYER_ROW, IM_COL32(60, 110, 200, 220));
        g.dl->AddText(ImVec2(g.Min(PLAYER_COL, PLAYER_ROW).x + CELL * 0.4f, g.Min(PLAYER_COL, PLAYER_ROW).y + CELL * 0.3f),
            IM_COL32(255, 255, 255, 255), "P");
        if (g.HoverCell()) g.OutlineCell(g.hc, g.hr, IM_COL32(255, 255, 255, 200));

        const char* rt = EnumNames::NameOf(EnumNames::RangeTypes, d.rangeType);
        ImGui::Text("%s  range %d  (%d cells)", rt ? rt : "?", d.range, count);
        if (d.rangeType == RangeType::None) ImGui::TextDisabled(u8"None = 対象を選ばない（自分に使う）");
        if (d.rangeType == RangeType::Cone) ImGui::TextDisabled(u8"Cone はマウスの方向に向く");
        ImGui::TextDisabled(u8"RangeShape::Contains で計算（画面右端が col 0）");
    }
}

#endif
