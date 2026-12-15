#include "Cursor.h"
#include <SDL3/SDL.h>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

namespace
{
    SDL_Cursor* s_cursor[(int)CursorKind::Count][2] = {};
    int s_applied = -1;   // 最後に反映した 種類*2+押し中（-1＝まだ／矢印に戻した）

    // .cur（Windows のカーソルのファイル）を読んで SDL のカーソルにする
    //   中身は大きさ違いの絵が数枚（make_cursors.py が 32・48・64 を書く）。どれも 32bit BGRA・下の行から上へ並ぶ
    //   一番小さい絵を本体に、大きい絵を「拡大率が高い画面用の絵」として付ける（SDL が画面の拡大率で選ぶ）
    SDL_Cursor* LoadCur(const wchar_t* path)
    {
        std::ifstream f(std::filesystem::path(path), std::ios::binary);
        const std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        auto u16 = [&](size_t o) { return (uint32_t)(d[o] | d[o + 1] << 8); };
        auto u32 = [&](size_t o) { return u16(o) | u16(o + 2) << 16; };
        if (d.size() < 6 || u16(2) != 2) return nullptr;   // 2＝カーソル（1 はアイコン）

        SDL_Surface* base = nullptr;
        int hotX = 0, hotY = 0;
        const uint32_t count = u16(4);
        for (uint32_t i = 0; i < count; i++)
        {
            const size_t e = 6 + 16 * (size_t)i;   // 1枚ぶんの見出し（大きさ・つまむ点・データの場所）
            if (e + 16 > d.size()) break;
            const int w = d[e] ? d[e] : 256, h = d[e + 1] ? d[e + 1] : 256;
            const size_t off = u32(e + 12);
            if (off + 40 > d.size() || u16(off + 14) != 32) continue;   // 32bit の絵だけ読む
            const size_t px = off + u32(off);                            // 絵の見出しの後ろが色
            if (px + (size_t)w * h * 4 > d.size()) continue;

            SDL_Surface* s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_BGRA32);
            if (!s) continue;
            for (int y = 0; y < h; y++)   // 下の行から並んでいるので、上下を入れ替えて写す
                std::memcpy((uint8_t*)s->pixels + (size_t)y * s->pitch, &d[px + (size_t)(h - 1 - y) * w * 4], (size_t)w * 4);
            if (!base) { base = s; hotX = (int)u16(e + 4); hotY = (int)u16(e + 6); }
            else { SDL_AddSurfaceAlternateImage(base, s); SDL_DestroySurface(s); }
        }
        if (!base) return nullptr;
        SDL_Cursor* c = SDL_CreateColorCursor(base, hotX, hotY);
        SDL_DestroySurface(base);
        return c;
    }
}

void Cursor::Load()
{
    for (int i = 0; i < (int)CursorKind::Count; i++)
        for (int p = 0; p < 2; p++)
            s_cursor[i][p] = FILES[i][p] ? LoadCur(FILES[i][p]) : nullptr;
}

void Cursor::Unload()
{
    for (auto& kind : s_cursor)
        for (auto& c : kind)
            if (c) { SDL_DestroyCursor(c); c = nullptr; }
    s_applied = -1;
}

void Cursor::Apply()
{
    const bool pressed = (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0;   // 左ボタンを押している間
    const int state = (int)s_want * 2 + (pressed ? 1 : 0);
    if (state == s_applied) return;
    s_applied = state;
    SDL_Cursor* c = pressed ? s_cursor[(int)s_want][1] : nullptr;   // 押し中の絵が無ければふだんの絵、それも無ければ矢印
    if (!c) c = s_cursor[(int)s_want][0];
    SDL_SetCursor(c ? c : SDL_GetDefaultCursor());
}

void Cursor::Reset()
{
    if (s_applied == -1) return;
    s_applied = -1;
    SDL_SetCursor(SDL_GetDefaultCursor());
}
