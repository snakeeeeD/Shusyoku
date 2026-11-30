#pragma once
#include <string>
struct ID3D11Device;
struct ID3D11DeviceContext;
class SpriteRenderer;
class TextRenderer;

// カードの削除の演出：真ん中へ来る → 斬撃が走る → 一瞬の間 → 2つに切れて落ちる。ショップ・イベントで共通。一番上に描く（SceneManager）
namespace RemoveFx
{
    constexpr float COME = 0.28f, HOLD = 0.14f, SLASH = 0.07f, PAUSE = 0.13f, FALL = 0.64f;   // 真ん中へ来る・止まる・斬撃が走る・間・落ちて消える（秒）
    constexpr float DUR = COME + HOLD + SLASH + PAUSE + FALL;

    void Init(ID3D11Device* device, ID3D11DeviceContext* context);
    void Start(const std::string& id, float cx, float cy, float scale);   // (cx, cy)＝今のカードの中心
    bool Active();
    void Update(float dt);
    void Draw(SpriteRenderer* sr, TextRenderer* tr, float sw, float sh, float time);
    void Clear();
}
