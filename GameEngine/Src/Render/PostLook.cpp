#include "PostLook.h"
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace
{
    std::map<int, PostLook::Layer> s_layers;
    bool s_loaded = false;
    float s_weak = 0.5f;   // 「光の演出：弱」の時に何倍にするか（"weak"）

    // 何もしない値（ブルームなし・色そのまま・ビネットなし）
    Renderer3D::PostParams NeutralPost()
    {
        Renderer3D::PostParams p;
        p.bloom = XMFLOAT4(1.0f, 0.3f, 0.0f, 0.0f);
        p.grade = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
        p.tone  = XMFLOAT4(1.0f, 1.0f, 1.0f, 0.0f);
        p.vig   = XMFLOAT4(0.0f, 1.0f, 1.5f, 0.0f);
        p.texel = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
        p.band  = XMFLOAT4(0.0f, 1.0f, 0.1f, 0.0f);
        return p;
    }

    // [r, g, b] の並びを読む（無い・短い時は d）
    XMFLOAT3 Rgb(const json& o, const char* key, const XMFLOAT3& d)
    {
        if (!o.contains(key) || !o[key].is_array() || o[key].size() < 3) return d;
        const json& a = o[key];
        return XMFLOAT3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>());
    }

    // 1つの層を読む
    PostLook::Layer ReadLayer(const json& e)
    {
        const Renderer3D::PostParams n = NeutralPost();
        PostLook::Layer L;
        Renderer3D::PostParams& p = L.post;
        p = n;
        const json b = e.value("bloom", json::object()), g = e.value("grade", json::object());
        const json t = e.value("tone", json::object()), v = e.value("vignette", json::object());
        p.bloom = XMFLOAT4(b.value("threshold", n.bloom.x), b.value("knee", n.bloom.y), b.value("strength", n.bloom.z), b.value("wide", n.bloom.w));
        p.grade = XMFLOAT4(g.value("r", 1.0f), g.value("g", 1.0f), g.value("b", 1.0f), g.value("saturation", 1.0f));
        p.tone  = XMFLOAT4(t.value("exposure", 1.0f), t.value("contrast", 1.0f), t.value("shoulder", 1.0f), 0.0f);
        p.vig   = XMFLOAT4(v.value("strength", 0.0f), v.value("inner", n.vig.y), v.value("outer", n.vig.z), 0.0f);
        const json bd = e.value("band", json::object());   // 画面の上下の帯のぼかし（上は盤面の奥のふちより上、下は手札の裏）
        p.band  = XMFLOAT4(bd.value("top", 0.0f), bd.value("bottom", 1.0f), bd.value("fade", 0.1f), bd.value("strength", 0.0f));

        // 光る物
        const json gl = e.value("glow", json::object());
        L.fxGlow   = gl.value("effects", 1.0f);
        L.glowDeco = gl.value("decoName", "");
        L.decoGlow = gl.value("deco", 1.0f);

        // 点光源（"lights" を書いた層だけ）
        if (e.contains("lights"))
        {
            const json& li = e["lights"];
            const XMFLOAT3 c = Rgb(li, "decoColor", XMFLOAT3(0, 0, 0));
            L.lights    = true;
            L.ambient   = Rgb(li, "ambient", XMFLOAT3(1, 1, 1));
            L.lightCap  = li.value("cap", 1.0f);
            L.decoLight = XMFLOAT4(c.x, c.y, c.z, li.value("decoRadius", 0.0f));
        }

        // 空気の演出（書いた物だけ）
        const json am = e.value("ambience", json::object());
        PostLook::Ambience& A = L.ambience;
        if (am.contains("motes"))
        {
            const json& m = am["motes"];
            A.moteCount = m.value("count", 0);
            A.moteColor = Rgb(m, "color", A.moteColor);
            A.moteAlpha = m.value("alpha", A.moteAlpha);
            A.moteGlow  = m.value("glow", A.moteGlow);
            if (m.contains("size") && m["size"].is_array() && m["size"].size() >= 2)
            { A.moteSizeMin = m["size"][0].get<float>(); A.moteSizeMax = m["size"][1].get<float>(); }
        }
        if (am.contains("shafts"))
        {
            const json& s = am["shafts"];
            A.shafts = true;
            A.shaftColor = Rgb(s, "color", A.shaftColor);
            A.shaftAlpha = s.value("alpha", A.shaftAlpha);
        }
        if (am.contains("clouds"))
        {
            const json& c = am["clouds"];
            A.clouds = true;
            A.cloudAlpha = c.value("alpha", A.cloudAlpha);
            A.cloudSpeed = c.value("speed", A.cloudSpeed);
        }
        return L;
    }

    // 書いてある層だけ入れ替える（書き間違いのある層は読まない＝前の値のまま。他の層は使う）
    void ReadAll(const json& j)
    {
        s_weak = j.value("weak", 0.5f);
        for (auto& e : j.value("layers", json::array()))
        {
            try { s_layers[e.value("layer", 1)] = ReadLayer(e); }
            catch (...) {}
        }
    }

    void Load()
    {
        s_loaded = true;
        std::ifstream file("Assets/Data/post_look.json");
        if (!file.is_open()) return;
        json j;
        try { file >> j; }
        catch (...) { return; }
        ReadAll(j);
    }
}

const PostLook::Layer& PostLook::ForLayer(int layer)
{
    if (!s_loaded) Load();
    auto it = s_layers.find(layer);
    if (it == s_layers.end()) it = s_layers.find(1);
    if (it != s_layers.end()) return it->second;
    static const PostLook::Layer neutral = [] { PostLook::Layer L; L.post = NeutralPost(); return L; }();
    return neutral;
}

PostLook::Layer PostLook::Weak(const Layer& L)
{
    const float k = s_weak;
    auto toward1 = [k](float g) { return 1.0f + (g - 1.0f) * k; };   // 明るさの倍率は 1（そのまま）へ寄せる
    Layer W = L;
    W.post.bloom.z *= k;                 // にじみ
    W.post.bloom.w *= k;                 // 広いにじみ
    W.fxGlow   = toward1(L.fxGlow);      // 光る攻撃
    W.decoGlow = toward1(L.decoGlow);    // 光る飾り
    W.ambience.moteCount  = (int)(L.ambience.moteCount * k + 0.5f);
    W.ambience.moteGlow   = toward1(L.ambience.moteGlow);
    W.ambience.shaftAlpha = L.ambience.shaftAlpha * k;
    W.ambience.cloudAlpha = L.ambience.cloudAlpha * k;
    return W;
}

void PostLook::Reload() { Load(); }

bool PostLook::Apply(const std::string& text)
{
    const json j = json::parse(text, nullptr, false);   // 例外を投げない
    if (j.is_discarded()) return false;
    s_loaded = true;
    ReadAll(j);
    return true;
}
