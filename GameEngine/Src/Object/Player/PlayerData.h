#pragma once
#include <vector>
#include <string>
#include <map>
#include <set>

// 勝った時の報酬1つ。受け取るまでセーブデータに残る（RewardListPanel が見せて、受け取った時に渡す）
struct Reward
{
    std::string kind;                    // gold / material / relic / card / bossRelic
    std::string id;                      // 素材・レリックの id
    int  count = 0;                      // 数（ゴールド・素材）
    bool rare = false;                   // 目立たせる（コア・レア素材）
    std::vector<std::string> choices;    // card：候補のカード、bossRelic：候補のレリック（開き直しても変わらない）
    int rerolls = 0;                     // card：引き直した回数
};

struct PlayerData
{
    std::string character = "knight";   // 選んだキャラ（CharacterDataBase の id）
    int hp;
    int maxHp;
    std::vector<std::string> deck;
    int currentNodeIndex;
    std::vector<bool> clearedNodes;
    int fieldPlayerCol;
    int fieldPlayerRow;
    int fieldSteps;

    bool tutorialField = false;
    bool tutorialBattle = false;
    bool tutorialCamera = false;   // カメラ操作のデモを見た（ランごとに戻す）

    int gold = 0;
    std::map<std::string, int> materials;   // 素材ID → 個数
    std::vector<std::string> relics;

    bool rewardRare = false;   // エリート撃破後のカード選択をレア寄りに（Save/Loadには入れない）

    std::vector<int>         fieldNodeTypes;   // FieldNodeTypeをintで保存
    std::vector<std::string> fieldNodeEnemyIds;
    std::vector<bool>        fieldNodeVisited;

    int removeCount = 0;   // カード削除した回数（価格に反映・引き継ぎ）

    int layer = 1;   // 現在の層
    int battlesWon = 0;   // このランで勝った戦闘の数（3戦目からのヒントなど）

    std::string lastNormalEnemy;   // 直前に戦った通常敵の敵ID（連続回避・シーンを跨いで保持）
    std::string lastEliteEnemy;    // 直前に戦ったエリートの敵ID

    float masterVolume = 1.0f;
    float bgmVolume = 0.5f;

    bool tutorialCraft = false;   // 初勝利のクラフト導入を済ませたか

    bool tutorialCardSelect = false;
    bool tutorialShop = false;
    bool tutorialRest = false;
    std::set<std::string> seenHints;   // 表示済みのその場ヒントid
    std::vector<Reward> rewards;   // まだ受け取っていない報酬（戦闘の勝利）
    bool startBlessing = false;   // ランの始めの「旅立ち」をまだ選んでいない（セーブに入れる＝選ぶ前にやめても次に開く）
    std::string openNode;         // 開いたまま選び終わっていないマス（イベントのid、休憩は "rest"。空＝なし）。つづきから開き直す

    std::map<std::string, int> relicCounters;   // レリックid → 現在カウント
};