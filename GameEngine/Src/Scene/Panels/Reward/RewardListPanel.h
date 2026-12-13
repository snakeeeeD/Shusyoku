#pragma once
// 勝った時の報酬の一覧：行を押すと受け取る（アイコンが帯へ飛ぶ）。カードの行は CardRewardPanel を開く。
// 報酬そのものはセーブデータ（PlayerData::rewards）にある。この窓は見せて渡すだけで、次にどこへ行くかは SceneManager
#include <string>
#include <vector>
#include "URect.h"
#include "UiContext.h"
#include "PlayerData.h"

class RewardListPanel
{
public:
    enum class Result { None, OpenCard, OpenRelic, Proceed };

    void Open(bool victory);              // victory＝見出しが「VICTORY!」（続きから開いた時は「報酬」）
    void Close() { m_open = false; }
    void Abandon();                       // 残りを受け取らずに、マップから先へ進んだ
    void FadeOut() { m_state = State::FadeOut; m_stateTime = 0.0f; }   // 暗さを明けて閉じる（フィールド）
    bool IsOpen() const { return m_open; }
    Result HandleInput(UiContext& ui);
    void Update(float deltaTime);
    void Draw(UiContext& ui);
    const std::vector<std::string>& CardOptions() const;   // カードの行の候補
    void CardTaken();                                      // カードを選んだ：その行を消す
    const std::vector<std::string>& RelicOptions() const;  // ボスのレリックの行の候補
    void RelicTaken();                                     // ボスのレリックを選んだ：その行を消す
    bool CardIsRare() const;                               // カードの行が、レアだけか
    int  CardRerolls() const;                              // 引き直した回数
    void SetCardOptions(const std::vector<std::string>& choices);   // 引き直した候補に替えて、回数を増やして保存
    bool RowRectOf(const std::string& id, URect& r) const;          // その id の行（合成のチュートリアルで照らす）
    void SetHold(bool on) { m_hold = on; }                          // 合成のチュートリアル中は、全部受け取っても自動で進まない

private:
    static constexpr float ROW_W = 340.0f, ROW_H = 46.0f, GAP = 10.0f, TOP = 250.0f, ICON = 34.0f;
    static constexpr float DIM = 0.70f, FADE_IN = 0.25f, DIM_OUT = 0.20f;
    static constexpr float ROW_AT = 0.35f, ROW_GAP = 0.07f, ROW_DUR = 0.18f;   // 行が並び始める・1行ごとの間・1行にかかる秒
    static constexpr float INPUT_AT = 0.60f;      // ここまでは押せない（最後の一撃の連打で受け取らないように）
    static constexpr float AUTO_NEXT = 0.80f;     // 全部受け取ってから自動で進むまで（アイコンが着くのを待つ）

    enum class State { Open, Leaving, Done, FadeOut };
    struct Gone { Reward r; float y, t; };        // 受け取った行（消える動き）

    int   FindRow(const char* kind) const;        // その種類の行の番号（-1＝無い）
    int   CardRow() const { return FindRow("card"); }
    const std::vector<std::string>& OptionsOf(int row) const;
    void  TakeRow(int row);                       // 外で渡した行を消して保存
    URect RowRect(int i) const { return { (m_sw - ROW_W) / 2.0f, m_rowY[i], ROW_W, ROW_H }; }
    URect NextRect() const { return { m_sw - 260.0f, m_sh - 94.0f, 230.0f, 48.0f }; }
    void  Take(int i, float delay);               // 受け取る（カード以外）
    void  Remove(int i);
    bool  SkipCard();                             // カードの行を取らずに消す（潔い旅の鈴で金が入ったら true）
    void  DrawRow(UiContext& ui, const Reward& r, float x, float y, float alpha, bool hover, bool textPass) const;

    int   m_sw = 1280, m_sh = 720;
    bool  m_open = false, m_victory = false;
    bool  m_hold = false;                         // 自動で進まない（合成のチュートリアル中）
    State m_state = State::Open;
    float m_time = 0.0f, m_stateTime = 0.0f, m_emptyTime = 0.0f;
    std::vector<float> m_rowY;                    // 行の今の高さ（受け取ると上へ詰まる）
    std::vector<Gone>  m_gone;
    std::string m_lastHoverKey;
};
