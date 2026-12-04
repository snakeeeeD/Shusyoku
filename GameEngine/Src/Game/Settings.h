#pragma once

enum class DisplayMode { Windowed, Borderless };
// 戦闘のカメラの傾き：眺める時は斜め、カードを選ぶと真上。使った後に斜めへ戻るまでの待ちが違う（Tilted＝ずっと斜め／Off＝傾けない・今までの真上のまま）
enum class CameraTilt { Instant, Short, Long, Tilted, Off };

struct SettingsData
{
    DisplayMode displayMode = DisplayMode::Borderless;
    float bgmVolume = 0.6f;    // 0..1
    float seVolume = 0.8f;     // 0..1
    bool  screenShake = true;
    CameraTilt cameraTilt = CameraTilt::Short;
    bool  aimCamera = true;    // 狙い中にカメラが自動で寄る（手札に隠れるマス・移動予定のマス）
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