#include "HandMotion.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace
{
    // 前からの動き：残りの距離に比例して近づく（行きすぎない）
    void Ease(float& cur, float goal, float speed, float dt) { cur += (goal - cur) * (std::min)(1.0f, speed * dt); }
}

// ばね：引く力（speed の2乗）と、揺れを止める力（damp：1で揺れない、小さいほど揺れる）
void HandMotion::Spring(float& cur, float& vel, float goal, float speed, float damp, float dt)
{
    vel += ((goal - cur) * speed * speed - vel * 2.0f * damp * speed) * dt;
    cur += vel * dt;
}

float HandMotion::HoverY(float screenH) { return screenH - CardVisual::CARD_H - CardVisual::CARD_HOVER_Y_OFFSET; }

HandMotion::Pose HandMotion::Slot(int i, int count, int hovered, int selected, float screenW, float screenH, float spacing, bool touch)
{
    const bool hov = (i == hovered), sel = (i == selected);
    const float off = i - (count - 1) / 2.0f;   // 真ん中から何枚目か
    Pose p;
    p.x = CardVisual::HandSlotX(i, count, screenW, spacing);
    if (hovered >= 0 && !hov) p.x += (i < hovered) ? -PUSH : PUSH;   // ホバー中のカードの隣を外へ避ける
    p.scale = (hov || sel) ? (touch ? TOUCH_LIFT_SCALE : LIFT_SCALE)
                           : (touch ? TOUCH_REST_SCALE : REST_SCALE);   // ホバーで拡大。指の時は大きめ
    p.rot = (hov || sel) ? 0.0f : off * 0.03f;                       // 扇形（ラジアン）。ホバー中は立てる

    const float hideY = screenH - CardVisual::CARD_HIDE_Y_OFFSET;
    if (sel)                          p.y = HoverY(screenH);
    else if (hov && selected >= 0)    p.y = hideY - 40.0f;
    else if (hov)                     p.y = HoverY(screenH);
    else                              p.y = hideY + fabsf(off) * fabsf(off) * 2.5f;   // 扇の弧（中央ほど上がる）
    return p;
}

void HandMotion::Follow(CardAnimState& a, const Pose& goal, float posSpeed, float dt, const HandSpring& sp, bool movePos)
{
    if (!sp.on)
    {
        Ease(a.currentScale, goal.scale, SPEED, dt);
        Ease(a.currentRot, goal.rot, SPEED, dt);
        if (movePos) { Ease(a.currentX, goal.x, posSpeed, dt); Ease(a.currentY, goal.y, posSpeed, dt); }
        Rest(a);
        return;
    }
    Spring(a.currentScale, a.velScale, goal.scale, SPEED, sp.scale, dt);
    Spring(a.currentRot, a.velRot, goal.rot, SPEED, sp.rot, dt);
    if (movePos)
    {
        Spring(a.currentX, a.velX, goal.x, posSpeed, sp.pos, dt);
        Spring(a.currentY, a.velY, goal.y, posSpeed, sp.pos, dt);
    }
}

void HandMotion::Kick(CardAnimState& a, const HandSpring& sp)
{
    if (sp.on) a.velRot += (rand() % 2 ? 1.0f : -1.0f) * sp.kick;
}

void HandMotion::Rest(CardAnimState& a) { a.velX = a.velY = a.velScale = a.velRot = 0.0f; }
