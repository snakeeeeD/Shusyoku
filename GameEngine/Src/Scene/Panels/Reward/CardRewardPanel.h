#pragma once
// カード獲得の窓：3枚から1枚選ぶ（スキップできる）。戦闘の勝利・イベントの上に重ねて開く。
// 選んだ後にどこへ行くかは SceneManager（窓は結果を返すだけ）
#include <string>
#include <vector>
#include "URect.h"
#include "UiContext.h"

class CardRewardPanel
{
public:
    enum class Result { None, Picked, Skipped, Reroll };   // Reroll＝引き直す（候補を作るのは外）

    void Open(const std::vector<std::string>& choices, bool canReturn, int rerolls);   // canReturn＝報酬の一覧から（「スキップ」でなく「戻る」）／rerolls＝引き直せる回数
    void Reroll(const std::vector<std::string>& choices);                              // 新しい候補を配り直す
    const std::vector<std::string>& Choices() const { return m_choices; }
    bool CardsRect(float& x, float& y, float& w, float& h) const;   // 並んだカード全部を囲む枠（チュートリアルで照らす）
    void Close() { m_open = false; }
    bool IsOpen() const { return m_open; }
    Result HandleInput(UiContext& ui);    // 選んだ・スキップした動きが終わったら返す
    void Update(float deltaTime);
    void FadeOut() { m_state = State::FadeOut; m_stateTime = 0.0f; }   // 暗さを明けて閉じる（フィールドに戻る時。戦闘からは暗いまま移る）
    void Draw(UiContext& ui);

private:
    static constexpr float SEL_GAP = 30.0f;     // カードの間
    static constexpr float HOVER_UP = 20.0f;    // マウスを乗せたカードが浮く量
    static constexpr float SEL_SCALE = 2.0f;    // 報酬のカードの大きさ（1倍＝100x140）。手札より大きくして、説明と札を読みやすく
    static constexpr float DIM = 0.87f;         // 後ろの画面の暗さ
    static constexpr float FADE_IN = 0.20f;     // 暗くなるまでの秒
    static constexpr float DEAL_AT = 0.10f, DEAL_GAP = 0.08f, DEAL_DUR = 0.30f;   // 配り始め・1枚ごとの間・1枚にかかる秒
    static constexpr float INPUT_AT = 0.45f;    // ここまでは押せない（勝利の連打で選ばないように）
    static constexpr float CLOSE = 0.18f;       // 選ばなかったカード・見出しが消える秒
    static constexpr float DIM_OUT = 0.20f;     // 暗さが明ける秒

    enum class State { Choosing, Closing, Done, FadeOut };   // 選ぶ → 消える・飛ぶ → 済み（暗いまま）→ 明ける
    struct Pose { float cx, cy, scale, rot, alpha; };
    Pose  CardPose(int i) const;                         // i 枚目の今の姿（配られる・消える動き）

    void  CardBase(int i, float& bx, float& by) const;   // i 枚目のカードを CardVisual に渡す基準（1倍のカードの左上）
    int   CardAt(Point p) const;
    URect SkipRect() const { return { m_sw / 2.0f - 70.0f, m_sh - 120.0f, 140.0f, 44.0f }; }
    URect RerollRect() const { URect s = SkipRect(); return { s.x - 160.0f, s.y, 140.0f, 44.0f }; }
    float DealTime() const { return m_time - m_dealBase; }   // 配り始めからの秒
    void  LogPick(const std::string& chosen) const;      // テレメトリ

    int   m_sw = 1280, m_sh = 720;
    bool  m_open = false;
    float m_time = 0.0f;                        // 開いてからの秒
    State m_state = State::Choosing;
    float m_stateTime = 0.0f;                   // 今の段階になってからの秒
    int   m_picked = -1;                        // 選んだ番号（-1＝スキップ）
    bool  m_canReturn = false;                  // 報酬の一覧へ戻れる
    int   m_rerolls = 0;                        // 引き直せる回数
    float m_dealBase = 0.0f;                    // 配り始めた時刻（引き直すと、ここから配り直す）
    int   m_dealt = 0;                          // 配った枚数（音）
    std::vector<std::string> m_choices;         // 候補のカードID
    std::string m_lastHoverKey;                 // ホバー音を重ねないためのキー
};
