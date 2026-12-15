#pragma once
// 時計（Windows の GetTickCount64 の代わり）。中身は SDL3 なので、ブラウザ版でもそのまま動く
//   ゲーム側（Scene・Game など）は SDL3 を直接さわらず、ここを通す（入力が input.h を通すのと同じ）
namespace Clock
{
    unsigned long long NowMs();   // 起動してからのミリ秒（戻らない時計。「〇ms たったか」を測る用）
}
