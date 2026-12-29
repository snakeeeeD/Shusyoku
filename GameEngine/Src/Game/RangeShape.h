#pragma once
#include "CardType.h"
#include <vector>
#include <utility>
#include <cstdlib>

namespace RangeShape
{
    // 中心(cc,cr) から見て (col,row) が範囲内か
    inline bool Contains(int cc, int cr, int col, int row,
        RangeType type, int range, int minRange = 0, int aimDx = 0, int aimDy = 0)
    {
        int dc = abs(col - cc), dr = abs(row - cr);
        switch (type)
        {
        case RangeType::None:     return false;
        case RangeType::Adjacent: return (dc + dr) == 1;
        case RangeType::Cross:
        {
            int lo = minRange < 1 ? 1 : minRange;
            if (dc == 0 && dr >= lo && dr <= range) return true;
            if (dr == 0 && dc >= lo && dc <= range) return true;
            return false;
        }
        case RangeType::Area:
        {
            int c = (dc > dr ? dc : dr);
            return c > 0 && c >= minRange && c <= range;
        }
        case RangeType::Diamond:
        {
            int m = dc + dr;
            return m > 0 && m >= minRange && m <= range;
        }
        case RangeType::Diagonal:
            return dc == dr && dc >= (minRange < 1 ? 1 : minRange) && dc <= range;
        case RangeType::DiagonalCross:
            return ((dc == 0 || dr == 0) || (dc == dr))
                && (dc + dr) > 0 && (dc > dr ? dc : dr) <= range;
        case RangeType::Cone:
        {
            int oc = col - cc, orr = row - cr;
            int along = oc * aimDx + orr * aimDy;
            int perp = abs(oc * aimDy - orr * aimDx);
            return along >= 1 && along <= range && perp <= along - 1;
        }
        case RangeType::Square:
        {
            int cheb = (dc > dr ? dc : dr);
            return cheb >= minRange && cheb <= range;   // 中心含む(minRange=0)塗り正方形
        }
        case RangeType::Grid:
        {
            int cheb = (dc > dr ? dc : dr);
            return cheb >= minRange && cheb <= range && (((col + row) & 1) == 0);   // 市松（盤面座標で固定）
        }
        case RangeType::Row:    return dr == 0;   // 中心と同じ行（横列）全体
        case RangeType::Column: return dc == 0;   // 中心と同じ列（縦列）全体
        case RangeType::Knight: return (dc == 1 && dr == 2) || (dc == 2 && dr == 1);   // 桂馬
        case RangeType::RowSpan: return dr == 0 && dc >= minRange && dc <= range;   // 中心と同じ行で、左右に range マスまで（炎の壁）
        default: return false;
        }
    }

    // from→to の主方向（上下左右の単位ベクトル）
    inline void CardinalAim(int fc, int fr, int tc, int tr, int& ax, int& ay)
    {
        int dc = tc - fc, dr = tr - fr;
        if (abs(dc) >= abs(dr)) { ax = (dc > 0) - (dc < 0); ay = 0; }
        else { ax = 0; ay = (dr > 0) - (dr < 0); }
    }
}