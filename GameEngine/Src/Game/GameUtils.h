#pragma once
#include "CardType.h"
#include "CardData.h"
#include "EnemyAction.h"
#include "BuffType.h"
#include "GridMap.h"
#include <string>
#include "TextConv.h"   // ToWString（UTF-8 → ワイド文字）

// 文字列からRangeTypeに変換
inline RangeType StringToRangeType(const std::string& str)
{
    if (str == "Adjacent") return RangeType::Adjacent;
    if (str == "Cross")    return RangeType::Cross;
    if (str == "Area")     return RangeType::Area;
    if (str == "Diamond")  return RangeType::Diamond;
    if (str == "Diagonal")  return RangeType::Diagonal;
    if (str == "DiagonalCross")  return RangeType::DiagonalCross;
    if (str == "Line")  return RangeType::Line;
    if (str == "Cone") return RangeType::Cone;
    if (str == "Square") return RangeType::Square;
    if (str == "Grid")   return RangeType::Grid;
    if (str == "Grid")   return RangeType::Grid;
    if (str == "Row")    return RangeType::Row;
    if (str == "Column") return RangeType::Column;
    if (str == "Knight") return RangeType::Knight;
    if (str == "RowSpan") return RangeType::RowSpan;
    return RangeType::None;
}

// 文字列からCardTypeに変換
inline CardType StringToCardType(const std::string& str)
{
    if (str == "Attack") return CardType::Attack;
    if (str == "Skill")  return CardType::Skill;
    if (str == "Move")   return CardType::Move;
    if (str == "Power")  return CardType::Power;
    if (str == "Status") return CardType::Status;
    if (str == "Curse")  return CardType::Curse;
    return CardType::Attack;
}

inline CardEffectType StringToCardEffectType(const std::string& str)
{
    if (str == "Damage")      return CardEffectType::Damage;
    if (str == "Block")       return CardEffectType::Block;
    if (str == "Draw")        return CardEffectType::Draw;
    if (str == "AddEnergy")   return CardEffectType::AddEnergy;
    if (str == "ApplyBuff")   return CardEffectType::ApplyBuff;
    if (str == "ApplyDebuff") return CardEffectType::ApplyDebuff;
    if (str == "Heal")        return CardEffectType::Heal;
    if (str == "CreateCard")  return CardEffectType::CreateCard;
    if (str == "Knockback")   return CardEffectType::Knockback;
    if (str == "Pull")        return CardEffectType::Pull;
    if (str == "Search")      return CardEffectType::Search;
    if (str == "Salvage")     return CardEffectType::Salvage;
    if (str == "PlaceTrap")   return CardEffectType::PlaceTrap;
    if (str == "PlaceTrapArea")  return CardEffectType::PlaceTrapArea;
    if (str == "Detonate")    return CardEffectType::Detonate;
    if (str == "RecallTraps") return CardEffectType::RecallTraps;
    if (str == "DetonateAt")  return CardEffectType::DetonateAt;
    if (str == "DetonateChain")  return CardEffectType::DetonateChain;
    if (str == "PlaceDecoy")  return CardEffectType::PlaceDecoy;
    if (str == "UpgradeHand") return CardEffectType::UpgradeHand;
    if (str == "Discard")     return CardEffectType::Discard;
    if (str == "Incinerate")  return CardEffectType::Incinerate;
    if (str == "DamageByCost") return CardEffectType::DamageByCost;
    if (str == "ByCardType")  return CardEffectType::ByCardType;
    if (str == "Reclaim")     return CardEffectType::Reclaim;
    if (str == "Transform")   return CardEffectType::Transform;
    if (str == "CreateRandom") return CardEffectType::CreateRandom;
    if (str == "Absorb")      return CardEffectType::Absorb;
    if (str == "Catalyst") return CardEffectType::Catalyst;
    if (str == "DrainPoison") return CardEffectType::DrainPoison;
    if (str == "PoisonBurst") return CardEffectType::PoisonBurst;
    if (str == "BlockDamage") return CardEffectType::BlockDamage;
    if (str == "Engrave")     return CardEffectType::Engrave;
    if (str == "EngraveArea") return CardEffectType::EngraveArea;
    if (str == "Judgement")   return CardEffectType::Judgement;
    if (str == "Miracle")     return CardEffectType::Miracle;
    if (str == "Purify")      return CardEffectType::Purify;
    if (str == "ClearFloors") return CardEffectType::ClearFloors;
    return CardEffectType::None;
}

inline BuffType StringToBuffType(const std::string& str)
{
    // バフ
    if (str == "AttackUp")    return BuffType::AttackUp;
    if (str == "RangeUp") return BuffType::RangeUp;
    if (str == "DefenseUp")   return BuffType::DefenseUp;
    if (str == "Barricade")   return BuffType::Barricade;
    if (str == "Thorns")      return BuffType::Thorns;
    if (str == "Momentum")    return BuffType::Momentum;
    if (str == "MoveUp")      return BuffType::MoveUp;
    if (str == "Charge")      return BuffType::Charge;
    if (str == "HitAndRun")   return BuffType::HitAndRun;
    if (str == "Reposition")  return BuffType::Reposition;
    // デバフ
    if (str == "AttackDown")  return BuffType::AttackDown;
    if (str == "Weak")        return BuffType::Weak;
    if (str == "DefenseDown") return BuffType::DefenseDown;
    if (str == "Frail")       return BuffType::Frail;
    if (str == "Vulnerable")  return BuffType::Vulnerable;
    if (str == "Root")        return BuffType::Root;
    if (str == "Slow")        return BuffType::Slow;
    if (str == "Burn")        return BuffType::Burn;
    if (str == "Poison")      return BuffType::Poison;

    if (str == "AttackUpTurn") return BuffType::AttackUpTurn;
    if (str == "AttackGrowth") return BuffType::AttackGrowth;
    if (str == "Frenzy") return BuffType::Frenzy;
    if (str == "NoxiousFumes") return BuffType::NoxiousFumes;
    if (str == "DrawPerTurn")  return BuffType::DrawPerTurn;
    if (str == "ToxicRhythm") return BuffType::ToxicRhythm;

    if (str == "MoveLock") return BuffType::MoveLock;
    if (str == "Riposte") return BuffType::Riposte;

    if (str == "KnifePower") return BuffType::KnifePower;
    if (str == "KnifeThrow") return BuffType::KnifeThrow;
    if (str == "CardBlock") return BuffType::CardBlock;
    if (str == "KnifeGen") return BuffType::KnifeGen;

    if (str == "LastStand") return BuffType::LastStand;
    if (str == "DeepStand") return BuffType::DeepStand;
    if (str == "EmberTrail")  return BuffType::EmberTrail;
    if (str == "Mire")        return BuffType::Mire;

    if (str == "GuardianVow") return BuffType::GuardianVow;
    if (str == "Cathedral")   return BuffType::Cathedral;
    if (str == "TrapPower")   return BuffType::TrapPower;
    if (str == "HalfCarry")   return BuffType::HalfCarry;
    if (str == "StandFirm")   return BuffType::StandFirm;
    if (str == "BloodThirst") return BuffType::BloodThirst;
    if (str == "Berserker")   return BuffType::Berserker;
    if (str == "BloodFlash")  return BuffType::BloodFlash;
    if (str == "BurnStrike")  return BuffType::BurnStrike;
    if (str == "BurnGuard")   return BuffType::BurnGuard;
    if (str == "AbsorbGuard") return BuffType::AbsorbGuard;
    if (str == "ColdAura") return BuffType::ColdAura;
    if (str == "Frostbite") return BuffType::Frostbite;
    if (str == "Shock") return BuffType::Shock;
    if (str == "Static") return BuffType::Static;
    if (str == "Thunderstorm") return BuffType::Thunderstorm;
    if (str == "Crystal") return BuffType::Crystal;
    if (str == "CrystalForge") return BuffType::CrystalForge;
    if (str == "ManaSurge") return BuffType::ManaSurge;
    if (str == "ManaSpring") return BuffType::ManaSpring;
    if (str == "Trinity") return BuffType::Trinity;
    if (str == "ChantGuard") return BuffType::ChantGuard;
    if (str == "LongChant") return BuffType::LongChant;
    if (str == "CrystalGlow") return BuffType::CrystalGlow;
    if (str == "Conduction") return BuffType::Conduction;
    if (str == "Freeze") return BuffType::Freeze;
    if (str == "DoubleChant") return BuffType::DoubleChant;
    if (str == "ChantHarvest") return BuffType::ChantHarvest;
    if (str == "Charging") return BuffType::Charging;
    if (str == "BurnBoost") return BuffType::BurnBoost;
    if (str == "HeatWave") return BuffType::HeatWave;
    if (str == "FireSpread") return BuffType::FireSpread;
    if (str == "AbsorbBoost") return BuffType::AbsorbBoost;
    if (str == "ShockHunter") return BuffType::ShockHunter;
    if (str == "ChantDraw") return BuffType::ChantDraw;
    if (str == "ChillWind") return BuffType::ChillWind;
    if (str == "CrystalMight") return BuffType::CrystalMight;
    if (str == "ManaFree") return BuffType::ManaFree;

    return BuffType::AttackUp;
}

inline ApproachType StringToApproach(const std::string& s)
{
    if (s == "Toward") return ApproachType::Toward;
    if (s == "Dash")   return ApproachType::Dash;
    if (s == "Align")  return ApproachType::Align;
    return ApproachType::None;
}

inline EffectKind StringToEffectKind(const std::string& s)
{
    if (s == "Block")      return EffectKind::Block;
    if (s == "Buff")       return EffectKind::Buff;
    if (s == "Debuff")     return EffectKind::Debuff;
    if (s == "MoveToward") return EffectKind::MoveToward;
    if (s == "MoveAway")   return EffectKind::MoveAway;
    if (s == "PullPlayer") return EffectKind::PullPlayer;
    if (s == "KnockbackPlayer") return EffectKind::KnockbackPlayer;
    if (s == "Summon")     return EffectKind::Summon;
    if (s == "Hatch")      return EffectKind::Hatch;
    if (s == "Hazard") return EffectKind::Hazard;
    if (s == "Heal") return EffectKind::Heal;
    if (s == "Coil") return EffectKind::Coil;
    if (s == "Lunge") return EffectKind::Lunge;
    if (s == "Retract") return EffectKind::Retract;
    if (s == "AddCard") return EffectKind::AddCard;
    return EffectKind::Damage;
}

inline ApplyTo StringToApplyTo(const std::string& s)
{
    if (s == "Self")   return ApplyTo::Self;
    if (s == "Allies") return ApplyTo::Allies;
    return ApplyTo::Player;
}