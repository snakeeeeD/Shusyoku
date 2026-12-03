#pragma once
// デバッグ：ランの状態をいじる（歩数・自由移動・イベント・層ジャンプ・素材）。
// Debug ウィンドウの「Run」タブ。マップが窓になって部屋の画面がほぼ無くなったので、どの画面からでも開けるようにした
#include "SceneType.h"
#include <functional>

namespace RunDebug
{
    void Draw(const std::function<void(SceneType)>& changeScene);   // changeScene＝層ジャンプの後に部屋へ移る
}
