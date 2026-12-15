#pragma once
#include <filesystem>
#include "Gpu.h"
#include "GpuTypes.h"        // TextureRef（画像の持ち手）
#include "TextureLoader.h"

// GPU に置いた画像を1枚、自分で持つ（TextureManager に登録しない画像。持ち主が消えると GPU からも消える）
//   イベントの挿絵のように、開く時に読んで、閉じたら要らなくなる絵に使う
class OwnedTexture
{
public:
    bool Load(const Gpu&, const std::filesystem::path& path)   // 読めなければ false（空になる）
    {
        m_tex.reset();
        m_tex = TextureLoader::LoadFromFile(path.wstring().c_str());   // c_str() はワイド文字とは限らない（Windows だけワイド）
        return m_tex != nullptr;
    }
    void Reset() { m_tex.reset(); }
    TextureRef Get() const { return m_tex.get(); }
    explicit operator bool() const { return m_tex != nullptr; }

private:
    Gfx::TexturePtr m_tex;
};
