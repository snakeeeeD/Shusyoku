#pragma once
#include "Gfx.h"   // 描画の共通の窓口（GPU に絵を置く）

struct ImageRGBA;

// 画像ファイルを読んで、GPU に置いた絵にする
//   読むのは ImageFile（どの機種でも同じ）。GPU に置くのは Gfx
class TextureLoader
{
public:
    static Gfx::TexturePtr LoadFromFile(const wchar_t* filename);   // 読めなければ nullptr
    static Gfx::TexturePtr CreateFromImage(const ImageRGBA& img);   // 読んである画素を GPU に置く
};
