#include "RelicEditorInternal.h"

#ifdef _DEBUG

// 読み書きと検証（レア度の色・説明の数字）

namespace RelicEditorDetail
{
    // レアリティごとの入手経路（RelicManager::RandomDrop / ShopPool / RandomUnowned と一致させる）
    const char* RarityHint(const std::string& r)
    {
        if (r == "common")   return u8"エリート撃破などのランダム入手（重み65）・ショップ";
        if (r == "uncommon") return u8"ランダム入手（重み27）・ショップ";
        if (r == "rare")     return u8"ランダム入手（重み8）・ショップ";
        if (r == "shop")     return u8"ショップだけ（ランダム入手には出ない）";
        if (r == "boss")     return u8"ショップ・ランダム入手に出ない（ボス報酬用）";
        if (r == "event")    return u8"イベントの relic 結果（param 未指定）から出る。ショップには出ない";
        if (r == "starter")  return u8"初期所持用（ランダム入手には出ない）";
        return "";
    }

    // レア度の色（ゲームの RelicManager::RarityColor をそのまま使う＝帯の見た目と一致）
    ImVec4 RarityColor(const std::string& r)
    {
        DirectX::XMFLOAT4 c = RelicManager::RarityColor(r);
        return ImVec4(c.x, c.y, c.z, c.w);
    }

    void LoadAll()
    {
        if (!s.file.Load(RELIC_PATH) || !s.file.doc.contains("relics") || !s.file.doc["relics"].is_array())
        {
            s.loaded = false;
            s.status = s.file.error.empty() ? "relics.json has no \"relics\" array" : s.file.error;
            return;
        }
        s.loaded = true;
        s.dirty = false;
        if (s.sel >= (int)Relics().size()) s.sel = -1;
        s.status = "Loaded " + std::to_string(Relics().size()) + " relics";
    }

    // 説明文の中の数字（半角）を全部取り出す
    std::vector<int> NumbersIn(const std::string& text)
    {
        std::vector<int> out;
        int cur = -1;
        for (char ch : text)
        {
            if (ch >= '0' && ch <= '9') cur = (cur < 0 ? 0 : cur * 10) + (ch - '0');
            else if (cur >= 0) { out.push_back(cur); cur = -1; }
        }
        if (cur >= 0) out.push_back(cur);
        return out;
    }

    void Validate(int index, std::vector<std::string>& err, std::vector<std::string>& warn)
    {
        const ojson& r = Relics()[index];
        std::string id = r.value("id", std::string());
        if (!r.contains("id") || id.empty()) err.push_back("id is empty");   // ゲームは r["id"] で読む
        for (int i = 0; i < (int)Relics().size(); i++)
            if (i != index && !id.empty() && Relics()[i].value("id", std::string()) == id)
            { err.push_back("duplicate id: " + id); break; }

        std::string kind = r.value("kind", std::string());
        const EnumNames::RelicKindInfo* info = EnumNames::FindRelicKind(kind);
        if (!info) err.push_back("unknown kind " + kind + u8"（コードに無い kind は何も起きない）");
        std::string rarity = r.value("rarity", std::string("common"));
        if (!EnumNames::Contains(EnumNames::RelicRarities, rarity)) err.push_back("unknown rarity " + rarity);
        if (r.value("name", std::string()).empty()) warn.push_back(u8"name が空");

        int value = r.value("value", 0), count = r.value("count", 0);
        if (info && info->counting)
        {
            if (count <= 0) err.push_back(u8"カウント系は count が1以上必要（0だと発動しない）");
            std::string effect = r.value("effect", std::string("block"));
            if (!EnumNames::Contains(EnumNames::RelicEffects, effect)) err.push_back("unknown effect " + effect);
        }
        else if (info)
        {
            if (r.contains("count") || r.contains("effect") || r.contains("perTurn"))
                warn.push_back(u8"count / effect / perTurn はカウント系の kind でしか使われない");
        }

        // 追加効果（extra）：受動加算の kind だけ（カウント系は発火の仕組みが別なので不可）
        if (r.contains("extra") && r["extra"].is_array())
            for (auto& e : r["extra"])
            {
                std::string ek = e.value("kind", std::string());
                const EnumNames::RelicKindInfo* ei = EnumNames::FindRelicKind(ek);
                if (!ei) err.push_back("extra: unknown kind " + ek);
                else if (ei->counting) err.push_back(u8"extra にカウント系の kind は使えない（" + ek + u8"）");
                if (e.value("value", 0) == 0) warn.push_back(u8"extra の value が 0（何も起きない）");
            }

        // 説明文の数字と値の食い違い（説明に数字がある時だけ）
        auto nums = NumbersIn(r.value("desc", std::string()));
        bool usesValue = info && kind != "poisonSpread" && kind != "rewardRare";
        if (!nums.empty() && usesValue && std::find(nums.begin(), nums.end(), value) == nums.end())
            warn.push_back(u8"説明文に value(" + std::to_string(value) + u8") の数字が無い（説明と実際の値が違う？）");
        if (!nums.empty() && info && info->counting && std::find(nums.begin(), nums.end(), count) == nums.end())
            warn.push_back(u8"説明文に count(" + std::to_string(count) + u8") の数字が無い");
    }

    bool Save()
    {
        for (int i = 0; i < (int)Relics().size(); i++)
        {
            std::vector<std::string> err, warn;
            Validate(i, err, warn);
            if (!err.empty())
            {
                s.sel = i;
                s.status = "Save blocked: fix the problems of " + Relics()[i].value("id", std::string("?"));
                return false;
            }
        }
        if (!s.file.Save(RELIC_PATH, BACKUP_PATH)) { s.status = s.file.error; return false; }
        RelicManager::Reload(RELIC_PATH);   // レリックは毎回 id から引き直しているので、そのまま読み直してよい
        RelicManager::LoadIcons();          // 新しく書いたアイコンもその場で読み込む
        ReloadIdLists();
        s.dirty = false;
        s.status = "Saved (backup: relics.json.bak)";
        return true;
    }

    std::string UniqueId(const std::string& base)
    {
        for (int n = 1;; n++)
        {
            std::string id = base + "_" + std::to_string(n);
            bool used = false;
            for (auto& r : Relics()) if (r.value("id", std::string()) == id) { used = true; break; }
            if (!used) return id;
        }
    }

    bool Owned(const std::string& id)
    {
        auto& v = PlayerDataManager::GetData().relics;
        return std::find(v.begin(), v.end(), id) != v.end();
    }
}

#endif
