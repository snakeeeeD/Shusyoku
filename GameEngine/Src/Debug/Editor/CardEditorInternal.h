#pragma once
// CardEditor の中だけで使う共有（CardEditor*.cpp から include）。外から呼ぶのは CardEditor.h の関数だけ
#ifdef _DEBUG

#include "CardDataBase.h"
#include "CardVisual.h"
#include "EditorCardOverlay.h"
#include "EditorCommon.h"
#include "EditorHub.h"
#include "EnumNames.h"
#include "RangeShape.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace CardEditorDetail
{
    using namespace EditorCommon;

    inline constexpr float CELL = 46.0f;   // 射程プレビューの1マス(px)

    inline const char* CARD_PATH   = "Assets/Data/cards.json";

    inline const char* BACKUP_PATH = "Assets/Data/cards.json.bak";

    // ==================================================================
    // 新規作成のテンプレート（よく使う形を選んで作り、あとは中身を変えるだけにする）
    // ==================================================================
    struct CardTemplate
    {
        const char* label;    // メニューに出す名前
        const char* prefix;   // id の頭（ATK_ / SKL_ / POW_ …）
        const char* json;     // カードの中身（id は自動で付ける）
    };

    inline const CardTemplate TEMPLATES[] = {
        { u8"攻撃（単体）", "ATK_new",
          u8R"({"name":"新しい攻撃","type":"Attack","rarity":"Common","cost":1,"range":1,"rangeType":"Adjacent",
               "description":"敵に{value}ダメージ","upgrade":{"mainValue":3},
               "mainEffect":{"type":"Damage","value":6},"vfx":"slash","tags":["Strike"]})" },
        { u8"攻撃（範囲）", "ATK_new",
          u8R"({"name":"新しい範囲攻撃","type":"Attack","rarity":"Uncommon","cost":2,"range":1,"rangeType":"Area",
               "description":"周囲の敵に{value}ダメージ","upgrade":{"mainValue":3},
               "mainEffect":{"type":"Damage","value":5},"vfx":"slash_spin","tags":[]})" },
        { u8"攻撃＋デバフ", "ATK_new",
          u8R"({"name":"新しいデバフ攻撃","type":"Attack","rarity":"Common","cost":1,"range":1,"rangeType":"Adjacent",
               "description":"敵に{value}ダメージ\n脱力{onhit}","upgrade":{"mainValue":2,"onHitValue":1},
               "mainEffect":{"type":"Damage","value":5},
               "onHitEffect":{"type":"ApplyDebuff","value":1,"duration":1,"buffType":"Weak"},"vfx":"slash","tags":[]})" },
        { u8"防御（ブロック）", "SKL_new",
          u8R"({"name":"新しい防御","type":"Skill","rarity":"Common","cost":1,"range":0,"rangeType":"None",
               "description":"ブロック+{value}","upgrade":{"mainValue":3},
               "mainEffect":{"type":"Block","value":5},"tags":["Bulwark"]})" },
        { u8"ドロー", "SKL_new",
          u8R"({"name":"新しいドロー","type":"Skill","rarity":"Common","cost":0,"range":0,"rangeType":"None",
               "description":"カードを{value}枚引く","upgrade":{"mainValue":1},
               "mainEffect":{"type":"Draw","value":2},"tags":[]})" },
        { u8"パワー（永続バフ）", "POW_new",
          u8R"({"name":"新しいパワー","type":"Power","rarity":"Uncommon","cost":1,"range":0,"rangeType":"None",
               "description":"攻撃力+{value}","upgrade":{"mainValue":1},
               "mainEffect":{"type":"ApplyBuff","value":2,"duration":-1,"buffType":"AttackUp"},"tags":[]})" },
        { u8"移動", "MOV_new",
          u8R"({"name":"新しい移動","type":"Move","rarity":"Common","cost":1,"range":2,"rangeType":"Diamond",
               "description":"2マスまで移動","upgrade":{"range":1,"description":"3マスまで移動"},
               "mainEffect":{"type":"None","value":0},"tags":[]})" },
        { u8"罠を置く", "SKL_new",
          u8R"({"name":"新しい罠","type":"Skill","rarity":"Common","cost":1,"range":2,"rangeType":"Diamond",
               "description":"爆発する罠を置く（{value}ダメージ）","upgrade":{"mainValue":3},
               "mainEffect":{"type":"PlaceTrap","value":8,"trapType":"explosion"},"tags":["Trap"]})" },
        { u8"状態異常／呪い（使えない）", "STS_new",
          u8R"({"name":"新しい呪い","type":"Curse","cost":0,"range":0,"rangeType":"None",
               "description":"使用できない","mainEffect":{"type":"None","value":0},
               "unplayable":true,"generated":true,"tags":[]})" },
    };

    struct State
    {
        bool open = false;
        bool loaded = false;
        bool dirty = false;

        JsonFile file;                // cards.json そのもの

        int sel = -1;
        int typeFilter = -1;          // -1 = すべて
        int rarityFilter = -1;

        bool overlay = true;          // ゲーム画面にカードを出す
        bool overlayLeft = false;     // 左側に出す（既定は右）
        bool gridUpgraded = false;    // 射程プレビューを強化後で見る

        // プレビュー用：ゲームと同じ読み方で作った CardData
        std::string parsedText;
        bool parseOk = false;
        CardData base, upgraded;
        bool hasUpgrade = false;

        // 一覧の「!」（問題のあるカード）。全カードの検証は重いので、カードが変わった時だけ作り直す
        std::vector<bool> listErr;
        bool listStale = true;

        std::string status;
    };

    inline State s;

    inline ojson& Cards() { return s.file.doc["cards"]; }

    inline const std::vector<std::string>& TypeNames()     { static auto v = EnumNames::Names(EnumNames::CardTypes);       return v; }

    inline const std::vector<std::string>& RarityNames()   { static auto v = EnumNames::Names(EnumNames::CardRarities);    return v; }

    inline const std::vector<std::string>& RangeNames()    { static auto v = EnumNames::Names(EnumNames::RangeTypes);      return v; }

    inline const std::vector<std::string>& EffectNames()   { static auto v = EnumNames::Names(EnumNames::CardEffectTypes); return v; }

    inline const std::vector<std::string>& BuffNames()     { static auto v = EnumNames::Names(EnumNames::BuffTypes);       return v; }

    // ---- 関数（定義は CardEditorData.cpp / CardEditorList.cpp / CardEditorEdit.cpp / CardEditorPreview.cpp） ----
    std::vector<std::string> VfxNames();
    void LoadAll();
    bool InList(const std::vector<std::string>& list, const std::string& v);
    void CheckEffect(const ojson& card, const char* key, bool needType, std::vector<std::string>& err);
    void Validate(int index, std::vector<std::string>& err, std::vector<std::string>& warn);
    void UpdateParsed();
    void RefreshListErrors();   // 一覧の「!」を作り直す（CardEditorData.cpp）
    bool Save();
    bool FlagKey(const char* label, ojson& obj, const char* key);
    bool IntKeyOmitZero(const char* label, ojson& obj, const char* key, float width = 80.0f);
    std::string UniqueId(const std::string& base);
    void DrawList();
    void DrawEffectBlock(ojson& card, const char* key, const char* hint, bool required);
    void DrawVfx(ojson& c);
    void DrawTags(ojson& c);
    void DrawUpgrade(ojson& c);
    void DrawCard(ojson& c);
    void DrawRangePreview();
}

#endif
