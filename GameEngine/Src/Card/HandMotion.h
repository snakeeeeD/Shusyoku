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
    struct Pose { float x, y, scale, rot; };

    float HoverY(float screenH);          // 持ち上がった時の高さ
    // i 番目のカードが居るべき所（扇・ホバー・選択）。spacing＝カードの間隔
    Pose  Slot(int i, int count, int hovered, int selected, float screenW, float screenH,
        float spacing = CardVisual::CARD_SPACING);
    // 目標へ1フレーム近づける。movePos＝位置も動かすか（出たばかりのカードは大きさと傾きだけ）
    void  Follow(CardAnimState& a, const Pose& goal, float posSpeed, float dt, const HandSpring& sp, bool movePos = true);
    void  Kick(CardAnimState& a, const HandSpring& sp);   // ホバーした瞬間に軽く揺らす（ばねの時だけ）
    void  Spring(float& cur, float& vel, float goal, float speed, float damp, float dt);   // ばね1つ（題名の布などにも）
    void  Rest(CardAnimState& a);         // 速さを0に（別の動きをしている間）
}
