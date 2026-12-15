#pragma once
// 合成のチュートリアル：初勝利でもらったコアと素材2種類で、言われた操作をしながら1枚作る。
// 作るかスキップするまで、照らしている所しか押せない（報酬の画面から先にも進めない）。
// ここは手順の表（指示・目的の一文）と「できたか」「どこを照らすか」だけ。進み方・OK・スキップ・描き方は ActionGuide
#include <vector>
#include <string>
#include "Point.h"   // 画面の上の点
#include "ActionGuide.h"
#include "URect.h"

class RewardListPanel;
class ItemPanel;
struct UiContext;

class CraftTutorial
{
public:
    static constexpr const char* CORE = "core_slash";       // 初勝利でもらうコア（BattleScene::DropMaterials と同じ）
    static constexpr const char* MOD_A = "sword_fragment";  // 素材1つめ（ダメージ+3）
    static constexpr const char* MOD_B = "iron_shard";      // 素材2つめ（攻撃につけるとブロック+2）

    void Start();
    bool Active() const { return m_guide.Active(); }
    bool ConsumeFinished() { return m_guide.ConsumeFinished(); }   // 作った／スキップした（その1回だけ true）
    void OnCrafted() { m_made = true; }                             // 合成した（SceneManager から）

    // 今の手順ができたかを、報酬と持ち物の窓の今の状態から見る
    void Update(float dt, const ItemPanel& items);
    // 照らす場所（itemsBtn＝上の帯の「アイテム」）。clickable＝押せる所だけ（入る先の枠は照らすが押させない）
    std::vector<URect> Spots(const RewardListPanel& rewards, const ItemPanel& items, const URect& itemsBtn, bool clickable) const;
    bool SkipClicked(Point p, float screenW) { return m_guide.SkipClicked(p, screenW); }
    bool AllowsClick(Point p, const std::vector<URect>& clickSpots) const;   // 押せる所だけ（OK の間はどこも押せない）
    void Draw(UiContext& ui, const std::vector<URect>& spots, const std::vector<URect>& clickSpots) const;

private:
    ActionGuide m_guide;
    bool m_made = false;
};
