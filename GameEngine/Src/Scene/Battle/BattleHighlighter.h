#pragma once
#include "CardData.h"
#include "Enemy.h"
#include "GridMap.h"
#include "Player.h"
#include <vector>
#include <utility>
#include <map>

class Renderer3D;

class BattleHighlighter
{
public:
    // 範囲内のマスを取得（静的・汎用）
    static std::vector<std::pair<int, int>> GetCandidates(
        int centerCol, int centerRow, RangeType rangeType, int range,
        int aimDx = 0, int aimDy = 0, int minRange = 0);
    // カードの射程のマス（形・射程・最小の射程）。range＝バフなどで変えた射程
    static std::vector<std::pair<int, int>> GetCandidates(int centerCol, int centerRow,
        const CardData& d, int range, int aimDx = 0, int aimDy = 0)
    {
        return GetCandidates(centerCol, centerRow, d.rangeType, range, aimDx, aimDy, d.minRange);
    }

    void UpdatePlayerHighlight(
        int centerCol, int centerRow, const CardData* data,
        const std::vector<Enemy*>& enemies, GridMap* gridMap, const Player* player,
        float timer, std::pair<int, int> hoveredCell, Renderer3D* renderer3D,
        int screenWidth, int screenHeight,
        bool moveLocked = false, const Enemy* attackTarget = nullptr);

    void UpdateEnemyHighlight(
        const std::vector<Enemy*>& enemies, GridMap* gridMap, const Player* player,
        int playerCol, int playerRow, float timer, int decoyCol, int decoyRow);

    void ClearPlayerHighlight(GridMap* gridMap);
    void ClearEnemyHighlight(GridMap* gridMap);

    const std::vector<std::pair<int, int>>& GetPlayerHighlightCells() const
    {
        return m_playerHighlightCells;
    }

    const std::vector<std::pair<int, int>>& GetOutOfRangeCells() const
    {
        return m_outOfRangeCells;
    }

    void SetTravelPath(const std::vector<std::pair<int, int>>* p) { m_travelPath = p; }

    void SetSelectedEnemy(int i) { m_selectedEnemy = i; }

    struct ThreatMark { int col, row; DirectX::XMFLOAT4 color; int patterns = 1; };   // patterns＝しましまの模様のビット（1体目＝1、2体目＝2、3体目＝4…。重なるマスは全員分）
    std::vector<ThreatMark> m_enemyThreatMarks;
    const std::vector<ThreatMark>& GetThreatMarks() const { return m_enemyThreatMarks; }

    // 敵ごとの範囲の外周線（dir:0=上/1=下/2=左/3=右）
    struct ThreatEdge { int col, row, dir; DirectX::XMFLOAT4 color; };
    std::vector<ThreatEdge> m_enemyThreatEdges;
    const std::vector<ThreatEdge>& GetThreatEdges() const { return m_enemyThreatEdges; }

    std::vector<std::pair<int, int>> m_playerReachCells;   // 攻撃カードの射程（オーバーレイ用）
    const std::vector<std::pair<int, int>>& GetReachCells() const { return m_playerReachCells; }

private:
    std::vector<std::pair<int, int>> m_playerHighlightCells;
    std::vector<std::pair<int, int>> m_enemyHighlightCells;
    std::vector<std::pair<int, int>> m_outOfRangeCells;
    const std::vector<std::pair<int, int>>* m_travelPath = nullptr;

    float m_enemyCycleTimer = 0.0f;

    int m_selectedEnemy = -1;
};