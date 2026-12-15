#include "Audio.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

#pragma warning(push, 0)   // 外部ライブラリの警告は出さない（中身は触らない）
#define MINIAUDIO_IMPLEMENTATION
#include "External/miniaudio/miniaudio.h"
#pragma warning(pop)

static const int SE_VOICES = 10;   // 同じSEを同時に何個まで重ねるか
struct SeVoicePool { std::vector<ma_sound*> voices; int next = 0; };
static std::unordered_map<std::string, SeVoicePool> g_seCache;
static std::unordered_map<std::string, float> g_seVol;
static std::unordered_map<std::string, float> g_bgmVolMap;   // 曲ごとの倍率

static ma_engine g_engine;
static ma_sound  g_bgm;
static bool g_inited = false, g_bgmActive = false;
static bool g_bgmFading = false;   // 消えていく途中・消えた（FadeOutBGM）
static std::string g_bgmPath;
static float g_bgmVol = 0.5f;
static float g_seMaster = 1.0f;

// 出口のリミッター：上限を超えそうな時だけ、全体の音量をすばやく下げて、波形がつぶれる（ちりちりする）のを防ぐ。
// 超えない時は何もしない（音はそのまま）。オーディオのスレッドから呼ばれるので、メモリの確保やロックはしない
static void LimitOutput(void* user, float* frames, ma_uint64 frameCount)
{
    static float s_gain = 1.0f;
    const float CEIL = 0.92f;                 // ここを超えさせない
    ma_engine* engine = (ma_engine*)user;
    const ma_uint32 ch = ma_engine_get_channels(engine);
    const float release = 1.0f / (0.25f * (float)ma_engine_get_sample_rate(engine));   // 0.25秒かけて元の音量へ戻す
    for (ma_uint64 i = 0; i < frameCount; i++, frames += ch)
    {
        float pk = 0.0f;
        for (ma_uint32 c = 0; c < ch; c++) pk = (std::max)(pk, fabsf(frames[c]));
        s_gain = (std::min)(1.0f, s_gain + release);
        if (pk * s_gain > CEIL) s_gain = CEIL / pk;
        for (ma_uint32 c = 0; c < ch; c++) frames[c] *= s_gain;
    }
}

bool Audio::Init()
{
    ma_engine_config cfg = ma_engine_config_init();
    cfg.sampleRate = 48000;                    // 音のファイルと同じ周波数（変換のざらつきを出さない）
    cfg.onProcess = LimitOutput;               // 出口のリミッター
    cfg.pProcessUserData = &g_engine;
    if (ma_engine_init(&cfg, &g_engine) != MA_SUCCESS) return false;
    g_inited = true; return true;
}

void Audio::Shutdown()
{
    if (!g_inited) return;
    for (auto& kv : g_seCache)
        for (auto* s : kv.second.voices) { ma_sound_uninit(s); delete s; }
    g_seCache.clear();
    if (g_bgmActive) ma_sound_uninit(&g_bgm);
    ma_engine_uninit(&g_engine);
    g_inited = false;
}

void Audio::PlaySE(const std::string& path, float volume)
{
    if (!g_inited) return;
    auto& pool = g_seCache[path];
    if (pool.voices.empty())
    {
        for (int i = 0; i < SE_VOICES; i++)
        {
            ma_sound* s = new ma_sound();
            if (ma_sound_init_from_file(&g_engine, path.c_str(), MA_SOUND_FLAG_DECODE, NULL, NULL, s) != MA_SUCCESS) { delete s; break; }
            pool.voices.push_back(s);
        }
        if (pool.voices.empty()) return;
    }
    const int n = (int)pool.voices.size();
    ma_sound* s = nullptr;
    for (int k = 0; k < n && !s; k++)   // 空いている声を探す
    {
        ma_sound* c = pool.voices[(pool.next + k) % n];
        if (!ma_sound_is_playing(c) || ma_sound_at_end(c)) { s = c; pool.next = (pool.next + k + 1) % n; }
    }
    if (!s) return;   // 全部鳴っている：途中の音を切って鳴らし直すと「ぷつっ」となるので、今回は鳴らさない

    float v = (g_seVol.count(path) ? g_seVol[path] : 1.0f) * g_seMaster * volume;
    ma_sound_set_volume(s, v);
    ma_sound_seek_to_pcm_frame(s, 0);
    ma_sound_start(s);
}

void Audio::PlayBGM(const std::string& path, float volume)
{
    if (!g_inited) return;
    if (g_bgmActive && g_bgmPath == path && !g_bgmFading) return;                        // 同じBGMなら継続
    if (g_bgmActive) { ma_sound_uninit(&g_bgm); g_bgmActive = false; }
    if (ma_sound_init_from_file(&g_engine, path.c_str(), MA_SOUND_FLAG_STREAM, NULL, NULL, &g_bgm) != MA_SUCCESS) return;
    float tv = g_bgmVolMap.count(path) ? g_bgmVolMap[path] : 1.0f;
    ma_sound_set_looping(&g_bgm, MA_TRUE);
    ma_sound_set_volume(&g_bgm, g_bgmVol * tv);
    ma_sound_start(&g_bgm);
    g_bgmActive = true; g_bgmPath = path; g_bgmFading = false;
}
void Audio::FadeOutBGM(float seconds)
{
    if (!g_bgmActive || g_bgmFading) return;
    ma_sound_set_fade_in_milliseconds(&g_bgm, -1.0f, 0.0f, (ma_uint64)(seconds * 1000.0f));   // -1＝今の大きさから
    g_bgmFading = true;
}
void Audio::StopBGM()
{
    if (g_bgmActive) { ma_sound_uninit(&g_bgm); g_bgmActive = false; g_bgmPath.clear(); }
}

void Audio::SetMasterVolume(float v) { if (g_inited) ma_engine_set_volume(&g_engine, v); }
void Audio::SetBgmVolume(float v)
{
    g_bgmVol = v;
    if (g_bgmActive)
    {
        float tv = g_bgmVolMap.count(g_bgmPath) ? g_bgmVolMap[g_bgmPath] : 1.0f;
        ma_sound_set_volume(&g_bgm, v * tv);
    }
}
void Audio::SetBgmTrackVolume(const std::string& path, float v) { g_bgmVolMap[path] = v; }
void Audio::SetSeVolume(const std::string& path, float v) { g_seVol[path] = v; }
void Audio::SetSeMasterVolume(float v) { g_seMaster = v; }