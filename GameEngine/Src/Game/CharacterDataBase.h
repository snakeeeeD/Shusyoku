#pragma once
#include <string>
#include <vector>
#include "CardType.h"

// プレイヤーキャラ（剣士・魔法使い…）の定義。characters.json から読む
//   キャラを足す時は json に1件足すだけ（最大HP・初期デッキ）
struct CharacterDef
{
    std::string  id;                 // "knight" など（セーブと、カードの chars に書く名前）
    std::wstring name;               // 画面に出す名前
    int maxHp = 50;
    std::vector<std::string> deck;   // 初期デッキ
    int manaReturnPct = 0;           // 戦闘が終わった時、魔力の何%がHPに戻るか（残りは消える。テストプレイで決める）
    std::vector<CardType> sharedTypes;      // 剣士のカード（chars が空）のうち、このキャラも使える種類（"Move" など）
    std::vector<std::string> sharedTags;    // 同じく、使えるタグ（"Discard" など）
};

namespace CharacterDataBase
{
    void Load(const std::string& path);
    const CharacterDef& Get(const std::string& id);   // 無い id なら最初のキャラ（剣士）
}
