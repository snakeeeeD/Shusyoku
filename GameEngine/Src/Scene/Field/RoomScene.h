#pragma once
// 部屋：イベント・休憩・財宝・旅立ちの画面。中身（選択肢など）は SceneManager の窓（EventPanel・RestPanel）が描く。
// 何も無い時（つづきから始めて、選び終わっている時など）は、層の絵と「先に進む」だけ
#include "Scene.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "EventArt.h"
#include "input.h"
#include <functional>

class RoomScene : public Scene
{
public:
    ~RoomScene() override;
    bool Init(ID3D11Device* device, ID3D11DeviceContext* context,
        int screenWidth, int screenHeight, HWND hWnd, IDXGISwapChain* swapChain) override;
    void Update(float deltaTime) override;
    void Draw() override;
    void HandleInput() override;
    void SetIdle(bool idle) { m_idle = idle; }   // 窓が何も開いていない（「先に進む」を出す）

    std::function<void()> onProceed;                              // 「先に進む」

private:
    UiContext Ui();

    SpriteRenderer* m_spriteRenderer = nullptr;
    TextRenderer*   m_textRenderer = nullptr;
    Input    m_input;
    EventArt m_art;
    std::string m_lastHoverKey;
    int   m_screenWidth = 0, m_screenHeight = 0;
    float m_time = 0.0f;
    bool  m_idle = false;
};
