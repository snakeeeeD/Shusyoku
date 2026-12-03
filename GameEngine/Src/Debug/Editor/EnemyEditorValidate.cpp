#include "EnemyEditorInternal.h"

#ifdef _DEBUG

// 検証（errors は保存を止める / warnings は表示だけ）

namespace EnemyEditorDetail
{
    // ==================================================================
    // 検証（errors は保存を止める / warnings は表示だけ）
    // ==================================================================
    void CheckTarget(const ojson& t, const std::string& where, std::vector<std::string>& err)
    {
        if (!t.is_object()) return;
        std::string rt = t.value("rangeType", std::string("Adjacent"));
        if (!EnumNames::Contains(EnumNames::RangeTypes, rt)) err.push_back(where + ": unknown rangeType " + rt);
        if (t.contains("approach") && !EnumNames::Contains(EnumNames::Approaches, t.value("approach", std::string())))
            err.push_back(where + ": unknown approach " + t.value("approach", std::string()));
        if (t.contains("anchor") && !EnumNames::Contains(EnumNames::Anchors, t.value("anchor", std::string())))
            err.push_back(where + ": unknown anchor " + t.value("anchor", std::string()));
    }

    void Validate(int index, std::vector<std::string>& err, std::vector<std::string>& warn)
    {
        const ojson& en = Enemies()[index];
        std::string id = en.value("id", std::string());
        if (id.empty()) err.push_back("id is empty");
        for (int i = 0; i < (int)Enemies().size(); i++)
            if (i != index && !id.empty() && Enemies()[i].value("id", std::string()) == id)
            { err.push_back("duplicate id: " + id); break; }

        std::string tex = en.value("texture", std::string());
        if (!TextureManager::Get(tex)) warn.push_back("texture not loaded: " + tex + u8" (SceneManager の Load に追加が必要)");

        if (!en.contains("actions") || en["actions"].empty()) { err.push_back("no actions"); return; }

        int uncondChance = 0;
        const auto& fx = EffectIds();
        for (int a = 0; a < (int)en["actions"].size(); a++)
        {
            const ojson& act = en["actions"][a];
            std::string w = "action " + std::to_string(a);

            if (act.contains("target")) CheckTarget(act["target"], w, err);
            if (act.contains("extraTargets"))
                for (auto& t : act["extraTargets"]) CheckTarget(t, w + " extra", err);

            const ojson sel = act.value("select", ojson::object());
            std::string cond = sel.value("condition", std::string());
            if (!cond.empty() && !EnumNames::Contains(EnumNames::Conditions, cond)) err.push_back(w + ": unknown condition " + cond);
            if (cond.empty()) uncondChance += sel.value("chance", 100);

            for (const char* key : { "vfx", "selfVfx", "originVfx", "aroundVfx", "allyVfx", "summonVfx", "startVfx", "missVfx", "windupVfx", "areaVfx", "impactVfx", "hitVfx" })
            {
                std::string v = act.value(key, std::string());
                if (!v.empty() && std::find(fx.begin(), fx.end(), v) == fx.end())
                    err.push_back(w + ": unknown " + key + " " + v);
            }

            if (!act.contains("effects")) continue;
            for (auto& e : act["effects"])
            {
                std::string kind = e.value("kind", std::string("Damage"));
                EffectKind k;
                if (!EnumNames::TryParse(EnumNames::EffectKinds, kind, k)) { err.push_back(w + ": unknown kind " + kind); continue; }
                if (e.contains("applyTo") && !EnumNames::Contains(EnumNames::ApplyTos, e.value("applyTo", std::string())))
                    err.push_back(w + ": unknown applyTo " + e.value("applyTo", std::string()));

                std::string buff = e.value("buff", std::string());
                std::string sid = e.value("summonId", std::string());
                if ((k == EffectKind::Buff || k == EffectKind::Debuff) && !EnumNames::Contains(EnumNames::BuffTypes, buff))
                    err.push_back(w + ": unknown buff " + buff);
                if ((k == EffectKind::Summon || k == EffectKind::Hatch) && !FindEnemy(sid))
                    err.push_back(w + ": unknown summon enemy " + sid);
                if (k == EffectKind::AddCard)
                {
                    const auto& cards = CardIds();
                    if (std::find(cards.begin(), cards.end(), sid) == cards.end()) err.push_back(w + ": unknown card " + sid);
                    if (!buff.empty() && !EnumNames::Contains(EnumNames::AddCardDestinations, buff))
                        err.push_back(w + ": unknown destination " + buff);
                }
            }
        }
        if (uncondChance <= 0) warn.push_back("no unconditional action with chance > 0");
    }
}

#endif
