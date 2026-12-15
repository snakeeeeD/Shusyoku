#pragma once
// 前の文字の描き方（Direct2D ＋ DirectWrite）。F4 で SDF と見比べるためだけに残している
//   D3D11 版だけで動く（GL 版では Supported() が false で、何もしない）
//   中身（Direct2D の型）は .cpp の中だけ。この .h には Windows の型を書かない
#include <memory>
#include <vector>
#include "FontRole.h"   // 本文／見出し
#include "GpuTypes.h"   // TextureRef（描き先にできる絵）
#include "Rgba.h"       // 色

struct TextSpan;
struct TextSize;

class DWriteText
{
public:
    // 文字を置く枠（論理座標）と揃え方
    struct Box
    {
        float left, top, right, bottom;
        bool centerH, centerV;   // 横の中央・縦の中央に揃える
        FontRole role;           // フォントの種類
    };

    static bool Supported();   // この版で使えるか（D3D11 版だけ true）

    DWriteText();
    ~DWriteText();

    bool Init();                         // 画面の描き先・同梱フォント
    void Begin();                        // この後、最初に描く時に BeginDraw する
    void End();                          // 描いていれば EndDraw
    void SetTarget(TextureRef target);   // 描き先（nullptr＝画面）
    void SetStretch(float cx, float cy, float sx, float sy);
    void ClearStretch();

    TextSize Measure(const wchar_t* text, float size, FontRole role, float maxWidth);
    int HitTest(const wchar_t* text, float size, FontRole role, float width, float px, float py);   // (px, py) にある文字の位置（無ければ -1）

    // 縁取り（8方向）→ 本体の順に描く。fill は温かい白にしてから渡す。spans の色は中で温かい白にする
    void Draw(const wchar_t* text, const Box& box, float size, Rgba fill, Rgba outline, float thickness,
        float rotation, float pivotX, float pivotY, const std::vector<TextSpan>* spans);
    // 縦方向グラデーション（上端α aTop → 下端α aBot）。本体と縁取りで同じ
    void DrawGradientV(const wchar_t* text, float x, float y, float size, FontRole role,
        Rgba fill, Rgba outline, float thickness, float aTop, float aBot);

private:
    struct Impl;                  // Direct2D・DirectWrite の物（.cpp の中だけ）
    std::unique_ptr<Impl> m;
};
