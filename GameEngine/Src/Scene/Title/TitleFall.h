#pragma once
// 画面の端を降ってくるカード。クリックすると、主人公へ飛んで使われる
#include "Point.h"   // 画面の上の点
#include <DirectXMath.h>
#include <functional>
#include <vector>
#include "HandMotion.h"

class SpriteRenderer;
class TextRenderer;

class TitleFall
{
public:
    std::function<void(const CardData*)> onUse;      // 主人公に届いた

    void Init(float screenW, float screenH);
    void Update(float dt, Point mouse, bool live, DirectX::XMFLOAT2 hero);
    void SetOn(bool on) { m_on = on; }               // 題名が出そろうまでは降らせない。off＝新しく降らせず、今あるカードは消していく
    bool Hovered() const { return m_hover >= 0; }
    bool UseHovered();                               // ホバー中のカードを使う
    bool UseAny();                                   // どれか1枚を勝手に使う（放置中）
    void Draw(SpriteRenderer* sr, TextRenderer* tr, float time) const;

private:
    struct Fall { const CardData* d; CardAnimState a; float x, y, vy, phase; bool fly = false; float t = 0.0f; DirectX::XMFLOAT2 from{}; };
    float Alpha(const Fall& f) const;                // 画面の縦半分より下で、だんだん消える（メニューの手札と紛れないように）
    void Spawn();
    void Launch(int i);

    std::vector<const CardData*> m_pool;
    std::vector<Fall> m_cards;
    float m_w = 0, m_h = 0, m_timer = 0.0f, m_time = 0.0f;
    int m_side = 0, m_hover = -1;
    bool m_on = false;
    float m_onAlpha = 0.0f;
};
