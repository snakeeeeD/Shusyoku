#pragma once
#include <vector>

class SpriteRenderer;
class TextRenderer;

// 起動ロゴ：作者のロゴ → 顎に光が走って名前が出る → 顎の先で星（キラーん）→ 暗転してタイトルへ
//   星が終わってから、ロゴと名前を出したまま、SceneManager がゲームの読み込みを1コマに1つずつ進める
//   （読み込み中は動かさない＝カクつきを見せない。読み込みが終わったら暗転）
class Splash
{
public:
	void Init();                                  // 使う画像を読み、顎に沿う線を作る（起動直後。ゲームの読み込みより前）
	void Update(float deltaTime, bool loaded);    // loaded＝ゲームの読み込みが全部終わった
	void Draw(SpriteRenderer* sprite, TextRenderer* text) const;
	void Skip();                                  // クリック：暗転へ飛ぶ（読み込み中なら、終わりしだい）
	bool ReadyToLoad() const;                     // 光・名前・星が出し終わった：読み込みを始めてよい
	bool Finished() const;                        // 暗転し終わった：タイトルへ

private:
	// 顎に沿う折れ線（画面の座標）。d＝顎の先からの、その線の上の距離
	struct PathPt { float x, y, d; };
	using Path = std::vector<PathPt>;
	Path m_shine;   // 光が走る線（顎の縁の少し内側）
	Path m_name;    // 名前を並べる線（顎の外側）
	static void At(const Path& path, float d, float& x, float& y, float& angle);   // 線の上の d の位置と傾き

	float m_in = 0.0f;    // 出てからの時間
	float m_t = -1.0f;    // ロゴが出きってからの時間（-1＝まだ）
	bool m_skip = false;  // 飛ばされた
};
