#pragma once
#include "Scene.h"
#include "SceneType.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "TextureManager.h"
#include "PlayerDataManager.h"
#include "input.h"
#include "URect.h"
#include <functional>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）

class ResultScene : public Scene
{
public:
    ResultScene();
    ~ResultScene();
    bool Init(ID3D11Device* device, ID3D11DeviceContext* context,
        int screenWidth, int screenHeight, HWND hWnd, IDXGISwapChain* swapChain) override;
    void Update(float deltaTime) override;
    void Draw() override;
    void HandleInput() override;

    std::function<void(SceneType)> onChangeScene;    std::function<void(SceneType, std::function<void()>)> onChangeSceneBlack;
    void SetCleared(bool c) { m_cleared = c; }

private:
    SpriteRenderer* m_spriteRenderer = nullptr;
    TextRenderer* m_textRenderer = nullptr;
    Input m_input;
    TextureRef m_whiteTexture = nullptr;
    int m_screenWidth = 0, m_screenHeight = 0;
    HWND m_hWnd = nullptr;
    bool m_cleared = false;
    float m_timer = 0.0f;

    // クイックプレイ終了時のボタン（描画と判定で共有）
    URect MainBtn() const { return { m_screenWidth / 2.0f - 290.0f, m_screenHeight / 2.0f + 80.0f, 270.0f, 56.0f }; }
    URect TitleBtn() const { return { m_screenWidth / 2.0f + 20.0f, m_screenHeight / 2.0f + 80.0f, 270.0f, 56.0f }; }
};