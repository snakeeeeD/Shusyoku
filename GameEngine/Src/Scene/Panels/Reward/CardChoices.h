#pragma once
#include <string>
#include <vector>

// カード報酬の候補3枚を作る（戦闘の勝利・イベントで共通）
namespace CardChoices
{
    std::vector<std::string> Make(const std::string& mode);   // ""＝通常／"rare"／"upgraded"
}
