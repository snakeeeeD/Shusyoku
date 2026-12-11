#pragma once

enum class DisplayMode { Windowed, Borderless };
// 戦闘のカメラの傾き：眺める時は斜め、カードを選ぶと真上。使った後に斜めへ戻るまでの待ちが違う（Tilted＝ずっと斜め／Off＝傾けない・今までの真上のまま）
enum class CameraTilt { Instant, Short, Long, Tilted, Off };
// フレームレートの上限（並び＝設定ボタンの切り替え順）。既定の60は、内蔵GPUでもコマの間隔がそろう
enum class FrameLimit { Fps60, Fps120, Unlimited };
inline int FrameLimitFps(FrameLimit f) { return f == FrameLimit::Fps60 ? 60 : f == FrameLimit::Fps120 ? 120 : 0; }   // 0＝上限なし
// 光の演出（戦闘の画面の仕上げ）：強＝見本どおり／弱＝にじみ・光る物・空気の演出をうすく（何倍かは post_look.json の "weak"）／オフ＝仕上げをしない（一番軽い）
enum class LightFx { Strong, Weak, Off };

struct SettingsData
{
    DisplayMode displayMode = DisplayMode::Borderless;
    float bgmVolume = 0.6f;    // 0..1
    float seVolume = 0.8f;     // 0..1
    bool  screenShake = true;
    CameraTilt cameraTilt = CameraTilt::Short;
    bool  aimCamera = true;    // 狙い中にカメラが自動で寄る（手札に隠れるマス・移動予定のマス）
    FrameLimit frameLimit = FrameLimit::Fps60;   // 1秒に描く回数の上限
    LightFx lightFx = LightFx::Strong;           // 光の演出
};

class Settings
{
public:
    static void Load();
    static void Save();
    static SettingsData& Get() { return s_data; }

private:
    static SettingsData s_data;
    static const char* PATH;
};

// 実行時に表示モード切替（ウィンドウ適用＋保存）。定義は main.cpp
void SetDisplayMode(DisplayMode mode);