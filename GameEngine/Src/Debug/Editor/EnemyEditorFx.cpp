#include "EnemyEditorInternal.h"

#ifdef _DEBUG

// 演出のプレビュー（effects.json の粒とコマを盤面の上に2Dで動かす）と、演出の1行

namespace EnemyEditorDetail
{
    // ---- 演出のプレビュー：effects.json の粒とコマを、盤面の上に2Dで動かす ----
    constexpr float FX_PX = CELL / 1.1f;       // ワールド1単位のピクセル数
    struct FxParticle { ImVec2 pos, vel; XMFLOAT4 c0, c1; float delay, life, lifeMax, size, gravity, drag; ID3D11ShaderResourceView* tex; };
    struct FxSheet { ImVec2 pos; const SheetDef* a; float t; ID3D11ShaderResourceView* tex; };
    std::vector<FxParticle> g_fxParticles;
    std::vector<FxSheet> g_fxSheets;

    void SpawnFx(const std::string& id, ImVec2 at, float delay)
    {
        const EffectDef* def = EffectDataBase::Get(id);
        if (!def) return;
        for (auto& part : def->parts)   // プレビューできるのは粒とコマ送りだけ（ほかの種類は出さない）
        {
            if (auto* b = dynamic_cast<const BurstDef*>(part.get()))
            {
                auto* tex = TextureManager::Get(b->texture.empty() ? "particle" : b->texture);
                for (int i = 0; i < b->count; i++)
                {
                    float ang = (rand() % 628) / 100.0f, sp = b->speed * (0.5f + (rand() % 50) / 100.0f);
                    float life = b->life * (0.7f + (rand() % 60) / 100.0f);
                    g_fxParticles.push_back({ at, ImVec2(cosf(ang) * sp * FX_PX, -(b->speed * 0.5f) * FX_PX),
                        b->colorStart, b->colorEnd, delay, life, life, b->scale * FX_PX, b->gravity * FX_PX, b->drag, tex });
                }
            }
            else if (auto* s = dynamic_cast<const SheetDef*>(part.get()))
                g_fxSheets.push_back({ ImVec2(at.x, at.y - s->yOffset * FX_PX), s, -(delay + s->delay), TextureManager::Get(s->texture) });
        }
        if (!def->then.empty()) SpawnFx(def->then, at, delay + def->thenDelay);
    }

    void UpdateAndDrawFx(ImDrawList* dl, float dt)
    {
        for (auto& p : g_fxParticles)
        {
            if (p.delay > 0) { p.delay -= dt; continue; }
            p.life -= dt;
            p.vel.y += p.gravity * dt;
            p.vel.x *= 1.0f - p.drag; p.vel.y *= 1.0f - p.drag;
            p.pos.x += p.vel.x * dt; p.pos.y += p.vel.y * dt;
            float t = 1.0f - p.life / p.lifeMax;
            auto mix = [t](float a, float b) { return a + (b - a) * t; };
            ImU32 col = ImColor(mix(p.c0.x, p.c1.x), mix(p.c0.y, p.c1.y), mix(p.c0.z, p.c1.z), mix(p.c0.w, p.c1.w));
            float h = p.size / 2.0f;
            dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)p.tex), ImVec2(p.pos.x - h, p.pos.y - h), ImVec2(p.pos.x + h, p.pos.y + h),
                ImVec2(0, 0), ImVec2(1, 1), col);
        }
        g_fxParticles.erase(std::remove_if(g_fxParticles.begin(), g_fxParticles.end(),
            [](const FxParticle& p) { return p.life <= 0; }), g_fxParticles.end());

        for (auto& s : g_fxSheets)
        {
            s.t += dt;
            if (s.t < 0) continue;
            int total = s.a->frames > 0 ? s.a->frames : s.a->cols * s.a->rows;
            int f = (int)(s.t * s.a->fps);
            if (f >= total) continue;
            int idx = s.a->startFrame + f, col = idx % s.a->cols, row = idx / s.a->cols;
            float h = s.a->scale * FX_PX / 2.0f;
            ImVec2 uv0((float)col / s.a->cols, (float)row / s.a->rows), uv1((col + 1.0f) / s.a->cols, (row + 1.0f) / s.a->rows);
            dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)s.tex), ImVec2(s.pos.x - h, s.pos.y - h), ImVec2(s.pos.x + h, s.pos.y + h), uv0, uv1,
                ImColor(s.a->color.x, s.a->color.y, s.a->color.z, s.a->color.w));
        }
        g_fxSheets.erase(std::remove_if(g_fxSheets.begin(), g_fxSheets.end(), [](const FxSheet& s) {
            int total = s.a->frames > 0 ? s.a->frames : s.a->cols * s.a->rows;
            return s.t * s.a->fps >= total; }), g_fxSheets.end());
    }

    // 演出の1行：選択欄＋再生ボタン＋説明（再生は右の盤面の上で動く）
    bool VfxRow(ojson& act, int actIndex, const char* key, const char* fallback, const char* note)
    {
        bool changed = ComboKey(key, act, key, EffectIds(), "", true, 140);
        std::string id = act.value(key, std::string(fallback));
        ImGui::SameLine();
        ImGui::PushID(key);
        ImGui::BeginDisabled(id.empty());
        if (ImGui::SmallButton(u8"再生")) { g_fxReqId = id; g_fxReqKey = key; g_fxReqAct = actIndex; }
        ImGui::EndDisabled();
        ImGui::PopID();
        ImGui::SameLine(); ImGui::TextDisabled("%s", note);
        return changed;
    }
}

#endif
