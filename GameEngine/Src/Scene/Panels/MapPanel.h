#pragma once
// マップの窓：フィールドの道・マス・現在地（ホバーでマスの説明）。帯のボタンで開いて「戻る」で閉じる（戻るの判定は SceneManager）
#include "UiContext.h"
#include "PanelPop.h"

class MapPanel
{
public:
    void Open(const URect& from) { m_open = true; m_pop.Open(from); }   // from（帯のボタン）から広がる
    void Close() { m_open = false; m_pop.Reset(); }                      // すぐ閉じる（画面が変わる時）
    void Dismiss() { m_pop.Close(); }                                    // ボタンへ縮んで閉じる
    void Update(float dt) { if (m_pop.Update(dt)) m_open = false; }
    bool Animating() const { return m_pop.Animating(); }
    bool IsOpen() const { return m_open; }
    void Draw(UiContext& ui);

private:
    bool m_open = false;
    PanelPop m_pop;   // 開く・閉じる動き
};
