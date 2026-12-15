#pragma once
#include <string>

// セーブ・設定を書く場所（中身は Windows とブラウザで違う。ゲーム側はここを通す）
//   Windows：今まで通り Assets/Data/○○
//   ブラウザ：/save/○○。/save は IndexedDB（ブラウザの保存場所）とつながっている（Web/save_fs.js）
//            ページを閉じても残る。ゲームが始まる前に、中身を読んである
namespace SaveStore
{
    std::string Path(const char* name);   // 例 Path("settings.json")
    void Flush();                          // 書いた後に呼ぶ（ブラウザ：IndexedDB へ写す。Windows：何もしない）
}
