#include "EventArt.h"
#include <filesystem>
#include "TextureManager.h"
#include <algorithm>
#include <cmath>

static const float FOCUS = 0.285f;   // 主役の真ん中（絵の左からの割合）

static std::wstring Find(const std::string& name)
{
	if (name.empty()) return L"";
	const std::wstring base = L"Assets/Event/" + std::wstring(name.begin(), name.end());
	std::error_code ec;
	for (const wchar_t* ext : { L".jpg", L".png" })
		if (std::filesystem::exists(base + ext, ec)) return base + ext;
	return L"";
}

void EventArt::Load(const std::string& name, int layer)
{
	std::string use = name;
	std::wstring path = Find(use);
	if (path.empty()) { use = "layer" + std::to_string(layer < 1 ? 1 : layer > 3 ? 3 : layer); path = Find(use); }
	if (use == m_name) return;
	m_name = use;
	m_tex.Reset();
	m_path = path;   // 読むのは描く時（EnsureLoaded）
}

void EventArt::EnsureLoaded(const UiContext& ui) const
{
	if (m_path.empty() || !ui.gpu) return;
	m_tex.Load(*ui.gpu, m_path);
	m_path.clear();   // 読めなくても、毎フレーム読み直さない
}

void EventArt::DrawFull(UiContext& ui, float time, float dx, float dy) const
{
	EnsureLoaded(ui);
	TextureRef white = TextureManager::Get("white");
	const float w = (float)ui.screenW, h = (float)ui.screenH, top = UiContext::BarH();   // 上の帯には重ねない
	ui.sprite->DrawSprite(white, 0, top, w, h - top, 0.0f, XMFLOAT4(0.04f, 0.035f, 0.07f, 1.0f));
	const float z = 1.03f + 0.04f * (1.0f - expf(-time * 0.25f));   // 主役へゆっくり寄る（揺れても端が見えないよう、少し大きく描く）
	const float x0 = w * FOCUS * (1.0f - z) + dx, y0 = h * 0.55f * (1.0f - z) + dy;   // 絵の左上
	if (m_tex) ui.sprite->DrawSprite(m_tex.Get(), 0, top, w, h - top, 0.0f, XMFLOAT4(1, 1, 1, 1), XMFLOAT4(-x0 / (w * z), (top - y0) / (h * z), 1.0f / z, (h - top) / (h * z)));
	ui.sprite->DrawSprite(TextureManager::Get("event_shade"), 0, top, w, h - top);
}

void EventArt::DrawFramed(UiContext& ui, const URect& r) const
{
	EnsureLoaded(ui);
	if (!m_tex) return;
	const float s = 1040.0f / 1080.0f, uw = s * 9.0f / 16.0f;   // 高さのほとんどを使う正方形
	ui.sprite->DrawSprite(m_tex.Get(), r.x, r.y, r.w, r.h, 0.0f, XMFLOAT4(1, 1, 1, 1), XMFLOAT4((std::max)(0.0f, FOCUS - uw / 2.0f), 1.0f - s, uw, s));
}
