#pragma once
// 初戦のチュートリアル：言われた操作をすると次へ進む（クリックでは進まない）。
// ここは手順の表と「このカードをこのマスに使っていいか」だけ。進み方・OK・スキップ・描き方は ActionGuide（合成のチュートリアルと共通）
// 盤面や手札の位置は知らない（照らす場所は BattleScene が毎フレーム計算して Draw に渡す）
#include <vector>
#include "Point.h"   // 画面の上の点
#include <DirectXMath.h>
#include "CardData.h"
#include "URect.h"
#include "ActionGuide.h"

struct UiContext;

class BattleTutorial
{
public:
    // 手順1つ。card＝使わせるカードの種類、col/row＝使わせるマス（-1＝決めない）、endTurn＝ターン終了を押させる（カードは自由）
    struct Step
    {
        const wchar_t* text;
        CardType card;
        int col, row;
        bool endTurn;
    };

    void Start();                                       // 初戦の、戦闘開始の演出が終わった時に
    bool Active() const { return m_guide.Active(); }
    const Step* Current() const;
    bool ConsumeFinished() { return m_guide.ConsumeFinished(); }   // 最後まで行った／スキップした（その1回だけ true）

    // 今の手順で、この操作をしていいか（チュートリアル中でなければいつも true）
    bool AllowsSelect(CardType t) const;
    bool AllowsPlay(CardType t, int col, int row) const;
    bool AllowsEndTurn() const;

    // 操作をした知らせ：今の手順の操作なら OK を出して次へ
    void OnCardPlayed(CardType t);
    void OnTurnEnded();

    bool SkipClicked(Point p, float screenW) { return m_guide.SkipClicked(p, screenW); }
    void Update(float dt) { m_guide.Update(dt); }
    // spots＝照らす場所、dim＝暗幕を敷くか、from→to＝手本の手の動き（demo の時だけ）
    void Draw(UiContext& ui, const std::vector<URect>& spots, bool dim,
        DirectX::XMFLOAT2 from, DirectX::XMFLOAT2 to, bool demo) const;

private:
    ActionGuide m_guide;
};
