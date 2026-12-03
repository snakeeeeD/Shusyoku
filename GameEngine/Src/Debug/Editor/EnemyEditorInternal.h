#pragma once
// 敵エディタの中だけで使う共有（EnemyEditor*.cpp から include）。外から呼ぶのは EnemyEditor.h の Toggle / IsOpen / Draw だけ
#ifdef _DEBUG

#include "EditorCommon.h"
#include "EditorHub.h"
#include "EnumNames.h"
#include "EffectDataBase.h"
#include "ParticleBurst.h"
#include "SpriteSheet.h"
#include "EnemyDataBase.h"
#include "EnemyIntentVisual.h"
#include "RangeShape.h"
#include "TextureManager.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace EnemyEditorDetail
{
    using namespace EditorCommon;

    inline constexpr float CELL = 52.0f;   // プレビュー盤面の1マス(px)
    inline const char* ENEMY_PATH  = "Assets/Data/enemies.json";
    inline const char* BACKUP_PATH = "Assets/Data/enemies.json.bak";

    struct State
    {
        bool open = false;
        bool loaded = false;
        bool dirty = false;

        JsonFile file;                 // enemies.json そのもの

        int sel = -1;                  // 選択中の敵（doc["enemies"] の添字）
        int act = 0;                   // プレビューする行動

        // プレビュー盤面の位置（データの col/row）
        int ec = PLAYER_COL, er = 1;   // 敵
        int pc = PLAYER_COL, pr = PLAYER_ROW;   // プレイヤー
        int drag = 0;                  // 0:なし 1:敵 2:プレイヤー
        bool showMove = true;          // 接近後の範囲も出す

        std::string status;
    };
    inline State s;   // 編集の状態（エディタ全体で1つ）

    inline ojson& Enemies() { return s.file.doc["enemies"]; }

    // プルダウンの選択肢（表から作る）
    inline const std::vector<std::string>& RangeNames()     { static auto v = EnumNames::Names(EnumNames::RangeTypes);  return v; }
    inline const std::vector<std::string>& ApproachNames()  { static auto v = EnumNames::Names(EnumNames::Approaches);  return v; }
    inline const std::vector<std::string>& AnchorNames()    { static auto v = EnumNames::Names(EnumNames::Anchors);     return v; }
    inline const std::vector<std::string>& KindNames()      { static auto v = EnumNames::Names(EnumNames::EffectKinds); return v; }
    inline const std::vector<std::string>& ApplyToNames()   { static auto v = EnumNames::Names(EnumNames::ApplyTos);    return v; }
    inline const std::vector<std::string>& BuffNames()      { static auto v = EnumNames::Names(EnumNames::BuffTypes);   return v; }
    inline const std::vector<std::string>& ConditionNames() { static auto v = EnumNames::Names(EnumNames::Conditions);  return v; }
    inline const std::vector<std::string>& DestNames()      { static auto v = EnumNames::Names(EnumNames::AddCardDestinations); return v; }

    inline std::string g_fxReqId, g_fxReqKey;         // 再生ボタンの要求
    inline int g_fxReqAct = -1;

    struct Aim { int dx = 0, dy = 0; };

    // ---- 関数（// の後ろ＝置いてあるファイル） ----
    void SpawnFx(const std::string& id, ImVec2 at, float delay);
    void UpdateAndDrawFx(ImDrawList* dl, float dt);
    bool VfxRow(ojson& act, int actIndex, const char* key, const char* fallback, const char* note);
    void LoadAll();
    TargetSpec ToTarget(const ojson& j);
    Effect ToEffect(const ojson& j);
    Aim AimToPlayer(int ec, int er);
    bool InTarget(int c, int r, const TargetSpec& t, int ec, int er, const std::vector<std::pair<int, int>>& shape);
    bool Threatens(int c, int r, const ojson& action, int ec, int er, const std::vector<std::pair<int, int>>& shape);
    std::vector<std::pair<int, int>> ApproachPath(const ojson& action, const std::vector<std::pair<int, int>>& shape);
    void CheckTarget(const ojson& t, const std::string& where, std::vector<std::string>& err);
    void Validate(int index, std::vector<std::string>& err, std::vector<std::string>& warn);
    bool Save();
    std::vector<std::pair<int, int>> ShapeOf(const ojson& en);
    void DrawList();
    void DrawTargetEditor(ojson& t);
    void DrawEffectEditor(ojson& e);
    std::string DescriptionPreview(const ojson& act);
    void DrawIntentIcons(const ojson& act);
    void DrawActions(ojson& en);
    void DrawBasics(ojson& en);
    void DrawPreview(ojson& en);
    void DrawActionSelect(ojson& act);
    void DrawActionTargets(ojson& act);
    void DrawActionEffects(ojson& act);
    void DrawActionVfx(ojson& act, int a);
}

#endif
