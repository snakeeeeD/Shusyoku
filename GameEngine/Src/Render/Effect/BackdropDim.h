#pragma once
#include <DirectXMath.h>
#include <algorithm>

// 背景だけを暗くする（ビッグバンのため・月光の夜）。光の設定の「周りの明るさ」（post_look の ambient）を決めた色へ寄せて、時間で戻す
// 光の演出がオフの時は、光の設定を使わないので暗くならない
namespace BackdropDim
{
    struct State { DirectX::XMFLOAT3 color{ 1, 1, 1 }; float t = 0, delay = 0, in = 0, hold = 0, out = 0; bool on = false; };
    inline State& S() { static State s; return s; }

    // color＝周りの明るさに掛ける色（暗い・青いほど夜）。delay 秒待って、in 秒で暗く、hold 秒そのまま、out 秒で戻る
    inline void Start(DirectX::XMFLOAT3 color, float delay, float in, float hold, float out)
    { S() = { color, 0.0f, delay, in, hold, out, true }; }

    inline void Update(float dt)
    {
        State& s = S();
        if (s.on && (s.t += dt) >= s.delay + s.in + s.hold + s.out) s.on = false;
    }

    inline float Amount()   // 0＝いつも通り、1＝いちばん暗い
    {
        const State& s = S();
        if (!s.on) return 0.0f;
        float t = s.t - s.delay;
        if (t < 0.0f) return 0.0f;
        if (t < s.in) return s.in > 0.0f ? t / s.in : 1.0f;
        t -= s.in;
        if (t < s.hold) return 1.0f;
        t -= s.hold;
        return s.out > 0.0f ? (std::max)(0.0f, 1.0f - t / s.out) : 0.0f;
    }

    inline DirectX::XMFLOAT3 Apply(const DirectX::XMFLOAT3& a)   // 周りの明るさに掛ける
    {
        float k = Amount(); const auto& c = S().color;
        return { a.x * (1.0f + (c.x - 1.0f) * k), a.y * (1.0f + (c.y - 1.0f) * k), a.z * (1.0f + (c.z - 1.0f) * k) };
    }
}
