#include "TextureLoader.h"
#include "ImageFile.h"
#include <wrl/client.h>

bool TextureLoader::LoadFromFile(ID3D11Device* device, const wchar_t* filename, ID3D11ShaderResourceView** textureView)
{
    ImageRGBA img;
    if (!ImageFile::Load(filename, img)) return false;
    return CreateFromImage(device, img, textureView);
}

bool TextureLoader::CreateFromImage(ID3D11Device* device, const ImageRGBA& img, ID3D11ShaderResourceView** textureView)
{
    D3D11_TEXTURE2D_DESC texDesc = {};
    texDesc.Width = img.w;
    texDesc.Height = img.h;
    texDesc.MipLevels = 1;
    texDesc.ArraySize = 1;
    texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    texDesc.SampleDesc.Count = 1;
    texDesc.Usage = D3D11_USAGE_DEFAULT;
    texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA initData = {};
    initData.pSysMem = img.pixels.data();
    initData.SysMemPitch = img.w * 4;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    if (FAILED(device->CreateTexture2D(&texDesc, &initData, texture.GetAddressOf()))) return false;
    return SUCCEEDED(device->CreateShaderResourceView(texture.Get(), nullptr, textureView));
}
