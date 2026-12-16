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
    m_ops = UserOps();   // このフレームの操作を数え直す
    HandleTouch(in, cols, rows);   // 指：2本指でなぞる・ピンチ

    // ズーム（ホイール）
    int wheel = in.GetMouseWheelDelta();
    if (wheel != 0)
    {
        const float before = m_zoom;
        m_zoom -= wheel > 0 ? ZOOM_SPEED : -ZOOM_SPEED;
        m_zoom = (std::max)(ZOOM_MIN, (std::min)(ZOOM_MAX, m_zoom));
        m_ops.zoom = (m_zoom != before);   // 端で回して何も変わらなかった時は、ズームしたことにしない
    }

    // パン（右ドラッグ）
    bool tapped = false;
    if (in.GetMouseButtonPress(1))
    {
        Point mp = in.GetMousePos();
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
            if (fabsf(dx) > 1.0f || fabsf(dy) > 1.0f) m_dragged = true;
            const float bx = m_x, bz = m_z;
            m_x += dx * 0.02f * m_zoom;
            m_z -= dy * 0.02f * m_zoom;
            ClampToBoard(cols, rows);   // クランプはずらした後
            m_ops.pan += sqrtf((m_x - bx) * (m_x - bx) + (m_z - bz) * (m_z - bz));   // 実際に動いた量（盤面の端で止まった分は数えない）
            m_dragStart = mp;
        }
    }
    else
    {
        tapped = m_dragging && !m_dragged;   // ドラッグせずに離した＝単押し
        m_dragging = false;
    }

    // 初期位置へ（ホイールクリック）
    if (in.GetMouseButtonTrigger(2) || m_homeRequest)
    {
        m_homeRequest = false;
        const float bx = m_x, bz = m_z, bzoom = m_zoom;
        Home(px, pz);
        m_ops.home = (m_x != bx || m_z != bz || m_zoom != bzoom);   // もう初期の位置なら、戻したことにしない
    }
    return tapped;
}

// 指：2本指でなぞると動く（盤面をつかむ向き＝指を右へ → カメラは左へ）・広げる/すぼめると寄る/引く
//   指の本数が変わったフレームは、測り直すだけ（指の順番が入れ替わって跳ばないように）
void BattleCamera::HandleTouch(Input& in, int cols, int rows)
{
    const int n = in.FingerCount();
    if (n >= 2) m_oneOk = false;   // 2本にしたら、全部離すまで1本指では動かさない（指が減った時に跳ばないように）

    // 1本指（シーンが許した時だけ）：少し動かしてから動き始める
    if (n == 1 && m_oneOk)
    {
        const Point f = in.FingerPos(0);
        if (in.FingerCountOld() == 0) { m_oneX = (float)f.x; m_oneY = (float)f.y; m_oneDrag = false; m_onePanned = false; }   // 触れ始め
        else
        {
            if (!m_oneDrag && fabsf(f.x - m_oneX) + fabsf(f.y - m_oneY) > TOUCH_DRAG_START) m_oneDrag = m_onePanned = true;
            if (m_oneDrag) { PanByScreen(f.x - m_oneX, f.y - m_oneY, cols, rows); m_oneX = (float)f.x; m_oneY = (float)f.y; }
        }
    }
    else m_oneDrag = false;

    // 2本指：なぞる・ピンチ
    const bool was = m_pinching;
    m_pinching = (n >= 2);
    if (!m_pinching) return;
    const Point a = in.FingerPos(0), b = in.FingerPos(1);
    const float mx = (a.x + b.x) * 0.5f, my = (a.y + b.y) * 0.5f;
    const float dist = sqrtf((float)((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)));
    if (was && n == in.FingerCountOld())
    {
        const float bzoom = m_zoom;
        if (dist > 1.0f && m_pinchDist > 1.0f)   // 広げる＝寄る（ズームの値は小さい方が寄り）
            m_zoom = (std::max)(ZOOM_MIN, (std::min)(ZOOM_MAX, m_zoom * m_pinchDist / dist));
        PanByScreen(mx - m_pinchX, my - m_pinchY, cols, rows);
        if (fabsf(m_zoom - bzoom) > 0.001f) m_ops.zoom = true;
    }
    m_pinchX = mx; m_pinchY = my; m_pinchDist = dist;
}

// 指：画面の上で動いた分だけ動かす（右ドラッグと同じ向き。画面と世界の左右は逆なので、これで盤面が指についてくる）
void BattleCamera::PanByScreen(float dx, float dy, int cols, int rows)
{
    const float bx = m_x, bz = m_z;
    m_x += dx * TOUCH_PAN * m_zoom;
    m_z -= dy * TOUCH_PAN * m_zoom;
    ClampToBoard(cols, rows);
    m_ops.pan += sqrtf((m_x - bx) * (m_x - bx) + (m_z - bz) * (m_z - bz));   // 実際に動いた量（チュートリアルが見る）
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

void BattleCamera::Update(float dt)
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
}
