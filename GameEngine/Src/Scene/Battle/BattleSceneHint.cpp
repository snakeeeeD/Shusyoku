#include "CardEffect.h"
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
#include "BuffPopup.h"
#include "PileFx.h"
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
#include "UiContext.h"

#include <algorithm>
#include <random>
#include <cstdio>
#include <queue>
#include <map>
#include <set>

#ifdef _DEBUG
#include "External/imgui/imgui.h"
#endif

// その場ヒント（初めてその状況になった時だけ出す）

// その場ヒント（初めてその状況になった時だけ）
void BattleScene::UpdateHints()
{
    if (!m_turnManager.IsEnemyTurn())
    {
        if (m_player->GetEnergy() == 0) Hint::Request("endTurn");
        // 3戦目から：攻撃カードを選んでいて、届く敵が1体だけなら、手札の少し上で離すだけで攻撃できる
        if (PlayerDataManager::GetData().battlesWon >= 2
            && m_selectedCardIndex >= 0 && m_selectedCardIndex < (int)m_hand.GetCards().size())
        {
            CardData d = *m_hand.GetCards()[m_selectedCardIndex]->GetData();
            ApplyKnifeThrow(d, m_player);
            if (d.type == CardType::Attack && !AimsFreely(d) && SoleTargetInRange(d) >= 0) Hint::Request("quickAttack");
        }
        for (auto e : m_enemies)
            if (e->IsSnake())   // オロチの見どころ（出会った時点で）
            {
                Hint::Request("snakeWeak");
                Hint::Request("molt");
            }
        if (!m_camTut.Active() && PlayerDataManager::GetData().tutorialCamera)   // カメラ操作のチュートリアルの後に（重ねない）
            Hint::Request("focus");
    }
    else Hint::Resolve("endTurn");
}

// ======================================================================
// 初戦のチュートリアル（言われた操作をすると進む。手順と判定は BattleTutorial、ここは盤面とのつなぎ）
// ======================================================================

// 始める（戦闘開始の演出が終わってから）・終わったら「見た」を保存して、保留していたレリックを発動
void BattleScene::UpdateTutorial(float dt)
{
    if (m_holdForTutorial && !m_tutorialStarted && !TurnBanner::IsActive())
    {
        m_tutorialStarted = true;
        m_tutorial.Start();
    }
    m_tutorial.Update(dt);
    if (m_tutorial.ConsumeFinished())   // 最後まで行った／スキップした：もう出さない
    {
        PlayerDataManager::GetData().tutorialBattle = true;
        PlayerDataManager::Save();
        OnTutorialClosed();
    }
    m_camTut.Update(dt, m_camera.Ops());   // カメラ操作のチュートリアル（始めるのは MaybeStartCameraTutorial）
    if (m_camTut.ConsumeFinished())
    {
        PlayerDataManager::GetData().tutorialCamera = true;
        PlayerDataManager::Save();
    }
}

// 照らす場所（今のカメラ・手札の位置で毎フレーム計算）と、手本の手の動き（始点 → 終点）
void BattleScene::TutorialSpots(std::vector<URect>& spots, XMFLOAT2& from, XMFLOAT2& to, bool& demo) const
{
    demo = false;
    const BattleTutorial::Step* st = m_tutorial.Current();
    if (!st) return;
    if (st->endTurn)   // ターン終了のボタン（描く所と同じ）
    {
        const XMFLOAT4 r = PileFx::EndTurnRect((float)m_screenWidth, (float)m_screenHeight);
        spots.push_back({ r.x, r.y, r.z, r.w });
        from = XMFLOAT2(r.x + r.z * 0.5f, r.y - 80.0f);
        to = XMFLOAT2(r.x + r.z * 0.5f, r.y + r.w * 0.5f);
        demo = true;
        return;
    }
    // 使うカード（手札で最初のその種類）
    const auto& cards = m_hand.GetCards();
    float x, y, w, h;
    if (st->card == CardType::Move && GetHitmarkRect(x, y, w, h)) spots.push_back({ x, y, w, h });   // 移動の手順：敵の頭上の赤い警告も照らす
    for (int i = 0; i < (int)cards.size(); i++)
        if (cards[i]->GetData()->type == st->card && GetCardRect(i, x, y, w, h))
        {
            spots.push_back({ x, y, w, h });
            from = XMFLOAT2(x + w * 0.5f, y + h * 0.35f);
            demo = true;
            break;
        }
    // 行き先：決めたマス。決めていなければ最初の敵
    int c = st->col, r = st->row;
    if (c < 0 && !m_enemies.empty()) { c = m_enemies[0]->gridCol; r = m_enemies[0]->gridRow; }
    float cx, cy, rx, ry, dx, dy;
    if (c < 0 || !CellToScreen(c, r, cx, cy)) { demo = false; return; }
    // マスの画面での大きさ：となりのマスの中心との距離から（ズーム・角度が変わっても合う）
    float mw = 72.0f, mh = 56.0f;
    if (CellToScreen(c + 1, r, rx, ry)) mw = fabsf(rx - cx) * 0.95f;
    if (CellToScreen(c, r + 1, dx, dy)) mh = fabsf(dy - cy) * 0.95f;
    spots.push_back({ cx - mw * 0.5f, cy - mh * 0.5f, mw, mh });
    to = XMFLOAT2(cx, cy);
}

void BattleScene::DrawTutorial(UiContext& ui) const
{
    if (m_camTut.Active()) m_camTut.Draw(ui, m_battleUI->PlayerHud().home);   // カメラ操作のチュートリアル
    if (!m_tutorial.Active()) return;
    std::vector<URect> spots;
    XMFLOAT2 from(0, 0), to(0, 0);
    bool demo = false;
    TutorialSpots(spots, from, to, demo);
    const bool holding = m_selectedCardIndex >= 0;   // カードを掴んでいる間は暗くしない・手本も出さない（行き先の枠だけ光る）
    m_tutorial.Draw(ui, spots, !holding, from, to, demo && !holding);
}

// 言われた操作ではない時：自分の頭の上に短く知らせる（エナジー不足と同じ出し方）
void BattleScene::TutorialNotice(const wchar_t* text)
{
    float px = (m_playerCol - m_gridMap->GetCols() / 2.0f) * 1.1f;
    float pz = (m_playerRow - m_gridMap->GetRows() / 2.0f) * 1.1f;
    FloatingTextManager::Spawn(px, 1.3f, pz, text, XMFLOAT4(1.0f, 0.85f, 0.3f, 1.0f), 26.0f);
}
