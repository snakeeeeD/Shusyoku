#include "TextureLoader.h"
#include "ImageFile.h"

Gfx::TexturePtr TextureLoader::LoadFromFile(const wchar_t* filename)
{
    ImageRGBA img;
    if (!ImageFile::Load(filename, img)) return nullptr;
    return CreateFromImage(img);
}

Gfx::TexturePtr TextureLoader::CreateFromImage(const ImageRGBA& img)
{
    return Gfx::CreateTexture(img.w, img.h, Gfx::TexFormat::RGBA8, img.pixels.data());   // 1画素 4byte（色＋透明度）
}
