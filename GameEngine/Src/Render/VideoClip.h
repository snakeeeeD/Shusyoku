#pragma once
#include <string>
#include <vector>
#include <cstdint>
#pragma warning(push, 0)   // 外部ライブラリの警告は出さない（中身は触らない）
#include "External/pl_mpeg/pl_mpeg.h"   // 実装は SceneManager.cpp で1回だけ（PL_MPEG_IMPLEMENTATION）
#pragma warning(pop)
#include "Gpu.h"   // GPU の窓口
#include "DynamicTexture.h"   // 書き換えられる絵（TextureRef もここから）

// 短い動画（MPEG-1）をループ再生して、テクスチャとして描けるようにする（用語集の説明用）
class VideoClip
{
public:
    ~VideoClip() { Close(); }

    bool Open(const Gpu& gpu, const std::string& path)
    {
        Close();
        m_path = path;   // 開けなくても覚えておく（無いファイルを毎フレーム開き直さないため）
        m_plm = plm_create_with_filename(path.c_str());
        if (!m_plm) return false;
        plm_set_audio_enabled(m_plm, 0);
        plm_set_loop(m_plm, 1);
        m_w = plm_get_width(m_plm); m_h = plm_get_height(m_plm);
        m_rgba.assign((size_t)m_w * m_h * 4, 255);   // plm_frame_to_rgba は α を書かないので、不透明で埋めておく
        if (!m_tex.Create(gpu.device, m_w, m_h, DynamicTexture::Format::RGBA8))
        {
            Close(); m_path = path; return false;
        }
        plm_set_video_decode_callback(m_plm, &VideoClip::OnFrame, this);
        return true;
    }

    void Close()
    {
        if (m_plm) plm_destroy(m_plm);
        m_plm = nullptr; m_tex.Release(); m_path.clear(); m_hasFrame = false;
    }

    // dt 秒ぶん進めて、新しいコマが出たらテクスチャへ書き込む
    void Update(const Gpu& gpu, double dt)
    {
        if (!m_plm) return;
        if (dt > 0.1) dt = 0.1;
        m_dirty = false;
        plm_decode(m_plm, dt);
        if (!m_dirty) return;
        m_tex.Upload(gpu.context, m_rgba.data(), m_w * 4);
        m_hasFrame = true;
    }

    TextureRef SRV() const { return m_hasFrame ? m_tex.Texture() : nullptr; }
    const std::string& Path() const { return m_path; }

private:
    static void OnFrame(plm_t*, plm_frame_t* frame, void* user)
    {
        auto* self = static_cast<VideoClip*>(user);
        plm_frame_to_rgba(frame, self->m_rgba.data(), self->m_w * 4);
        self->m_dirty = true;
    }

    plm_t* m_plm = nullptr;
    int m_w = 0, m_h = 0;
    std::vector<uint8_t> m_rgba;
    DynamicTexture m_tex;   // 今のコマ（新しいコマが出るたびに書き換える）
    std::string m_path;
    bool m_dirty = false, m_hasFrame = false;
};
