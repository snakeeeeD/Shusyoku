#include "PanelPop.h"
#include <algorithm>
#include <cmath>

float PanelPop::FlipTime() const { return m_flip ? 0.12f : 0.0f; }    // 裏面が見えてくる（秒）
float PanelPop::GrowTime() const { return m_flip ? 0.30f : 0.22f; }   // 窓の大きさまで広がる（秒）。ゲーム中は何度も開くので短く

void PanelPop::Open(const URect& from, bool flip)
{
	m_on = true; m_closing = false; m_flip = flip;
	m_from = from; m_t = 0.0f;
}

bool PanelPop::Close()
{
	m_closing = m_on;
	return m_on;
}

bool PanelPop::Update(float dt)
{
	if (!m_on) return false;
	m_t = (std::min)(m_t + (m_closing ? -dt : dt), FlipTime() + GrowTime());
	if (!m_closing || m_t > 0.0f) return false;
	Reset();   // 縮みきった
	return true;
}

bool PanelPop::Animating() const { return m_on && (m_closing || m_t < FlipTime() + GrowTime()); }

float PanelPop::Grow() const
{
	return Animating() ? (std::max)(0.0f, (std::min)(1.0f, (m_t - FlipTime()) / GrowTime())) : 1.0f;
}

void PanelPop::Begin(UiContext& ui, const URect& panel) const
{
	if (!Animating()) return;
	const float q = Grow();
	const float over = m_flip ? 1.4f : 1.0f;                                                  // 行きすぎる強さ（大きい窓は控えめ）
	const float e = m_closing ? q * q * (3.0f - 2.0f * q)                                     // 閉じる：なめらかに縮む
		: 1.0f + (over + 1.0f) * (q - 1) * (q - 1) * (q - 1) + over * (q - 1) * (q - 1);      // 開く：少し行きすぎて戻る
	const float flip = (m_t < FlipTime()) ? sinf(m_t / FlipTime() * 1.5708f) : 1.0f;          // 裏面が見えてくる（横幅 0→1）
	const float sx = (m_from.w + (panel.w - m_from.w) * e) / panel.w * flip, sy = (m_from.h + (panel.h - m_from.h) * e) / panel.h;

	// 窓の真ん中が、from の真ん中から動いてくるように、伸び縮みの中心を決める
	const float px = panel.x + panel.w / 2, py = panel.y + panel.h / 2;
	const float tx = m_from.x + m_from.w / 2 + (px - m_from.x - m_from.w / 2) * e, ty = m_from.y + m_from.h / 2 + (py - m_from.y - m_from.h / 2) * e;
	const float cx = (fabsf(1.0f - sx) < 0.002f) ? px : (tx - sx * px) / (1.0f - sx), cy = (fabsf(1.0f - sy) < 0.002f) ? py : (ty - sy * py) / (1.0f - sy);
	ui.sprite->SetStretch(cx, cy, sx, sy); ui.text->SetStretch(cx, cy, sx, sy);
}

void PanelPop::End(UiContext& ui) const { ui.sprite->ClearStretch(); ui.text->ClearStretch(); }
