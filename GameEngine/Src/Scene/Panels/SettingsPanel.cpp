#include "SettingsPanel.h"
#include "Settings.h"
#include "TextureManager.h"
#include "UiWindow.h"
#include "Audio.h"
#include <algorithm>
#include <string>

// カメラの傾きの見せ方（CameraTilt の並び）
static const wchar_t* TILT_LABELS[] = { L"即切り替え", L"少し余裕", L"しっかり余裕", L"傾けたまま", L"傾けない" };
static const wchar_t* TILT_HELP[] = {
	L"カードを使うと、すぐ斜めに戻る。",
	L"使ってから少し待って戻る。続けて使う間は真上のまま。",
	L"演出が終わって1秒たってから戻る。カメラの動きが一番少ない。",
	L"いつも斜め。狙う時も角度を変えない。",
	L"いつも真上から。角度を変えない。",
};
// フレームレートの上限（FrameLimit の並び）
static const wchar_t* FPS_LABELS[] = { L"60", L"120", L"無制限" };
// 光の演出（LightFx の並び）
static const wchar_t* LIGHT_LABELS[] = { L"強", L"弱", L"オフ" };

void SettingsPanel::Open(bool canReturnToTitle, const URect& from, bool flip)
{
	m_open = true; m_canTitle = canReturnToTitle; m_confirm = 0; m_dragSlider = -1;
	m_pop.Open(from, flip);
}

void SettingsPanel::Close()
{
	m_confirm = 0;
	m_dragSlider = -1;
	Settings::Save();
	m_pop.Close();   // 縮みきったら閉じる（Update）
}

// 窓の各部の位置（描画とクリックで共有）
SettingsPanel::Layout SettingsPanel::MakeLayout(const UiContext& ui) const
{
	Layout u{};
	float pw = 440.0f, ph = m_canTitle ? 606.0f : 564.0f;   // 「タイトルに戻る」の分だけ縦に伸ばす
	float px = (ui.screenW - pw) / 2.0f, py = (ui.screenH - ph) / 2.0f;
	u.panel = { px, py, pw, ph };
	u.disp = { px + 180.0f, py + 54.0f, 200.0f, 34.0f };
	u.bgmTrack = { px + 180.0f, py + 120.0f, 200.0f, 14.0f };
	u.seTrack = { px + 180.0f, py + 168.0f, 200.0f, 14.0f };
	u.shake = { px + 180.0f, py + 208.0f, 120.0f, 34.0f };
	u.aimCam = { px + 180.0f, py + 250.0f, 120.0f, 34.0f };
	u.tilt = { px + 180.0f, py + 292.0f, 200.0f, 34.0f };
	u.fps = { px + 180.0f, py + 334.0f, 200.0f, 34.0f };
	u.light = { px + 180.0f, py + 376.0f, 200.0f, 34.0f };
	float by = py + 418.0f;
	u.glossary = { px + pw / 2.0f - 90.0f, by, 180.0f, 34.0f }; by += 42.0f;   // 用語集
	if (m_canTitle) { u.title = { px + pw / 2.0f - 90.0f, by, 180.0f, 34.0f }; by += 42.0f; }   // タイトルに戻る
	else            u.title = { -1000.0f, -1000.0f, 0.0f, 0.0f };                             // 画面外（押せない）
	u.gameEnd = { px + pw / 2.0f - 90.0f, by, 180.0f, 34.0f };
	u.close = { px + pw / 2.0f - 70.0f, py + ph - 52.0f, 140.0f, 38.0f };
	// 確認ダイアログ（はい/いいえ）
	float cw = 360.0f, ch = 170.0f;
	float ccx = (ui.screenW - cw) / 2.0f, ccy = (ui.screenH - ch) / 2.0f;
	u.cfmPanel = { ccx, ccy, cw, ch };
	u.cfmYes = { ccx + 40.0f, ccy + ch - 60.0f, 120.0f, 40.0f };
	u.cfmNo = { ccx + cw - 160.0f, ccy + ch - 60.0f, 120.0f, 40.0f };
	return u;
}

SettingsPanel::Action SettingsPanel::HandleInput(UiContext& ui)
{
	if (m_pop.Animating()) return Action::None;
	POINT m = ui.input->GetMousePos();
	bool click = ui.input->GetMouseButtonTrigger(0);
	Layout su = MakeLayout(ui);

	// 確認ダイアログ表示中は はい/いいえ だけ受け付ける
	if (m_confirm != 0)
	{
		if (click)
		{
			if (su.cfmYes.has(m))
			{
				Audio::PlaySE("Assets/Sound/se/click.mp3");
				if (m_confirm == 1) { m_confirm = 0; return Action::Quit; }
				if (m_confirm == 2) { Close(); return Action::ReturnToTitle; }
				m_confirm = 0;
			}
			else if (su.cfmNo.has(m)) { Audio::PlaySE("Assets/Sound/se/click.mp3"); m_confirm = 0; }
		}
		return Action::None;
	}
	auto& s = Settings::Get();
	if (ui.input->GetMouseButtonTrigger(0))
	{
		URect bt = su.bgmTrack; bt.y -= 8; bt.h += 16;   // 掴みやすく
		URect st = su.seTrack;  st.y -= 8; st.h += 16;
		if (bt.has(m)) m_dragSlider = 0; else if (st.has(m)) m_dragSlider = 1;
	}
	if (ui.input->GetMouseButtonRelease(0)) { if (m_dragSlider != -1) Settings::Save(); m_dragSlider = -1; }
	if (m_dragSlider == 0 || m_dragSlider == 1)
	{
		const URect& t = (m_dragSlider == 0) ? su.bgmTrack : su.seTrack;
		float v = (m.x - t.x) / t.w; if (v < 0) v = 0; if (v > 1) v = 1;
		if (m_dragSlider == 0) { s.bgmVolume = v; Audio::SetBgmVolume(v); }
		else { s.seVolume = v;  Audio::SetSeMasterVolume(v); }
	}
	if (click)
	{
		if (su.disp.has(m))
		{
			DisplayMode nx = (s.displayMode == DisplayMode::Borderless) ? DisplayMode::Windowed : DisplayMode::Borderless;
			SetDisplayMode(nx); Audio::PlaySE("Assets/Sound/se/click.mp3");
		}
		else if (su.shake.has(m)) { s.screenShake = !s.screenShake; Settings::Save(); Audio::PlaySE("Assets/Sound/se/click.mp3"); }
		else if (su.aimCam.has(m)) { s.aimCamera = !s.aimCamera; Settings::Save(); Audio::PlaySE("Assets/Sound/se/click.mp3"); }
		else if (su.tilt.has(m)) { s.cameraTilt = (CameraTilt)(((int)s.cameraTilt + 1) % 5); Settings::Save(); Audio::PlaySE("Assets/Sound/se/click.mp3"); }
		else if (su.fps.has(m)) { s.frameLimit = (FrameLimit)(((int)s.frameLimit + 1) % 3); Settings::Save(); Audio::PlaySE("Assets/Sound/se/click.mp3"); }
		else if (su.light.has(m)) { s.lightFx = (LightFx)(((int)s.lightFx + 1) % 3); Settings::Save(); Audio::PlaySE("Assets/Sound/se/click.mp3"); }
		else if (su.glossary.has(m)) { Audio::PlaySE("Assets/Sound/se/click.mp3"); return Action::OpenGlossary; }
		else if (m_canTitle && su.title.has(m)) { Audio::PlaySE("Assets/Sound/se/click.mp3"); m_confirm = 2; }
		else if (su.gameEnd.has(m)) { Audio::PlaySE("Assets/Sound/se/click.mp3"); m_confirm = 1; }
		else if (su.close.has(m) || !su.panel.has(m)) { Close(); Audio::PlaySE("Assets/Sound/se/click.mp3"); }
	}
	return Action::None;
}

void SettingsPanel::Draw(UiContext& ui)
{
	ID3D11ShaderResourceView* white = TextureManager::Get("white");
	Layout u = MakeLayout(ui);
	// 描く位置はホバーで少し持ち上げる（判定と色は元の u のまま）
	Layout d = u;
	for (URect* r : { &d.disp, &d.shake, &d.aimCam, &d.tilt, &d.fps, &d.light, &d.glossary, &d.title, &d.gameEnd, &d.close, &d.cfmYes, &d.cfmNo })
		*r = ui.Lifted(*r);
	POINT mp = ui.input->GetMousePos();
	auto& s = Settings::Get();

	ui.sprite->Begin();
	ui.sprite->DrawSprite(white, 0, 0, (float)ui.screenW, (float)ui.screenH, 0.0f, XMFLOAT4(0, 0, 0, 0.6f * m_pop.Grow())); // 暗幕
	m_pop.Begin(ui, u.panel);
	UiWindow::Draw(ui.sprite, white, u.panel.x, u.panel.y, u.panel.w, u.panel.h);

	UiWindow::Button(ui.sprite, white, d.disp.x, d.disp.y, d.disp.w, d.disp.h,
		u.disp.has(mp) ? XMFLOAT4(0.35f, 0.5f, 0.7f, 1) : XMFLOAT4(0.25f, 0.28f, 0.4f, 1));

	auto slider = [&](const URect& t, float val) {
		ui.sprite->DrawSprite(white, t.x, t.y, t.w, t.h, 0.0f, XMFLOAT4(0.15f, 0.15f, 0.2f, 1));      // 溝
		ui.sprite->DrawSprite(white, t.x, t.y, t.w * val, t.h, 0.0f, XMFLOAT4(0.3f, 0.6f, 0.9f, 1));  // 塗り
		ui.sprite->DrawSprite(white, t.x + t.w * val - 5.0f, t.y - 5.0f, 10.0f, t.h + 10.0f, 0.0f, XMFLOAT4(0.9f, 0.9f, 1.0f, 1)); // つまみ
		};
	slider(u.bgmTrack, s.bgmVolume);
	slider(u.seTrack, s.seVolume);

	UiWindow::Button(ui.sprite, white, d.shake.x, d.shake.y, d.shake.w, d.shake.h,
		s.screenShake ? XMFLOAT4(0.3f, 0.55f, 0.3f, 1) : XMFLOAT4(0.45f, 0.3f, 0.3f, 1));
	UiWindow::Button(ui.sprite, white, d.aimCam.x, d.aimCam.y, d.aimCam.w, d.aimCam.h,
		s.aimCamera ? XMFLOAT4(0.3f, 0.55f, 0.3f, 1) : XMFLOAT4(0.45f, 0.3f, 0.3f, 1));
	UiWindow::Button(ui.sprite, white, d.tilt.x, d.tilt.y, d.tilt.w, d.tilt.h,
		u.tilt.has(mp) ? XMFLOAT4(0.35f, 0.5f, 0.7f, 1) : XMFLOAT4(0.25f, 0.28f, 0.4f, 1));
	UiWindow::Button(ui.sprite, white, d.fps.x, d.fps.y, d.fps.w, d.fps.h,
		u.fps.has(mp) ? XMFLOAT4(0.35f, 0.5f, 0.7f, 1) : XMFLOAT4(0.25f, 0.28f, 0.4f, 1));
	UiWindow::Button(ui.sprite, white, d.light.x, d.light.y, d.light.w, d.light.h,
		u.light.has(mp) ? XMFLOAT4(0.35f, 0.5f, 0.7f, 1) : XMFLOAT4(0.25f, 0.28f, 0.4f, 1));
	UiWindow::Button(ui.sprite, white, d.glossary.x, d.glossary.y, d.glossary.w, d.glossary.h,
		u.glossary.has(mp) ? XMFLOAT4(0.55f, 0.45f, 0.25f, 1) : XMFLOAT4(0.4f, 0.33f, 0.2f, 1));
	UiWindow::Button(ui.sprite, white, d.title.x, d.title.y, d.title.w, d.title.h,
		u.title.has(mp) ? XMFLOAT4(0.35f, 0.5f, 0.7f, 1) : XMFLOAT4(0.25f, 0.28f, 0.4f, 1));
	UiWindow::Button(ui.sprite, white, d.gameEnd.x, d.gameEnd.y, d.gameEnd.w, d.gameEnd.h,
		u.gameEnd.has(mp) ? XMFLOAT4(0.75f, 0.30f, 0.30f, 1) : XMFLOAT4(0.50f, 0.24f, 0.24f, 1));
	UiWindow::Button(ui.sprite, white, d.close.x, d.close.y, d.close.w, d.close.h,
		u.close.has(mp) ? XMFLOAT4(0.5f, 0.35f, 0.35f, 1) : XMFLOAT4(0.35f, 0.25f, 0.25f, 1));
	ui.sprite->End();

	ui.text->Begin();
	// 文字はボタンの枠の中央に（手打ちのオフセットだと文字の幅でずれる）
	auto inBtn = [&](const wchar_t* t, const URect& r, float size, D2D1_COLOR_F c) {
		ui.text->DrawTextCentered(t, r.x + r.w / 2.0f, r.y, r.w, size, c, r.h);
		};
	// 左の項目名は左揃えのまま、その行の縦の中央に
	auto rowLabel = [&](const wchar_t* t, const URect& row, float size) {
		float cy = row.y + row.h / 2.0f;
		float maxW = row.x - (u.panel.x + 40.0f) - 12.0f;            // ボタンの手前まで
		float w = ui.text->Measure(t, size, FontRole::Body).width;
		if (w > maxW) size *= maxW / w;                               // 入りきらない時だけ縮める
		ui.text->DrawText(t, u.panel.x + 40.0f, cy - size * 0.62f, size, D2D1::ColorF(1, 1, 1));
		};
	const D2D1_COLOR_F W = D2D1::ColorF(1, 1, 1);

	inBtn(L"設定", { u.panel.x, u.panel.y + 10.0f, u.panel.w, 36.0f }, 26, D2D1::ColorF(1, 0.9f, 0.6f));

	rowLabel(L"表示", u.disp, 20);
	inBtn(s.displayMode == DisplayMode::Borderless ? L"全画面" : L"ウィンドウ", d.disp, 20, W);
	rowLabel(L"BGM", u.bgmTrack, 20);
	rowLabel(L"SE", u.seTrack, 20);
	rowLabel(L"画面シェイク", u.shake, 18);
	inBtn(s.screenShake ? L"ON" : L"OFF", d.shake, 20, W);
	rowLabel(L"移動のカメラ追従", u.aimCam, 18);
	inBtn(s.aimCamera ? L"ON" : L"OFF", d.aimCam, 20, W);
	rowLabel(L"カメラの傾き", u.tilt, 18);
	inBtn(TILT_LABELS[(int)s.cameraTilt], d.tilt, 20, W);
	rowLabel(L"フレームレート", u.fps, 18);
	inBtn(FPS_LABELS[(int)s.frameLimit], d.fps, 20, W);
	rowLabel(L"光の演出", u.light, 18);
	inBtn(LIGHT_LABELS[(int)s.lightFx], d.light, 20, W);
	inBtn(L"用語集", d.glossary, 20, W);
	inBtn(L"タイトルに戻る", d.title, 20, W);
	inBtn(L"ゲーム終了", d.gameEnd, 20, D2D1::ColorF(1, 0.9f, 0.9f));
	inBtn(L"閉じる", d.close, 20, W);

	// 音量の%（つまみの右、行の縦の中央）
	wchar_t b[16];
	auto pct = [&](float v, const URect& t) {
		swprintf_s(b, L"%d%%", (int)(v * 100 + 0.5f));
		ui.text->DrawText(b, t.x + t.w + 14.0f, t.y + t.h / 2.0f - 16 * 0.62f, 16, D2D1::ColorF(0.8f, 0.9f, 1));
		};
	pct(s.bgmVolume, u.bgmTrack);
	pct(s.seVolume, u.seTrack);
	ui.text->End();
	m_pop.End(ui);
	if (m_confirm == 0 && !m_pop.Animating()) DrawRowHelp(ui, u);

	if (m_confirm != 0)
	{
		ui.sprite->Begin();
		ui.sprite->DrawSprite(white, 0, 0, (float)ui.screenW, (float)ui.screenH, 0.0f, XMFLOAT4(0, 0, 0, 0.5f));
		UiWindow::Draw(ui.sprite, white, u.cfmPanel.x, u.cfmPanel.y, u.cfmPanel.w, u.cfmPanel.h);
		UiWindow::Button(ui.sprite, white, d.cfmYes.x, d.cfmYes.y, d.cfmYes.w, d.cfmYes.h,
			u.cfmYes.has(mp) ? XMFLOAT4(0.75f, 0.30f, 0.30f, 1) : XMFLOAT4(0.50f, 0.24f, 0.24f, 1));
		UiWindow::Button(ui.sprite, white, d.cfmNo.x, d.cfmNo.y, d.cfmNo.w, d.cfmNo.h,
			u.cfmNo.has(mp) ? XMFLOAT4(0.35f, 0.45f, 0.6f, 1) : XMFLOAT4(0.25f, 0.30f, 0.42f, 1));
		ui.sprite->End();

		ui.text->Begin();
		const wchar_t* msg = (m_confirm == 1) ? L"ゲームを終了しますか？" : L"タイトルに戻りますか？";
		ui.text->DrawTextCentered(msg, u.cfmPanel.x + u.cfmPanel.w / 2.0f, u.cfmPanel.y + 30.0f, u.cfmPanel.w, 22, D2D1::ColorF(1, 1, 1), 50.0f);
		ui.text->DrawTextCentered(L"はい", d.cfmYes.x + d.cfmYes.w / 2.0f, d.cfmYes.y, d.cfmYes.w, 20, D2D1::ColorF(1, 0.9f, 0.9f), d.cfmYes.h);
		ui.text->DrawTextCentered(L"いいえ", d.cfmNo.x + d.cfmNo.w / 2.0f, d.cfmNo.y, d.cfmNo.w, 20, D2D1::ColorF(1, 1, 1), d.cfmNo.h);
		ui.text->End();
	}
}

// 行の説明：項目名かボタンにマウスを乗せると、窓の右に出す。説明を足す時は表に1行
void SettingsPanel::DrawRowHelp(UiContext& ui, const Layout& u) const
{
	const auto& s = Settings::Get();
	const int ti = (int)s.cameraTilt;
	const std::wstring tilt = std::wstring(L"眺める時は斜めから見て奥行きを出し、カードを選ぶと真上から見て、マスを狙いやすくする。\n\n今：")
		+ TILT_LABELS[ti] + L"\n" + TILT_HELP[ti];
	const struct { const URect& row; const wchar_t* title; std::wstring desc; } HELP[] = {
		{ u.shake,  L"画面シェイク",     L"攻撃が当たった時などに、画面を揺らす。" },
		{ u.aimCam, L"移動のカメラ追従", L"カードでマスを選んでいる間、カメラが自動で追従する。" },
		{ u.tilt,   L"カメラの傾き",     tilt },
		{ u.fps,    L"フレームレート",   L"1秒に絵を描く回数の上限。\n\n60：おすすめ。ノートPCでもコマの間隔がそろって、なめらかに見える。\n120：速いGPU向け。\n無制限：描けるだけ描く。コマの間隔がばらついて、かくついて見えることがある。" },
		{ u.light,  L"光の演出",         L"光のにじみ・光る攻撃・漂う光の粒・光の筋・雲の影など、戦闘の画面の仕上げ。\n\n強：おすすめ。\n弱：にじみと空気の演出をうすく。\nオフ：仕上げをしない。一番軽い（内蔵GPUのノートPC向け）。" },
	};
	const POINT mp = ui.input->GetMousePos();
	for (auto& h : HELP)
	{
		const URect row = { u.panel.x + 30.0f, h.row.y, h.row.x + h.row.w - (u.panel.x + 30.0f), h.row.h };   // 項目名からボタンの右端まで
		if (!row.has(mp)) continue;
		const float W = 340.0f, PAD = 14.0f, TITLE = 20.0f, BODY = 15.0f;
		const float bodyH = ui.text->Measure(h.desc.c_str(), BODY, FontRole::Body, W - PAD * 2.0f).height;
		const float H = PAD + TITLE + 10.0f + bodyH + PAD;
		const float x = u.panel.x + u.panel.w + 12.0f;
		const float y = (std::min)(h.row.y - 8.0f, ui.screenH - 8.0f - H);   // 下端で寄せる
		ui.sprite->Begin();
		UiWindow::Draw(ui.sprite, TextureManager::Get("white"), x, y, W, H);
		ui.sprite->End();
		ui.text->Begin();
		ui.text->DrawText(h.title, x + PAD, y + PAD - 2.0f, TITLE, D2D1::ColorF(1.0f, 0.9f, 0.6f));
		ui.text->DrawTextBox(h.desc.c_str(), x + PAD, y + PAD + TITLE + 10.0f, W - PAD * 2.0f, BODY, D2D1::ColorF(0.95f, 0.95f, 0.95f));
		ui.text->End();
		return;
	}
}
