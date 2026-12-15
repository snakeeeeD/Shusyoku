#include "FramePacer.h"
#include <SDL3/SDL_timer.h>

namespace
{
    Uint64 s_next = 0;   // 次のコマを始める時刻（ナノ秒）
    int s_fps = 0;
}

void FramePacer::Wait(int fps)
{
#ifdef __EMSCRIPTEN__
    (void)fps; return;   // ブラウザでは待たない（コマの間隔は、ブラウザが画面を描きかえる時に合わせて呼んでくれる）
#endif
    if (fps <= 0) { s_fps = 0; return; }
    const Uint64 now = SDL_GetTicksNS();
    if (fps != s_fps) { s_fps = fps; s_next = now; }              // 始めた時・切り替えた時は今から数える
    s_next += SDL_NS_PER_SECOND / (Uint64)fps;
    if (now >= s_next) { s_next = now; return; }   // 間に合わなかった：追いつこうとせず、今から数え直す

    // 大半は眠り（CPU を使わない）、最後の少しは時計を見てぴったり合わせる
    //   中身は今までの自前の待ち方と同じ（Windows では細かく眠れるタイマー＝HIGH_RESOLUTION で 1ms ずつ眠り、残りは時計を見る）
    SDL_DelayPrecise(s_next - now);
}

bool FramePacer::Skip(int fps)
{
#ifdef __EMSCRIPTEN__
    // 例：120Hz の画面で上限 60 → 2回に1回だけ描く。上限 120・上限なし → 毎回描く（画面より速くは描けない）
    if (fps <= 0) { s_fps = 0; return false; }
    const Uint64 now = SDL_GetTicksNS();
    if (fps != s_fps) { s_fps = fps; s_next = now; }              // 始めた時・切り替えた時は今から数える
    const Uint64 SLACK = 2 * SDL_NS_PER_MS;                       // 呼ばれる時刻は少し揺れる。その分は早くても描く
    if (now + SLACK < s_next) return true;                        // まだ早い：飛ばす
    s_next += SDL_NS_PER_SECOND / (Uint64)fps;
    if (now >= s_next) s_next = now;                              // 間に合わなかった：追いつこうとせず、今から数え直す
    return false;
#else
    (void)fps;
    return false;   // Windows は飛ばさず、描いた後に Wait で待つ
#endif
}
