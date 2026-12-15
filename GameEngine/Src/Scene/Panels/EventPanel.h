#pragma once
// イベントの窓：選択肢 → 結果（受け取った物の一覧）／カード選択・レリック選択（削除・強化・変化・入れ替え）。
// 窓の外でやること（戦闘・ショップ・カード報酬へ進む、呪いが手に入る瞬間を見せる）は HandleInput の戻り値で SceneManager に頼む
#include "Point.h"   // 画面の上の点
#include <string>
#include <vector>
#include "URect.h"
#include "UiContext.h"
#include "ScrollList.h"
#include "EventDataBase.h"
#include "EventArt.h"

class EventPanel
{
public:
    // 窓の外でやってほしいこと
    struct Request
    {
        enum class Go { None, Map, Close, Battle, Shop, CardSelect } go = Go::None;   // 「先に進む」で進む先（Map＝マップの窓を開く／Close＝試しに開いた物を閉じる）
        std::string param;                     // 戦闘の種類（"event" など）／カード報酬のモード
        std::vector<std::string> showCards;    // 手に入る瞬間を見せるカード（呪い）
    };

    void Open(const std::string& id, bool preview = false);   // preview＝編集ツールから試しに開いた（マスのイベントではない。終わったら元の画面に戻る）
    void Close();                              // 途中でやめる（タイトルへ戻った）。演出・この後の行き先も消す
    bool IsOpen() const { return m_open; }
    bool IsPreview() const { return m_open && m_preview; }
    const std::string& Id() const { return m_id; }
    bool Chosen() const { return m_result >= 0 || m_pick != Pick::None; }   // 選択肢をもう選んだ（結果・カード選択の画面）
    bool Finished() const { return m_result >= 0 && m_pick == Pick::None && m_pending == Pending::None; }   // 結果まで見た（この後の戦闘・ショップなども無い）
    bool Animating() const { return m_animIdx >= 0; }   // カード・レリックが変わる演出中（説明を残さない）
    Request HandleInput(UiContext& ui);
    void    Update(UiContext& ui, float dt);   // 揺れ・表示HP・変わる演出・一覧のスクロール
    void    Draw(UiContext& ui);               // 選択肢と結果／カード選択／レリック選択 を出し分け
    static bool s_framed;                      // 挿絵の見せ方：false＝画面いっぱい、true＝窓の左に額縁（試す用）

private:
    enum class Pick { None, RemoveCard, UpgradeCard, TransformCard, TransformRelic };   // 選んだ後に何を選ばせるか
    static Pick PickOf(const EventChoice& c);                     // 選択肢の結果から（events.json の type）
    static bool Pickable(Pick p, const std::string& cardId);      // このカードを選べるか（強化できる／外せる）

    void HandleInputBody(UiContext& ui, Request& rq);
    void ApplyOutcomes(const EventChoice& c);   // 選んだ結果を反映（HP・ゴールド・素材・レリック・カード・進む先）
    bool ChoiceEnabled(const EventChoice& c) const;
    void DrawChoices(UiContext& ui);            // 選択肢と結果
    void DrawCardPicker(UiContext& ui);         // カード選択（削除・強化・変化）
    void DrawRelicPicker(UiContext& ui);        // レリック選択（入れ替え）

    // 位置（描画とクリックで共有）
    void  ChoiceRect(int i, float& x, float& y, float& w, float& h) const;
    URect Column() const;                        // 右の欄（題・説明・選択肢・結果）
    URect ArtFrame() const { return { 100.0f, 148.0f, 480.0f, 480.0f }; }   // 額縁（s_framed）
    URect GainRect(int i, const URect& c) const
    {
        const float w = 380.0f;
        return { c.x + (c.w - w) / 2.0f, c.y + 232.0f + i * 52.0f, w, 44.0f };
    }
    void  CardSlot(int i, float& x, float& y) const;
    URect CardPickerPanel() const;               // カード選択の一覧を囲む窓（デッキ枚数で高さが決まる）
    int   CardAt(Point p) const;
    URect RelicRect(int i) const
    {
        const float w = 150.0f, h = 124.0f, gap = 14.0f; const int cols = 6;
        float startX = (m_sw - (cols * w + (cols - 1) * gap)) / 2.0f;
        return { startX + (i % cols) * (w + gap), 170.0f + (i / cols) * (h + gap), w, h };
    }
    URect RelicPanel() const;
    int   RelicAt(Point p) const;

    int  m_sw = 1280, m_sh = 720;   // 位置の計算に使う画面の大きさ（HandleInput/Update/Draw の最初で受け取る）

    bool m_open = false;
    bool m_preview = false;
    EventArt m_art;                 // 挿絵
    float m_time = 0.0f;            // 開いてからの秒
    std::string m_id;
    EventDef m_def;                 // 今出しているイベント（slots のあるイベントは、出す選択肢を決めた写し）
    const EventDef* Def() const { return m_def.id.empty() ? nullptr : &m_def; }
    int  m_result = -1;             // -1=選択中, >=0=結果表示（選んだ選択肢）

    // 実際に増減したもの（結果画面に一覧表示。確率つきの結果も起きたものだけ）
    struct Gain { std::string kind; std::string id; int value = 0; };   // kind: gold/hp/maxHp/material/relic/card
    std::vector<Gain> m_gains;
    float m_hpDisplay = -1.0f;      // HPが減った時の表示HP（バトルと同じく徐々に減らす。-1=なし）

    Pick m_pick = Pick::None;       // 選ばせている物（None=選択肢・結果の画面）
    int  m_pickChoice = -1;         // 選ばせる前に選んだ選択肢（選び終わったら結果に出す）
    ScrollList m_pickScroll;        // カード選択の一覧（デッキが多い時にスクロール）
    int   m_animIdx = -1;           // 変わる演出中のカード／レリック（-1=なし）
    float m_animTimer = 0.0f;
    std::string m_animTo;           // 変化・強化・入れ替え先（空=削除の塵化）
    static constexpr float ANIM_DUR = 2.0f;
    static constexpr float FX_AT = 0.36f;      // カードが中央に来る時刻（ANIM_DUR の18%）。ここから鍛冶（強化）・変化が始まる
    const char* m_fxSe = nullptr;              // 始まる時に鳴らす音（鳴らしたら nullptr）
    float AnimDur() const;                     // 演出の長さ（変化は変わった後も見せるので長め。削除は RemoveFx の長さ）
    float FxEl() const { return (AnimDur() - m_animTimer) - (m_pick == Pick::TransformRelic ? 0.0f : FX_AT); }   // 始まってからの秒（レリックはその場なので、すぐ）

    enum class Pending { None, Battle, Shop, Treasure, CardSelect };   // 結果画面のクリックで進む先
    Pending m_pending = Pending::None;
    std::string m_battleParam;      // 戦闘の種類
    std::string m_selectMode;       // カード報酬のモード
    std::vector<std::string> m_showCards;   // 手に入る瞬間を見せるカード（HandleInput の戻り値で渡す）
    std::string m_lastHoverKey;     // ホバー音を重ねないためのキー
};
