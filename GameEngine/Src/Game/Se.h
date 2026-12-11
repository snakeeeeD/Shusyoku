#pragma once
#include <string>
#include <chrono>
#include <unordered_map>
#include "Audio.h"

// 効果音の窓口。
//  - エフェクトに付く音（爆発など）は effects.json の "se" に書く → EffectManager::Play が見た目と同時に鳴らす
//  - エフェクトの無い場面の音は、ここに名前を並べてコードから Se::Play(Se::Xxx)
// ファイルは Assets/Sound/se/ に置く
namespace Se
{
    inline std::string Path(const std::string& file) { return "Assets/Sound/se/" + file; }

    inline constexpr const char* PlayerHurt = "player_hurt.wav";   // 自分が攻撃を受けた（ブロックで全部防いだ時は shield）
    inline constexpr const char* Shield     = "shield.mp3";        // ブロック
    inline constexpr const char* TrapSet    = "trap_set.wav";      // 罠を置いた
    inline constexpr const char* Coin       = "coin.wav";          // ショップで購入
    inline constexpr const char* Upgrade    = "upgrade.wav";       // カード強化
    inline constexpr const char* Transform  = "transform.mp3";     // カード・レリックの変化（頭に0.16秒の無音。0.80秒で「ポン」＝はじける）
    inline constexpr const char* Engrave    = "faith_engrave.wav"; // 信仰を刻んだ
    inline constexpr const char* CoinGet    = "coin_get.wav";      // ゴールドを手に入れた
    inline constexpr const char* Heartbeat  = "heartbeat.wav";     // HPが低くなった瞬間の鼓動（ドクドク1組。0.1秒と0.3秒あたりに音がある）
    inline constexpr const char* FuseBeep   = "fuse_beep.wav";     // 罠の導火線が進んだ（点滅に合わせて数回だけ）
    inline constexpr const char* Buff       = "buff.mp3";          // バフが付いた・増えた（プレイヤーも敵も）
    inline constexpr const char* Debuff     = "debuff.wav";        // デバフが付いた・増えた
    inline constexpr const char* Poison     = "poison.wav";        // 毒が付いた・増えた（毒の泡の演出と同じ音）
    inline constexpr const char* TurnPlayer = "turn_player.mp3";   // プレイヤーのターン開始
    inline constexpr const char* TurnEnemy  = "turn_enemy.mp3";    // 敵のターン開始（プレイヤーより少し低い）
    inline constexpr const char* EnemyDie   = "enemy_die.mp3";     // 敵が倒れて焼け落ちる
    inline constexpr const char* CardBurn   = "card_burn.mp3";     // カードが廃棄された（使って廃棄も、手札から廃棄も）
    inline constexpr const char* CardFly    = "draw.mp3";          // カードがデッキへ飛ぶ・報酬が配られる（ドローと同じ音）
    inline constexpr const char* CardIn     = "card.mp3";          // カードがデッキに入った（カードを使う音を小さく）
    inline constexpr const char* Remove     = "sword_4.mp3";       // カードの削除（スパッと切れる。音の山は0.07秒）
    inline constexpr const char* TitleSword = "title_sword.wav";   // タイトルの題字を断ち切る剣（音の当たりは0.145秒）
    inline constexpr const char* BattleStart = "title_sword.wav";  // 戦闘開始で剣がぶつかる（仮：タイトルの剣の音）

    // 足音は層ごとに違う（シーンの開始時に SetFloor で層を入れる）
    inline int g_floorLayer = 1;
    inline void SetFloor(int layer) { g_floorLayer = layer < 1 ? 1 : (layer > 3 ? 3 : layer); }
    inline std::string StepFile(bool three = false)                // three=フィールドの3歩
    {
        return std::string(three ? "step3_" : "step_") + std::to_string(g_floorLayer) + ".wav";
    }

    // 同じ音が同じ瞬間に何重にも鳴る（爆発が24個同時など）と割れるので、
    // 同じファイルは minInterval 秒以内の重複を間引く
    inline void Play(const std::string& file, float minInterval = 0.06f, float volume = 1.0f)   // volume＝この1回だけの音量の倍率
    {
        if (file.empty()) return;
        using clock = std::chrono::steady_clock;
        static std::unordered_map<std::string, clock::time_point> s_last;
        auto now = clock::now();
        auto it = s_last.find(file);
        if (it != s_last.end() && std::chrono::duration<float>(now - it->second).count() < minInterval) return;
        s_last[file] = now;
        Audio::PlaySE(Path(file), volume);
    }
}
