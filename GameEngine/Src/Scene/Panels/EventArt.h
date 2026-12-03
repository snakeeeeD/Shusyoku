#pragma once
// イベントの挿絵：Assets/Event/<名前>.jpg（か .png）。無ければ、その層の共通の絵（layer1〜3）
// 主役は左から 28% の所に描いてある（右半分は文字を置くので暗い）。1枚だけ持ち、開く時に読む
#include <d3d11.h>
#include <string>
#include <wrl/client.h>
#include "UiContext.h"

class EventArt
{
public:
    void Load(const std::string& name, int layer);
    void DrawFull(UiContext& ui, float time, float dx, float dy) const;   // 画面いっぱい（ゆっくり寄る。右は文字のために暗くする）。dx, dy＝揺れ
    void DrawFramed(UiContext& ui, const URect& r) const;                 // 左の主役を正方形に切り取って額縁に

private:
    std::string m_name;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_tex;
};
