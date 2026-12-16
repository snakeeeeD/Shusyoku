#include "Settings.h"
#include "SaveStore.h"   // 書く場所（ブラウザでは IndexedDB）
#include <fstream>
#include <nlohmann/json.hpp>
using json = nlohmann::json;

// カメラの傾きの保存名（CameraTilt の並び）
static const char* TILT_NAMES[] = { "instant", "short", "long", "tilted", "off" };
// フレームレートの上限の保存名（FrameLimit の並び）
static const char* FPS_NAMES[] = { "60", "120", "unlimited" };
// 光の演出の保存名（LightFx の並び）
static const char* LIGHT_NAMES[] = { "strong", "weak", "off" };

SettingsData Settings::s_data;

void Settings::Load()
{
    std::ifstream file(SaveStore::Path("settings.json"));
    if (!file) { Save(); return; }        // 無ければ既定で作成
    try {
        json j; file >> j;
        std::string m = j.value("displayMode", "borderless");
        s_data.displayMode = (m == "borderless") ? DisplayMode::Borderless : DisplayMode::Windowed;
        s_data.bgmVolume = j.value("bgmVolume", 0.6f);
        s_data.seVolume = j.value("seVolume", 0.8f);
        s_data.screenShake = j.value("screenShake", true);
        s_data.aimCamera = j.value("aimCamera", false);
        std::string tilt = j.value("cameraTilt", "short");
        for (int i = 0; i < 5; i++) if (tilt == TILT_NAMES[i]) s_data.cameraTilt = (CameraTilt)i;
        std::string fps = j.value("frameLimit", "60");
        for (int i = 0; i < 3; i++) if (fps == FPS_NAMES[i]) s_data.frameLimit = (FrameLimit)i;
        std::string light = j.value("lightFx", "strong");
        for (int i = 0; i < 3; i++) if (light == LIGHT_NAMES[i]) s_data.lightFx = (LightFx)i;
    }
    catch (...) { /* 壊れてたら既定のまま */ }
}

void Settings::Save()
{
    json j;
    j["displayMode"] = (s_data.displayMode == DisplayMode::Borderless) ? "borderless" : "windowed";
    j["bgmVolume"] = s_data.bgmVolume;
    j["seVolume"] = s_data.seVolume;
    j["screenShake"] = s_data.screenShake;
    j["aimCamera"] = s_data.aimCamera;
    j["cameraTilt"] = TILT_NAMES[(int)s_data.cameraTilt];
    j["frameLimit"] = FPS_NAMES[(int)s_data.frameLimit];
    j["lightFx"] = LIGHT_NAMES[(int)s_data.lightFx];
    {
        std::ofstream file(SaveStore::Path("settings.json"));
        if (file) file << j.dump(2);
    }   // 閉じてから写す
    SaveStore::Flush();
}