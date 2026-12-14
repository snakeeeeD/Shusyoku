#pragma once
// GPU の窓口。ゲーム側（場面・パネル）はこれを受け取って、描画の部品にそのまま渡すだけ
//   中身に触るのは描画側（Render フォルダ）だけ。段階4で GL 版に差し替える所
struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;

struct Gpu
{
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    IDXGISwapChain* swapChain = nullptr;
};
