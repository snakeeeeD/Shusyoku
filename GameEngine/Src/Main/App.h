#pragma once
// ゲーム側から「アプリ（窓・毎フレームの回し方）」に頼むこと。中身は main.cpp
//   ゲーム側は SDL や Windows の命令を直接呼ばずに、ここを通す
namespace App
{
    void RequestQuit();   // ゲームを終える（今のフレームを描き終えてから止まる）
}
