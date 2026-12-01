#pragma once
// 窓の出し方（窓で共通）：押したボタンやカードの場所から窓が広がり、閉じるとそこへ縮む。
// 窓は Begin と End の間に中身を描くだけ（位置の計算・判定は、開ききった時のまま）。暗幕は Begin の前に、濃さへ Grow() を掛けて描く
#include "URect.h"
#include "UiContext.h"

class PanelPop
{
public:
    void Open(const URect& from, bool flip = false);   // flip＝from が裏返って、そのまま窓になる（タイトルの設定のカード）
    void Reset() { m_on = m_closing = false; }         // 演出なし（すぐ出る・すぐ消える）
    bool Close();                                      // 縮み始める。演出なしで開いていたら false（その場で閉じる）
    bool Update(float dt);                             // 縮みきったら true
    bool Animating() const;                            // 開いている途中・閉じている途中（押せない）
    float Grow() const;                                // 広がり具合（0＝from の大きさ、1＝開ききった）

    void Begin(UiContext& ui, const URect& panel) const;   // ここから End まで、panel が from から広がるように伸び縮みさせて描く
    void End(UiContext& ui) const;

private:
    float FlipTime() const;
    float GrowTime() const;

    bool  m_on = false, m_closing = false, m_flip = false;
    URect m_from{};
    float m_t = 0.0f;   // 開き始めてからの秒数（閉じる時は減っていく）
};
