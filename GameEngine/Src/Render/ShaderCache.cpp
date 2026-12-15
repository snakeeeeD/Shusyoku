#ifndef GFX_GL   // D3D11 版の構成だけ（HLSL を D3D11 で作る）
#include "ShaderCache.h"
#include <d3dcompiler.h>
#include <string>
#include <unordered_map>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace
{
    // .hlsl 1つぶん（使った種類だけ埋まる）
    struct Entry
    {
        ComPtr<ID3DBlob>           code;     // コンパイル結果（頂点シェーダーは、入力レイアウトを作る時にも使う）
        ComPtr<ID3D11VertexShader> vs;
        ComPtr<ID3D11PixelShader>  ps;
        ComPtr<ID3D11InputLayout>  layout;
    };

    ID3D11Device* s_device = nullptr;                    // 作った時のデバイス（違うデバイスが来たら全部作り直す）
    std::unordered_map<std::wstring, Entry> s_entries;   // キー＝ファイルのパス

    // コンパイル済みの Entry（初めてならここでコンパイルする）。失敗したら nullptr
    Entry* Compiled(ID3D11Device* device, const wchar_t* path, const char* target)
    {
        if (device != s_device) { s_entries.clear(); s_device = device; }
        auto it = s_entries.find(path);
        if (it != s_entries.end()) return &it->second;

        Entry e;
        ComPtr<ID3DBlob> err;
        if (FAILED(D3DCompileFromFile(path, nullptr, nullptr, "main", target, 0, 0, e.code.GetAddressOf(), err.GetAddressOf())))
        {
            if (err) OutputDebugStringA((const char*)err->GetBufferPointer());
            return nullptr;   // 覚えない（直したファイルを次に作る時に読み直せる）
        }
        return &s_entries.emplace(path, std::move(e)).first->second;
    }
}

ID3D11VertexShader* ShaderCache::VS(ID3D11Device* device, const wchar_t* path)
{
    Entry* e = Compiled(device, path, "vs_5_0");
    if (!e) return nullptr;
    if (!e->vs) device->CreateVertexShader(e->code->GetBufferPointer(), e->code->GetBufferSize(), nullptr, e->vs.GetAddressOf());
    return e->vs.Get();
}

ID3D11PixelShader* ShaderCache::PS(ID3D11Device* device, const wchar_t* path)
{
    Entry* e = Compiled(device, path, "ps_5_0");
    if (!e) return nullptr;
    if (!e->ps) device->CreatePixelShader(e->code->GetBufferPointer(), e->code->GetBufferSize(), nullptr, e->ps.GetAddressOf());
    return e->ps.Get();
}

ID3D11InputLayout* ShaderCache::Layout(ID3D11Device* device, const wchar_t* vsPath, const D3D11_INPUT_ELEMENT_DESC* desc, UINT count)
{
    Entry* e = Compiled(device, vsPath, "vs_5_0");
    if (!e) return nullptr;
    if (!e->layout) device->CreateInputLayout(desc, count, e->code->GetBufferPointer(), e->code->GetBufferSize(), e->layout.GetAddressOf());
    return e->layout.Get();
}

void ShaderCache::Clear()
{
    s_entries.clear();
    s_device = nullptr;
}
#endif
