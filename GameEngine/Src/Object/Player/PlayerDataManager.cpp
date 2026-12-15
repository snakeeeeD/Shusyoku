#include "Se.h"
#include "DebugLog.h"
#include "PlayerDataManager.h"
#include "CardDataBase.h"
#include "RelicManager.h"
#include "Telemetry.h"
#include "SaveStore.h"   // 書く場所（ブラウザでは IndexedDB）

#include <nlohmann/json.hpp>
#include <fstream>
#include <algorithm>
#include <filesystem>

using json = nlohmann::json;

PlayerData PlayerDataManager::m_data;
bool PlayerDataManager::s_runOver = false;
static std::string SavePath() { return SaveStore::Path("playerdata.json"); }

bool PlayerDataManager::HasSaveData()
{
	std::ifstream file(SavePath());
	return file.is_open();
}

void PlayerDataManager::Init()
{
	// 常に初期データで開始（コンティニューはタイトルで選択）
	m_data.hp = 50;
	m_data.maxHp = 50;
	m_data.deck = {
		"ATK_strike", "ATK_strike", "ATK_strike", "ATK_Spin Slash",
		"SKL_defend", "SKL_defend",
		"MOV_move", "MOV_move", "MOV_dash",
		"POW_power_attack", "POW_buff_defense"
	};

	m_data.gold = 100;          // 開始所持金
	m_data.materials.clear();

	m_data.currentNodeIndex = 0;
	m_data.clearedNodes.clear();
	m_data.fieldPlayerCol = 0;
	m_data.fieldPlayerRow = 0;
	m_data.fieldSteps = 20;
	m_data.fieldNodeTypes.clear();
	m_data.fieldNodeEnemyIds.clear();
	m_data.fieldNodeVisited.clear();
}

void PlayerDataManager::Save()
{
	if (!s_saveEnabled) return;

	json j;
	j["hp"] = m_data.hp;
	j["maxHp"] = m_data.maxHp;
	j["deck"] = m_data.deck;
	j["currentNodeIndex"] = m_data.currentNodeIndex;
	j["clearedNodes"] = m_data.clearedNodes;

	// フィールド位置・歩数
	j["fieldPlayerCol"] = m_data.fieldPlayerCol;
	j["fieldPlayerRow"] = m_data.fieldPlayerRow;
	j["fieldSteps"] = m_data.fieldSteps;

	// フィールドノード情報
	j["fieldNodeTypes"] = m_data.fieldNodeTypes;
	j["fieldNodeEnemyIds"] = m_data.fieldNodeEnemyIds;
	j["fieldNodeVisited"] = m_data.fieldNodeVisited;

	j["tutorialField"] = m_data.tutorialField; 
	j["tutorialBattle"] = m_data.tutorialBattle;
	j["tutorialCraft"] = m_data.tutorialCraft;
	j["tutorialCamera"] = m_data.tutorialCamera;
	j["tutorialCardSelect"] = m_data.tutorialCardSelect;
	j["tutorialShop"] = m_data.tutorialShop;
	j["tutorialRest"] = m_data.tutorialRest;
	j["seenHints"] = m_data.seenHints;
	j["rewards"] = json::array();
	for (auto& r : m_data.rewards)
		j["rewards"].push_back({ {"kind", r.kind}, {"id", r.id}, {"count", r.count}, {"rare", r.rare}, {"choices", r.choices}, {"rerolls", r.rerolls} });
	j["startBlessing"] = m_data.startBlessing;
	j["openNode"] = m_data.openNode;

	j["gold"] = m_data.gold;
	j["materials"] = m_data.materials;
	j["relics"] = m_data.relics;
	j["removeCount"] = m_data.removeCount;
	j["layer"] = m_data.layer;
	j["battlesWon"] = m_data.battlesWon;

	j["masterVolume"] = m_data.masterVolume;
	j["bgmVolume"] = m_data.bgmVolume;
	j["relicCounters"] = m_data.relicCounters;

	// ← 全部追加してからファイルに書き込む
	std::ofstream file(SavePath());
	if (file.is_open())
	{
		file << j.dump(2);
		DebugLog(L"★ セーブ完了\n");
	}
	else
	{
		DebugLog(L"★ セーブ失敗\n");
	}
	file.close();   // 閉じてから写す
	SaveStore::Flush();
}



void PlayerDataManager::Load()
{
	std::ifstream file(SavePath());
	if (!file.is_open()) return;

	s_runOver = false;

	try
	{
		json j;
		file >> j;

		m_data.hp = j["hp"];
		m_data.maxHp = j["maxHp"];
		m_data.deck = j["deck"].get<std::vector<std::string >>();

		// フィールド進行状況の読み込み
		if (j.contains("currentNodeIndex"))
			m_data.currentNodeIndex = j["currentNodeIndex"];
		else
			m_data.currentNodeIndex = 0;

		if (j.contains("clearedNodes"))
			m_data.clearedNodes = j["clearedNodes"].get<std::vector<bool>>();
		else
			m_data.clearedNodes.clear();

		m_data.fieldPlayerCol = j.value("fieldPlayerCol", 0);
		m_data.fieldPlayerRow = j.value("fieldPlayerRow", 3);
		m_data.fieldSteps = j.value("fieldSteps", 20);
		m_data.tutorialField = j.value("tutorialField", false);
		m_data.tutorialBattle = j.value("tutorialBattle", false);
		m_data.tutorialCraft = j.value("tutorialCraft", false);
		m_data.tutorialCamera = j.value("tutorialCamera", false);
		m_data.tutorialCardSelect = j.value("tutorialCardSelect", false);
		m_data.tutorialShop = j.value("tutorialShop", false);
		m_data.tutorialRest = j.value("tutorialRest", false);
		m_data.seenHints = j.value("seenHints", std::set<std::string>{});
		m_data.rewards.clear();
		if (j.contains("rewards"))
			for (auto& e : j["rewards"])
				m_data.rewards.push_back({ e.value("kind", ""), e.value("id", ""), e.value("count", 0), e.value("rare", false),
					e.value("choices", std::vector<std::string>{}), e.value("rerolls", 0) });
		if (auto c = j.value("bossRelicChoices", std::vector<std::string>{}); !c.empty())   // 前の形のセーブ（今は報酬の1つ）
			m_data.rewards.push_back({ "bossRelic", "", 0, false, c });
		m_data.startBlessing = j.value("startBlessing", false);
		m_data.openNode = j.value("openNode", std::string());
		m_data.removeCount = j.value("removeCount", 0);
		m_data.layer = j.value("layer", 1);
		m_data.battlesWon = j.value("battlesWon", 0);

		m_data.masterVolume = j.value("masterVolume", 1.0f); 
		m_data.bgmVolume = j.value("bgmVolume", 0.5f);

		if (j.contains("relicCounters"))
			m_data.relicCounters = j["relicCounters"].get<std::map<std::string, int>>();

		if (j.contains("fieldNodeTypes"))
			m_data.fieldNodeTypes = j["fieldNodeTypes"].get<std::vector<int>>();
		if (j.contains("fieldNodeEnemyIds"))
			m_data.fieldNodeEnemyIds = j["fieldNodeEnemyIds"].get<std::vector<std::string>>();
		if (j.contains("fieldNodeVisited"))
			m_data.fieldNodeVisited = j["fieldNodeVisited"].get<std::vector<bool>>();

		m_data.gold = j.value("gold", 0);
		if (j.contains("materials"))
			m_data.materials = j["materials"].get<std::map<std::string, int>>();
		else
			m_data.materials.clear();

		if (j.contains("relics")) m_data.relics = j["relics"].get<std::vector<std::string>>();
	}
	catch (const json::exception& e)
	{
		char buf[512];
		std::snprintf(buf, std::size(buf), " セーブデータ読み込みエラー: %s\n", e.what());
		DebugLog(buf);

		// 失敗したら初期データ
		m_data.hp = 50;
		m_data.maxHp = 50;
		m_data.deck = {
"ATK_strike", "ATK_strike", "ATK_strike", "ATK_Spin Slash",
		"SKL_defend", "SKL_defend",
		"MOV_move", "MOV_move", "MOV_dash",
		"POW_power_attack", "POW_buff_defense"
		};
	}
}

// 呪いがデッキに加わった時のレリック（呪いの天秤）
static void OnCardAdded(PlayerData& pd, const std::string& id)
{
	const CardData* c = CardDataBase::Get(id);
	int v = (c && c->type == CardType::Curse) ? RelicManager::SumValue("curseMaxHp") : 0;
	if (v <= 0) return;
	pd.maxHp += v; pd.hp += v;
	RelicManager::NotifyKind("curseMaxHp");
}

void PlayerDataManager::AddCard(const std::string& id)
{
	m_data.deck.push_back(id);
	OnCardAdded(m_data, id);
	Save();		// カード追加したら即セーブ
}

// フィールド進行を保存
void PlayerDataManager::SaveFieldProgress(int nodeIndex, const std::vector<bool>& clearedNodes)
{
	m_data.currentNodeIndex = nodeIndex;
	m_data.clearedNodes = clearedNodes;
	Save();
}

// 新規ゲーム開始
void PlayerDataManager::StartNewGame()
{
	m_data.hp = 50;
	m_data.maxHp = 50;
	m_data.deck = {
	   "ATK_strike", "ATK_strike", "ATK_strike", "ATK_Spin Slash",
	   "SKL_defend", "SKL_defend", "SKL_defend", "SKL_defend",
	   "MOV_move",   "MOV_move",   "MOV_dash",
	};

	m_data.tutorialField = false;
	m_data.tutorialBattle = false;
	m_data.tutorialCamera = false;   // 最初の戦闘の説明と同じく、ランごとに出し直す
	s_runOver = false;

	m_data.gold = 100;          // 開始所持金
	m_data.materials.clear();
	m_data.relics.clear();
	m_data.removeCount = 0;
	m_data.layer = 1;
	m_data.battlesWon = 0;
	m_data.relicCounters.clear();

	m_data.currentNodeIndex = 0;
	m_data.clearedNodes.clear();
	m_data.fieldNodeTypes.clear();
	m_data.fieldNodeEnemyIds.clear();
	m_data.lastNormalEnemy.clear();
	m_data.lastEliteEnemy.clear();
	m_data.fieldNodeVisited.clear();
	m_data.relics = { "travelers_charm" };   // 初期レリック（回復＋レリック導入）
	m_data.rewards.clear();
	m_data.startBlessing = true;             // 最初のフィールドで「旅立ち」の4択を開く
	m_data.openNode.clear();
	Telemetry::Instance().BeginRun();
	Telemetry::Instance().SetLocation(m_data.layer, 0);
	Telemetry::Instance().Log("run_start", {
		{"hp", m_data.hp}, {"deckSize", (int)m_data.deck.size()}
		});
	Save();
}

void PlayerDataManager::DeleteSave()
{
	if (!s_saveEnabled) return;

	std::error_code ec;
	std::filesystem::remove(SavePath(), ec);   // ワイドパスで確実に削除（日本語CWD対策）
	SaveStore::Flush();
	s_runOver = true;
}

void PlayerDataManager::RemoveCard(int index)
{
	if (index >= 0 && index < (int)m_data.deck.size())
	{
		if (!CardDataBase::CanRemove(m_data.deck[index])) return;   // 削除不可の呪いは、どの経路からも消さない
		Telemetry::Instance().Log("card_remove", { {"id", m_data.deck[index]} });
		m_data.deck.erase(m_data.deck.begin() + index);
		Save();
	}
}

void PlayerDataManager::AddGold(int amount)
{
	m_data.gold += amount;
	if (amount > 0) Se::Play(Se::CoinGet, 0.1f);
	Save();
}

bool PlayerDataManager::SpendGold(int amount)
{
	if (m_data.gold < amount) return false;
	m_data.gold -= amount;
	Save();
	return true;
}

void PlayerDataManager::AddMaterial(const std::string& id, int n)
{
	m_data.materials[id] += n;
	if (m_data.materials[id] <= 0) m_data.materials.erase(id);
	Save();
}

bool PlayerDataManager::SpendMaterial(const std::string& id, int count)
{
	if (m_data.materials[id] < count) return false;
	m_data.materials[id] -= count;
	if (m_data.materials[id] <= 0) m_data.materials.erase(id);
	Save();
	return true;
}

int PlayerDataManager::GetMaterialCount(const std::string& id)
{
	auto it = m_data.materials.find(id);
	return it != m_data.materials.end() ? it->second : 0;
}

void PlayerDataManager::UpgradeCard(int index)
{
	if (index < 0 || index >= (int)m_data.deck.size()) return;
	std::string& id = m_data.deck[index];
	if (id.rfind("CRAFT:", 0) == 0) return;			  // クラフトカードはアップグレード不可
	if (!id.empty() && id.back() == '+') return;      // 既に強化済み
	if (!CardDataBase::Get(id + "+")) return;
	std::string before = id;
	id += "+";
	Telemetry::Instance().Log("card_upgrade", { {"before", before}, {"after", id} });
	Save();
}

int PlayerDataManager::MaterialCount(const std::string& id)
{
	auto it = m_data.materials.find(id);
	return it != m_data.materials.end() ? it->second : 0;
}

static std::vector<std::string> s_relicUpgrades;   // レリックで強化したカード（鍛冶の演出で見せるまで）
std::vector<std::string> PlayerDataManager::TakeRelicUpgrades()
{
	std::vector<std::string> v;
	v.swap(s_relicUpgrades);
	return v;
}

void PlayerDataManager::AddRelic(const std::string& id)
{
	if (std::find(m_data.relics.begin(), m_data.relics.end(), id) == m_data.relics.end())
	{
		m_data.relics.push_back(id);
		Telemetry::Instance().Log("relic_get", { {"id", id} });

		// 取得時に効く永続ステータス系（今後もここに追記）
		if (auto d = RelicManager::Get(id))
		{
			int mh = d->ValueOf("maxHp");
			if (mh != 0)
			{
				m_data.maxHp += mh; if (m_data.maxHp < 1) m_data.maxHp = 1;
				if (mh > 0) m_data.hp += mh;                              // 増えた分は回復
				if (m_data.hp > m_data.maxHp) m_data.hp = m_data.maxHp;   // 減った時は超えた分だけ削る
			}
			m_data.fieldSteps += d->ValueOf("steps");
			if (d->Has("upgradeOnGet")) RelicManager::NotifyFired(id);
			for (int n = d->ValueOf("upgradeOnGet"); n > 0; n--)   // 磨き石：ランダムなカードを強化
			{
				std::vector<int> can;
				for (int i = 0; i < (int)m_data.deck.size(); i++) if (CardDataBase::CanUpgrade(m_data.deck[i])) can.push_back(i);
				if (can.empty()) break;
				int i = can[rand() % can.size()];
				UpgradeCard(i);
				s_relicUpgrades.push_back(m_data.deck[i]);
			}
			// 取得時にデッキへカードを加える（ボスレリックの代償の呪いなど）。value は枚数（省略で1枚）
			for (auto& e : d->extra)
				if (e.kind == "addCard" && !e.param.empty())
					for (int i = 0; i < (e.value > 0 ? e.value : 1); i++) { m_data.deck.push_back(e.param); OnCardAdded(m_data, e.param); }
		}
		Save();
	}
}

void PlayerDataManager::RemoveRelic(const std::string& id)
{
	auto& v = m_data.relics;
	auto it = std::find(v.begin(), v.end(), id);
	if (it == v.end()) return;
	// 無くなっても、取得時に増えた最大HP・HP・歩数は戻さない（そのまま）。毎層の歩数は持っているレリックだけで数えるので、次の層から自然に効かなくなる
	v.erase(it);
	Save();
}