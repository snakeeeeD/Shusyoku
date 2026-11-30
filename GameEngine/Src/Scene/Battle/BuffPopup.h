#pragma once
#include "BuffType.h"
#include "BuffInfo.h"
#include "GameObject.h"
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include <DirectXMath.h>

// バフ・デバフが付いた・働いた時に、そのキャラの頭の上に出す「アイコン＋文字」と、体のまわりの縦の線（CurtainFx）。
// バフは上がって消え、デバフは下がって消える。ワールドの位置で持ち、描く時に画面へ写す。描くのは BattleUI::DrawBuffPopups
struct BuffPopup
{
    BuffType type;
    std::wstring text;
    bool  fired = false;                    // 働いた時（線を少なく、文字を小さく）
    float x, feetY, headY, z, halfW;        // ワールド：足元・頭の上・体の幅の半分
    int   row = 0;                          // 続けて出た時の段
    int   seed = 0;                         // 線の散らばり
    float timer = 0.0f;                     // マイナス＝まだ出ない（ずらして出す）
};

class BuffPopupManager
{
public:
    static constexpr float DURATION = 1.15f;   // 出てから消えるまで
    static constexpr float STAGGER = 0.22f;    // 続けて出る時にずらす秒
    static constexpr float MOVE = 28.0f;       // 上がる・下がる量（画面のピクセル）
    static constexpr float ICON = 28.0f, TEXT = 20.0f, ROW = 28.0f;   // アイコン・文字の大きさ、段の高さ
    static constexpr float FIRED_SCALE = 0.85f;                       // 働いた時の大きさ

    static void Spawn(BuffType type, const std::wstring& text, float x, float feetY, float headY, float z, float halfW, bool fired = false)
    {
        BuffPopup* last = nullptr;   // 同じキャラで、一番新しいもの
        for (auto& p : s_popups)
        {
            if (fabsf(p.x - x) > 0.3f || fabsf(p.z - z) > 0.3f) continue;
            if (fired && p.fired && p.type == type && p.timer < 0.4f) return;   // 連続で働いた時（連撃など）は1つに
            if (!last || p.timer < last->timer) last = &p;
        }
        BuffPopup b; b.type = type; b.text = text; b.fired = fired;
        b.x = x; b.feetY = feetY; b.headY = headY; b.z = z; b.halfW = halfW;
        b.seed = (s_seed += 37);
        if (last && last->timer < DURATION * 0.75f)   // まだ出ている：少し遅らせて、次の段に
        {
            b.timer = -(std::max)(0.0f, STAGGER - last->timer);
            b.row = (last->row + 1) % 5;
        }
        s_popups.push_back(b);
    }

    // 効果が働いた時（名前だけ・線は半分）。働いた所から1行で呼ぶ
    static void Fired(const GameObject& u, BuffType type)
    {
        Spawn(type, BuffInfo::Get(type).name, u.worldX, u.worldY, u.worldY + u.height + 0.15f, u.worldZ, u.width * 0.5f, true);
    }

    static void Update(float dt)
    {
        for (int i = (int)s_popups.size() - 1; i >= 0; i--)
            if ((s_popups[i].timer += dt) >= DURATION) s_popups.erase(s_popups.begin() + i);
    }

    static void Clear() { s_popups.clear(); }
    static const std::vector<BuffPopup>& GetAll() { return s_popups; }

    // 見た目：出た瞬間にぽんと大きく → 戻る。動いて、終わりの3割で消える。outMove＝上がる・下がる量（ピクセル）
    static void GetVisual(const BuffPopup& p, float& outMove, float& outAlpha, float& outScale)
    {
        float r = p.timer / DURATION, v = 1.0f - r, pop = 1.0f - (std::min)(1.0f, p.timer / 0.13f);
        outMove = MOVE * (1.0f - v * v * v);
        outAlpha = (std::min)(1.0f, p.timer / 0.06f) * (r < 0.68f ? 1.0f : v / 0.32f);
        outScale = (1.0f + 0.55f * pop * pop) * (p.fired ? FIRED_SCALE : 1.0f);
    }

    // 文字の色（暗い色のバフも読めるように、明るくする）／線の色（バフは明るく、デバフは暗く）
    static DirectX::XMFLOAT4 TextColor(BuffType t)
    {
        DirectX::XMFLOAT4 c = BuffInfo::Get(t).color;
        float m = (std::max)({ c.x, c.y, c.z, 0.01f });
        return { 0.25f + 0.75f * c.x / m, 0.25f + 0.75f * c.y / m, 0.25f + 0.75f * c.z / m, 1.0f };
    }
    static DirectX::XMFLOAT4 LineColor(BuffType t)
    {
        DirectX::XMFLOAT4 c = BuffInfo::Get(t).color;
        if (IsDebuff(t)) return { 0.08f + 0.55f * c.x, 0.55f * c.y, 0.12f + 0.55f * c.z, 1.0f };
        return { 0.35f + 0.65f * c.x, 0.35f + 0.65f * c.y, 0.35f + 0.65f * c.z, 1.0f };
    }

private:
    static inline std::vector<BuffPopup> s_popups;
    static inline int s_seed = 0;
};
