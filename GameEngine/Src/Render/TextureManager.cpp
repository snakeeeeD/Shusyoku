#include "TextureManager.h"
#include "TextureLoader.h"
#include "ImageFile.h"
#include <fstream>
#include <unordered_set>
#include <nlohmann/json.hpp>

ID3D11Device* TextureManager::m_device = nullptr;
std::unordered_map<std::string, ID3D11ShaderResourceView*> TextureManager::m_textures;

bool TextureManager::Init(const Gpu& gpu)
{
    m_device = gpu.device;
    return true;
}

void TextureManager::Shutdown()
{
    for (auto& pair : m_textures)
    {
        if (pair.second)
            pair.second->Release();
    }
    m_textures.clear();
}

bool TextureManager::Load(const std::string& name, const wchar_t* filepath)
{
    // すでに読み込み済みならスキップ
    if (m_textures.count(name) > 0)
        return true;

    ID3D11ShaderResourceView* texture = nullptr;
    if (!TextureLoader::LoadFromFile(m_device, filepath, &texture))
    {
        OutputDebugStringA(("TextureManager: 読み込み失敗 " + name + "\n").c_str());
        return false;
    }

    m_textures[name] = texture;
    return true;
}

ID3D11ShaderResourceView* TextureManager::Get(const std::string& name)
{
    auto it = m_textures.find(name);
    if (it == m_textures.end())
    {
        //OutputDebugStringA(("TextureManager: 見つかりません " + name + "\n").c_str());
        return nullptr;
    }
    return it->second;
}

bool TextureManager::Size(TextureRef tex, float& w, float& h)
{
    w = h = 0.0f;
    if (!tex) return false;
    ID3D11Resource* res = nullptr; tex->GetResource(&res);
    D3D11_TEXTURE2D_DESC td{}; static_cast<ID3D11Texture2D*>(res)->GetDesc(&td); res->Release();
    w = (float)td.Width; h = (float)td.Height;
    return true;
}
// 画像の一覧をまとめて読む。{ "groups": [ { "name": ..., "textures": [ { "key": ..., "path": ... } ] } ] }
// （パスは ASCII だけ。読み込み済みの key は Load が飛ばす）
int TextureManager::LoadList(const std::string& jsonPath)
{
    std::ifstream f(jsonPath);
    if (!f) { OutputDebugStringA(("TextureManager: list not found " + jsonPath + "\n").c_str()); return 0; }
    nlohmann::json j;
    try { f >> j; }
    catch (const std::exception& e) { OutputDebugStringA(("TextureManager: list parse error " + std::string(e.what()) + "\n").c_str()); return 0; }
    std::vector<TextureFile> files;
    for (auto& g : j.value("groups", nlohmann::json::array()))
        for (auto& tx : g.value("textures", nlohmann::json::array()))
        {
            std::string key = tx.value("key", ""), path = tx.value("path", "");
            if (key.empty() || path.empty()) continue;
            files.push_back({ key, std::wstring(path.begin(), path.end()) });
        }
    return LoadMany(files);
}

// 画像を読む（ファイル→画素）のは複数のコアで同時に、GPU に置くのはここ（呼んだスレッド）で1枚ずつ
//   GPU に置く所は1つのスレッドに決めておく（ブラウザ・スマホの GL は、別のスレッドから触れない）
int TextureManager::LoadMany(const std::vector<TextureFile>& files)
{
    int n = 0;
    std::vector<const TextureFile*> todo;   // まだ読んでいない key（同じ key は最初の1つだけ）
    std::unordered_set<std::string> seen;
    for (auto& f : files)
    {
        if (m_textures.count(f.key) > 0) { n++; continue; }   // 読み込み済み（Load と同じく、読めた数に入れる）
        if (seen.insert(f.key).second) todo.push_back(&f);
    }
    std::vector<std::filesystem::path> paths;
    for (auto* f : todo) paths.push_back(f->path);

    ImageFile::LoadMany(paths, [&](size_t i, ImageRGBA& img, bool ok) {
        const std::string& key = todo[i]->key;
        ID3D11ShaderResourceView* texture = nullptr;
        if (ok && TextureLoader::CreateFromImage(m_device, img, &texture)) { m_textures[key] = texture; n++; }
        else OutputDebugStringA(("TextureManager: 読み込み失敗 " + key + "\n").c_str());
    });
    return n;
}
