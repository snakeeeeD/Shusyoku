#include "BattleCamera.h"
#include "input.h"
#include "Renderer3D.h"
#include "ScreenShake.h"
#include "Cursor.h"
#include <algorithm>
#include <cmath>

static constexpr float CELL = 1.1f;          // 1マスの大きさ（ワールド座標）
static constexpr float HOME_BACK = 0.7f;     // 初期位置はプレイヤーの少し奥を見る（手札に隠れない）

// 傾き：注視点からカメラまでの高さと、後ろへの距離（ズームを掛ける前）。tilt 1＝真上寄り（約70度・今まで）、0＝斜め（約50度）
static constexpr float HIGH_UP = 17.0f, HIGH_BACK = 6.0f;
static constexpr float LOW_UP = 13.8f, LOW_BACK = 11.6f;   // 傾けても、注視点までの距離は真上寄りと同じ（近づくと一番引いても盤面が入りきらない）
static constexpr float LOOK_DEPTH = 2.0f;     // 注視点が地面より下にある深さ（target.y = -LOOK_DEPTH）
// 戦闘開始：低い角度・寄りから始めて、設定の角度・ズームへ滑らかに（着く時は StartIntro で受け取る）
static constexpr float INTRO_DEG = 40.0f;     // 始まりの角度（注視点までの距離は同じまま）
static constexpr float INTRO_ZOOM = BattleCamera::ZOOM_MIN;
static constexpr float INTRO_HOLD = 0.1f;     // 動き出すまで止めておく秒（画面の明転の間）
static constexpr float TILT_SPEED = 14.0f;   // 傾きが変わる速さ（約0.2秒で着く）
// 使った後、斜めへ戻るまでの待ち（秒。CameraTilt の並び。傾けたまま・Off は使わない）。しっかり＝演出（約0.8秒）＋1秒
static constexpr float TILT_HOLD[] = { 0.0f, 0.4f, 1.8f, 0.0f, 0.0f };

void BattleCamera::Home(float px, float pz)
{
    m_x = px;
    m_z = pz - HOME_BACK;
    m_zoom = ZOOM_MAX;
}

void BattleCamera::ApplyAt(Renderer3D* r, float x, float z, float zoom, float tilt, float low)
{
    float sx, sz;
    ScreenShake::GetOffset(sx, sz);
    float up = LOW_UP + (HIGH_UP - LOW_UP) * tilt, back = LOW_BACK + (HIGH_BACK - LOW_BACK) * tilt;   // 注視点を軸に回す（見ている所は画面の真ん中のまま）
    float slide = 0.0f;
    if (low > 0.0f)   // 戦闘開始の低い角度へ寄せる：注視点までの距離は同じまま、角度だけ回す
    {
        const float dist = sqrtf(up * up + back * back), a0 = atan2f(up, back);
        const float a = a0 + (XMConvertToRadians(INTRO_DEG) - a0) * low;
        const float u = dist * sinf(a), b = dist * cosf(a);
        slide = LOOK_DEPTH * (b / u - back / up);   // 画面の真ん中に映る地面の点が動かないように、注視点を前後にずらす
        up = u; back = b;
    }
    XMFLOAT3 target(x + sx, -LOOK_DEPTH, z + sz - slide);
    XMFLOAT3 pos(target.x, target.y + up * zoom, target.z + back * zoom);
    r->SetCamera(pos, target, XMFLOAT3(0.0f, 1.0f, 0.0f));

    // キャラ・エフェクトの板をカメラの方へ向ける（真上寄りの時に、今までと同じ -60度になるように）
    static const float LEAN = XMConvertToDegrees(atan2f(HIGH_UP, HIGH_BACK)) + Renderer3D::DEFAULT_BILLBOARD_PITCH;
    Renderer3D::SetBillboardPitch(-(XMConvertToDegrees(atan2f(up, back)) - LEAN));
}

void BattleCamera::StartIntro(float arrive)
{
    m_intro = 0.0f;
    m_introMove = (std::max)(0.1f, arrive - INTRO_HOLD);
}

void BattleCamera::Apply(Renderer3D* r) const
{
    const float e = IntroLow();
    ApplyAt(r, m_x, m_z, m_zoom + (INTRO_ZOOM - m_zoom) * e, m_tilt, e);
}

float BattleCamera::IntroLow() const
{
    if (m_intro < 0.0f) return 0.0f;
    float u = std::clamp((m_intro - INTRO_HOLD) / m_introMove, 0.0f, 1.0f);
    u = u * u * u * (u * (u * 6.0f - 15.0f) + 10.0f);   // 動き出しと止まり際をゆっくり
    return 1.0f - u;
}

void BattleCamera::UpdateTilt(bool aiming, CameraTilt mode, float dt)
{
    m_sincePlay += dt;
    const bool high = (mode == CameraTilt::Off)
        || (mode != CameraTilt::Tilted && (aiming || m_sincePlay < TILT_HOLD[(int)mode]));   // 傾けたまま：狙う時も斜めのまま
    m_tilt += ((high ? 1.0f : 0.0f) - m_tilt) * (1.0f - expf(-dt * TILT_SPEED));
}

void BattleCamera::ClampToBoard(int cols, int rows)
{
    float halfW = (cols / 2.0f) * CELL;
    float halfH = (rows / 2.0f) * CELL;
    float f = (m_zoom > 1.0f) ? 1.0f / m_zoom : 1.0f;   // ズームアウト時に制限が狭くなる
    m_x = (std::max)((-halfW + 2.0f) * f, (std::min)((halfW - 3.0f) * f, m_x));
    m_z = (std::max)((-halfH - 1.0f) * f, (std::min)((halfH - 2.0f) * f, m_z));
}

bool BattleCamera::HandleInput(Input& in, int cols, int rows, float px, float pz)
{
    // ズーム（ホイール）
    int wheel = in.GetMouseWheelDelta();
    if (wheel != 0)
    {
        m_homing = false;   // 自分で触ったらデモ後の戻りはやめる
        m_zoom -= wheel > 0 ? ZOOM_SPEED : -ZOOM_SPEED;
        m_zoom = (std::max)(ZOOM_MIN, (std::min)(ZOOM_MAX, m_zoom));
    }

    // パン（右ドラッグ）
    bool tapped = false;
    if (in.GetMouseButtonPress(1))
    {
        POINT mp = in.GetMousePos();
        if (!m_dragging)
        {
            m_dragging = true;
            m_dragStart = mp;
            m_dragged = false;
        }
        else
        {
            float dx = (float)(mp.x - m_dragStart.x);
            float dy = (float)(mp.y - m_dragStart.y);
            if (fabsf(dx) > 1.0f || fabsf(dy) > 1.0f)
            {
                m_dragged = true;
                m_homing = false;
            }
            m_x += dx * 0.02f * m_zoom;
            m_z -= dy * 0.02f * m_zoom;
            ClampToBoard(cols, rows);   // クランプはずらした後
            m_dragStart = mp;
        }
    }
    else
    {
        tapped = m_dragging && !m_dragged;   // ドラッグせずに離した＝単押し
        m_dragging = false;
    }

    // 初期位置へ（ホイールクリック）
    if (in.GetMouseButtonTrigger(2))
    {
        m_homing = false;
        Home(px, pz);
    }
    return tapped;
}

bool BattleCamera::AimPan(float dX, float dZ, float speed, float dt)
{
    if (fabsf(dX) <= 0.01f && fabsf(dZ) <= 0.01f) return false;
    if (!m_aimPanned)
    {
        if (!m_aimReturning) { m_aimStartX = m_x; m_aimStartZ = m_z; }
        m_aimPanned = true;
    }
    m_aimReturning = false;
    float k = (std::min)(1.0f, speed * dt);
    m_x += dX * k;
    m_z += dZ * k;
    m_autoMoving = true;
    return true;
}

bool BattleCamera::AimFollow(float goalX, float goalZ, float dt)
{
    float dX = goalX - m_x, dZ = goalZ - m_z;
    // 遊び：少し離れただけでは動かず、一定以上離れたら中央まで寄る（途中で止めると端で止まって中途半端になる）
    float dist = sqrtf(dX * dX + dZ * dZ);
    if (!m_ghostFollowing && dist > AIM_FOLLOW_START) m_ghostFollowing = true;
    if (m_ghostFollowing && dist < 0.05f)             m_ghostFollowing = false;
    if (!m_ghostFollowing) { dX = 0.0f; dZ = 0.0f; }
    return AimPan(dX, dZ, AIM_FOLLOW_SPEED, dt);
}

void BattleCamera::AimEnd()
{
    if (!m_aimPanned) return;
    m_aimReturning = !m_aimKeep;
    m_aimPanned = false;
    m_aimKeep = false;
    m_ghostFollowing = false;
}

void BattleCamera::Toward(float gx, float gz, float gzoom, float dt)
{
    float k = 1.0f - expf(-dt * 5.0f);
    m_x    += (gx - m_x) * k;
    m_z    += (gz - m_z) * k;
    m_zoom += (gzoom - m_zoom) * k;
}

// 操作デモの手順。手順を増やす時は表に1行、動きは DemoGoal に足す
enum class DemoGoal { Figure8, ZoomIn, Home };
static constexpr float DEMO8_W = 2.6f;   // 八の字の横の振れ幅（約2マス半）
static constexpr float DEMO8_H = 1.4f;   // 八の字の縦の振れ幅（盤面の中央から離れすぎない）
static const struct { const wchar_t* text; const char* icon; float dur; DemoGoal goal; } DEMO[] = {
    { L"右ドラッグ：カメラを動かす",         "mouse_rdrag",  3.6f, DemoGoal::Figure8 },
    { L"ホイール：ズーム",                   "mouse_wheel",  2.0f, DemoGoal::ZoomIn },
    { L"ホイールクリック：自分の位置に戻る", "mouse_mclick", 1.8f, DemoGoal::Home   },
};
static constexpr int DEMO_N = (int)(sizeof(DEMO) / sizeof(DEMO[0]));

void BattleCamera::StartDemo()
{
    m_demoStep = 0;
    m_demoTime = 0.0f;
    m_dragging = false;
}

bool BattleCamera::DemoCaption(const wchar_t*& text, const char*& icon, float& alpha) const
{
    if (m_demoStep < 0) return false;
    text = DEMO[m_demoStep].text;
    icon = DEMO[m_demoStep].icon;
    alpha = (std::min)(1.0f, m_demoTime / 0.2f);   // 手順ごとにふわっと
    return true;
}

void BattleCamera::Update(float dt, int cols, int rows, float px, float pz)
{
    if (m_intro >= 0.0f && (m_intro += dt) >= INTRO_HOLD + m_introMove) m_intro = -1.0f;   // 戦闘開始の動きが終わった

    // 狙いカメラ：寄せる前の位置へ戻す
    if (m_aimReturning)
    {
        float k = (std::min)(1.0f, 8.0f * dt);
        m_x += (m_aimStartX - m_x) * k;
        m_z += (m_aimStartZ - m_z) * k;
        if (fabsf(m_aimStartX - m_x) < 0.01f && fabsf(m_aimStartZ - m_z) < 0.01f)
        {
            m_x = m_aimStartX;
            m_z = m_aimStartZ;
            m_aimReturning = false;
        }
    }

    float hx = px, hz = pz - HOME_BACK;   // 初期位置（ホイールクリックと同じ）
    if (m_homing)   // デモの後：初期の位置へ滑らかに戻す
    {
        Toward(hx, hz, ZOOM_MAX, dt);
        if (fabsf(hx - m_x) < 0.01f && fabsf(hz - m_z) < 0.01f && fabsf(ZOOM_MAX - m_zoom) < 0.005f)
        {
            m_x = hx; m_z = hz; m_zoom = ZOOM_MAX;
            m_homing = false;
        }
        return;
    }
    if (m_demoStep < 0) return;

    Cursor::Request(CursorKind::Camera);
    m_demoTime += dt;
    if (m_demoTime >= DEMO[m_demoStep].dur)
    {
        m_demoTime = 0.0f;
        if (++m_demoStep >= DEMO_N) { EndDemo(); return; }
    }
    float gx = hx, gz = hz, gzoom = ZOOM_MAX;   // Home＝ホイールクリックと同じ位置
    // 盤面の中央（ホイールクリックの位置と同じく、少し奥に寄せた所）
    float cx = ((cols - 1) / 2.0f - cols / 2.0f) * CELL;
    float cz = ((rows - 1) / 2.0f - rows / 2.0f) * CELL - HOME_BACK;
    switch (DEMO[m_demoStep].goal)
    {
    case DemoGoal::Figure8:   // 中央を軸に八の字を1周（中央から始まり中央で終わる）
    {
        float t = m_demoTime / DEMO[m_demoStep].dur * 6.2831853f;
        gx = cx + DEMO8_W * sinf(t);
        gz = cz + DEMO8_H * sinf(2.0f * t);
        break;
    }
    case DemoGoal::ZoomIn: gx = cx; gz = cz; gzoom = ZOOM_MIN; break;
    case DemoGoal::Home:   break;
    }
    Toward(gx, gz, gzoom, dt);
}
