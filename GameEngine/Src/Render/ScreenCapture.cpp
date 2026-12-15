#include "ScreenCapture.h"
#include "Gfx.h"
#include <SDL3/SDL.h>
#include <cstdint>
#include <fstream>
#include <vector>

namespace
{
    bool s_requested = false;

#ifdef GFX_GL
    constexpr const char* BACKEND = "gl";
#else
    constexpr const char* BACKEND = "d3d11";
#endif

    void Put16(std::vector<std::uint8_t>& b, std::uint32_t v)
    {
        b.push_back((std::uint8_t)(v & 0xFF));
        b.push_back((std::uint8_t)((v >> 8) & 0xFF));
    }
    void Put32(std::vector<std::uint8_t>& b, std::uint32_t v)
    {
        Put16(b, v & 0xFFFF);
        Put16(b, v >> 16);
    }

    // 24bit の BMP。行は下から並べる決まり（rgba は「0行目＝上」）。1行は 4byte の倍数にそろえる
    bool WriteBmp(const char* path, const std::vector<std::uint8_t>& rgba, int w, int h)
    {
        const std::uint32_t rowBytes = ((std::uint32_t)w * 3 + 3) & ~3u;
        const std::uint32_t dataBytes = rowBytes * (std::uint32_t)h;
        std::vector<std::uint8_t> out;
        out.reserve(54 + dataBytes);
        out.push_back('B'); out.push_back('M');
        Put32(out, 54 + dataBytes); Put32(out, 0); Put32(out, 54);              // ファイルの頭（全体の大きさ・画素の始まり）
        Put32(out, 40); Put32(out, (std::uint32_t)w); Put32(out, (std::uint32_t)h);   // 絵の頭（大きさ）
        Put16(out, 1); Put16(out, 24); Put32(out, 0); Put32(out, dataBytes);
        Put32(out, 2835); Put32(out, 2835); Put32(out, 0); Put32(out, 0);
        for (int y = h - 1; y >= 0; y--)
        {
            const std::uint8_t* p = &rgba[(size_t)y * w * 4];
            for (int x = 0; x < w; x++, p += 4)
            {
                out.push_back(p[2]); out.push_back(p[1]); out.push_back(p[0]);   // BMP は B, G, R の順
            }
            for (std::uint32_t pad = (std::uint32_t)w * 3; pad < rowBytes; pad++) out.push_back(0);
        }
        std::ofstream f(path, std::ios::binary);
        f.write(reinterpret_cast<const char*>(out.data()), (std::streamsize)out.size());
        return (bool)f;
    }
}

namespace ScreenCapture
{
    void Request() { s_requested = true; }

    void SaveIfRequested()
    {
        if (!s_requested) return;
        s_requested = false;

        std::vector<std::uint8_t> rgba;
        int w = 0, h = 0;
        if (!Gfx::ReadScreen(rgba, w, h))
        {
            SDL_Log(u8"画面の書き出し：画面の絵を読めなかった");
            return;
        }
        SDL_CreateDirectory("capture");
        SDL_Time now = 0;
        SDL_DateTime dt = {};
        SDL_GetCurrentTime(&now);
        SDL_TimeToDateTime(now, &dt, true);
        char path[128];
        SDL_snprintf(path, sizeof(path), "capture/%s_%04d%02d%02d_%02d%02d%02d.bmp",
            BACKEND, dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second);
        if (WriteBmp(path, rgba, w, h))
            SDL_Log(u8"画面を書き出した：%s（%d x %d）", path, w, h);
        else
            SDL_Log(u8"画面の書き出し：ファイルを作れなかった（%s）", path);
    }
}
