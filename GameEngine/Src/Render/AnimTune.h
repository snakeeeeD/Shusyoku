#pragma once

// カード使用演出のライブ調整値（Debugでいじる／Releaseは既定値のまま＝挙動不変）

// 手札のばねの強さ（1で揺れない、小さいほど揺れる）。kick＝ホバーした瞬間に傾きを揺らす強さ
struct HandSpring { float pos, scale, rot, kick; };

struct AnimTuneData
{
    float playCenterY = 100.0f;  // 中央到達位置の下オフセット
    float playApproach = 0.22f;   // 接近フェーズ割合
    float playHold = 0.72f;   // タメ終わり割合
    float playScale = 1.45f;   // 中央での拡大
    float playArc = 70.0f;   // 退場の弧の高さ
    bool handSpring = true;                                      // 手札をばねで動かすか（false＝前の動き。見比べ用）
    HandSpring battleSpring = { 0.85f, 0.75f, 0.70f, 0.35f };    // 戦闘：ごく弱く
    HandSpring titleSpring = { 0.68f, 0.60f, 0.48f, 1.2f };      // タイトル：はっきり弾む
};
extern AnimTuneData g_animTune;