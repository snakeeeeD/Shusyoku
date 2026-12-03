#pragma once
// EventEditor の中だけで使う共有（EventEditor*.cpp から include）。外から呼ぶのは EventEditor.h の関数だけ
#ifdef _DEBUG

#include "EditorCommon.h"
#include "EditorHub.h"
#include "EnumNames.h"
#include "EventDataBase.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace EventEditorDetail
{
    using namespace EditorCommon;

    inline const char* EVENT_PATH  = "Assets/Data/events.json";

    inline const char* BACKUP_PATH = "Assets/Data/events.json.bak";

    // ==================================================================
    // 結果(outcome)の種類の表
    // EventPanel::ApplyOutcomes / ChoiceEnabled と一致させる
    // ==================================================================
    enum class ParamKind { None, Material, Relic, Card, Battle, PickCard };

    struct OutcomeInfo
    {
        const char* type;
        bool usesValue;
        ParamKind param;
        bool transition;     // 画面が切り替わる（1つの選択肢で最初の1つだけ有効）
        bool picker;         // カード/レリックを選ぶ画面（1つの選択肢で最初の1つだけ有効）
        const char* hint;
    };

    inline const OutcomeInfo OUTCOMES[] = {
        { "hp",             true,  ParamKind::None,     false, false, u8"HP を増減（+で回復 / -でダメージ）" },
        { "maxHp",          true,  ParamKind::None,     false, false, u8"最大HP を増減（HP も同じだけ増減）" },
        { "gold",           true,  ParamKind::None,     false, false, u8"ゴールド増減。マイナスは支払い（足りないと選べない）" },
        { "relic",          false, ParamKind::Relic,    false, false, u8"レリック入手（param: 空=イベント用 / random=普通のレリック / common・uncommon・rare=レア度から / id）" },
        { "material",       true,  ParamKind::Material, false, false, u8"素材を value 個（0 なら1個）" },
        { "randomMaterial", true,  ParamKind::None,     false, false, u8"ランダムな素材1個（value = 層、0 = 全層から）" },
        { "addCard",        false, ParamKind::Card,     false, false, u8"デッキにカードを加える（param: randomRare=ランダムなレア / id。呪いなど）" },
        { "pickCard",       false, ParamKind::PickCard, true,  false, u8"カード報酬画面へ（param: 空=通常 / rare / upgraded）" },
        { "removeCard",     false, ParamKind::None,     false, true,  u8"デッキから1枚選んで削除" },
        { "upgradeCard",    false, ParamKind::None,     false, true,  u8"デッキから1枚選んで強化" },
        { "transformCard",  false, ParamKind::None,     false, true,  u8"デッキから1枚選んで別のカードに変える" },
        { "transformRelic", false, ParamKind::None,     false, true,  u8"レリックを1つ選んで変える（持っていないと選べない）" },
        { "battle",         false, ParamKind::Battle,   true,  false, u8"戦闘へ（param: event / normal / エンカウントid）" },
        { "shop",           false, ParamKind::None,     true,  false, u8"ショップへ" },
        { "treasure",       false, ParamKind::None,     true,  false, u8"財宝へ" },
    };

    // ==================================================================
    // 状態
    // ==================================================================
    struct State
    {
        bool open = false;
        bool loaded = false;
        bool dirty = false;

        JsonFile file;               // events.json そのもの
        int sel = -1;
        int layerFilter = -1;        // -1 = すべて / 0〜3
        int previewGold = 100;       // プレビューで「選べるか」を見る時の所持ゴールド

        std::string status;
    };

    inline State s;

    inline ojson& Events() { return s.file.doc["events"]; }

    // ---- 関数（定義は EventEditorData.cpp / EventEditorList.cpp / EventEditorEdit.cpp / EventEditorPreview.cpp） ----
    const OutcomeInfo* FindOutcome(const std::string& type);
    const std::vector<std::string>& OutcomeNames();
    std::vector<std::string> ParamOptions(ParamKind k);
    void LoadAll();
    void Validate(int index, std::vector<std::string>& err, std::vector<std::string>& warn);
    bool Save();
    std::string UniqueId(const std::string& base);
    std::string Summary(const ojson& o);
    void DrawList();
    void DrawOutcome(ojson& o);
    void DrawChoices(ojson& ev);
    void DrawEvent(ojson& ev);
    void DrawPreview(const ojson& ev);
}

#endif
