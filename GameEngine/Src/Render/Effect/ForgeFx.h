#pragma once
#include <DirectXMath.h>
class SpriteRenderer;

// 鍛冶の演出（強化・合成で、カードが叩かれる）。upgrade.wav の打音に合わせて、カードが傾き、火花が飛ぶ
// 休憩・デッキの強化と合成（SceneManager）、イベントの強化（EventPanel）で同じものを使う
namespace ForgeFx
{
    constexpr float HITS[3] = { 0.04f, 0.39f, 0.74f };   // upgrade.wav の打音（秒）。音を替えたらここを直す
    constexpr float DURATION = 1.45f;                    // 全体の長さ（秒）

    // el＝始まってからの秒
    float Tilt(float el);      // カードの傾き（ラジアン）
    float Punch(float el);     // 大きさの倍率（叩かれた瞬間だけ縮む）
    float Jolt(float el);      // 下へずれる量（px）
    float Fade(float el);      // 終わりに消える濃さ（1→0）
    void  DrawLight(SpriteRenderer* sr, float w, float h, float el);                   // 打撃ごとの一瞬の光（画面全体。弱め）
    void  DrawSparks(SpriteRenderer* sr, float cx, float cy, float scale, float el);   // 叩かれた所の火花（sr の Begin/End の間で呼ぶ）
}
