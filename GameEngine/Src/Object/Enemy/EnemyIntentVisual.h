#pragma once
#include "EnemyAction.h"
#include "TerrainDataBase.h"
#include "BuffManager.h"
#include "TextureManager.h"
#include "SpriteRenderer.h"
#include "BuffInfo.h"
#include "GameUtils.h"

#include <DirectXMath.h>
#include <set>
#include <vector>
#include <utility>
#include "GpuTypes.h"   // TextureRef（画像の持ち手）

using namespace DirectX;

// 敵の行動予告の「見せ方」を1箇所に集約
class EnemyIntentVisual
{
public:
    // 予告に出す効果か
    // 予告に出す効果か（アイコンを出す）
    static bool ShouldShow(const Effect& e)
    {
        return e.value > 0 || !e.buff.empty()
            || e.kind == EffectKind::MoveToward
            || e.kind == EffectKind::MoveAway
            || e.kind == EffectKind::PullPlayer
            || e.kind == EffectKind::KnockbackPlayer
            || e.kind == EffectKind::AddCard;
    }

    // 数値を出す効果か
    static bool HasValue(const Effect& e)
    {
        if (e.kind == EffectKind::MoveToward || e.kind == EffectKind::MoveAway) return false;
        if (e.kind == EffectKind::AddCard) return e.value > 0;
        if (e.kind == EffectKind::Hazard) return e.duration > 0;
        return e.value > 0;
    }

    static XMFLOAT4 GetIconColor(const Effect& e)
    {
        switch (e.kind)
        {
        case EffectKind::Damage:          return XMFLOAT4(0.9f, 0.2f, 0.2f, 1.0f);
        case EffectKind::Block:           return XMFLOAT4(0.2f, 0.4f, 0.9f, 1.0f);
        case EffectKind::Buff:            return XMFLOAT4(1.0f, 0.8f, 0.0f, 1.0f);
        case EffectKind::Debuff:          return XMFLOAT4(0.6f, 0.0f, 0.8f, 1.0f);
        case EffectKind::MoveToward:
        case EffectKind::MoveAway:        return XMFLOAT4(0.2f, 0.8f, 0.3f, 1.0f);
        case EffectKind::PullPlayer:      return XMFLOAT4(0.2f, 0.8f, 0.3f, 1.0f);
        case EffectKind::KnockbackPlayer: return XMFLOAT4(0.2f, 0.8f, 0.3f, 1.0f);
        case EffectKind::Summon:          return XMFLOAT4(0.4f, 0.85f, 0.4f, 1.0f);
        case EffectKind::Hatch:           return XMFLOAT4(0.4f, 0.85f, 0.4f, 1.0f);
        case EffectKind::AddCard:         return XMFLOAT4(0.6f, 0.4f, 0.8f, 1.0f);
        default:                          return XMFLOAT4(0.5f, 0.5f, 0.5f, 1.0f);
        }
    }

    // プレイヤー側の被ダメ補正を表示に反映するための参照（毎フレーム設定）
    static inline const BuffManager* s_playerBuffs = nullptr;
    static void SetPlayerBuffs(const BuffManager* pb) { s_playerBuffs = pb; }

    // 呪い・目隠し：手札にある間は敵の予告を隠す（見た目の予告は全部ここを見る。敵の行動そのものは変えない）
    static inline bool s_hidden = false;
    static void SetHidden(bool h) { s_hidden = h; }
    static bool Hidden() { return s_hidden; }

    // Player::TakeDamage と同じ補正を表示用に適用
    static int ApplyIncoming(int dmg)
    {
        const BuffManager* pb = s_playerBuffs;
        if (!pb) return dmg;
        if (pb->HasBuff(BuffType::Vulnerable)) dmg = dmg * 150 / 100;
        if (int fr = pb->GetBuffValue(BuffType::Frenzy)) dmg = dmg * (100 + 50 * fr) / 100;
        if (pb->HasBuff(BuffType::Sanctuary)) dmg /= 2;   // 聖域：予告の数値も半分で見せる
        return dmg;
    }

    // バフ適用後の表示値
    static int GetDisplayValue(const Effect& e, const BuffManager& buffs)
    {
        if (e.kind == EffectKind::Damage) return ApplyIncoming(buffs.GetFinalAttack(e.value));
        if (e.kind == EffectKind::Block)  return buffs.GetFinalBlock(e.value);
        return e.value;
    }

    // アイコンの横に出す文字（連続攻撃は 5*3、床は残りターン）
    static std::wstring GetDisplayText(const Effect& e, const BuffManager& buffs)
    {
        if (e.kind == EffectKind::Hazard) return std::to_wstring(e.duration) + L"T";
        std::wstring s = std::to_wstring(GetDisplayValue(e, buffs));
        if (e.kind == EffectKind::Damage && e.hits > 1) s += L"*" + std::to_wstring(e.hits);
        return s;
    }

    // 説明文の {0} {1} ... を effects[i] のバフ適用後の値に差し替える
    static std::wstring GetActionText(const EnemyAction& a, const BuffManager& buffs)
    {
        if (s_hidden) return L"？？？";   // 目隠し中は行動の文字も伏せる
        std::wstring result = a.description;
        for (int i = 0; i < (int)a.effects.size(); i++)
        {
            std::wstring key = L"{" + std::to_wstring(i) + L"}";
            std::wstring val = std::to_wstring(GetDisplayValue(a.effects[i], buffs));
            size_t pos;
            while ((pos = result.find(key)) != std::wstring::npos)
                result.replace(pos, key.size(), val);
        }
        return result;
    }

    // 攻撃範囲/接近/必中を日本語に
    static std::wstring RangeText(const TargetSpec& tg) 
    {
        // 突進は「経路の直線」が脅威。rangeTypeは使われないので専用表記にする
        if (tg.approach == ApproachType::Dash) {
            std::wstring s = L"突進";
            if (tg.moveRange > 0) s += L" 最大" + std::to_wstring(tg.moveRange) + L"マス";
            if (tg.unavoidable) s += L" / 必中";
            return s;
        }

        std::wstring s;
        switch (tg.rangeType) {
        case RangeType::Adjacent: s = L"隣接"; break;
        case RangeType::Cross:         s = L"十字"; break;
        case RangeType::Area:          s = L"範囲"; break;
        case RangeType::Diamond:       s = L"ひし形"; break;
        case RangeType::DiagonalCross: s = L"八方"; break;
        case RangeType::Line:          s = L"直線"; break;
        case RangeType::Cone:          s = L"扇"; break;
        default:                       return L"";   // None
        }
        if (tg.range > 0) s += L" 射程" + std::to_wstring(tg.range);
        if (tg.approach == ApproachType::Toward) s += L" / 接近";
        if (tg.unavoidable) s += L" / 必中";
        return s;
    }

    // アイコン1個ぶんの説明（タイトル＋本文。本文は最大2行、区切りは\n）
    static void GetEffectDesc(const Effect& e, const EnemyAction& a, const BuffManager& buffs,
        std::wstring& title, std::wstring& body)
    {
        int v = GetDisplayValue(e, buffs);
        switch (e.kind)
        {
        case EffectKind::Damage:
            title = (e.hits > 1) ? L"連続攻撃" : L"攻撃";
            if (e.hits > 1)
                body = std::to_wstring(v) + L" ダメージ ×" + std::to_wstring(e.hits)
                + L"\n合計 " + std::to_wstring(v * e.hits) + L" ダメージ";
            else
                body = std::to_wstring(v) + L" ダメージ";
            { std::wstring r = RangeText(a.target); if (!r.empty()) body += L"\n範囲: " + r; }
            break;
        case EffectKind::Block:
            title = L"防御"; body = L"自身に " + std::to_wstring(v) + L" ブロック"; break;
        case EffectKind::Buff:
        {
            BuffType bt = StringToBuffType(e.buff);
            title = BuffInfo::Get(bt).name;
            body = L"自身: " + BuffInfo::GetDescription(bt, e.value);
            break;
        }
        case EffectKind::Debuff:
        {
            BuffType bt = StringToBuffType(e.buff);
            title = BuffInfo::Get(bt).name;
            body = L"プレイヤーに付与\n" + BuffInfo::GetDescription(bt, e.value);
            break;
        }
        case EffectKind::MoveToward:      title = L"接近"; body = std::to_wstring(e.value) + L" マス近づく"; break;
        case EffectKind::MoveAway:        title = L"後退"; body = std::to_wstring(e.value) + L" マス離れる"; break;
        case EffectKind::PullPlayer:      title = L"引き寄せ"; body = L"プレイヤーを " + std::to_wstring(e.value) + L" マス引き寄せる"; break;
        case EffectKind::KnockbackPlayer: title = L"突き飛ばし"; body = L"プレイヤーを " + std::to_wstring(e.value) + L" マス突き飛ばす"; break;
        case EffectKind::Summon:          title = L"召喚"; body = L"仲間を " + std::to_wstring(e.value) + L" 体呼ぶ"; break;
        case EffectKind::Hatch:           title = L"孵化"; body = L"次の行動で、その場で別の敵になる\n今のうちに壊せば出てこない"; break;
        case EffectKind::Coil:
            title = L"とぐろ";
            body = L"中央へ巻きつつ " + std::to_wstring(e.value) + L" マス伸びる\n体に押し込まれると轢かれる";
            break;
        case EffectKind::AddCard:
        {
            const wchar_t* where = (e.buff == "hand") ? L"手札" : (e.buff == "discard") ? L"捨て札" : L"山札";
            title = L"お邪魔生成";
            body = std::wstring(where) + L"に お邪魔カードを " + std::to_wstring(e.value) + L" 枚追加";
            break;
        }
        case EffectKind::Hazard:
        {
            const TerrainDef* def = TerrainDataBase::Get(e.buff.empty() ? "fire" : e.buff);
            title = def ? def->name : L"地形";
            body = L"マスに床を設置（" + std::to_wstring(e.duration) + L"ターン）\n踏むと効果を受ける";
            { std::wstring r = RangeText(a.target); if (!r.empty()) body += L"\n範囲: " + r; }
            break;
        }
        default: title = L""; body = L""; break;
        }
    }

    // 行動に含まれるキーワード（名前, 説明）を重複なく集める（カードのGetKeywords相当）
    static std::vector<std::pair<std::wstring, std::wstring>> GetKeywords(const EnemyAction& a)
    {
        std::vector<std::pair<std::wstring, std::wstring>> out;
        std::set<std::wstring> seen;
        auto push = [&](const std::wstring& n, const std::wstring& d) {
            if (n.empty() || seen.count(n)) return; seen.insert(n); out.push_back({ n, d });
            };

        const TargetSpec& tg = a.target;
        if (tg.approach == ApproachType::Dash)
            push(L"突進", L"狙った方向へ突っ込み、経路上のマスを攻撃する");
        if (tg.unavoidable)
            push(L"必中", L"位置に関係なく必ず命中する");

        for (auto& e : a.effects)
        {
            if ((e.kind == EffectKind::Buff || e.kind == EffectKind::Debuff) && !e.buff.empty())
            {
                BuffType bt = StringToBuffType(e.buff);
                push(BuffInfo::Get(bt).name, BuffInfo::GetDescription(bt, e.value));
            }
            switch (e.kind)
            {
            case EffectKind::Damage:          if (e.hits > 1) push(L"連撃", L"1回の行動で複数回ヒットする"); break;
            case EffectKind::PullPlayer:      push(L"引き寄せ", L"プレイヤーを敵の方へ引き寄せる"); break;
            case EffectKind::KnockbackPlayer: push(L"ノックバック", L"プレイヤーを突き飛ばす"); break;
            case EffectKind::Summon:          push(L"召喚", L"新たな敵を呼び出す"); break;
            case EffectKind::Hatch:           push(L"孵化", L"その場で別の敵になる"); break;
            case EffectKind::Coil:            push(L"とぐろ", L"体が伸び、通り道のプレイヤーを押し出す"); break;
            case EffectKind::AddCard:         push(L"お邪魔", L"デッキ・手札・捨て札にお邪魔カードを加えてくる"); break;
            default: break;
            }
        }
        return out;
    }

    // この行動はプレイヤーを害するか（危険表示の対象か）
    static bool IsHarmful(const EnemyAction& a)
    {
        for (auto& e : a.effects)
        {
            if (e.kind == EffectKind::Damage) return true;
            if (e.kind == EffectKind::Debuff && e.applyTo == ApplyTo::Player) return true;
        }
        return false;
    }

    // 範囲を見せる行動か（害はないが、生成位置は見せる）
    static bool ShowsRange(const EnemyAction& a)
    {
        if (IsHarmful(a)) return true;
        for (auto& e : a.effects) if (e.kind == EffectKind::Summon) return true;
        return false;
    }

    // この行動がプレイヤーに与えるダメージ合計（バフ適用後）
    static int GetTotalDamage(const EnemyAction& a, const BuffManager& buffs)
    {
        int sum = 0;
        for (auto& e : a.effects)
            if (e.kind == EffectKind::Damage)
                sum += ApplyIncoming(buffs.GetFinalAttack(e.value)) * (e.hits > 1 ? e.hits : 1);
        return sum;
    }

    static constexpr float ICON_SIZE = 18.0f;
    static constexpr float STEP = ICON_SIZE + 24.0f;

    // 効果 → アイコンのテクスチャ名（未用意なら空でフォールバック）
    static std::string GetIconTexture(const Effect& e)
    {
        switch (e.kind)
        {
        case EffectKind::Damage:            return (e.hits > 1) ? "intent_multihit" : "intent_attack";
        case EffectKind::Block:             return "intent_block";
        case EffectKind::Buff:              return "intent_buff";
        case EffectKind::Debuff:            return "intent_debuff";
        case EffectKind::MoveToward:
        case EffectKind::MoveAway:          return "intent_move";
        case EffectKind::PullPlayer:        return "intent_pull";
        case EffectKind::KnockbackPlayer:   return "intent_knockback";
        case EffectKind::Summon:            return "intent_summon";
        case EffectKind::Hatch:             return "intent_summon";
        case EffectKind::Coil:              return "intent_coil";
        case EffectKind::AddCard:           return "intent_curse";
        case EffectKind::Hazard:            return "intent_hazard";
        case EffectKind::Heal:              return "intent_heal";
        default:                            return "";
        }
    }

    // アイコン1つを描く（テクスチャがあれば絵、無ければ色付き四角）
    static void DrawIcon(SpriteRenderer* sr, TextureRef white,
        const Effect& e, float x, float y, float size)
    {
        auto tex = TextureManager::Get(GetIconTexture(e));
        if (tex)
        {
            sr->DrawSprite(tex, x, y, size, size, 0.0f, XMFLOAT4(1, 1, 1, 1));
        }
        else
        {
            sr->DrawSprite(white, x - 1.0f, y - 1.0f, size + 2.0f, size + 2.0f,
                0.0f, XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f));          // 枠
            sr->DrawSprite(white, x, y, size, size, 0.0f, GetIconColor(e));
        }
    }
};