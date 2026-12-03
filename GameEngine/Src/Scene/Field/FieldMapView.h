#pragma once
// マップの描き方（フィールドと、帯のボタンで開くマップの窓で共通）：マスをつなぐ線・マス・色
#include "FieldNodeType.h"
#include <DirectXMath.h>
#include <functional>

class SpriteRenderer;

namespace FieldMapView
{
    // マスの並び（左上・マスの大きさ・すき間）
    struct Grid
    {
        float x, y, cell, gap;
        DirectX::XMFLOAT2 Center(int col, int row) const { return { x + col * (cell + gap) + cell / 2.0f, y + row * (cell + gap) + cell / 2.0f }; }
    };
    using Cells = std::function<bool(int col, int row)>;

    DirectX::XMFLOAT4 NodeColor(FieldNodeType t, bool visited, bool isPlayer);   // 現在地＝黄・通った所＝暗い灰・種類の色
    DirectX::XMFLOAT4 BlinkColor(FieldNodeType t, bool visited, float time);      // 行けるマスの色（点滅）。time＝秒
    float BlinkScale(float time);                                                 // 行けるマスの大きさ（同じ速さで脈動）
    // となり合うマスをつなぐ線。walked＝通ったマス（両端とも通っていれば、太い赤の線にする）
    void DrawLinks(SpriteRenderer* sr, const Grid& g, int cols, int rows, const Cells& exists, const Cells& walked = nullptr);
    // マス1つと記号（現在地は水色の枠が付く）。cx, cy＝真ん中
    void DrawNode(SpriteRenderer* sr, FieldNodeType t, float cx, float cy, float size, const DirectX::XMFLOAT4& color, bool isPlayer);
}
