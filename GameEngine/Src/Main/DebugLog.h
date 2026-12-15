#pragma once
// 開発用のログ出し（VS の「出力」の窓・ブラウザの開発者ツールの Console）
//   Windows 版は今まで通り OutputDebugString。ほかは SDL_Log
//   Windows 版の "〜"（u8 の付かない文字列）は Shift_JIS なので、SDL_Log（UTF-8 として読む）に渡すと日本語が化ける。だから Windows だけ分けている
void DebugLog(const wchar_t* text);
void DebugLog(const char* text);
