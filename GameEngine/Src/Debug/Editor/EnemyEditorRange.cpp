#include "EnemyEditorInternal.h"

#ifdef _DEBUG

// JSON → ゲームの構造体・攻撃範囲の判定・接近の経路・敵の形（ゲームと同じ判定）

namespace EnemyEditorDetail
{
    // ==================================================================
    // JSON → ゲームの構造体（EnemyDataBase の Parse と同じ既定値）
    // ==================================================================
    TargetSpec ToTarget(const ojson& j)
    {
        TargetSpec t;
        if (!j.is_object()) return t;
        t.rangeType  = EnumNames::Parse(EnumNames::RangeTypes, j.value("rangeType", std::string("Adjacent")), RangeType::None);
        t.range      = j.value("range", 1);
        t.minRange   = j.value("minRange", 0);
        t.unavoidable = j.value("unavoidable", false);
        t.approach   = EnumNames::Parse(EnumNames::Approaches, j.value("approach", std::string("None")), ApproachType::None);
        t.moveRange  = j.value("moveRange", 1);
        t.anchor     = EnumNames::Parse(EnumNames::Anchors, j.value("anchor", std::string("self")), AnchorType::Self);
        t.anchorCol  = j.value("anchorCol", 0);
        t.anchorRow  = j.value("anchorRow", 0);
        return t;
    }

    Effect ToEffect(const ojson& j)
    {
        Effect e;
        e.kind  = EnumNames::Parse(EnumNames::EffectKinds, j.value("kind", std::string("Damage")), EffectKind::Damage);
        e.value = j.value("value", 0);
        e.buff  = j.value("buff", std::string());
        e.duration = j.value("duration", 0);
        e.hits  = j.value("hits", 1);
        return e;
    }

    // ==================================================================
    // 攻撃範囲のプレビュー（Enemy::IsCellInTarget と同じ判定）
    // ==================================================================

    Aim AimToPlayer(int ec, int er)
    {
        Aim a;
        int dc = s.pc - ec, dr = s.pr - er;
        if (abs(dc) >= abs(dr)) a.dx = (dc > 0) - (dc < 0);
        else                    a.dy = (dr > 0) - (dr < 0);
        return a;
    }

    bool InTarget(int c, int r, const TargetSpec& t, int ec, int er, const std::vector<std::pair<int, int>>& shape)
    {
        Aim aim = AimToPlayer(ec, er);
        if (t.unavoidable) return true;
        if (t.approach == ApproachType::Dash)
        {
            for (int i = 1; i <= t.moveRange; i++)
                if (ec + aim.dx * i == c && er + aim.dy * i == r) return true;
            return false;
        }
        if (t.anchor != AnchorType::Self)
        {
            int ac = (t.anchor == AnchorType::Player) ? s.pc : t.anchorCol;
            int ar = (t.anchor == AnchorType::Player) ? s.pr : t.anchorRow;
            return RangeShape::Contains(ac, ar, c, r, t.rangeType, t.range, t.minRange, aim.dx, aim.dy);
        }
        for (auto& [dc, dr] : shape)   // 多マス敵は占有マスすべてから判定（Enemy::IsInRange）
            if (RangeShape::Contains(ec + dc, er + dr, c, r, t.rangeType, t.range, t.minRange, aim.dx, aim.dy))
                return true;
        return false;
    }

    bool Threatens(int c, int r, const ojson& action, int ec, int er, const std::vector<std::pair<int, int>>& shape)
    {
        if (action.contains("target") && InTarget(c, r, ToTarget(action["target"]), ec, er, shape)) return true;
        if (action.contains("extraTargets"))
            for (auto& t : action["extraTargets"])
                if (InTarget(c, r, ToTarget(t), ec, er, shape)) return true;
        return false;
    }

    // 接近の経路（Enemy::PlannedMovePath の Toward / Align と同じ歩き方。他の敵は無視）
    std::vector<std::pair<int, int>> ApproachPath(const ojson& action, const std::vector<std::pair<int, int>>& shape)
    {
        std::vector<std::pair<int, int>> path;
        if (!action.contains("target")) return path;
        TargetSpec t = ToTarget(action["target"]);
        if (t.unavoidable || t.moveRange <= 0) return path;

        auto free = [&](int c, int r) { return InBounds(c, r) && !(c == s.pc && r == s.pr); };
        int c = s.ec, r = s.er;

        if (t.approach == ApproachType::Toward)
        {
            if (Threatens(s.pc, s.pr, action, s.ec, s.er, shape)) return path;   // 既に当たるなら動かない
            for (int i = 0; i < t.moveRange; i++)
            {
                int dc = s.pc - c, dr = s.pr - r;
                if (abs(dc) + abs(dr) <= 1) break;
                std::pair<int, int> cand[2]; int n = 0;
                if (abs(dc) >= abs(dr)) { cand[n++] = { c + (dc > 0 ? 1 : -1), r }; if (dr != 0) cand[n++] = { c, r + (dr > 0 ? 1 : -1) }; }
                else                    { cand[n++] = { c, r + (dr > 0 ? 1 : -1) }; if (dc != 0) cand[n++] = { c + (dc > 0 ? 1 : -1), r }; }
                bool moved = false;
                for (int k = 0; k < n && !moved; k++)
                    if (free(cand[k].first, cand[k].second)) { c = cand[k].first; r = cand[k].second; path.push_back({ c, r }); moved = true; }
                if (!moved) break;
            }
        }
        else if (t.approach == ApproachType::Align)
        {
            for (int i = 0; i < t.moveRange; i++)
            {
                int dc = s.pc - c, dr = s.pr - r;
                if (dc == 0 || dr == 0) break;                 // 十字線上＝整列済み
                int nc = c, nr = r;
                if (abs(dc) <= abs(dr)) nc += (dc > 0) ? 1 : -1;   // 小さい方の軸を詰める
                else                    nr += (dr > 0) ? 1 : -1;
                if (!free(nc, nr)) break;
                c = nc; r = nr; path.push_back({ c, r });
            }
        }
        return path;
    }

    std::vector<std::pair<int, int>> ShapeOf(const ojson& en)
    {
        std::vector<std::pair<int, int>> shape;
        if (en.contains("gridShape"))
            for (auto& p : en["gridShape"]) shape.push_back({ p[0].get<int>(), p[1].get<int>() });
        if (shape.empty()) shape.push_back({ 0, 0 });
        return shape;
    }
}

#endif
