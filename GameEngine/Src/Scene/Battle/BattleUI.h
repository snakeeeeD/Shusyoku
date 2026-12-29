#pragma once
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "Renderer3D.h"
#include "Player.h"
#include "Enemy.h"
#include "Hand.h"
#include "Deck.h"
#include "TurnManager.h"
#include "GridMap.h"
#include "CardDataBase.h"
#include "CardVisual.h"
#include "HandMotion.h"
#include "ItemTooltip.h"
#include "BattleHighlighter.h"
#include "TextureManager.h"
#include "FloatingText.h"
#include "URect.h"
#include "HpBar.h"
#include "CardBurn.h"
#include <vector>
#include <utility>
#include <string>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）

enum class BattleResult
{
    None,
    Win,
    Lose,
};

struct DrawCardEffect
{
    std::string cardId;
    float x, y;
    float targetX, targetY;
    float alpha;
    float timer;
    bool  done;
    float delay = 0.0f;      // >0 の間は待つ（リシャッフル演出の後に飛ばす）
    bool  started = false;   // 動き出した（音を鳴らした）か
    float startX = 0.0f, startY = 0.0f;   // 動き出した位置（山札）
};

struct DiscardCardEffect {
    float startX, startY;
    float startScale = 1.0f;
    float startRot = 0.0f;
    float alpha;
    float timer;
    bool done;
    CardType cardType = CardType::Skill;   // 種別（色表示用）
    float delay = 0.0f;                     // 開始遅延（過負荷の先出し用）
    const CardData* data = nullptr;
    bool  fromCenter = false;               // 中央スタート（過負荷）
    bool exhaust = false;
    bool sparked = false;
    bool streaked = false;   // 捨て札への光の帯を出したか
};


struct PlayCardEffect {
    float startX, startY;
    float startScale = 1.0f;
    float startRot = 0.0f;
    float alpha;
    float timer;
    bool done;
    CardType cardType;
    const CardData* data = nullptr;
    float delay = 0.0f;
    bool isBurn = false;
    bool exhaust = false;
    bool sparked = false;
    bool streaked = false;   // 捨て札への光の帯を出したか
    float offsetX = 0.0f;    // 真ん中から右へずらす（燃やしたカードを、使ったカードの横に並べる）
};

struct BattleUIContext
{
    Player* player;
    std::vector<Enemy*>* enemies;
    Hand* hand;
    Deck* deck;
    TurnManager* turnManager;
    Renderer3D* renderer3D;
    GridMap* gridMap;

    int playerCol, playerRow;
    int selectedCardIndex;
    int hoveredCardIndex;
    std::pair<int, int> hoveredCell;
    float highlightTimer;
    BattleResult battleResult;
    Point mousePos;

    bool showDrawPile;
    bool showDiscardPile;
    bool showExhaustPile;
    bool isPlayerTurn;
    bool showMoveArrows = true;
    bool cardSelecting = false;
    int pileHideIndex = -1;   // 一覧から外す番号（灰からの再生：使ったばかりの1枚）
    float cameraZoom;

    int screenWidth, screenHeight;

    const std::vector<std::pair<int, int>>* outOfRangeCells = nullptr;
    const std::vector<std::pair<int, int>>* travelPath = nullptr;

    int selectedEnemy = -1;

    int discardSelectCount = 0;
    const std::vector<int>* discardSelected = nullptr;
    bool discardViewMode = false;
    bool burnSelect = false;        // 選ぶ画面が「燃やす」用か（案内の文と、光らせるカードが変わる）
    bool  aimArrow = false;          // カードから狙いへの矢印を出すか（BattleScene::AimArrowTarget）
    bool elementsReady = false;     // 月光：このターンに炎・氷・雷を全部使ったか
    float aimX = 0.0f, aimY = 0.0f;  // 矢印の先（画面）
    bool  touchTip = false;          // 指で選んだカードの説明を、カードの横に出すか（まだ盤面へ指を出していない間）
    bool  touch = false;             // 最後に使ったのが指か（指の時だけ出す物：カメラを戻すボタン）
};

struct UiEmber 
{
    float x, y, vx, vy, life, maxLife, size; 
};

class BattleUI
{
public:
    ~BattleUI();
    bool Init(const Gpu& gpu,
        int screenWidth, int screenHeight);

    void Draw(const BattleUIContext& ctx);

    void UpdateDrawCardEffects(float deltaTime);
    void StartDrawCardEffect(const std::string& cardId);
    void StartReshuffleEffect(int count);   // シャッフル：右下の捨て札から左下の山札へ、枚数分の光の帯（PileFx）
    void HoldNewestDraws(int n, float t, float step = 0.0f);   // 最後に引いた n 枚を待たせる（1枚目は t 秒、以降 step 秒ずつ遅らせる）
    void StartEffectDraws(const std::vector<std::string>& ids); // カードの効果で引いた分：使ったカードが出てから1枚ずつ引く
    void StartDiscardEffects();
    void StartOverflowDiscardEffect();
    void UpdateDiscardEffects(float deltaTime);
    void UpdateCardAnimations(float deltaTime, int handSize, int hoveredIndex,
        int selectedIndex, Point mousePos, bool selectedNeedsTarget,
        const std::vector<int>* discardSelected = nullptr, bool touch = false);   // touch＝指（カードを大きめに並べる）
    void OnCardRemoved(int index);
    void OnCardInserted(bool front, float delay, int handBefore = -1);   // 手札にカードが加わった：真ん中で見せてから手札へ（front＝左端／false＝右端。delay 秒は隠して待つ）。handBefore＝加わる前の手札の枚数（後ろに足す時）
    void PushDrawAnim();   // 引いたカードの動きを1枚ぶん足す（山札から）
    void StartHandCardPeek(int index, float delay);   // 保留カードを中央へ往復させて手札に戻す
    void UpdatePlayCardEffects(float deltaTime);

    void ClearCardAnimations() { m_cardAnims.clear(); }

    void StartPlayCardEffect(CardType type, int cardIndex);
    void StartPlayCardEffect(const CardData* data, int cardIndex);
    void StartPlayCardEffect(CardType type, float fromX, float fromY);
    void StartPlayCardEffect(const CardData* data, float startX, float startY, float delay = 0.0f, bool isBurn = false);

    TextRenderer* GetTextRenderer() { return m_textRenderer; }
    int GetPanelHoveredEnemy() const { return m_panelHoveredEnemy; }
    // 自分の状態（左下：エナジーのオーブ・HP・ブロック）の配置。描画と位置の参照で共有
    struct PlayerHudRects { URect panel, orb, hp, block, home; };   // home＝カメラを戻すボタン（指の時だけ出す）
    PlayerHudRects PlayerHud() const;

    // 敵の窓（右上）：行動予告の行数で高さが変わる。描画・クリック判定・カメラの回避は全部これを使う
    static void GetEnemyEntryRect(int i, const std::vector<Enemy*>& enemies, int screenWidth,
        float& x, float& y, float& w, float& h);
    static int  EnemyEntryAt(Point p, const std::vector<Enemy*>& enemies, int screenWidth);   // 無ければ-1
    // 「、」で区切って（breakAtComma）、maxCh文字で折り返した行の一覧
    static std::vector<std::wstring> WrapLines(const std::wstring& s, int maxCh, bool breakAtComma);

    int GetCardAtScreenPos(Point p) const;

    int GetCardAnimCount() const { return (int)m_cardAnims.size(); }

    bool IsCardLockedToCenter() const { return m_cardLockedToCenter; }   // 選択中のカードが中央に固定されているか

    bool GetCardRect(int i, float& x, float& y, float& w, float& h) const
    {
        if (i < 0 || i >= (int)m_cardAnims.size()) return false;
        CardVisual::GetRect(m_cardAnims[i].currentX, m_cardAnims[i].currentY,
            m_cardAnims[i].currentScale, x, y, w, h);
        return true;
    }

    void GetDiscardConfirmRect(float& x, float& y, float& w, float& h) const;
    void GetDiscardViewRect(float& x, float& y, float& w, float& h) const;
    bool IsOnDiscardConfirm(Point p) const;
    bool IsOnDiscardView(Point p) const;
    void StartDiscardEffectAt(int cardIndex, const CardData* data = nullptr, float delay = 0.0f, bool exhaust = false);
    void StartBurnDiscard(const CardData* data, float delay);
    void StartPlayCardEffectFromHand(const CardData* data, int cardIndex, float delay = 0.0f, bool isBurn = false);
    void StartBurnFromHand(const CardData* data, int cardIndex, int slot, int total);   // 燃やしたカード：真ん中の右（slot 番目）へ。total 枚が画面に収まるよう間を詰める
    static float BurnShowTime();   // 燃やしたカードが真ん中で燃え上がるまでの秒数（追撃の火の玉はここから）

    void StartAddedCardEffect(const CardData* data, const std::string& target, int idx, int count);
    void UpdateAddedCardEffects(float dt);
    void DrawAddedCardEffectsFull(const BattleUIContext& ctx);
    void DrawAddedCardsTop(const BattleUIContext& ctx);   // 敵アイコン等の上に最前面で

    void DrawUnitStatusSprites(float footX, float footY, float scale, bool isBoss,
        const HPBarInfo& bar, BuffManager& bm, Point mousePos, float timer);
    void DrawUnitStatusText(float footX, float footY, float scale, bool isBoss,
        const HPBarInfo& bar, BuffManager& bm);

    void DrawLoseBanner();   // 負けた時の GAME OVER（UI より上の演出の、さらに上）

    bool GetHitmarkRect(Enemy* enemy, Renderer3D* renderer3D, float& x, float& y, float& w, float& h) const;

    static constexpr float BURN_EFFECT_DUR = 0.75f;   // 過負荷は長め（ため time込み）

    // 山札・捨て札・廃棄の一覧（描画とクリック判定で共有）
    URect PileViewerRect() const;
    URect PileCardRect(int i, int count) const;   // i枚目の見た目どおりの矩形
    int   PileCardAt(Point p, int count) const;   // 無ければ-1
    static std::vector<std::string> PileForView(Deck* deck, bool showDraw, bool showDiscard, int hideIndex = -1);   // 表示順の一覧

private:
    SpriteRenderer* m_spriteRenderer = nullptr;
    TextRenderer* m_textRenderer = nullptr;
    TextureRef m_whiteTexture = nullptr;

    int m_screenWidth = 0;
    int m_screenHeight = 0;

    int m_panelHoveredEnemy = -1;

    std::vector<DrawCardEffect> m_drawCardEffects;
    std::vector<PlayCardEffect> m_playCardEffects;

    std::vector<float> m_pendingHolds;                   // 手札側の待機の予約（次の UpdateCardAnimations で最後の数枚に当てる。古い順）
    static constexpr float EFFECT_DRAW_DELAY = 0.40f;   // 効果のドロー：使ったカードが中央から離れてから引き始める（中央で止まるのは PLAY_EFFECT_DUR*0.72≒0.32秒）
    static constexpr float EFFECT_DRAW_STEP  = 0.12f;   // 1枚ごとの間隔

    static constexpr float CARD_HOVER_W = 110.0f;
    static constexpr float CARD_HOVER_H = 140.0f;
    static constexpr float DRAW_EFFECT_DURATION = 0.25f;

    void DrawHPBar(float x, float y, float w, float h, const HPBarInfo& info, float time);
    void DrawEnemyHPBar(Enemy* enemy, Renderer3D* renderer3D);
    void DrawEnemyInfoPanel(const BattleUIContext& ctx);
    // 詳細の窓の1行（描画と高さ計算で同じものを使う）
    struct DetailRow { std::wstring text; float size; Rgba color; float y; };
    std::vector<DetailRow> EnemyDetailRows(Enemy* e, float x, float topY, Point mp,
        float minH, float& height) const;
    void DrawPlayerHud(const BattleUIContext& ctx);
    void DrawTargetIndicators(const BattleUIContext& ctx);
    void DrawAimArrow(const BattleUIContext& ctx);   // カードから狙いへの矢印（BattleUITarget.cpp）
    // ---- 描く順番の部品（Draw から呼ぶ。// の後ろ＝置いてあるファイル） ----
    void DrawEnemyMoveArrows(const BattleUIContext& ctx);    // Target：敵の移動予定
    void DrawAttackTargets(const BattleUIContext& ctx, const CardData* data);   // Target
    void DrawDashPreview(const BattleUIContext& ctx, const CardData* data);     // Target
    void DrawPiercePreview(const BattleUIContext& ctx, const CardData* data);   // Target
    void DrawAttackArrows(const BattleUIContext& ctx, const CardData* data);    // Target
    void DrawSkillTargets(const BattleUIContext& ctx, const CardData* data);    // Target
    void DrawMoveTargets(const BattleUIContext& ctx, const CardData* data);     // Target
    void DrawUnitStatuses(const BattleUIContext& ctx);       // UnitStatus：頭の上
    void DrawPilesAndHud(const BattleUIContext& ctx);        // Hud：左下の自分の状態・山札類
    void DrawHandArea(const BattleUIContext& ctx);           // Hand：手札まわり
    void DrawPlayerBuffList(const BattleUIContext& ctx);     // Hud：バフの一覧
    void DrawTurnEndButton(const BattleUIContext& ctx);      // Hud：ターン終了ボタン
    void DrawTurnBanner();                                   // Hud：ターンのバナー
    void DrawBuffTooltip(const BattleUIContext& ctx);        // Tooltip
    void DrawIntentTooltip(const BattleUIContext& ctx);      // Tooltip
    void DrawCellTooltips(const BattleUIContext& ctx);       // Tooltip
    static inline std::string s_hoverKey;                    // ホバー中のボタン（山札・捨てる画面・ターン終了。音を1回だけ鳴らす）
    void DrawArrowIndicator(float sx, float sy, const DirectX::XMFLOAT4& color, float highlightTimer);
    void DrawPileViewer(const BattleUIContext& ctx);
    void DrawCardEffects();
    std::vector<CardAnimState> m_cardAnims;
    int m_prevHoverAnim = -1;   // 前のフレームにホバーしていた手札（揺らす合図）
    std::vector<DiscardCardEffect> m_discardCardEffects;
    void DrawPlayCardEffects();
    void DrawPlayerOffScreenIndicator(const BattleUIContext& ctx);
    void DrawWindow(float x, float y, float w, float h,
        const DirectX::XMFLOAT4& tint = DirectX::XMFLOAT4(1, 1, 1, 1));
    void DrawCardKeywords(const BattleUIContext& ctx, int idx);


    BuffType m_hoveredBuffType = BuffType::AttackUp;
    int m_hoveredBuffValue = 0;
    std::wstring m_hoveredBuffNote;   // 期限つきの分の残りターン（説明の下に出す）
    int   m_crystalShown = 0;          // 前に見せた結晶の数（変わった時にふくらませる）
    bool  m_crystalUp = true;          // 増えた（true）／減った（false）
    float m_crystalChangeAt = -100.0f; // 変わった時の highlightTimer
    float m_hoveredBuffX = 0;
    float m_hoveredBuffY = 0;
    bool m_hasHoveredBuff = false;
    bool m_overUnitStatus = false;   // マウスがHPバー・バフの上にある
    static constexpr unsigned long long CELL_TIP_DELAY_MS = 500;   // マスの説明が出るまでの時間
    std::pair<int, int> m_tipCell{ -1, -1 };                       // カーソルが止まっているマス
    unsigned long long m_tipSince = 0;                             // そのマスに乗った時刻
    bool m_cardLockedToCenter = false;

    bool GetEnemyScreenPos(Enemy* enemy, Renderer3D* renderer3D, float& outX, float& outY) const;
    bool GetEnemyFootPos(Enemy* enemy, Renderer3D* renderer3D, float& outX, float& outY) const;
    bool GetStatusFoot(Enemy* enemy, const BattleUIContext& ctx, float& outX, float& outY) const;   // 敵UIの基準位置
    URect UnitStatusRect(float footX, float footY, float scale, bool isBoss, BuffManager& bm) const;

    static void GridToWorld(GridMap* gridMap, int col, int row, float& outX, float& outZ);
    void GetPlayEffectTransform(const PlayCardEffect& e, float& x, float& y, float& scale, float& rot);
    void DrawPlayCardEffectsFull(const BattleUIContext& ctx);
    void DrawDiscardEffectsFull(const BattleUIContext& ctx);
    // 廃棄：カードを1枚の絵にまとめてから、文字ごと焼けるように溶かす（スプライトを描いている途中で呼ぶ）
    void DrawCardBurning(const BattleUIContext& ctx, const CardData* data, CardType type,
        float baseX, float baseY, float scale, float rot, float progress);
    void SpawnExhaustEmbers(float cx, float cy, float w, float h);
    void UpdateExhaustEmbers(float dt);
    void DrawExhaustEmbers();
    void DrawDissolveCard(float baseX, float baseY, float scale,
        const CardData* data, CardType type, float progress);

    struct AddedCardEffect {
        const CardData* data = nullptr;
        CardType cardType = CardType::Status;
        float sx, sy, tx, ty;
        float timer = 0.0f;
        bool done = false;
    };
    std::vector<AddedCardEffect> m_addedCardEffects;

    static constexpr float ADD_HOLD = 0.55f;   // カードを見せる時間
    static constexpr float ADD_FLY = 0.45f;   // パイルへ飛ぶ時間

    static constexpr float PLAY_EFFECT_DUR = 0.45f;
    static constexpr float DISCARD_EFFECT_DUR = 0.55f;
    static constexpr float DISCARD_ARC = 70.0f;   // 捨てたカードが捨て札へ飛ぶ弧の高さ
    static constexpr float EXHAUST_FADE_DUR = 0.3f;   // 廃棄フェード時間（大=遅い）
    static constexpr float EXHAUST_BURN_DUR = 0.55f;  // 廃棄：カードが焼けて溶けきるまでの秒数

    bool WorldToScreen(float wx, float wy, float wz, Renderer3D* renderer3D,
        float& outX, float& outY) const;
    void DrawFloatingTexts(const BattleUIContext& ctx);
    void DrawBuffPopups(const BattleUIContext& ctx);   // バフ・デバフが付いた時の、頭の上のアイコン

    // 敵インテントアイコンのホバー説明
    bool m_intentHover = false;
    std::wstring m_intentTitle, m_intentBody;
    float m_intentX = 0.0f, m_intentY = 0.0f;

    std::vector<UiEmber> m_exhaustEmbers;
    CardBurn m_cardBurn;   // 廃棄のカードを1枚の絵にまとめる別の絵

};