#pragma once
#include <string>
#include <vector>

// カード報酬の候補（3枚。四つ葉の栞で4枚）を作る（戦闘の勝利・イベントで共通）
namespace CardChoices
{
    std::vector<std::string> Make(const std::string& mode);   // ""＝通常／"rare"／"upgraded"
    std::vector<std::string> Reroll(const std::string& mode, const std::vector<std::string>& old);   // 前の候補と重ならないように作り直す
}
