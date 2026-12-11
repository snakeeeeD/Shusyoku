#pragma once
#include "PostLook.h"
#include <vector>

class Renderer3D;

// 戦闘の空気の演出（HD-2D の雰囲気）：漂う光の粒・光の筋・地面を流れる雲の影。数値は post_look.json の層ごとの "ambience"（書いた物だけ出る）
// 考えの邪魔にならないよう、どれもゆっくり・うすく。雲はマスの後・敵の範囲とキャラの前に描くので、範囲とキャラは暗くしない
class AmbienceFx
{
public:
    void Update(float dt) { m_time += dt; }   // 時間は戻さず増やし続ける（0 に戻すと揺れがワープする）
    void DrawClouds(Renderer3D* r, const PostLook::Ambience& a) const;   // 地面とマスの上
    void DrawMotes(Renderer3D* r, const PostLook::Ambience& a);          // 盤面の上の空中
    void DrawShafts(Renderer3D* r, const PostLook::Ambience& a) const;   // 画面の上から（UI の下・後処理の中）

private:
    struct Mote { float x, y, z, phase, speed, sizeT; };   // sizeT：大きさ（0＝最小〜1＝最大）
    void MakeMotes(int count);

    std::vector<Mote> m_motes;
    float m_time = 0.0f;
};
