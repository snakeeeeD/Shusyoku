#pragma once
#include <vector>

class SpriteRenderer;
class TextRenderer;

// 起動ロゴ：作者のロゴ → 顎に光が走って名前が出る → 顎の先で星（キラーん）→ 暗転してタイトルへ
//   ロゴを出したまま、SceneManager がゲームの読み込みを1コマに1つずつ進める（読み込み中は光らせない＝カクつきを見せない）
class Splash
{
public:
	void Init();                                  // 使う画像を読み、顎に沿う線を作る（起動直後。ゲームの読み込みより前）
	void Update(float deltaTime, bool loaded);    // loaded＝ゲームの読み込みが全部終わった
	void Draw(SpriteRenderer* sprite, TextRenderer* text) const;
	void Skip();                                  // クリック：暗転へ飛ぶ（読み込み中なら、終わりしだい）
	bool ReadyToLoad() const;                     // ロゴが出きった：読み込みを始めてよい
	bool Finished() const;                        // 暗転し終わった：タイトルへ

private:
	// 顎に沿う折れ線（画面の座標）。d＝顎の先からの、その線の上の距離
	struct PathPt { float x, y, d; };
	using Path = std::vector<PathPt>;
	Path m_shine;   // 光が走る線（顎の縁の少し内側）
	Path m_name;    // 名前を並べる線（顎の外側）
	static void At(const Path& path, float d, float& x, float& y, float& angle);   // 線の上の d の位置と傾き

	float m_in = 0.0f;    // 出てからの時間
	float m_t = -1.0f;    // 読み込みが終わってからの時間（-1＝まだ）
	bool m_skip = false;  // 飛ばされた
};
