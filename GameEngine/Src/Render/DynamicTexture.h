#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）

// CPU で作った画素を送って、あとから書き換えられる絵
//   VideoClip（動画のコマ）と SdfText（字の一覧表）が使う
//   絵の作り方・画素の送り方は、ここだけに書く（段階4で GL 版に差し替える所）
class DynamicTexture
{
public:
    enum class Format { RGBA8, R8 };   // 1画素 4byte（色＋透明度）／1byte（白黒）

    bool Create(ID3D11Device* device, int w, int h, Format format);   // 中身は、送るまで決まっていない
    // pixels（絵の0行目の先頭）のうち、y0 行目から y1 行目の手前までを送る。rowBytes＝1行の byte 数。y1 < 0 なら最後の行まで
    void Upload(ID3D11DeviceContext* context, const void* pixels, int rowBytes, int y0 = 0, int y1 = -1);
    void Release();

    TextureRef Texture() const { return m_srv.Get(); }   // 描く関数にそのまま渡せる
    bool Ready() const { return m_srv != nullptr; }

private:
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_tex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
    int m_w = 0, m_h = 0;
};
