#include "EffectEditorInternal.h"

#ifdef _DEBUG

#include "Audio.h"
#include "EffectDataBase.h"
#include "EffectManager.h"
#include "PostLook.h"
#include "Settings.h"
#include <exception>

// 読み書きと、ゲームへの反映（演出・画面の仕上げを読み直す／効果音を消す／盤面の中央で出す）

namespace EffectEditorDetail
{
    void LoadAll()
    {
        // 保存していない値をゲームに入れていたら、ファイルの値に戻す（Revert の時）
        const bool fxBack = s.loaded && s.fxDirty, postBack = s.loaded && s.postDirty;

        s.loaded = false;
        s.fxPending = -1;
        if (!s.fx.Load(FX_PATH) || !s.fx.doc.contains("effects") || !Effects().is_array())
        {
            s.status = s.fx.error.empty() ? "effects.json has no \"effects\" array" : s.fx.error;
            return;
        }
        if (!s.post.Load(POST_PATH) || !s.post.doc.contains("layers") || !Layers().is_array())
        {
            s.status = s.post.error.empty() ? "post_look.json has no \"layers\" array" : s.post.error;
            return;
        }
        s.loaded = true;
        s.fxDirty = s.postDirty = false;
        if (s.sel >= (int)Effects().size()) s.sel = -1;
        if (s.postSel >= (int)Layers().size()) s.postSel = 0;
        if (fxBack) { EffectManager::Clear(); EffectDataBase::Load(FX_PATH); }
        if (postBack) PostLook::Reload();
        s.status = "Loaded " + std::to_string(Effects().size()) + " effects";
    }

    // 値だけ書き換えて保存（手で整えた並び・改行・0.80 のような書き方を残す）
    bool Save()
    {
        if (s.fxDirty)
        {
            if (!s.fx.SaveKeepFormat(FX_PATH, FX_BACKUP_PATH)) { s.status = s.fx.error; return false; }
            s.fxDirty = false;
        }
        if (s.postDirty)
        {
            if (!s.post.SaveKeepFormat(POST_PATH, POST_BACKUP_PATH)) { s.status = s.post.error; return false; }
            s.postDirty = false;
        }
        s.status = "Saved";
        return true;
    }

    // 1つの演出だけ読み直す。出ている演出は読んだデータ（EffectDef）を指しているので、先に全部消す
    void ApplyEffect(int index)
    {
        if (index < 0 || index >= (int)Effects().size()) return;
        ojson one = ojson::object();
        one["effects"] = ojson::array();
        one["effects"].push_back(Effects()[index]);
        EffectManager::Clear();
        try { EffectDataBase::LoadText(one.dump()); }
        catch (const std::exception& e) { s.status = std::string("apply failed: ") + e.what(); }
    }

    void ApplyPost()
    {
        if (!PostLook::Apply(s.post.doc.dump())) s.status = "post_look apply failed";
    }

    void SetMute(bool on)
    {
        s.mute = on;
        Audio::SetSeMasterVolume(on ? 0.0f : Settings::Get().seVolume);
    }

    void Play()
    {
        if (s.sel < 0 || s.sel >= (int)Effects().size()) return;
        const std::string id = Effects()[s.sel].value("id", std::string());
        if (s.fly) EffectManager::PlayFrom(id, XMFLOAT3(FLY_FROM_X, s.height, 0.0f), XMFLOAT3(0.0f, s.height, 0.0f));
        else       EffectManager::Play(id, 0.0f, s.height, 0.0f);
        s.loopTimer = 0.0f;
    }
}

#endif
