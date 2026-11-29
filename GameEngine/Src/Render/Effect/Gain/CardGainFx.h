#pragma once
#include <string>
class SpriteRenderer;
class TextRenderer;

// カードが手に入る演出：（見せて）→ 少しためて → 帯の「デッキ」のボタンへ飛ぶ → 着いたらボタンが弾む。
// カード獲得・ショップ・イベント・強化や合成の後で共通。どの画面でも一番上に描く（SceneManager）
namespace CardGainFx
{
    constexpr float LIFT = 0.14f, FLY = 0.40f;   // ためる秒・飛ぶ秒
    constexpr float ARRIVE = LIFT + FLY;         // 始めてから着くまで（見せる時間 hold を除く）

    void SetDeckPos(float x, float y);           // 飛ぶ先（デッキのボタンの真ん中）
    // (cx, cy)＝カードの中心。add＝枚数を着いた時に増やして見せる（デッキにはもう入れた後で呼ぶ）。hold＝先にその場で見せる秒
    void Start(const std::string& id, float cx, float cy, float scale, bool add = true, float hold = 0.0f);
    void Update(float dt);
    void Draw(SpriteRenderer* sr, TextRenderer* tr, float time);
    int   Pending();                             // まだ着いていない枚数（デッキの枚数の表示から引く）
    float DeckScale();                           // デッキのボタンの大きさ（弾み）
    void  Clear();
}
