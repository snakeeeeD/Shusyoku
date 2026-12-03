#pragma once
// 「先に進む」ボタン（イベント・休憩・何も無い部屋で共通）。押すとマップの窓が開く
#include "UiContext.h"
#include "UiWindow.h"
#include <string>

namespace NextButton
{
    constexpr float W = 240.0f, H = 46.0f;
    inline URect Rect() { return { 930.0f - W / 2.0f, 602.0f, W, H }; }   // 右の欄の一番下（描画とクリックで共有）

    inline void Draw(UiContext& ui, std::string& hoverKey)
    {
        const URect r = Rect();
        const bool hov = UiHover(r.x, r.y, r.w, r.h, ui.input->GetMousePos(), "next", hoverKey);
        const URect b = ui.Lifted(r);
        ui.sprite->Begin();
        UiWindow::Button(ui.sprite, TextureManager::Get("white"), b.x, b.y, b.w, b.h, hov ? XMFLOAT4(0.37f, 0.53f, 0.37f, 1.0f) : XMFLOAT4(0.27f, 0.43f, 0.27f, 1.0f));
        ui.sprite->End();
        ui.text->Begin();
        ui.text->DrawTextInRect(L"先に進む", b.x, b.y, b.w, b.h, 20.0f, D2D1::ColorF(1, 1, 1));
        ui.text->End();
    }
}
