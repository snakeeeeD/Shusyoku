#pragma once
// 休憩：回復／カードを強化（デッキの強化モードへ）。右の欄に選択肢、左は挿絵（イベントと同じ見せ方）。
// 「先に進む」はいつでも押せる（何もせずに進める）。「休憩中」は強化の画面に行っている間も続く（Active）
#include "URect.h"
#include "UiContext.h"
#include "EventArt.h"
#include <string>

class RestPanel
{
public:
    enum class Action { None, Proceed, Upgrade };   // Proceed＝「先に進む」、Upgrade＝デッキの強化へ

    void Open();                                                         // 休憩マスに入った
    void Show() { m_shown = true; m_armed = false; }                     // 強化の画面から戻る
    void Hide() { m_shown = false; }                                     // 強化の画面へ行く（休憩は続いている）
    void End()  { m_shown = false; m_active = false; }                   // 休憩を終える（画面が変わった）
    void Leave() { m_used[0] = m_used[1] = true; }                       // マップで先へ進んだ：戻ってきても、もうできない
    bool IsShown() const { return m_shown; }   // 2択の画面が出ている
    bool Active() const { return m_active; }   // 休憩中（強化の画面に行っている間も）
    bool Used() const { return m_used[0] || m_used[1]; }   // 回復か強化を、もうした
    void UpgradeDone();                                    // 強化が終わった

    Action HandleInput(UiContext& ui);         // 押し始めが画面の中のクリックだけ受け付ける
    void   Update(float dt) { m_time += dt; }
    void   Draw(UiContext& ui);

private:
    static constexpr int REST_HEAL = 20;
    static int HealAmount();            // 実際に回復する量（20＋レリック）
    bool CanUse(int i) const;           // どちらか1つ（鍛冶の寝袋があれば両方）
    URect BtnRect(int i) const { return { 660.0f, 446.0f + i * 72.0f, 540.0f, 60.0f }; }   // 0=回復 1=強化（描画とクリックで共有）
    bool m_shown = false, m_active = false;
    bool m_armed = false;               // 押下が休憩画面の中で始まった（その「離す」だけ有効）
    bool m_used[2] = { false, false };  // もうした（0=回復 1=強化）
    std::wstring m_note;                // 上の文（したことで変わる）
    EventArt m_art;
    float m_time = 0.0f;                // 開いてからの秒
    std::string m_lastHoverKey;
};
