#include "FieldMap.h"
#include "FieldNode.h"
#include "FieldMapConfig.h"
#include "PlayerDataManager.h"
#include "EncounterDataBase.h"
#include "EventDataBase.h"
#include "RelicManager.h"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <vector>
using namespace FieldMap;

static const int INITIAL_STEPS = 20;
static const int MIN_STEPS = -5;   // 歩数はここで止まる（敵の強化もここまで）
static int TierAt(int col) { return (std::min)(3, 1 + col * 3 / COLS); }

// マップを作って PlayerData に入れる
static void Generate()
{
    auto& pd = PlayerDataManager::GetData();
    std::vector<FieldNode> nodes(COLS * ROWS);

    // 歩数：基本の20に、毎層効く歩数のレリック（巨人の血の代償など）を足す。
    //（旅人の地図・羅針盤の "steps" は、手に入れた層だけ＝取得時に1回足すので、ここでは足さない）
    pd.fieldSteps = INITIAL_STEPS + RelicManager::SumValue("stepsPerLayer");

    // マップ設定
    FieldMapConfig config;
    config.typeLimits = {
        { FieldNodeType::Battle, -1, 7 },
        { FieldNodeType::Event,   12,  4 },
        { FieldNodeType::Rest,    5,  4 },
        { FieldNodeType::Shop, 3, 4 },
        { FieldNodeType::Elite, 4, 5 },
        { FieldNodeType::Treasure, 2, 2 },
    };

    // 全マスをEmptyで初期化
    for (int row = 0; row < ROWS; row++)
    {
        for (int col = 0; col < COLS; col++)
        {
            int idx = Index(col, row);
            nodes[idx].type = FieldNodeType::Empty;
            nodes[idx].col = col;
            nodes[idx].row = row;
            nodes[idx].visited = false;
            nodes[idx].enemyId = "";
        }
    }

    // スタートは左端中央
    pd.fieldPlayerCol = 0;
    pd.fieldPlayerRow = ROWS / 2;
    nodes[Index(0, ROWS / 2)].type = FieldNodeType::Start;
    nodes[Index(0, ROWS / 2)].visited = true;

    // ボスは右端中央
    nodes[Index(COLS - 1, ROWS / 2)].type = FieldNodeType::Boss;

    // 固定配置マスを先に配置
    for (auto& fixed : config.fixedNodes)
    {
        int idx = Index(fixed.col, fixed.row);
        nodes[idx].type = fixed.type;
        nodes[idx].enemyId = fixed.enemyId;
    }

    // 各タイプの配置数を管理
    std::map<FieldNodeType, int> typeCounts;
    for (auto& limit : config.typeLimits)
        typeCounts[limit.type] = 0;

    // 中間マスの座標をシャッフル
    std::vector<std::pair<int, int>> positions;
    for (int row = 0; row < ROWS; row++)
        for (int col = 1; col < COLS - 1; col++)
            positions.push_back({ col, row });

    for (int i = (int)positions.size() - 1; i > 0; i--)
    {
        int j = rand() % (i + 1);
        std::swap(positions[i], positions[j]);
    }

    // 財宝/休憩/エリート/ショップは「特殊マス」扱い（同士を隣接させない・ボス前休憩の隣も避ける）
    auto isSpecial = [](FieldNodeType t) 
        {
            return t == FieldNodeType::Rest || t == FieldNodeType::Shop
            || t == FieldNodeType::Elite || t == FieldNodeType::Treasure;
        };

    // シャッフルした順に配置
    for (auto& [col, row] : positions)
    {
        int idx = Index(col, row);
        if (nodes[idx].type != FieldNodeType::Empty) continue;

        // 中央行(スタート〜ボスの直線)以外は一定確率で空白＝通行不可にする
        if (row != ROWS / 2 && rand() % 100 < 20)
            continue;   // Emptyのまま残す（CanMoveがfalseを返す）

        // 配置可能なタイプを重みで選ぶ
        std::vector<std::pair<FieldNodeType, int>> available;

        // 隣接に特殊マスが既にあるか
        const int nd[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
        bool adjSpecial = false;
        for (auto& d : nd)
        {
            int nc = col + d[0], nr = row + d[1];
            if (nc < 0 || nc >= COLS || nr < 0 || nr >= ROWS) continue;
            if (isSpecial(nodes[Index(nc, nr)].type)) { adjSpecial = true; break; }
        }

        for (auto& limit : config.typeLimits)
        {
            if (limit.maxCount >= 0 && typeCounts[limit.type] >= limit.maxCount) continue;
            // スタート付近(左3列)はRest/Shop/Elite/Treasureを置かない
            if (col < 3 && (limit.type == FieldNodeType::Rest
                || limit.type == FieldNodeType::Shop
                || limit.type == FieldNodeType::Elite
                || limit.type == FieldNodeType::Treasure))
                continue;
            // 特殊マス同士は隣接させない
            if (adjSpecial && isSpecial(limit.type)) continue;
            available.push_back({ limit.type, limit.weight });
        }

        FieldNodeType chosen;
        if (available.empty())
        {
            // 全タイプが上限に達したらBattleで埋める
            chosen = FieldNodeType::Battle;
        }
        else
        {
            // 重みに基づいてランダム選択
            int totalWeight = 0;
            for (auto& a : available) totalWeight += a.second;

            int roll = rand() % totalWeight;
            int cum = 0;
            chosen = available[0].first;
            for (auto& a : available)
            {
                cum += a.second;
                if (roll < cum) { chosen = a.first; break; }
            }
        }

        nodes[idx].type = chosen;
        typeCounts[chosen]++;

    }

    // スタートから到達できないマスを空白化
    std::vector<bool> reachable(COLS * ROWS, false);
    std::vector<std::pair<int, int>> stack;
    stack.push_back({ 0, ROWS / 2 });
    reachable[Index(0, ROWS / 2)] = true;

    const int dir[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
    while (!stack.empty())
    {
        auto [c, r] = stack.back(); stack.pop_back();
        for (auto& d : dir)
        {
            int nc = c + d[0], nr = r + d[1];
            if (nc < 0 || nc >= COLS || nr < 0 || nr >= ROWS) continue;
            int ni = Index(nc, nr);
            if (reachable[ni] || nodes[ni].type == FieldNodeType::Empty) continue;
            reachable[ni] = true;
            stack.push_back({ nc, nr });
        }
    }
    for (int i = 0; i < COLS * ROWS; i++)
        if (!reachable[i] && nodes[i].type != FieldNodeType::Empty)
            nodes[i].type = FieldNodeType::Empty;

    // 行き止まり（隣接1つ以下）を除去。Start/Bossは除く
    bool changed = true;
    while (changed)
    {
        changed = false;
        for (int c = 0; c < COLS; c++)
            for (int r = 0; r < ROWS; r++)
            {
                int idx = Index(c, r);
                FieldNodeType t = nodes[idx].type;
                if (t == FieldNodeType::Empty || t == FieldNodeType::Start || t == FieldNodeType::Boss)
                    continue;

                int neighbors = 0;
                for (auto& d : dir)
                {
                    int nc = c + d[0], nr = r + d[1];
                    if (nc < 0 || nc >= COLS || nr < 0 || nr >= ROWS) continue;
                    if (nodes[Index(nc, nr)].type != FieldNodeType::Empty) neighbors++;
                }
                if (neighbors <= 1) { nodes[idx].type = FieldNodeType::Empty; changed = true; }
            }
    }

    // 1列目（最初のマス）は必ず戦闘に
    for (int row = 0; row < ROWS; row++)
    {
        int idx = Index(1, row);
        if (nodes[idx].type != FieldNodeType::Empty)
            nodes[idx].type = FieldNodeType::Battle;
    }

    // ボスの前のマスは必ず休憩に（ボスは最右列中央なので、その1つ左）
    {
        int bossRow = ROWS / 2;
        int frontIdx = Index(COLS - 2, bossRow);
        nodes[frontIdx].type = FieldNodeType::Rest;

        // ボス前休憩の隣に特殊マスが来ないよう、隣接する特殊マスは戦闘に降格
        const int nd2[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
        for (auto& d : nd2)
        {
            int nc = (COLS - 2) + d[0], nr = bossRow + d[1];
            if (nc < 0 || nc >= COLS || nr < 0 || nr >= ROWS) continue;
            int ni = Index(nc, nr);
            if (ni == Index(COLS - 1, bossRow)) continue;   // ボス本体は除外
            if (isSpecial(nodes[ni].type)) nodes[ni].type = FieldNodeType::Battle;
        }
    }

    // エンカウントを生成時に確定→ノードに保存（＝コンティニューで不変、かつ連続同一を回避）
    EncounterDataBase::ResetLastPick();
    int encLayer = pd.layer;
    for (int c = 0; c < COLS; c++)
        for (int r = 0; r < ROWS; r++)
        {
            int idx = Index(c, r);
            EncCategory cat;
            switch (nodes[idx].type)
            {
            case FieldNodeType::Battle: cat = EncCategory::Normal; break;
            case FieldNodeType::Elite:  cat = EncCategory::Elite;  break;
            case FieldNodeType::Boss:   cat = EncCategory::Boss;   break;
            default: continue;
            }
            const EncounterData* enc = EncounterDataBase::GetEncounter(encLayer, cat, TierAt(c), idx);
            if (enc) nodes[idx].enemyId = enc->id;
        }

    pd.fieldNodeTypes.clear();
    pd.fieldNodeEnemyIds.clear();
    pd.fieldNodeVisited.clear();
    for (auto& node : nodes)
    {
        pd.fieldNodeTypes.push_back((int)node.type);
        pd.fieldNodeEnemyIds.push_back(node.enemyId);
        pd.fieldNodeVisited.push_back(node.visited);
    }
}

bool FieldMap::Exists()
{
    auto& pd = PlayerDataManager::GetData();
    const size_t n = COLS * ROWS;
    return pd.fieldNodeTypes.size() == n && pd.fieldNodeVisited.size() == n && pd.fieldNodeEnemyIds.size() == n;
}

void FieldMap::Ensure()
{
    if (Exists()) return;
    Generate();
    PlayerDataManager::Save();   // 作ったばかりのマップもすぐ保存（最初のマスを押す前でもマップの窓で見られる／やめて再開しても同じマップ）
}

FieldNodeType FieldMap::TypeAt(int col, int row) { return (FieldNodeType)PlayerDataManager::GetData().fieldNodeTypes[Index(col, row)]; }
bool FieldMap::Visited(int col, int row) { return PlayerDataManager::GetData().fieldNodeVisited[Index(col, row)]; }
bool FieldMap::IsPlayer(int col, int row)
{
    auto& pd = PlayerDataManager::GetData();
    return col == pd.fieldPlayerCol && row == pd.fieldPlayerRow;
}

bool FieldMap::CanMove(int col, int row)
{
    if (col < 0 || col >= COLS || row < 0 || row >= ROWS) return false;
    if (g_freeMove) return TypeAt(col, row) != FieldNodeType::Empty && !IsPlayer(col, row);
    auto& pd = PlayerDataManager::GetData();
    if (abs(col - pd.fieldPlayerCol) + abs(row - pd.fieldPlayerRow) != 1) return false;   // となりだけ（自分のマスも除く）
    const FieldNodeType t = TypeAt(col, row);
    return t != FieldNodeType::Empty && t != FieldNodeType::Start;
}

int FieldMap::Overflow()
{
    const int over = -PlayerDataManager::GetData().fieldSteps - RelicManager::SumValue("overflowGuard");
    return over > 0 ? over : 0;
}

// 直前と同じ敵・この層で戦った組み合わせを避けて決める（writeNode＝マスに書き残す）
static void AvoidConsecutive(Battle& b, int idx, bool writeNode)
{
    auto& pd = PlayerDataManager::GetData();
    std::string& last = (b.category == EncCategory::Elite) ? pd.lastEliteEnemy : pd.lastNormalEnemy;
    auto leadOf = [](const std::string& encId) -> std::string {
        const EncounterData* e = EncounterDataBase::GetById(encId);
        return (e && !e->enemies.empty()) ? e->enemies.front().id : std::string();
        };
    // この層ですでに戦った組み合わせ（訪問済みの戦闘・エリートのマス）。層が変わるとマップごと作り直されるので自然に空になる
    std::vector<std::string> used;
    for (int i = 0; i < COLS * ROWS; i++)
    {
        const FieldNodeType t = (FieldNodeType)pd.fieldNodeTypes[i];
        if (i != idx && pd.fieldNodeVisited[i] && !pd.fieldNodeEnemyIds[i].empty() && (t == FieldNodeType::Battle || t == FieldNodeType::Elite))
            used.push_back(pd.fieldNodeEnemyIds[i]);
    }
    bool fought = std::find(used.begin(), used.end(), b.enemyId) != used.end();

    std::string curLead = leadOf(b.enemyId);
    // まだ決まっていない（?マス・イベントの戦闘）／戦ったことのある組み合わせ／直前と同じ敵 → 選び直す
    if (b.enemyId.empty() || fought || (!curLead.empty() && curLead == last))
    {
        const EncounterData* enc = EncounterDataBase::GetEncounterAvoiding(
            pd.layer, b.category, b.tier, (unsigned)idx * 2654435761u + 101u, last, used);
        if (enc) { b.enemyId = enc->id; if (writeNode) pd.fieldNodeEnemyIds[idx] = enc->id; curLead = leadOf(enc->id); }
    }
    last = curLead;   // PlayerDataに記録（次戦まで保持）
}

// そのマスの戦闘（敵はマスに決めてある。ボスは層で決まる）
static Battle BattleAt(int col, int row)
{
    auto& pd = PlayerDataManager::GetData();
    const FieldNodeType t = TypeAt(col, row);
    Battle b;
    b.enemyId = (t != FieldNodeType::Boss) ? pd.fieldNodeEnemyIds[Index(col, row)]
        : pd.layer == 3 ? "l3boss" : pd.layer == 2 ? "l2boss" : "dragon";
    b.seed = Index(col, row);
    b.tier = TierAt(col);
    b.overflow = Overflow();
    b.category = (t == FieldNodeType::Elite) ? EncCategory::Elite : (t == FieldNodeType::Boss) ? EncCategory::Boss : EncCategory::Normal;
    return b;
}

Battle FieldMap::EventBattle(EncCategory cat, const std::string& param)
{
    auto& pd = PlayerDataManager::GetData();
    const int idx = Index(pd.fieldPlayerCol, pd.fieldPlayerRow);
    const bool specific = (!param.empty() && param != "event" && param != "normal");
    Battle b;
    b.enemyId = specific ? param : "";   // 指名
    b.seed = idx;
    b.tier = TierAt(pd.fieldPlayerCol);
    b.overflow = Overflow();
    b.category = cat;
    if (!specific) AvoidConsecutive(b, idx, false);   // 敵が決まっていないイベントの戦闘も、直前と同じ敵を避ける（マスには書かない）
    return b;
}

bool FieldMap::ResumeBattle(Battle& out)
{
    auto& pd = PlayerDataManager::GetData();
    const int c = pd.fieldPlayerCol, r = pd.fieldPlayerRow;
    const FieldNodeType t = TypeAt(c, r);
    if (Visited(c, r) || (t != FieldNodeType::Battle && t != FieldNodeType::Boss && t != FieldNodeType::Elite)) return false;
    out = BattleAt(c, r);
    return true;
}

Step FieldMap::Enter(int col, int row)
{
    auto& pd = PlayerDataManager::GetData();
    const int idx = Index(col, row);
    const FieldNodeType type = TypeAt(col, row);
    pd.fieldPlayerCol = col;
    pd.fieldPlayerRow = row;

    bool freeStep = false;
    for (auto* r : RelicManager::OwnedByKind("freeSteps"))   // 軽やかな足袋：count マスごとに1回、歩数を使わない
    {
        int& c = pd.relicCounters[r->id];
        if (r->count > 0 && ++c >= r->count) { c = 0; freeStep = true; RelicManager::NotifyFired(r->id); }
    }
    if (!freeStep && pd.fieldSteps > MIN_STEPS) pd.fieldSteps--;   // -5より下には減らさない

    Step s;
    if (pd.fieldNodeVisited[idx]) { PlayerDataManager::Save(); return s; }   // 訪問済みマスへの移動時も保存

    switch (type)
    {
    case FieldNodeType::Battle:
    case FieldNodeType::Boss:
    case FieldNodeType::Elite:   // 通った印は、勝った時に付く
        s.go = Step::Go::Battle;
        s.battle = BattleAt(col, row);
        if (type != FieldNodeType::Boss) AvoidConsecutive(s.battle, idx, true);   // ボスは除外
        break;

    case FieldNodeType::Event:
    {
        pd.fieldNodeVisited[idx] = true;
        const bool ambush = rand() % 100 < 15;
        if (ambush && RelicManager::HasKind("eventSafe")) RelicManager::NotifyKind("eventSafe");   // 占い師の札：化けるはずだった時だけ光る
        else if (ambush)   // 15%で即戦闘（?マスがモンスターに化ける）
        {
            s.go = Step::Go::Battle;
            s.battle.seed = idx;                           // encounterはcategory+tierで決まる
            s.battle.tier = TierAt(col);
            s.battle.overflow = Overflow();
            AvoidConsecutive(s.battle, idx, false);        // ?マスの戦闘も、直前と同じ敵を避ける（マスには書かない）
            break;
        }
        s.go = Step::Go::Event;
        s.eventId = EventDataBase::RandomId(pd.layer);
        break;
    }
    case FieldNodeType::Treasure:
        pd.fieldNodeVisited[idx] = true;
        s.go = Step::Go::Event;
        s.eventId = "treasure_field";   // 財宝イベントを開くだけ
        break;
    case FieldNodeType::Rest:
        pd.fieldNodeVisited[idx] = true;
        s.go = Step::Go::Rest;          // 回復/強化の選択は窓の側で
        break;
    case FieldNodeType::Shop:
        pd.fieldNodeVisited[idx] = true;
        s.go = Step::Go::Shop;
        break;
    default:
        pd.fieldNodeVisited[idx] = true;
        break;
    }
    PlayerDataManager::Save();
    return s;
}
