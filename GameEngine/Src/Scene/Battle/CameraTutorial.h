#pragma once
// カメラ操作のチュートリアル（初回の2ターン目）：言われたカメラ操作をすると次へ進む。
// ここは手順の表と「できたか」だけ。進み方・OK・スキップ・描き方は ActionGuide（初戦・合成のチュートリアルと共通）
#include "Point.h"   // 画面の上の点
#include "ActionGuide.h"
#include "URect.h"
#include "BattleCamera.h"

struct UiContext;

class CameraTutorial
{
public:
    void Start();
    bool Active() const { return m_guide.Active(); }
    bool ConsumeFinished() { return m_guide.ConsumeFinished(); }   // 最後まで行った／スキップした（その1回だけ true）
    void Update(float dt, const BattleCamera::UserOps& ops);       // ops＝このフレームのカメラ操作
    bool SkipClicked(Point p, float screenW) { return m_guide.SkipClicked(p, screenW); }
    void Draw(UiContext& ui, const URect& homeButton) const;   // homeButton＝指の時に照らす戻すボタン

private:
    ActionGuide m_guide;
    int   m_lastStep = -1;
    float m_panned = 0.0f;   // 今の手順で、右ドラッグで動かした量（ワールド）
};
