#pragma once
// ボスのレリックの3択（選ぶ／戻る）。報酬の一覧（RewardListPanel）の行から開く。候補は報酬（PlayerData::rewards）にある
#include <string>
#include <vector>
#include "URect.h"
#include "UiContext.h"

class BossRelicPanel
{
public:
    enum class Result { None, Picked, Back };

    void Open(const std::vector<std::string>& choices) { m_choices = choices; m_open = true; m_time = 0.0f; m_lastHoverKey.clear(); }
    void Close() { m_open = false; }
    bool IsOpen() const { return m_open; }
    void Update(float deltaTime) { if (m_open) m_time += deltaTime; }
    Result HandleInput(UiContext& ui);                    // 選んだ（渡すのもここ）・戻るで閉じて返す
    const std::string& Picked() const { return m_picked; }
    void Draw(UiContext& ui);

private:
    static constexpr float FADE_IN = 0.2f;                // ふわっと出る秒。この間は押せない
    URect CardRect(int i, int n) const
    {
        const float w = 300.0f, h = 310.0f, gap = 30.0f;
        float total = n * w + (n - 1) * gap;
        return { (m_sw - total) / 2.0f + i * (w + gap), 170.0f, w, h };
    }
    URect BackRect() const { return { m_sw / 2.0f - 90.0f, 520.0f, 180.0f, 44.0f }; }

    int   m_sw = 1280, m_sh = 720;
    bool  m_open = false;
    float m_time = 0.0f;                                  // 開いてからの秒
    std::vector<std::string> m_choices;
    std::string m_picked;                                 // 選んだレリック
    std::string m_lastHoverKey;                           // ホバー音を重ねないためのキー
};
