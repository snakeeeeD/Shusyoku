#include "BattleTutorial.h"

namespace
{
    // 手順の表。増やす時は1行足す（初戦の決まった戦闘：自分 (4,3)・練習用の敵 (5,2)。斜めを攻撃するので (4,2) は安全で敵のとなり）
    const BattleTutorial::Step STEPS[] = {
        { L"赤い警告＝攻撃が当たる。移動カードで光っているマスへ逃げよう", CardType::Move, 4, 2, false },
        { L"アタックを掴んで、敵の上で離そう",           CardType::Attack, -1, -1, false },
        { L"使いたいカードを使ったら、ターン終了",       CardType::Status, -1, -1, true },   // ターン終了の手順は card を見ない（カードは自由）
    };
    constexpr int STEP_N = (int)(sizeof(STEPS) / sizeof(STEPS[0]));
}

void BattleTutorial::Start() { m_guide.Start(STEP_N); }

const BattleTutorial::Step* BattleTutorial::Current() const
{
    const int i = m_guide.Step();
    return (i >= 0 && i < STEP_N) ? &STEPS[i] : nullptr;
}

bool BattleTutorial::AllowsSelect(CardType t) const
{
    const Step* st = Current();
    if (!st || st->endTurn) return true;
    return !m_guide.ShowingOk() && t == st->card;
}

bool BattleTutorial::AllowsPlay(CardType t, int col, int row) const
{
    const Step* st = Current();
    if (!st || st->endTurn) return true;
    if (m_guide.ShowingOk() || t != st->card) return false;
    return st->col < 0 || (col == st->col && row == st->row);
}

bool BattleTutorial::AllowsEndTurn() const
{
    const Step* st = Current();
    return !st || (st->endTurn && !m_guide.ShowingOk());
}

void BattleTutorial::OnCardPlayed(CardType t)
{
    const Step* st = Current();
    if (st && !st->endTurn && t == st->card) m_guide.Pass();
}

void BattleTutorial::OnTurnEnded()
{
    const Step* st = Current();
    if (st && st->endTurn) m_guide.Pass();
}

void BattleTutorial::Draw(UiContext& ui, const std::vector<URect>& spots, bool dim,
    DirectX::XMFLOAT2 from, DirectX::XMFLOAT2 to, bool demo) const
{
    const Step* st = Current();
    if (!st) return;
    ActionGuide::Demo d;
    d.on = demo; d.from = from; d.to = to;
    d.ghost = !st->endTurn;   // カードを運ぶ手本（ターン終了はボタンを押すだけ）
    m_guide.Draw(ui, st->text, spots, dim, d, nullptr, nullptr, true);   // 窓は上だけ（下へ逃げると手札にかぶって押しにくい）
}
