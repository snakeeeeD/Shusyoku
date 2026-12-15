#include "SaveStore.h"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::string SaveStore::Path(const char* name)
{
#ifdef __EMSCRIPTEN__
    return std::string("/save/") + name;
#else
    return std::string("Assets/Data/") + name;
#endif
}

void SaveStore::Flush()
{
#ifdef __EMSCRIPTEN__
    // 書いた中身は、まだメモリの上だけ。IndexedDB へ写す（終わるのは少し後。待たずに続ける）
    EM_ASM(
        FS.syncfs(false, function (err) { if (err) console.error('save: ' + err); });
    );
#endif
}
