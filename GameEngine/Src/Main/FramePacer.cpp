#include "FramePacer.h"
#include <windows.h>

namespace
{
    LARGE_INTEGER s_freq = {}, s_next = {};
    HANDLE s_timer = nullptr;
    int s_fps = 0;
}

void FramePacer::Wait(int fps)
{
    if (fps <= 0) { s_fps = 0; return; }
    if (!s_freq.QuadPart)
    {
        QueryPerformanceFrequency(&s_freq);
        // 細かく眠れるタイマー（Windows 10 1803 以降）。作れなければ、待ちは全部時計を見るループで
        s_timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    }
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    if (fps != s_fps) { s_fps = fps; s_next = now; }              // 始めた時・切り替えた時は今から数える
    s_next.QuadPart += s_freq.QuadPart / fps;
    if (now.QuadPart >= s_next.QuadPart) { s_next = now; return; }   // 間に合わなかった：追いつこうとせず、今から数え直す

    const LONGLONG remainUs = (s_next.QuadPart - now.QuadPart) * 1000000 / s_freq.QuadPart;
    if (s_timer && remainUs > 1500)   // 大半はタイマーで眠り（CPU を使わない）、最後の約1ms は時計を見てぴったり合わせる
    {
        LARGE_INTEGER due; due.QuadPart = -(remainUs - 1000) * 10;   // 100ns 単位。負の値＝今から
        SetWaitableTimer(s_timer, &due, 0, nullptr, nullptr, FALSE);
        WaitForSingleObject(s_timer, INFINITE);
    }
    do { QueryPerformanceCounter(&now); } while (now.QuadPart < s_next.QuadPart);
}
