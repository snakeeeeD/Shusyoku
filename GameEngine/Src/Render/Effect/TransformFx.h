#pragma once
#include <DirectXMath.h>
class SpriteRenderer;

// 変化の演出（カード・レリックが別の物に変わる）。白くなって平たくつぶれ（ためる）→ 一瞬で縦長に飛び出して、新しい物になる → 光のすじ
namespace TransformFx
{
    constexpr float SWITCH = 0.80f;   // はじけて入れ替わる時刻（秒）。transform.mp3 の「ポン」と同じ。音を替えたらここを直す

    // el＝始まってからの秒／size＝変わる物の高さ（px）／width＝幅
    DirectX::XMFLOAT2 Stretch(float el);   // 縦横の倍率（ためて平たく → 縦長に飛び出す → はずんで戻る）
    float Rot(float el);                   // ためている間のふるえ（ラジアン）
    float White(float el);                 // 白さ（0〜1）
    void  DrawBack(SpriteRenderer* sr, float cx, float cy, float size, float el);    // 渦（変わる物の後ろ）
    void  DrawFront(SpriteRenderer* sr, float cx, float cy, float size, float width, float el);   // 吸い込まれる粒・はじける光・角のキラッ（変わる物の前）
    void  DrawGloss(SpriteRenderer* sr, float x, float y, float w, float h, float el);            // 変わった後の光のすじ（カードの四角の中だけ）
}
