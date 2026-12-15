#pragma once
// D3D11 版だけにある出入り口。D3D11 でしか動かない物が使う（GL 版には無い）
//   ・Direct2D の文字（F4 で比べる時の描き方）：画面・絵に描くための描き先を作る
//   ・ImGui の D3D11 版と、録画（どちらも Debug だけ）
#include "GpuTypes.h"   // TextureRef（画像の持ち手）

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct IDXGISwapChain;

namespace Gfx
{
    ID3D11Texture2D* NativeTexture(TextureRef texture);   // 絵の中身（D3D11 の Texture2D）。Direct2D の描き先を作る時だけ
    ID3D11Device* NativeDevice();                         // ImGui（Debug）・録画（Debug）
    ID3D11DeviceContext* NativeContext();                 // ImGui（Debug）・録画（Debug）
    IDXGISwapChain* NativeSwapChain();                    // Direct2D の画面の描き先・録画（Debug）
}
