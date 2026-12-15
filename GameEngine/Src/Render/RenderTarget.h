#pragma once
#include "Gpu.h"   // GPU の窓口
#include "GpuTypes.h"   // TextureRef（画像の持ち手）
#include "Gfx.h"        // 描画の共通の窓口（絵の作り方・描き先の付け替え）

// 描ける絵（オフスクリーン）。画面の代わりにここへ描いて、あとで1枚の絵として使う
//   CardBurn（カードを1枚の絵にまとめる）と ScreenBreakFx（今の画面を写す）が使う
class RenderTarget
{
public:
    void Init(const Gpu&) {}          // 今は何もしない（絵は Gfx が作る。呼ぶ側は Gpu の引数と一緒に、段階4の後にまとめて片付ける）

    bool Ensure(int w, int h);        // 無い・大きさが違えば作り直す（画面と同じ並び。文字の Direct2D も描ける）
    bool CopyFromCurrent();           // 今の描き先（画面）を、そのままこの絵に写す（大きさ・並びは画面に合わせる）
    void Begin(bool clear);           // 描き先をこの絵にする（今の描き先は覚えておく）。clear＝透明で塗りつぶす
    void End();                       // 覚えておいた描き先に戻す

    TextureRef Texture() const { return m_tex.get(); }   // 描いた絵（描く関数にそのまま渡せる。SDF の字の描き先にもなる）
    bool Ready() const { return m_tex != nullptr; }
    int Generation() const { return m_generation; }       // 作り直すたびに増える（この絵に結びつけた物を作り直す目印）

private:
    Gfx::TexturePtr m_tex;
    bool m_copied = false;   // CopyFromCurrent で作った（並びは画面に合わせてある）
    int m_generation = 0;
};
