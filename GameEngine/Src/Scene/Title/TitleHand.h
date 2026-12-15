#pragma once
#include "Gpu.h"   // GPU の窓口
// タイトルのメニュー。手札のカードとして並べる（並びと動きは戦闘の手札と同じ HandMotion）
#include "Point.h"   // 画面の上の点
#include <vector>
#include "HandMotion.h"
#include "CardBurn.h"
#include "URect.h"

class SpriteRenderer;
class Renderer3D;
class TextRenderer;

enum class TitleMenu { None, NewGame, Continue, Quick, Settings, Quit };

class TitleHand
{
public:
    void Init(const Gpu& gpu, float screenW, float screenH, bool hasSave);   // セーブが無ければ「つづきから」を出さない
    void Deal()     { m_goalOut = (int)m_items.size(); }     // 山札から1枚ずつ配る
    void DealNow();                                          // 配り終わった形にする（登場を飛ばした）
    void TakeBack() { m_goalOut = 0; }                       // 1枚ずつ山札へ戻す
    bool AllOut() const { return m_out == (int)m_items.size(); }

    // 選んだ1枚を真ん中へ。残りは下へ去る。end＝真ん中に来た後どうするか
    enum class PickEnd { ToHero, Flip, Burn };               // 主人公へ吸い込まれる／裏返って消える（設定）／焼ける（終了）
    void Pick(TitleMenu menu, PickEnd end);
    void Unpick();                                           // 手札へ戻す（設定の窓を閉じた）。裏返っていたカードは、表に返りながら戻る
    URect PickRect() const;                                  // 選んだカードの今の場所
    static constexpr float PICK_COME = 0.36f, PICK_END = 0.24f, PICK_BURN = 0.75f;   // 真ん中へ来る・消える・焼ける（秒）

    void Update(float dt, Point mouse, bool live, XMFLOAT2 hero);   // live＝マウスに反応するか（窓が開いている間は false）。hero＝主人公の画面の位置
    TitleMenu Hovered() const { return m_hover >= 0 ? m_items[m_hover].menu : TitleMenu::None; }
    void Draw(SpriteRenderer* sr, TextRenderer* tr, Renderer3D* r3d, float time);

private:
    struct Item { TitleMenu menu; CardType type; const char* icon; const wchar_t* name; const wchar_t* desc; CardAnimState anim; };
    HandMotion::Pose Goal(int i) const;                      // i 番目のカードが居るべき所
    void DrawOne(SpriteRenderer* sr, TextRenderer* tr, const Item& it, float time, bool glow = true) const;
    void DrawFlipped(SpriteRenderer* sr, TextRenderer* tr, const Item& it, float time, float sx) const;

    std::vector<Item> m_items;
    float m_w = 0.0f, m_h = 0.0f;
    int   m_out = 0, m_goalOut = 0;   // 手札に出ている枚数と、その目標
    float m_dealTimer = 0.0f;
    int   m_hover = -1;
    int   m_pick = -1;                // 選んだカード
    int   m_back = -1;                // 表に返りながら手札へ戻るカード
    float m_backT = 0.0f;
    float m_pickT = 0.0f;
    PickEnd m_pickEnd = PickEnd::ToHero;
    XMFLOAT2 m_pickFrom{};
    CardBurn m_burn;                  // 終了のカードを焼く
};
