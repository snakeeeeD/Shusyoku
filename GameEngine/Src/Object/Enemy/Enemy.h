#pragma once
#include "GameObject.h"
#include "GridMap.h"
#include "EnemyData.h"
#include "EnemyDataBase.h"
#include "EnemyAction.h"
#include "BuffManager.h"
#include "DamageFeedback.h"

// < --- Enemyクラス --- >
class Enemy : public GameObject
{
public:
	Enemy();
	void Init(const std::string& id);
	void Update(float deltaTime) override;
	void Draw3D(class Renderer3D* renderer) override;
	void DrawShadowCaster(class Renderer3D* renderer);   // 落ち影：立てた板で深さの絵に描く

	
	// ゲッター
	int GetHp() const override { return m_HP; }
	int GetMaxHp() const { return m_maxHP; }
	int GetBlock() const { return m_block; }
	int GetAimDx() const { return m_aimDx; }
	int GetAimDy() const { return m_aimDy; }
	float GetDrawZ() const { return m_drawZ; }   // 絵を手前にずらしている量（演出を絵に合わせる）
	XMFLOAT3 SpritePoint(float lx, float ly) const;   // 絵の中の点のワールド座標（lx＝真ん中から +x へ絵の幅の何割、ly＝足元から絵の高さの何割。板の傾きも入れる）
	XMFLOAT3 MouthWorld() const;                       // 口の位置（enemies.json の mouth。顔の向きに合わせて左右を反転）
	int GetActionIndex() const { return m_actionIndex; }
	int GetLastHitDamage() const { return m_lastHitDamage; }
	int GetLastHitCount()  const { return m_lastHitCount; }
	BuffManager& GetBuffManager() { return m_buffManager; }
	const std::string& GetTextureName() const { return m_textureName; }
	void SetTexture(const std::string& t) { m_textureName = t; }
	void AddOverlay(const std::string& t) { m_overlays.push_back(t); }   // 本体の上に重ねる絵（ボスの鎖など）
	bool RemoveOverlay(const std::string& t);                            // 外せたら true
	const std::string& GetId() const { return m_id; }
	const std::vector<std::pair<int, int>>& GetMovePath() const { return m_movePath; }

	bool DidDash() const { return m_didDash; }

	// セッター
	void SetHp(int hp) { m_HP = hp; }
	void SetActionIndex(int i) { m_actionIndex = i; }

	bool HasMoreActions() const { return m_actionIndex < (int)m_plannedActions.size(); }

	bool IsActionUnavoidable(int idx) const {
		return idx >= 0 && idx < (int)m_plannedActions.size()
			&& m_plannedActions[idx].target.unavoidable;
	}

	void TakeDamage(int damage, DamageFeel feel = DamageFeel::Hit);
	bool IsNextTo(const Enemy& o) const;   // 占めているマスのどれかが上下左右で隣か（連鎖雷）
	int  TakeShockPending() { int v = m_shockPending; m_shockPending = 0; return v; }   // 感電でためた、受けたダメージ（取り出すと0）
	void TakeDamageNoShock(int damage) { m_noShockSpread = true; TakeDamage(damage); m_noShockSpread = false; }   // 感電で伝わった分（ここから新しくは始めない）

	void DecideNextAction(int playerCol, int playerRow, int turn);               // 次の行動を決定
	void SetAwakenIntent();   // 予告を「覚醒」に差し替え（覚醒ターン用）
	const EnemyAction* GetNextAction() const
	{
		return m_plannedActions.empty() ? nullptr : &m_plannedActions[0];
	}
	const std::vector<EnemyAction>& GetPlannedActions() const { return m_plannedActions; }

	void MoveToward(int playerCol, int playerRow, class GridMap* gridMap, int steps = 1);
	void MoveAway(int playerCol, int playerRow, class GridMap* gridMap, int steps = 1);
	bool MoveDash(int playerCol, int playerRow, class GridMap* gridMap, int steps = 1);
	void MoveAlongPlanned(GridMap* gridMap);   // テレグラフ経路(m_plannedMovePath)どおりに動く
	void AlignToTarget(int playerCol, int playerRow, GridMap* gridMap, int steps);

	void MoveToCenter(GridMap* gridMap, int steps);

	void AddBlock(int amount);
	void ResetBlock();
	void ResetTurnSteps() { m_turnSteps = 0; }       // 敵のターンの始めに0へ
	int  TurnSteps() const { return m_turnSteps; }   // このターンに動いたマス数（凍傷）

	void PullPlayer(int playerCol, int playerRow, class GridMap* gridMap, class Player* player, int steps);
	void KnockbackPlayer(int playerCol, int playerRow, class GridMap* gridMap, class Player* player, int steps);

	bool IsBoss() const { return m_isBoss; }
	bool IsFrozen() const { return m_buffManager.HasBuff(BuffType::Freeze); }   // 凍結：この番は何もしない
	bool IsImmovable() const { return m_immovable; }
	void SetInvulnerable(bool v);
	bool IsInvulnerable() const { return m_buffManager.HasBuff(BuffType::Invincible); }
	bool IsInRange(int targetCol, int targetRow, int range, RangeType rangeType, int minRange = 0) const;

	void StartDeath();
	void UpdateDeath(float deltaTime);
	bool IsDying() const { return m_dying; }
	bool IsDeathFinished() const { return m_dying && m_deathTimer >= DEATH_DUR; }

	int ExecuteAction(int actionIdx, int playerCol, int playerRow,
		GridMap* gridMap, Player* player, std::vector<Enemy*>& enemies,
		int moveTargetCol = -1, int moveTargetRow = -1, bool* didAttack = nullptr);

	bool IsCellInTarget(int col, int row, const TargetSpec& tg) const;
	bool IsThreateningCell(int col, int row, const EnemyAction& a) const;
	std::vector<std::pair<int, int>> GetThreatCells(const EnemyAction& a, class GridMap* gridMap) const;

	const std::vector<std::pair<int, int>>& GetGridShape() const { return m_gridShape; }
	void ClearFootprint(GridMap* gridMap);
	void MarkFootprint(GridMap* gridMap);
	bool CanOccupy(GridMap* gridMap, int newCol, int newRow) const;
	int  MoveSteps(int base) const { return m_buffManager.GetFinalMoveRange(base); }   // 鈍化を引いた移動マス数（拘束なら0）。敵の移動はみんなこれを通す
	void CenterWorld(int col, int row, GridMap* gridMap, float& x, float& z) const;   // 形の中心のワールド座標

	void ApplyDifficulty(float hpMul, float dmgMul, int bonusActions);

	std::vector<std::pair<int, int>> PlannedMovePath(int targetCol, int targetRow, class GridMap* gridMap) const;
	std::vector<std::pair<int, int>> m_plannedMovePath;
	void SetPlannedMovePath(std::vector<std::pair<int, int>> p) { m_plannedMovePath = std::move(p); }
	const std::vector<std::pair<int, int>>& GetPlannedMovePath() const { return m_plannedMovePath; }

	bool hitsPlayer = false;   // 現在のプレイヤー位置を攻撃範囲に含む＝避けられていない
	DirectX::XMFLOAT4 hueColor{ 1, 1, 1, 1 };   // 敵ごとの識別色（マーカーのフチ用）
	int colorIndex = -1;   // 識別色の番号（出現時に決めて戦闘中は変えない）

	void SetAllyCount(int n) { m_allyCount = n; }
	void MarkJustSummoned() { m_justSummoned = true; }
	bool TakeJustSummoned() { bool v = m_justSummoned; m_justSummoned = false; return v; }
	std::vector<std::pair<std::string, int>> TakePendingSummons()
	{
		auto s = m_pendingSummons; m_pendingSummons.clear(); return s;
	}
	std::string TakePendingHatch() { auto s = m_pendingHatch; m_pendingHatch.clear(); return s; }   // 卵がかえる先（入れ替えは BattleScene）
	void StartShake(float sec, float amp);   // タメの間ぶるぶる震える（sec 秒かけてだんだん強く）
	void UpdateShake(float deltaTime);
	float ShakeOffset() const;               // 今の横の揺れ（ワールド）

	bool IsSnake() const { return m_isSnake; }
	const std::vector<std::pair<int, int>>& GetBodyCells() const { return m_bodyCells; }
	std::vector<std::pair<int, int>> VisualChain();   // 描画用の体の列（尾…頭）
	bool IsWeakPoint(int c, int r) const { return (c == gridCol && r == gridRow) || (c == m_weakCell.first && r == m_weakCell.second); }   // 頭＋光るウロコ
	const std::pair<int, int>& GetWeakCell() const { return m_weakCell; }
	void PickWeakCell(int playerCol, int playerRow);
	// 占有している全マス（蛇は頭＋体、多マス敵は形の全マス）
	std::vector<std::pair<int, int>> OccupiedCells() const
	{
		std::vector<std::pair<int, int>> v;
		if (IsSnake()) { v.push_back({ gridCol, gridRow }); for (auto& b : GetBodyCells()) v.push_back(b); }
		else for (auto& [dc, dr] : m_gridShape) v.push_back({ gridCol + dc, gridRow + dr });
		return v;
	}
	void InitSnake(GridMap* gridMap);
	void BindGrid(GridMap* gridMap, int cols, int rows) { m_grid = gridMap; m_gridCols = cols; m_gridRows = rows; }
	const std::vector<std::pair<int, int>>& SummonPlan() const { return m_summonPlan; }
	void ClearSummonPlan() { m_summonPlan.clear(); }
	void GrowCoil(GridMap* gridMap, int steps, class Player* player);
	void LungeTo(GridMap* gridMap);                                 // 予告した経路で首を伸ばす
	std::vector<std::pair<int, int>> LungePath(int aimCol, int aimRow) const;   // 経路を探す
	void RetractNeck(GridMap* gridMap);                             // 伸ばした首を戻す
	bool PushPlayerToCenter(GridMap* gridMap, class Player* player);
	bool OccupiesCell(int col, int row) const;
	enum class HitPart { None, Head, Body };                     // カードが当たった部位（蛇）
	void MarkHeadHit(bool h) { m_hitPart = h ? HitPart::Head : HitPart::Body; m_lastPart = m_hitPart; }
	void ReuseHitPart() { m_hitPart = m_lastPart; }              // 連撃の2発目以降も同じ部位
	void MarkWeakHit(int c, int r) { m_hitWeak = (c == m_weakCell.first && r == m_weakCell.second); }   // 光るウロコに当たったか
	bool ConsumeShed() { bool b = m_shedPending; m_shedPending = false; return b; }   // 脱皮した瞬間か（演出用）
	static constexpr int SHED_DAMAGE = 120;   // これだけカードで殴られると脱皮
	void ClearHitMark() { m_hitPart = HitPart::None; m_hitWeak = false; }   // 部位の印を消す（罠・起爆は部位に関係なし・脱皮にも数えない）
	void MarkHitCell(int c, int r) { m_hitCell = { c, r }; }      // カードが当たったマス
	const std::pair<int, int>& HitCell() const { return m_hitCell; }
	int ShedCount() const { return m_coilBonus / 2; }             // 脱皮した回数

	struct PendingCurse { std::string cardId, target; int count; };
	std::vector<PendingCurse>& PendingCurses() { return m_pendingCurses; }
	std::vector<Buff>& PendingPlayerBuffs() { return m_pendingPlayerBuffs; }

	// 範囲の中心マス（演出の着弾点に使う）。Self の時は渡した既定値を返す
	void GetAnchorCell(const EnemyAction& a, int defC, int defR, int& outC, int& outR) const { GetAnchorCell(a.target, defC, defR, outC, outR); }
	void GetAnchorCell(const TargetSpec& tg, int defC, int defR, int& outC, int& outR) const   // 範囲1つ分（追加の範囲にも使う）
	{
		if (tg.anchor == AnchorType::Player) { outC = m_lockC;      outR = m_lockR; }
		else if (tg.anchor == AnchorType::Fixed) { outC = tg.anchorCol; outR = tg.anchorRow; }
		else { outC = defC;         outR = defR; }
	}

	void FaceToward(float targetX);                 // プレイヤーの方を向く（画像は左向きが基準）
	XMFLOAT4 FacingUV() const { return m_faceRight ? XMFLOAT4(1, 0, -1, 1) : XMFLOAT4(0, 0, 1, 1); }

private:
	bool IsAdjacentTo(int playerCol, int playerRow);

	int m_HP;
	int m_maxHP;
	int m_block;
	bool m_isBoss;

	float m_drawZ = 0.4f;
	float m_mouthX = 0.3f, m_mouthY = 0.5f;

	int m_aimDx = 0, m_aimDy = 0;

	bool  m_dying = false;
	float m_deathTimer = 0.0f;
	static constexpr float DEATH_FLASH = 0.08f;      // とどめの瞬間、白く光る秒数
	static constexpr float DEATH_DISSOLVE = 0.65f;   // 焼けるように溶けて消える秒数
	static constexpr float DEATH_DUR = DEATH_FLASH + DEATH_DISSOLVE;
	float m_deathSeed = 0.0f;      // 溶ける模様を敵ごとに変える
	float m_emberTimer = 0.0f;     // 次の火の粉までの秒数
	void DrawDeath(Renderer3D* renderer);   // 倒れていく途中の絵（白く光る → 溶ける）

	float m_dmgScale = 1.0f;
	int   m_bonusActions = 0;
	int	  m_seqIndex = 0; 
	bool m_lastAttackWhiffed = false;   // 直前の攻撃が避けられた(空振り)か → afterDodge条件で使う
	int m_missStreak = 0;   // 連続で攻撃を外した回数（ブロックのみのターンは変化しない）

	int m_idleTurns = 0;
	int m_turnSteps = 0;   // このターンに動いたマス数（StepTo で数える。凍傷）
	int  m_shockPending = 0;       // 感電：受けたダメージ（BattleScene::UpdateShock が取り出して伝える）
	bool m_noShockSpread = false;  // 感電で伝わった分を受けている間は true（ためない）
	int m_lastDecideCol = -999, m_lastDecideRow = -999;
	int m_lockC = 0, m_lockR = 0;   // Playerアンカー：行動決定時のプレイヤー位置

	int m_lastHitDamage = 0;
	int m_lastHitCount = 1;

	std::string m_textureName;
	std::vector<std::string> m_overlays;
	std::string m_id;
	std::vector<EnemyAction> m_plannedActions;   // このターンの実行プラン（メイン＋サブ）
	int m_actionIndex = 0;

	bool m_immovable = false;

	bool ConditionMet(const EnemyAction& a, int playerCol, int playerRow, int turn) const;

	BuffManager m_buffManager;

	std::vector<std::pair<int, int>> m_gridShape;

	std::vector<std::pair<int, int>> m_movePath;   // このアクションで通過したマス（罠判定＋ダッシュのグライド用）
	bool m_didDash = false;                        // 直近の移動がダッシュか（グライド演出の判別）

	void DropTrail(GridMap* gridMap, int col, int row);   // EmberTrail中は通ったマスに炎
	void StepTo(GridMap* gridMap, int col, int row);      // 1マス動く（占有・残り火・通った道をまとめて）

	int  m_allyCount = 0;
	std::vector<int> m_actionUses;   // 行動ごとの使用回数（select.maxUses の判定用）
	bool m_justSummoned = false;
	std::vector<std::pair<std::string, int>> m_pendingSummons;
	std::string m_pendingHatch;
	float m_shakeTime = 0.0f, m_shakeDur = 0.0f, m_shakeAmp = 0.0f;   // ぶるぶる（経過・長さ・幅）



	bool m_isSnake = false;
	std::vector<std::pair<int, int>> m_bodyCells;   // 胴体（通った跡）
	std::pair<int, int> m_weakCell{ -1, -1 };       // 光るウロコ（殴ると頭と同じ2倍）
	bool m_hitWeak = false;
	std::pair<int, int> m_hitCell{ -1, -1 };
	int m_cardDamage = 0;                           // カードの攻撃で受けた累計（脱皮の判定）
	int m_coilBonus = 0;                            // 脱皮で増えた巻きつきの速さ
	bool m_shedPending = false;
	int m_neckLen = 0;                              // 伸ばしている首のマス数
	std::vector<std::pair<int, int>> m_lungePlan;   // 噛みつきの経路（予告の時に決める）
	std::vector<std::pair<int, int>> m_summonPlan;   // 生成位置（予告の時に決める）
	void PlanSummon(const EnemyAction& a);
	struct SnakeOp { bool push; std::pair<int, int> cell; };   // 1マス分の見た目の操作
	std::vector<SnakeOp> m_snakeOps;
	int m_opApplied = 0;
	std::vector<std::pair<int, int>> m_visualBase;
	void QueueSnakeOp(bool push, std::pair<int, int> cell);
	GridMap* m_grid = nullptr;                      // 経路探し用（InitSnakeで入れる）
	int m_turnsSinceLunge = 0;                      // 前の噛みつきからのターン数
	int m_gridCols = 0, m_gridRows = 0;             // 盤面の大きさ（渦の内側を数える）
	std::vector<std::pair<int, int>> m_spiral;      // 頭が辿る渦巻き
	int  m_spiralIdx = 0;
	bool m_coilComplete = false;
	HitPart m_hitPart = HitPart::None;
	HitPart m_lastPart = HitPart::None;
	bool m_coilReached = false;   // 中央（距離1以内）に到達したか

	std::vector<PendingCurse> m_pendingCurses;
	std::vector<Buff> m_pendingPlayerBuffs;   // ダメージ適用後に付与する状態異常

	bool m_faceRight = false;                       // true＝右向き（左向きの画像を左右反転）

	// ---- 行動の実行（EnemyAction.cpp）。1回の行動の状態を ActionRun にまとめて、効果の関数（EnemyEffect*.cpp）に渡す ----
	struct ActionRun
	{
		const EnemyAction& act;
		const TargetSpec& tg;
		int playerCol, playerRow;   // プレイヤーの位置
		int mtC, mtR;               // 動いて狙う先（デコイがあればデコイ）
		GridMap* gridMap;
		Player* player;
		std::vector<Enemy*>& enemies;
		bool* didAttack;
		int moveTargetCol;          // 呼ぶ側が渡した狙う先（-1＝プレイヤー）
		bool hitPlayer = false;     // プレイヤーに当たるか（動く前に決める）
		bool hitTarget = false;     // 狙う先に当たるか
		bool isAttack = false;      // ダメージのある行動か
		int damage = 0;             // 与えるダメージの合計
	};
	void DecideHit(ActionRun& r);
	void ApproachTarget(ActionRun& r);                          // EnemyMove.cpp
	void ApplyEffect(ActionRun& r, const Effect& e);            // 効果の呼び分け
	void PlayActionFx(ActionRun& r);
	void RecordAttackResult(ActionRun& r);
	void NudgeIfNotMoved(ActionRun& r);
	// 効果（EnemyEffect*.cpp）
	void EffectDamage(ActionRun& r, const Effect& e);      // Attack
	void EffectHeal(ActionRun& r, const Effect& e);        // Attack
	void EffectAddCard(ActionRun& r, const Effect& e);     // Attack
	void EffectBlock(ActionRun& r, const Effect& e);       // Guard
	void EffectBuff(ActionRun& r, const Effect& e);        // Guard（バフ・デバフ）
	void EffectMoveToward(ActionRun& r, const Effect& e);  // Move
	void EffectMoveAway(ActionRun& r, const Effect& e);    // Move
	void EffectCoil(ActionRun& r, const Effect& e);        // Move（大蛇）
	void EffectLunge(ActionRun& r, const Effect& e);       // Move（大蛇）
	void EffectRetract(ActionRun& r, const Effect& e);     // Move（大蛇）
	void EffectPull(ActionRun& r, const Effect& e);        // Player
	void EffectKnockback(ActionRun& r, const Effect& e);   // Player
	void EffectSummon(ActionRun& r, const Effect& e);      // Field
	void EffectHatch(ActionRun& r, const Effect& e);       // Field
	void EffectHazard(ActionRun& r, const Effect& e);      // Field
	static bool HasLunge(const EnemyAction& a);            // EnemyThreat.cpp：首を伸ばす行動か（AI・範囲・経路で使う）
};

