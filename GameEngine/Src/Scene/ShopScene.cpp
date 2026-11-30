#include "ShopScene.h"
#include "CardConfirm.h"
#include "CardTooltip.h"
#include "ItemTooltip.h"
#include "MaterialDataBase.h"
#include "RelicManager.h"
#include "RelicManager.h"
#include "GameUtils.h"
#include "UiWindow.h"
#include "Audio.h"
#include "Se.h"
#include "CardGainFx.h"
#include "IconGainFx.h"
#include "RemoveFx.h"
#include "Telemetry.h"
#include "URect.h"
#include "HoverLift.h"

#include <cstdlib>
#include <algorithm>

ShopScene::ShopScene() {}
ShopScene::~ShopScene() { delete m_spriteRenderer; delete m_textRenderer; }

static int SellPriceOf(const std::string& id)
{
    int price = 0;
    if (auto b = MaterialDataBase::GetBase(id)) price = b->sellPrice;
    else if (auto m = MaterialDataBase::GetMaterial(id)) price = m->sellPrice;
    return price * (100 + RelicManager::SumValue("sellBonus")) / 100;   // 目利きの片眼鏡
}

static std::string s_hoverKey;

bool ShopScene::Init(ID3D11Device* device, ID3D11DeviceContext* context,
    int screenWidth, int screenHeight, HWND hWnd, IDXGISwapChain* swapChain)
{
    m_screenWidth = screenWidth; m_screenHeight = screenHeight; m_hWnd = hWnd;
    m_spriteRenderer = new SpriteRenderer();
    if (!m_spriteRenderer->Init(device, context, screenWidth, screenHeight)) return false;
    m_textRenderer = new TextRenderer();
    if (!m_textRenderer->Init(device, context, swapChain)) return false;
    m_whiteTexture = TextureManager::Get("white");
    m_input.SetWindowHandle(hWnd);
    GenerateStock();
    return true;
}

int ShopScene::PriceFor(const CardData* data) const
{
    if (!data) return 55;
    if (data->rarity == CardRarity::Rare)     return 165;
    if (data->rarity == CardRarity::Uncommon) return 83;
    return 55;
}

static int RelicPriceFor(const std::string& id)   // レリックの値段はレア度で
{
    const RelicDef* r = RelicManager::Get(id);
    const std::string ra = r ? r->rarity : "common";
    if (ra == "rare") return 250;
    if (ra == "shop") return 200;
    if (ra == "uncommon") return 180;
    return 140;
}

int ShopScene::PriceOf(const ShopItem& it) const
{
    int off = m_firstBuy ? RelicManager::SumValue("firstBuyHalf") : 0;   // 常連の割符
    return off > 0 ? it.price * (100 - (std::min)(off, 90)) / 100 : it.price;
}

void ShopScene::GenerateStock()
{
    m_readyForInput = false;
    m_items.clear();

    auto pickShuffled = [](std::vector<std::string> ids, int n, auto pushFn) {
        for (int i = (int)ids.size() - 1; i > 0; i--) std::swap(ids[i], ids[rand() % (i + 1)]);
        for (int i = 0; i < n && i < (int)ids.size(); i++) pushFn(ids[i]);
        };
    int layer = PlayerDataManager::GetData().layer;
    auto inLayer = [&](int L) { return L == 0 || L == layer; };   // 0=全層

    // カード（デッキのタグに寄せて抽選）。GetSlotBaseは「先頭cardN個=カード段」前提なので必ず最初に積む
    auto cardIds = CardDataBase::PickRewardCards(CARD_COUNT, false, PlayerDataManager::GetData().deck);
    for (const auto& id : cardIds)
    {
        const CardData* d = CardDataBase::Get(id);
        if (d) m_items.push_back({ id, PriceFor(d), false, ShopKind::Card });
    }

    std::vector<std::string> coreIds;

    for (auto& kv : MaterialDataBase::AllBases())
        if (kv.second.buyPrice > 0 && inLayer(kv.second.layer)) coreIds.push_back(kv.first);
    pickShuffled(coreIds, CORE_COUNT, [&](const std::string& id) {
        m_items.push_back({ id, MaterialDataBase::GetBase(id)->buyPrice, false, ShopKind::Core });
        });

    std::vector<std::string> matIds;
    for (auto& kv : MaterialDataBase::AllMaterials())
        if (kv.second.buyPrice > 0 && inLayer(kv.second.layer)) matIds.push_back(kv.first);   // 価格0/層外は店に出さない
    pickShuffled(matIds, MAT_COUNT, [&](const std::string& id) {
        m_items.push_back({ id, MaterialDataBase::GetMaterial(id)->buyPrice, false, ShopKind::Material });
        });

    // レリック
    auto relicPool = RelicManager::ShopPool();
    pickShuffled(relicPool, RELIC_STOCK, [&](const std::string& id) {
        m_items.push_back({ id, RelicPriceFor(id), false, ShopKind::Relic });
        });

    for (auto& it : m_items) it.price = it.price * (90 + rand() % 21) / 100;   // ±10%でばらけさせる
    std::vector<int> cards;                                                    // カード1枚だけ特価（60%オフ）
    for (int i = 0; i < (int)m_items.size(); i++) if (m_items[i].kind == ShopKind::Card) cards.push_back(i);
    if (!cards.empty()) { auto& it = m_items[cards[rand() % cards.size()]]; it.price = it.price * 40 / 100; it.sale = true; }

    int disc = RelicManager::SumValue("shopDiscount");
    if (disc != 0)
        for (auto& it : m_items)
            it.price = it.price * (100 - disc) / 100;
}

void ShopScene::Update(float deltaTime)
{
    m_time += deltaTime;
    if (m_removeMsgTimer > 0.0f) m_removeMsgTimer -= deltaTime;
    m_input.Update();
    if (m_removeMode)   // 削除の一覧：ホイールでスクロール（下の案内文の上まで見せる）
    {
        const float ch = CardVisual::CARD_H * 0.9f;
        int rows = ((int)PlayerDataManager::GetData().deck.size() + 7) / 8;
        m_removeScroll.top = 130.0f;
        m_removeScroll.bottom = m_screenHeight - 110.0f;
        m_removeScroll.contentH = rows * (ch + 16.0f) + ScrollList::FADE;
        m_removeScroll.Wheel(m_input.GetMouseWheelDelta());
        m_removeScroll.Update(deltaTime);
    }

    if (m_removing && !RemoveFx::Active()) { m_removing = false; m_removeMode = false; }   // 切れ終わったら一覧を閉じる
}

void ShopScene::GetSlotBase(int i, float& cardX, float& baseY) const
{
    const float cw = CardVisual::CARD_W * SHOP_SCALE;
    const float ch = CardVisual::CARD_H * SHOP_SCALE;

    int cardN = 0;
    for (auto& it : m_items) if (it.kind == ShopKind::Card) cardN++;
    int itemN = (int)m_items.size() - cardN;

    int row, col, rowCount;
    if (i < cardN) { row = 0; col = i;          rowCount = cardN; }   // 1行目：カード
    else { row = 1; col = i - cardN;  rowCount = itemN; }   // 2行目：アイテム

    float row0Y = 140.0f;
    baseY = (row == 0) ? row0Y : row0Y + ch + 46.0f;

    float totalW = rowCount * cw + (rowCount - 1) * 30.0f;
    float startX = (m_screenWidth - totalW) / 2.0f;
    cardX = startX + col * (cw + 30.0f);
}

void ShopScene::Draw()
{
    m_spriteRenderer->Begin();
    m_spriteRenderer->DrawSprite(TextureManager::Get("shop_rug"), 0, 0, (float)m_screenWidth, (float)m_screenHeight, 0.0f, XMFLOAT4(1, 1, 1, 1));

    for (int i = 0; i < (int)m_items.size(); i++)
    {
        float cardX, by; GetSlotBase(i, cardX, by);
        float drawY = (i == m_hoveredIndex) ? by - 20.0f : by;

        if (m_items[i].kind == ShopKind::Card)
        {
            const CardData* d = CardDataBase::Get(m_items[i].id);
            if (!d) continue;
            XMFLOAT4 col = m_items[i].bought
                ? XMFLOAT4(0.15f, 0.15f, 0.15f, 1.0f)
                : CardVisual::GetCardColor(d->type, false);
            CardVisual::DrawBase(m_spriteRenderer, m_whiteTexture, cardX, drawY, SHOP_SCALE, 0.0f, col, d, m_time);
        }
        else
        {
            float x, y, w, h; CardVisual::GetRect(cardX, drawY, SHOP_SCALE, x, y, w, h);
            XMFLOAT4 col = m_items[i].bought ? XMFLOAT4(0.15f, 0.15f, 0.15f, 1.0f)
                : (m_items[i].kind == ShopKind::Core) ? XMFLOAT4(0.42f, 0.32f, 0.22f, 1.0f)
                : (m_items[i].kind == ShopKind::Relic) ? XMFLOAT4(0.40f, 0.30f, 0.55f, 1.0f)
                : XMFLOAT4(0.20f, 0.35f, 0.35f, 1.0f);
            UiWindow::Button(m_spriteRenderer, m_whiteTexture, x, y, w, h, col);   // 9スライス枠＋種類色の下地
            // 左上にアイコン（コア=金の宝石／素材=青い結晶／レリック=個別アイコンをレア度の色で）
            ID3D11ShaderResourceView* icon = nullptr;
            XMFLOAT4 iconCol(1, 1, 1, 1);
            if (m_items[i].kind == ShopKind::Core) icon = TextureManager::Get("mat_core");
            else if (m_items[i].kind == ShopKind::Material) icon = TextureManager::Get("mat_material");
            else if (const RelicDef* rd = RelicManager::Get(m_items[i].id))
            {
                icon = TextureManager::Get(rd->icon);
                iconCol = RelicManager::RarityColor(rd->rarity);
            }
            if (icon)
            {
                if (m_items[i].bought) iconCol = XMFLOAT4(0.35f, 0.35f, 0.35f, 1.0f);
                m_spriteRenderer->DrawSprite(icon, x + 13.5f, y + 13.5f, 30.0f, 30.0f, 0.0f, XMFLOAT4(0, 0, 0, 0.6f));   // 影
                m_spriteRenderer->DrawSprite(icon, x + 12.0f, y + 12.0f, 30.0f, 30.0f, 0.0f, iconCol);
            }
        }
        // 値札（暗い木の色の小窓＋コイン）
        URect tag = PriceTagRect(cardX, drawY);
        UiWindow::Button(m_spriteRenderer, m_whiteTexture, tag.x, tag.y, tag.w, tag.h,
            m_items[i].bought ? XMFLOAT4(0.25f, 0.12f, 0.12f, 1.0f) : XMFLOAT4(0.16f, 0.12f, 0.08f, 1.0f));
        if (!m_items[i].bought)
            if (auto coin = TextureManager::Get("icon_gold"))
                m_spriteRenderer->DrawSprite(coin, tag.x + 10.0f, tag.y + 6.0f, 18.0f, 18.0f, 0.0f, XMFLOAT4(1.0f, 0.85f, 0.3f, 1.0f));
        // セールの札（影→濃い縁→赤い札を、同じ角度で重ねる）
        if (!m_items[i].bought && m_items[i].sale)
        {
            URect st = SaleTagRect(cardX, drawY);
            m_spriteRenderer->DrawSprite(m_whiteTexture, st.x + 3.0f, st.y + 4.0f, st.w, st.h, SALE_TILT, XMFLOAT4(0, 0, 0, 0.45f));
            m_spriteRenderer->DrawSprite(m_whiteTexture, st.x - 2.0f, st.y - 2.0f, st.w + 4.0f, st.h + 4.0f, SALE_TILT, XMFLOAT4(0.35f, 0.04f, 0.04f, 1.0f));
            m_spriteRenderer->DrawSprite(m_whiteTexture, st.x, st.y, st.w, st.h, SALE_TILT, XMFLOAT4(0.88f, 0.16f, 0.14f, 1.0f));
        }
    }
    POINT mp = m_input.GetMousePos();

    // カード削除
    float rmX = 40.0f, rmY = m_screenHeight - 70.0f, rmW = 220.0f, rmH = 44.0f;
    bool rmHov = !m_removedThisShop && UiHover(rmX, rmY, rmW, rmH, mp, "rm", s_hoverKey);
    float rmYY = rmHov ? rmY - 6.0f : rmY;
    UiWindow::Button(m_spriteRenderer, m_whiteTexture, rmX, rmYY, rmW, rmH,
        m_removedThisShop ? XMFLOAT4(0.25f, 0.25f, 0.25f, 0.95f) : XMFLOAT4(0.5f, 0.25f, 0.25f, 0.95f));

    // 売却
    float slX = 280.0f, slY = m_screenHeight - 70.0f, slW = 160.0f, slH = 44.0f;
    bool slHov = UiHover(slX, slY, slW, slH, mp, "sell", s_hoverKey);
    float slYY = slHov ? slY - 6.0f : slY;
    UiWindow::Button(m_spriteRenderer, m_whiteTexture, slX, slYY, slW, slH, XMFLOAT4(0.25f, 0.42f, 0.25f, 0.95f));

    // Leave
    float leaveW = 160.0f, leaveH = 44.0f;
    float leaveX = (m_screenWidth - leaveW) / 2.0f, leaveY = m_screenHeight - 90.0f;
    bool lvHov = UiHover(leaveX, leaveY, leaveW, leaveH, mp, "leave", s_hoverKey);
    float lvYY = lvHov ? leaveY - 6.0f : leaveY;
    UiWindow::Button(m_spriteRenderer, m_whiteTexture, leaveX, lvYY, leaveW, leaveH, XMFLOAT4(0.3f, 0.3f, 0.35f, 0.95f));

    // ラベルの背景バナー（見出しの文字もこの四角の真ん中に置く）
    const float fw = (CardVisual::CARD_H * SHOP_SCALE - CardVisual::CARD_H) / 2.0f;   // 拡大で上にはみ出す分
    int cardN = 0; for (auto& it : m_items) if (it.kind == ShopKind::Card) cardN++;
    const bool hasCards = cardN > 0, hasItems = cardN < (int)m_items.size();
    const URect shopRect{ m_screenWidth / 2.0f - 100.0f, 48.0f, 200.0f, 46.0f };
    auto labelRect = [&](int slot)   // その段の先頭カードの、少し上
    {
        float sx, by; GetSlotBase(slot, sx, by);
        return URect{ m_screenWidth / 2.0f - 75.0f, by - fw - 30.0f, 150.0f, 34.0f };
    };
    {
        auto banner = TextureManager::Get("ui_banner");
        auto drawBanner = [&](const URect& r)
        {
            m_spriteRenderer->DrawSprite(banner, r.x, r.y, r.w, r.h, 0.0f, XMFLOAT4(1, 1, 1, 1));
        };
        drawBanner(shopRect);
        if (hasCards) drawBanner(labelRect(0));       // CARDS
        if (hasItems) drawBanner(labelRect(cardN));   // ITEMS
    }
    m_spriteRenderer->End();

    m_textRenderer->Begin();
    // 見出し（どれもバナーと同じ四角の真ん中）
    m_textRenderer->DrawOutlinedTextInRect(L"SHOP", shopRect.x, shopRect.y, shopRect.w, shopRect.h, 26.0f,
        D2D1::ColorF(1.0f, 0.95f, 0.8f), D2D1::ColorF(0.2f, 0.08f, 0.04f), 2.5f);
    if (hasCards)
    {
        URect r = labelRect(0);
        m_textRenderer->DrawOutlinedTextInRect(L"CARDS", r.x, r.y, r.w, r.h, 16.0f,
            D2D1::ColorF(0.8f, 0.85f, 1.0f), D2D1::ColorF(0.1f, 0.1f, 0.2f), 2.0f);
    }
    if (hasItems)
    {
        URect r = labelRect(cardN);
        m_textRenderer->DrawOutlinedTextInRect(L"ITEMS", r.x, r.y, r.w, r.h, 16.0f,
            D2D1::ColorF(1.0f, 0.85f, 0.6f), D2D1::ColorF(0.25f, 0.12f, 0.05f), 2.0f);
    }

    for (int i = 0; i < (int)m_items.size(); i++)
    {
        float cardX, by; GetSlotBase(i, cardX, by);
        float drawY = (i == m_hoveredIndex) ? by - 20.0f : by;
        float x, y, w, h; CardVisual::GetRect(cardX, drawY, SHOP_SCALE, x, y, w, h);

        if (m_items[i].kind == ShopKind::Card)
        {
            const CardData* d = CardDataBase::Get(m_items[i].id);
            if (!d) continue;
            CardVisual::DrawTexts(m_textRenderer, d, nullptr, cardX, drawY, SHOP_SCALE, 0.0f, 1.0f);
        }
        else
        {
            std::wstring nm, desc; const wchar_t* tag; D2D1_COLOR_F tagCol;
            if (m_items[i].kind == ShopKind::Core)
            {
                const BaseDef* b = MaterialDataBase::GetBase(m_items[i].id);
                if (b) { nm = ToWString(b->name); desc = ToWString(b->desc); }
                tag = L"CORE"; tagCol = D2D1::ColorF(1.0f, 0.85f, 0.5f);
            }
            else if (m_items[i].kind == ShopKind::Material)
            {
                const MaterialDef* mm = MaterialDataBase::GetMaterial(m_items[i].id);
                if (mm) { nm = ToWString(mm->name); desc = ToWString(mm->desc); }
                tag = L"MATERIAL"; tagCol = D2D1::ColorF(0.6f, 0.9f, 0.9f);
            }
            else   // Relic
            {
                const RelicDef* r = RelicManager::Get(m_items[i].id);
                if (r) { nm = ToWString(r->name); desc = ToWString(r->desc); }
                tag = L"RELIC"; tagCol = D2D1::ColorF(0.85f, 0.7f, 1.0f);
            }
            m_textRenderer->DrawText(nm.c_str(), x + 46, y + 17, 15.0f, D2D1::ColorF(D2D1::ColorF::White));   // アイコンの右
            m_textRenderer->DrawText(tag, x + 12, y + 44, 12.0f, tagCol);
            m_textRenderer->DrawText(CardVisual::WrapText(desc, 9).c_str(), x + 12, y + 62, 12.0f, D2D1::ColorF(D2D1::ColorF::LightGray));
        }

        // 値札の文字（金額はコインの右。所持金が足りない時は赤）
        URect tag = PriceTagRect(cardX, drawY);
        if (!m_items[i].bought && m_items[i].sale)   // 特価：右上の札に割引率（札と同じ角度で傾ける）
        {
            URect st = SaleTagRect(cardX, drawY);
            const wchar_t* off = L"-60%";
            D2D1_SIZE_F os = m_textRenderer->Measure(off, 17.0f);
            float cx = st.x + st.w / 2.0f, cy = st.y + st.h / 2.0f;
            m_textRenderer->DrawOutlinedText(off, cx - os.width / 2.0f, cy - os.height / 2.0f, 17.0f,
                D2D1::ColorF(1, 1, 1), D2D1::ColorF(0.3f, 0.02f, 0.02f), 2.0f, SALE_TILT, cx, cy);
        }
        if (m_items[i].bought)
            m_textRenderer->DrawTextCentered(L"SOLD", tag.x + tag.w / 2.0f, tag.y, tag.w, 18.0f,
                D2D1::ColorF(1.0f, 0.4f, 0.4f), tag.h);
        else
        {
            wchar_t priceText[32]; swprintf_s(priceText, L"%d", PriceOf(m_items[i]));
            bool canBuy = PlayerDataManager::GetData().gold >= PriceOf(m_items[i]);
            float left = tag.x + 30.0f;   // コインの右側
            m_textRenderer->DrawTextCentered(priceText, left + (tag.x + tag.w - left) / 2.0f, tag.y,
                tag.x + tag.w - left, 18.0f,
                !canBuy ? D2D1::ColorF(1.0f, 0.35f, 0.3f)                                  // 足りない：赤
                : m_items[i].sale || PriceOf(m_items[i]) < m_items[i].price ? D2D1::ColorF(0.45f, 1.0f, 0.5f)                          // 特価：緑（お得）
                : D2D1::ColorF(1.0f, 0.9f, 0.3f), tag.h);
        }
    }

    if (m_removedThisShop)
        m_textRenderer->DrawTextInRect(L"削除済み", rmX, rmYY, rmW, rmH, 20.0f, D2D1::ColorF(0.6f, 0.6f, 0.6f));
    else
    {
        wchar_t rmT[48]; swprintf_s(rmT, L"カード削除 %dG", RemovePrice());
        m_textRenderer->DrawTextInRect(rmT, rmX, rmYY, rmW, rmH, 20.0f, D2D1::ColorF(1, 1, 1));
    }
    m_textRenderer->DrawTextInRect(L"売却", slX, slYY, slW, slH, 20.0f, D2D1::ColorF(1, 1, 1));
    m_textRenderer->DrawTextInRect(L"Leave", leaveX, lvYY, leaveW, leaveH, 20.0f, D2D1::ColorF(1, 1, 1));
    m_textRenderer->End();

    // カード削除/売却ボタンの説明
    if (!m_removeMode && !m_sellMode)
    {
        const wchar_t* bt = nullptr; const wchar_t* bd = nullptr; float tbx = 0.0f, tby = 0.0f;
        if (rmHov) { bt = L"カード削除"; bd = L"デッキからカードを1枚除去する（使うほど高くなる）"; tbx = rmX; tby = rmY; }
        else if (slHov) { bt = L"売却";       bd = L"手持ちのコア/素材を売ってゴールドにする"; tbx = slX; tby = slY; }
        if (bt)
        {
            float tw = 320.0f, th = 56.0f, tx = tbx, ty = tby - th - 8.0f;
            if (tx + tw > m_screenWidth - 6.0f) tx = m_screenWidth - 6.0f - tw;
            m_spriteRenderer->Begin();
            UiWindow::Draw(m_spriteRenderer, m_whiteTexture, tx, ty, tw, th);
            m_spriteRenderer->End();
            m_textRenderer->Begin();
            m_textRenderer->DrawText(bt, tx + 12.0f, ty + 8.0f, 16.0f, D2D1::ColorF(1.0f, 0.9f, 0.6f));
            m_textRenderer->DrawText(bd, tx + 12.0f, ty + 30.0f, 12.0f, D2D1::ColorF(0.9f, 0.9f, 0.9f));
            m_textRenderer->End();
        }
    }

    if (!m_removeMode && !m_sellMode && m_hoveredIndex >= 0 && m_hoveredIndex < (int)m_items.size())
    {
        float cardX, by; GetSlotBase(m_hoveredIndex, cardX, by);
        float rx, ry, rw, rh; CardVisual::GetRect(cardX, by - 20.0f, SHOP_SCALE, rx, ry, rw, rh);
        if (m_items[m_hoveredIndex].kind == ShopKind::Card)
        {
            const CardData* d = CardDataBase::Get(m_items[m_hoveredIndex].id);
            CardTooltip::Draw(m_spriteRenderer, m_textRenderer, m_whiteTexture, d,
                rx + rw / 2.0f, ry, rw, rh, m_screenWidth, m_screenHeight);
        }
        else   // コア/素材/レリック
        {
            ItemTooltip::Draw(m_spriteRenderer, m_textRenderer, m_whiteTexture,
                m_items[m_hoveredIndex].id, rx + rw + 10.0f, ry, m_screenWidth, m_screenHeight);
        }
    }

    if (m_removeMode) DrawDeckRemoval();
    if (m_sellMode) DrawSellMode();
}

void ShopScene::HandleInput()
{
    if (!m_readyForInput) { if (!m_input.GetMouseButtonPress(0)) m_readyForInput = true; return; }

    POINT mousePos = m_input.GetMousePos();

    // 削除モード中
    if (m_removeMode)
    {
        if (!m_removing && m_input.GetMouseButtonTrigger(0))   // 演出中はクリック無効
        {
            int idx = DeckCardAt(mousePos);
            if (idx >= 0 && !CardDataBase::CanRemove(PlayerDataManager::GetData().deck[idx]))
            {
                m_removeMsgTimer = REMOVE_MSG_DUR;     // 削除不可のカード：閉じずに理由を出す
            }
            else if (idx >= 0 && PlayerDataManager::GetData().gold >= RemovePrice())
            {
                Audio::PlaySE("Assets/Sound/se/click.mp3");
                CardConfirm::Open(ConfirmKind::Remove, PlayerDataManager::GetData().deck[idx], [this, idx]() {
                    // 支払いと削除は、ここで済ませる（演出は見せるだけ。演出中に閉じてもずれない）
                    const std::string id = PlayerDataManager::GetData().deck[idx];
                    float bx, by; GetDeckSlot(idx, bx, by);
                    if (!PlayerDataManager::SpendGold(RemovePrice())) return;
                    PlayerDataManager::RemoveCard(idx);
                    PlayerDataManager::GetData().removeCount++;
                    PlayerDataManager::Save();
                    m_removedThisShop = true;
                    m_removing = true;
                    RemoveFx::Start(id, bx + CardVisual::CARD_W / 2.0f, by + CardVisual::CARD_H / 2.0f, 0.9f);
                    });
            }
            else
            {
                m_removeMode = false;   // カード以外/金欠クリックで閉じる
            }
        }
        return;
    }
    // カード削除ボタン
    {
        float rmX = 40.0f, rmY = m_screenHeight - 70.0f, rmW = 220.0f, rmH = 44.0f;
        if (!m_removedThisShop && m_input.GetMouseButtonTrigger(0)
            && mousePos.x >= rmX && mousePos.x <= rmX + rmW && mousePos.y >= rmY && mousePos.y <= rmY + rmH)
        {
            if (PlayerDataManager::GetData().gold >= RemovePrice())
            {
                m_removeMode = true;
                m_removeScroll.Reset();
                Audio::PlaySE("Assets/Sound/se/click.mp3");
                return;
            }
        }
    }
    // 売却モード
    if (m_sellMode)
    {
        if (m_input.GetMouseButtonTrigger(0))
        {
            Audio::PlaySE("Assets/Sound/se/click.mp3");

            int idx = SellItemAt(mousePos);
            if (idx >= 0)
            {
                const std::string id = OwnedItemIds()[idx];
                const int price = SellPriceOf(id);
                float sx, sy; GetSellSlot(idx, sx, sy);
                IconGainFx::Start("icon_gold", XMFLOAT4(1.0f, 0.9f, 0.3f, 1.0f), sx + 80.0f, sy + 20.0f, 22.0f, IconGainFx::To::Gold,
                    price >= 40 ? 6 : price >= 15 ? 4 : 3, price);   // コインが帯のゴールドへ飛ぶ
                PlayerDataManager::AddGold(price);
                PlayerDataManager::AddMaterial(id, -1);
                PlayerDataManager::Save();
            }
            else m_sellMode = false;   // 余白で戻る
        }
        return;
    }
    // 売却ボタン
    {
        float slX = 280.0f, slY = m_screenHeight - 70.0f, slW = 160.0f, slH = 44.0f;
        if (m_input.GetMouseButtonTrigger(0)
            && mousePos.x >= slX && mousePos.x <= slX + slW && mousePos.y >= slY && mousePos.y <= slY + slH)
        {
            Audio::PlaySE("Assets/Sound/se/click.mp3");
            m_sellMode = true; return;
        }
    }

    m_hoveredIndex = -1;
    for (int i = 0; i < (int)m_items.size(); i++)
    {
        float cardX, by; GetSlotBase(i, cardX, by);
        float x, y, w, h; CardVisual::GetRect(cardX, by, SHOP_SCALE, x, y, w, h);
        if (mousePos.x >= x && mousePos.x <= x + w && mousePos.y >= y && mousePos.y <= y + h)
        {
            m_hoveredIndex = i; break;
        }
    }

    if (m_hoveredIndex != m_prevHovered)
    {
        if (m_hoveredIndex >= 0) Audio::PlaySE("Assets/Sound/se/hover.mp3");
        m_prevHovered = m_hoveredIndex;
    }

    if (m_hoveredIndex >= 0 && m_input.GetMouseButtonTrigger(0))
    {
        Audio::PlaySE("Assets/Sound/se/click.mp3");

        ShopItem& it = m_items[m_hoveredIndex];
        const int price = PriceOf(it);
        if (!it.bought && PlayerDataManager::SpendGold(price))
        {
            Telemetry::Instance().Log("shop_buy", {
                {"id", it.id},
                {"kind", it.kind == ShopKind::Card ? "card" : (it.kind == ShopKind::Relic ? "relic" : "other")},
                {"price", price},
                });
            Se::Play(Se::Coin);
            if (it.kind == ShopKind::Card)
            {
                PlayerDataManager::AddCard(it.id);
                float bx, by; GetSlotBase(m_hoveredIndex, bx, by);
                CardGainFx::Start(it.id, bx + CardVisual::CARD_W / 2.0f, by - 20.0f + CardVisual::CARD_H / 2.0f, SHOP_SCALE);   // 棚からデッキへ飛ぶ
            }
            else   // レリックは列へ、コア・素材は持ち物へ飛ぶ（棚の左上のアイコンから）
            {
                float bx, by, x, y, w, h;
                GetSlotBase(m_hoveredIndex, bx, by);
                CardVisual::GetRect(bx, by - 20.0f, SHOP_SCALE, x, y, w, h);
                const float ix = x + 27.0f, iy = y + 27.0f;
                if (it.kind == ShopKind::Relic)
                {
                    if (const RelicDef* rd = RelicManager::Get(it.id))
                        IconGainFx::Start(rd->icon, RelicManager::RarityColor(rd->rarity), ix, iy, 34.0f, IconGainFx::To::Relic, 1, 0, it.id);
                    PlayerDataManager::AddRelic(it.id);
                }
                else
                {
                    IconGainFx::Start(it.kind == ShopKind::Core ? "mat_core" : "mat_material", XMFLOAT4(1, 1, 1, 1), ix, iy, 34.0f, IconGainFx::To::Items);
                    PlayerDataManager::AddMaterial(it.id, 1);
                }
            }
            it.bought = true;
            m_firstBuy = false;
            PlayerDataManager::Save();
        }
    }

    float leaveW = 160.0f, leaveH = 44.0f;
    float leaveX = (m_screenWidth - leaveW) / 2.0f, leaveY = m_screenHeight - 90.0f;
    if (mousePos.x >= leaveX && mousePos.x <= leaveX + leaveW
        && mousePos.y >= leaveY && mousePos.y <= leaveY + leaveH
        && m_input.GetMouseButtonTrigger(0))
    {
        if (onChangeScene)
        {
            Audio::PlaySE("Assets/Sound/se/click.mp3");
            onChangeScene(SceneType::Field);
        }
    }
}

void ShopScene::GetDeckSlot(int i, float& x, float& y) const
{
    const float s = 0.9f;
    float cw = CardVisual::CARD_W * s, ch = CardVisual::CARD_H * s;
    int perRow = 8; float gapX = 12.0f, gapY = 16.0f;
    float totalW = perRow * cw + (perRow - 1) * gapX;
    float startX = (m_screenWidth - totalW) / 2.0f;
    x = startX + (i % perRow) * (cw + gapX);
    y = 130.0f + (i / perRow) * (ch + gapY) - m_removeScroll.pos;   // スクロール分ずらす
}

int ShopScene::DeckCardAt(POINT p) const
{
    auto& deck = PlayerDataManager::GetData().deck;
    for (int i = 0; i < (int)deck.size(); i++)   // どのカードを押したかだけ返す（削除できるかは呼ぶ側で判定）
    {
        float bx, by; GetDeckSlot(i, bx, by);
        float x, y, w, h; CardVisual::GetRect(bx, by, 0.9f, x, y, w, h);
        if (m_removeScroll.AlphaOfRect(y, h) < 0.5f) continue;   // 端で薄くなっているカードは押せない
        if (p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h) return i;
    }
    return -1;
}

void ShopScene::DrawDeckRemoval()
{
    auto& deck = PlayerDataManager::GetData().deck;
    auto removeAlpha = [&](float bx, float by) {   // スクロールの端で薄くする濃さ
        float x, y, w, h; CardVisual::GetRect(bx, by, 0.9f, x, y, w, h);
        return m_removeScroll.AlphaOfRect(y, h); };
    int hov = m_removing ? -1 : DeckCardAt(m_input.GetMousePos());

    m_spriteRenderer->Begin();
    m_spriteRenderer->DrawSprite(m_whiteTexture, 0, 0, (float)m_screenWidth, (float)m_screenHeight, 0.0f,
        XMFLOAT4(0.0f, 0.0f, 0.05f, 0.92f));
    for (int i = 0; i < (int)deck.size(); i++)
    {
        const CardData* d = CardDataBase::Get(deck[i]);
        if (!d) continue;
        float bx, by; GetDeckSlot(i, bx, by);
        float a = removeAlpha(bx, by); if (a <= 0.0f) continue;   // 見せる範囲の外
        by -= HoverLift::Get(bx, by, i == hov, 12.0f);   // 手札と同じ補間で浮く
        XMFLOAT4 col = CardVisual::GetCardColor(d->type); col.w = a;
        CardVisual::DrawBase(m_spriteRenderer, m_whiteTexture, bx, by, 0.9f, 0.0f, col, d, m_time);
        if (!CardDataBase::CanRemove(deck[i]))   // 削除不可は暗く
        {
            float rx, ry, rw, rh; CardVisual::GetRect(bx, by, 0.9f, rx, ry, rw, rh);
            m_spriteRenderer->DrawSprite(m_whiteTexture, rx, ry, rw, rh, 0.0f, XMFLOAT4(0, 0, 0, 0.55f * a));
        }
        if (i == hov && CardDataBase::CanRemove(deck[i]))   // 削除できるカードだけ赤枠
        {
            float rx, ry, rw, rh; CardVisual::GetRect(bx, by, 0.9f, rx, ry, rw, rh);
            XMFLOAT4 rc(0.95f, 0.15f, 0.15f, 1.0f);
            float t = 5.0f;
            m_spriteRenderer->DrawSprite(m_whiteTexture, rx - t, ry - t, rw + 2 * t, t, 0.0f, rc);
            m_spriteRenderer->DrawSprite(m_whiteTexture, rx - t, ry + rh, rw + 2 * t, t, 0.0f, rc);
            m_spriteRenderer->DrawSprite(m_whiteTexture, rx - t, ry, t, rh, 0.0f, rc);
            m_spriteRenderer->DrawSprite(m_whiteTexture, rx + rw, ry, t, rh, 0.0f, rc);
        }
    }
    m_spriteRenderer->End();

    m_textRenderer->Begin();
    if (!m_removing)   // 演出中は出さない（削除した後は次の値段に変わるため）
    {
        wchar_t t[64]; swprintf_s(t, L"削除するカードを選択 (%dG)", RemovePrice());
        m_textRenderer->DrawText(t, m_screenWidth / 2.0f - 150.0f, 80.0f, 26.0f, D2D1::ColorF(1.0f, 0.6f, 0.6f));
    }
    for (int i = 0; i < (int)deck.size(); i++)
    {
        const CardData* d = CardDataBase::Get(deck[i]);
        if (!d) continue;
        float bx, by; GetDeckSlot(i, bx, by);
        float a = removeAlpha(bx, by); if (a <= 0.0f) continue;
        by -= HoverLift::Get(bx, by, i == hov, 12.0f);   // 手札と同じ補間で浮く
        CardVisual::DrawTexts(m_textRenderer, d, nullptr, bx, by, 0.9f, 0.0f, a);
    }
    m_textRenderer->DrawText(L"カードをクリックで削除 / 余白で戻る", m_screenWidth / 2.0f - 170.0f, m_screenHeight - 55.0f, 20.0f, D2D1::ColorF(0.8f, 0.8f, 0.8f));
    if (m_removeMsgTimer > 0.0f)   // 削除不可のカードを押した時の案内（最後の0.3秒でフェード）
    {
        float a = (m_removeMsgTimer < 0.3f) ? m_removeMsgTimer / 0.3f : 1.0f;
        m_textRenderer->DrawTextCentered(L"このカードは削除できない", m_screenWidth / 2.0f, m_screenHeight - 95.0f, 500.0f,
            24.0f, D2D1::ColorF(1.0f, 0.4f, 0.35f, a));
    }
    m_textRenderer->End();

    if (!m_removing && hov >= 0 && hov < (int)deck.size())
    {
        const CardData* d = CardDataBase::Get(deck[hov]);
        float bx, by; GetDeckSlot(hov, bx, by);
        float rx, ry, rw, rh; CardVisual::GetRect(bx, by - 12.0f, 0.9f, rx, ry, rw, rh);
        CardTooltip::Draw(m_spriteRenderer, m_textRenderer, m_whiteTexture, d,
            rx + rw / 2.0f, ry, rw, rh,m_screenWidth, m_screenHeight);
    }
}

int ShopScene::RemovePrice() const
{
    return REMOVE_BASE + (RelicManager::HasKind("removeFlat") ? 0 : PlayerDataManager::GetData().removeCount * REMOVE_STEP);   // 断ち切り鋏：値段が上がらない
}

std::vector<std::string> ShopScene::OwnedItemIds() const
{
    std::vector<std::string> v;
    for (auto& kv : PlayerDataManager::GetData().materials)
        if (kv.second > 0) v.push_back(kv.first);
    return v;
}
void ShopScene::GetSellSlot(int i, float& x, float& y) const
{
    float w = 160.0f, h = 40.0f, gap = 10.0f; int cols = 6;
    float startX = (m_screenWidth - (cols * w + (cols - 1) * gap)) / 2.0f;
    x = startX + (i % cols) * (w + gap);
    y = 140.0f + (i / cols) * (h + gap);
}
int ShopScene::SellItemAt(POINT p) const
{
    auto ids = OwnedItemIds();
    for (int i = 0; i < (int)ids.size(); i++)
    {
        float x, y; GetSellSlot(i, x, y);
        if (p.x >= x && p.x <= x + 160.0f && p.y >= y && p.y <= y + 40.0f) return i;
    }
    return -1;
}

void ShopScene::DrawSellMode()
{
    auto ids = OwnedItemIds();
    auto& mats = PlayerDataManager::GetData().materials;
    int hov = SellItemAt(m_input.GetMousePos());

    m_spriteRenderer->Begin();
    m_spriteRenderer->DrawSprite(m_whiteTexture, 0, 0, (float)m_screenWidth, (float)m_screenHeight, 0.0f, XMFLOAT4(0.0f, 0.0f, 0.05f, 0.92f));
    for (int i = 0; i < (int)ids.size(); i++)
    {
        float x, y; GetSellSlot(i, x, y);
        bool isCore = MaterialDataBase::GetBase(ids[i]) != nullptr;
        XMFLOAT4 col = (i == hov) ? XMFLOAT4(0.55f, 0.5f, 0.2f, 1.0f)
            : isCore ? XMFLOAT4(0.42f, 0.32f, 0.22f, 1.0f) : XMFLOAT4(0.2f, 0.35f, 0.35f, 1.0f);
        UiWindow::Button(m_spriteRenderer, m_whiteTexture, x, y, 160.0f, 40.0f, col);
    }
    m_spriteRenderer->End();

    m_textRenderer->Begin();
    m_textRenderer->DrawText(L"売却するアイテムを選択", m_screenWidth / 2.0f - 150.0f, 90.0f, 26.0f, D2D1::ColorF(1.0f, 0.9f, 0.4f));
    for (int i = 0; i < (int)ids.size(); i++)
    {
        float x, y; GetSellSlot(i, x, y);
        std::wstring nm;
        if (auto b = MaterialDataBase::GetBase(ids[i])) nm = ToWString(b->name);
        else if (auto m = MaterialDataBase::GetMaterial(ids[i])) nm = ToWString(m->name);
        wchar_t buf[96];
        swprintf_s(buf, L"%s x%d  (%dG)", nm.c_str(), mats[ids[i]], SellPriceOf(ids[i]));
        m_textRenderer->DrawText(buf, x + 6.0f, y + 10.0f, 14.0f, D2D1::ColorF(1, 1, 1));
    }
    m_textRenderer->DrawText(L"クリックで1個売却 / 余白で戻る", m_screenWidth / 2.0f - 150.0f, m_screenHeight - 55.0f, 20.0f, D2D1::ColorF(0.8f, 0.8f, 0.8f));
    m_textRenderer->End();
}