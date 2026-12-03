#include "FieldMapView.h"
#include "SpriteRenderer.h"
#include "TextureManager.h"
#include <cmath>
using namespace DirectX;

XMFLOAT4 FieldMapView::NodeColor(FieldNodeType t, bool visited, bool isPlayer)
{
    if (isPlayer) return XMFLOAT4(1.0f, 1.0f, 0.0f, 1.0f);
    if (visited)  return XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f);
    switch (t)
    {
    case FieldNodeType::Battle:   return XMFLOAT4(0.7f, 0.2f, 0.2f, 1.0f);
    case FieldNodeType::Rest:     return XMFLOAT4(0.2f, 0.7f, 0.2f, 1.0f);
    case FieldNodeType::Event:    return XMFLOAT4(0.6f, 0.3f, 0.8f, 1.0f);
    case FieldNodeType::Boss:     return XMFLOAT4(0.7f, 0.2f, 0.7f, 1.0f);
    case FieldNodeType::Start:    return XMFLOAT4(0.5f, 0.5f, 0.5f, 1.0f);
    case FieldNodeType::Shop:     return XMFLOAT4(0.2f, 0.7f, 0.7f, 1.0f);
    case FieldNodeType::Elite:    return XMFLOAT4(0.9f, 0.5f, 0.1f, 1.0f);
    case FieldNodeType::Treasure: return XMFLOAT4(0.95f, 0.78f, 0.2f, 1.0f);
    default:                      return XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f);
    }
}

XMFLOAT4 FieldMapView::BlinkColor(FieldNodeType t, bool visited, float time)
{
    const float b = 0.3f + 0.7f * ((sinf(time * 2.0f) + 1.0f) / 2.0f);
    if (visited) return XMFLOAT4(b * 0.5f, b * 0.5f, b * 0.5f, 1.0f);
    switch (t)
    {
    case FieldNodeType::Battle:   return XMFLOAT4(b, 0.2f, 0.2f, 1.0f);
    case FieldNodeType::Rest:     return XMFLOAT4(0.2f, b, 0.2f, 1.0f);
    case FieldNodeType::Event:    return XMFLOAT4(b, 0.3f, b, 1.0f);
    case FieldNodeType::Boss:     return XMFLOAT4(b, 0.2f, b, 1.0f);
    case FieldNodeType::Shop:     return XMFLOAT4(0.2f, b, b, 1.0f);
    case FieldNodeType::Elite:    return XMFLOAT4(0.9f, b * 0.6f, 0.1f, 1.0f);
    case FieldNodeType::Treasure: return XMFLOAT4(b, b * 0.8f, 0.15f, 1.0f);
    default:                      return XMFLOAT4(b, b, b, 1.0f);
    }
}

float FieldMapView::BlinkScale(float time) { return 1.0f + 0.08f * sinf(time * 2.0f); }

void FieldMapView::DrawLinks(SpriteRenderer* sr, const Grid& g, int cols, int rows, const Cells& exists, const Cells& walked)
{
    const XMFLOAT4 INK(0.22f, 0.15f, 0.10f, 0.9f), RED(0.62f, 0.12f, 0.10f, 1.0f);   // 羊皮紙の上で沈まない、インクっぽい焦げ茶／通った道
    auto white = TextureManager::Get("white");
    for (int row = 0; row < rows; row++)
        for (int col = 0; col < cols; col++)
            for (int k = 0; k < 2; k++)   // 右と下
            {
                const int c2 = col + (k == 0), r2 = row + (k == 1);
                if (c2 >= cols || r2 >= rows || !exists(col, row) || !exists(c2, r2)) continue;
                const bool red = walked && walked(col, row) && walked(c2, r2);
                const float w = g.cell * (red ? 0.17f : 0.10f);
                const XMFLOAT2 a = g.Center(col, row), b = g.Center(c2, r2);
                if (k == 0) sr->DrawSprite(white, a.x, a.y - w / 2.0f, b.x - a.x, w, 0.0f, red ? RED : INK);
                else        sr->DrawSprite(white, a.x - w / 2.0f, a.y, w, b.y - a.y, 0.0f, red ? RED : INK);
            }
}

void FieldMapView::DrawNode(SpriteRenderer* sr, FieldNodeType t, float cx, float cy, float size, const XMFLOAT4& color, bool isPlayer)
{
    auto node = TextureManager::Get("ui_node");
    if (isPlayer)   // 現在地の枠
    {
        const float rs = size * 1.3f;
        sr->DrawSprite(node, cx - rs / 2.0f, cy - rs / 2.0f, rs, rs, 0.0f, XMFLOAT4(0.35f, 0.9f, 1.0f, 1.0f));
    }
    sr->DrawSprite(node, cx - size / 2.0f, cy - size / 2.0f, size, size, 0.0f, color);
    const char* icon = isPlayer ? "node_player" : NodeIconName(t);
    if (!icon[0]) return;
    const float s = size * 0.6f;
    sr->DrawSprite(TextureManager::Get(icon), cx - s / 2.0f, cy - s / 2.0f, s, s, 0.0f, XMFLOAT4(1, 1, 1, 1));
}
