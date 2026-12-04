#pragma once
// 戦闘の舞台（地面・飾り・マスの絵）。敵やカードの事情は知らない。BattleScene とタイトルで同じものを使う
#include <DirectXMath.h>
#include <vector>

class Renderer3D;
using namespace DirectX;

// 地面・装飾3種(絵/幅/高さ)・マスの絵(variants>1 なら _0.._n-1)・空マスの色・地面と装飾の明るさ・空気に舞う粒（effects.json の id と、1秒あたりの数）
struct BattleTheme
{
    const char* ground; const char* tex[3]; float w[3]; float h[3];
    const char* cellTex; int cellVariants; XMFLOAT4 cellCol;
    float bright = 1.0f;
    const char* ambientFx = nullptr; float ambientRate = 0.0f;
};

class BattleStage
{
public:
    struct Deco { float x, z, scale; int type; };   // type: 0=木 1=茂み 2=岩

    static constexpr float SHADOW_VIEW = 30.0f;                           // 光のカメラが写す広さ（盤面＋周りの飾り）
    static XMFLOAT3 LightDir() { return XMFLOAT3(-0.45f, -0.6f, -0.7f); } // 光の進む向き（太陽を低めにして影を長く＝隣の影と重なる）
    static BattleTheme LayerTheme(int layer);                             // 層の背景（ボスの背景は BattleScene が選ぶ）

    void PlaceDecos(int cols, int rows);                                  // 飾りを盤面の外側に置く
    void SetDecos(std::vector<Deco> decos);                               // 飾りを決めた所に置く（タイトル）
    void DrawShadowCasters(Renderer3D* r, const BattleTheme& th) const;   // 影のパスで、飾りの影を落とす
    // 光る飾りの光：テクスチャ名に glowDeco を含む飾りから、colorRadius（rgb＝色×強さ w＝届く距離）の光を出す。数を返す
    int  GlowLights(const BattleTheme& th, const char* glowDeco, const XMFLOAT4& colorRadius, XMFLOAT4* pos, XMFLOAT4* col, int max) const;
    void DrawGround(Renderer3D* r, const BattleTheme& th, bool shadowMap, const char* glowDeco = nullptr, float decoGlow = 1.0f) const;   // 地面のタイルと飾り
    static void DrawCell(Renderer3D* r, const BattleTheme& th, int col, int row,
        float x, float z, float lift, const XMFLOAT4& color);             // マス1つ（lift＝浮いた高さ）

private:
    std::vector<Deco> m_decos;
};
