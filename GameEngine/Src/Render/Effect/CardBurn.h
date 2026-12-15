#pragma once
#include "RenderTarget.h"   // 描ける絵（TextureRef もここから）

class TextRenderer;
class Renderer3D;

// カードを焼いて消す（廃棄）。
// カードの枠・絵（スプライト）と文字は別々に描いているので、そのままでは文字だけ溶かせない。
// そこで、いったん画面と同じ大きさの別の絵（オフスクリーン）にカードを丸ごと描いて1枚の絵にまとめ、
// その1枚を溶けるシェーダー（Dissolve_PS）で画面に描く。文字も絵の一部なので、同じ境目で一緒に溶ける。
class CardBurn
{
public:
    void Init(const Gpu& gpu) { m_target.Init(gpu); }
    // ここから EndCapture までの描画（スプライト・文字）を、別の絵に描く（最初に透明で塗りつぶす）
    bool BeginCapture(TextRenderer* text);
    void EndCapture(TextRenderer* text);   // 画面に戻す
    // まとめた絵のうち (x, y, w, h)（論理座標）の範囲を、溶けるシェーダーで画面に描く
    void Draw(Renderer3D* r, float x, float y, float w, float h, float progress, float seed);
    TextureRef Captured() const { return m_target.Texture(); }   // まとめた絵（削除で2つに切る時も使う）

private:
    bool EnsureTarget();   // 別の絵を（まだ無い・大きさが違えば）作る

    RenderTarget m_target;                    // 画面と同じ大きさの別の絵
    bool m_capturing = false;
};
