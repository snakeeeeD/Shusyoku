#pragma once

// エフェクト調整ツール（Debugビルド専用の ImGui ウィンドウ）
// - エフェクト：effects.json の演出を1つ選び、数値・色・光（light / glow）を木の形でそのまま編集する
//   手を離したら（ドラッグを終えたら）その演出だけ読み直して、盤面の中央で出し直す
// - 画面の仕上げ：post_look.json の層ごとの値（ブルーム・色・ビネット・光る物・点光源）を、動かした瞬間に反映する
// - Save は値だけ書き換える（手で整えた書式はそのまま）。.bak に1つ前を残す
// - 開閉・描画は EditorHub から呼ばれる
namespace EffectEditor
{
    void Toggle();
    bool IsOpen();
    void Draw();
}
