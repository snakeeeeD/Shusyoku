#include "RelicLabelFx.h"
#include "RelicManager.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "TextureManager.h"
#include "UiWindow.h"
#include "GameUtils.h"
#include <algorithm>
#include <cmath>
#include <vector>
using namespace DirectX;

namespace
{
    struct Label { std::string id; float slotX, slotBottom, x, w; int row; float t; };   // x＝札の左端
    std::vector<Label> s_labels;
    const float DUR = 1.1f, FADE_AT = 0.75f;      // 出ている秒・消え始める秒
    const float H = 30.0f, ROW = 33.0f, ICON = 22.0f, TEXT_SIZE = 17.0f;
    float Clamp01(float u) { return u < 0.0f ? 0.0f : (u > 1.0f ? 1.0f : u); }
    float Alpha(const Label& l) { return Clamp01(l.t / 0.08f) * (l.t < FADE_AT ? 1.0f : (DUR - l.t) / (DUR - FADE_AT)); }
    float Y(const Label& l, float top) { float v = 1.0f - Clamp01(l.t / 0.2f); return top + l.row * ROW - 10.0f * v * v; }   // 上から少し降りてくる
}

void RelicLabelFx::Clear() { s_labels.clear(); }

void RelicLabelFx::Update(float dt, TextRenderer* tr, float screenW, const std::function<bool(const std::string&, float&, float&)>& slot)
{
    for (auto& l : s_labels) l.t += dt;
    s_labels.erase(std::remove_if(s_labels.begin(), s_labels.end(), [](const Label& l) { return l.t >= DUR; }), s_labels.end());

    for (auto& f : RelicManager::TakeFired())
    {
        const RelicDef* d = RelicManager::Get(f.id);
        if (!f.label || !d) continue;
        if (std::any_of(s_labels.begin(), s_labels.end(), [&](const Label& l) { return l.id == f.id && l.t < 0.4f; })) continue;   // 続けて発動した時は1つに
        Label l{ f.id };
        if (!slot(f.id, l.slotX, l.slotBottom)) continue;
        l.w = tr->Measure(ToWString(d->name).c_str(), TEXT_SIZE).width + ICON + 26.0f;
        l.x = (std::max)(6.0f, (std::min)(screenW - 6.0f - l.w, l.slotX - l.w / 2.0f));   // 画面の端からはみ出さない
        l.row = 0;
        auto hit = [&](const Label& o) { return o.row == l.row && l.x < o.x + o.w + 6.0f && o.x < l.x + l.w + 6.0f; };
        while (l.row < 8 && std::any_of(s_labels.begin(), s_labels.end(), hit)) l.row++;   // 重ならない段
        l.t = -f.delay;
        s_labels.push_back(l);
    }
}

void RelicLabelFx::Draw(SpriteRenderer* sr, TextRenderer* tr, float top)
{
    if (s_labels.empty()) return;
    ID3D11ShaderResourceView* white = TextureManager::Get("white");
    sr->Begin();
    for (auto& l : s_labels)
    {
        const RelicDef* d = RelicManager::Get(l.id);
        if (l.t < 0.0f || !d) continue;
        float a = Alpha(l), y = Y(l, top);
        XMFLOAT4 c = RelicManager::RarityColor(d->rarity);
        sr->DrawSprite(white, l.slotX - 1.0f, l.slotBottom, 2.0f, y - l.slotBottom, 0.0f, XMFLOAT4(c.x, c.y, c.z, 0.6f * a));   // 枠とつなぐ線
        UiWindow::Draw(sr, white, l.x, y, l.w, H, XMFLOAT4(1, 1, 1, a));
        if (auto tex = TextureManager::Get(d->icon))
            sr->DrawSprite(tex, l.x + 9.0f, y + (H - ICON) / 2.0f, ICON, ICON, 0.0f, XMFLOAT4(c.x, c.y, c.z, a));
    }
    sr->End();
    tr->Begin();
    for (auto& l : s_labels)
    {
        const RelicDef* d = RelicManager::Get(l.id);
        if (l.t < 0.0f || !d) continue;
        float a = Alpha(l);
        XMFLOAT4 c = RelicManager::RarityColor(d->rarity);
        std::wstring name = ToWString(d->name);
        tr->DrawOutlinedText(name.c_str(), l.x + ICON + 15.0f, Y(l, top) + (H - tr->Measure(name.c_str(), TEXT_SIZE).height) / 2.0f, TEXT_SIZE,
            D2D1::ColorF(c.x, c.y, c.z, a), D2D1::ColorF(0.03f, 0.02f, 0.05f, a), 2.0f);
    }
    tr->End();
}
