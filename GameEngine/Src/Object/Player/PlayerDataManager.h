#pragma once
#include "PlayerData.h"

class PlayerDataManager
{
public:
    static void Init();           // 初期データ作成
    static void Save();           // playerdata.json に保存
    static void Load();           // playerdata.json から読み込み
    static void AddCard(const std::string& id); // カード追加

    static bool HasSaveData();
    static void DeleteSave();

    static void SaveFieldProgress(int nodeIndex, const std::vector<bool>& clearedNodes);
    static void StartNewGame(const std::string& character);   // そのキャラで新しいランを始める（"knight" など）

    static PlayerData& GetData() { return m_data; }

    static void RemoveCard(int index);

    static void AddGold(int amount);
    static bool SpendGold(int amount);              // 足りなければfalse
    static void AddMaterial(const std::string& id, int n = 1);
    static bool SpendMaterial(const std::string& id, int count);
    static int  GetMaterialCount(const std::string& id);

    static void UpgradeCard(int index);


    static int  MaterialCount(const std::string& id);

    static void AddRelic(const std::string& id);
    static std::vector<std::string> TakeRelicUpgrades();   // レリック（磨き石）で強化したカード。受け取ると空になる
    static void RemoveRelic(const std::string& id);

    static bool IsRunOver() { return s_runOver; }

    static void SetSaveEnabled(bool on) { s_saveEnabled = on; }   // falseの間はSave/DeleteSaveしない（クイックプレイ用）

private:
    static PlayerData m_data;

    static bool s_runOver;

    static inline bool s_saveEnabled = true;
};