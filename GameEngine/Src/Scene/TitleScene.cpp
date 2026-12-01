#include "TitleScene.h"
#include "TextureManager.h"
#include "PlayerDataManager.h"
#include "QuickPlay.h"
#include "ScreenShake.h"
#include "Se.h"
#include "Audio.h"
#include <algorithm>

namespace
{
    const float IDLE_SEC = 20.0f;                       // これだけ触らないと、いったん手札を戻して配り直す
}

TitleScene::TitleScene() : m_spriteRenderer(nullptr), m_textRenderer(nullptr) {}

TitleScene::~TitleScene()
{
    delete m_spriteRenderer;
    delete m_textRenderer;
}

bool TitleScene::Init(ID3D11Device* device, ID3D11DeviceContext* context,
    int screenWidth, int screenHeight, HWND hWnd, IDXGISwapChain* swapChain)
{
    m_screenWidth = screenWidth;
    m_screenHeight = screenHeight;

    m_spriteRenderer = new SpriteRenderer();
    if (!m_spriteRenderer->Init(device, context, screenWidth, screenHeight)) return false;
    m_textRenderer = new TextRenderer();
    if (!m_textRenderer->Init(device, context, swapChain)) return false;
    if (!m_stage.Init(device, context, screenWidth, screenHeight)) return false;

    m_break.Init(device, context);
    m_hand.Init(device, context, (float)screenWidth, (float)screenHeight,
        PlayerDataManager::HasSaveData() && !PlayerDataManager::IsRunOver());
    m_input.SetWindowHandle(hWnd);
    m_fall.Init((float)screenWidth, (float)screenHeight);
    m_fall.onUse = [this](const CardData* d) { m_stage.UseCard(d); };
    m_logo.Init((float)screenWidth);
    SetPhase(Phase::In);
    return true;
}

void TitleScene::SetPhase(Phase p)
{
    m_phase = p;
    m_phaseTime = 0.0f;
    m_idle = 0.0f;
    if (p == Phase::In) m_logo.Play();
    if (p == Phase::Out) { m_hand.TakeBack(); m_fall.SetOn(false); }
}

// 出てくる → 選べる → 20秒触らなければ、手札と題名を戻して最初から（画面が止まったままにならない）
void TitleScene::UpdatePhase(float dt)
{
    m_phaseTime += dt;
    switch (m_phase)
    {
    case Phase::In:
        if (m_logo.Done()) m_hand.Deal();          // 題名ができてから、手札 → まわりのカード
        if (m_hand.AllOut()) { m_fall.SetOn(true); SetPhase(Phase::Live); }
        break;
    case Phase::Live:
    {
        POINT mp = m_input.GetMousePos();
        bool moved = (mp.x != m_prevMouse.x || mp.y != m_prevMouse.y);
        m_prevMouse = mp;
        if (moved || m_live <= 0) m_idle = 0.0f;   // 触った／窓が開いている間は数えない
        else m_idle += dt;
        if (m_idle > IDLE_SEC) SetPhase(Phase::Out);
        break;
    }
    case Phase::Out:
        if (m_phaseTime > 0.5f) m_logo.Leave();
        if (m_phaseTime > 1.8f) SetPhase(Phase::In);
        break;
    case Phase::Leave:
        UpdateLeave(dt);
        break;
    }
}

void TitleScene::Update(float deltaTime)
{
    m_input.Update();
    m_time += deltaTime;
    if (m_live > 0) m_live--;
    UpdatePhase(deltaTime);
    m_logo.Update(deltaTime);
    m_break.Update(deltaTime);
    if (m_break.HidesScene()) return;           // 写した絵だけで画面ができる
    m_hand.Update(deltaTime, m_input.GetMousePos(), m_live > 0 && m_phase == Phase::Live, m_stage.HeroScreen());
    m_stage.Update(deltaTime);
    const bool live = m_live > 0 && m_phase == Phase::Live;
    m_fall.Update(deltaTime, m_input.GetMousePos(), live && m_hand.Hovered() == TitleMenu::None, m_stage.HeroScreen());
    m_auto -= deltaTime;
    if (m_idle < 3.0f) m_auto = (std::max)(m_auto, 1.0f);
    if (m_auto <= 0.0f && m_phase == Phase::Live && m_stage.CanUse()) { m_auto = 2.6f; m_fall.UseAny(); }
}

void TitleScene::Draw()
{
    if (!m_break.HidesScene())
    {
        m_stage.Draw();
        m_fall.Draw(m_spriteRenderer, m_textRenderer, m_time);
        m_logo.Draw(m_spriteRenderer);
        m_hand.Draw(m_spriteRenderer, m_textRenderer, m_stage.Renderer(), m_time);
    }
    m_break.Draw(m_spriteRenderer, m_stage.Renderer(), (float)m_screenWidth, (float)m_screenHeight);
}

void TitleScene::HandleInput()
{
    m_live = 2;   // 次の Update まで、マウスに反応してよい
    if (m_skipFirstFrame) { m_skipFirstFrame = false; return; }
    if (!m_input.GetMouseButtonTrigger(0)) return;
    if (m_phase == Phase::In || m_phase == Phase::Out) SkipIntro();   // 登場・配り直しの途中。このクリックではカードは選ばない
    else if (m_phase == Phase::Live)
    {
        m_idle = 0.0f;
        if (m_hand.Hovered() != TitleMenu::None) Choose(m_hand.Hovered());
        else if (m_stage.CanUse()) m_fall.UseHovered();
    }
}

void TitleScene::SkipIntro()
{
    m_logo.Skip();
    m_hand.DealNow();
    m_fall.SetOn(true);
    SetPhase(Phase::Live);
}

void TitleScene::Choose(TitleMenu menu)
{
    if (menu == TitleMenu::None) return;
    Audio::PlaySE("Assets/Sound/se/click.mp3");
    m_choice = menu;
    const bool toHero = (menu == TitleMenu::NewGame || menu == TitleMenu::Continue || menu == TitleMenu::Quick);
    m_hand.Pick(menu, toHero ? TitleHand::PickEnd::ToHero : menu == TitleMenu::Quit ? TitleHand::PickEnd::Burn : TitleHand::PickEnd::Flip);
    m_fall.SetOn(false);
    if (menu != TitleMenu::Settings) m_stage.Leave();
    SetPhase(Phase::Leave);
}

// 選んだ後：カードが真ん中へ → それぞれの演出 → 真っ黒 → 切り替え
void TitleScene::UpdateLeave(float dt)
{
    const float t = m_phaseTime, was = t - dt;
    auto at = [&](float s) { return was < s && t >= s; };   // その時刻を過ぎた瞬間
    const float ARRIVE = TitleHand::PICK_COME, READY = ARRIVE + TitleHand::PICK_END;
    const XMFLOAT2 hero = m_stage.HeroScreen(), mid(m_screenWidth / 2.0f, m_screenHeight * 0.53f);

    switch (m_choice)
    {
    case TitleMenu::NewGame:    // 構えて溜める → 一閃で画面が切れる
        if (at(READY)) m_stage.HeroReady(0, 1);
        if (at(READY + 0.43f)) { Audio::FadeOutBGM(0.10f); Se::Play(Se::Remove); }   // 音の山（0.07秒）を、光が走る瞬間に。曲もここで切れる
        if (at(READY + 0.45f)) m_stage.HeroStrike(0, 1);
        if (at(READY + 0.50f)) m_break.Start(ScreenBreakFx::Kind::Slash, hero);
        break;
    case TitleMenu::Continue:   // 構えて溜める → 乱れ切り（向きを変えて連続で振る）→ 画面が砕ける
        if (at(READY)) m_stage.HeroReady(0, 1);
        if (at(READY + 0.40f)) m_break.Start(ScreenBreakFx::Kind::Flurry, hero);
        if (at(READY + 0.40f)) { Audio::FadeOutBGM(0.35f); m_stage.HeroStrike(1, 0);  Se::Play("sword_1.mp3", 0.0f, 0.6f); }   // 曲は、最後の一太刀までに消える
        if (at(READY + 0.53f)) { m_stage.HeroStrike(-1, 0); Se::Play("sword_2.mp3", 0.0f, 0.6f); }
        if (at(READY + 0.66f)) { m_stage.HeroStrike(1, 0);  Se::Play("sword_3.mp3", 0.0f, 0.6f); }
        if (at(READY + 0.79f)) { m_stage.HeroStrike(0, 1);  Se::Play(Se::Remove); }
        break;
    case TitleMenu::Quick:      // 構えて、突進で画面をなぎ払う
        if (at(READY)) m_stage.HeroReady(1, 0);
        if (at(READY + 0.36f)) { Audio::FadeOutBGM(0.12f); Se::Play("sword_3.mp3"); }
        if (at(READY + 0.40f)) { m_stage.HideHero(); m_break.Start(ScreenBreakFx::Kind::Dash, hero); }
        break;
    case TitleMenu::Quit:       // カードが焼け、火が画面へ燃え広がる
        if (at(ARRIVE)) Se::Play(Se::CardBurn);
        if (at(ARRIVE + TitleHand::PICK_BURN)) { Audio::FadeOutBGM(0.5f); Se::Play(Se::CardBurn); m_break.Start(ScreenBreakFx::Kind::Burn, mid); }
        break;
    case TitleMenu::Settings:   // 裏返って、そのまま窓になる。閉じたら、また裏返って手札に戻る
        if (at(READY) && onOpenSettings) onOpenSettings(m_hand.PickRect());
        if (t > READY + 0.2f && m_live > 0) { m_hand.Unpick(); m_fall.SetOn(true); SetPhase(Phase::Live); }
        break;
    default: break;
    }
    if (m_break.Done() && !m_finished) { m_finished = true; Finish(); }
}

void TitleScene::Finish()
{
    switch (m_choice)
    {
    case TitleMenu::NewGame:
        if (onChangeSceneNow) onChangeSceneNow(SceneType::Field, []() { PlayerDataManager::StartNewGame(); });
        break;
    case TitleMenu::Continue:
        if (onChangeSceneNow) onChangeSceneNow(SceneType::Field, []() { PlayerDataManager::Load(); });
        break;
    case TitleMenu::Quick:
        if (onChangeSceneNow) onChangeSceneNow(SceneType::QuickSelect, []() { QuickPlay::Enter(); });
        break;
    case TitleMenu::Quit:
        if (onQuit) onQuit();
        break;
    default: break;
    }
}
