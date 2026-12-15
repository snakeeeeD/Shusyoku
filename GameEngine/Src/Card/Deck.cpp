#include "Deck.h"
#include <cstdlib>   // rand

Deck::Deck() {}

void Deck::AddCard(const std::string& id)
{
    m_drawPile.push_back(id);
}

void Deck::AddCardRandom(const std::string& id)
{
    if (m_drawPile.empty()) { m_drawPile.push_back(id); return; }
    int idx = rand() % ((int)m_drawPile.size() + 1);   // 0~size のどこか
    m_drawPile.insert(m_drawPile.begin() + idx, id);
}

std::string Deck::DrawCard()
{
    // 山札が空なら捨て札をシャッフルして山札に戻す
    if (m_drawPile.empty())
    {
        if (m_discardPile.empty()) return ""; // 両方空なら何もなし
        Reset();
        m_reshuffled = true;   // 演出は BattleScene が拾う
    }

    std::string card = m_drawPile.back();
    m_drawPile.pop_back();
    if (m_reshuffled) m_drawnAfterReshuffle++;
    return card;
}

void Deck::DiscardCard(const std::string& id)
{
    m_discardPile.push_back(id);
}

void Deck::ExhaustCard(const std::string& id)
{
    m_exhaustPile.push_back(id);
}

void Deck::ShuffleDrawPile()
{
    std::random_device rd;
    std::mt19937 g(rd());
    std::shuffle(m_drawPile.begin(), m_drawPile.end(), g);
}

void Deck::Reset()
{
    m_drawPile = m_discardPile;
    m_discardPile.clear();
    ShuffleDrawPile();
}

std::string Deck::DrawSpecificCard(const std::string& id)
{
    // 山札から探す
    for (int i = (int)m_drawPile.size() - 1; i >= 0; i--)
    {
        if (m_drawPile[i] == id)
        {
            m_drawPile.erase(m_drawPile.begin() + i);
            return id;
        }
    }
    // 捨て札から探す
    for (int i = (int)m_discardPile.size() - 1; i >= 0; i--)
    {
        if (m_discardPile[i] == id)
        {
            m_discardPile.erase(m_discardPile.begin() + i);
            return id;
        }
    }
    return "";
}

std::string Deck::SalvageCard(const std::string& id)
{
    auto it = std::find(m_discardPile.begin(), m_discardPile.end(), id);
    if (it != m_discardPile.end())
    {
        m_discardPile.erase(it);
        return id;
    }
    return "";
}

// 灰からの再生：廃棄札から取り出す
std::string Deck::ReclaimCard(const std::string& id)
{
    auto it = std::find(m_exhaustPile.begin(), m_exhaustPile.end(), id);
    if (it != m_exhaustPile.end())
    {
        m_exhaustPile.erase(it);
        return id;
    }
    return "";
}
