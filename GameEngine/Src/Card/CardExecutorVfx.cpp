#include "CardExecutor.h"
#include "BackdropDim.h"   // 背景だけを暗くする（ビッグバン・月光）
#include "Random.h"
#include "CardEffect.h"
#include "CardDamage.h"
#include "EffectManager.h"
#include "BattleHighlighter.h"
#include "TerrainDataBase.h"
#include "RelicManager.h"
#include "CardDataBase.h"
#include "RangeShape.h"
#include "ScreenShake.h"
#include "HitStop.h"
#include "Se.h"
#include "Faith.h"
#include <algorithm>
#include <queue>
#include <map>

// カードの演出

// 爆風の着弾の演出：vfx を真ん中に、areaVfx を当たるマスごとに（詠唱の発動が使う）
void CardExecutor::PlayBlastVfx(const CardData& d, int cc, int cr, GridMap* gridMap, float delay)
{
    XMFLOAT4 vcol(d.vfxColor[0], d.vfxColor[1], d.vfxColor[2], d.vfxColor[3]);
    auto wx = [&](int c) { return (c - gridMap->GetCols() / 2.0f) * 1.1f; };
    auto wz = [&](int r) { return (r - gridMap->GetRows() / 2.0f) * 1.1f; };
    for (const std::string& fx : d.vfx)
        if (!fx.empty()) EffectManager::Play(fx, wx(cc), 0.5f, wz(cr), 0.0f, delay, vcol);
    if (d.areaVfx.empty()) return;
    for (int r = 0; r < gridMap->GetRows(); r++)
        for (int c = 0; c < gridMap->GetCols(); c++)
            if (InBlast(d, cc, cr, c, r))
                for (const std::string& fx : d.areaVfx)
                    if (!fx.empty()) EffectManager::Play(fx, wx(c), 0.5f, wz(r), 0.0f, delay, vcol);
}

// カードの演出（回転切り・扇・全体の爆発・隕石・単発は敵寄りに当たる数だけ）
void CardExecutor::Play::PlayCardVfx()
{
    XMFLOAT4 vcol(data.vfxColor[0], data.vfxColor[1], data.vfxColor[2], data.vfxColor[3]);
    if (IsChant(data))   // 詠唱：置いた時は chantVfx だけ（落ちてくる・着弾の演出は発動の時に BattleScene が出す）
    {
        if (!data.chantVfx.empty())
            EffectManager::Play(data.chantVfx, (targetCol - gridMap->GetCols() / 2.0f) * 1.1f, 0.5f,
                (targetRow - gridMap->GetRows() / 2.0f) * 1.1f, 0.0f, 0.0f, vcol);
        return;
    }
    // 当たる前の演出（隕石が落ちてくる）：ドラゴンの windupVfx と同じく、自分から狙ったマスへ。vfx は windup 秒あとに出す
    if (!data.windupVfx.empty())
    {
        float tx = (targetCol - gridMap->GetCols() / 2.0f) * 1.1f;
        float tz = (targetRow - gridMap->GetRows() / 2.0f) * 1.1f;
        EffectManager::PlayFrom(data.windupVfx, XMFLOAT3(player->worldX, player->worldY + player->height * 0.5f, player->worldZ),
            XMFLOAT3(tx, 0.5f, tz));
    }
    const float wait = data.windup;
    for (const std::string& fx : data.vfx)
    {
        if (fx.empty()) continue;

        if (fx == "slash_spin")   // 回転切り：地面の斬撃の弧が周りを1周（敵のなぎ払いと同じ）＋周りに斬撃を6つ、少しずつずらして
        {
            float px = (playerCol - gridMap->GetCols() / 2.0f) * 1.1f;
            float pz = (playerRow - gridMap->GetRows() / 2.0f) * 1.1f;
            EffectManager::PlayAround("sweep", px, 0.5f, pz, data.range + 0.5f, Random::Unit() * 6.2831853f, 0.0f, vcol);
            const int N = 6;
            for (int i = 0; i < N; i++)
            {
                float ang = 6.2831853f * i / N;
                EffectManager::Play("slash", px + cosf(ang) * 0.7f, 0.6f, pz + sinf(ang) * 0.7f, ang, i * 0.05f, vcol);
            }
        }
        else if (fx == "slash_fan")
        {
            int adx = 0, ady = 0;
            if (data.rangeType == RangeType::Cone)
                RangeShape::CardinalAim(playerCol, playerRow, targetCol, targetRow, adx, ady);
            float rot = atan2f(-(float)(targetRow - playerRow), (float)(targetCol - playerCol));
            for (int r = 0; r < gridMap->GetRows(); r++)
                for (int c = 0; c < gridMap->GetCols(); c++)
                {
                    if (c == playerCol && r == playerRow) continue;
                    if (!InCardRange(data, playerCol, playerRow, c, r, data.range, adx, ady)) continue;
                    float wx = (c - gridMap->GetCols() / 2.0f) * 1.1f;
                    float wz = (r - gridMap->GetRows() / 2.0f) * 1.1f;
                    EffectManager::Play("slash", wx, 0.6f, wz, rot, Random::Unit() * 0.30f, vcol);
                }
        }
        else if (fx == "explosion_all")
        {
            float halfX = gridMap->GetCols() * 1.1f * 0.5f;
            float halfZ = gridMap->GetRows() * 1.1f * 0.5f;
            const int N = 24;                       // 爆発の数
            for (int i = 0; i < N; i++)
            {
                float x = (Random::Unit() - 0.5f) * 2.0f * halfX;
                float z = (Random::Unit() - 0.5f) * 2.0f * halfZ;
                float delay = Random::Unit() * 0.8f;
                EffectManager::Play("explosion", x, 0.5f, z, 0.0f, delay, vcol);
            }
        }
        else if (fx == "meteor_rain")
        {
            float halfX = gridMap->GetCols() * 1.1f * 0.5f;
            float halfZ = gridMap->GetRows() * 1.1f * 0.5f;
            const int N = 24;                       // 降らせる隕石の数
            for (int i = 0; i < N; i++)
            {
                float x = (Random::Unit() - 0.5f) * 2.0f * halfX;
                float z = (Random::Unit() - 0.5f) * 2.0f * halfZ;
                float delay = Random::Unit() * 0.9f;   // バラけて降る
                EffectManager::Play("meteor_strike", x, 0.5f, z, 0.0f, delay, vcol);
            }
        }
        else if (fx == "big_bang")   // ビッグバン：自分に集まって、はじけて、輪が通った敵から爆発
        {
            const float px = player->worldX, pz = player->worldZ;
            BackdropDim::Start(XMFLOAT3(0.35f, 0.3f, 0.3f), 0.0f, 0.4f, 0.4f, 0.6f);
            EffectManager::Play("bigbang_gather", px, player->worldY + player->height * 0.6f, pz, 0.0f, 0.0f, vcol);
            EffectManager::Play("bigbang_blast", px, 0.5f, pz, 0.0f, 0.75f, vcol);
            EffectManager::Play("bigbang_embers", px, 2.0f, pz, 0.0f, 0.9f, vcol);
            for (auto e : enemies)
                if (e && e->GetHp() > 0)
                {
                    float dist = sqrtf((e->worldX - px) * (e->worldX - px) + (e->worldZ - pz) * (e->worldZ - pz));
                    EffectManager::Play("explosion", e->worldX, 0.5f, e->worldZ, 0.0f, 0.8f + dist * 0.02f, vcol);   // 輪が届いた順
                }
        }
        else if (fx == "moonlight")   // 月光：3色が集まって、夜になり、月が上り、全ての敵に同時に光の柱
        {
            BackdropDim::Start(XMFLOAT3(0.3f, 0.38f, 0.75f), 0.55f, 0.45f, 0.6f, 0.6f);
            EffectManager::Play("moon_gather", player->worldX, player->worldY + player->height * 0.6f, player->worldZ, 0.0f, 0.0f, vcol);
            EffectManager::Play("moon_rise", 0.0f, 0.0f, 0.0f, 0.0f, 0.55f, vcol);   // 画面に貼る絵なので、場所は使わない
            for (auto e : enemies)
                if (e && e->GetHp() > 0)
                    EffectManager::Play("moon_pillar", e->worldX, 0.5f, e->worldZ, 0.0f, 1.0f, vcol);   // 全員に同時
        }
        else if (fx == "lightning_all")   // 雷神：範囲の生きている敵全員に落雷（少しずつずらして）
        {
            for (auto e : enemies)
                if (e && e->GetHp() > 0 && InCardRange(data, playerCol, playerRow, e->gridCol, e->gridRow, data.range))
                    EffectManager::Play("lightning_strike", e->worldX, 0.5f, e->worldZ, 0.0f, wait + Random::Unit() * 0.25f, vcol);
        }
        else   // 単発（敵寄り＋多段＋位置ランダム）
        {
            float vx = (targetCol - gridMap->GetCols() / 2.0f) * 1.1f;
            float vz = (targetRow - gridMap->GetRows() / 2.0f) * 1.1f;
            float px = (playerCol - gridMap->GetCols() / 2.0f) * 1.1f;
            float pz = (playerRow - gridMap->GetRows() / 2.0f) * 1.1f;
            float dx = px - vx, dz = pz - vz;
            float len = sqrtf(dx * dx + dz * dz);
            if (len > 1e-4f) { dx /= len; dz /= len; }
            float d = HasBlast(data) ? 0.0f : 0.20f;   // 爆風は狙ったマスの真ん中に（隕石・業火）
            vx += dx * d; vz += dz * d;
            float rot = atan2f(-(float)(targetRow - playerRow), (float)(targetCol - playerCol));

            int hits = EffectiveHits(data, player); if (hits < 1) hits = 1;
            for (int i = 0; i < hits; i++)
            {
                float jitter = HasBlast(data) ? 0.0f : 0.5f;
                float ox = (Random::Unit() - 0.5f) * jitter;
                float oz = (Random::Unit() - 0.5f) * jitter;
                EffectManager::Play(fx, vx + ox, 0.5f, vz + oz, rot, wait + i * 0.08f, vcol);
            }
        }
    }
}
