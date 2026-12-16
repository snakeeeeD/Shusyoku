#include "input.h"
#include <SDL3/SDL.h>
#include <iterator>

int Input::s_wheelDelta = 0;
Input::Finger Input::s_fingers[Input::MAX_FINGERS] = {};
int  Input::s_fingerCount = 0;
bool Input::s_touchLast = false;

void Input::OnFingerDown(unsigned long long id, float x, float y)
{
	s_touchLast = true;
	for (int i = 0; i < s_fingerCount; i++)
		if (s_fingers[i].id == id) { s_fingers[i].x = x; s_fingers[i].y = y; return; }   // 動いた
	if (s_fingerCount < MAX_FINGERS) s_fingers[s_fingerCount++] = { id, x, y };      // 新しく下ろした（6本目からは数えない）
}

void Input::OnFingerUp(unsigned long long id)
{
	for (int i = 0; i < s_fingerCount; i++)
		if (s_fingers[i].id == id)
		{
			for (int k = i + 1; k < s_fingerCount; k++) s_fingers[k - 1] = s_fingers[k];   // 触れた順を保つ
			s_fingerCount--;
			return;
		}
}

// Key の並びと同じ順に、SDL3 のキーの番号（キーボードの物理的な位置）
static const SDL_Scancode KEY_CODES[] = {
	SDL_SCANCODE_ESCAPE,
	SDL_SCANCODE_BACKSPACE,
	SDL_SCANCODE_F3,
	SDL_SCANCODE_F4,
	SDL_SCANCODE_F7,
	SDL_SCANCODE_F8,
};
static_assert(std::size(KEY_CODES) == (size_t)Key::Count, "Key と KEY_CODES の数が違う");

// マウスが乗っている窓の大きさ（マウスの座標と同じ数え方）。窓の外なら false
static bool MouseWindow(SDL_Window*& w, int& ww, int& wh)
{
	w = SDL_GetMouseFocus();
	if (!w) return false;
	SDL_GetWindowSize(w, &ww, &wh);
	return ww > 0 && wh > 0;   // 最小化中は 0（ゼロ割を避ける）
}

void Input::Update()
{
	m_currentWheelDelta = s_wheelDelta;
	s_wheelDelta = 0;

	// キーボード（SDL3 が知らせを受けて覚えている状態を読む）
	const bool* keys = SDL_GetKeyboardState(nullptr);
	for (int i = 0; i < (int)Key::Count; i++)
	{
		m_keyOld[i] = m_key[i];
		m_key[i] = keys[KEY_CODES[i]];
	}

	for (int i = 0; i < 3; i++)
		mouseState_old[i] = mouseState[i];

	const SDL_MouseButtonFlags buttons = SDL_GetMouseState(nullptr, nullptr);
	mouseState[0] = (buttons & SDL_BUTTON_LMASK) != 0;
	mouseState[1] = (buttons & SDL_BUTTON_RMASK) != 0;
	mouseState[2] = (buttons & SDL_BUTTON_MMASK) != 0;
	if (!CursorInside())                       // 窓外/非フォーカスは押されてない扱い
		mouseState[0] = mouseState[1] = mouseState[2] = false;

	// 指
	m_touch = s_touchLast;
	m_fingerCountOld = m_fingerCount;
	m_fingerCount = s_fingerCount;
	for (int i = 0; i < m_fingerCount; i++)
		m_fingers[i] = { (int)(s_fingers[i].x * 1280.0f), (int)(s_fingers[i].y * 720.0f) };
}

//キー入力
bool Input::GetKeyPress(Key key) const //プレス
{
	return m_key[(int)key];
}
bool Input::GetKeyTrigger(Key key) const //トリガー
{
	return m_key[(int)key] && !m_keyOld[(int)key];
}
bool Input::GetKeyRelease(Key key) const //リリース
{
	return !m_key[(int)key] && m_keyOld[(int)key];
}
bool Input::IsKeyDown(Key key)
{
	return SDL_GetKeyboardState(nullptr)[KEY_CODES[(int)key]];
}

Point Input::GetMousePos() const
{
	if (m_away) return { -10000, -10000 };
	SDL_Window* w; int ww, wh;
	if (!MouseWindow(w, ww, wh)) return { -1, -1 };   // 窓外（最小化中も）は「どのUIにも当たらない」値に
	float x, y;
	SDL_GetMouseState(&x, &y);   // 窓の左上からの位置
	if (x < 0 || y < 0 || x >= ww || y >= wh)   // 押したまま窓の外へ出た時（SDL3 は窓の外の位置も返す）
		return { -1, -1 };

	// 1280x720 基準に変換
	return { (int)(x * 1280.0f / ww), (int)(y * 720.0f / wh) };
}

bool Input::GetMouseButtonPress(int button)
{
	return CursorInside() && mouseState[button];
}

bool Input::GetMouseButtonTrigger(int button)
{
	return mouseState[button] && !mouseState_old[button];
}

bool Input::GetMouseButtonRelease(int button)
{
	return !mouseState[button] && mouseState_old[button];
}

void Input::MoveMouseBy(float dx, float dy)
{
	SDL_Window* w; int ww, wh;
	if (!MouseWindow(w, ww, wh)) return;
	// 1280x720 基準の量を実ピクセルに直してから貯める（切り捨ての往復をしない）
	m_moveRemX += dx * ww / 1280.0f;
	m_moveRemY += dy * wh / 720.0f;
	const int mx = (int)m_moveRemX, my = (int)m_moveRemY;
	m_moveRemX -= mx;
	m_moveRemY -= my;
	if (mx == 0 && my == 0) return;

	float x, y;
	SDL_GetMouseState(&x, &y);
	SDL_WarpMouseInWindow(w, x + mx, y + my);
}

bool Input::CursorInside() const
{
	SDL_Window* w = SDL_GetKeyboardFocus();
	if (!w || SDL_GetMouseFocus() != w) return false;   // 非フォーカス・別の窓の上は無視
	int ww, wh;
	SDL_GetWindowSize(w, &ww, &wh);
	float x, y;
	SDL_GetMouseState(&x, &y);
	return x >= 0 && y >= 0 && x < ww && y < wh;
}
