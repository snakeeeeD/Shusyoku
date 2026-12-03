#include "RoomScene.h"
#include "NextButton.h"
#include "PlayerDataManager.h"
#include "Audio.h"
#include "Se.h"

RoomScene::~RoomScene()
{
    delete m_spriteRenderer;
    delete m_textRenderer;
}

bool RoomScene::Init(ID3D11Device* device, ID3D11DeviceContext* context,
    int screenWidth, int screenHeight, HWND hWnd, IDXGISwapChain* swapChain)
{
    m_screenWidth = screenWidth;
    m_screenHeight = screenHeight;
    m_spriteRenderer = new SpriteRenderer();
    if (!m_spriteRenderer->Init(device, context, screenWidth, screenHeight)) return false;
    m_textRenderer = new TextRenderer();
    if (!m_textRenderer->Init(device, context, swapChain)) return false;
    m_input.SetWindowHandle(hWnd);

    const int layer = PlayerDataManager::GetData().layer;
    Se::SetFloor(layer);   // 足音をこの層の地面に
    m_art.Load("", layer);
    return true;
}

UiContext RoomScene::Ui()
{
    UiContext ui;
    ui.sprite = m_spriteRenderer; ui.text = m_textRenderer; ui.input = &m_input;
    ui.screenW = m_screenWidth; ui.screenH = m_screenHeight; ui.time = m_time;
    return ui;
}

void RoomScene::Update(float deltaTime)
{
    m_input.Update();
    m_time += deltaTime;
}

void RoomScene::Draw()
{
    UiContext ui = Ui();
    m_spriteRenderer->Begin();
    m_art.DrawFull(ui, m_time, 0.0f, 0.0f);
    m_spriteRenderer->End();
    if (m_idle) NextButton::Draw(ui, m_lastHoverKey);
}

void RoomScene::HandleInput()
{
    if (!m_input.GetMouseButtonTrigger(0) || !NextButton::Rect().has(m_input.GetMousePos())) return;
    Audio::PlaySE("Assets/Sound/se/click.mp3");
    if (onProceed) onProceed();
}
