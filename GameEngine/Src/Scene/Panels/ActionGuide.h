#pragma once
// 行動で進むチュートリアルの共通部分：手順の進み方・OK・スキップ・暗幕と照らす枠・手本の手・指示の窓。
// 「何をしたらできたか」「どこを照らすか」は使う側（BattleTutorial・CraftTutorial）が決めて渡す
#include <vector>
#include "Point.h"   // 画面の上の点
#include <DirectXMath.h>
#include "URect.h"

struct UiContext;

class ActionGuide
{
public:
    void Start(int stepCount);
    bool Active() const { return m_step >= 0; }
    int  Step() const { return m_step; }            // 今の手順（-1＝していない）
    bool ShowingOk() const { return m_okTimer > 0.0f; }   // OK を見せている間（次の手順の前）
    void Pass();                                     // 今の手順ができた：OK を出して、見せ終わったら次へ
    bool ConsumeFinished();                          // 最後まで行った／スキップした（その1回だけ true）
    bool SkipClicked(Point p, float screenW);        // スキップのボタンを押したか（押したら終わる）
    bool InSpots(Point p, const std::vector<URect>& spots) const;   // 照らしている所か（そこだけ押せるようにする時に）
    void Update(float dt);

    // 手本の手：from → to へ動いて押す。ghost＝掴んだカードの影も一緒に運ぶ（ドラッグの手本）
    struct Demo { bool on = false; DirectX::XMFLOAT2 from{ 0, 0 }, to{ 0, 0 }; bool ghost = false; };
    // text＝指示、spots＝照らす場所、dim＝暗幕を敷くか、icon＝窓の左に出す操作の絵（カメラの説明のマウス。無ければ nullptr）
    // note＝何のための操作か（指示の下に一文。無ければ nullptr）
    void Draw(UiContext& ui, const wchar_t* text, const std::vector<URect>& spots, bool dim, const Demo& demo,
        const char* icon = nullptr, const wchar_t* note = nullptr, bool topOnly = false) const;   // topOnly＝照らす場所に重なっても上のまま（戦闘：手札を隠さない）

private:
    void Finish();
    URect SkipRect() const;                 // スキップのボタン（今の指示の窓の右下）
    mutable URect m_box{ 0, 0, 0, 0 };      // 今の指示の窓（Draw で、照らす場所に重ならない上か下に決める。スキップの判定もこれ）

    int   m_step = -1;
    int   m_count = 0;               // 手順の数
    float m_okTimer = 0.0f;          // OK を出している残り秒
    float m_time = 0.0f;             // 光の脈動・手本の動き（戻さず増やす）
    bool  m_finished = false;
};
