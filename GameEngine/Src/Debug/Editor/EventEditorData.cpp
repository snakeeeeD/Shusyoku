#include "EventEditorInternal.h"

#ifdef _DEBUG

// 読み書きと検証（結果の種類の表・選択肢）

namespace EventEditorDetail
{
    const OutcomeInfo* FindOutcome(const std::string& type)
    {
        for (auto& o : OUTCOMES) if (type == o.type) return &o;
        return nullptr;
    }

    const std::vector<std::string>& OutcomeNames()
    {
        static std::vector<std::string> v = [] { std::vector<std::string> r; for (auto& o : OUTCOMES) r.push_back(o.type); return r; }();
        return v;
    }

    // 特別な言葉（random など）を先頭に、その後ろに id を並べる
    template <class Words>
    std::vector<std::string> WordsThenIds(const Words& words, const std::vector<std::string>& ids)
    {
        std::vector<std::string> v(std::begin(words), std::end(words));
        v.insert(v.end(), ids.begin(), ids.end());
        return v;
    }

    std::vector<std::string> ParamOptions(ParamKind k)
    {
        switch (k)
        {
        case ParamKind::Material: return MaterialIds();
        case ParamKind::Relic:    return WordsThenIds(EnumNames::EventRelicWords, RelicIds());
        case ParamKind::Card:     return WordsThenIds(EnumNames::EventCardWords, CardIds());
        case ParamKind::PickCard: return WordsThenIds(EnumNames::EventPickWords, {});
        case ParamKind::Battle:   return WordsThenIds(EnumNames::EventBattleWords, EncounterIds());
        default: return {};
        }
    }

    void LoadAll()
    {
        ReloadIdLists();
        if (!s.file.Load(EVENT_PATH) || !s.file.doc.contains("events") || !s.file.doc["events"].is_array())
        {
            s.loaded = false;
            s.status = s.file.error.empty() ? "events.json has no \"events\" array" : s.file.error;
            return;
        }
        s.loaded = true;
        s.dirty = false;
        if (s.sel >= (int)Events().size()) s.sel = -1;
        s.status = "Loaded " + std::to_string(Events().size()) + " events";
    }

    // ==================================================================
    // 検証
    // ==================================================================
    void Validate(int index, std::vector<std::string>& err, std::vector<std::string>& warn)
    {
        const ojson& ev = Events()[index];
        std::string id = ev.value("id", std::string());
        if (id.empty()) err.push_back("id is empty");
        for (int i = 0; i < (int)Events().size(); i++)
            if (i != index && !id.empty() && Events()[i].value("id", std::string()) == id)
            { err.push_back("duplicate id: " + id); break; }

        int layer = ev.value("layer", 0);
        if (layer < 0 || layer > 3) err.push_back("layer must be 0-3");

        if (!ev.contains("choices") || !ev["choices"].is_array() || ev["choices"].empty())
        {
            err.push_back("no choices");
            return;
        }

        for (int c = 0; c < (int)ev["choices"].size(); c++)
        {
            const ojson& ch = ev["choices"][c];
            std::string w = "choice " + std::to_string(c);
            if (ch.value("label", std::string()).empty()) err.push_back(w + ": label is empty");
            if (!ch.contains("outcomes")) continue;

            int transitions = 0, pickers = 0;
            for (auto& o : ch["outcomes"])
            {
                std::string type = o.value("type", std::string());
                const OutcomeInfo* info = FindOutcome(type);
                if (!info) { err.push_back(w + ": unknown outcome " + type); continue; }
                if (info->transition) transitions++;
                if (info->picker) pickers++;

                std::string param = o.value("param", std::string());
                if (info->param != ParamKind::None && !param.empty())
                {
                    auto opts = ParamOptions(info->param);
                    if (std::find(opts.begin(), opts.end(), param) == opts.end())
                        err.push_back(w + ": unknown " + type + " param " + param);
                }
                if ((info->param == ParamKind::Card || info->param == ParamKind::Material) && param.empty())
                    err.push_back(w + ": " + type + " needs param");
                int chance = o.value("chance", 100);
                if (chance < 0 || chance > 100) err.push_back(w + ": chance must be 0-100");
            }
            if (transitions > 1) warn.push_back(w + u8": 画面が変わる結果が複数（chance を通った最初の1つだけ有効）");
            if (pickers > 1) warn.push_back(w + u8": 選ぶ画面の結果が複数（最初の1つだけ有効）");
            if (transitions > 0 && pickers > 0) warn.push_back(w + u8": 選ぶ画面と画面遷移が同じ選択肢にある");
        }
    }

    bool Save()
    {
        for (int i = 0; i < (int)Events().size(); i++)
        {
            std::vector<std::string> err, warn;
            Validate(i, err, warn);
            if (!err.empty())
            {
                s.sel = i;
                s.status = "Save blocked: fix the problems of " + Events()[i].value("id", std::string("?"));
                return false;
            }
        }
        if (!s.file.Save(EVENT_PATH, BACKUP_PATH)) { s.status = s.file.error; return false; }
        EventDataBase::Reload(EVENT_PATH);   // イベントは毎フレーム id から引き直しているので、そのまま読み直してよい
        s.dirty = false;
        s.status = "Saved (backup: events.json.bak)";
        return true;
    }

    std::string UniqueId(const std::string& base)
    {
        for (int n = 1;; n++)
        {
            std::string id = base + "_" + std::to_string(n);
            bool used = false;
            for (auto& e : Events()) if (e.value("id", std::string()) == id) { used = true; break; }
            if (!used) return id;
        }
    }
}

#endif
