#pragma once
// 初めての時に1回だけ出すチュートリアルの中身。文や照らす場所（論理1280x720）を変えるならここだけ。
// 出すのは SceneManager::ShowTutorialOnce（既読なら出さない → 既読にして保存 → 出す／遅らせる）
#include <vector>
#include "TutorialPanel.h"
#include "PlayerData.h"

enum class TutorialId { Field, CardSelect, Shop };   // 初戦は BattleTutorial、合成は CraftTutorial（どちらも言われた操作をすると進む）

struct TutorialDef
{
    TutorialId id;
    bool PlayerData::* seen;                    // 既読のフラグ（セーブデータ）
    float delay;                                // 遅らせて出す秒数（0＝すぐ）
    std::vector<TutorialPanel::Page> pages;
};

inline const std::vector<TutorialDef>& TutorialDefs()
{
    static const std::vector<TutorialDef> defs = {
        { TutorialId::Field, &PlayerData::tutorialField, 0.6f, {   // マップが開いて少し見せてから
            { L"マスをクリックして進む\n右端のボスを倒すと次の層へ", 228, 122, 872, 510 },
            { L"マスを進めると歩数が減る。\n歩数が０を下回ると敵が強化される。", 0, 0, 0, 0, -1, false, false, false, false, 1 },   // 照らすのは上の帯の歩数（barStat 1）
        } },
        { TutorialId::CardSelect, &PlayerData::tutorialCardSelect, 0.0f, {
            { L"1枚選ぶとデッキに加わる（スキップも可）", 298, 188, 684, 324, -1, false, false, false, true },   // 照らすのは報酬のカード全部（rewardCards）。数字は窓が無い時の予備（3枚分）
        } },
        { TutorialId::Shop, &PlayerData::tutorialShop, 0.0f, {
            { L"クリックで購入（ゴールドを使う）\n左下でカード削除、SELLで素材を売れる", 180, 120, 920, 470 },
        } },
    };
    return defs;
}
