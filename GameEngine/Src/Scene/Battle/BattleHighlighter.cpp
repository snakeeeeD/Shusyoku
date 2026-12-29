#include "TextureManager.h"
#include "BattleHighlighter.h"
#include "HighlightPalette.h"
#include "EnemyActionType.h"
#include "EnemyIntentVisual.h"
#include "Renderer3D.h"
#include "RangeShape.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <map>
#include <set>

std::vector<std::pair<int, int>> BattleHighlighter::GetCandidates(
    int centerCol, int centerRow, RangeType rangeType, int range, int aimDx, int aimDy, int minRange)
{
    std::vector<std::pair<int, int>> out;
    int R = (range < 1) ? 1 : range;
    for (int dr = -R; dr <= R; dr++)
        for (int dc = -R; dc <= R; dc++)
            if (RangeShape::Contains(centerCol, centerRow, centerCol + dc, centerRow + dr,
                rangeType, range, minRange, aimDx, aimDy))
                out.push_back({ centerCol + dc, centerRow + dr });
    return out;
}

void BattleHighlighter::ClearPlayerHighlight(GridMap* gridMap)
{
    for (auto& [col, row] : m_playerHighlightCells)
    {
        auto& cell = gridMap->GetCell(col, row);
        gridMap->SetCellType(col, row, cell.type);
    }
    m_playerHighlightCells.clear();
    m_outOfRangeCells.clear();
    m_playerReachCells.clear();
}

void BattleHighlighter::ClearEnemyHighlight(GridMap* gridMap)
{
    for (auto& [col, row] : m_enemyHighlightCells)
    {
        bool isPlayerHighlight = false;
        for (auto& [pc, pr] : m_playerHighlightCells)
            if (pc == col && pr == row) { isPlayerHighlight = true; break; }
        if (!isPlayerHighlight)
        {
            auto& cell = gridMap->GetCell(col, row);
            gridMap->SetCellType(col, row, cell.type);
        }
    }
    m_enemyHighlightCells.clear();
    m_enemyThreatMarks.clear();
    m_enemyThreatEdges.clear();
    m_enemyHighlightCells.clear();
}

void BattleHighlighter::UpdatePlayerHighlight(
    int centerCol, int centerRow,
    const CardData* data,
    const std::vector<Enemy*>& enemies,
    GridMap* gridMap,
    const Player* player,
    float timer,
    std::pair<int, int> hoveredCell,
    Renderer3D* renderer3D,
    int screenWidth, int screenHeight,
    bool moveLocked,
    const Enemy* attackTarget)
{
    ClearPlayerHighlight(gridMap);
    if (!data) return;

    // Moveカード: BFS で到達可能マスのみハイライト
    if (data->type == CardType::Move && !data->teleport)   // 転移は歩かないので、下の「範囲の形」で光らせる
    {
        int actualRange = player->GetMoveRange(data->range);
        float pulse = sin(timer * 2.0f);
        float hoverBrightness = 0.3f + 0.7f * ((pulse + 1.0f) / 2.0f);

        bool pathMaxed = m_travelPath && (int)m_travelPath->size() >= actualRange;

        // BFS
        std::queue<std::pair<int, int>> bfsQueue;
        std::map<std::pair<int, int>, int> bfsDist;
        std::map<std::pair<int, int>, std::pair<int, int>> bfsParent;

        auto startPos = std::make_pair(centerCol, centerRow);
        bfsQueue.push(startPos);
        bfsDist[startPos] = 0;
        bfsParent[startPos] = { -1, -1 };

        const int dirs[4][2] = { {0,1},{0,-1},{1,0},{-1,0} };

        while (!bfsQueue.empty())
        {
            auto [col, row] = bfsQueue.front();
            bfsQueue.pop();

            if (bfsDist[{col, row}] >= actualRange)
                continue;

            for (int d = 0; d < 4; d++)
            {
                int nc = col + dirs[d][0];
                int nr = row + dirs[d][1];
                if (nc < 0 || nc >= gridMap->GetCols()
                    || nr < 0 || nr >= gridMap->GetRows())
                    continue;

                auto np = std::make_pair(nc, nr);
                if (bfsDist.count(np))
                    continue;

                auto& ncell = gridMap->GetCell(nc, nr);
                if (ncell.type != CellType::Empty)
                    continue;

                bfsDist[np] = bfsDist[{col, row}] + 1;
                bfsParent[np] = { col, row };
                bfsQueue.push(np);
            }
        }

        // 到達可能マスをハイライト（経路はマウスが通った道 = m_travelPath）
        for (auto& [pos, d] : bfsDist)
        {
            if (pos == startPos) continue;
            auto [col, row] = pos;

            m_playerHighlightCells.push_back({ col, row });

            if (moveLocked)
            {
                m_outOfRangeCells.push_back({ col, row });   // 移動不可：全マスに×
                continue;                                    // 緑ハイライトはしない
            }
            auto& cell = gridMap->GetCell(col, row);
            m_playerReachCells.push_back({ col, row });

            bool isHovered = (col == hoveredCell.first && row == hoveredCell.second);

            bool isOnPath = false;
            if (m_travelPath)
                for (auto& p : *m_travelPath)
                    if (p.first == col && p.second == row) { isOnPath = true; break; }

            bool isDangerCell = false;
            for (auto enemy : enemies)
            {
                if (EnemyIntentVisual::Hidden()) break;   // 目隠し中は危険マスも分からない
                const EnemyAction* action = enemy->GetNextAction();
                if (!action || !EnemyIntentVisual::IsHarmful(*action)) continue;
                // 必中は自分のマスだけ危険。それ以外は形状で判定
                bool threat = action->target.unavoidable
                    ? (col == centerCol && row == centerRow)
                    : enemy->IsThreateningCell(col, row, *action);

                if (threat)
                {
                    int finalDamage = EnemyIntentVisual::GetTotalDamage(*action, enemy->GetBuffManager())
                        - player->GetBlock();
                    if (finalDamage > 0) isDangerCell = true;
                    break;
                }
            }

            if (isHovered && !pathMaxed)
                cell.gameObject.color = HighlightPalette::Scale(HighlightPalette::MoveRange, hoverBrightness);
            else if (isOnPath)
                cell.gameObject.color = HighlightPalette::MovePath;
            else if (isDangerCell)
            {
                float blink = 0.6f + 0.4f * sin(timer * 3.0f);
                cell.gameObject.color = HighlightPalette::Scale(HighlightPalette::Danger, blink);
            }
            else
            {
                float brightness = 0.7f - (float)(d - 1) / (float)std::max(1, actualRange) * 0.3f;
                brightness = std::max(0.4f, std::min(0.7f, brightness));
                cell.gameObject.color = HighlightPalette::Scale(HighlightPalette::MoveRange, brightness);
            }
        }
        // 到達不可マス（範囲内だが経路なし）
        auto allCandidates = GetCandidates(centerCol, centerRow, data->rangeType, actualRange);
        for (auto& [col, row] : allCandidates)
        {
            if (col < 0 || col >= gridMap->GetCols()) continue;
            if (row < 0 || row >= gridMap->GetRows()) continue;
            if (col == centerCol && row == centerRow) continue;
            if (bfsDist.count({ col, row })) continue;

            auto& cell = gridMap->GetCell(col, row);
            if (cell.type == CellType::Enemy || cell.type == CellType::Boss) continue;

            m_playerHighlightCells.push_back({ col, row });
            m_outOfRangeCells.push_back({ col, row });
            cell.gameObject.color = HighlightPalette::Unreachable;
        }
        return;
    }

    int aimDx = 0, aimDy = 0;
    if (data->rangeType == RangeType::Cone)
    {
        if (hoveredCell.first >= 0)
            RangeShape::CardinalAim(centerCol, centerRow,
                hoveredCell.first, hoveredCell.second, aimDx, aimDy);
        if (aimDx == 0 && aimDy == 0) aimDy = -1;   // 初期状態は上に扇
    }
    auto candidates = GetCandidates(centerCol, centerRow, *data, data->range, aimDx, aimDy);
    if (CanPickOwnCell(*data)) candidates.push_back({ centerCol, centerRow });   // 足元も選べる

    int actualRange = player->GetMoveRange(data->range);

    float pulse = sin(timer * 2.0f);
    float hoverBrightness = 0.3f + 0.7f * ((pulse + 1.0f) / 2.0f);

    bool isAreaHovered = false;
    if (HitsAll(*data))
    {
        if (data->type == CardType::Attack)
        {
            isAreaHovered = true;
        }
        else
        {
            for (auto& [col, row] : candidates)
                if (col == hoveredCell.first && row == hoveredCell.second)
                {
                    isAreaHovered = true; break;
                }
        }
    }

    for (auto& [col, row] : candidates)
    {
        if (col < 0 || col >= gridMap->GetCols()) continue;
        if (row < 0 || row >= gridMap->GetRows()) continue;

        // 手札エリアと重なるかチェック
        float wx = (col - gridMap->GetCols() / 2.0f) * 1.1f;
        float wz = (row - gridMap->GetRows() / 2.0f) * 1.1f;
        XMVECTOR worldPos = XMVectorSet(wx, 0.0f, wz, 1.0f);
        XMVECTOR clipPos = XMVector4Transform(worldPos,
            renderer3D->GetViewMatrix() * renderer3D->GetProjectionMatrix());
        XMFLOAT4 clip;
        XMStoreFloat4(&clip, clipPos);

        float finalBrightness = hoverBrightness;

        auto& cell = gridMap->GetCell(col, row);

        if (data->mainEffect.type == CardEffectType::PlaceTrap &&
            cell.type != CellType::Empty && cell.type != CellType::Player) continue;   // 罠は空マスと足元のみ

        if (data->type == CardType::Move &&
            (cell.type == CellType::Enemy || cell.type == CellType::Boss)) continue;
        if (data->teleport && cell.type != CellType::Empty) continue;   // 転移：空いたマスだけ

        m_playerHighlightCells.push_back({ col, row });

        m_playerReachCells.push_back({ col, row });

        // マウスが乗っているマスかどうか
        bool isHovered = (col == hoveredCell.first && row == hoveredCell.second);
        bool isOnHoveredLine = false;
        if (data->type == CardType::Attack && hoveredCell.first >= 0)
        {
            int hdx = hoveredCell.first - centerCol;
            int hdy = hoveredCell.second - centerRow;
            int cdx = col - centerCol;
            int cdy = row - centerRow;

            if (hdx == 0 && cdx == 0 && hdy != 0 && cdy != 0 && ((hdy > 0) == (cdy > 0)))
                isOnHoveredLine = true;
            if (hdy == 0 && cdy == 0 && hdx != 0 && cdx != 0 && ((hdx > 0) == (cdx > 0)))
                isOnHoveredLine = true;
        }
        bool isEnemy = (cell.type == CellType::Enemy || cell.type == CellType::Boss);

        // 攻撃カードは敵マスのみホバー有効
        if (data->type == CardType::Attack && isHovered && !isEnemy)
            isHovered = false;

        // 攻撃カード：今離したら当たる敵のマスだけ強調（射程内に敵が2体いても狙いが一目で分かる）
        if (data->type == CardType::Attack && isEnemy && attackTarget)
            for (auto& c : attackTarget->OccupiedCells())
                if (c.first == col && c.second == row) { isHovered = true; break; }

        // 危険マス判定
        bool isDangerCell = false;
        for (auto enemy : enemies)
        {
            if (EnemyIntentVisual::Hidden()) break;   // 目隠し中は危険マスも分からない
            const EnemyAction* action = enemy->GetNextAction();
            if (!action || !EnemyIntentVisual::IsHarmful(*action)) continue;

            // 必中は自分のマスだけ危険。それ以外は形状で判定
            bool threat = action->target.unavoidable
                ? (col == centerCol && row == centerRow)
                : enemy->IsThreateningCell(col, row, *action);

            if (threat)
            {
                int finalDamage = EnemyIntentVisual::GetTotalDamage(*action, enemy->GetBuffManager())
                    - player->GetBlock();
                if (finalDamage > 0) isDangerCell = true;
                break;
            }
        }

        // 色設定
        XMFLOAT4 base = HighlightPalette::ForCard(data->type);

        if (HitsAll(*data))
        {
            float brightness = isEnemy ? finalBrightness
                : (isAreaHovered ? finalBrightness : 0.6f);
            cell.gameObject.color = HighlightPalette::Scale(base, brightness);
        }
        else
        {
            int dc = abs(col - centerCol);
            int dr = abs(row - centerRow);
            float brightness = 0.7f - (float)(dc + dr - 1) / (float)std::max(1, data->range) * 0.3f;
            brightness = std::max(0.4f, std::min(0.7f, brightness));

            if (isHovered)
                cell.gameObject.color = HighlightPalette::Scale(base, finalBrightness);
            else if (data->type == CardType::Attack && isOnHoveredLine)
                cell.gameObject.color = isEnemy
                ? HighlightPalette::Scale(base, finalBrightness)
                : HighlightPalette::AttackLine;
            else if (data->type == CardType::Move && isDangerCell)
            {
                float blink = 0.6f + 0.4f * sin(timer * 3.0f);
                cell.gameObject.color = HighlightPalette::Scale(HighlightPalette::Danger, blink);
            }
            else
                cell.gameObject.color = HighlightPalette::Scale(base, brightness);
        }
    }
}

void BattleHighlighter::UpdateEnemyHighlight(
    const std::vector<Enemy*>& enemies, GridMap* gridMap, const Player* player,
    int playerCol, int playerRow, float timer, int decoyCol, int decoyRow)
{

    ClearEnemyHighlight(gridMap);
    for (auto e : enemies) { e->color = HighlightPalette::EnemyNormal; e->hitsPlayer = false; }
    if (EnemyIntentVisual::Hidden()) return;   // 目隠し：攻撃範囲と「当ててくる」印を出さない

    std::map<std::pair<int, int>, std::pair<int, int>> cellOwner;  // マス -> (距離, 敵index)
    std::set<std::pair<int, int>> selCells;
    std::map<std::pair<int, int>, std::vector<int>> cellThreats;   // マス -> 脅威を出す敵index全部
    std::map<int, std::set<std::pair<int, int>>> outlineCells;     // 敵index -> 外周線を引く範囲（敵のいるマスも含めた範囲そのまま）

    for (int ei = 0; ei < (int)enemies.size(); ei++)
    {
        Enemy* enemy = enemies[ei];
        const EnemyAction* action = enemy->GetNextAction();
        bool harmful = action && EnemyIntentVisual::IsHarmful(*action);

        // 足元マス：その敵の識別色（薄め）
        XMFLOAT4 footCol = HighlightPalette::Scale(enemy->hueColor, 0.5f);
        for (auto& [dc, dr] : enemy->GetGridShape())
        {
            int ec = enemy->gridCol + dc, er = enemy->gridRow + dr;
            if (ec >= 0 && ec < gridMap->GetCols() && er >= 0 && er < gridMap->GetRows())
                gridMap->GetCell(ec, er).gameObject.color = footCol;
        }

        if (!action || !EnemyIntentVisual::ShowsRange(*action)) continue;

        auto mark = [&](int c, int r, int dist)
            {
                auto key = std::make_pair(c, r);
                auto& tl = cellThreats[key];
                if (std::find(tl.begin(), tl.end(), ei) == tl.end()) tl.push_back(ei);
                auto it = cellOwner.find(key);

                if (ei == m_selectedEnemy)
                {
                    cellOwner[key] = { dist, ei };            // 選択中の敵は最優先で所有
                    selCells.insert(key);
                }
                else if (it == cellOwner.end()
                    || (it->second.second != m_selectedEnemy && dist < it->second.first))
                {
                    cellOwner[key] = { dist, ei };            // 選択敵の所有マスは奪わない／それ以外は近い敵優先
                }
            };

        if (action->target.unavoidable)
        {
            // 必中：デコイがあればデコイのマス、無ければプレイヤーのマス
            int tc = (decoyCol >= 0) ? decoyCol : playerCol;
            int tr = (decoyCol >= 0) ? decoyRow : playerRow;
            mark(tc, tr, 1);
            outlineCells[ei].insert({ tc, tr });
            if (tc == playerCol && tr == playerRow) enemy->hitsPlayer = true;
            continue;
        }

        for (auto& [c, r] : enemy->GetThreatCells(*action, gridMap))
        {
            outlineCells[ei].insert({ c, r });   // 外周線は範囲そのまま（敵のいるマスで穴をあけない＝内側に線が出ない）
            auto& cell = gridMap->GetCell(c, r);
            if (cell.type == CellType::Enemy || cell.type == CellType::Boss) continue;
            if (c == playerCol && r == playerRow && harmful) enemy->hitsPlayer = true;   // 生成位置は「当たる」警告を出さない
            int dist = abs(c - enemy->gridCol) + abs(r - enemy->gridRow);
            mark(c, r, dist);
        }
    }

    // 塗り：単独マスは所有敵色、重なりマスはゆっくり敵色をクロスフェード
    for (auto& [pos, info] : cellOwner)
    {
        bool sel = selCells.count(pos) > 0;
        auto& threats = cellThreats[pos];
        // 注目中の敵の範囲は点滅、それ以外は控えめ（注目が無ければ全部ふつう）
        float a = sel ? 0.45f + 0.25f * sinf(timer * 12.0f)
            : (m_selectedEnemy >= 0 ? 0.16f : 0.40f);

        XMFLOAT4 h;
        if ((int)threats.size() <= 1 || sel)
        {
            h = enemies[info.second]->hueColor;      // 単独／選択中は固定色
        }
        else
        {
            int n = (int)threats.size();
            const float speed = 0.25f;                        // ゆっくり（大きいほど速い）
            float scaled = (timer * speed + (pos.first + pos.second) * 0.05f) * n;
            int ia = ((int)floorf(scaled) % n + n) % n;       // 今の色
            int ib = (ia + 1) % n;                            // 次の色
            float t = scaled - floorf(scaled);                // 0..1
            t = t * t * (3.0f - 2.0f * t);                    // smoothstep（滑らかに）
            const XMFLOAT4& ca = enemies[threats[ia]]->hueColor;
            const XMFLOAT4& cb = enemies[threats[ib]]->hueColor;
            h = XMFLOAT4(ca.x + (cb.x - ca.x) * t,
                ca.y + (cb.y - ca.y) * t,
                ca.z + (cb.z - ca.z) * t, 1.0f);
        }
        // しましまの模様：このマスを狙う敵全員の模様を重ねる（識別色の番号で、1体目＼・2体目／・3体目─・4体目│・5体目×）
        auto patternBit = [&](int ei) { int ci = enemies[ei]->colorIndex >= 0 ? enemies[ei]->colorIndex : ei; return 1 << (ci % 5); };
        int patterns = 0;
        for (int ei : threats) patterns |= patternBit(ei);
        if (patterns == 0) patterns = patternBit(info.second);
        m_enemyThreatMarks.push_back({ pos.first, pos.second, XMFLOAT4(h.x, h.y, h.z, a), patterns });
        m_enemyHighlightCells.push_back(pos);
    }

    // 敵ごとに範囲の外周線を引く（その敵の領土を一筆で囲う＝誰の範囲か一目で分かる）

    const int dcol[4] = { 0, 0, -1, 1 };   // 上,下,左,右
    const int drow[4] = { -1, 1, 0, 0 };
    for (auto& [ei, cells] : outlineCells)
    {
        XMFLOAT4 hue = enemies[ei]->hueColor;
        if (m_selectedEnemy >= 0 && ei != m_selectedEnemy) hue.w = 0.30f;   // 注目外の外周線は薄く
        for (auto& pos : cells)
            for (int d = 0; d < 4; d++)
            {
                std::pair<int, int> nb = { pos.first + dcol[d], pos.second + drow[d] };
                if (cells.count(nb) == 0)   // 自分の範囲外に接する辺＝外周
                    m_enemyThreatEdges.push_back({ pos.first, pos.second, d, hue });
            }
    }
}