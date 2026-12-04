#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <DirectXMath.h>
#include "EffectPart.h"

using namespace DirectX;

// エフェクト用シェーダーの材質（effects.json の "materials"）。粒の見た目を決める
struct FxMaterial
{
    std::string shape, noise, ramp;   // 形・ノイズ・色の帯の画像（textures.json のキー）
    float erodeStart = 0.5f, erodeEnd = 1.0f, glow = 1.0f, noiseScale = 1.0f;
    XMFLOAT2 scroll = { 0, 0 };
    bool additive = false;            // 加算合成で光らせるか
    float appear = 0.0f;              // 出てくるのにかかる寿命の割合（0＝最初から全部。形の画像の G の順に出る）
};

// effects.json の演出1つ（"id" ごと）
struct EffectDef
{
    std::string id;
    std::vector<std::unique_ptr<EffectPartDef>> parts;   // 部品（粒・コマ送り…）。どの種類かはクラスで分かれる（EffectKinds）
    std::string then;                 // 着弾後などに続けて鳴らすエフェクトid
    float thenDelay = 0.0f;           // その遅延(秒)
    float shake = 0.0f;               // 再生時の画面振動の強さ(0~1)
    std::string se;                   // 再生時に鳴らすSE（Assets/Sound/se/ のファイル名）
    std::vector<std::string> seList;  // 複数書いた時（"se": [..]）。出すたびにどれか1つをランダムで鳴らす
    mutable int lastSe = -1;          // 直前に選んだもの（続けて同じ音にしない）
    const std::string& PickSe() const;
    float seVol = 1.0f;               // そのSEの音量
    bool randomSide = false;          // 出すたびに、左右を逆にするかをランダムで決める（全部の部品が同じ側にそろう）
    float glow = 1.0f;                // 光る物の倍率をどれだけ掛けるか（1=層の倍率そのまま、0=光らせない。大きい炎は下げて白く飛ばさない）
    float light[6] = {};              // 出た瞬間の光：r,g,b,届く距離,強さ,秒（秒が 0 なら光らない）
};

class EffectDataBase
{
public:
    static void Load(const std::string& path);
    // effects.json の中身（文字列）から読む。書いてある id だけ入れ替わる（書いていない id はそのまま）
    // ※出ている演出は読んだデータを指しているので、読み直す前に EffectManager::Clear() すること（エフェクト調整エディタ用）
    static void LoadText(const std::string& text);
    static const EffectDef* Get(const std::string& id);
    static const FxMaterial* GetMaterial(const std::string& id);
private:
    static std::unordered_map<std::string, EffectDef> s_effects;
    static std::unordered_map<std::string, FxMaterial> s_materials;
};