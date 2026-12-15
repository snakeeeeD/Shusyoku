#pragma once
#include "GpuTypes.h"   // TextureRef（画像の持ち手）
#include "Gfx.h"        // 描画の共通の窓口（絵の作り方・画素の送り方）

// CPU で作った画素を送って、あとから書き換えられる絵
//   VideoClip（動画のコマ）と SdfText（字の一覧表）が使う
class DynamicTexture
{
public:
    using Format = Gfx::TexFormat;   // RGBA8＝1画素 4byte（色＋透明度）／R8＝1byte（白黒）

    bool Create(int w, int h, Format format);   // 中身は、送るまで決まっていない
    // pixels（絵の0行目の先頭）のうち、y0 行目から y1 行目の手前までを送る。rowBytes＝1行の byte 数。y1 < 0 なら最後の行まで
    void Upload(const void* pixels, int rowBytes, int y0 = 0, int y1 = -1);
    void Release();

    TextureRef Texture() const { return m_tex.get(); }   // 描く関数にそのまま渡せる
    bool Ready() const { return m_tex != nullptr; }

private:
    Gfx::TexturePtr m_tex;
};
