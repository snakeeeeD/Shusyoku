#pragma once
#include <d3d11.h>
#include <filesystem>
#include <wrl/client.h>
#include "Gpu.h"
#include "GpuTypes.h"        // TextureRef（画像の持ち手）
#include "TextureLoader.h"

// GPU に置いた画像を1枚、自分で持つ（TextureManager に登録しない画像。持ち主が消えると GPU からも消える）
//   イベントの挿絵のように、開く時に読んで、閉じたら要らなくなる絵に使う
class OwnedTexture
{
public:
    bool Load(const Gpu& gpu, const std::filesystem::path& path)   // 読めなければ false（空になる）
    {
        m_srv.Reset();
        return TextureLoader::LoadFromFile(gpu.device, path.c_str(), m_srv.GetAddressOf());
    }
    void Reset() { m_srv.Reset(); }
    TextureRef Get() const { return m_srv.Get(); }
    explicit operator bool() const { return m_srv != nullptr; }

private:
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
};
