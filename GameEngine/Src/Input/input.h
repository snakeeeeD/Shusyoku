#pragma once
#include <Windows.h>   // POINT・HWND（段階2c で自分の型に替える）

// キーの名前。ゲームで使うキーだけを並べる（増やす時は、ここと input.cpp の KEY_CODES に1行ずつ）
// 中身（SDL3 のキーの番号）は input.cpp だけが知っている。ゲーム側は SDL も Windows も知らない
enum class Key
{
	Escape,      // 用語集を閉じる
	Backspace,   // 用語集で1つ前に戻る
	F3,          // 重さの計測を出す
	F4,          // 文字の描き方を切り替える（見比べ）
	F8,          // その場フィードバックのマーカー
	Count
};

// キーとマウスの状態。毎フレーム Update で読み直す（中身は SDL3）
// 場面ごとに1つずつ持つ。押し始め・離した瞬間は、この Input の前回の Update と比べる
class Input {
private:
	bool m_key[(int)Key::Count] = {};
	bool m_keyOld[(int)Key::Count] = {};

	static int s_wheelDelta;   // main.cpp が SDL3 のホイールの知らせから書き込む

	bool mouseState[3] = {};       // 0＝左, 1＝右, 2＝真ん中
	bool mouseState_old[3] = {};

	bool m_away = false;

	bool CursorInside() const;   // カーソルが自窓の中＆自窓がフォーカスされている時だけ true

	float m_moveRemX = 0.0f, m_moveRemY = 0.0f;   // MoveMouseBy の、1px 未満の端数（実ピクセル）

public:
	void Update(); //更新

	//キー入力
	bool GetKeyPress(Key key) const;     //プレス(押している間ずっと)
	bool GetKeyTrigger(Key key) const;   //トリガー(押し始めた時)
	bool GetKeyRelease(Key key) const;   //リリース(押し終わった時)
	static bool IsKeyDown(Key key);      // 今押しているか（Input を持たない所用。前回との比べは呼ぶ側で）

	//マウス
	POINT GetMousePos() const;   // 1280x720 基準。窓の外は (-1, -1)
	void SetAway(bool away) { m_away = away; }   // true の間、マウスはどこにも乗っていない扱い（後ろの窓を反応させない）
	bool GetMouseButtonPress(int button);
	bool GetMouseButtonTrigger(int button);	//クリックした瞬間
	bool GetMouseButtonRelease(int button); //離した瞬間
	void MoveMouseBy(float dx, float dy);   // 1280x720 基準の量だけカーソルをずらす（端数は貯めて次に回す。ブラウザでは動かせない＝段階6で考える）

	// マウスホイール
	static void SetWheelDelta(int delta) { s_wheelDelta += delta; }
	static int  GetPendingWheel() { return s_wheelDelta; }
	static void ClearWheel() { s_wheelDelta = 0; }
	int GetMouseWheelDelta() const { return m_currentWheelDelta; }
	int m_currentWheelDelta = 0;

	void SetWindowHandle(HWND) {}   // もう使わない（段階2c で、場面の Init から HWND ごと外す）
};
