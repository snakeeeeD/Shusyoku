#pragma once
// マップの窓：フィールドの道・マス・現在地（ホバーでマスの説明）。帯のボタンで開いて「戻る」で閉じる（戻るの判定は SceneManager）
// 進める時は、となりのマスが点滅して押せる（進めるかどうか・押した後のことは SceneManager）
#include "UiContext.h"
#include "PanelPop.h"
#include "FieldMapView.h"
#include <string>

class MapPanel
{
public:
    void Open(const URect& from) { m_open = true; m_pop.Open(from); }   // from（帯のボタン）から広がる
    void Close() { m_open = false; m_pop.Reset(); }                      // すぐ閉じる（画面が変わる時）
    void Dismiss() { m_pop.Close(); }                                    // ボタンへ縮んで閉じる
    void Update(float dt) { if (m_pop.Update(dt)) m_open = false; }
    bool Animating() const { return m_pop.Animating(); }
    bool IsOpen() const { return m_open; }
    bool HandleClick(UiContext& ui, int& col, int& row);              // 進めるマスを押した（そのマスを返す）
    void Draw(UiContext& ui, bool canTravel, const wchar_t* note);   // note＝進めない理由（nullptr＝なし）

private:
    URect SheetRect(const UiContext& ui) const;                // 紙（描画とクリックで共有）
    FieldMapView::Grid GridOf(const URect& sheet) const { return { sheet.x + 160.0f, sheet.y + 62.0f, 52.0f, 20.0f }; }

    bool m_open = false;
    PanelPop m_pop;   // 開く・閉じる動き
    std::string m_lastHoverKey;   // ホバー音を重ねないためのキー
};
