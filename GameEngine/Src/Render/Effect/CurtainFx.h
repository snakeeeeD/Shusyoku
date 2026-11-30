#pragma once
#include <DirectXMath.h>
class SpriteRenderer;

// 漫画の縦線（カーテン）。up＝足元から上へ伸びる光の線（バフ）／でなければ頭の上から垂れる暗い線（デバフ）
namespace CurtainFx
{
    constexpr float DURATION = 0.80f;
    // (cx, top〜bottom, halfW)＝キャラの画面での範囲。t＝始めてからの秒。strength＝線の量（1＝付いた時、0.5＝働いた時）
    void Draw(SpriteRenderer* sr, float cx, float top, float bottom, float halfW, const DirectX::XMFLOAT4& color,
        bool up, float t, float strength, int seed);
}
