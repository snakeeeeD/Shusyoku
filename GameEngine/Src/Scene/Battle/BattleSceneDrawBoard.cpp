#include "CardEffect.h"
#include "FramePacer.h"
#include "BattleScene.h"
#include "CardTooltip.h"
#include "TextureLoader.h"
#include "EffectManager.h"
#include "RelicManager.h"
#include "CardExecutor.h"
#include "TerrainDataBase.h"
#include "MaterialDataBase.h"
#include "HighlightPalette.h"
#include "FloatingText.h"
#include "ScreenShake.h"
#include "HitStop.h"
#include "TurnBanner.h"
#include "DamageFeedback.h"
#include "RangeShape.h"
#include "UiNotice.h"
#include "Cursor.h"
#include "Audio.h"
#include "Hint.h"
#include "Telemetry.h"
#include "EnemyIntentVisual.h"
#include "Faith.h"

#include <algorithm>
#include <cstdio>
#include <queue>
#include <map>
#include <set>

#ifdef _DEBUG
#include "External/imgui/imgui.h"
#endif

// 盤面の描画（狙ったマスを浮かせる・地面・マス・地面の演出）

static constexpr float RAISE_H = 0.12f;   // 狙ったマスが浮く高さ（上げすぎると奥のマスに食い込んで見える）

// 狙ったマスを少し浮かせる（なめらかに）。上に立つキャラも合わせる
void BattleScene::UpdateCellHeights()
{
    std::set<std::pair<int, int>> raised = CollectRaisedCells();
    const float follow = 1.0f - FramePacer::PerFrame(0.8f, m_frameDt);   // 1コマで残りの2割ずつ近づく（コマの速さによらず同じ速さに）
    for (int row = 0; row < m_gridMap->GetRows(); row++)
        for (int col = 0; col < m_gridMap->GetCols(); col++)
        {
            auto& cell = m_gridMap->GetCell(col, row);
            float target = raised.count({ col, row }) ? RAISE_H : 0.0f;
            cell.gameObject.worldY += (target - cell.gameObject.worldY) * follow;   // 補間
        }

    SyncUnitHeights();
}

// 狙っているマスを集める（浮かせるマス）：選んでいるカードの種類ごと（攻撃は当たる敵・移動・扇・起爆系・罠を置く・スキル）
std::set<std::pair<int, int>> BattleScene::CollectRaisedCells()
{
    std::set<std::pair<int, int>> raised;
    if (m_selectedCardIndex >= 0 && m_selectedCardIndex < (int)m_hand.GetCards().size())
    {
        CardData dThrow = *m_hand.GetCards()[m_selectedCardIndex]->GetData();
        ApplyKnifeThrow(dThrow, m_player);
        const CardData* d = &dThrow;
        auto raiseTrapsInRange = [&]() {   // 範囲内の自分の罠（起爆系3種で共通。敵床は光らせない）
            for (auto& cc : BattleHighlighter::GetCandidates(m_playerCol, m_playerRow, *d, d->range))
            {
                if (cc.first < 0 || cc.first >= m_gridMap->GetCols() ||
                    cc.second < 0 || cc.second >= m_gridMap->GetRows()) continue;
                auto& hc = m_gridMap->GetCell(cc.first, cc.second);
                if (hc.tileEffect.active && !hc.tileEffect.enemyOwned)
                    raised.insert(cc);
            }
        };
        // 敵1体・アタックは、ホバーしていなくても敵マスを狙い先にする（ホバー時と同じ浮き演出）
        std::pair<int, int> hov = m_hoveredCell;
        // 攻撃は「今離したら当たる敵」の占有マスを浮かせる（使用時と同じ判定）
        if (const Enemy* t = AttackTarget())
        {
            if (!CellInCardRange(*d, hov.first, hov.second))
                hov = { t->gridCol, t->gridRow };   // 射程内マス以外は狙う敵へ
            for (auto& c : t->OccupiedCells()) raised.insert(c);
        }
        if (d->type == CardType::Move)
        {
            for (auto& p : m_movePath) raised.insert(p);
        }
        else if (HasBlast(*d))
        {
            // 爆風：狙っているマス（射程外なら狙う敵）を中心に、当たる範囲を全部浮かせる（使う時と同じ判定）
            if (CellInCardRange(*d, hov.first, hov.second) && CardExecutor::BlastCenterOk(*d, hov.first, hov.second, m_enemies))
                for (int r = 0; r < m_gridMap->GetRows(); r++)
                    for (int c = 0; c < m_gridMap->GetCols(); c++)
                        if (CardExecutor::InBlast(*d, hov.first, hov.second, c, r))
                            raised.insert({ c, r });
        }
        else if (d->rangeType == RangeType::Cone)
        {
            int range = d->range;
            if (m_player->GetBuffManager().HasBuff(BuffType::Reposition))
                range += m_player->GetBuffManager().GetBuffValue(BuffType::Reposition);

            int aimDx = 0, aimDy = 0;
            if (hov.first >= 0)
                RangeShape::CardinalAim(m_playerCol, m_playerRow,
                    hov.first, hov.second, aimDx, aimDy);
            if (aimDx == 0 && aimDy == 0) aimDy = -1;   // 初期は上向き

            for (auto& c : BattleHighlighter::GetCandidates(
                m_playerCol, m_playerRow, *d, range, aimDx, aimDy))
                raised.insert(c);
        }
        else if (d->mainEffect.type == CardEffectType::Detonate)
        {
            raiseTrapsInRange();
        }
        else if (d->mainEffect.type == CardEffectType::DetonateAt)
        {
            // 置いてある罠（範囲内）をハイライト
            raiseTrapsInRange();

            // 3x3プレビュー
            if (m_hoveredCell.first >= 0 &&
                CellInCardRange(*d, m_hoveredCell.first, m_hoveredCell.second) &&
                m_gridMap->GetCell(m_hoveredCell.first, m_hoveredCell.second).tileEffect.active)
            {
                for (int dr = -1; dr <= 1; dr++)
                    for (int dc = -1; dc <= 1; dc++)
                        raised.insert({ m_hoveredCell.first + dc, m_hoveredCell.second + dr });
            }
        }
        else if (d->mainEffect.type == CardEffectType::DetonateChain)
        {
            // 置いてある罠（範囲内）をハイライト
            raiseTrapsInRange();

            // 連鎖の起点プレビュー（既存のまま）
            if (m_hoveredCell.first >= 0 &&
                CellInCardRange(*d, m_hoveredCell.first, m_hoveredCell.second) &&
                m_gridMap->GetCell(m_hoveredCell.first, m_hoveredCell.second).tileEffect.active)
            {
                raised.insert({ m_hoveredCell.first, m_hoveredCell.second });
            }
        }
        else if (d->mainEffect.type == CardEffectType::PlaceTrapArea)
        {
            for (auto& cc : BattleHighlighter::GetCandidates(
                m_playerCol, m_playerRow, *d, d->range))
                raised.insert(cc);
        }
        else if ((d->type == CardType::Skill || d->type == CardType::Power)
            && !PicksCell(*d)
            && d->mainEffect.type != CardEffectType::Detonate)
        {
            raised.insert({ m_playerCol, m_playerRow });
            m_gridMap->GetCell(m_playerCol, m_playerRow).gameObject.color
                = HighlightPalette::ForCard(d->type);   // 危険色よりスキル色を優先
        }
        else if (hov.first >= 0)
        {
            if (CellInCardRange(*d, hov.first, hov.second))   // 射程の判定は使用時と同じ（足元も上がる）
                raised.insert({ hov.first, hov.second });
        }
        // 起爆系：足元の罠も、ほかの罠と同じように上げる
        if (d->mainEffect.type == CardEffectType::Detonate
            || d->mainEffect.type == CardEffectType::DetonateAt
            || d->mainEffect.type == CardEffectType::DetonateChain)
        {
            auto& own = m_gridMap->GetCell(m_playerCol, m_playerRow);
            if (own.tileEffect.active && !own.tileEffect.enemyOwned)
                raised.insert({ m_playerCol, m_playerRow });
        }

        // 全敵効果カード：全敵マスも範囲としてハイライト
        if (d->allEnemyEffect.hasEffect)
            for (auto en : m_enemies)
                if (en && en->GetHp() > 0)
                    for (auto& [dc, dr] : en->GetGridShape())
                        raised.insert({ en->gridCol + dc, en->gridRow + dr });
    }
    return raised;
}

// その上に立つキャラの高さ（敵は占有マスの一番高い浮きに合わせる）
void BattleScene::SyncUnitHeights()
{
    for (auto enemy : m_enemies)
    {
        auto safeY = [&](int c, int r) -> float {
            if (c < 0 || c >= m_gridMap->GetCols() || r < 0 || r >= m_gridMap->GetRows()) return 0.0f;
            return m_gridMap->GetCell(c, r).gameObject.worldY;
            };
        float maxY = safeY(enemy->gridCol, enemy->gridRow);
        if (enemy->IsSnake())
            for (auto& b : enemy->GetBodyCells())
                maxY = std::max(maxY, safeY(b.first, b.second));
        else
            for (auto& [dc, dr] : enemy->GetGridShape())
                maxY = std::max(maxY, safeY(enemy->gridCol + dc, enemy->gridRow + dr));
        enemy->worldY = 0.05f + maxY;
    }

    m_player->worldY = m_gridMap->GetCell(m_playerCol, m_playerRow).gameObject.worldY;
}

// 地面のタイルと背景の装飾（影つき）
void BattleScene::DrawGround(const BattleTheme& th, const char* glowDeco, float decoGlow)
{
    m_stage.DrawGround(m_renderer3D, th, m_useShadowMap, glowDeco, decoGlow);
}

// マス（浮いたマスは暗い台を残して厚みに見せる）
void BattleScene::DrawCells(const BattleTheme& th)
{
    // マスの地面は深度を書かない：手前のマスが浮いても、奥に立つ敵やプレイヤーを隠さない（めり込み防止）。
    // 奥の行から順に描くので、マス同士の重なりは描く順で正しくなる（depth-write は装飾から OFF のまま）

    // 明るくするのは「何も表示していない空マス」だけ（範囲・ハイライトは素の色のまま）
    {
        int cols = m_gridMap->GetCols(), rows = m_gridMap->GetRows();
        std::vector<char> shown(cols * rows, 0);
        for (auto& mk : m_highlighter.GetThreatMarks())
            if (mk.col >= 0 && mk.col < cols && mk.row >= 0 && mk.row < rows)
                shown[mk.row * cols + mk.col] = 1;
        for (auto& p : m_highlighter.GetPlayerHighlightCells())
            if (p.first >= 0 && p.first < cols && p.second >= 0 && p.second < rows)
                shown[p.second * cols + p.first] = 1;

        m_renderer3D->SetShadowReceive(m_useShadowMap);   // マスも落ち影を受ける（キャラの影はほぼマスの上に落ちる）
        for (int row = 0; row < rows; row++)
            for (int col = 0; col < cols; col++)
            {
                float x = (col - cols / 2.0f) * 1.1f;
                float z = (row - rows / 2.0f) * 1.1f;
                auto& cell = m_gridMap->GetCell(col, row);
                XMFLOAT4 cc = cell.gameObject.color;
                if (cell.type == CellType::Empty && !shown[row * cols + col])
                    cc = th.cellCol;                                    // 空マスは層の地面に合った色
                const bool plain = (cell.type == CellType::Empty && !shown[row * cols + col]);
                m_renderer3D->SetLit(0.0f, plain ? 1.0f : 0.7f);   // マスは暗くしない（背景から浮かせる）。範囲の色のマスは光も控えめに
                BattleStage::DrawCell(m_renderer3D, th, col, row, x, z, cell.gameObject.worldY, cc);
            }
        m_renderer3D->SetShadowReceive(false);
        m_renderer3D->SetLit(0.0f, 0.0f);
    }
}

// 地面の順番のエフェクト（衝撃波の輪、壁の奥半分など）。深度を見ずに地面の上へ重ねる。キャラはこの後に描くので、キャラの後ろに見える
void BattleScene::DrawGroundEffects()
{
    m_renderer3D->SetDepthEnabled(false);
    EffectManager::Draw(m_renderer3D, EffectLayer::Ground);
    m_renderer3D->SetDepthWrite(false);   // 罠を描いたときと同じ（深度は見るが書かない）に戻す
}
