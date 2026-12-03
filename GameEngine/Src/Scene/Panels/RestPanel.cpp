#include "RestPanel.h"
#include "NextButton.h"
#include "PlayerDataManager.h"
#include "RelicManager.h"
#include "TextureManager.h"
#include "UiWindow.h"
#include "Audio.h"
#include "Telemetry.h"
#include <string>

int RestPanel::HealAmount()
{
	return REST_HEAL + RelicManager::SumValue("restHeal");
}

void RestPanel::Open()
{
	m_shown = m_active = true;
	m_armed = false;
	m_used[0] = m_used[1] = false;
	m_note = L"焚き火のそばで、ひと息つける。";
	m_time = 0.0f;
	m_art.Load("rest", PlayerDataManager::GetData().layer);
}

bool RestPanel::CanUse(int i) const { return !m_used[i] && (!Used() || RelicManager::HasKind("restBoth")); }

void RestPanel::UpgradeDone()
{
	m_used[1] = true;
	m_note = L"カードを鍛え直した。";
}

RestPanel::Action RestPanel::HandleInput(UiContext& ui)
{
	if (ui.input->GetMouseButtonTrigger(0)) m_armed = true;   // 押下が休憩画面内で始まった時だけ武装
	if (!m_armed || !ui.input->GetMouseButtonRelease(0)) return Action::None;
	m_armed = false;

	POINT m = ui.input->GetMousePos();
	if (NextButton::Rect().has(m))
	{
		Audio::PlaySE("Assets/Sound/se/click.mp3");
		return Action::Proceed;
	}
	for (int i = 0; i < 2; i++)
	{
		if (!CanUse(i) || !BtnRect(i).has(m)) continue;
		Audio::PlaySE("Assets/Sound/se/click.mp3");
		Telemetry::Instance().Log("rest_choice", { {"choice", i == 0 ? "heal" : "upgrade"} });
		if (i == 1) return Action::Upgrade;   // 強化（デッキの強化モードを流用）

		auto& pd = PlayerDataManager::GetData();   // 回復
		pd.hp += HealAmount();
		if (pd.hp > pd.maxHp) pd.hp = pd.maxHp;
		m_used[0] = true;
		m_note = L"体が軽くなった。";
		if (RelicManager::HasKind("restHeal")) RelicManager::NotifyKind("restHeal");
		PlayerDataManager::Save();
		return Action::None;
	}
	return Action::None;
}

void RestPanel::Draw(UiContext& ui)
{
	ID3D11ShaderResourceView* white = TextureManager::Get("white");
	POINT mp = ui.input->GetMousePos();
	const int heal = HealAmount();
	const std::wstring labels[2] = { L"回復する", L"カードを鍛える" };
	const std::wstring effs[2] = { L"（HP +" + std::to_wstring(heal) + L"）", L"（カードを1枚強化）" };
	const float cx = 930.0f, bnW = 440.0f, bnH = 80.0f, bnY = 88.0f;   // 題の布（イベントと同じ所）

	ui.sprite->Begin();
	m_art.DrawFull(ui, m_time, 0.0f, 0.0f);
	ui.sprite->DrawSprite(TextureManager::Get("ui_banner"), cx - bnW / 2.0f, bnY, bnW, bnH);
	for (int i = 0; i < 2; i++)
	{
		const URect r = BtnRect(i);
		const bool can = CanUse(i);
		const bool hov = can && UiHover(r.x, r.y, r.w, r.h, mp, i ? "rest1" : "rest0", m_lastHoverKey);
		const float y = hov ? r.y - 4.0f : r.y;
		UiWindow::Draw(ui.sprite, white, r.x, y, r.w, r.h);
		if (!can)     ui.sprite->DrawSprite(white, r.x + 6, y + 6, r.w - 12, r.h - 12, 0.0f, XMFLOAT4(0.0f, 0.0f, 0.0f, 0.45f));
		else if (hov) ui.sprite->DrawSprite(white, r.x + 6, y + 6, r.w - 12, r.h - 12, 0.0f, XMFLOAT4(0.55f, 0.45f, 0.75f, 0.45f));
	}
	ui.sprite->End();

	ui.text->Begin();
	ui.text->DrawOutlinedTextCentered(L"休憩", cx, bnY, bnW, bnH, 28.0f, D2D1::ColorF(1.0f, 0.95f, 0.8f), D2D1::ColorF(0.25f, 0.04f, 0.06f), 3.0f);
	ui.text->DrawTextCentered(m_note.c_str(), cx, 188.0f, 580.0f, 20.0f, Used() ? D2D1::ColorF(0.8f, 1.0f, 0.8f) : D2D1::ColorF(0.95f, 0.95f, 0.95f), 110.0f);
	for (int i = 0; i < 2; i++)
	{
		const URect r = BtnRect(i);
		const bool can = CanUse(i);
		const float y = (can && r.has(mp)) ? r.y - 4.0f : r.y;
		ui.text->DrawText((m_used[i] ? labels[i] + L"（済み）" : labels[i]).c_str(), r.x + 18.0f, y + 7.0f, 20.0f, can ? D2D1::ColorF(1, 1, 1) : D2D1::ColorF(0.4f, 0.4f, 0.4f));
		ui.text->DrawText(effs[i].c_str(), r.x + 22.0f, y + 33.0f, 14.0f, can ? D2D1::ColorF(1.0f, 0.85f, 0.45f) : D2D1::ColorF(0.4f, 0.4f, 0.4f));
	}
	ui.text->End();
	NextButton::Draw(ui, m_lastHoverKey);
}
