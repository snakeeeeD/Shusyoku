#include "AssetPacks.h"
#include <filesystem>

#ifdef __EMSCRIPTEN__
namespace
{
    int s_seen = 0;   // 前に聞いた時の、印のファイルの数

    int CountMarks()
    {
        std::error_code ec;
        int n = 0;
        for (std::filesystem::directory_iterator it("/packs", ec), end; !ec && it != end; it.increment(ec)) n++;
        return n;
    }
}

bool AssetPacks::Ready(const std::string& name)
{
    std::error_code ec;
    return std::filesystem::exists("/packs/" + name + ".ok", ec);
}

bool AssetPacks::TakeArrived()
{
    const int n = CountMarks();
    if (n == s_seen) return false;
    s_seen = n;
    return true;
}
#else
bool AssetPacks::Ready(const std::string&) { return true; }
bool AssetPacks::TakeArrived() { return false; }
#endif
