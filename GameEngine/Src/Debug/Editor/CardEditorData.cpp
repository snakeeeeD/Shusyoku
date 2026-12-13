#include "CardEditorInternal.h"

#ifdef _DEBUG

// 読み書きと検証（効果の確認・保存・新しいID）

namespace CardEditorDetail
{
    // カードの vfx に使える名前（effects.json ＋ CardExecutor の特別扱い）
    std::vector<std::string> VfxNames()
    {
        std::vector<std::string> v = EffectIds();
        for (const char* n : EnumNames::CardSpecialVfx) v.push_back(n);
        return v;
    }

    void LoadAll()
    {
        ReloadIdLists();
        if (!s.file.Load(CARD_PATH) || !s.file.doc.contains("cards") || !s.file.doc["cards"].is_array())
        {
            s.loaded = false;
            s.status = s.file.error.empty() ? "cards.json has no \"cards\" array" : s.file.error;
            return;
        }
        s.loaded = true;
        s.dirty = false;
        s.parsedText.clear();
        s.listStale = true;
        if (s.sel >= (int)Cards().size()) s.sel = -1;
        s.status = "Loaded " + std::to_string(Cards().size()) + " cards";
    }

    // ==================================================================
    // 検証（errors は保存を止める / warnings は表示だけ）
    // ==================================================================
    bool InList(const std::vector<std::string>& list, const std::string& v)
    {
        return std::find(list.begin(), list.end(), v) != list.end();
    }

    // 効果ブロック1つ。needType=false は allEnemyEffect（種類なし・バフ専用）
    void CheckEffect(const ojson& card, const char* key, bool needType, std::vector<std::string>& err)
    {
        if (!card.contains(key)) return;
        const ojson& e = card[key];
        std::string w = key;
        if (!e.is_object()) { err.push_back(w + " is not an object"); return; }
        if (!e.contains("value")) err.push_back(w + ": value is missing");   // ゲームは e["value"] で読む（無いと全カードの読み込みが止まる）
        if (needType)
        {
            if (!e.contains("type")) err.push_back(w + ": type is missing");
            else if (!EnumNames::Contains(EnumNames::CardEffectTypes, e.value("type", std::string())))
                err.push_back(w + ": unknown type " + e.value("type", std::string()));
        }
        std::string bt = e.value("buffType", std::string());
        if (!bt.empty() && !EnumNames::Contains(EnumNames::BuffTypes, bt)) err.push_back(w + ": unknown buffType " + bt);
        std::string cid = e.value("cardId", std::string());
        if (!cid.empty() && !InList(CardIds(), cid)) err.push_back(w + ": unknown cardId " + cid);
        std::string tt = e.value("trapType", std::string());
        if (!tt.empty() && !InList(TerrainIds(), tt)) err.push_back(w + ": unknown trapType " + tt);
    }

    void Validate(int index, std::vector<std::string>& err, std::vector<std::string>& warn)
    {
        const ojson& c = Cards()[index];

        // ゲームが c["..."] で直接読む項目（無いと cards.json 全体の読み込みが止まる）
        for (const char* key : { "id", "name", "type", "cost", "range", "rangeType", "description", "mainEffect" })
            if (!c.contains(key)) err.push_back(std::string(key) + " is missing");

        std::string id = c.value("id", std::string());
        if (id.empty()) err.push_back("id is empty");
        if (!id.empty() && id.back() == '+') err.push_back(u8"id must not end with '+' (強化版は自動で作られる)");
        for (int i = 0; i < (int)Cards().size(); i++)
            if (i != index && !id.empty() && Cards()[i].value("id", std::string()) == id)
            { err.push_back("duplicate id: " + id); break; }

        if (!EnumNames::Contains(EnumNames::CardTypes, c.value("type", std::string())))
            err.push_back("unknown type " + c.value("type", std::string()));
        if (c.contains("rarity") && !EnumNames::Contains(EnumNames::CardRarities, c.value("rarity", std::string())))
            err.push_back("unknown rarity " + c.value("rarity", std::string()));
        if (!EnumNames::Contains(EnumNames::RangeTypes, c.value("rangeType", std::string())))
            err.push_back("unknown rangeType " + c.value("rangeType", std::string()));

        CheckEffect(c, "mainEffect", true, err);
        CheckEffect(c, "subEffect", true, err);
        CheckEffect(c, "onHitEffect", true, err);
        CheckEffect(c, "onHitEffect2", true, err);
        CheckEffect(c, "onDiscardEffect", true, err);
        CheckEffect(c, "allEnemyEffect", false, err);

        if (c.contains("upgrade") && c["upgrade"].contains("rangeType")
            && !EnumNames::Contains(EnumNames::RangeTypes, c["upgrade"].value("rangeType", std::string())))
            err.push_back("upgrade: unknown rangeType " + c["upgrade"].value("rangeType", std::string()));

        // vfx（文字列 or 配列）
        if (c.contains("vfx"))
        {
            auto names = VfxNames();
            std::vector<std::string> list;
            if (c["vfx"].is_string()) list.push_back(c["vfx"].get<std::string>());
            else if (c["vfx"].is_array()) for (auto& v : c["vfx"]) if (v.is_string()) list.push_back(v.get<std::string>());
            for (auto& v : list) if (!InList(names, v)) err.push_back("unknown vfx " + v);
        }

        if (c.contains("tags") && !c["tags"].is_array()) warn.push_back(u8"tags is not an array (保存時に配列へ直すのがおすすめ)");
        if (!c.contains("rarity")) warn.push_back(u8"rarity is missing (Common 扱い)");
    }

    // 選択中のカードを、ゲームと同じ読み方（CardDataBase::ParseCardText）で CardData にする
    // ※ゲームの読み込みは const の json に c["..."] でアクセスするので、項目が無いと例外ではなく assert で落ちる。
    //   検証で問題が無いカードだけ読む
    void UpdateParsed()
    {
        if (s.sel < 0 || s.sel >= (int)Cards().size()) { s.parseOk = false; return; }
        std::string text = Cards()[s.sel].dump();
        if (text == s.parsedText) return;   // 変わっていなければ読み直さない
        s.parsedText = text;
        s.listStale = true;                  // 中身が変わった（ID の重なりは他のカードにも関わるので、一覧ごと作り直す）

        std::vector<std::string> err, warn;
        Validate(s.sel, err, warn);
        if (!err.empty()) { s.parseOk = false; return; }

        s.base = CardData();
        s.upgraded = CardData();
        s.parseOk = CardDataBase::ParseCardText(text, s.base, s.upgraded, s.hasUpgrade);
    }

    // 一覧の「!」をまとめて作り直す。毎フレーム全カードを検証すると重いので、カードが変わった時だけ
    void RefreshListErrors()
    {
        s.listErr.assign(Cards().size(), false);
        for (int i = 0; i < (int)Cards().size(); i++)
        {
            std::vector<std::string> err, warn;
            Validate(i, err, warn);
            s.listErr[i] = !err.empty();
        }
        s.listStale = false;
    }

    bool Save()
    {
        for (int i = 0; i < (int)Cards().size(); i++)
        {
            std::vector<std::string> err, warn;
            Validate(i, err, warn);
            if (!err.empty())
            {
                s.sel = i;
                s.status = "Save blocked: fix the problems of " + Cards()[i].value("id", std::string("?"));
                return false;
            }
        }
        if (!s.file.Save(CARD_PATH, BACKUP_PATH)) { s.status = s.file.error; return false; }
        ReloadIdLists();
        s.dirty = false;
        s.status = "Saved (backup: cards.json.bak)";
        return true;
    }

    std::string UniqueId(const std::string& base)
    {
        for (int n = 1;; n++)
        {
            std::string id = base + "_" + std::to_string(n);
            bool used = false;
            for (auto& c : Cards()) if (c.value("id", std::string()) == id) { used = true; break; }
            if (!used) return id;
        }
    }
}

#endif
