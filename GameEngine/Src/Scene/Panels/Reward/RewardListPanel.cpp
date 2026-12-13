#include "RewardListPanel.h"
#include "PlayerDataManager.h"
#include "MaterialDataBase.h"
#include "RelicManager.h"
#include "ItemTooltip.h"
#include "IconGainFx.h"
#include "UiWindow.h"
#include "GameUtils.h"
#include "Audio.h"
#include "Telemetry.h"
#include <algorithm>
#include <cmath>

namespace
{
    float Clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }
    float Smooth(float u) { u = Clamp01(u); return u * u * (3.0f - 2.0f * u); }
    bool  IsCore(const std::string& id) { return MaterialDataBase::GetBase(id) != nullptr; }

    std::string IconOf(const Reward& r)
    {
        if (r.kind == "gold") return "icon_gold";
        if (r.kind == "card") return "ui_card";
        if (r.kind == "relic") { auto d = RelicManager::Get(r.id); return d ? d->icon : ""; }
        if (r.kind == "bossRelic") { auto d = RelicManager::Get("boss_ash_crown"); return d ? d->icon : ""; }   // 王冠（行の目印）
        return IsCore(r.id) ? "mat_core" : "mat_material";
    }
    XMFLOAT4 ColorOf(const Reward& r)
    {
        if (r.kind == "gold") return { 1.0f, 0.9f, 0.3f, 1.0f };
        if (r.kind == "card") return r.rare ? XMFLOAT4(1.0f, 0.82f, 0.3f, 1.0f) : XMFLOAT4(0.95f, 0.55f, 0.5f, 1.0f);   // レアは金色
        if (r.kind == "relic") if (auto d = RelicManager::Get(r.id)) return RelicManager::RarityColor(d->rarity);
        if (r.kind == "bossRelic") return RelicManager::RarityColor("boss");
        return { 1, 1, 1, 1 };
    }
    std::wstring TextOf(const Reward& r)
    {
        if (r.kind == "gold") return (r.id == "steps" ? L"残り歩数のゴールド  " : L"ゴールド  ") + std::to_wstring(r.count);
        if (r.kind == "card") return r.rare ? L"レアカードを1枚選ぶ" : L"カードを1枚選ぶ";
        if (r.kind == "relic") { auto d = RelicManager::Get(r.id); return d ? ToWString(d->name) : L"?"; }
        if (r.kind == "bossRelic") return L"ボスのレリックを1つ選ぶ";
        std::wstring n = ToWString(r.id);
        if (auto m = MaterialDataBase::GetMaterial(r.id)) n = ToWString(m->name);
        else if (auto b = MaterialDataBase::GetBase(r.id)) n = ToWString(b->name);
        return r.count > 1 ? n + L"  x" + std::to_wstring(r.count) : n;
    }
}

void RewardListPanel::Open(bool victory)
{
    m_open = true;
    m_victory = victory;
    m_state = State::Open;
    m_time = m_stateTime = m_emptyTime = 0.0f;
    m_gone.clear();
    m_rowY.clear();
    for (int i = 0; i < (int)PlayerDataManager::GetData().rewards.size(); i++) m_rowY.push_back(TOP + i * (ROW_H + GAP));
}

int RewardListPanel::FindRow(const char* kind) const
{
    auto& rs = PlayerDataManager::GetData().rewards;
    for (int i = 0; i < (int)rs.size(); i++) if (rs[i].kind == kind) return i;
    return -1;
}

const std::vector<std::string>& RewardListPanel::OptionsOf(int row) const
{
    static const std::vector<std::string> none;
    return row >= 0 ? PlayerDataManager::GetData().rewards[row].choices : none;
}

const std::vector<std::string>& RewardListPanel::CardOptions() const  { return OptionsOf(CardRow()); }
const std::vector<std::string>& RewardListPanel::RelicOptions() const { return OptionsOf(FindRow("bossRelic")); }

void RewardListPanel::TakeRow(int row)
{
    if (row < 0) return;
    Remove(row);
    PlayerDataManager::Save();
}

void RewardListPanel::CardTaken()  { TakeRow(CardRow()); }
void RewardListPanel::RelicTaken() { TakeRow(FindRow("bossRelic")); }

bool RewardListPanel::CardIsRare() const { int i = CardRow(); return i >= 0 && PlayerDataManager::GetData().rewards[i].rare; }
int  RewardListPanel::CardRerolls() const { int i = CardRow(); return i >= 0 ? PlayerDataManager::GetData().rewards[i].rerolls : 0; }

void RewardListPanel::SetCardOptions(const std::vector<std::string>& choices)
{
    int i = CardRow();
    if (i < 0) return;
    Reward& r = PlayerDataManager::GetData().rewards[i];
    r.choices = choices;
    r.rerolls++;
    PlayerDataManager::Save();
}

void RewardListPanel::Remove(int i)
{
    auto& rs = PlayerDataManager::GetData().rewards;
    m_gone.push_back({ rs[i], m_rowY[i], 0.0f });
    rs.erase(rs.begin() + i);
    m_rowY.erase(m_rowY.begin() + i);
}

// 受け取る：先に一覧から外してから渡す（渡す関数がセーブするので、二重にもらえない）
void RewardListPanel::Take(int i, float delay)
{
    Reward r = PlayerDataManager::GetData().rewards[i];
    const float x = (m_sw - ROW_W) / 2.0f + 12.0f + ICON / 2.0f, y = m_rowY[i] + ROW_H / 2.0f;
    Remove(i);
    if (r.kind == "gold")
    {
        PlayerDataManager::AddGold(r.count);
        IconGainFx::Start(IconOf(r), ColorOf(r), x, y, 24.0f, IconGainFx::To::Gold, 6, r.count, "", delay);
    }
    else if (r.kind == "relic")
    {
        IconGainFx::Start(IconOf(r), ColorOf(r), x, y, ICON, IconGainFx::To::Relic, 1, 0, r.id, delay);
        PlayerDataManager::AddRelic(r.id);
    }
    else
    {
        PlayerDataManager::AddMaterial(r.id, r.count);
        IconGainFx::Start(IconOf(r), ColorOf(r), x, y, ICON, IconGainFx::To::Items, 1, 0, "", delay);
    }
}

bool RewardListPanel::SkipCard()
{
    const int c = CardRow();
    if (c < 0) return false;
    std::string offered;
    for (auto& id : PlayerDataManager::GetData().rewards[c].choices) { if (!offered.empty()) offered += ","; offered += id; }
    Telemetry::Instance().Log("card_pick", { {"chosen", "(skip)"}, {"offered", offered} });
    const int v = RelicManager::SumValue("skipGold");
    if (v > 0)   // 潔い旅の鈴
    {
        IconGainFx::Start("icon_gold", XMFLOAT4(1.0f, 0.9f, 0.3f, 1.0f), (m_sw - ROW_W) / 2.0f + 12.0f + ICON / 2.0f, m_rowY[c] + ROW_H / 2.0f,
            24.0f, IconGainFx::To::Gold, 4, v);
        PlayerDataManager::AddGold(v);
        RelicManager::NotifyKind("skipGold");
    }
    Remove(c);
    return v > 0;
}

void RewardListPanel::Abandon()
{
    SkipCard();
    PlayerDataManager::GetData().rewards.clear();   // ゴールドや素材も置いていく
    m_rowY.clear();
    m_gone.clear();
    m_state = State::Done;
}

bool RewardListPanel::RowRectOf(const std::string& id, URect& r) const
{
    const auto& rs = PlayerDataManager::GetData().rewards;
    for (int i = 0; i < (int)rs.size() && i < (int)m_rowY.size(); i++)
        if (rs[i].id == id) { r = RowRect(i); return true; }
    return false;
}

RewardListPanel::Result RewardListPanel::HandleInput(UiContext& ui)
{
    m_sw = ui.screenW; m_sh = ui.screenH;
    auto& rs = PlayerDataManager::GetData().rewards;
    if (m_state == State::Leaving)   // まとめて受け取った：飛び終わったら進む
    {
        if (m_stateTime < AUTO_NEXT) return Result::None;
        m_state = State::Done;
        return Result::Proceed;
    }
    if (m_state == State::Done && ui.input->GetMouseButtonTrigger(0) && NextRect().has(ui.input->GetMousePos())) return Result::Proceed;   // マップを閉じて戻ってきた：もう一度開く
    if (m_state != State::Open || m_time < INPUT_AT) return Result::None;
    if (rs.empty() && m_emptyTime >= AUTO_NEXT && !m_hold) { m_state = State::Done; return Result::Proceed; }   // 全部受け取った（合成のチュートリアル中は待つ）
    if (!ui.input->GetMouseButtonTrigger(0)) return Result::None;

    POINT mp = ui.input->GetMousePos();
    for (int i = 0; i < (int)rs.size(); i++)
    {
        if (!RowRect(i).has(mp)) continue;
        Audio::PlaySE("Assets/Sound/se/click.mp3");
        if (rs[i].kind == "card") return Result::OpenCard;
        if (rs[i].kind == "bossRelic") return Result::OpenRelic;
        Take(i, 0.0f);
        return Result::None;
    }
    if (NextRect().has(mp))   // 残りを受け取って進む（カード・ボスのレリックは取らない）
    {
        Audio::PlaySE("Assets/Sound/se/click.mp3");
        bool any = SkipCard();   // 金が入ったら、飛び終わるまで待つ
        if (int b = FindRow("bossRelic"); b >= 0)
        {
            Telemetry::Instance().Log("boss_relic_pick", { {"chosen", "(skip)"} });
            Remove(b);
        }
        for (float d = 0.0f; !rs.empty(); d += 0.08f) { Take(0, d); any = true; }
        PlayerDataManager::Save();
        m_state = any ? State::Leaving : State::Done;
        m_stateTime = 0.0f;
        if (!any) return Result::Proceed;
    }
    return Result::None;
}

void RewardListPanel::Update(float deltaTime)
{
    if (!m_open) return;
    m_time += deltaTime;
    m_stateTime += deltaTime;
    m_emptyTime = PlayerDataManager::GetData().rewards.empty() ? m_emptyTime + deltaTime : 0.0f;
    const float k = (std::min)(1.0f, deltaTime * 14.0f);
    for (int i = 0; i < (int)m_rowY.size(); i++) m_rowY[i] += (TOP + i * (ROW_H + GAP) - m_rowY[i]) * k;   // 上へ詰まる
    for (auto& g : m_gone) g.t += deltaTime;
    m_gone.erase(std::remove_if(m_gone.begin(), m_gone.end(), [](const Gone& g) { return g.t >= 0.14f; }), m_gone.end());
    if (m_state == State::FadeOut && m_stateTime >= DIM_OUT) m_open = false;
}

void RewardListPanel::DrawRow(UiContext& ui, const Reward& r, float x, float y, float a, bool hover, bool textPass) const
{
    ID3D11ShaderResourceView* white = TextureManager::Get("white");
    if (!textPass)
    {
        if (r.rare)   // コア・レア素材：後ろで光る帯
        {
            float p = 0.5f + 0.5f * sinf(ui.time * 4.0f);
            ui.sprite->DrawSprite(white, x - 8.0f, y - 5.0f, ROW_W + 16.0f, ROW_H + 10.0f, 0.0f, XMFLOAT4(1.0f, 0.85f, 0.2f, (0.12f + 0.20f * p) * a));
        }
        UiWindow::Draw(ui.sprite, white, x, y, ROW_W, ROW_H, XMFLOAT4(1, 1, 1, a));
        if (hover) UiWindow::Frame(ui.sprite, white, x, y, ROW_W, ROW_H, XMFLOAT4(1.0f, 0.85f, 0.2f, a));
        if (auto tex = TextureManager::Get(IconOf(r)))
        {
            XMFLOAT4 c = ColorOf(r); c.w = a;
            const float w = (r.kind == "card") ? ICON * 0.72f : ICON, ix = x + 12.0f + (ICON - w) / 2.0f, iy = y + (ROW_H - ICON) / 2.0f;
            ui.sprite->DrawSprite(tex, ix + 1.5f, iy + 1.5f, w, ICON, 0.0f, XMFLOAT4(0, 0, 0, 0.6f * a));   // 影
            ui.sprite->DrawSprite(tex, ix, iy, w, ICON, 0.0f, c);
        }
        return;
    }
    D2D1_COLOR_F col = r.rare ? D2D1::ColorF(1.0f, 0.86f, 0.38f, a) : r.kind == "bossRelic" ? D2D1::ColorF(1.0f, 0.75f, 0.7f, a) : r.kind == "relic" ? D2D1::ColorF(0.95f, 0.8f, 1.0f, a)
        : r.kind == "gold" ? D2D1::ColorF(1.0f, 0.92f, 0.6f, a) : D2D1::ColorF(0.96f, 0.96f, 0.96f, a);
    std::wstring t = TextOf(r);
    float th = ui.text->Measure(t.c_str(), 20.0f).height;
    ui.text->DrawOutlinedText(t.c_str(), x + 60.0f, y + (ROW_H - th) / 2.0f, 20.0f, col, D2D1::ColorF(0.10f, 0.06f, 0.02f, a), 2.5f);
    if (r.rare) ui.text->DrawOutlinedText(L"RARE!", x + ROW_W - 70.0f, y + 14.0f, 15.0f, D2D1::ColorF(1.0f, 0.95f, 0.5f, a), D2D1::ColorF(0.35f, 0.16f, 0.0f, a), 2.0f);
}

void RewardListPanel::Draw(UiContext& ui)
{
    m_sw = ui.screenW; m_sh = ui.screenH;
    auto& rs = PlayerDataManager::GetData().rewards;
    ID3D11ShaderResourceView* white = TextureManager::Get("white");
    POINT mp = ui.input->GetMousePos();
    const bool active = (m_state == State::Open && m_time >= INPUT_AT);
    float dim = DIM * Clamp01(m_time / FADE_IN), all = 1.0f;
    if (m_state == State::FadeOut) { all = Clamp01(1.0f - m_stateTime / DIM_OUT); dim *= all; }

    const float u = Clamp01((m_time - 0.05f) / 0.35f), v = u - 1.0f, e = v * v * (2.6f * v + 1.6f) + 1.0f;   // 見出しが上から落ちて弾む
    const float bw = 350.0f, bh = 78.0f, bx = (m_sw - bw) / 2.0f, by = 130.0f - 60.0f * (1.0f - e), ba = Clamp01(u * 3.0f) * all;
    const URect nx = NextRect();
    const float na = Clamp01((m_time - 0.8f) / 0.2f) * all * (m_state != State::Leaving ? 1.0f : 0.0f);
    const bool nHov = (active || m_state == State::Done) && UiHover(nx.x, nx.y, nx.w, nx.h, mp, "rewardNext", m_lastHoverKey);
    const URect nl = active ? ui.Lifted(nx) : nx;
    const bool cardLeft = (CardRow() >= 0), relicLeft = (FindRow("bossRelic") >= 0);
    const int skip = RelicManager::SumValue("skipGold");
    const std::wstring nextLabel = relicLeft ? (cardLeft ? L"残りを取らずに進む" : L"レリックを取らずに進む") : !cardLeft ? L"進む" : skip > 0 ? L"取らずに進む（+" + std::to_wstring(skip) + L"）" : L"カードを取らずに進む";

    int hov = -1;
    auto rowPose = [&](int i, float& x, float& y, float& a) {
        a = Smooth((m_time - ROW_AT - ROW_GAP * i) / ROW_DUR);
        x = (m_sw - ROW_W) / 2.0f + 70.0f * (1.0f - a);
        y = m_rowY[i];
        a *= all;
        };
    for (int i = 0; i < (int)rs.size() && active; i++)
    {
        URect r = RowRect(i);
        char key[16]; sprintf_s(key, "reward%d", i);
        if (UiHover(r.x, r.y, r.w, r.h, mp, key, m_lastHoverKey)) hov = i;
    }
    auto rows = [&](bool textPass) {
        for (auto& g : m_gone) { float k = g.t / 0.14f; DrawRow(ui, g.r, (m_sw - ROW_W) / 2.0f + 40.0f * k, g.y, (1.0f - k) * all, false, textPass); }
        for (int i = 0; i < (int)rs.size(); i++)
        {
            float x, y, a; rowPose(i, x, y, a);
            if (a > 0.0f) DrawRow(ui, rs[i], x, i == hov ? y - 3.0f : y, a, i == hov, textPass);
        }
        };

    ui.sprite->Begin();
    ui.sprite->DrawSprite(white, 0, UiContext::BAR_H, (float)m_sw, (float)m_sh - UiContext::BAR_H, 0.0f, XMFLOAT4(0.05f, 0.03f, 0.09f, dim));
    ui.sprite->DrawSprite(TextureManager::Get("ui_banner"), bx, by, bw, bh, 0.0f, XMFLOAT4(1, 1, 1, ba));
    rows(false);
    if (na > 0.0f)
    {
        XMFLOAT4 c = relicLeft ? XMFLOAT4(0.45f, 0.18f, 0.18f, na) : cardLeft ? XMFLOAT4(0.25f, 0.28f, 0.4f, na) : XMFLOAT4(0.27f, 0.43f, 0.27f, na);
        if (nHov) { c.x += 0.12f; c.y += 0.12f; c.z += 0.12f; }
        UiWindow::Button(ui.sprite, white, nl.x, nl.y, nl.w, nl.h, c);
    }
    ui.sprite->End();

    ui.text->Begin();
    ui.text->DrawOutlinedTextInRect(m_victory ? L"VICTORY!" : L"報酬", bx, by, bw, bh, 44.0f,
        D2D1::ColorF(1.0f, 0.92f, 0.45f, ba), D2D1::ColorF(0.35f, 0.16f, 0.0f, ba), 3.0f);
    rows(true);
    if (na > 0.0f) ui.text->DrawTextInRect(nextLabel.c_str(), nl.x, nl.y, nl.w, nl.h, 18.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, na));
    ui.text->End();

    if (hov >= 0 && (rs[hov].kind == "material" || rs[hov].kind == "relic"))   // 説明
        ItemTooltip::Draw(ui.sprite, ui.text, white, rs[hov].id, RowRect(hov).x, m_rowY[hov], m_sw, m_sh, true);
}
