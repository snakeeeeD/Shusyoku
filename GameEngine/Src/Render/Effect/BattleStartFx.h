#pragma once
class SpriteRenderer;

// 戦闘開始の演出：左右から剣が回りながら飛んできて、真ん中でぶつかる（光・火花・揺れ・音）→「戦闘開始」の文字が大きく出て縮む
namespace BattleStartFx
{
    constexpr float CLASH_AT = 1.1f;              // 剣がぶつかる秒（カメラもこの時に設定の角度へ着く）
    constexpr float DURATION = CLASH_AT + 1.0f;   // 全体の長さ（この間「戦闘開始」のバナーを出す）

    void Start();
    void Update(float dt);
    bool Active();
    // 剣・光・火花。(cx, cy)＝剣がぶつかる所（＝文字の真ん中）。sr は Begin 済みで
    void DrawSprites(SpriteRenderer* sr, float cx, float cy);
    // 文字の大きさの倍率と濃さ（ぶつかるまでは出さない）
    void TextLook(float& scale, float& alpha);
}
