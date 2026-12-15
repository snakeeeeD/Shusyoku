// 自前の GL ローダー（GlApi.h の一覧の関数の住所を、SDL に聞いて入れる）。GL 版だけ
#ifdef GFX_GL
#include "GlApi.h"
#include <SDL3/SDL.h>

// 住所を入れる所の本体（最初は空）
#define GL_DEFINE(ret, name, args) ret (GL_APIENTRY* name) args = nullptr;
GL_FUNCS(GL_DEFINE)
#undef GL_DEFINE

namespace GlApi
{
    bool Load()
    {
        bool ok = true;
#define GL_LOAD(ret, name, args) \
        name = reinterpret_cast<ret (GL_APIENTRY*) args>(SDL_GL_GetProcAddress(#name)); \
        if (!name) { SDL_Log(u8"GL: %s が見つからない", #name); ok = false; }
        GL_FUNCS(GL_LOAD)
#undef GL_LOAD
        return ok;
    }
}
#endif
