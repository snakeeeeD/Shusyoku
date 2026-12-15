#pragma once
#include <cmath>

// コマの速さ（フレームレート）まわり
//   ・Wait：描き終わったら次のコマの時刻まで待つ。コマの間隔がそろって、かくつきが減る（Windows）
//   ・Skip：ブラウザでは待てない（コマはブラウザが画面を描きかえるたびに呼ぶ）。上限より速く来たコマは飛ばす
//   ・PerFrame：「1コマごとに掛ける」値を、コマの速さが変わっても同じ動きになるように時間で掛ける
namespace FramePacer
{
    // 1コマごとの値を調整してきた時の速さ（内蔵GPUで約85fps）。この速さの1コマ分として扱う
    constexpr float TUNED_FPS = 85.0f;
    inline float PerFrame(float keep, float dt) { return powf(keep, dt * TUNED_FPS); }

    void Wait(int fps);   // fps が 0 なら待たない（上限なし）
    bool Skip(int fps);   // true＝このコマは何もせず返す（ブラウザだけ。Windows はいつも false）
}
