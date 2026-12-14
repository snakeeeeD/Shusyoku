#pragma once
#include <d3d11.h>

struct ImageRGBA;

// 画像ファイルを読んで、GPU に置いた絵にする
//   読むのは ImageFile（どの機種でも同じ）。ここは GPU に置くだけ（段階4で GL 版に差し替える所）
class TextureLoader
{
public:
    static bool LoadFromFile(ID3D11Device* device, const wchar_t* filename, ID3D11ShaderResourceView** textureView);
    static bool CreateFromImage(ID3D11Device* device, const ImageRGBA& img, ID3D11ShaderResourceView** textureView);   // 読んである画素を GPU に置く
};
