#pragma once
#include "Point.h"   // 画面の上の点

// キーの名前。ゲームで使うキーだけを並べる（増やす時は、ここと input.cpp の KEY_CODES に1行ずつ）
// 中身（SDL3 のキーの番号）は input.cpp だけが知っている。ゲーム側は SDL も Windows も知らない
enum class Key
{
	Escape,      // 用語集を閉じる
	Backspace,   // 用語集で1つ前に戻る
	F3,          // 重さの計測を出す
	F4,          // 文字の描き方を切り替える（見比べ）
	F7,          // 画面の絵を書き出す（Debug。D3D11 版と GL 版の見比べ）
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

	// 指（タッチ）。main.cpp が SDL3 の知らせから書き込む（全部の Input で共通）
	static constexpr int MAX_FINGERS = 5;
	struct Finger { unsigned long long id; float x, y; };   // x, y は窓の中の 0〜1
	static Finger s_fingers[MAX_FINGERS];
	static int    s_fingerCount;
	static bool   s_touchLast;   // 最後に使ったのが指か（本物のマウスを動かす・押すと false）

	int   m_fingerCount = 0, m_fingerCountOld = 0;   // この Input の Update の時の本数（前回との比べ用）
	Point m_fingers[MAX_FINGERS] = {};               // 1280x720 基準
	bool  m_touch = false;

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
	Point GetMousePos() const;   // 1280x720 基準。窓の外は (-1, -1)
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

	// 指（タッチ）
	static void OnFingerDown(unsigned long long id, float x, float y);   // main.cpp から（下ろした・動いた）
	static void OnFingerUp(unsigned long long id);                       // main.cpp から（離した・取り消された）
	static void OnRealMouse() { s_touchLast = false; }                   // main.cpp から（本物のマウスを使った）
	static bool LastWasTouch() { return s_touchLast; }                    // 最後に使ったのが指か（場面の入力を持たない所が使う：上の帯の太さなど）
	bool  IsTouch() const { return m_touch; }                 // 最後に使ったのが指か（場面はこれで、指の時の動きに切り替える）
	int   FingerCount() const { return m_fingerCount; }       // 今、画面に触れている指の本数
	int   FingerCountOld() const { return m_fingerCountOld; } // 前回の Update の時の本数
	Point FingerPos(int i) const { return m_fingers[i]; }     // i 本目の指の位置（1280x720 基準、触れた順）

};
