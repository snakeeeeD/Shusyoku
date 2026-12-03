#include "CraftEditorInternal.h"

#ifdef _DEBUG

// 読み書きと検証（素材の付き方・ID）

namespace CraftEditorDetail
{
    const SlotInfo* FindSlot(const std::string& s)
    {
        for (auto& x : SLOTS) if (s == x.slot) return &x;
        return nullptr;
    }

    std::vector<std::string> VfxNames()
    {
        std::vector<std::string> v = EffectIds();
        for (const char* n : EnumNames::CardSpecialVfx) v.push_back(n);
        return v;
    }

    void LoadAll()
    {
        ReloadIdLists();
        if (!s.file.Load(MAT_PATH) || !s.file.doc.contains("bases") || !s.file.doc.contains("materials"))
        {
            s.loaded = false;
            s.status = s.file.error.empty() ? "materials.json needs \"bases\" and \"materials\"" : s.file.error;
            return;
        }
        s.loaded = true;
        s.dirty = false;
        s.pvKey.clear();
        if (s.selMat >= (int)Mats().size()) s.selMat = -1;
        if (s.selBase >= (int)Bases().size()) s.selBase = -1;
        s.status = "Loaded " + std::to_string(Bases().size()) + " bases, " + std::to_string(Mats().size()) + " materials";
    }

    const ojson* FindById(ojson& list, const std::string& id)
    {
        for (auto& e : list) if (e.value("id", std::string()) == id) return &e;
        return nullptr;
    }

    // ==================================================================
    // 検証
    // ==================================================================
    bool InList(const std::vector<std::string>& list, const std::string& v)
    {
        return std::find(list.begin(), list.end(), v) != list.end();
    }

    // 土台と素材は id を共有する（所持品の materials に同じ表で入るため）
    int CountId(const std::string& id)
    {
        int n = 0;
        for (auto& b : Bases()) if (b.value("id", std::string()) == id) n++;
        for (auto& m : Mats()) if (m.value("id", std::string()) == id) n++;
        return n;
    }

    void ValidateBase(const ojson& b, std::vector<std::string>& err)
    {
        // ゲームが b["..."] で直接読む項目（無いと assert で落ちる）
        for (const char* key : { "id", "type", "rangeType" })
            if (!b.contains(key)) err.push_back(std::string(key) + " is missing");
        std::string id = b.value("id", std::string());
        if (id.empty()) err.push_back("id is empty");
        else if (CountId(id) > 1) err.push_back("duplicate id (bases + materials): " + id);
        if (!EnumNames::Contains(EnumNames::CardTypes, b.value("type", std::string()))) err.push_back("unknown type " + b.value("type", std::string()));
        if (!EnumNames::Contains(EnumNames::RangeTypes, b.value("rangeType", std::string()))) err.push_back("unknown rangeType " + b.value("rangeType", std::string()));
        if (!EnumNames::Contains(EnumNames::CardEffectTypes, b.value("mainType", std::string("None")))) err.push_back("unknown mainType " + b.value("mainType", std::string()));
        std::string vfx = b.value("vfx", std::string());
        if (!vfx.empty() && !InList(VfxNames(), vfx)) err.push_back("unknown vfx " + vfx);
        int slots = b.value("modSlots", 2);
        if (slots < 0 || slots > MAX_SLOTS) err.push_back("modSlots must be 0-" + std::to_string(MAX_SLOTS));
    }

    void ValidateMat(const ojson& m, std::vector<std::string>& err, std::vector<std::string>& warn)
    {
        if (!m.contains("id")) err.push_back("id is missing");
        std::string id = m.value("id", std::string());
        if (id.empty()) err.push_back("id is empty");
        else if (CountId(id) > 1) err.push_back("duplicate id (bases + materials): " + id);

        bool any = false;
        for (const char* key : EnumNames::CraftEntryKeys)
        {
            if (!m.contains(key)) continue;
            any = true;
            const ojson& e = m[key];
            std::string w = key;
            std::string slot = e.value("slot", std::string("none"));
            const SlotInfo* info = FindSlot(slot);
            if (!info) { err.push_back(w + ": unknown slot " + slot); continue; }
            std::string type = e.value("type", std::string());
            if (info->usesType && type.empty()) err.push_back(w + ": slot " + slot + " needs type");
            if (!type.empty() && !EnumNames::Contains(EnumNames::CardEffectTypes, type)) err.push_back(w + ": unknown type " + type);
            std::string bt = e.value("buffType", std::string());
            if (!bt.empty() && !EnumNames::Contains(EnumNames::BuffTypes, bt)) err.push_back(w + ": unknown buffType " + bt);
            if ((type == "ApplyBuff" || type == "ApplyDebuff") && bt.empty()) err.push_back(w + ": " + type + " needs buffType");
            std::string vfx = e.value("vfx", std::string());
            if (!vfx.empty() && !InList(VfxNames(), vfx)) err.push_back(w + ": unknown vfx " + vfx);
        }
        if (!any) warn.push_back(u8"効果が1つもない（合成してもコストとタグだけ。RandomId の候補からも外れる）");
    }

    bool Save()
    {
        for (int i = 0; i < (int)Bases().size(); i++)
        {
            std::vector<std::string> err;
            ValidateBase(Bases()[i], err);
            if (!err.empty()) { s.tab = 1; s.selBase = i; s.status = "Save blocked: base " + Bases()[i].value("id", std::string("?")); return false; }
        }
        for (int i = 0; i < (int)Mats().size(); i++)
        {
            std::vector<std::string> err, warn;
            ValidateMat(Mats()[i], err, warn);
            if (!err.empty()) { s.tab = 0; s.selMat = i; s.status = "Save blocked: material " + Mats()[i].value("id", std::string("?")); return false; }
        }
        if (!s.file.Save(MAT_PATH, BACKUP_PATH)) { s.status = s.file.error; return false; }
        MaterialDataBase::Reload(MAT_PATH);   // 土台・素材は毎回 id から引き直しているので、そのまま読み直してよい
        ReloadIdLists();
        EditorHub::RequestCardReload("");     // 作り済みの合成カードは CardDataBase に残っているので、手札ごと作り直してもらう
        s.dirty = false;
        s.status = "Saved (backup: materials.json.bak)";
        return true;
    }

    std::string UniqueId(const std::string& base)
    {
        for (int n = 1;; n++)
        {
            std::string id = base + "_" + std::to_string(n);
            if (CountId(id) == 0) return id;
        }
    }
}

#endif
