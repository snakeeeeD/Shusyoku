#pragma once
// 手札の並び方と動き。戦闘の手札と、タイトルの札で同じものを使う
#include "CardVisual.h"
#include "AnimTune.h"

struct CardAnimState {
    float currentX, currentY;
    float currentScale = 1.0f;
    float currentRot = 0.0f;
    float holdTimer = 0.0f;       // >0 の間は山札で待機（見えない・押せない）
    float peekTimer = -1000.0f;   // 呪い(保留)の中央往復。-1000=無効 / -delay~で予約
    float velX = 0.0f, velY = 0.0f, velScale = 0.0f, velRot = 0.0f;   // ばねで動かす時の速さ
};

namespace HandMotion
{
    constexpr float SPEED = 12.0f;        // 手札が目標へ向かう速さ
    constexpr float PUSH = 18.0f;         // ホバーしたカードの隣が避ける量
    constexpr float REST_SCALE = 1.2f;          // 手札で休んでいる時の大きさ
    constexpr float LIFT_SCALE = 1.4f;          // ホバー・選んだ時
    constexpr float TOUCH_REST_SCALE = 1.45f;   // 指の時（スマホの画面では小さく見えるので大きめに）
    constexpr float TOUCH_LIFT_SCALE = 1.6f;
    constexpr float TOUCH_SPACING = 88.0f;      // 指の時の間隔（大きくした分だけ広げる）
    constexpr float TOUCH_HAND_W = 720.0f;      // 指の時、手札が広がってよい幅（多い時は詰めて、左下の窓にかぶらない）
    struct Pose { float x, y, scale, rot; };

    float HoverY(float screenH);          // 持ち上がった時の高さ
    // i 番目のカードが居るべき所（扇・ホバー・選択）。spacing＝カードの間隔
    Pose  Slot(int i, int count, int hovered, int selected, float screenW, float screenH,
        float spacing = CardVisual::CARD_SPACING, bool touch = false);   // touch＝指の時の大きさ
    // 目標へ1フレーム近づける。movePos＝位置も動かすか（出たばかりのカードは大きさと傾きだけ）
    void  Follow(CardAnimState& a, const Pose& goal, float posSpeed, float dt, const HandSpring& sp, bool movePos = true);
    void  Kick(CardAnimState& a, const HandSpring& sp);   // ホバーした瞬間に軽く揺らす（ばねの時だけ）
    void  Spring(float& cur, float& vel, float goal, float speed, float damp, float dt);   // ばね1つ（題名の布などにも）
    void  Rest(CardAnimState& a);         // 速さを0に（別の動きをしている間）
}
