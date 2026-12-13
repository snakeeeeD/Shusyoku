#include "CameraTutorial.h"
#include <vector>

namespace
{
    enum class Goal { Pan, Zoom, Home };
    struct Step { const wchar_t* text; const char* icon; Goal goal; };

    // 手順の表。増やす時は1行足す（できたかの判定は Update の switch に1つ）
    const Step STEPS[] = {
        { L"右ドラッグでカメラを動かそう",         "mouse_rdrag",  Goal::Pan },
        { L"ホイールでズームしよう",               "mouse_wheel",  Goal::Zoom },
        { L"ホイールクリックで自分の位置に戻ろう", "mouse_mclick", Goal::Home },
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

void CameraTutorial::Draw(UiContext& ui) const
{
    const int i = m_guide.Step();
    if (i < 0 || i >= STEP_N) return;
    // 盤面を見ながら操作するので、暗幕も照らす枠もなし。手本の手のかわりにマウスの絵を窓に出す
    m_guide.Draw(ui, STEPS[i].text, std::vector<URect>(), false, ActionGuide::Demo(), STEPS[i].icon);
}
