#include "Game.h"
#include "input.h"
#include <cstdlib>
#include <random>

Game::~Game()
{
    Telemetry::Instance().Shutdown();
    delete m_sceneManager;
}

bool Game::Init(const Gpu& gpu,
    int screenWidth, int screenHeight)
{
    m_sceneManager = new SceneManager();
    bool ok = m_sceneManager->Init(gpu, screenWidth, screenHeight);
    // ゲーム全体の乱数（rand：山札・報酬・敵など）の種。起動ごとに変える
    //   前は Telemetry::Init の中で GetTickCount から決めていた。決める時機（ここ）は変えていない
    std::srand(std::random_device{}());
    Telemetry::Instance().Init("v0.1");
    return ok;
}

void Game::Update(float deltaTime)
{
    m_sceneManager->Update(deltaTime);

    // F8: その場フィードバックマーカー（今の層/階/シーン付きで記録）
    bool f8 = Input::IsKeyDown(Key::F8);
    if (f8 && !m_prevF8)
        Telemetry::Instance().Log("feedback", { {"marker", ++m_feedbackCount} });
    m_prevF8 = f8;
}

void Game::Draw()
{
    m_sceneManager->Draw();
}

void Game::DrawImGui()
{
    m_sceneManager->DrawImGui();
}

void Game::HandleInput()
{
    m_sceneManager->HandleInput();
}