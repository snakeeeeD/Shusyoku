#pragma once
// RelicEditor の中だけで使う共有（RelicEditor*.cpp から include）。外から呼ぶのは RelicEditor.h の関数だけ
#ifdef _DEBUG

#include "EditorCommon.h"
#include "EnumNames.h"
#include "PlayerDataManager.h"
#include "RelicManager.h"
#include "TextureManager.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace RelicEditorDetail
{
    using namespace EditorCommon;

    inline const char* RELIC_PATH  = "Assets/Data/relics.json";

    inline const char* BACKUP_PATH = "Assets/Data/relics.json.bak";

    struct State
    {
        bool open = false;
        bool loaded = false;
        bool dirty = false;

        JsonFile file;          // relics.json そのもの
        int sel = -1;
        int rarityFilter = -1;  // -1 = すべて

        std::string status;
    };

    inline State s;

    inline ojson& Relics() { return s.file.doc["relics"]; }

    inline const std::vector<std::string>& KindNames()    { static auto v = EnumNames::RelicKindNames();                 return v; }

    inline const std::vector<std::string>& RarityNames()  { static auto v = EnumNames::Names(EnumNames::RelicRarities);  return v; }

    inline const std::vector<std::string>& EffectNames()  { static auto v = EnumNames::Names(EnumNames::RelicEffects);   return v; }

    // ---- 関数（定義は RelicEditorData.cpp / RelicEditorList.cpp / RelicEditorEdit.cpp） ----
    const char* RarityHint(const std::string& r);
    ImVec4 RarityColor(const std::string& r);
    void LoadAll();
    std::vector<int> NumbersIn(const std::string& text);
    void Validate(int index, std::vector<std::string>& err, std::vector<std::string>& warn);
    bool Save();
    std::string UniqueId(const std::string& base);
    bool Owned(const std::string& id);
    void DrawList();
    void DrawRelic(ojson& r);
}

#endif
