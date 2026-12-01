#pragma once
#include <string>

class Audio {
public:
    static bool Init();
    static void Shutdown();
    static void PlaySE(const std::string& path, float volume = 1.0f);   // volume＝この1回だけの音量の倍率
    static void PlayBGM(const std::string& path, float volume = 0.5f);   // ループ・同じ曲なら継続
    static void StopBGM();
    static void FadeOutBGM(float seconds);   // だんだん小さくして消す。次の PlayBGM は、同じ曲でも最初から鳴る
    static void SetMasterVolume(float v);   // 全体
    static void SetBgmVolume(float v);      // BGMのみ（相対）
    static void SetBgmTrackVolume(const std::string& path, float v);
    static void SetSeVolume(const std::string& path, float v);
    static void SetSeMasterVolume(float v);   // SE全体（相対）
};