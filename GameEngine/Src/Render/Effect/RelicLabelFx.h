#pragma once
#include <functional>
#include <string>
class SpriteRenderer;
class TextRenderer;

// レリックが発動した時に、帯のその枠の真下に出す名前の札（枠と線でつなぐ。重なる時は段をずらす）
namespace RelicLabelFx
{
    // slot＝そのレリックの枠の真ん中の x と下端の y（列に無ければ false）。screenW＝画面の幅
    void Update(float dt, TextRenderer* tr, float screenW, const std::function<bool(const std::string&, float&, float&)>& slot);
    void Draw(SpriteRenderer* sr, TextRenderer* tr, float top);   // top＝札を並べ始める高さ（レリックの列の下）
    void Clear();
}
