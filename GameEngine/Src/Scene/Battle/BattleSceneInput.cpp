#include "CardEffect.h"
#include "Clock.h"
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
#include "PileFx.h"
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

// BattleScene の入力（HandleInput とその下の関数）。状態はシーンのものをそのまま使うので、クラスは分けずにファイルだけ分ける
// ほかは BattleSceneInputSelect（選ぶ画面）/ InputMove（移動）/ InputPlay（カードを使う）.cpp

// 戦闘の入力。どの操作をどこで受けるかの振り分けだけ（中身は下の関数）
void BattleScene::HandleInput()
{
    UpdateAimPos();          // 狙っている点（下の関数は、盤面のマスをこれで選ぶ）
    // 指：カメラを戻すボタン（左下）。押したら、離すまでカードと盤面の操作をしない（2本指と同じ止め方）
    if (m_input.IsTouch() && m_input.GetMouseButtonTrigger(0) && m_battleUI->PlayerHud().home.has(m_input.GetMousePos()))
    {
        m_camera.RequestHome();
        Audio::PlaySE("Assets/Sound/se/click.mp3");
        m_touchGesture = true;
    }
    // 指：2本目が触れてから、全部の指を離した次のフレームまでは、カメラの操作だけ（1本目の指が「クリック」として届いても、カードを使ったり選んだりしない）
    if (m_input.FingerCount() >= 2) m_touchGesture = true;
    else if (m_input.FingerCount() == 0 && m_input.FingerCountOld() == 0) m_touchGesture = false;
    if (m_touchGesture)
    {
        m_touchAimed = false;
        m_pathBuilding = false;
        m_movePath.clear();
        m_moveReleaseSuppress = false;
        return;
    }
    if (m_camTut.Active())   // カメラ操作のチュートリアル中は、カメラの操作だけ（カード・ターン終了は止める。左クリックはスキップだけ）
    {
        if (m_input.GetMouseButtonTrigger(0)) m_camTut.SkipClicked(m_input.GetMousePos(), (float)m_screenWidth);
        return;
    }
    if (m_tutorial.Active() && m_input.GetMouseButtonTrigger(0)
        && m_tutorial.SkipClicked(m_input.GetMousePos(), (float)m_screenWidth)) return;   // 初戦のチュートリアルのスキップ
    if (HandleBattleEndInput()) return;                                 // 勝敗後：クリックで次へ
    if (!m_turnManager.IsPlayerTurn()) return;                          // プレイヤーターン以外は無視
    if (m_drawSeqRemaining > 0 || m_reshuffleFxTimer > 0.0f) return;    // 時間差ドロー中／リシャッフル演出中は操作不可
    if (m_discardSelectCount > 0) { HandleDiscardSelectInput(); return; }   // 捨てるカードの選択中
    if (m_turnBurnPending && RelicManager::SumValue("turnBurn") > 0) return;   // 灰の王冠で廃棄するまで待つ

    PickEnemyOnGrid();          // 盤面の敵クリックで範囲を見る
    UpdateHoveredCell();        // 指しているマス・狙い確定のタイマー
    UpdateMovePath();           // 移動カードの経路づくり
    HandleReleaseToPlay();      // 左ボタンを離したら使う
    HandleClickInput();         // 山札・捨て札ボタン、一覧から選ぶ、クリックで使う
    HandleHandInput();          // 手札を選ぶ・ホバー
    HandleTurnEndAndPanel();    // ターン終了ボタン、敵パネル
}

// 勝敗後：負けたらクリックで結果画面へ。勝敗が付いていたら true
bool BattleScene::HandleBattleEndInput()
{
    if (m_battleResult == BattleResult::Win) return true;   // 勝った後は、報酬の一覧（RewardListPanel）が操作を受ける
    if (m_battleResult == BattleResult::Lose)
    {
        if (m_input.GetMouseButtonTrigger(0) && onChangeScene)
        {
            PlayerDataManager::DeleteSave();   // ゲームオーバー＝セーブ削除
            onChangeScene(SceneType::Result);
        }
        return true;
    }
    return false;
}

// 報酬の一覧を終えた：フィールドへ（最後のボスなら結果画面へ。クリア＝セーブ削除）
void BattleScene::LeaveAfterWin()
{
    if (!onChangeScene) return;
    if (m_lastBoss)
    {
        PlayerDataManager::DeleteSave();
        onChangeScene(SceneType::Result);
    }
    else onChangeScene(SceneType::Field);
}

// 盤面の敵をクリック → その敵の範囲を見る（もう一度で解除）
void BattleScene::PickEnemyOnGrid()
{
    // マウスは押した時。指は離した時（1本指でカメラを動かした時は選ばない）
    const bool pick = m_input.IsTouch() ? (m_input.GetMouseButtonRelease(0) && !m_camera.OneFingerPanned())
                                        : m_input.GetMouseButtonTrigger(0);
    if (pick && m_selectedCardIndex < 0
        && m_input.GetMousePos().x < m_screenWidth - 250.0f      // パネル上は無視
        && m_input.GetMousePos().y < m_screenHeight - 150.0f)     // 手札エリアも無視
    {
        auto rc = m_gridMap->GetClickedCell3D(m_input.GetMousePos(),
            m_renderer3D->GetViewMatrix(), m_renderer3D->GetProjectionMatrix(),
            m_screenWidth, m_screenHeight);
        int found = -1;
        if (rc.cell)
            for (int i = 0; i < (int)m_enemies.size(); i++)
                for (auto& [dc, dr] : m_enemies[i]->GetGridShape())
                    if (m_enemies[i]->gridCol + dc == rc.col && m_enemies[i]->gridRow + dr == rc.row)
                        found = i;
        m_selectedEnemyRange = (found >= 0 && found != m_selectedEnemyRange) ? found : -1;
    }
}

// 狙っている点：マウスはマウスの位置。指は指の位置（TOUCH_AIM_LIFT だけ上へずらせる。今は 0）
//   指を離したコマは、離す直前の点（離して使う時に使う）。指が触れていない時は、どこも狙っていない
void BattleScene::UpdateAimPos()
{
    if (!m_input.IsTouch()) { m_aimPos = m_input.GetMousePos(); return; }
    if (m_input.FingerCount() > 0)
    {
        if (m_input.FingerCountOld() == 0) m_touchCarryX = m_touchCarryY = 0.0f;   // 新しく触れた：前のずれを捨てる
        const Point f = m_input.FingerPos(0);
        m_touchAim = { f.x + (int)m_touchCarryX, f.y - TOUCH_AIM_LIFT + (int)m_touchCarryY };
        m_aimPos = m_touchAim;
    }
    else if (m_input.FingerCountOld() > 0) m_aimPos = m_touchAim;   // 離したコマ
    else m_aimPos = { -10000, -10000 };
}

// 指しているマス（m_hoveredCell）と、同じマスをいつから指しているか（狙い確定用）
void BattleScene::UpdateHoveredCell()
{
    // カード選択中はマウスのマスにハイライト
    if (m_selectedCardIndex >= 0)
    {
        Point gridMousePos = m_aimPos;   // 狙っている点（指なら指の少し上）
        if (gridMousePos.y > m_screenHeight + 200)
            gridMousePos.y = m_screenHeight + 200;
        auto result = m_gridMap->GetClickedCell3D(
            gridMousePos,
            m_renderer3D->GetViewMatrix(),
            m_renderer3D->GetProjectionMatrix(),
            m_screenWidth,
            m_screenHeight
        );

        if (result.cell)
            m_hoveredCell = { result.col, result.row };
        else
            m_hoveredCell = { -1, -1 };   // マス外に出たら自動ホバー（敵）に戻す
    }
    else
    {
        Point mousePos = m_input.GetMousePos();
        auto result = m_gridMap->GetClickedCell3D(
            mousePos,
            m_renderer3D->GetViewMatrix(),
            m_renderer3D->GetProjectionMatrix(),
            m_screenWidth,
            m_screenHeight
        );

        if (result.cell)
            m_hoveredCell = { result.col, result.row };
        else
            m_hoveredCell = { -1, -1 };

        m_highlighter.ClearPlayerHighlight(m_gridMap);
    }

    // 狙っているマスがいつから同じか
    if (m_hoveredCell != m_aimCell)
    {
        m_aimCell = m_hoveredCell;
        m_aimSince = Clock::NowMs();
        // 指：触れた瞬間のマスは、なぞって通り過ぎたのではなく、そこを押した → すぐ使えるように（すばやいタップで使えなかった）
        if (m_input.IsTouch() && m_input.FingerCount() > 0 && m_input.FingerCountOld() == 0)
            m_aimSince = (m_aimSince > AIM_SETTLE_MS) ? m_aimSince - AIM_SETTLE_MS : 0;
    }
}

// クリック：山札・捨て札・廃棄札ボタン、一覧から選ぶ（探す・回収）、盤面クリックで使う／外して解除
void BattleScene::HandleClickInput()
{
    if (!m_input.GetMouseButtonTrigger(0)) return;

    // 山札・捨て札ボタンの位置（PileFx：描く所と同じ）
    const float pileSW = (float)m_screenWidth, pileSH = (float)m_screenHeight;

    Point mousePos = m_input.GetMousePos();

    // カードエリアにマウスがあるかチェック
    bool isOnCard = (m_battleUI->GetCardAtScreenPos(mousePos) >= 0);

    Point gridMousePos2 = mousePos;
    if (gridMousePos2.y > m_screenHeight - 200)
        gridMousePos2.y = m_screenHeight - 200;
    auto result = m_gridMap->GetClickedCell3D(
        gridMousePos2,
        m_renderer3D->GetViewMatrix(),
        m_renderer3D->GetProjectionMatrix(),
        m_screenWidth,
        m_screenHeight
    );

    // 山札ボタン
    if (PileFx::OnPile(PileFx::Pile::Draw, pileSW, pileSH, (float)mousePos.x, (float)mousePos.y))
    {
        m_showDrawPile = !m_showDrawPile;
        Audio::PlaySE("Assets/Sound/se/click.mp3");
        m_showDiscardPile = false;
    }

    // 捨て札ボタン
    else if (PileFx::OnPile(PileFx::Pile::Discard, pileSW, pileSH, (float)mousePos.x, (float)mousePos.y))
    {
        m_showDiscardPile = !m_showDiscardPile;
        Audio::PlaySE("Assets/Sound/se/click.mp3");
        m_showDrawPile = false;
    }

    // 廃棄札ボタン
    else if (m_deck.GetExhaustPileCount() > 0
        && PileFx::OnPile(PileFx::Pile::Exhaust, pileSW, pileSH, (float)mousePos.x, (float)mousePos.y))
    {
        m_showExhaustPile = !m_showExhaustPile;
        Audio::PlaySE("Assets/Sound/se/click.mp3");
        m_showDrawPile = false;
        m_showDiscardPile = false;
    }

    // 一覧から選ぶ（山札から探す・捨て札から回収・廃棄札から戻す）
    else if (m_cardSelecting && (m_showDrawPile || m_showDiscardPile || m_showExhaustPile))
        HandlePilePick(mousePos);
    // 見るだけの一覧：枠の外で閉じる
    else if (m_showDrawPile || m_showDiscardPile || m_showExhaustPile)
    {
        if (!m_battleUI->PileViewerRect().has(mousePos))
        {
            m_showDrawPile = false;
            m_showDiscardPile = false;
            m_showExhaustPile = false;
        }
    }

    if (result.cell && !isOnCard)
    {
        if (m_selectedCardIndex >= 0
            && m_selectedCardIndex < (int)m_hand.GetCards().size()
            && m_hand.GetCards()[m_selectedCardIndex]->GetData()->type != CardType::Move
            && !m_input.IsTouch())
            PlayCard(result.col, result.row, nullptr);   // クリックで使う（指は、なぞって離した時に使う＝HandleReleaseToPlay）
    }
    else if (m_selectedCardIndex >= 0 && !isOnCard
        && m_hand.GetCards()[m_selectedCardIndex]->GetData()->type != CardType::Move)
        m_selectedCardIndex = -1;
}

// 手札：クリックで選ぶ／同じカードで解除（エナジー不足は知らせて解除）、ホバー
void BattleScene::HandleHandInput()
{
    Point mousePos = m_input.GetMousePos();
    int cardUnder = m_battleUI->GetCardAtScreenPos(mousePos);
    if (cardUnder >= 0 && m_input.GetMouseButtonTrigger(0))
    {
        if (m_selectedCardIndex == cardUnder)
        {
            m_selectedCardIndex = -1;                       // 同じカード再クリック→解除
        }
        else if (!m_tutorial.AllowsSelect(m_hand.GetCards()[cardUnder]->GetData()->type))
        {
            TutorialNotice(L"光っているカードを使おう");   // 初戦のチュートリアル：言われたカード以外は選ばない
        }
        else
        {
            int cost = m_player->CostOf(*m_hand.GetCards()[cardUnder]->GetData(), m_hand.GetCards()[cardUnder]->CostThisTurn());
            if (m_player->GetEnergy() < cost)
            {
                // エナジー不足：アウトライン付き浮遊テキストで通知し、自動で選択解除
                float px = (m_playerCol - m_gridMap->GetCols() / 2.0f) * 1.1f;
                float pz = (m_playerRow - m_gridMap->GetRows() / 2.0f) * 1.1f;
                FloatingTextManager::Spawn(px, 1.3f, pz, L"エナジーがたりない",
                    XMFLOAT4(1.0f, 0.45f, 0.2f, 1.0f), 30.0f);
                m_selectedCardIndex = -1;
            }
            else
            {
                m_selectedCardIndex = cardUnder;
            }
        }
    }

    // 指が触れていない時は、手札のどれにも乗っていない（指を離した後も、マウスの位置は最後の所に残るため）
    const bool touchAway = m_input.IsTouch() && m_input.FingerCount() == 0 && m_input.FingerCountOld() == 0;
    m_hoveredCardIndex = touchAway ? -1 : m_battleUI->GetCardAtScreenPos(mousePos);
    if (m_selectedCardIndex >= 0) CardTooltip::ClearHeld();   // 選んでいる間は、残っている説明も消す（窓の上のクリックを盤面に通す）
    if (m_hoveredCardIndex != m_prevHoveredCard)
    {
        if (m_hoveredCardIndex >= 0) Audio::PlaySE("Assets/Sound/se/hover.mp3");
        m_prevHoveredCard = m_hoveredCardIndex;
    }
}

// ターン終了ボタン、敵パネルのクリック（範囲を見る＋その敵へカメラ）
void BattleScene::HandleTurnEndAndPanel()
{
    // ターンエンドボタン（右下）
    if (m_battleResult == BattleResult::None)
    {
        XMFLOAT4 er = PileFx::EndTurnRect((float)m_screenWidth, (float)m_screenHeight);   // 描く所と同じ
        float btnW = er.z, btnH = er.w, btnX = er.x, btnY = er.y;

        if (m_input.GetMouseButtonTrigger(0))
        {
            Point mp = m_input.GetMousePos();
            if (mp.x >= btnX && mp.x <= btnX + btnW
                && mp.y >= btnY && mp.y <= btnY + btnH)
            {
                if (!m_tutorial.AllowsEndTurn())
                    TutorialNotice(L"まずは光っている所の操作をしよう");   // 初戦のチュートリアル：まだターン終了の手順ではない
                else
                {
                    Audio::PlaySE("Assets/Sound/se/click.mp3");
                    m_selectedCardIndex = -1;   // 選択解除してからターン終了
                    m_cardSelecting = false;    // ドロー/捨札選択も解除
                    m_turnManager.EndTurn();
                    m_tutorial.OnTurnEnded();
                }
            }
        }
    }

    // 敵パネルクリック → 範囲選択＋その敵へカメラ
    if (m_input.GetMouseButtonTrigger(0))
    {
        int i = BattleUI::EnemyEntryAt(m_input.GetMousePos(), m_enemies, m_screenWidth);
        if (i >= 0)
        {
            m_selectedEnemyRange = (m_selectedEnemyRange == i) ? -1 : i;
            m_camera.LookAt(m_enemies[i]->worldX, m_enemies[i]->worldZ);
        }
    }
}

// 右クリック（ボタン1）：経路キャンセル → カード選択キャンセル の二段階
void BattleScene::HandleRightClickCancel()
{
    if (m_input.GetMouseButtonTrigger(1)
        && m_selectedCardIndex >= 0
        && m_selectedCardIndex < (int)m_hand.GetCards().size())
    {
        bool isMove = (m_hand.GetCards()[m_selectedCardIndex]->GetData()->type == CardType::Move);

        if (isMove && !m_movePath.empty())
        {
            // 経路がある → 経路だけキャンセル（カードは維持）
            m_movePath.clear();
            m_moveReleaseSuppress = true;
            m_suppressCell = m_hoveredCell;
        }
        else
        {
            // 経路が無い or 移動以外のカード → カード選択解除
            m_selectedCardIndex = -1;
            m_movePath.clear();
            m_moveReleaseSuppress = false;
        }
    }
}
