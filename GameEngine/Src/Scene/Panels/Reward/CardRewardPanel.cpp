#include "CardRewardPanel.h"
#include "CardDataBase.h"
#include "CardTooltip.h"
#include "PlayerDataManager.h"
#include "HoverLift.h"
#include "CardGainFx.h"
#include "IconGainFx.h"
#include "RelicManager.h"
#include "Se.h"
#include "UiWindow.h"
#include "Audio.h"
#include "Telemetry.h"

void CardRewardPanel::Open(const std::vector<std::string>& choices, bool canReturn, int rerolls)
{
    m_choices = choices;
    m_canReturn = canReturn;
    m_rerolls = rerolls;
    m_dealBase = 0.0f;
    m_open = true;
    m_time = m_stateTime = 0.0f;
    m_state = State::Choosing;
    m_picked = -1;
    m_dealt = 0;
    m_lastHoverKey.clear();
}

void CardRewardPanel::Reroll(const std::vector<std::string>& choices)
{
    m_choices = choices;
    m_rerolls--;
    m_dealBase = m_time;   // 暗さはそのまま、カードだけ配り直す
    m_dealt = 0;
}

void CardRewardPanel::Update(float deltaTime)
{
    if (!m_open) return;
    m_time += deltaTime;
    m_stateTime += deltaTime;
    while (m_dealt < (int)m_choices.size() && DealTime() >= DEAL_AT + DEAL_GAP * m_dealt)   // 配る音
    {
        m_dealt++;
        Se::Play(Se::CardFly, 0.06f, 0.5f);
    }
    if (m_state == State::FadeOut && m_stateTime >= DIM_OUT) m_open = false;
}

CardRewardPanel::Pose CardRewardPanel::CardPose(int i) const
{
    auto clamp01 = [](float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); };
    float bx, by; CardBase(i, bx, by);
    const float tx = bx + CardVisual::CARD_W / 2.0f, ty = by + CardVisual::CARD_H / 2.0f, mid = m_sw / 2.0f;
    float u = clamp01((DealTime() - DEAL_AT - DEAL_GAP * i) / DEAL_DUR);
    float v = u - 1.0f, e = v * v * (2.4f * v + 1.4f) + 1.0f;   // 真ん中から広がる（少し行きすぎて戻る）
    Pose p{ mid + (tx - mid) * e, ty + 120.0f * (1.0f - e), 1.2f + (SEL_SCALE - 1.2f) * e, (i - ((int)m_choices.size() - 1) / 2.0f) * 0.22f * (1.0f - e), clamp01(u * 3.0f) };
    if (m_state != State::Choosing)   // 選ばなかったカード：下がりながら消える
    {
        float k = (m_state == State::Closing) ? clamp01(m_stateTime / CLOSE) : 1.0f;
        p.cy += 40.0f * k * k;
        p.scale *= 1.0f - 0.06f * k;
        p.alpha *= 1.0f - k;
    }
    return p;
}

void CardRewardPanel::CardBase(int i, float& bx, float& by) const
{
    const float cw = CardVisual::CARD_W * SEL_SCALE, ch = CardVisual::CARD_H * SEL_SCALE;
    const int n = (int)m_choices.size();   // 3枚（四つ葉の栞で4枚）
    const float totalW = n * cw + (n - 1) * SEL_GAP;
    float rx = (m_sw - totalW) / 2.0f + i * (cw + SEL_GAP);   // 拡大したカードの左上
    float ry = (m_sh - ch) / 2.0f;
    // CardVisual は「1倍のカードの左上」を基準に、中心のまわりで拡大する（GetRect）。拡大後の左上が rx, ry になるよう基準に直す
    bx = rx + (cw - CardVisual::CARD_W) / 2.0f;
    by = ry + (ch - CardVisual::CARD_H) / 2.0f;
}

// 並んだカード全部を囲む枠（チュートリアルで照らす）。CardBase と同じ並べ方に、浮く分と少しの余白を足す
bool CardRewardPanel::CardsRect(float& x, float& y, float& w, float& h) const
{
    const int n = (int)m_choices.size();
    if (!m_open || n <= 0) return false;
    const float cw = CardVisual::CARD_W * SEL_SCALE, ch = CardVisual::CARD_H * SEL_SCALE;
    const float totalW = n * cw + (n - 1) * SEL_GAP;
    const float PAD = 12.0f;
    x = (m_sw - totalW) / 2.0f - PAD;
    y = (m_sh - ch) / 2.0f - HOVER_UP - PAD;
    w = totalW + PAD * 2.0f;
    h = ch + HOVER_UP + PAD * 2.0f;
    return true;
}

int CardRewardPanel::CardAt(POINT p) const
{
    for (int i = 0; i < (int)m_choices.size(); i++)
    {
        float bx, by, x, y, w, h;
        CardBase(i, bx, by);
        CardVisual::GetRect(bx, by, SEL_SCALE, x, y, w, h);
        if (URect{ x, y, w, h }.has(p)) return i;
    }
    return -1;
}

void CardRewardPanel::LogPick(const std::string& chosen) const
{
    std::string offered;
    for (auto& c : m_choices) { if (!offered.empty()) offered += ","; offered += c; }
    Telemetry::Instance().Log("card_pick", { {"chosen", chosen}, {"offered", offered} });
}

CardRewardPanel::Result CardRewardPanel::HandleInput(UiContext& ui)
{
    m_sw = ui.screenW; m_sh = ui.screenH;
    if (m_state == State::Closing)   // 消える・飛ぶ動きが終わったら返す
    {
        const float end = (m_picked >= 0) ? CardGainFx::ARRIVE + 0.15f : CLOSE;
        if (m_stateTime < end) return Result::None;
        m_state = State::Done;
        m_stateTime = 0.0f;
        return m_picked >= 0 ? Result::Picked : Result::Skipped;
    }
    if (m_state != State::Choosing || DealTime() < INPUT_AT || !ui.input->GetMouseButtonTrigger(0)) return Result::None;
    POINT mp = ui.input->GetMousePos();
    if (int i = CardAt(mp); i >= 0)
    {
        Audio::PlaySE("Assets/Sound/se/click.mp3");
        LogPick(m_choices[i]);
        PlayerDataManager::AddCard(m_choices[i]);
        Pose p = CardPose(i);
        CardGainFx::Start(m_choices[i], p.cx, p.cy - HOVER_UP, SEL_SCALE);   // デッキへ飛ぶ
        m_picked = i;
        m_state = State::Closing;
        m_stateTime = 0.0f;
        return Result::None;
    }
    if (m_rerolls > 0 && RerollRect().has(mp))
    {
        Audio::PlaySE("Assets/Sound/se/click.mp3");
        return Result::Reroll;
    }
    if (SkipRect().has(mp))
    {
        Audio::PlaySE("Assets/Sound/se/click.mp3");
        if (!m_canReturn) LogPick("(skip)");   // 戻るだけなら記録しない（取らずに進んだ時に RewardListPanel が記録）
        if (int v = RelicManager::SumValue("skipGold"); v > 0 && !m_canReturn)   // 潔い旅の鈴
        {
            IconGainFx::Start("icon_gold", XMFLOAT4(1.0f, 0.9f, 0.3f, 1.0f), (float)mp.x, (float)mp.y, 24.0f, IconGainFx::To::Gold, 4, v);
            PlayerDataManager::AddGold(v);
            RelicManager::NotifyKind("skipGold");
        }
        m_picked = -1;
        m_state = State::Closing;
        m_stateTime = 0.0f;
        return Result::None;
    }
    return Result::None;
}

void CardRewardPanel::Draw(UiContext& ui)
{
    m_sw = ui.screenW; m_sh = ui.screenH;
    ID3D11ShaderResourceView* white = TextureManager::Get("white");
    const float in = m_time < FADE_IN ? m_time / FADE_IN : 1.0f;
    float a = in, dim = DIM * in;   // a＝見出し・スキップの濃さ／dim＝後ろの暗さ
    if (m_state == State::Closing) { a *= 1.0f - m_stateTime / CLOSE; if (a < 0.0f) a = 0.0f; }
    else if (m_state != State::Choosing) a = 0.0f;
    if (m_state == State::FadeOut) { float k = 1.0f - m_stateTime / DIM_OUT; dim *= k > 0.0f ? k : 0.0f; }

    const float bnW = 480.0f, bnH = 96.0f, bnX = (m_sw - bnW) / 2.0f, bnY = 78.0f;   // 布バナー（文字もこの四角の真ん中に置く）
    POINT mp = ui.input->GetMousePos();
    const bool choosing = (m_state == State::Choosing && DealTime() >= INPUT_AT);
    const int hov = choosing ? CardAt(mp) : -1;
    const URect sk = SkipRect();
    const bool skHov = choosing && UiHover(sk.x, sk.y, sk.w, sk.h, mp, "rewardSkip", m_lastHoverKey);
    const URect skl = choosing ? ui.Lifted(sk) : sk;
    const URect rr = RerollRect();   // 引き直す（レリックがある時だけ）
    const bool rrHov = choosing && m_rerolls > 0 && UiHover(rr.x, rr.y, rr.w, rr.h, mp, "rewardReroll", m_lastHoverKey);
    const URect rrl = choosing ? ui.Lifted(rr) : rr;

    // カード（本体と文字で同じ姿）。選んだカードは CardGainFx が描く
    auto eachCard = [&](auto&& draw) {
        for (int i = 0; i < (int)m_choices.size(); i++)
        {
            const CardData* d = CardDataBase::Get(m_choices[i]);
            if (!d || i == m_picked) continue;
            Pose p = CardPose(i);
            if (p.alpha <= 0.0f) continue;
            float kx, ky; CardBase(i, kx, ky);
            p.cy -= HoverLift::Get(kx, ky, i == hov, HOVER_UP);   // 手札と同じ補間で浮く
            draw(d, p, p.cx - CardVisual::CARD_W / 2.0f, p.cy - CardVisual::CARD_H / 2.0f);
        }
        };

    ui.sprite->Begin();
    ui.sprite->DrawSprite(white, 0, UiContext::BAR_H, (float)m_sw, (float)m_sh - UiContext::BAR_H, 0.0f,
        XMFLOAT4(0.05f, 0.03f, 0.09f, dim));   // 後ろを暗く
    eachCard([&](const CardData* d, const Pose& p, float bx, float by) {
        XMFLOAT4 col = CardVisual::GetCardColor(d->type); col.w = p.alpha;
        CardVisual::DrawBase(ui.sprite, white, bx, by, p.scale, p.rot, col, d, ui.time);
        });
    if (a > 0.0f)
    {
        UiWindow::Button(ui.sprite, white, skl.x, skl.y, skl.w, skl.h,
            skHov ? XMFLOAT4(0.5f, 0.3f, 0.3f, a) : XMFLOAT4(0.3f, 0.2f, 0.2f, 0.9f * a));
        if (m_rerolls > 0)
            UiWindow::Button(ui.sprite, white, rrl.x, rrl.y, rrl.w, rrl.h,
                rrHov ? XMFLOAT4(0.3f, 0.4f, 0.55f, a) : XMFLOAT4(0.2f, 0.28f, 0.42f, 0.9f * a));
        ui.sprite->DrawSprite(TextureManager::Get("ui_banner"), bnX, bnY, bnW, bnH, 0.0f, XMFLOAT4(1, 1, 1, a));
    }
    ui.sprite->End();

    ui.text->Begin();
    if (a > 0.0f)
    {
        ui.text->DrawOutlinedTextInRect(L"カードを1枚選んでください", bnX, bnY, bnW, bnH, 28.0f,
            D2D1::ColorF(1.0f, 0.95f, 0.8f, a), D2D1::ColorF(0.25f, 0.04f, 0.06f, a), 3.0f);
        ui.text->DrawTextInRect(m_canReturn ? L"戻る" : L"スキップ", skl.x, skl.y, skl.w, skl.h, 20.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, a));
        if (m_rerolls > 0) ui.text->DrawTextInRect(L"引き直す", rrl.x, rrl.y, rrl.w, rrl.h, 20.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, a));
    }
    eachCard([&](const CardData* d, const Pose& p, float bx, float by) {
        CardVisual::DrawTexts(ui.text, d, nullptr, bx, by, p.scale, p.rot, p.alpha);
        });
    ui.text->End();

    if (hov >= 0)
    {
        float bx, by, x, y, w, h;
        CardBase(hov, bx, by);
        CardVisual::GetRect(bx, by - HOVER_UP, SEL_SCALE, x, y, w, h);
        CardTooltip::Draw(ui.sprite, ui.text, white, CardDataBase::Get(m_choices[hov]), x + w / 2.0f, y, w, h, m_sw, m_sh);
    }
}
