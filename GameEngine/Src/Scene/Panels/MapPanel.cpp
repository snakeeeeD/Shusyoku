#include "MapPanel.h"
#include "PlayerDataManager.h"
#include "FieldMap.h"
#include "FieldMapView.h"
#include "RelicManager.h"
#include "TextureManager.h"
#include "AssetPacks.h"
#include "UiWindow.h"
#include <algorithm>
#include <string>

static const float SHEET_W = 1120.0f, SHEET_H = 588.0f, EDGE = 32.0f;   // EDGE＝影のための余白（絵は画面の1.5倍）

URect MapPanel::SheetRect(const UiContext& ui) const
{
	return { (ui.screenW - SHEET_W) / 2.0f, 72.0f + RelicManager::BarExtraHeight(ui.screenW) + UiContext::TopPush(), SHEET_W, SHEET_H };   // レリックが2段なら下げる
}

bool MapPanel::HandleClick(UiContext& ui, int& col, int& row)
{
	if (m_pop.Animating() || !FieldMap::Exists() || !ui.input->GetMouseButtonTrigger(0)) return false;
	const FieldMapView::Grid grid = GridOf(SheetRect(ui));
	for (row = 0; row < FieldMap::ROWS; row++)
		for (col = 0; col < FieldMap::COLS; col++)
		{
			const XMFLOAT2 p = grid.Center(col, row);
			const URect rc = { p.x - grid.cell / 2.0f, p.y - grid.cell / 2.0f, grid.cell, grid.cell };
			if (FieldMap::CanMove(col, row) && rc.has(ui.input->GetMousePos())) return true;
		}
	return false;
}

void MapPanel::Draw(UiContext& ui, bool canTravel, const wchar_t* note)
{
	const int sw = ui.screenW, sh = ui.screenH;
	auto& pd = PlayerDataManager::GetData();
	TextureRef white = TextureManager::Get("white");
	const int layer = (std::max)(1, (std::min)(3, pd.layer));

	const int COLS = FieldMap::COLS, ROWS = FieldMap::ROWS;
	const bool haveMap = FieldMap::Exists();

	// 紙（破れた縁と影は絵に入っている）と、その上のマスの並び
	const URect sheet = SheetRect(ui);
	const FieldMapView::Grid grid = GridOf(sheet);
	const float BANNER_W = 320.0f, BANNER_H = 60.0f, bannerX = sw / 2.0f - BANNER_W / 2.0f, bannerY = sheet.y - 20.0f;   // 紙の上の縁に重ねる
	const FieldNodeType KEYS[] = { FieldNodeType::Battle, FieldNodeType::Elite, FieldNodeType::Boss, FieldNodeType::Rest, FieldNodeType::Shop, FieldNodeType::Event, FieldNodeType::Treasure };
	const int   KEY_N = (int)(sizeof(KEYS) / sizeof(KEYS[0]));
	const float KEY_X = sheet.x + 26.0f, KEY_Y = sheet.y + 150.0f, KEY_STEP = 44.0f, KEY_SIZE = 28.0f;

	const Point mp = ui.input->GetMousePos();
	FieldNodeType hover = FieldNodeType::Empty;
	float hoverX = 0.0f, hoverY = 0.0f;

	ui.sprite->Begin();
	ui.sprite->DrawSprite(white, 0, 0, (float)sw, (float)sh, 0.0f, XMFLOAT4(0.0f, 0.0f, 0.0f, 0.6f * m_pop.Grow()));
	m_pop.Begin(ui, sheet);
	const std::string sheetName = "map_sheet" + std::to_string(layer);      // 層ごとの紙
	TextureRef sheetTex = TextureManager::Get(sheetName);
	if (!sheetTex && AssetPacks::LoadArrived()) sheetTex = TextureManager::Get(sheetName);   // ブラウザ版：ボスに勝って次の層の紙が要る。届いていれば、ここで読み足す
	if (sheetTex) ui.sprite->DrawSprite(sheetTex, sheet.x - EDGE, sheet.y - EDGE, SHEET_W + EDGE * 2.0f, SHEET_H + EDGE * 2.0f);
	if (haveMap)
	{
		FieldMapView::DrawLinks(ui.sprite, grid, COLS, ROWS,
			[](int c, int r) { return FieldMap::TypeAt(c, r) != FieldNodeType::Empty; },
			[](int c, int r) { return FieldMap::IsPlayer(c, r) || FieldMap::Visited(c, r); });
		for (int r = 0; r < ROWS; r++)
			for (int c = 0; c < COLS; c++)
			{
				const FieldNodeType t = FieldMap::TypeAt(c, r);
				if (t == FieldNodeType::Empty) continue;
				const XMFLOAT2 p = grid.Center(c, r);
				const URect rc = { p.x - grid.cell / 2.0f, p.y - grid.cell / 2.0f, grid.cell, grid.cell };
				if (rc.has(mp)) { hover = t; hoverX = rc.x + rc.w + 8.0f; hoverY = rc.y; }
				const bool here = FieldMap::IsPlayer(c, r);
				const bool go = canTravel && FieldMap::CanMove(c, r);   // 押せる：点滅して脈動、ホバーで浮く
				float lift = 0.0f;
				if (go && !m_pop.Animating())
				{
					const std::string key = "map" + std::to_string(FieldMap::Index(c, r));
					lift = UiHover(rc.x, rc.y, rc.w, rc.h, mp, key.c_str(), m_lastHoverKey) ? 6.0f : 0.0f;
				}
				FieldMapView::DrawNode(ui.sprite, t, p.x, p.y - lift, grid.cell * (go ? FieldMapView::BlinkScale(ui.time) : 1.0f),
					go ? FieldMapView::BlinkColor(t, FieldMap::Visited(c, r), ui.time) : FieldMapView::NodeColor(t, FieldMap::Visited(c, r), here), here);
			}
	}
	// 記号の説明（紙の絵が濃い所でも読めるよう、明るい紙の札を敷く）
	const URect tag = { KEY_X - 10.0f, KEY_Y - 12.0f, 136.0f, KEY_N * KEY_STEP - (KEY_STEP - KEY_SIZE) + 24.0f };
	ui.sprite->DrawSprite(white, tag.x - 1.5f, tag.y - 1.5f, tag.w + 3.0f, tag.h + 3.0f, 0.0f, XMFLOAT4(0.30f, 0.19f, 0.10f, 0.75f));
	ui.sprite->DrawSprite(white, tag.x, tag.y, tag.w, tag.h, 0.0f, XMFLOAT4(0.90f, 0.81f, 0.63f, 1.0f));
	for (int i = 0; i < KEY_N; i++)
	{
		const URect rc = { KEY_X, KEY_Y + i * KEY_STEP, 110.0f, KEY_SIZE };
		if (rc.has(mp)) { hover = KEYS[i]; hoverX = rc.x + rc.w + 8.0f; hoverY = rc.y - 14.0f; }
		FieldMapView::DrawNode(ui.sprite, KEYS[i], rc.x + KEY_SIZE / 2.0f, rc.y + KEY_SIZE / 2.0f, KEY_SIZE, FieldMapView::NodeColor(KEYS[i], false, false), false);
	}
	const float noteW = (note && note[0]) ? ui.text->Measure(note, 16.0f).width + 32.0f : 0.0f;   // 進めない理由（下の縁の札）
	const URect noteRc = { sw / 2.0f - noteW / 2.0f, sheet.y + SHEET_H - 36.0f, noteW, 28.0f };
	if (noteW > 0.0f)
	{
		ui.sprite->DrawSprite(white, noteRc.x - 1.5f, noteRc.y - 1.5f, noteRc.w + 3.0f, noteRc.h + 3.0f, 0.0f, XMFLOAT4(0.30f, 0.19f, 0.10f, 0.75f));
		ui.sprite->DrawSprite(white, noteRc.x, noteRc.y, noteRc.w, noteRc.h, 0.0f, XMFLOAT4(0.90f, 0.81f, 0.63f, 1.0f));
	}
	ui.sprite->DrawSprite(TextureManager::Get("ui_banner"), bannerX, bannerY, BANNER_W, BANNER_H);
	ui.sprite->End();

	ui.text->Begin();
	{
		TextRenderer::RoleScope heading(*ui.text, FontRole::Heading);
		ui.text->DrawOutlinedTextCentered((L"第" + std::to_wstring(layer) + L"層の地図").c_str(), sw / 2.0f, bannerY, BANNER_W, BANNER_H, 24.0f,
			Rgba(1.0f, 0.95f, 0.8f), Rgba(0.25f, 0.04f, 0.06f), 3.0f);
	}
	const Rgba INK(0.20f, 0.12f, 0.07f);
	for (int i = 0; i < KEY_N; i++)
		ui.text->DrawString(NodeDisplayName(KEYS[i]), KEY_X + KEY_SIZE + 8.0f, KEY_Y + i * KEY_STEP + 3.0f, 16.0f, INK);
	if (noteW > 0.0f) ui.text->DrawTextInRect(note, noteRc.x, noteRc.y, noteRc.w, noteRc.h, 16.0f, INK);
	if (!haveMap)
		ui.text->DrawTextCentered(L"まだマップがない", sw / 2.0f, sheet.y + SHEET_H / 2.0f, 400.0f, 22.0f, INK);
	if (!sheetTex)   // 紙の絵がまだ届いていない（ブラウザ版）
		ui.text->DrawTextCentered(L"読み込み中…", sw / 2.0f, sheet.y + SHEET_H - 40.0f, 400.0f, 20.0f, Rgba(0.85f, 0.85f, 0.85f));
	ui.text->End();
	m_pop.End(ui);

	// ホバーでマスの説明（フィールドの凡例と同じ内容）
	if (hover != FieldNodeType::Empty && !m_pop.Animating())
	{
		const float tw = 320.0f, th = 56.0f;
		const float tx = (std::min)(hoverX, sw - 8.0f - tw), ty = (std::min)(hoverY, sh - 8.0f - th);   // 右端・下端で寄せる
		ui.sprite->Begin();
		UiWindow::Draw(ui.sprite, white, tx, ty, tw, th);
		ui.sprite->End();
		ui.text->Begin();
		ui.text->DrawString(NodeDisplayName(hover), tx + 12.0f, ty + 8.0f, 18.0f, Rgba(1, 0.9f, 0.6f));
		ui.text->DrawString(NodeDesc(hover), tx + 12.0f, ty + 32.0f, 14.0f, Rgba(0.95f, 0.95f, 0.95f));
		ui.text->End();
	}
}
