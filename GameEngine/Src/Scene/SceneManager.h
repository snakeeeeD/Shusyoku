#pragma once
#include "Scene.h"
#include "HoverLift.h"
#include <memory>
#include <string> 
#include <vector>
#include "SceneType.h"
#include "TextRenderer.h"
#include "SpriteRenderer.h"
#include "input.h"
#include "TextureManager.h"
#include "MaterialDataBase.h"
#include "CardDataBase.h"
#include "EventDataBase.h"
#include "Telemetry.h"
#include "EncounterEditor.h"

#include "TitleScene.h"
#include "BattleScene.h"
#include "RoomScene.h"
#include "FieldMap.h"
#include "ShopScene.h"
#include "ResultScene.h"
#include "URect.h"
#include "ScrollList.h"
#include "UiContext.h"
#include "GlossaryPanel.h"
#include "SettingsPanel.h"
#include "Tutorials.h"     // TutorialPanel と、チュートリアルの中身の表
#include "CraftTutorial.h"   // 合成のチュートリアル（行動で進む）
#include "Splash.h"          // 起動ロゴ
#include "EventPanel.h"
#include "ItemPanel.h"
#include "DeckPanel.h"
#include "RestPanel.h"
#include "MapPanel.h"
#include "BossRelicPanel.h"
#include "CardRewardPanel.h"
#include "RewardListPanel.h"

#include <functional>
class SceneManager
{
public:
    SceneManager();
    ~SceneManager();

    static const char* SceneName(SceneType t) {
        switch (t) {
        case SceneType::Title:      return "title";
        case SceneType::Battle:     return "battle";
        case SceneType::Field:      return "field";
        case SceneType::Shop:       return "shop";
        case SceneType::Result:     return "result";
        case SceneType::QuickSelect: return "quickselect";
        default:                    return "other";
        }
    }

    bool Init(const Gpu& gpu,
        int screenWidth, int screenHeight);

    void ChangeScene(SceneType type);

    enum class Fade { None, Out, In };
    Fade m_fadeState = Fade::None;
    float m_fadeAlpha = 0.0f;                 // 1=真っ黒, 0=透明
    bool m_packWait = false;                  // 行き先に要る素材の束を、真っ黒のまま待っている（ブラウザ版。AssetPacks）
    SceneType m_pendingScene = SceneType::Title;
    static constexpr float FADE_SPEED = 3.0f; // 1秒あたり（約0.33秒で完了）
    void DoChangeScene(SceneType type);       // 実際の切替

    void ChangeScene(SceneType type, std::function<void()> onBlack);  // onBlackを真っ黒の瞬間に実行
    std::function<void()> m_onBlack;                                  // 暗転完了時に一度だけ実行

    void Update(float deltaTime);
    void Draw();
    void DrawImGui();
    void HandleInput();

    bool BattleTutorialActive() const;   // 今の戦闘で初戦・カメラ操作のチュートリアル中か（ヒントを止める）
    std::vector<URect> CraftTutorialSpots(bool clickable = false) const;   // 合成のチュートリアルで今照らす場所（clickable＝押せる所だけ）
    void ShowTutorialOnce(TutorialId id);   // 初めての時に1回だけ（中身は Tutorials.h）
    URect TutorialSpot(const TutorialPanel::Page& pg) const;   // 照らす場所（戦闘の物なら今の位置）

    void DrawBarTips();


    void  GetBackBtnRect(float& x, float& y, float& w, float& h) const;
    bool  BackBtnHit(Point m) const;
    void  DrawBehindPanels(UiContext& ui, bool covered);   // イベント・報酬・休憩の窓（covered＝帯から開いた窓の後ろ。暗く見えるだけで反応しない）
    void  DrawBackButton();

    std::string m_generalBgm;
    int m_generalBgmLayer = -1;
    void PlayGeneralBGM();

private:
    Scene* m_currentScene;
    SceneType m_currentType;

    Gpu m_gpu;   // GPU の窓口（場面を作る時・窓に渡す）

    TextRenderer* m_textRenderer = nullptr;

    int m_screenWidth;
    int m_screenHeight;

    SpriteRenderer* m_uiSprite = nullptr;
    Input m_uiInput;

    // 起動ロゴの間（ゲームの読み込みを1コマに1つずつ進める）
    Splash m_splash;
    bool m_booting = true;
    std::vector<std::function<void()>> m_loadSteps;
    size_t m_loadNext = 0;
    std::vector<std::function<void()>> BootLoadSteps();
    void UpdateBoot(float deltaTime);




    bool m_mDrag = false;
    int  m_mDragStartY = 0;
    int  m_mDragLastY = 0;
    bool m_mDragMoved = false;   // 閾値以上動いた＝ドラッグ扱い（選択を抑制）

    float m_uiTime = 0.0f;

    void DrawOverlay();





    void DrawItemTooltip(const std::string& id, Point mp);


    void OpenRest();
    bool CanCraft() const;                    // 合成できる画面か（戦闘中は勝った後だけ）
    const wchar_t* TravelBlock() const;       // マップで次のマスへ進めない理由（nullptr＝進める。L""＝進めないが、理由は書かない）
    void Travel(int col, int row);            // マップの窓で、次のマスを押した
    FieldMap::Battle m_nextBattle;            // 次に始める戦闘
    void Proceed();                           // 「先に進む」：マップを開く（クイックプレイは次の戦闘へ）
    void EnterRoom();                         // 部屋に入った：旅立ち・イベント・休憩を開く
    void SyncOpenNode();                      // イベント・休憩の途中を覚える（つづきから開き直す）
    bool m_autoMap = false;                   // 部屋に何も無ければ、入った時に1回マップを開く

    float m_craftFxTimer = 0.0f;         // >0の間 演出再生
    std::string m_craftFxCard;           // 完成カードID
    bool m_craftFxForge = false;         // この演出が鍛冶（強化・合成）か。呪いなどを見せる時は今までの演出
    static constexpr float CRAFT_FX_DURATION = 0.9f;
    void DrawCraftFx();
    void StartCardFx(const std::string& id, bool forge);   // カードの出現演出を始める
    void DrawForgeFx(const CardData* card);                // 鍛冶の演出（ForgeFx）
    struct CardFx { std::string id; bool forge; };
    std::vector<CardFx> m_craftFxQueue;        // 続けて見せるカード（呪いを2枚もらう時・磨き石で強化した時など）。forge＝鍛冶の演出
    void PlayNextCardFx();                     // 列の先頭のカードを出現演出で見せる

    void DrawRelicBar();
    void GetRelicRect(int i, float& x, float& y, float& w, float& h) const;
    std::string HoveredRelic(Point mp) const;


    bool m_eatRelease = false;   // 確認の窓で押したクリックの「離す」を、閉じた後の画面に渡さない



    bool m_swallowSceneClick = false;   // モーダルを閉じたクリックが下のシーンに漏れないよう、ボタンを離すまでシーンの入力を止める
    // 用語集の窓（Glossary::RequestOpen でどこからでも開ける）
    GlossaryPanel m_glossary;
    // 設定の窓（帯のギア・タイトルの左下から）
    SettingsPanel m_settings;
    // ページ型のチュートリアル
    TutorialPanel m_tutorial;
    CraftTutorial m_craftTut;                  // 合成のチュートリアル（初勝利でもらったコアと素材で1枚作る）
    float m_craftTutWait = -1.0f;              // 出すまでの待ち（-1＝待っていない）
    // イベントの窓（フィールドのイベントマス・エディタから）
    EventPanel m_event;
    // アイテムの窓（持ち物と合成）
    ItemPanel m_items;
    // デッキの窓（帯の「デッキ」・休憩の「強化」）
    DeckPanel m_deck;
    RestPanel m_rest;             // 休憩の窓
    MapPanel m_map;               // マップの窓
    BossRelicPanel m_bossRelic;   // ボスのレリックの3択
    CardRewardPanel m_cardReward; // カード獲得の窓
    RewardListPanel m_rewardList; // 勝った時の報酬の一覧
    void OpenCardReward(const std::vector<std::string>& choices, bool canReturn);   // カード獲得の窓を開く（記録・曲・初回の説明も）
    std::string m_cardMode;       // 今のカード獲得の種類（引き直しで、同じ種類を作る）
    // 窓のクラスに渡す描画と入力の道具
    UiContext Ui() { return { m_textRenderer, m_uiSprite, &m_uiInput, m_screenWidth, m_screenHeight, m_uiTime, &m_gpu }; }
    bool AnyModalOpen() const;
    bool PanelPausesScene() const;        // シーンの Update を止める窓が開いているか
    // 入力（HandleInput は上から順に呼び、受け取った所で止まる）
    bool HandleConfirmAndTooltip();
    void HandleScrollDrag();
    void LogInputState();
    bool HandleOverlayInput(UiContext& ui);
    bool HandleTopBarInput(UiContext& ui);
    bool SwitchBarPanel(Point m);   // 帯の窓を開いている時に、別の帯のボタンを押した：今の窓を閉じて、そっちを開く
    bool HandleBossRelicInput(UiContext& ui);
    bool HandleCardRewardInput(UiContext& ui);
    bool HandleRewardListInput(UiContext& ui);
    bool HandleFieldPanelInput(UiContext& ui);
    void PassInputToScene();
    bool TooltipBlocked() const;          // カードの説明を残せない画面が開いているか


    // 上部の帯の数値欄（0=HP, 1=Steps, 2=Layer, 3=G）。描画と説明のホバー判定で共有
    URect BarStatRect(int i) const
    {
        const float xs[] = { 8.0f, 136.0f, 268.0f, (float)m_screenWidth - 572.0f };
        const float ws[] = { 120.0f, 120.0f, 110.0f, 90.0f };
        if (!UiContext::BarBig()) return { xs[i], 6.0f, ws[i], 28.0f };
        // 指：大きくする。左の3つ（見るだけ）は左から詰める。ゴールドはマップとアイテムの間の真ん中
        const float s = UiContext::BAR_SCALE_TOUCH, w = ws[i] * s, h = 28.0f * s, y = (UiContext::BarH() - 2.0f - h) / 2.0f;
        if (i < 3) { float x = 8.0f; for (int k = 0; k < i; k++) x += ws[k] * s + 10.0f; return { x, y, w, h }; }
        const URect m = BarButtonRect(0), it = BarButtonRect(1);
        return { (m.x + m.w + it.x) / 2.0f - w / 2.0f, y, w, h };
    }

    URect BarGearRect() const { return BarScaled({ (float)m_screenWidth - 58.0f, 5.0f, 48.0f, 30.0f }); }   // 帯の設定ボタン（ギア）
    // 上部の帯のボタン（0=マップ, 1=アイテム, 2=デッキ）。描画・クリック・説明で共有
    URect BarButtonRect(int i) const
    {
        const float xs[] = { (float)m_screenWidth - 680.0f, (float)m_screenWidth - 470.0f, (float)m_screenWidth - 220.0f };
        const float ws[] = { 36.0f, 90.0f, 100.0f };
        return BarScaled({ xs[i], 5.0f, ws[i], 30.0f });
    }
    // 指の時：ボタンを今の真ん中のまま大きくして、太い帯の高さの真ん中に置く（ボタンどうしの間は今のまま。右端からははみ出さない）
    URect BarScaled(const URect& r) const
    {
        if (!UiContext::BarBig()) return r;
        const float s = UiContext::BAR_SCALE_TOUCH, w = r.w * s, h = r.h * s;
        const float x = (std::min)(r.x + r.w / 2.0f - w / 2.0f, (float)m_screenWidth - 8.0f - w);
        return { x, (UiContext::BarH() - 2.0f - h) / 2.0f, w, h };
    }

    // ホバー中のボタンは少し持ち上げて描く（判定と色は元の矩形のまま＝持ち上がっても外れない。UiContext と共通）
    URect Lifted(const URect& r) { return Ui().Lifted(r); }

    // 上部のバー（HP・デッキ・設定など）を出すシーンか
    bool HasTopBar() const { return m_currentType != SceneType::Title && m_currentType != SceneType::QuickSelect; }
    bool Popping() const { return m_map.Animating() || m_items.Animating() || m_deck.Animating(); }   // 帯の窓が開く・閉じる途中（押せない）
};