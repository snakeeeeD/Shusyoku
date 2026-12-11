#pragma once
#include "Se.h"

enum class TurnBannerType { None, Player, Enemy, BattleStart };

class TurnBanner
{
public:
    static constexpr float DEFAULT_TIME = 1.0f;   // プレイヤー／敵のターンの帯を出す長さ
    static void Show(TurnBannerType type, float duration = DEFAULT_TIME)
    {
        m_type = type; m_timer = duration; m_total = duration; m_next = TurnBannerType::None;
        if (type == TurnBannerType::Player) Se::Play(Se::TurnPlayer);   // 帯が出た瞬間。戦闘開始の帯は鳴らさない
        if (type == TurnBannerType::Enemy)  Se::Play(Se::TurnEnemy);
    }
    static void ShowThen(TurnBannerType first, TurnBannerType then, float duration = DEFAULT_TIME)
    {
        Show(first, duration); m_next = then;      // firstの後にthenを自動表示
    }
    static void Update(float dt)
    {
        if (m_timer <= 0.0f) return;
        m_timer -= dt;
        if (m_timer <= 0.0f)
        {
            m_timer = 0.0f;
            if (m_next != TurnBannerType::None) Show(m_next);   // 予約された次へ
        }
    }
    static bool IsActive() { return m_timer > 0.0f && m_type != TurnBannerType::None; }
    static TurnBannerType GetType() { return m_type; }
    static float GetElapsed() { return m_total - m_timer; }   // 出てからの秒
    static float GetTotal() { return m_total; }               // 出している長さ
    static void  SetTurnNumber(int n) { m_turnNo = n; }       // プレイヤーターンの帯に「◯ターン目」と出す数
    static int   GetTurnNumber() { return m_turnNo; }
    static void Clear() { m_timer = 0.0f; m_type = TurnBannerType::None; m_next = TurnBannerType::None; }
private:
    static inline TurnBannerType m_type = TurnBannerType::None;
    static inline TurnBannerType m_next = TurnBannerType::None;
    static inline float m_timer = 0.0f;
    static inline float m_total = 1.1f;
    static inline int   m_turnNo = 1;
};