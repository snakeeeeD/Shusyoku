#pragma once
#include "Gpu.h"   // GPU の窓口
#include <string>
#include <unordered_map>
#include <vector>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）
#include "Gfx.h"        // Gfx::TexturePtr（画像の持ち主）

class TextureManager
{
public:
    struct TextureFile { std::string key; std::wstring path; };   // まとめて読む時の1枚

    static bool Init(const Gpu& gpu);
    static void Shutdown();

    // テクスチャ読み込み
    static bool Load(const std::string& name, const wchar_t* filepath);
    static int  LoadList(const std::string& jsonPath);   // 画像の一覧（JSON）をまとめて読む。読めた数を返す
    static int  LoadMany(const std::vector<TextureFile>& files);   // まとめて読む（複数のコアで同時に）。読めた数を返す

    // テクスチャ取得
    static TextureRef Get(const std::string& name);
    static bool Size(TextureRef tex, float& w, float& h);   // 画像の大きさ（ピクセル）。tex が空なら false

private:
    static std::unordered_map<std::string, Gfx::TexturePtr> m_textures;   // 持ち主はここ（消すと GPU からも消える）
};