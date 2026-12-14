#include "PerfStats.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "TextureManager.h"
#include <algorithm>
#include <chrono>
#include <cstdio>

namespace
{
    using Clock = std::chrono::steady_clock;
    constexpr int   PHASES = (int)PerfStats::Phase::Count;
    constexpr float REPORT_SEC = 0.5f;   // 数字が読める速さで出し直す

    Clock::time_point s_frameStart, s_mark;
    bool  s_started = false;
    bool  s_visible = false;

    // 今のコマ
    float s_cur[PHASES] = {};
    int   s_curDraws = 0;

    // 0.5秒ぶんの合計
    float s_sum[PHASES] = {}, s_sumFrame = 0.0f, s_maxFrame = 0.0f, s_elapsed = 0.0f;
    int   s_frames = 0, s_sumDraws = 0, s_maxDraws = 0;

    // 表示する数字（0.5秒ごとに確定）
    struct Report { float phase[PHASES]; float frame, maxFrame, fps; int draws, maxDraws; };
    Report s_report = {};

    float Ms(Clock::duration d) { return std::chrono::duration<float, std::milli>(d).count(); }

    void Publish()
    {
        for (int i = 0; i < PHASES; ++i) s_report.phase[i] = s_sum[i] / s_frames;
        s_report.frame    = s_sumFrame / s_frames;
        s_report.maxFrame = s_maxFrame;
        s_report.fps      = s_frames / s_elapsed;
        s_report.draws    = s_sumDraws / s_frames;
        s_report.maxDraws = s_maxDraws;

        for (float& v : s_sum) v = 0.0f;
        s_sumFrame = s_maxFrame = s_elapsed = 0.0f;
        s_frames = s_sumDraws = s_maxDraws = 0;
    }
}

void PerfStats::BeginFrame()
{
    const auto now = Clock::now();
    if (s_started)   // 前のコマを締めて、合計に足す
    {
        const float frame = Ms(now - s_frameStart);
        for (int i = 0; i < PHASES; ++i) s_sum[i] += s_cur[i];
        s_sumFrame += frame;
        s_maxFrame  = (std::max)(s_maxFrame, frame);
        s_sumDraws += s_curDraws;
        s_maxDraws  = (std::max)(s_maxDraws, s_curDraws);
        s_elapsed  += frame / 1000.0f;
        ++s_frames;
        if (s_elapsed >= REPORT_SEC) Publish();
    }
    s_started = true;
    s_frameStart = s_mark = now;
    for (float& v : s_cur) v = 0.0f;
    s_curDraws = 0;
}

void PerfStats::EndPhase(Phase p)
{
    const auto now = Clock::now();
    s_cur[(int)p] += Ms(now - s_mark);
    s_mark = now;
}

void PerfStats::CountDraw() { ++s_curDraws; }
void PerfStats::Toggle()    { s_visible = !s_visible; }
bool PerfStats::Visible()   { return s_visible; }

void PerfStats::Draw(SpriteRenderer* sprite, TextRenderer* text)
{
    if (!s_visible) return;
    const Report& r = s_report;
    float other = r.frame;   // 区切りに入らない時間（窓のメッセージ処理など）
    for (float v : r.phase) other -= v;

    wchar_t buf[512];
    swprintf_s(buf,
        L"FPS %.1f\n"
        L"1コマ %.1fms（最大 %.1f）\n"
        L"  更新    %.2f\n"
        L"  描画    %.2f\n"
        L"  Present %.2f\n"
        L"  待ち    %.2f\n"
        L"  その他  %.2f\n"
        L"描画呼び出し %d回（最大 %d）",
        r.fps, r.frame, r.maxFrame,
        r.phase[(int)Phase::Update], r.phase[(int)Phase::Draw],
        r.phase[(int)Phase::Present], r.phase[(int)Phase::Wait], (std::max)(other, 0.0f),
        r.draws, r.maxDraws);

    const float x = 8.0f, y = 70.0f, w = 260.0f, h = 190.0f;   // 帯の下、左端
    sprite->Begin();
    sprite->DrawSprite(TextureManager::Get("white"), x, y, w, h, 0.0f, XMFLOAT4(0, 0, 0, 0.65f));
    sprite->End();
    text->Begin();
    text->DrawText(buf, x + 10.0f, y + 8.0f, 16.0f);
    text->End();
}
