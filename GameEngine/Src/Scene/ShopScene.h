#pragma once
#include "Scene.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "TextureManager.h"
#include "CardDataBase.h"
#include "CardVisual.h"
#include "ScrollList.h"
#include "PlayerDataManager.h"
#include "input.h"
#include "Scenetype.h"
#include "URect.h"
#include <vector>
#include <string>
#include <functional>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）

enum class ShopKind
{
    Card,
    Core,
    Material,
    Relic
};

class ShopScene : public Scene
{
public:
    ShopScene();
    ~ShopScene();
    bool Init(ID3D11Device* device, ID3D11DeviceContext* context,
        int screenWidth, int screenHeight, HWND hWnd, IDXGISwapChain* swapChain) override;
    void Update(float deltaTime) override;
    void Draw() override;
    void HandleInput() override;

    std::function<void()> onProceed;   // 「先に進む」

private:
    struct ShopItem { std::string id; int price; bool bought; ShopKind kind; bool sale = false; };   // sale＝特価
    void GenerateStock();
    void GetSlotBase(int i, float& cardX, float& baseY) const;
    int  PriceFor(const CardData* data) const;
    int  PriceOf(const ShopItem& it) const;   // 今の値段（常連の割符：最初に買う物は割引）
    bool m_firstBuy = true;                   // このショップで、まだ何も買っていない

    // 値札（カードの下端からぶら下げる）。描画と文字で同じ矩形を使う
    URect PriceTagRect(float cardX, float drawY) const
    {
        float x, y, w, h; CardVisual::GetRect(cardX, drawY, SHOP_SCALE, x, y, w, h);
        const float tw = 92.0f, th = 30.0f;
        return { x + (w - tw) / 2.0f, y + h - 8.0f, tw, th };   // 下端に少し重ねて「付いている」感じに
    }
    // セールの札（カードの右上の角に、少し傾けて重ねる）。描画と文字で同じ矩形を使う
    URect SaleTagRect(float cardX, float drawY) const
    {
        float x, y, w, h; CardVisual::GetRect(cardX, drawY, SHOP_SCALE, x, y, w, h);
        const float tw = 72.0f, th = 30.0f;
        return { x + w - tw + 14.0f, y - 10.0f, tw, th };
    }
    static constexpr float SALE_TILT = 0.2f;   // 札の傾き（ラジアン、約11度）

    SpriteRenderer* m_spriteRenderer = nullptr;
    TextRenderer* m_textRenderer = nullptr;
    Input m_input;
    TextureRef m_whiteTexture = nullptr;

    int m_screenWidth = 0, m_screenHeight = 0;
    HWND m_hWnd = nullptr;

    std::vector<ShopItem> m_items;
    int  m_hoveredIndex = -1;
    float m_time = 0.0f;
    bool m_readyForInput = false;

    static constexpr int   CARD_COUNT = 3;
    static constexpr int   CORE_COUNT = 1;
    static constexpr int   MAT_COUNT = 2;
    static constexpr int   STOCK_COUNT = CARD_COUNT + CORE_COUNT + MAT_COUNT;
    static constexpr int   CORE_PRICE = 120;
    static constexpr int   MAT_PRICE = 40;

    static constexpr float SHOP_SCALE = 1.4f;

    static constexpr int RELIC_PRICE = 160;

    static constexpr int RELIC_STOCK = 3;

    static constexpr int REMOVE_BASE = 75;
    static constexpr int REMOVE_STEP = 25;   // 1回ごとの値上げ

    bool m_removeMode = false;
    ScrollList m_removeScroll;   // 削除の一覧（デッキが多い時にスクロール）
    bool m_removedThisShop = false;          // このショップで削除済みか
    void DrawDeckRemoval();
    void GetDeckSlot(int i, float& x, float& y) const;
    int  DeckCardAt(POINT p) const;
    int RemovePrice() const;

    bool m_sellMode = false;
    void DrawSellMode();
    std::vector<std::string> OwnedItemIds() const;
    void GetSellSlot(int i, float& x, float& y) const;
    int  SellItemAt(POINT p) const;

    int m_prevHovered = -1;

    bool  m_removing = false;                          // 削除の演出中（終わったら一覧を閉じる）
    float m_removeMsgTimer = 0.0f;                     // 「削除できない」の表示時間
    static constexpr float REMOVE_MSG_DUR = 1.6f;
};