#pragma once
// 題名：「Think」と「Sink」が左右からぶつかって1つになり、最後に「or」と一緒に落ちてきた剣が断ち切る
#include <vector>

class SpriteRenderer;

class TitleLogo
{
public:
    void Init(float screenW) { m_w = screenW; Play(); }
    void Play();                    // 最初から登場させる
    void Skip();                    // 登場を飛ばして、できあがった形にする
    void Leave();                   // 剣が抜けて、題字が左右へ去る
    bool Done() const;              // 登場し終わった
    void Update(float dt);
    void Draw(SpriteRenderer* sr) const;

private:
    struct Spark { float x, y, vx, vy, r, life; bool dust; };
    void Burst(float x, float y, int n, float speed, float up, bool dust);
    void DrawImage(SpriteRenderer* sr, const char* key, float cx, float cy, float scale, float rot, float alpha, float sx = 1.0f, float sy = 1.0f) const;

    float m_w = 1280.0f;
    float m_t = 0.0f;               // 登場を始めてからの秒数
    float m_leave = -1.0f;          // 去り始めてからの秒数（マイナス＝去っていない）
    float m_stop = 0.0f;            // 断ち切った瞬間の間（時間を止める）
    bool  m_clashed = false, m_cut = false;
    float m_gap = 0.0f, m_gapVel = 0.0f;       // 断ち切られて離れる量（ばね）
    float m_squash = 0.0f, m_squashVel = 0.0f; // ぶつかった時のつぶれ（ばね）
    float m_tilt = 0.0f, m_tiltVel = 0.0f;     // 断ち切られた時の傾き（ばね）
    float m_wob = 0.0f, m_wobVel = 0.0f;       // 刺さった剣の震え（ばね）
    std::vector<Spark> m_sparks;
};
