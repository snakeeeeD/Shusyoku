#pragma once
#include <string>

// ブラウザ版の素材の束（tools/web_build.py の PACKS：boot → layer1 → event → layer2 → layer3 → video）
//   boot は始まる前にそろい、残りは始まった後に、裏でこの順に1つずつ届く（ページの loadLaterPacks）
//   届いた束は、ゲームの中に印のファイル /packs/束の名前.ok が現れる。Windows 版は、いつも全部そろっている扱い
namespace AssetPacks
{
    bool Ready(const std::string& name);   // 束が全部届いたか
    bool LoadArrived();                     // 前に呼んだ時から新しい束が届いていたら、その絵を読み足す（読んだら true）
                                            //   少し重いので、暗転の中や窓を開く時に呼ぶ（遊んでいる途中で止まらないように）
}
