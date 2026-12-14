#pragma once
#include "Gpu.h"   // GPU の窓口
#include"SpriteRenderer.h"
#include <d3d11.h>
#include "input.h"
#include "GridMap.h"
#include "SceneManager.h"
#include "Telemetry.h" 

class Game
{
public:
    ~Game();

    bool Init(const Gpu& gpu,
        	int screenWidth, int screenHeight, HWND hWnd);
    void Update(float deltaTime);
    void Draw();
    void DrawImGui();
    void HandleInput();

private:
    SceneManager* m_sceneManager = nullptr;

    bool m_prevF8 = false;      // F8エッジ検出用
    int  m_feedbackCount = 0;   // フィードバック通し番号
};
