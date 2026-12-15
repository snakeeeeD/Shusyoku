#include "Clock.h"
#include <SDL3/SDL_timer.h>

namespace Clock
{
    unsigned long long NowMs() { return SDL_GetTicks(); }
}
