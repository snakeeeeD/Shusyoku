#pragma once
#include "CardData.h"
#include "Player.h"
#include "RelicManager.h"
#include "GameUtils.h"   // StringToBuffType
#include <algorithm>

// カード1枚の攻撃のダメージ（1発ぶん）。表示（CardVisual）と実際（CardExecutor）の両方がここを呼ぶ。
// 新しい上乗せ（バフ・レリック）を足すときは、ここだけに書く（表示と実際がずれないように）
namespace CardDamage
{
    // 攻撃UP 以外の上乗せ：信仰・移動マス数・失ったHP・背水（HP半分以下／1/4以下）・ナイフ
    inline int Flat(const CardData& d, const Player& p)
    {
        int v = 0;
        if (d.scaleByFaith) v += p.GetFeetFaith();                          // 聖なる刃：足もとの信仰
        v += p.GetMoved() * d.movedBonus;                                    // 移動マス数で増える
        int hp = p.GetHp(), mhp = p.GetMaxHp();
        v += (mhp - hp) * d.missingHpPct / 100;                              // 血刃：失ったHPの%
        v += p.GetExhaustCount() * d.perExhaust;                             // 灰燼撃：廃棄札1枚につき
        if (hp * 2 <= mhp) v += p.GetBuffManager().GetBuffValue(BuffType::LastStand);   // 背水：半分以下
        if (hp * 4 <= mhp) v += p.GetBuffManager().GetBuffValue(BuffType::DeepStand);   // 1/4以下
        if (std::find(d.tags.begin(), d.tags.end(), "Knife") != d.tags.end())
            v += p.GetBuffManager().GetBuffValue(BuffType::KnifePower) + RelicManager::SumValue("knifeBonus");   // 研ぎ師
        if (p.GetManaHp() >= 10) v += p.GetBuffManager().GetBuffValue(BuffType::ManaSurge);   // 満ちる魔力：魔力10以上
        v += p.Crystals() * d.crystalBonus;   // 結晶の槍
        v += p.Crystals() * p.GetBuffManager().GetBuffValue(BuffType::CrystalMight);   // 結晶の力
        return v;
    }

    // 1発のダメージ。baseValue＝元の値（罠の数を掛けた後など。ふつうは mainEffect.value）
    inline int Compute(const CardData& d, const Player& p, int baseValue)
    {
        if (d.manaDamage) baseValue = p.GetManaHp();   // 魔力の暴発：今の魔力が元の値（カードの数字にも出る）
        if (d.allHpMul > 0) baseValue = (std::max)(0, p.GetHp() - 1) * d.allHpMul;   // ビッグバン：払うHP×数（カードの数字にも出る）
        if (d.spendCrystals) baseValue *= p.Crystals();   // 結晶を砕く：結晶1つにつき value（カードの数字にも出る）
        return p.GetBuffManager().GetFinalAttack(baseValue) + Flat(d, p);
    }

    // 狙った敵が ifTargetBuff のどれかを持っているか（熱を吸う・解凍・砕氷で同じ）
    inline bool TargetMatches(const CardData& d, const BuffManager& t)
    {
        for (auto& s : d.ifTargetBuffs)
        {
            bool has = t.HasBuff(StringToBuffType(s));
            if (d.ifTargetAll && !has) return false;   // 水蒸気：1つでも無ければ外れ
            if (!d.ifTargetAll && has) return true;
        }
        return d.ifTargetAll && !d.ifTargetBuffs.empty();
    }

    // 敵の状態での上乗せだけ（砕氷：拘束の敵なら+8、雷神：感電の敵なら+10）
    inline int TargetBonus(const CardData& d, const BuffManager& t)
    {
        int v = (d.ifTargetBonus > 0 && TargetMatches(d, t)) ? d.ifTargetBonus : 0;
        if (!d.perTargetBuff.empty()) v += t.GetBuffValue(StringToBuffType(d.perTargetBuff)) * d.perTargetMul;   // 引火：やけど1につき
        return v;
    }

    // 狙った敵への1発：Compute ＋ 敵の状態での上乗せ。カードの数字の表示は敵が決まらないので Compute のまま
    inline int ForTarget(const CardData& d, const Player& p, int baseValue, const BuffManager& t)
    {
        int v = Compute(d, p, baseValue) + TargetBonus(d, t);
        if (t.HasBuff(BuffType::Shock)) v += p.GetBuffManager().GetBuffValue(BuffType::ShockHunter);   // 雷の化身
        return v;
    }
}
