#include "Splash.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "TextureManager.h"
#include <algorithm>
#include <cmath>

namespace
{
	// ── 見た目の数字（ここを触って調整する。座標は論理 1280x720） ──
	constexpr float SCREEN_W = 1280.0f, SCREEN_H = 720.0f;
	constexpr float IMG_W = 1672.0f, IMG_H = 941.0f;   // ago_face.png の大きさ
	constexpr float LOGO_W = 720.0f;                     // 画面での幅（画面の中央に置く）

	// 顎の下の線（3次ベジェ。画像のピクセル。画像の輪郭から近似した値）。[0] が顎の先
	constexpr float JAW[4][2] = { { 246, 550 }, { 331, 971 }, { 739, 903 }, { 1058, 926 } };
	constexpr int   JAW_SEGS = 64;                       // 線を何本の直線で近似するか

	constexpr wchar_t NAME[] = L"Sakamoto presents";
	constexpr float NAME_SIZE   = 34.0f;
	constexpr float NAME_OFFSET = 34.0f;   // 顎の線から外側（下）へ。文字の中心まで
	constexpr float NAME_START  = 50.0f;   // 顎の先から1文字目まで（名前の線の上の距離。先の近くは線が立っているので空ける）
	constexpr float NAME_GAP    = 1.0f;    // 文字の間（足す分）

	// 時間（秒）
	constexpr float FADE_IN = 0.6f;                      // ロゴがゆっくり出る
	constexpr float SHINE_AT = 0.05f, SHINE_DUR = 0.25f; // ロゴが出きってから：光が顎を奥から先へ走る（キラー）
	constexpr float LETTER_FADE = 0.1f;                  // 光が通ってから、文字が出きるまで
	constexpr float STAR_AT = 0.3f, STAR_DUR = 0.6f;     // 顎の先で星（ん）
	constexpr float LOAD_AT = STAR_AT + STAR_DUR;        // 星が終わったら読み込みを始める（動いている間は読まない＝カクつきを見せない）
	constexpr float OUT_AT = 1.6f, OUT_DUR = 0.5f;       // 暗転してタイトルへ（読み込みが終わるまでは、この手前で名前を出したまま待つ）

	// 光
	constexpr float SHINE_SIZE = 90.0f;    // 先頭の光の大きさ
	constexpr int   SHINE_TAIL = 6;        // 尾の粒の数
	constexpr float SHINE_STEP = 14.0f;    // 尾の粒の間（線の上の距離）
	constexpr float SHINE_INSET = 4.0f;    // 顎の線より少し内側（白い縁の上）を走る
	constexpr float STAR_SIZE = 480.0f;    // 星の絵の一番大きい時の大きさ（光る所は真ん中の半分くらい）
	constexpr float STAR_SPIN = 0.9f;      // 星が出ている間に回る量（ラジアン）
	const XMFLOAT4 WARM(1.0f, 0.93f, 0.7f, 1.0f);       // 光の色
	const XMFLOAT4 STAR_COLOR(1.0f, 0.97f, 0.85f, 1.0f);
	const XMFLOAT4 NAME_COLOR(0.92f, 0.92f, 0.92f, 1.0f);
	const XMFLOAT4 NAME_HOT(1.0f, 0.94f, 0.75f, 1.0f);  // 出た瞬間の文字の色

	float Clamp01(float t) { return std::clamp(t, 0.0f, 1.0f); }
	float EaseOut(float t) { t = Clamp01(t); return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }
	float EaseInOut(float t) { t = Clamp01(t); return t * t * (3.0f - 2.0f * t); }   // ゆっくり始まって、ゆっくり止まる

	// ロゴを置く位置（画面の中央）
	float Scale() { return LOGO_W / IMG_W; }
	float LogoX() { return (SCREEN_W - LOGO_W) / 2.0f; }
	float LogoY() { return (SCREEN_H - IMG_H * Scale()) / 2.0f; }

	// 光の先頭が、顎の先から線の何割の所にいるか（奥＝1 から先＝0 へ。だんだんゆっくり）
	float ShineHead(float t) { return 1.0f - EaseOut((t - SHINE_AT) / SHINE_DUR); }
	// 光が、顎の先から f 割の所を通る時刻（ShineHead の逆）
	float PassTime(float f) { return SHINE_AT + SHINE_DUR * (1.0f - std::cbrt(Clamp01(f))); }
}

void Splash::Init()
{
	TextureManager::Load("ago_face", L"Assets/UI/ago_face.png");
	TextureManager::Load("white", L"Assets/Test/White.png");             // 黒地・暗転（textures.json と同じ名前。後でまた読んでも、読み込み済みなら飛ばす）
	TextureManager::Load("fx_softdot", L"Assets/Particles/fx_softdot.png");
	TextureManager::Load("star", L"Assets/Particles/star.png");

	// 顎の線（ベジェ）を画面の座標で細かく取り、外向き（下向き）の向きと一緒に持つ
	struct P { float x, y, nx, ny; };
	std::vector<P> jaw;
	const float k = Scale(), ox = LogoX(), oy = LogoY();
	for (int i = 0; i <= JAW_SEGS; i++)
	{
		const float t = (float)i / JAW_SEGS, u = 1.0f - t;
		const float b0 = u * u * u, b1 = 3 * u * u * t, b2 = 3 * u * t * t, b3 = t * t * t;
		jaw.push_back({ ox + k * (b0 * JAW[0][0] + b1 * JAW[1][0] + b2 * JAW[2][0] + b3 * JAW[3][0]),
		                oy + k * (b0 * JAW[0][1] + b1 * JAW[1][1] + b2 * JAW[2][1] + b3 * JAW[3][1]), 0.0f, 0.0f });
	}
	for (size_t i = 0; i < jaw.size(); i++)
	{
		const P& a = jaw[i > 0 ? i - 1 : i];
		const P& b = jaw[i + 1 < jaw.size() ? i + 1 : i];
		const float tx = b.x - a.x, ty = b.y - a.y;
		const float len = (std::max)(std::hypot(tx, ty), 0.0001f);
		jaw[i].nx = -ty / len; jaw[i].ny = tx / len;
		if (jaw[i].ny < 0.0f) { jaw[i].nx = -jaw[i].nx; jaw[i].ny = -jaw[i].ny; }   // 下向きを外側に
	}

	// 顎の線を外へ offset ずらした線。距離はずらした後の線で測る（外側の線は長くなる＝文字の間が開かない）
	auto build = [&jaw](float offset) {
		Path path;
		for (const P& p : jaw)
		{
			PathPt q{ p.x + p.nx * offset, p.y + p.ny * offset, 0.0f };
			if (!path.empty()) q.d = path.back().d + std::hypot(q.x - path.back().x, q.y - path.back().y);
			path.push_back(q);
		}
		return path;
	};
	m_shine = build(-SHINE_INSET);
	m_name = build(NAME_OFFSET);
}

void Splash::At(const Path& path, float d, float& x, float& y, float& angle)
{
	size_t i = 1;
	while (i + 1 < path.size() && path[i].d < d) i++;
	const PathPt& a = path[i - 1];
	const PathPt& b = path[i];
	const float t = Clamp01((d - a.d) / (std::max)(b.d - a.d, 0.0001f));
	x = a.x + (b.x - a.x) * t;
	y = a.y + (b.y - a.y) * t;
	angle = std::atan2(b.y - a.y, b.x - a.x);
}

void Splash::Update(float deltaTime, bool loaded)
{
	deltaTime = (std::min)(deltaTime, 1.0f / 30.0f);   // 読み込みで長く止まったコマの後でも、動きを飛ばさない
	m_in += deltaTime;
	if (m_in < FADE_IN) return;   // ロゴが出きるまでは光らせない
	m_t = (m_t < 0.0f) ? (m_skip ? OUT_AT : 0.0f) : m_t + deltaTime;   // 飛ばされていたら、光らせずに暗転から
	if (!loaded) m_t = (std::min)(m_t, OUT_AT);   // 読み込み中は暗転の手前で待つ（光・名前・星は出し終わっている）
}

void Splash::Skip()
{
	m_skip = true;                                  // 読み込み中なら、終わりしだい暗転へ
	m_in = (std::max)(m_in, FADE_IN);               // ロゴは出しきる
	if (m_t >= 0.0f && m_t < OUT_AT) m_t = OUT_AT;
}

bool Splash::ReadyToLoad() const { return m_skip || m_t >= LOAD_AT; }   // 星が終わった（飛ばされたら、すぐ）
bool Splash::Finished() const { return m_t >= OUT_AT + OUT_DUR; }

void Splash::Draw(SpriteRenderer* sprite, TextRenderer* text) const
{
	if (m_shine.empty()) return;
	const TextureRef white = TextureManager::Get("white");
	const TextureRef dot = TextureManager::Get("fx_softdot");
	const float t = m_t;   // ロゴが出きってからの時間（-1＝まだ）

	sprite->Begin();
	sprite->DrawSprite(white, 0, 0, SCREEN_W, SCREEN_H, 0.0f, XMFLOAT4(0, 0, 0, 1));   // 黒地
	sprite->DrawSprite(TextureManager::Get("ago_face"), LogoX(), LogoY(), LOGO_W, IMG_H * Scale(), 0.0f,
		XMFLOAT4(1, 1, 1, EaseInOut(m_in / FADE_IN)));

	// 光が顎を走る（キラー）：先頭と、うしろに伸びる尾
	if (t >= SHINE_AT && t < SHINE_AT + SHINE_DUR + 0.2f)
	{
		const float total = m_shine.back().d;
		const float head = ShineHead(t) * total;
		const float fade = 1.0f - Clamp01((t - SHINE_AT - SHINE_DUR) / 0.2f);   // 顎の先に着いたら消えていく
		for (int i = 0; i < SHINE_TAIL; i++)
		{
			const float d = head + i * SHINE_STEP;
			if (d > total) break;
			float x, y, ang;
			At(m_shine, d, x, y, ang);
			const float s = SHINE_SIZE * (1.0f - i * 0.13f);
			const float a = 0.9f * (1.0f - (float)i / SHINE_TAIL) * fade;
			sprite->DrawSprite(dot, x - s / 2, y - s / 2, s, s, 0.0f, XMFLOAT4(WARM.x, WARM.y, WARM.z, a));
		}
	}
	sprite->End();

	// 名前：顎の外側の線に沿って1文字ずつ。光が通った所から出る（出た瞬間は光の色、すぐ落ち着く）
	if (t >= 0.0f)
	{
		const float total = m_name.back().d;
		text->Begin();
		float d = NAME_START;
		for (const wchar_t* c = NAME; *c; c++)
		{
			const wchar_t ch[2] = { *c, 0 };
			const TextSize m = text->Measure(ch, NAME_SIZE);
			const float mid = d + m.width / 2.0f;
			d += m.width + NAME_GAP;
			const float a = Clamp01((t - PassTime(mid / total)) / LETTER_FADE);
			if (a <= 0.0f || *c == L' ') continue;
			float x, y, ang;
			At(m_name, mid, x, y, ang);
			const float hot = 1.0f - a;
			const Rgba col = Rgba(
				NAME_COLOR.x + (NAME_HOT.x - NAME_COLOR.x) * hot,
				NAME_COLOR.y + (NAME_HOT.y - NAME_COLOR.y) * hot,
				NAME_COLOR.z + (NAME_HOT.z - NAME_COLOR.z) * hot, a);
			text->DrawString(ch, x - m.width / 2.0f, y - m.height / 2.0f, NAME_SIZE, col, ang, x, y);
		}
		text->End();
	}

	sprite->Begin();
	// 顎の先で星（ん）：ふくらんで、回りながらしぼむ
	const float kt = (t - STAR_AT) / STAR_DUR;
	if (t >= 0.0f && kt >= 0.0f && kt <= 1.0f)
	{
		const float r = STAR_SIZE * std::pow(std::sin(3.14159265f * kt), 0.6f);
		const float x = m_shine.front().x, y = m_shine.front().y;
		const float g = r * 0.7f;
		sprite->DrawSprite(dot, x - g / 2, y - g / 2, g, g, 0.0f, XMFLOAT4(WARM.x, WARM.y, WARM.z, 0.6f));
		sprite->DrawSprite(TextureManager::Get("star"), x - r / 2, y - r / 2, r, r, kt * STAR_SPIN, STAR_COLOR);
	}
	// 暗転（このあと SceneManager が真っ黒からタイトルを明転させる）
	if (t >= OUT_AT)
		sprite->DrawSprite(white, 0, 0, SCREEN_W, SCREEN_H, 0.0f, XMFLOAT4(0, 0, 0, Clamp01((t - OUT_AT) / OUT_DUR)));
	sprite->End();
}
