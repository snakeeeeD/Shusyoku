#pragma once
// タイトルの3Dの舞台：戦闘と同じ盤面・カメラ・影の上に、主人公と敵が居る。落ちてきたカードを使うと、主人公がその通りに動く
#include <d3d11.h>
#include <deque>
#include <memory>
#include <vector>
#include "BattleStage.h"

class Renderer3D;
class Player;
class Enemy;
struct CardData;
struct TerrainDef;

class TitleStage
{
public:
    TitleStage();
    ~TitleStage();

    bool Init(ID3D11Device* device, ID3D11DeviceContext* context, int screenW, int screenH);
    void Update(float dt);
    void Draw();

    void UseCard(const CardData* d) { m_queue.push_back(d); }        // 順番に使う
    bool CanUse() const { return m_queue.size() < 3; }
    XMFLOAT2 HeroScreen() const;                                     // 主人公が画面のどこに居るか（カードが飛ぶ先）
    Renderer3D* Renderer() const { return m_r.get(); }

    // メニューを選んだ後の、主人公の動き
    void Leave();                                                    // カードの効果をやめ、敵も止まる
    void HeroReady(int dx, int dz);                                  // 剣を構える
    void HeroStrike(int dx, int dz);                                 // その向きへ振る
    void HeroWalkOff();                                              // 敵をよけて、画面の外へ歩いて行く
    void HideHero() { m_heroHidden = true; }

private:
    struct Foe { std::unique_ptr<Enemy> e; int col, row; float wait; float fall = 0.0f, vel = 0.0f; };   // wait＝次に跳ねるまで、fall＝上から落ちてくる高さ
    struct Trap { int col, row; const TerrainDef* def; float t; };
    struct Mark { int col, row; XMFLOAT4 color; float t; };          // 光るマス
    using Cell = std::pair<int, int>;

    static float CellX(int col);
    static float CellZ(int row);
    static bool InBoard(int c, int r);
    Foe* FoeAt(int c, int r);
    bool Free(int c, int r);
    void AddFoe(int col, int row, float height);
    void UpdateFoes(float dt);
    void HopFoe(Foe& f);
    void UpdateTraps(float dt);

    void UpdateCard(float dt);                                       // 使うカードを1枚ずつ進める
    void BeginCard();
    void Strike();
    bool InRange(const CardData& d, Cell from, Cell to, Cell aim) const;
    std::vector<Cell> Path(Cell from, const CardData& d, Foe* target, int maxSteps);
    void Walk(const std::vector<Cell>& path);
    void Kill(Foe& f, float delay);                                  // delay 秒後に倒す（連撃の最後の1発に合わせる）
    bool Doomed(const Foe& f) const;                                 // もう倒れることが決まっている
    void Light(int c, int r, const XMFLOAT4& col) { m_marks.push_back({ c, r, col, 0.0f }); }

    std::unique_ptr<Renderer3D> m_r;
    int m_w = 0, m_h = 0;
    BattleStage m_stage;
    BattleTheme m_theme{};
    std::unique_ptr<Player> m_hero;
    int m_col = 5, m_row = 3;
    std::vector<Foe> m_foes;
    std::vector<Trap> m_traps;
    std::vector<Mark> m_marks;
    struct Dying { Enemy* e; float delay; };
    std::vector<Dying> m_dying;
    float m_spawn = 2.0f;

    std::deque<const CardData*> m_queue;
    const CardData* m_card = nullptr;                                // 今使っているカード
    Cell m_aim{ 0, 0 };
    float m_busy = 0.0f;
    bool m_struck = false;
    bool m_leaving = false, m_heroHidden = false;
};
