#pragma once
// EffectEditor の中だけで使う共有（EffectEditor*.cpp から include）。外から呼ぶのは EffectEditor.h の関数だけ
#ifdef _DEBUG

#include "EditorCommon.h"
#include <string>

namespace EffectEditorDetail
{
    using namespace EditorCommon;

    inline const char* FX_PATH          = "Assets/Data/effects.json";
    inline const char* FX_BACKUP_PATH   = "Assets/Data/effects.json.bak";
    inline const char* POST_PATH        = "Assets/Data/post_look.json";
    inline const char* POST_BACKUP_PATH = "Assets/Data/post_look.json.bak";

    // 再生する場所：盤面の中央＝ワールドの原点（BattleScene::GridToWorld は盤面の真ん中が 0）
    // 飛ばす時は画面の左3マスから（カメラは -Z 向きなので、画面の左＝ワールドの +X）
    constexpr float FLY_FROM_X = 3.3f;

    struct State
    {
        bool open = false;
        bool loaded = false;

        JsonFile fx;                // effects.json そのもの
        JsonFile post;              // post_look.json そのもの
        bool fxDirty = false;       // 保存していない変更があるか
        bool postDirty = false;
        int fxPending = -1;         // ゲームにまだ入れていない変更のある演出（-1＝無し。手を離した時に入れる）

        int sel = -1;               // 選んでいる演出（"effects" の何番目）
        char search[64] = {};
        int postSel = 0;            // 選んでいる層（"layers" の何番目）

        // 再生
        float height = 0.4f;        // 出す高さ（敵に出す時と同じ）
        bool fly = false;           // 飛ばして出す（飛び道具・つなぐ物）
        bool loop = false;          // くり返し出す
        float loopSec = 1.5f;       // その間隔（秒）
        float loopTimer = 0.0f;
        bool replayOnEdit = true;   // 変えたら出し直す
        bool mute = false;          // 効果音を消す（閉じたら設定の音量に戻す）

        std::string status;
    };

    inline State s;

    inline ojson& Effects() { return s.fx.doc["effects"]; }
    inline ojson& Layers()  { return s.post.doc["layers"]; }

    // ---- 関数（定義は EffectEditorData.cpp / EffectEditorList.cpp / EffectEditorTree.cpp） ----
    void LoadAll();                // 2つのファイルを読む（Revert の時は、ゲームに入れた値もファイルの値に戻す）
    bool Save();
    void ApplyEffect(int index);   // その演出だけゲームに読み直す
    void ApplyPost();              // post_look.json の中身をゲームに読み直す
    void SetMute(bool on);
    void Play();                   // 選んでいる演出を盤面の中央で出す
    void UpdatePlay(float dt);     // 手を離した時の反映と出し直し・くり返し
    void DrawPlayBar();
    void DrawList();
    bool EditObject(ojson& obj, const char* skipKey = nullptr);   // JSON の木をそのまま編集する（変えたら true）。skipKey は出さない
    bool EditGlow(ojson& e);       // 演出ごとのブルーム（"glow"。書いていない演出は 1）
}

#endif
