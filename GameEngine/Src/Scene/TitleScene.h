#pragma once
#include "Scene.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "input.h"
#include "Scenetype.h"
#include "SceneManager.h"
#include "URect.h"
#include "TitleStage.h"
#include "TitleHand.h"
#include "TitleFall.h"
#include "TitleLogo.h"
#include "ScreenBreakFx.h"
#include <functional>

// SceneTypeだけ使えるように
enum class SceneType;

// タイトル：戦闘の盤面（TitleStage）の上に、メニューの手札（TitleHand）、題名（TitleLogo）、画面端を降るカード（TitleFall）
class TitleScene : public Scene
{
public:
    TitleScene();
    ~TitleScene();

    bool Init(ID3D11Device* device, ID3D11DeviceContext* context,
        int screenWidth, int screenHeight, HWND hWnd, IDXGISwapChain* swapChain) override;
    void Update(float deltaTime) override;
    void Draw() override;
    void HandleInput() override;

    // シーン切り替え用コールバック
    std::function<void(SceneType)> onChangeScene;
    std::function<void(SceneType, std::function<void()>)> onChangeSceneNow;   // もう真っ黒なので、暗くする所を飛ばして切り替える
    std::function<void(const URect&)> onOpenSettings;   // 「設定」のカード。渡すのは、窓になるカードの場所
    std::function<void()> onQuit;           // 「終了」のカード

private:
    enum class Phase { In, Live, Out, Leave };   // 出てくる → 選べる → 放置でいったん戻る（そしてまた In へ）／Leave＝選んだ後の演出
    void SetPhase(Phase p);
    void UpdatePhase(float dt);
    void SkipIntro();               // 題名と手札の登場を飛ばして、すぐ選べるようにする
    void Choose(TitleMenu menu);
    void UpdateLeave(float dt);             // 選んだ後の演出を、時刻で進める
    void Finish();                          // 真っ黒になった：場面を切り替える

    SpriteRenderer* m_spriteRenderer;
    TextRenderer* m_textRenderer;
    Input m_input;
    TitleStage m_stage;
    TitleHand m_hand;
    TitleFall m_fall;
    TitleLogo m_logo;
    ScreenBreakFx m_break;
    TitleMenu m_choice = TitleMenu::None;       // 選んだメニュー
    bool m_finished = false;
    float m_auto = 3.0f;                        // 放置中に、勝手にカードを使うまで

    int m_screenWidth = 0, m_screenHeight = 0;
    float m_time = 0.0f;

    Phase m_phase = Phase::In;
    float m_phaseTime = 0.0f;
    float m_idle = 0.0f;                        // 何も触っていない秒数
    POINT m_prevMouse = { -1, -1 };

    int  m_live = 0;                            // HandleInput が呼ばれている間だけ正（窓が開いている間・暗転中は 0）
    bool m_skipFirstFrame = true;
};
