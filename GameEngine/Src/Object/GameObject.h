#pragma once
#include "Se.h"
#include "HpBar.h"
#include "MoveFeel.h"

#include <d3d11.h>
#include <DirectXMath.h>
#include <vector>
#include <utility>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）
using namespace DirectX;

class GameObject
{
public:
    GameObject();
    virtual ~GameObject() {}

    virtual void Update(float deltaTime) {}
    virtual void Draw(class SpriteRenderer* renderer);      // 2D描画
    virtual void Draw3D(class Renderer3D* renderer);        // 3D描画

    // 2D用（UI、タイトル、フィールドなど）
    float x, y;
    float width, height;
    float rotation;

    // 3D用（バトル）
    float worldX, worldY, worldZ;
    int gridCol, gridRow;

    // 共通
    TextureRef texture;
    XMFLOAT4 color;
    bool isActive;

    // 移動アニメーション
    float m_startWorldX = 0, m_startWorldZ = 0;
    float m_targetWorldX = 0, m_targetWorldZ = 0;
    float m_moveTimer = 0;
    float m_moveDuration = 0.25f;
    bool m_isMoving = false;
    bool m_moveLinear = false;
    MoveFeel m_feel;   // 移動の手応え（土ぼこり・跳ねる・残像・光る跡）

    void StartMove(float toX, float toZ, float duration = 0.3f, bool linear = false, bool sound = true)
    {
        if (sound) Se::Play(Se::StepFile(), 0.08f);   // 足音（同時に動いても間引く）
        float planned = m_walkPoints.empty() ? 0.0f : (float)(m_walkPoints.size() - m_walkIndex);   // 歩きの経路なら残りのマス数
        m_feel.OnMoveStart(worldX, worldZ, toX, toZ, planned);
        m_startWorldX = worldX;
        m_startWorldZ = worldZ;
        m_targetWorldX = toX;
        m_targetWorldZ = toZ;
        m_moveTimer = 0;
        m_moveDuration = duration;
        m_moveLinear = linear;
        m_isMoving = true;
    }

    void UpdateMove(float deltaTime)
    {
        if (!m_isMoving) { m_feel.Update(deltaTime, false, 1.0f, worldX, worldZ); return; }   // 止まっている間も、つぶれや残像は消えていく
        m_moveTimer += deltaTime;
        float t = m_moveTimer / m_moveDuration;
        if (t >= 1.0f) { t = 1.0f; m_isMoving = false; }
        float ease = m_moveLinear ? t : t * t * (3.0f - 2.0f * t);
        worldX = m_startWorldX + (m_targetWorldX - m_startWorldX) * ease;
        worldZ = m_startWorldZ + (m_targetWorldZ - m_startWorldZ) * ease;
        m_feel.Update(deltaTime, true, ease, worldX, worldZ);   // 次のマスへ進む前に（着地をこのマスで数える）

        // 経路が残っていれば次のマスへ（空白フレーム無しで連続）
        if (!m_isMoving && !m_walkPoints.empty())
        {
            m_walkIndex++;
            if (m_walkIndex < (int)m_walkPoints.size())
                StartMove(m_walkPoints[m_walkIndex].first, m_walkPoints[m_walkIndex].second,
                    m_walkStepDur, true);
            else
                m_walkPoints.clear();
        }
    }

    std::vector<std::pair<float, float>> m_walkPoints;   // 通過するワールド座標
    int   m_walkIndex = 0;
    float m_walkStepDur = 0.12f;

    // 経路に沿って1マスずつ等速で歩く
    void StartWalk(const std::vector<std::pair<float, float>>& pts, float stepDur = 0.1f)
    {
        if (pts.empty()) return;
        m_walkPoints = pts;
        m_walkIndex = 0;
        m_walkStepDur = stepDur;
        StartMove(pts[0].first, pts[0].second, stepDur, true);
    }

    // 今の歩きの続きに経路をつなぐ（歩いていなければそのまま歩く）
    void AppendWalk(const std::vector<std::pair<float, float>>& pts, float stepDur = 0.1f)
    {
        if (m_walkPoints.empty()) { StartWalk(pts, stepDur); return; }
        m_walkPoints.insert(m_walkPoints.end(), pts.begin(), pts.end());
        m_walkStepDur = stepDur;
    }

    bool IsMoving() const { return m_isMoving; }

    // ランジ（攻撃突進）アニメーション
    float m_lungeOriginX = 0, m_lungeOriginZ = 0;
    float m_lungePeakX = 0, m_lungePeakZ = 0;
    float m_lungeTimer = 0;
    float m_lungeDuration = 0.25f;
    bool m_isLunging = false;

    void StartLunge(float toX, float toZ, float duration = 0.3f)
    {
        m_lungeOriginX = worldX;
        m_lungeOriginZ = worldZ;
        float ratio = 0.3f;
        m_lungePeakX = worldX + (toX - worldX) * ratio;
        m_lungePeakZ = worldZ + (toZ - worldZ) * ratio;
        m_lungeTimer = 0;
        m_lungeDuration = duration;
        m_isLunging = true;
    }

    void UpdateLunge(float deltaTime)
    {
        if (!m_isLunging) return;
        m_lungeTimer += deltaTime;
        float t = m_lungeTimer / m_lungeDuration;
        if (t >= 1.0f)
        {
            m_isLunging = false;
            worldX = m_lungeOriginX;
            worldZ = m_lungeOriginZ;
            return;
        }
        float lunge;
        if (t < 0.5f)
        {
            float h = t * 2.0f;
            lunge = h * h * (3.0f - 2.0f * h);
        }
        else
        {
            float h = (t - 0.5f) * 2.0f;
            lunge = 1.0f - h * h * (3.0f - 2.0f * h);
        }
        worldX = m_lungeOriginX + (m_lungePeakX - m_lungeOriginX) * lunge;
        worldZ = m_lungeOriginZ + (m_lungePeakZ - m_lungeOriginZ) * lunge;
    }

    bool IsLunging() const { return m_isLunging; }

    // ジャンプ（範囲攻撃などの見せ）
    float m_jumpTimer = 0;
    float m_jumpDuration = 0.4f;
    float m_jumpHeight = 0.6f;
    float m_jumpBaseY = 0;
    bool  m_isJumping = false;

    void StartJump(float height = 0.6f, float duration = 0.4f)
    {
        m_jumpBaseY = worldY;
        m_jumpHeight = height;
        m_jumpDuration = duration;
        m_jumpTimer = 0;
        m_isJumping = true;
    }

    void UpdateJump(float deltaTime)
    {
        if (!m_isJumping) return;
        m_jumpTimer += deltaTime;
        float t = m_jumpTimer / m_jumpDuration;
        if (t >= 1.0f) { m_isJumping = false; worldY = m_jumpBaseY; return; }
        worldY = m_jumpBaseY + sinf(t * 3.14159f) * m_jumpHeight;   // 0→上→0
    }

    bool IsJumping() const { return m_isJumping; }

    float GetJumpScale() const
    {
        if (!m_isJumping) return 1.0f;
        float t = m_jumpTimer / m_jumpDuration;
        return 1.0f + sinf(t * 3.14159f) * 0.18f;   // 跳ねる瞬間に一瞬大きく
    }

    // HP表示アニメーション
    float m_displayHp = 0.0f;
    virtual int GetHp() const { return 0; }
    float GetDisplayHp() const { return m_displayHp; }
    void SnapDisplayHp() { m_displayHp = (float)GetHp(); }

    void UpdateDisplayHp(float deltaTime)
    {
        m_displayHp = HpBar::StepDisplay(m_displayHp, GetHp(), deltaTime);
    }

    // 被弾フラッシュ
    float m_hitFlash = 0.0f;
    static constexpr float HIT_FLASH_DUR = 0.25f;

    void StartHitFlash() { m_hitFlash = 1.0f; }

    void UpdateHitFlash(float deltaTime)
    {
        if (m_hitFlash <= 0.0f) return;
        m_hitFlash -= deltaTime / HIT_FLASH_DUR;
        if (m_hitFlash < 0.0f) m_hitFlash = 0.0f;
    }

    // 描画に使う色（乗算なので、赤以外を落として染める）
    XMFLOAT4 GetDrawColor() const
    {
        if (m_hitFlash <= 0.0f) return color;
        float k = 1.0f - 0.85f * m_hitFlash;
        return XMFLOAT4(color.x, color.y * k, color.z * k, color.w);
    }
};