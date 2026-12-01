#include "TitleStage.h"
#include "Renderer3D.h"
#include "BattleCamera.h"
#include "EffectManager.h"
#include "ScreenShake.h"
#include "HitStop.h"
#include "TextureManager.h"
#include "TerrainDataBase.h"
#include "RangeShape.h"
#include "CardData.h"
#include "Player.h"
#include "Enemy.h"
#include "Se.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <queue>

namespace
{
    const int   COLS = 11, ROWS = 7;
    const float CELL = 1.1f;                      // 1マスの大きさ（戦闘と同じ）
    const float ZOOM = 0.66f;                     // 戦闘（0.8）より少し寄る
    const float LOOK_Z = -0.45f;                  // 注視点
    const int   ROW_MIN = 2, ROW_MAX = 4;         // 主人公と敵が居てよい行（題名と手札に隠れない所）
    const int   COL_MIN = 2, COL_MAX = COLS - 3;  // 画面端はカードが降るので空ける
    const int   FOES = 3;
    float Rnd(float a, float b) { return a + (b - a) * (float)rand() / (float)RAND_MAX; }
}

TitleStage::TitleStage() {}
TitleStage::~TitleStage() { EffectManager::Clear(); HitStop::Clear(); ScreenShake::Clear(); }   // 次のシーンへ持ち越さない

float TitleStage::CellX(int col) { return (col - (COLS - 1) / 2.0f) * CELL; }
float TitleStage::CellZ(int row) { return (row - (ROWS - 1) / 2.0f) * CELL; }
bool  TitleStage::InBoard(int c, int r) { return c >= COL_MIN && c <= COL_MAX && r >= ROW_MIN && r <= ROW_MAX; }

bool TitleStage::Init(ID3D11Device* device, ID3D11DeviceContext* context, int screenW, int screenH)
{
    m_w = screenW; m_h = screenH;
    m_r = std::make_unique<Renderer3D>();
    if (!m_r->Init(device, context, screenW, screenH)) return false;
    m_r->InitShadowMap();
    m_theme = BattleStage::LayerTheme(1);
    m_stage.SetDecos({
        { 6.6f, -3.1f, 1.1f, 2 }, { 4.6f, -4.5f, 1.0f, 0 }, { -6.9f, -3.2f, 1.15f, 0 }, { -4.8f, -4.6f, 1.0f, 0 },
        { 7.3f,  0.2f, 1.0f, 1 }, { -7.4f, 0.6f, 1.0f, 1 }, { 7.4f, -5.4f, 1.2f, 0 }, { -7.2f, 2.6f, 0.8f, 2 } });
    m_hero = std::make_unique<Player>();
    m_hero->PlaceAt(CellX(m_col), CellZ(m_row));
    AddFoe(3, 2, 0.0f); AddFoe(8, 3, 0.0f); AddFoe(6, 4, 0.0f);
    return true;
}

TitleStage::Foe* TitleStage::FoeAt(int c, int r)
{
    for (auto& f : m_foes) if (!f.e->IsDying() && f.col == c && f.row == r) return &f;
    return nullptr;
}
bool TitleStage::Free(int c, int r) { return InBoard(c, r) && !(c == m_col && r == m_row) && !FoeAt(c, r); }

void TitleStage::AddFoe(int col, int row, float height)
{
    static const char* IDS[] = { "slime", "slime", "goblin", "emberwalker" };
    Foe f{ std::make_unique<Enemy>(), col, row, Rnd(1.2f, 3.0f), height, 0.0f };
    f.e->Init(IDS[rand() % 4]);
    f.e->worldX = CellX(col); f.e->worldZ = CellZ(row); f.e->worldY = 0.05f + height;
    f.e->FaceToward(m_hero->worldX);
    m_foes.push_back(std::move(f));
}

void TitleStage::HopFoe(Foe& f)
{
    int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    for (int i = 3; i > 0; i--) std::swap(dirs[i], dirs[rand() % (i + 1)]);
    for (auto& t : m_traps)   // 罠がとなりにあれば、そっちへ寄る（見せ場）
        for (int i = 1; i < 4; i++) if (f.col + dirs[i][0] == t.col && f.row + dirs[i][1] == t.row) std::swap(dirs[0], dirs[i]);
    for (auto& d : dirs)
        if (Free(f.col + d[0], f.row + d[1]))
        {
            f.col += d[0]; f.row += d[1];
            f.e->StartMove(CellX(f.col), CellZ(f.row), 0.4f, false, false);   // 足音は鳴らさない（ずっと鳴り続けるため）
            return;
        }
}

bool TitleStage::Doomed(const Foe& f) const
{
    return std::any_of(m_dying.begin(), m_dying.end(), [&](const Dying& d) { return d.e == f.e.get(); });
}

void TitleStage::Kill(Foe& f, float delay)
{
    if (f.e->IsDying() || Doomed(f)) return;   // もう倒れる敵には重ねない（消えた敵を指したままにしない）
    EffectManager::Play("hit", f.e->worldX, 0.5f, f.e->worldZ, 0.0f, delay);
    if (f.e->GetId() == "slime") EffectManager::Play("slime_splat", f.e->worldX, 0.05f, f.e->worldZ, 0.0f, delay);
    m_dying.push_back({ f.e.get(), delay });
}

void TitleStage::UpdateFoes(float dt)
{
    for (auto& d : m_dying) { d.delay -= dt; if (d.delay <= 0.0f) { d.e->StartDeath(); ScreenShake::Add(0.3f); d.e = nullptr; } }
    m_dying.erase(std::remove_if(m_dying.begin(), m_dying.end(), [](const Dying& d) { return !d.e; }), m_dying.end());

    for (auto& f : m_foes)
    {
        f.e->UpdateMove(dt); f.e->UpdateDeath(dt);
        if (f.fall > 0.0f)   // 上から落ちてくる
        {
            f.vel += 16.0f * dt; f.fall = (std::max)(0.0f, f.fall - f.vel * dt);
            f.e->worldY = 0.05f + f.fall;
            if (f.fall <= 0.0f) { EffectManager::Play("tile_land", f.e->worldX, 0.05f, f.e->worldZ); ScreenShake::Add(0.12f); }
            continue;
        }
        if (f.e->IsDying()) continue;
        f.e->FaceToward(m_hero->worldX);
        f.wait -= dt;
        if (f.wait <= 0.0f && !f.e->IsMoving() && !Doomed(f) && !m_card && !m_leaving) { f.wait = Rnd(1.4f, 3.2f); HopFoe(f); }
    }
    m_foes.erase(std::remove_if(m_foes.begin(), m_foes.end(), [](const Foe& f) { return f.e->IsDeathFinished(); }), m_foes.end());

    if ((int)m_foes.size() < FOES && !m_leaving)   // 倒れた分は、少しして上から降ってくる
    {
        m_spawn -= dt;
        if (m_spawn <= 0.0f)
        {
            m_spawn = Rnd(0.9f, 1.8f);
            for (int k = 0; k < 20; k++)
            {
                int c = COL_MIN + rand() % (COL_MAX - COL_MIN + 1), r = ROW_MIN + rand() % (ROW_MAX - ROW_MIN + 1);
                if (!Free(c, r) || abs(c - m_col) + abs(r - m_row) < 2) continue;
                AddFoe(c, r, 5.0f); break;
            }
        }
    }
}

void TitleStage::UpdateTraps(float dt)
{
    for (auto& t : m_traps) t.t += dt;
    for (size_t i = 0; i < m_traps.size();)
    {
        Trap t = m_traps[i];
        Foe* f = FoeAt(t.col, t.row);
        if (!f || f->e->IsMoving() || f->fall > 0.0f || t.t < 0.4f) { i++; continue; }
        EffectManager::Play(t.def->vfx.empty() ? "explosion" : t.def->vfx, CellX(t.col), 0.4f, CellZ(t.row));
        ScreenShake::Add(0.5f);
        if (t.def->vfx.empty() || t.def->vfx == "explosion")
        { for (auto& o : m_foes) if (!o.e->IsDying() && abs(o.col - t.col) <= 1 && abs(o.row - t.row) <= 1) Kill(o, 0.02f); }
        else { f->wait = 4.0f; Kill(*f, 0.7f); }
        m_traps.erase(m_traps.begin() + i);
    }
}

bool TitleStage::InRange(const CardData& d, Cell from, Cell to, Cell aim) const
{
    int adx = 0, ady = 0;
    if (d.rangeType == RangeType::Cone) { RangeShape::CardinalAim(from.first, from.second, aim.first, aim.second, adx, ady); }
    return RangeShape::Contains(from.first, from.second, to.first, to.second, d.rangeType, (std::max)(1, d.range), 0, adx, ady);
}

// 攻撃：target に届くマスまでの最短の道（target が nullptr なら、maxSteps 以内で一番遠いマスへ）
std::vector<TitleStage::Cell> TitleStage::Path(Cell from, const CardData& d, Foe* target, int maxSteps)
{
    std::map<Cell, Cell> prev; std::map<Cell, int> dist; std::queue<Cell> q;
    q.push(from); dist[from] = 0; Cell best = from; float bestScore = -1.0f;
    while (!q.empty())
    {
        Cell c = q.front(); q.pop();
        if (target) { if (InRange(d, c, { target->col, target->row }, { target->col, target->row })) { best = c; break; } }
        else { float s = dist[c] + Rnd(0.0f, 0.9f); if (s > bestScore) { bestScore = s; best = c; } if (dist[c] >= maxSteps) continue; }
        const int D[4][2] = { { 1,0 },{ -1,0 },{ 0,1 },{ 0,-1 } };
        for (auto& k : D) { Cell n{ c.first + k[0], c.second + k[1] }; if (!Free(n.first, n.second) || dist.count(n)) continue; dist[n] = dist[c] + 1; prev[n] = c; q.push(n); }
    }
    std::vector<Cell> path;
    for (Cell c = best; c != from; c = prev[c]) path.insert(path.begin(), c);
    return path;
}

void TitleStage::Walk(const std::vector<Cell>& path)
{
    if (path.empty()) return;
    std::vector<std::pair<float, float>> pts;
    for (auto& c : path) pts.push_back({ CellX(c.first), CellZ(c.second) });
    m_col = path.back().first; m_row = path.back().second;
    m_hero->StartWalk(pts, 0.12f);
}

// カードを使い始める：歩く所・光らせるマスを決める
void TitleStage::BeginCard()
{
    const CardData& d = *m_card;
    m_struck = false; m_busy = 0.12f;
    if (d.type == CardType::Attack)
    {
        Foe* t = nullptr; int bd = 999;
        for (auto& f : m_foes) { int k = abs(f.col - m_col) + abs(f.row - m_row); if (!f.e->IsDying() && f.fall <= 0.0f && k < bd) { bd = k; t = &f; } }
        if (t) { m_aim = { t->col, t->row }; auto p = Path({ m_col, m_row }, d, t, 99); for (auto& c : p) Light(c.first, c.second, XMFLOAT4(0.35f, 0.85f, 0.45f, 0.95f)); Walk(p); }
        else m_aim = { m_col + 1, m_row };
        for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++)
            if (InRange(d, { m_col, m_row }, { c, r }, m_aim)) Light(c, r, XMFLOAT4(1.0f, 0.45f, 0.35f, 0.95f));
    }
    else if (d.type == CardType::Move)
    {
        auto p = Path({ m_col, m_row }, d, nullptr, (std::max)(1, d.range));
        for (auto& c : p) Light(c.first, c.second, XMFLOAT4(0.35f, 0.85f, 0.45f, 0.95f));
        Walk(p);
    }
}

// 歩き終わった所で、カードの効果
void TitleStage::Strike()
{
    const CardData& d = *m_card;
    const float hx = CellX(m_col), hz = CellZ(m_row), ax = CellX(m_aim.first), az = CellZ(m_aim.second);
    XMFLOAT4 tint(d.vfxColor[0], d.vfxColor[1], d.vfxColor[2], d.vfxColor[3]);
    m_busy = 0.45f;
    if (d.type == CardType::Attack)
    {
        m_hero->FaceToward(m_aim.first - m_col, m_aim.second - m_row);
        m_hero->StartAttack();
        const bool all = d.rangeType == RangeType::Area || d.rangeType == RangeType::Cone || d.pierce;
        std::vector<std::string> fxs = d.vfx; if (fxs.empty()) fxs.push_back("slash");
        const float rot = atan2f(-(float)(m_aim.second - m_row), (float)(m_aim.first - m_col));   // 敵の方向へ向ける（本編と同じ）
        bool rain = false;
        for (auto& fx : fxs)
        {
            if (fx.empty()) continue;
            if (fx == "slash_spin")
            {
                EffectManager::PlayAround("sweep", hx, 0.5f, hz, d.range + 0.5f, Rnd(0, 6.28f), 0.0f, tint);
                for (int i = 0; i < 6; i++) { float a = 6.2832f * i / 6; EffectManager::Play("slash", hx + cosf(a) * 0.7f, 0.6f, hz + sinf(a) * 0.7f, a, i * 0.05f, tint); }
            }
            else if (fx == "slash_fan") { for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (InRange(d, { m_col, m_row }, { c, r }, m_aim)) EffectManager::Play("slash", CellX(c), 0.6f, CellZ(r), rot, Rnd(0, 0.25f), tint); }
            else if (fx == "meteor_rain") { rain = true; for (int i = 0; i < 18; i++) EffectManager::Play("meteor_strike", Rnd(-4.5f, 4.5f), 0.5f, Rnd(-2.2f, 1.6f), 0, Rnd(0, 0.9f), tint); m_busy = 1.3f; }
            else for (int i = 0; i < (std::max)(1, d.hits); i++) EffectManager::Play(fx, ax + (hx - ax) * 0.18f + (i ? Rnd(-0.2f, 0.2f) : 0), 0.5f, az + (hz - az) * 0.18f, rot, i * 0.09f, tint);   // 少し主人公寄り
        }
        for (auto& f : m_foes)
        {
            if (f.e->IsDying()) continue;
            bool hit = rain || (f.col == m_aim.first && f.row == m_aim.second) || (all && InRange(d, { m_col, m_row }, { f.col, f.row }, m_aim));
            if (hit) Kill(f, rain ? Rnd(0.5f, 1.0f) : 0.03f + 0.09f * ((std::max)(1, d.hits) - 1));
        }
        m_busy += 0.09f * (d.hits - 1);
    }
    else if (d.mainEffect.type == CardEffectType::PlaceTrap)
    {
        m_hero->StartSkill();
        const TerrainDef* def = TerrainDataBase::Get(d.mainEffect.trapType);
        std::vector<Cell> c;
        for (auto& f : m_foes) for (auto& k : { Cell{ 1,0 }, Cell{ -1,0 }, Cell{ 0,1 }, Cell{ 0,-1 } })
            if (Free(f.col + k.first, f.row + k.second) && std::none_of(m_traps.begin(), m_traps.end(), [&](const Trap& t) { return t.col == f.col + k.first && t.row == f.row + k.second; })) c.push_back({ f.col + k.first, f.row + k.second });
        if (def && !c.empty()) { Cell p = c[rand() % c.size()]; m_traps.push_back({ p.first, p.second, def, 0.0f }); Light(p.first, p.second, XMFLOAT4(0.4f, 0.65f, 1.0f, 0.95f)); Se::Play(Se::TrapSet); if ((int)m_traps.size() > 4) m_traps.erase(m_traps.begin()); }
    }
    else if (d.type != CardType::Move)
    {
        m_hero->StartSkill();
        if (d.type == CardType::Power) { EffectManager::Play("buff_up", hx, 0.5f, hz); EffectManager::Play("aura_buff_up", hx, 0.05f, hz); Se::Play(Se::Buff); }
        else { EffectManager::Play("block_gain", hx, 0.5f, hz); Se::Play(Se::Shield); }
        Light(m_col, m_row, XMFLOAT4(0.4f, 0.65f, 1.0f, 0.95f));
    }
    else if (d.mainEffect.type == CardEffectType::Block) { EffectManager::Play("block_gain", hx, 0.5f, hz); Se::Play(Se::Shield); }
}

void TitleStage::UpdateCard(float dt)
{
    if (m_leaving || m_hero->IsMoving()) return;
    m_busy -= dt;
    if (m_busy > 0.0f) return;
    if (m_card && !m_struck) { m_struck = true; Strike(); return; }
    m_card = nullptr;
    if (m_queue.empty()) return;
    m_card = m_queue.front(); m_queue.pop_front();
    BeginCard();
}

void TitleStage::Leave() { m_leaving = true; m_queue.clear(); m_card = nullptr; }
void TitleStage::HeroReady(int dx, int dz) { m_hero->FaceToward(dx, dz); m_hero->SetReady(true); }
void TitleStage::HeroStrike(int dx, int dz) { m_hero->FaceToward(dx, dz); m_hero->StartAttack(); }

void TitleStage::HeroWalkOff()
{
    // 敵をよけて、盤面の一番近い端の列まで（幅優先）
    std::map<Cell, Cell> prev; std::queue<Cell> q; const Cell from{ m_col, m_row }; Cell end = from;
    q.push(from); prev[from] = from;
    while (!q.empty())
    {
        Cell c = q.front(); q.pop();
        if (c.first == COL_MIN || c.first == COL_MAX) { end = c; break; }
        const int D[4][2] = { { 1,0 },{ -1,0 },{ 0,1 },{ 0,-1 } };
        for (auto& k : D) { Cell n{ c.first + k[0], c.second + k[1] }; if (!Free(n.first, n.second) || prev.count(n)) continue; prev[n] = c; q.push(n); }
    }
    std::vector<Cell> path;
    for (Cell c = end; c != from; c = prev[c]) path.insert(path.begin(), c);
    const int dir = (end.first <= COLS / 2) ? -1 : 1;                // そのまま画面の外へ
    for (int c = end.first + dir; c >= -3 && c <= COLS + 2; c += dir) path.push_back({ c, end.second });
    for (auto& c : path) if (c.first >= 0 && c.first < COLS) Light(c.first, c.second, XMFLOAT4(0.35f, 0.85f, 0.45f, 0.95f));
    std::vector<std::pair<float, float>> pts;
    for (auto& c : path) pts.push_back({ CellX(c.first), CellZ(c.second) });
    m_hero->StartWalk(pts, 0.2f);
}

void TitleStage::Update(float dt)
{
    ScreenShake::Update(dt); HitStop::Update(dt);
    if (HitStop::IsActive()) { EffectManager::Update(dt * 0.2f); return; }
    m_hero->Update(dt);
    m_hero->UpdateMove(dt);
    UpdateFoes(dt);
    UpdateTraps(dt);
    UpdateCard(dt);
    for (auto& m : m_marks) m.t += dt;
    m_marks.erase(std::remove_if(m_marks.begin(), m_marks.end(), [](const Mark& m) { return m.t > 0.75f; }), m_marks.end());
    EffectManager::Update(dt);
}

XMFLOAT2 TitleStage::HeroScreen() const
{
    XMVECTOR v = XMVector3Project(XMVectorSet(m_hero->worldX, 0.5f, m_hero->worldZ, 0), 0, 0, (float)m_w, (float)m_h, 0, 1,
        m_r->GetProjectionMatrix(), m_r->GetViewMatrix(), XMMatrixIdentity());
    return XMFLOAT2(XMVectorGetX(v), XMVectorGetY(v));
}

void TitleStage::Draw()
{
    BattleCamera::ApplyAt(m_r.get(), 0.0f, LOOK_Z, ZOOM);
    m_r->Begin();
    const bool shadow = m_r->HasShadowMap();
    if (shadow)
    {
        m_r->BeginShadowPass(BattleStage::LightDir(), XMFLOAT3(0, 0, 0), BattleStage::SHADOW_VIEW);
        m_stage.DrawShadowCasters(m_r.get(), m_theme);
        for (auto& f : m_foes) f.e->DrawShadowCaster(m_r.get());
        if (!m_heroHidden) m_hero->DrawShadowCaster(m_r.get());
        m_r->EndShadowPass();
    }
    m_stage.DrawGround(m_r.get(), m_theme, shadow);
    m_r->SetShadowReceive(shadow);
    for (int row = 0; row < ROWS; row++)
        for (int col = 0; col < COLS; col++)
        {
            XMFLOAT4 cc = m_theme.cellCol; float lift = 0.0f;
            for (auto& m : m_marks) if (m.col == col && m.row == row)
            {
                float k = (m.t < 0.1f) ? m.t / 0.1f : (std::max)(0.0f, 1.0f - (m.t - 0.35f) / 0.4f); k = (std::min)(1.0f, k);
                cc = XMFLOAT4(cc.x + (m.color.x - cc.x) * k, cc.y + (m.color.y - cc.y) * k, cc.z + (m.color.z - cc.z) * k, 0.95f); lift = 0.12f * k;
            }
            BattleStage::DrawCell(m_r.get(), m_theme, col, row, CellX(col), CellZ(row), lift, cc);
        }
    m_r->SetShadowReceive(false);
    for (auto& t : m_traps)
    {
        float y = 0.03f + (t.t < 0.28f ? 1.6f * (1.0f - (t.t / 0.28f) * (t.t / 0.28f)) : 0.0f);
        m_r->DrawTileEx(TextureManager::Get(t.def->texture), CellX(t.col), CellZ(t.row), 0.95f, 0.95f, 0.0f, XMFLOAT4(1, 1, 1, 1), y);
    }
    m_r->SetDepthEnabled(false);
    EffectManager::Draw(m_r.get(), EffectLayer::Ground);
    m_r->SetDepthEnabled(true);
    m_r->SetDepthWrite(false);
    std::vector<GameObject*> units;
    if (!m_heroHidden) units.push_back(m_hero.get());
    for (auto& f : m_foes) units.push_back(f.e.get());
    std::sort(units.begin(), units.end(), [](const GameObject* a, const GameObject* b) { return a->worldZ < b->worldZ; });
    for (auto u : units) u->Draw3D(m_r.get());
    m_r->SetDepthEnabled(false);
    EffectManager::Draw(m_r.get(), EffectLayer::Overlay);
    m_r->SetDepthEnabled(true);
    m_r->SetDepthWrite(true);
    m_r->End();
}
