#include "DebugLog.h"

#ifdef _WIN32
#include <Windows.h>

void DebugLog(const wchar_t* text) { OutputDebugStringW(text); }
void DebugLog(const char* text) { OutputDebugStringA(text); }

#else
#include "TextConv.h"
#include <SDL3/SDL_log.h>
#include <string>

namespace
{
    // SDL_Log は1回ごとに改行するので、最後の改行は外す（OutputDebugString は自分で "\n" を付ける書き方だった）
    void Write(std::string s)
    {
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        SDL_Log("%s", s.c_str());
    }
}

void DebugLog(const wchar_t* text) { if (text) Write(ToUtf8(text)); }
void DebugLog(const char* text) { if (text) Write(text); }

#endif
