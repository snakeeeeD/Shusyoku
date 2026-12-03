#pragma once
// CraftEditor の中だけで使う共有（CraftEditor*.cpp から include）。外から呼ぶのは CraftEditor.h の関数だけ
#ifdef _DEBUG

#include "CardDataBase.h"
#include "EditorCardOverlay.h"
#include "EditorCommon.h"
#include "EditorHub.h"
#include "EnumNames.h"
#include "MaterialDataBase.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace CraftEditorDetail
{
    using namespace EditorCommon;

    inline const char* MAT_PATH    = "Assets/Data/materials.json";

    inline const char* BACKUP_PATH = "Assets/Data/materials.json.bak";

    inline constexpr int MAX_SLOTS = 6;

    // ==================================================================
    // 素材の効果の付き方（CardDataBase.cpp の applyEntry と一致させる）
    // ==================================================================
    struct SlotInfo
    {
        const char* slot;
        bool usesValue;
        bool usesType;       // type（効果の種類）を指定する
        bool usesDuration;
        const char* hint;
    };

    inline const SlotInfo SLOTS[] = {
        { "amplifyMain", true,  false, false, u8"メイン効果の値 +value" },
        { "amplifyAll",  true,  false, false, u8"付いている効果すべての値 +value（最後にまとめてかかる）" },
        { "hits",        true,  false, false, u8"連撃数 +value" },
        { "main",        true,  true,  true,  u8"メイン効果を type/value で置き換える" },
        { "sub",         true,  true,  true,  u8"サブ効果（2枠まで。同じ種類なら加算）" },
        { "onHit",       true,  true,  true,  u8"命中時の効果（2枠まで。同じ種類なら加算）" },
        { "pierce",      false, false, false, u8"貫通にする" },
        { "dash",        true,  false, false, u8"移動攻撃にする（近接なら十字に）・射程 +value" },
        { "range",       true,  false, false, u8"範囲化（近接なら周囲1マス）・射程 +value" },
        { "exhaust",     true,  false, false, u8"廃棄にする代わりにメイン +value" },
        { "reckless",    true,  false, true,  u8"メイン +value、自分に duration ダメージ" },
        { "none",        false, false, false, u8"効果なし（コストとタグだけ）" },
        { "onArrival",   false, false, false, u8"未実装（効果なし）" },
    };

    // ==================================================================
    // 状態
    // ==================================================================
    struct State
    {
        bool open = false;
        bool loaded = false;
        bool dirty = false;

        JsonFile file;          // materials.json そのもの
        int tab = 0;            // 0:素材 1:土台
        int selMat = -1, selBase = -1;

        // 合成プレビュー
        std::string pvBase;
        std::string pvMats[MAX_SLOTS];
        bool overlay = true;
        bool overlayLeft = true;   // カード編集のプレビュー（右）と重ならないよう既定は左

        std::string pvKey;      // 前回プレビューを作った時の中身（変わった時だけ作り直す）
        bool pvOk = false;
        std::string pvError;
        std::string pvId;       // "CRAFT:土台|素材|素材"
        CardData pvCard;

        std::string status;
    };

    inline State s;

    inline ojson& Bases() { return s.file.doc["bases"]; }

    inline ojson& Mats() { return s.file.doc["materials"]; }

    inline const std::vector<std::string>& TypeNames()   { static auto v = EnumNames::Names(EnumNames::CardTypes);       return v; }

    inline const std::vector<std::string>& RangeNames()  { static auto v = EnumNames::Names(EnumNames::RangeTypes);      return v; }

    inline const std::vector<std::string>& EffectNames() { static auto v = EnumNames::Names(EnumNames::CardEffectTypes); return v; }

    inline const std::vector<std::string>& BuffNames()   { static auto v = EnumNames::Names(EnumNames::BuffTypes);       return v; }

    inline const std::vector<std::string>& SlotNames()   { static auto v = EnumNames::Names(EnumNames::CraftSlots);      return v; }

    // ---- 関数（定義は CraftEditorData.cpp / CraftEditorPreview.cpp / CraftEditorList.cpp / CraftEditorEdit.cpp） ----
    const SlotInfo* FindSlot(const std::string& s);
    std::vector<std::string> VfxNames();
    void LoadAll();
    const ojson* FindById(ojson& list, const std::string& id);
    bool InList(const std::vector<std::string>& list, const std::string& v);
    int CountId(const std::string& id);
    void ValidateBase(const ojson& b, std::vector<std::string>& err);
    void ValidateMat(const ojson& m, std::vector<std::string>& err, std::vector<std::string>& warn);
    bool Save();
    std::string UniqueId(const std::string& base);
    void UpdatePreview();
    void DrawPreviewPanel();
    void DrawList(ojson& list, int& sel, bool isBase);
    void DrawCommon(ojson& e);
    void DrawBase(ojson& b);
    void DrawMaterial(ojson& m);
}

#endif
