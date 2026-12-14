#pragma once

// 重さの計測（F3 で表示）
//   1コマを「更新・描画・Present・待ち」に分けて時間を測り、0.5秒ごとに平均と最大を出す。
//   描画呼び出し（GPU に「これを描いて」と頼む1回）の回数も数える。
//   時計は std::chrono を使う（Windows 専用の QueryPerformanceCounter と違い、ブラウザ版でもそのまま動く）
class SpriteRenderer;
class TextRenderer;

namespace PerfStats
{
    enum class Phase { Update, Draw, Present, Wait, Count };

    void BeginFrame();          // 1コマの始まり（前のコマをここで締める）
    void EndPhase(Phase p);     // 前の区切りからここまでを p の時間にする
    void CountDraw();           // 描画呼び出し1回
    void TextBegin();           // 文字を描き始めた（TextRenderer::Begin）
    void TextEnd();             // 描き終えた（End）。間の時間を「うち文字」に足す
    void TextEndDrawBegin();    // EndDraw の直前
    void TextEndDrawEnd();      // EndDraw の直後。間の時間を「うち EndDraw」に足す

    void Toggle();
    bool Visible();
    void Draw(SpriteRenderer* sprite, TextRenderer* text);
}
