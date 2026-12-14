#pragma once
#include<d3d11.h>
#include "Gpu.h"   // GPU の窓口

class Scene
{
public:
	virtual ~Scene() {};
	virtual bool Init(const Gpu& gpu,
		int screenWidth, int screenHeight, HWND hWnd) = 0;
	virtual void Update(float deltaTime) = 0;
	virtual void Draw() = 0;
	virtual void DrawImGui() {};
	virtual const char* DebugName() const { return nullptr; }   // デバッグタブ名（nullptr＝タブ無し）
	virtual void HandleInput() = 0;

};
	