#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include "Gpu.h"   // GPU の窓口
#include "GpuTypes.h"   // TextureRef（画像の持ち手）

// 描ける絵（オフスクリーン）。画面の代わりにここへ描いて、あとで1枚の絵として使う
//   CardBurn（カードを1枚の絵にまとめる）と ScreenBreakFx（今の画面を写す）が使う
//   絵の作り方・描き先の付け替えは、ここだけに書く（段階4で GL 版に差し替える所）
class RenderTarget
{
public:
    void Init(const Gpu& gpu) { m_device = gpu.device; m_context = gpu.context; }

    bool Ensure(int w, int h);        // 無い・大きさが違えば作り直す（画面と同じ並び。文字の Direct2D も描ける）
    bool CopyFromCurrent();           // 今の描き先（画面）を、そのままこの絵に写す（大きさ・並びは画面に合わせる）
    void Begin(bool clear);           // 描き先をこの絵にする（今の描き先は覚えておく）。clear＝透明で塗りつぶす
    void End();                       // 覚えておいた描き先に戻す
    bool SetAlphaOnlyBlend();         // この後に描くものは、透明度だけ書く（SpriteRenderer::Begin の後に呼ぶ）

    TextureRef Texture() const { return m_srv.Get(); }   // 描いた絵（描く関数にそのまま渡せる）
    bool Ready() const { return m_srv != nullptr; }
    int Generation() const { return m_generation; }       // 作り直すたびに増える（この絵に結びつけた物を作り直す目印）

    // 段階4で消える：Direct2D の文字の描き先・SDF の字の描き先に渡す
    ID3D11Texture2D* NativeTexture() const { return m_tex.Get(); }
    ID3D11RenderTargetView* NativeView() const { return m_rtv.Get(); }

private:
    bool Make(int w, int h, DXGI_FORMAT format);

    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_context = nullptr;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_tex;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv;    // 描くとき
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;  // 絵として読むとき
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_alphaOnly;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_savedRTV;   // End で戻す先
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_savedDSV;
    int m_w = 0, m_h = 0, m_generation = 0;
    DXGI_FORMAT m_format = DXGI_FORMAT_UNKNOWN;
};
