#include "CameraTutorial.h"
#include "UiContext.h"   // 指かどうか（ui.input）
#include <vector>

namespace
{
    enum class Goal { Pan, Zoom, Home };
    struct Step { const wchar_t* text; const char* icon; const wchar_t* touchText; const char* touchIcon; Goal goal; };   // touch＝指の時

    // 手順の表。増やす時は1行足す（できたかの判定は Update の switch に1つ）
    const Step STEPS[] = {
        { L"右ドラッグでカメラを動かそう",         "mouse_rdrag",  L"盤面を指でなぞってカメラを動かそう",         "touch_pan",   Goal::Pan },
        { L"ホイールでズームしよう",               "mouse_wheel",  L"2本指で広げたりつまんだりしてズームしよう", "touch_pinch", Goal::Zoom },
        { L"ホイールクリックで自分の位置に戻ろう", "mouse_mclick", L"左下のボタンで自分の位置に戻ろう",           "touch_home",  Goal::Home },
    };
    constexpr int   STEP_N = (int)(sizeof(STEPS) / sizeof(STEPS[0]));
    constexpr float PAN_NEED = 1.6f;   // 右ドラッグで動かしてほしい量（ワールド。1マス＝1.1）
}

void CameraTutorial::Start()
{
    m_lastStep = -1;
    m_panned = 0.0f;
    m_guide.Start(STEP_N);
}

void CameraTutorial::Update(float dt, const BattleCamera::UserOps& ops)
{
    const int i = m_guide.Step();
    if (i != m_lastStep) { m_lastStep = i; m_panned = 0.0f; }   // 手順が変わったら数え直す
    if (i >= 0 && i < STEP_N && !m_guide.ShowingOk())
    {
        bool done = false;
        switch (STEPS[i].goal)
        {
        case Goal::Pan:  m_panned += ops.pan; done = m_panned >= PAN_NEED; break;
        case Goal::Zoom: done = ops.zoom; break;
        case Goal::Home: done = ops.home; break;
        }
        if (done) m_guide.Pass();
    }
    m_guide.Update(dt);
}

void CameraTutorial::Draw(UiContext& ui, const URect& homeButton) const
{
    const int i = m_guide.Step();
    if (i < 0 || i >= STEP_N) return;
    // 盤面を見ながら操作するので、暗幕はなし。手本の手のかわりに操作の絵（マウスか指）を窓に出す
    // 指の時は指の文と絵。戻す手順では、左下の戻すボタンを枠で照らす（暗くはしない）
    const bool touch = ui.input && ui.input->IsTouch();
    std::vector<URect> spots;
    if (touch && STEPS[i].goal == Goal::Home) spots.push_back(homeButton);
    m_guide.Draw(ui, touch ? STEPS[i].touchText : STEPS[i].text, spots, false, ActionGuide::Demo(),
        touch ? STEPS[i].touchIcon : STEPS[i].icon);
}
