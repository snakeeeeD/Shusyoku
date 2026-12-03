#pragma once
// マップのデータと決まり（生成・移動・マスに入った時に起きること）。画面は持たない。
// 中身は PlayerData だけ（写しを持たないので、どの画面から見ても同じ。戦闘やイベントで変わってもずれない）
#include "FieldNodeType.h"
#include "EncounterData.h"
#include <string>

namespace FieldMap
{
    constexpr int COLS = 12, ROWS = 7;
    constexpr int Index(int col, int row) { return col * ROWS + row; }   // PlayerData の fieldNode〜 の番号

    struct Battle   // 次の戦闘
    {
        std::string enemyId;                        // 空＝種類と段で決まる
        int seed = 0, overflow = 0, tier = 1;       // overflow＝歩数切れで敵が強くなる段階
        EncCategory category = EncCategory::Normal;
    };
    struct Step     // マスに入って起きること
    {
        enum class Go { None, Battle, Rest, Event, Shop } go = Go::None;   // None＝通ったことのあるマス
        Battle battle;
        std::string eventId;
    };

    inline bool g_freeMove = false;         // デバッグ：どのマスへも動ける

    bool Exists();                          // マップができている
    void Ensure();                          // 無ければ作って保存する（ラン開始・次の層）
    FieldNodeType TypeAt(int col, int row);
    bool Visited(int col, int row);
    bool IsPlayer(int col, int row);        // 現在地
    bool CanMove(int col, int row);         // 現在地のとなりで、通れるマス

    Step   Enter(int col, int row);         // そのマスへ動く（歩数・通った印・保存まで）
    Battle EventBattle(EncCategory cat, const std::string& param);   // イベントから始まる戦闘
    bool   ResumeBattle(Battle& out);       // 戦闘の途中でやめていた（まだ勝っていない戦闘のマスに居る）
    int    Overflow();                      // 歩数切れで敵が強くなる段階（忍び足の外套の分は引く）
}
