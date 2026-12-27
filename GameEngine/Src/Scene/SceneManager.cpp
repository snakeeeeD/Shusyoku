#include "SceneManager.h"
#include "Clock.h"
#include "DebugLog.h"
#include <cstdlib>
#include <ctime>
#include "EffectDataBase.h"
#include "EnemyDataBase.h"
#include "CardDataBase.h"
#include "CharacterDataBase.h"
#include "CardVisual.h"
#include "CardTooltip.h"
#include "ItemTooltip.h"
#include "PlayerDataManager.h"
#include "EncounterDataBase.h"
#include "EditorHub.h" 
#include "RunDebug.h"
#include "TerrainDataBase.h"
#include "MaterialDataBase.h"
#include "RelicManager.h"
#include "UiWindow.h"
#include "Audio.h"
#include "Se.h"
#include "Hint.h"
#include "ScreenShake.h"
#include "HpBar.h"
#include "Settings.h"
#include "QuickPlay.h"
#include "QuickSelectScene.h"
#include "Glossary.h"
#include "Tutorials.h"
#include "GuideBox.h"
#include "CardConfirm.h"
#include "ForgeFx.h"
#include "CardGainFx.h"
#include "IconGainFx.h"
#include "RelicLabelFx.h"
#include "RemoveFx.h"
#include "CardChoices.h"
#define PL_MPEG_IMPLEMENTATION
#include "VideoClip.h"
#include "PerfStats.h"
#include "AssetPacks.h"
#include "RenderConfig.h"
#include "ScreenCapture.h"
#include "App.h"

#include <algorithm>
#include <cmath>

#include "External/imgui/imgui.h"


static std::string s_lastHoverKey;

SceneManager::SceneManager() : m_currentScene(nullptr)
{

}

SceneManager::~SceneManager()
{
	delete m_currentScene;
	delete m_textRenderer;
	delete m_uiSprite;
	TextureManager::Shutdown();
	Audio::Shutdown();
}

bool SceneManager::Init(const Gpu& gpu, int screenWidth, int screenHeight)
{
	m_gpu = gpu;
	m_screenWidth = screenWidth;
	m_screenHeight = screenHeight;

	// 起動ロゴを出すのに要る物だけ、先に用意する（残りはロゴを出しながら、1コマに1つずつ読む＝BootLoadSteps）
	TextureManager::Init(gpu);
	m_textRenderer = new TextRenderer();
	if (!m_textRenderer->Init(gpu))
		return false;

	m_uiSprite = new SpriteRenderer();
	m_uiSprite->Init(gpu, screenWidth, screenHeight);

	m_splash.Init();
	m_loadSteps = BootLoadSteps();
	return true;
}

// 行き先の場面に要る素材の束（ブラウザ版。名前は tools/web_build.py の PACKS）
//   束は boot → layer1 → event → layer2 → layer3 の順に届くので、後ろの束がそろえば前の束もそろっている
//   部屋（Field）はイベントの絵（event）も要る。2層からは layer2 が event より後ろなので、層の束だけ見ればよい
static std::string PackFor(SceneType type)
{
	if (type == SceneType::Title || type == SceneType::QuickSelect) return "boot";
	const int layer = std::clamp(PlayerDataManager::GetData().layer, 1, 3);
	if (layer == 1) return (type == SceneType::Field) ? "event" : "layer1";
	return "layer" + std::to_string(layer);
}

// 起動の読み込み。起動ロゴを出しながら1コマに1つずつ進める（ブラウザ版では、1コマで長く止まると「応答なし」になるため分けてある）
//   足す時は、使う物より後ろに1つ足す
std::vector<std::function<void()>> SceneManager::BootLoadSteps()
{
	return {
		[] {
			Audio::Init();
			srand((unsigned int)time(nullptr));   // ゲーム全体の乱数（rand：山札・報酬・敵など）の種。起動ごとに変える。決めるのはここだけ
		},
		[] {
			EnemyDataBase::Init();
			EncounterDataBase::Init();
		},
		[] { CardDataBase::Init(); CharacterDataBase::Load("Assets/Data/characters.json"); },
		[] {
			TerrainDataBase::Load("Assets/Data/terrains.json");
			Glossary::All();   // 用語集を読む（カードの説明の色付けにも使う）
			EffectDataBase::Load("Assets/Data/effects.json");
			MaterialDataBase::Load("Assets/Data/materials.json");
		},
		[] {
			RelicManager::Load("Assets/Data/relics.json");
			EventDataBase::Load("Assets/Data/events.json");
			QuickPlay::Load("Assets/Data/quickplay.json");
			PlayerDataManager::Init();
		},
		[] {
			Audio::SetMasterVolume(1.0f);
			Audio::SetBgmVolume(Settings::Get().bgmVolume);
			Audio::SetSeMasterVolume(Settings::Get().seVolume);

			Audio::SetBgmTrackVolume("Assets/Sound/bgm/Field1.mp3", 0.5f);
			Audio::SetBgmTrackVolume("Assets/Sound/bgm/Field2.mp3", 0.5f);
			Audio::SetBgmTrackVolume("Assets/Sound/bgm/Field3.mp3", 0.3f);
			Audio::SetSeVolume("Assets/Sound/se/hover.mp3", 0.4f);   // ホバーは控えめ
			Audio::SetSeVolume("Assets/Sound/se/click.mp3", 0.7f);
			Audio::SetSeVolume("Assets/Sound/se/hit.mp3", 1.0f);
			// 未設定は 1.0
		},
		// 画像（一覧は Assets/Data/textures.json。足す時はそこに1行）
		[] { TextureManager::LoadList("Assets/Data/textures.json"); },
		[] { RelicManager::LoadIcons(); },   // レリックのアイコン（relics.json の icon から）
		[this] {
			{ URect d = BarButtonRect(2); CardGainFx::SetDeckPos(d.x + d.w / 2.0f, d.y + d.h / 2.0f); }   // 手に入れたカードが飛ぶ先
			RemoveFx::Init(m_gpu);
		},
	};
}

// 起動ロゴの間：ロゴが出きったら読み込みを1つずつ進め、全部読めたら光らせて、暗転し終わったらタイトルへ
void SceneManager::UpdateBoot(float deltaTime)
{
	const bool loaded = m_loadNext >= m_loadSteps.size();
	if (!loaded && m_splash.ReadyToLoad()) m_loadSteps[m_loadNext++]();
	m_splash.Update(deltaTime, loaded);
	if (!m_splash.Finished()) return;

	m_booting = false;
	m_loadSteps.clear();
	DoChangeScene(SceneType::Title);
	m_fadeState = Fade::In;
	m_fadeAlpha = 1.0f;   // 真っ黒から明転
}

void SceneManager::ChangeScene(SceneType type)
{
	if (m_fadeState == Fade::Out) return;
	m_pendingScene = type;
	m_onBlack = nullptr;                      // 通常遷移はonBlackなし
	m_fadeState = Fade::Out;
}

void SceneManager::ChangeScene(SceneType type, std::function<void()> onBlack)
{
	CardTooltip::ClearHeld();
	if (m_fadeState == Fade::Out) return;
	m_pendingScene = type;
	m_onBlack = std::move(onBlack);
	m_fadeState = Fade::Out;
}
void SceneManager::DoChangeScene(SceneType type)
{
	Hint::Clear();
	m_map.Close();              // マップの窓から次のマスへ移ってきた
	m_cardReward.Close();       // 戦闘から暗いまま移ってきた、報酬の一覧とカード獲得の窓
	m_rewardList.Close();
	m_bossRelic.Close();
	RemoveFx::Clear();
	CardTooltip::ClearHeld();   // 暗転中に前のシーンが覚え直した説明も、ここで消す（次のシーンに残さない）

	m_event.Close(); m_rest.End();   // 前の部屋のイベント・休憩

	if (type == SceneType::Title)
	{
		QuickPlay::End();   // タイトルへ戻る時は必ず終了（本編の状態に戻す）
		m_deck.Close(); m_items.Close(); CardGainFx::Clear(); IconGainFx::Clear(); RelicLabelFx::Clear();   // 帯から開いた窓は閉じる（タイトルには帯が無く、閉じられなくなるため）
	}
	if (QuickPlay::Active() && type == SceneType::Field)
	{
		type = QuickPlay::NextScene();                // 「フィールドへ戻る」を次の戦闘・休憩・結果画面に読み替える
		if (type == SceneType::Field) QuickPlay::TakeRest();
	}
	else if (type == SceneType::Field)   // 戦闘の途中でやめていた：もう一度その戦闘へ
	{
		FieldMap::Ensure();
		if (FieldMap::ResumeBattle(m_nextBattle)) type = SceneType::Battle;
	}

	// 削除前に必要な情報を取得
	FieldMap::Battle battle;
	bool resultCleared = false;
	if (type == SceneType::Result)
	{
		std::string causeEnemy;
		int hpLeft = PlayerDataManager::GetData().hp;
		if (auto battle = dynamic_cast<BattleScene*>(m_currentScene))
		{
			resultCleared = (battle->GetBattleResult() == BattleResult::Win);
			hpLeft = battle->GetPlayerHp();
			causeEnemy = battle->GetEnemyId();
		}
		auto& pd = PlayerDataManager::GetData();
		std::string deckStr, relicStr;
		for (auto& c : pd.deck) { if (!deckStr.empty())  deckStr += ","; deckStr += c; }
		for (auto& r : pd.relics) { if (!relicStr.empty()) relicStr += ","; relicStr += r; }
		Telemetry::Instance().Log("run_end", {
			{"result", resultCleared ? "clear" : "gameover"},
			{"layer",  pd.layer},
			{"node",   pd.fieldSteps},
			{"hpLeft", hpLeft},
			{"maxHp",  pd.maxHp},
			{"cause",  causeEnemy},
			{"sec",    Telemetry::Instance().RunSeconds()},
			{"deckSize", (int)pd.deck.size()},   // ← 平均デッキ枚数（健康診断）
			{"gold",     pd.gold},               // ← 経済（将来用・安価）
			{"deck",     deckStr},               // ← 最終デッキ全体（アーキタイプ分析）
			{"relics",   relicStr},              // ← 最終レリック（レリック×勝率）
			});
		Telemetry::Instance().Upload(true);   // ← 非同期でこのセッションを送信
		PlayerDataManager::DeleteSave();   // ランを終えたらセーブ削除
	}
	if (type == SceneType::Battle)
	{
		if (QuickPlay::Active()) QuickPlay::TakeBattle(battle.enemyId, battle.category);
		else battle = m_nextBattle;
	}

	// 古いシーンを削除
	delete m_currentScene;
	m_currentScene = nullptr;
	m_currentType = type;

	// テレメトリ: シーン・現在地を更新して入場を記録
	{
		auto& pd = PlayerDataManager::GetData();
		Telemetry::Instance().SetLocation(pd.layer, pd.fieldSteps);
		Telemetry::Instance().SetScene(SceneName(type));
		Telemetry::Instance().Log("scene_enter", { {"hp", pd.hp} });
	}

	// 新しいシーンを作成
	switch (type)
	{
		case SceneType::Title:
		{
			auto scene = new TitleScene();
			scene->onChangeScene = [this](SceneType type) {ChangeScene(type); };
			m_currentScene = scene;
			scene->onChangeSceneNow = [this](SceneType t, std::function<void()> fn) { ChangeScene(t, std::move(fn)); m_fadeAlpha = 1.0f; };   // もう真っ黒：暗くする所を飛ばす
			scene->onOpenSettings = [this](const URect& from) { m_settings.Open(false, from, true); };   // タイトル画面では「タイトルに戻る」なし
			scene->onQuit = []() { App::RequestQuit(); };
			break;
		}
		case SceneType::Battle:
		{
			auto scene = new BattleScene();
			if (!battle.enemyId.empty()) scene->SetEnemyId(battle.enemyId);
			scene->SetBattleSeed(battle.seed);
			scene->SetOverflow(battle.overflow);
			scene->SetCategory(battle.category);
			scene->SetTier(battle.tier);

			scene->onChangeScene = [this](SceneType type) { ChangeScene(type); };
			const bool boss = (battle.category == EncCategory::Boss);
			scene->onRewards = [this, boss]() {
				m_rewardList.Open(true);
				if (boss) Audio::PlayBGM("Assets/Sound/bgm/boss_win.mp3");   // ボスの勝利の曲（フィールドへ移るまで）
				};
			m_currentScene = scene;
			break;
		}
		case SceneType::Field:
		{
			auto scene = new RoomScene();
			scene->onProceed = [this]() { Proceed(); };
			m_currentScene = scene;
			break;
		}
		case SceneType::Shop:
		{
			auto scene = new ShopScene();
			scene->onProceed = [this]() { Proceed(); };
			m_currentScene = scene;
			break;
		}
		case SceneType::Result:
		{
			auto scene = new ResultScene();
			scene->SetCleared(resultCleared);
			scene->onChangeScene = [this](SceneType t) { ChangeScene(t); };
			m_currentScene = scene;
			scene->onChangeSceneBlack = [this](SceneType t, std::function<void()> fn) { ChangeScene(t, std::move(fn)); };
			break;
		}
		case SceneType::QuickSelect:
		{
			auto scene = new QuickSelectScene();
			scene->onChangeScene = [this](SceneType t) { ChangeScene(t); };
			m_currentScene = scene;
			break;
		}
		
	}


	if (m_currentScene)
	{
		m_currentScene->Init(m_gpu, m_screenWidth, m_screenHeight);
	}

	switch (type)
	{
	case SceneType::Title:
	case SceneType::QuickSelect: Audio::PlayBGM("Assets/Sound/bgm/Title.mp3"); break;   // クイックは、切った曲を鳴らし直す
	case SceneType::Battle:
		if (battle.category == EncCategory::Boss) Audio::PlayBGM("Assets/Sound/bgm/boss.mp3");
		else PlayGeneralBGM();
		break;
	case SceneType::Field:
	case SceneType::Shop:
	case SceneType::Result:
		PlayGeneralBGM();
		break;
	default: break;
	}

	// 初めての画面のチュートリアル（1回だけ。中身は Tutorials.h）
	if (type == SceneType::Field)      EnterRoom();
	if (type == SceneType::Shop)       ShowTutorialOnce(TutorialId::Shop);
}

void SceneManager::Draw()
{
	if (m_booting)   // 起動ロゴ
	{
		m_splash.Draw(m_uiSprite, m_textRenderer);
		PerfStats::Draw(m_uiSprite, m_textRenderer);
		return;
	}
	if (auto room = dynamic_cast<RoomScene*>(m_currentScene)) room->SetIdle(!AnyModalOpen());
	UiContext ui = Ui();
	if (m_currentScene) m_currentScene->Draw();
	const bool covered = m_map.IsOpen() || m_items.IsInventory() || m_deck.IsOpen();   // 帯の窓が、後ろの窓を隠している
	if (covered) DrawBehindPanels(ui, true);
	if (m_items.IsInventory()) m_items.Draw(ui, CanCraft());
	if (m_map.IsOpen()) { const wchar_t* why = TravelBlock(); m_map.Draw(ui, !why, why); }
	bool fading = (m_fadeState != Fade::None);
	if (HasTopBar()) DrawOverlay();   // 暗転中も描く（消すと、暗くなる前に帯だけ消えて見える。暗幕は最後に上から掛かる）
	if (!covered) DrawBehindPanels(ui, false);
	if (m_items.IsCraft()) m_items.Draw(ui, true);
	if (!Popping() && (covered || m_items.IsCraft())) DrawBackButton();
	if (m_craftFxTimer > 0.0f) DrawCraftFx();  
	if (HasTopBar()) { DrawRelicBar(); if (!fading) DrawBarTips(); }
	if (auto b = dynamic_cast<BattleScene*>(m_currentScene)) b->DrawTopEffects();   // UI・帯より上の演出（まるのみの顎）と、その上の GAME OVER
	if (!m_tutorial.Active() && !fading && !BattleTutorialActive()) GuideBox::DrawHint(ui);
	if (auto b = dynamic_cast<BattleScene*>(m_currentScene))
		if (!fading) b->DrawTutorial(ui);   // 初戦・カメラ操作のチュートリアル（言われた操作をすると進む）
	if (m_settings.IsOpen()) m_settings.Draw(ui);
	if (m_glossary.IsOpen()) m_glossary.Draw(ui);

	if (m_tutorial.IsOpen()) m_tutorial.Draw(ui, TutorialSpot(m_tutorial.Current()));
	if (m_craftTut.Active()) m_craftTut.Draw(ui, CraftTutorialSpots(), CraftTutorialSpots(true));   // 合成のチュートリアル（一番手前）

	if (!TooltipBlocked()) CardTooltip::EndFrame(m_uiSprite, m_textRenderer, TextureManager::Get("white"));   // 説明を残す
	else CardTooltip::ClearHeld();
	CardConfirm::Draw(m_uiSprite, m_textRenderer, TextureManager::Get("white"), m_uiInput.GetMousePos(),
		m_screenWidth, m_screenHeight);   // 強化・削除の確認（一番手前）

	RemoveFx::Draw(m_uiSprite, m_textRenderer, (float)m_screenWidth, (float)m_screenHeight, m_uiTime);   // 削除されるカード
	IconGainFx::Draw(m_uiSprite);                             // 帯へ飛ぶ報酬のアイコン
	CardGainFx::Draw(m_uiSprite, m_textRenderer, m_uiTime);   // デッキへ飛ぶカード（帯・窓より上）

	if (m_fadeAlpha > 0.0f)
	{
		m_uiSprite->Begin();
		m_uiSprite->DrawSprite(TextureManager::Get("white"), 0, 0,
			(float)m_screenWidth, (float)m_screenHeight, 0.0f, XMFLOAT4(0, 0, 0, m_fadeAlpha));
		m_uiSprite->End();
	}
	if (m_packWait)   // 素材の束を待っている（真っ黒の真ん中に）
	{
		m_textRenderer->Begin();
		m_textRenderer->DrawTextCentered(L"読み込み中…", LOGICAL_WIDTH / 2.0f, 0.0f, (float)LOGICAL_WIDTH,
			22.0f, Rgba(0.75f, 0.75f, 0.75f), (float)LOGICAL_HEIGHT);   // 文字は論理座標（1280x720）
		m_textRenderer->End();
	}
	EditorHub::DrawGameOverlay(m_uiSprite, m_textRenderer);   // エディタのプレビュー（Release では何もしない）
	PerfStats::Draw(m_uiSprite, m_textRenderer);              // 重さの計測（F3。一番手前）
}

// イベント・報酬・休憩の窓（今出ている物だけ）。covered＝帯から開いた窓の後ろ：マウスに反応させない
void SceneManager::DrawBehindPanels(UiContext& ui, bool covered)
{
	m_uiInput.SetAway(covered);
	if (m_rest.IsShown()) m_rest.Draw(ui);
	if (m_event.IsOpen()) m_event.Draw(ui);   // 休憩中に試しに開いた時は、休憩の手前
	if (!m_items.IsCraft())
	{
		if (m_rewardList.IsOpen()) m_rewardList.Draw(ui);
		if (m_cardReward.IsOpen()) m_cardReward.Draw(ui);
		if (m_bossRelic.IsOpen()) m_bossRelic.Draw(ui);
	}
	m_uiInput.SetAway(false);
}

void SceneManager::DrawOverlay()
{
	TextureRef white = TextureManager::Get("white");
	int deckCount = (int)PlayerDataManager::GetData().deck.size() - CardGainFx::Pending();

	// === スプライト ===
	m_uiSprite->Begin();

	if (m_deck.IsOpen()) { UiContext ui = Ui(); m_deck.DrawGrid(ui); }   // 暗幕・一覧（帯より先に）

	const float bs = UiContext::BarScale();   // 帯の中身の倍率（指の時 1.5）
	// 帯：窓と同じ質感（上と左右の枠は画面外に逃がし、下の縁だけ見せる）＋下端の金のライン
	UiWindow::Draw(m_uiSprite, white, -16.0f, -16.0f, (float)m_screenWidth + 32.0f, UiContext::BarH() + 16.0f);
	m_uiSprite->DrawSprite(white, 0.0f, UiContext::BarH() - 2.0f, (float)m_screenWidth, 2.0f, 0.0f, XMFLOAT4(0.85f, 0.7f, 0.3f, 0.8f));

	// 数値欄（HP / Steps / Layer / G）：暗いくぼみ＋左端にその数値の色の印
	const XMFLOAT4 statCol[] = { { 1.0f, 0.5f, 0.5f, 1 }, { 0.6f, 0.9f, 0.6f, 1 }, { 0.75f, 0.8f, 1.0f, 1 }, { 1.0f, 0.9f, 0.3f, 1 } };
	for (int i = 0; i < 4; i++)
	{
		URect r = BarStatRect(i);
		m_uiSprite->DrawSprite(white, r.x, r.y, r.w, r.h, 0.0f, XMFLOAT4(0, 0, 0, 0.35f));
		m_uiSprite->DrawSprite(white, r.x, r.y, 3.0f * bs, r.h, 0.0f, statCol[i]);
	}

	// 数値欄のアイコン（白い画像を欄の色で染める）
	const char* statIcon[] = { "icon_hp", "icon_steps", "icon_layer", "icon_gold" };
	for (int i = 0; i < 4; i++)
		if (statIcon[i])
			if (auto tex = TextureManager::Get(statIcon[i]))
			{
				URect r = BarStatRect(i);
				m_uiSprite->DrawSprite(tex, r.x + 8.0f * bs, r.y + 3.0f * bs, 22.0f * bs, 22.0f * bs, 0.0f, statCol[i]);
			}

	URect ib = Lifted(BarButtonRect(1)), db = Lifted(BarButtonRect(2));
	auto scaled = [](const URect& r, float s) { return URect{ r.x - r.w * (s - 1.0f) / 2.0f, r.y - r.h * (s - 1.0f) / 2.0f, r.w * s, r.h * s }; };
	ib = scaled(ib, IconGainFx::Scale(IconGainFx::To::Items));   // 素材が入ると弾む
	db = scaled(db, CardGainFx::DeckScale());                     // カードが入ると弾む
	m_uiSprite->DrawSprite(TextureManager::Get("ui_items"), ib.x, ib.y, ib.w, ib.h, 0.0f, XMFLOAT4(1, 1, 1, 1));
	m_uiSprite->DrawSprite(TextureManager::Get("ui_deck"), db.x, db.y, db.w, db.h, 0.0f, XMFLOAT4(1, 1, 1, 1));   // デッキボタン
	m_uiSprite->DrawSprite(TextureManager::Get("particle"),
		db.x + db.w - 24.0f * bs, db.y + db.h - 22.0f * bs, 24.0f * bs, 24.0f * bs, 0.0f, XMFLOAT4(0.10f, 0.09f, 0.13f, 1.0f));

	{   // Mapボタン：小さな正方形＋地図のアイコン（フィールドでも出す）
		URect mbBase = BarButtonRect(0), mb = Lifted(mbBase);
		UiWindow::Button(m_uiSprite, white, mb.x, mb.y, mb.w, mb.h, XMFLOAT4(0.22f, 0.22f, 0.3f, 1));   // ホバーは浮くだけ（色は変えない）
		m_uiSprite->DrawSprite(TextureManager::Get("icon_map"), mb.x + (mb.w - 24.0f * bs) / 2.0f, mb.y + 3.0f * bs, 24.0f * bs, 24.0f * bs,
			0.0f, XMFLOAT4(0.95f, 0.88f, 0.7f, 1));   // 羊皮紙の色
	}

	{
		URect g = Lifted(BarGearRect());
		UiWindow::Button(m_uiSprite, white, g.x, g.y, g.w, g.h, XMFLOAT4(0.22f, 0.22f, 0.3f, 1));   // ホバーは浮くだけ（色は変えない）
	}

	m_uiSprite->End();

	// === テキスト ===
	m_textRenderer->Begin();
	// 数値をアイコンの右側の中央に
	auto statText = [&](int i, const wchar_t* s, Rgba c) {
		URect r = BarStatRect(i);
		float left = r.x + 32.0f * bs;
		m_textRenderer->DrawOutlinedTextCentered(s, left + (r.x + r.w - left) / 2.0f, r.y, r.x + r.w - left, r.h,
			16.0f * bs, c, Rgba(0, 0, 0), 1.5f);
		};
	{
		URect db2 = Lifted(BarButtonRect(2));
		wchar_t t[16]; std::swprintf(t, std::size(t), L"%d", deckCount);
		m_textRenderer->DrawOutlinedText(t, db2.x + db2.w - 18.0f * bs, db2.y + db2.h - 20.0f * bs, 17.0f * bs,
			Rgba(1, 1, 1), Rgba(0, 0, 0), 2.0f);
	}

	{
		URect g = Lifted(BarGearRect());
		m_textRenderer->DrawTextCentered(L"設定", g.x + g.w / 2.0f, g.y, g.w, 16.0f * bs, Rgba(1, 1, 1), g.h);
	}

	
	wchar_t gbuf[32];
	std::swprintf(gbuf, std::size(gbuf), L"%d", (std::max)(0, PlayerDataManager::GetData().gold - IconGainFx::PendingGold()));   // 飛んでいる間は増やさない
	statText(3, gbuf, Rgba(1, 0.9f, 0.3f));          // ゴールド

	auto& pd = PlayerDataManager::GetData();
	int hp = pd.hp, mhp = pd.maxHp;
	if (auto battle = dynamic_cast<BattleScene*>(m_currentScene); battle && battle->GetBattleResult() != BattleResult::Win)   // バトル中は生HP（勝った後は、報酬で変わるのでセーブ側）
	{
		hp = battle->GetPlayerHp(); mhp = battle->GetPlayerMaxHp();
	}

	wchar_t hbuf[48];
	std::swprintf(hbuf, std::size(hbuf), L"%d/%d", hp, mhp);
	statText(0, hbuf, Rgba(1.0f, 0.5f, 0.5f));       // HP

	wchar_t sbuf[48];
	std::swprintf(sbuf, std::size(sbuf), L"%d", pd.fieldSteps);
	statText(1, sbuf, Rgba(0.6f, 0.9f, 0.6f));       // Steps

	wchar_t lbuf[32]; std::swprintf(lbuf, std::size(lbuf), L"%d/3", pd.layer);
	statText(2, lbuf, Rgba(0.75f, 0.8f, 1.0f));      // Layer

	m_textRenderer->End();

	if (m_deck.IsOpen()) { UiContext ui = Ui(); m_deck.DrawTop(ui, m_craftFxTimer <= 0.0f); }   // 拡大表示・説明（一番手前。強化の演出中は説明なし）
}


void SceneManager::DrawImGui()
{
	if (m_booting) return;   // 起動ロゴの間は、まだ読み込んでいない物がある
#ifdef _DEBUG

	// イベントエディタの「Save & Open in Game」：今の画面の上に開く（報酬の窓などと重なる間は待つ）
	std::string editorEvent;
	const bool canPreview = HasTopBar() && m_currentType != SceneType::Result && m_fadeState == Fade::None
		&& !m_rewardList.IsOpen() && !m_cardReward.IsOpen() && !m_bossRelic.IsOpen();
	if (canPreview && EditorHub::ConsumeOpenEvent(editorEvent))
	{
		m_map.Close();
		m_event.Open(editorEvent, true);
	}

	ImGui::Begin("Debug");
	if (ImGui::BeginTabBar("DebugTabs"))
	{
		if (ImGui::BeginTabItem("Global"))
		{
			int gold = PlayerDataManager::GetData().gold;
			if (ImGui::InputInt("Gold", &gold))
			{
				PlayerDataManager::GetData().gold = gold;
				PlayerDataManager::Save();
			}
			ImGui::Checkbox(u8"録画用：説明とターン表示を隠す", &CardTooltip::s_debugHide);   // カード・敵・マスの説明
			ImGui::Checkbox(u8"イベント：絵を額縁で見せる（A案）", &EventPanel::s_framed);

			auto& pd = PlayerDataManager::GetData();
			float mv = pd.masterVolume, bv = pd.bgmVolume;
			if (ImGui::SliderFloat("Master", &mv, 0.0f, 1.0f)) { pd.masterVolume = mv; Audio::SetMasterVolume(mv); PlayerDataManager::Save(); }
			if (ImGui::SliderFloat("BGM", &bv, 0.0f, 1.0f)) { pd.bgmVolume = bv;    Audio::SetBgmVolume(bv);    PlayerDataManager::Save(); }

			ImGui::Separator();
			{
				// チェックON=チュートリアルを表示する（＝各フラグを未表示に戻す）
				bool showTut = !(pd.tutorialField && pd.tutorialBattle && pd.tutorialCardSelect
					&& pd.tutorialShop && pd.tutorialRest && pd.tutorialCraft && pd.tutorialCamera);
				if (ImGui::Checkbox("Show Tutorials", &showTut))
				{
					bool seen = !showTut;   // 表示する→フラグfalse / 出さない→true
					pd.tutorialField = pd.tutorialBattle = pd.tutorialCardSelect =
						pd.tutorialShop = pd.tutorialRest = pd.tutorialCraft = pd.tutorialCamera = seen;
					if (showTut) pd.seenHints.clear();   // ON：ヒントを未読に戻す
					else Hint::MarkAllSeen();            // OFF：ヒントも全部既読に（録画などで出したくない時）
					PlayerDataManager::Save();
				}

				EditorHub::DrawMenu();

			}

						if (ImGui::CollapsingHeader("Relics"))
			{
				auto ids = RelicManager::AllIds();
				std::sort(ids.begin(), ids.end());     // アルファベット順
				if (ImGui::Button("Add ALL"))
					for (auto& id : ids) PlayerDataManager::AddRelic(id);
				ImGui::SameLine();
				if (ImGui::Button("Remove ALL"))
				{
					auto owned = PlayerDataManager::GetData().relics;   // 消しながら回さないように写す
					for (auto& id : owned) PlayerDataManager::RemoveRelic(id);
				}
				ImGui::SameLine();
				ImGui::Text("%d / %d", (int)PlayerDataManager::GetData().relics.size(), (int)ids.size());
				for (auto& id : ids)
					if (ImGui::Button(id.c_str()))
						PlayerDataManager::AddRelic(id);
			}                                   

			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Run"))   // 歩数・イベント・層ジャンプ・素材（どの画面でも）
		{
			RunDebug::Draw([this](SceneType t) { ChangeScene(t); });
			ImGui::EndTabItem();
		}

		const char* sceneTab = m_currentScene ? m_currentScene->DebugName() : nullptr;
		if (sceneTab && ImGui::BeginTabItem(sceneTab))
		{
			m_currentScene->DrawImGui();
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
	ImGui::End();
	EditorHub::DrawAll();
#endif
}

// 入力は上から順に、受け取った所で止まる（手前の窓ほど先）
void SceneManager::HandleInput()
{
	m_uiInput.Update();
	if (m_uiInput.GetKeyTrigger(Key::F3)) PerfStats::Toggle();   // 重さの計測（どの画面でも）
	if (m_uiInput.GetKeyTrigger(Key::F4)) m_textRenderer->ToggleSdf();   // 文字の描き方を切り替え（新旧の見比べ）
#ifdef _DEBUG
	if (m_uiInput.GetKeyTrigger(Key::F7)) ScreenCapture::Request();   // 画面の絵を書き出す（D3D11 版と GL 版の見比べ）
#endif
	if (m_booting)   // 起動ロゴ：クリックで飛ばす（読み込み中なら、終わりしだい暗転）
	{
		if (m_uiInput.GetMouseButtonTrigger(0)) m_splash.Skip();
		return;
	}
	if (HandleConfirmAndTooltip()) return;   // 強化・削除の確認／閉じたクリックの「離す」／説明の上のクリック
	if (m_fadeState != Fade::None) return;   // フェード中は入力無効
	HandleScrollDrag();                      // デッキ・持ち物のホイールとドラッグ（ドラッグしたらクリック扱いしない）
	LogInputState();
	UiContext ui = Ui();
	if (HandleOverlayInput(ui)) return;      // チュートリアル → 演出中 → ボスレリック → 用語集 → 設定
	if (HandleTopBarInput(ui)) return;       // 帯のボタンと、帯から開く窓（マップ・持ち物・デッキ・合成）
	if (HandleBossRelicInput(ui)) return;    // ボスのレリックの3択（同じ）
	if (HandleCardRewardInput(ui)) return;   // カード獲得（デッキ・マップなどは、この上に開ける）
	if (HandleRewardListInput(ui)) return;   // 報酬の一覧
	if (HandleFieldPanelInput(ui)) return;   // 休憩・イベント
	PassInputToScene();                      // 閉じたクリックを渡さない／ホイールをシーンへ戻す
}

// 強化・削除の確認（一番手前）／確認の窓を閉じたクリックの「離す」／カードの説明の上のクリック。受け取ったら true
bool SceneManager::HandleConfirmAndTooltip()
{
	if (CardConfirm::Active())   // 強化・削除の確認（一番手前。他の操作は止める）
	{
		if (m_uiInput.GetMouseButtonTrigger(0)) m_eatRelease = true;    // 押した→この後の「離す」は窓のもの
		if (m_uiInput.GetMouseButtonRelease(0)) m_eatRelease = false;   // 窓の中で離し終えた
		CardConfirm::HandleInput(m_uiInput.GetMousePos(), m_uiInput.GetMouseButtonTrigger(0), m_screenWidth, m_screenHeight);
		m_swallowSceneClick = true;
		return true;
	}
	if (m_eatRelease)   // 窓を閉じたクリックの「離す」：後ろの一覧に渡さない（離した瞬間に選ぶ一覧が、下のカードを選んでしまうため）
	{
		if (m_uiInput.GetMouseButtonRelease(0)) m_eatRelease = false;
		return true;
	}
	{
		// カードの説明の上のクリックは説明が使う（シーンには渡さない）
		Point tm = m_uiInput.GetMousePos();
		bool tclick = m_uiInput.GetMouseButtonTrigger(0);
		CardTooltip::SetMouse((float)tm.x, (float)tm.y, tclick);
		if (tclick && CardTooltip::MouseInPanel() && !TooltipBlocked()) { m_swallowSceneClick = true; return true; }
	}
	if (AnyModalOpen()) m_swallowSceneClick = true;   // 開いている間に押されたクリックは、閉じた後もシーンに渡さない
	return false;
}

// デッキ・持ち物のホイールとドラッグ（ドラッグの判定は共通。6px 超えたらクリック扱いしない）
void SceneManager::HandleScrollDrag()
{
	{
		// ホイールでもスクロール（合成の下の一覧が入りきらない時だけ動く）
		if (m_items.IsCraft()) m_items.ScrollBy(-m_uiInput.GetMouseWheelDelta() * 0.5f);
		bool held = m_uiInput.GetMouseButtonPress(0);
		Point mp = m_uiInput.GetMousePos();
		if (held && (m_deck.IsOpen() || m_items.IsOpen()))
		{
			if (!m_mDrag) { m_mDrag = true; m_mDragStartY = mp.y; m_mDragLastY = mp.y; m_mDragMoved = false; }
			int dy = mp.y - m_mDragLastY;
			if (dy != 0)
			{
				if (m_deck.IsOpen()) m_deck.ScrollBy(-(float)dy);
				else if (m_items.IsCraft()) m_items.ScrollBy(-(float)dy);   // 合成の下の一覧
				m_mDragLastY = mp.y;
			}
			int md = mp.y - m_mDragStartY; if (md < 0) md = -md;
			if (md > 6) m_mDragMoved = true;   // 6px超で「ドラッグ」確定
		}
		else m_mDrag = false;
	}
}

// 入力の状態をデバッグ出力に（1秒ごと）
void SceneManager::LogInputState()
{
	{
		static int _c = 0;
		if (++_c % 60 == 0) {
			char b[300];
			std::snprintf(b, std::size(b), "[IN] type=%d fade=%d tutO=%d tutW=%d cfx=%.2f rest=%d craft=%d ev=%d map=%d inv=%d deck=%d set=%d\n",
				(int)m_currentType, (int)m_fadeState, (int)m_tutorial.IsOpen(), (int)m_tutorial.Waiting(), m_craftFxTimer,
				(int)m_rest.IsShown(), (int)m_items.IsCraft(), (int)m_event.IsOpen(), (int)m_map.IsOpen(), (int)m_items.IsInventory(), (int)m_deck.IsOpen(), (int)m_settings.IsOpen());
			DebugLog(b);
		}
	}
}

// 一番上の窓：チュートリアル → 演出中は止める → ボスレリック → 用語集 → 設定。受け取ったら true
bool SceneManager::HandleOverlayInput(UiContext& ui)
{
	if (m_tutorial.IsOpen())
	{
		if (m_tutorial.HandleInput(ui))   // 最後のページを閉じた
			if (auto b = dynamic_cast<BattleScene*>(m_currentScene)) b->OnTutorialClosed();   // 保留していたレリックを発動
		return true;
	}

	if (m_tutorial.Waiting()) return true;   // チュートリアル表示待ち中は入力を止める（勝利連打で飛ぶのを防ぐ）

	if (m_craftFxTimer > 0.0f)                        // 演出中は入力停止（鍛冶は、最後の打撃の後ならクリックで早送り）
	{
		if (m_craftFxForge && ForgeFx::DURATION - m_craftFxTimer > ForgeFx::HITS[2] + 0.1f && m_uiInput.GetMouseButtonTrigger(0))
			m_craftFxTimer = (std::min)(m_craftFxTimer, 0.01f);
		return true;
	}

	if (m_craftTut.Active())   // 合成のチュートリアル：スキップと、照らしている所しか押せない
	{
		const Point p = m_uiInput.GetMousePos();
		const bool press = m_uiInput.GetMouseButtonTrigger(0), rel = m_uiInput.GetMouseButtonRelease(0);
		if (press && m_craftTut.SkipClicked(p, (float)m_screenWidth)) return true;
		if ((press || rel) && !m_craftTut.AllowsClick(p, CraftTutorialSpots(true))) return true;
	}

	// 用語集（キーワードのクリックなど、どこからでも開ける）
	std::string glossId;
	Point gm = ui.input->GetMousePos();
	const URect glossFrom = { gm.x - 20.0f, gm.y - 12.0f, 40.0f, 24.0f };   // 押した所から広がる
	if (Glossary::TakeRequest(glossId)) m_glossary.OpenFrom(glossId, glossFrom);
	if (m_glossary.IsOpen()) { m_glossary.HandleInput(ui); return true; }

	// 設定パネル（帯のある画面でもタイトルでも、開いている間は他を止める）
	if (m_settings.IsOpen())
	{
		switch (m_settings.HandleInput(ui))   // 窓の外でやること（窓は頼むだけ）
		{
		case SettingsPanel::Action::OpenGlossary:  m_glossary.OpenFrom("", glossFrom); break;
		case SettingsPanel::Action::ReturnToTitle: ChangeScene(SceneType::Title); break;
		case SettingsPanel::Action::Quit:          App::RequestQuit(); break;
		default: break;
		}
		return true;
	}
	return false;
}

// 帯のボタン（0=マップ 1=アイテム 2=デッキ）を、別の帯の窓が開いている時に押した：今の窓はすぐ閉じて、押した方をボタンから開く
//   入れ替えるのは、帯から開く「見るだけ」の窓どうし。合成中・休憩の強化中は今のまま（作業の途中を消さない）
bool SceneManager::SwitchBarPanel(Point m)
{
	const int open = m_map.IsOpen() ? 0 : m_items.IsInventory() ? 1 : m_deck.IsView() ? 2 : -1;
	if (open < 0) return false;
	for (int i = 0; i < 3; i++)
	{
		if (i == open || !BarButtonRect(i).has(m)) continue;
		if (open == 0) m_map.Close(); else if (open == 1) m_items.Close(); else m_deck.Close();
		Audio::PlaySE("Assets/Sound/se/click.mp3");
		const URect from = BarButtonRect(i);
		if (i == 0) m_map.Open(from);
		else if (i == 1) m_items.OpenInventory(from);
		else m_deck.Open(DeckPanel::Mode::View, &from);
		return true;
	}
	return false;
}

// 帯のボタンと、帯から開く窓（マップ・持ち物・デッキ、戦闘以外なら合成）。受け取ったら true
bool SceneManager::HandleTopBarInput(UiContext& ui)
{
	if (Popping()) return true;   // 窓が開く・閉じる途中
	if (HasTopBar())
	{
		Point m = m_uiInput.GetMousePos();
		bool click = m_uiInput.GetMouseButtonTrigger(0);
		bool clickRel = m_uiInput.GetMouseButtonRelease(0) && !m_mDragMoved;  // タップ(離した瞬間・非ドラッグ)]::]
		bool onDeckBtn = click && BarButtonRect(2).has(m);

		// ギアで開閉
		if (click && BarGearRect().has(m)) { Audio::PlaySE("Assets/Sound/se/click.mp3"); m_settings.Open(m_currentType != SceneType::Title, BarGearRect()); return true; }
		// 帯の窓（マップ・持ち物・デッキ）を開いている時に、別の帯のボタン：今の窓を閉じて、そっちを開く
		if (click && SwitchBarPanel(m)) return true;
		

		// Map（どの画面でも開ける。フィールドでもイベント・休憩中に先の道を確認できる）
		if (m_map.IsOpen())   // 「戻る」、またはもう一度マップのボタンで閉じる
		{
			if (click && BarButtonRect(0).has(m)) { Audio::PlaySE("Assets/Sound/se/click.mp3"); m_map.Dismiss(); }
			else if (click && BackBtnHit(m)) m_map.Dismiss();
			else if (int c, r; !TravelBlock() && m_map.HandleClick(ui, c, r)) Travel(c, r);
			return true;
		}
		{
			if (click && !m_deck.IsOpen() && !m_items.IsCraft() && !m_items.IsInventory()
				&& BarButtonRect(0).has(m))
			{
				Audio::PlaySE("Assets/Sound/se/click.mp3");
				m_map.Open(BarButtonRect(0)); return true;
			}
		}

		// Items（いつでも）
		if (m_items.IsInventory())
		{
			if (clickRel && BackBtnHit(m)) { m_items.Dismiss(); return true; }
			if (clickRel) m_items.HandleClick(ui, m, CanCraft());   // 「合成する」で合成へ（戦闘中は押せない。勝った後は押せる）
			return true;
		}
		{
			if (click && !m_deck.IsOpen() && !m_items.IsCraft() && !m_map.IsOpen()
				&& BarButtonRect(1).has(m))
			{
				Audio::PlaySE("Assets/Sound/se/click.mp3");
				m_items.OpenInventory(BarButtonRect(1)); return true;
			}
		}

		if (onDeckBtn && !m_deck.IsOpen() && !m_items.IsInventory() && !m_map.IsOpen() && !m_items.IsCraft())
		{
			Audio::PlaySE("Assets/Sound/se/click.mp3");
			const URect from = BarButtonRect(2);
			m_deck.Open(DeckPanel::Mode::View, &from);
			return true;
		}
		if (m_deck.IsOpen())
		{
			if (m_deck.HandleInput(ui, m, clickRel, BackBtnHit(m)) && m_rest.Active())
				m_rest.Show();   // 戻る：休憩から来ていたら休憩へ戻す
			return true;
		}
	}

	if (HasTopBar() && CanCraft())
	{
		Point m = m_uiInput.GetMousePos();
		bool click = m_uiInput.GetMouseButtonTrigger(0);
		bool clickRel = m_uiInput.GetMouseButtonRelease(0) && !m_mDragMoved;
		if (m_items.IsCraft())
		{
			if (clickRel)
			{
				if (BackBtnHit(m)) m_items.BackToInventory();   // 戻る＝持ち物へ
				else if (std::string made = m_items.HandleClick(ui, m, true); !made.empty())
				{ StartCardFx(made, true); Se::Play(Se::Upgrade); m_craftTut.OnCrafted(); }   // 合成の音は、強化と同じ（打音に合わせて叩く）   // 作ったカードの出現演出（休憩の強化・イベントと共通）
			}
			return true;
		}
	}
	return false;
}

// 合成できる画面：戦闘中以外。戦闘も、勝った後（報酬の画面）はできる（マスを移らなくても合成できる）
bool SceneManager::CanCraft() const
{
	if (auto b = dynamic_cast<BattleScene*>(m_currentScene)) return b->GetBattleResult() == BattleResult::Win;
	return true;
}

// カード獲得の窓を開く（報酬の一覧・イベントから）。canReturn＝一覧へ戻れる
void SceneManager::OpenCardReward(const std::vector<std::string>& choices, bool canReturn)
{
	m_cardReward.Open(choices, canReturn, RelicManager::SumValue("rewardReroll") - (canReturn ? m_rewardList.CardRerolls() : 0));
	Telemetry::Instance().SetScene("cardselect");   // 記録の画面名は、シーンだった時と同じ（前の記録とつながる）
	Telemetry::Instance().Log("scene_enter", { {"hp", PlayerDataManager::GetData().hp} });
	ShowTutorialOnce(TutorialId::CardSelect);
}

// ボスのレリックの3択：選ぶ → 行を消す（代償の呪いがあれば見せる）／戻る。受け取ったら true
bool SceneManager::HandleBossRelicInput(UiContext& ui)
{
	if (!m_bossRelic.IsOpen()) return false;
	if (m_bossRelic.HandleInput(ui) == BossRelicPanel::Result::Picked)
	{
		m_rewardList.RelicTaken();
		if (const RelicDef* d = RelicManager::Get(m_bossRelic.Picked()); d && !d->AddedCard().empty())
		{
			m_craftFxQueue.push_back({ d->AddedCard(), false });
			PlayNextCardFx();
		}
	}
	return true;
}

// カード獲得：選ぶ／スキップ・戻る → 後ろ（報酬の一覧・フィールド）へ戻る。受け取ったら true
bool SceneManager::HandleCardRewardInput(UiContext& ui)
{
	if (!m_cardReward.IsOpen()) return false;
	auto r = m_cardReward.HandleInput(ui);
	if (r == CardRewardPanel::Result::Reroll)   // 引き直しの賽：前と違う候補を配り直す
	{
		auto c = CardChoices::Reroll(m_cardMode, m_cardReward.Choices());
		RelicManager::NotifyKind("rewardReroll");
		if (m_rewardList.IsOpen()) m_rewardList.SetCardOptions(c);
		m_cardReward.Reroll(c);
		return true;
	}
	if (r != CardRewardPanel::Result::None)
	{
		Telemetry::Instance().SetScene(SceneName(m_currentType));
		if (r == CardRewardPanel::Result::Picked && m_rewardList.IsOpen()) m_rewardList.CardTaken();
		m_cardReward.FadeOut();
	}
	return true;
}

// 報酬の一覧：カードの行 → カード獲得の窓／終わったら、戦闘なら次の画面へ、フィールドなら閉じるだけ。受け取ったら true
bool SceneManager::HandleRewardListInput(UiContext& ui)
{
	if (!m_rewardList.IsOpen()) return false;
	switch (m_rewardList.HandleInput(ui))
	{
	case RewardListPanel::Result::OpenCard:
		m_cardMode = m_rewardList.CardIsRare() ? "rare" : "";
		OpenCardReward(m_rewardList.CardOptions(), true);
		break;
	case RewardListPanel::Result::OpenRelic: m_bossRelic.Open(m_rewardList.RelicOptions()); break;
	case RewardListPanel::Result::Proceed:
		if (auto b = dynamic_cast<BattleScene*>(m_currentScene))
		{
			if (b->WonNotLast() && !QuickPlay::Active()) Proceed();   // マップで次のマスを選ぶ（一覧は後ろに残す）
			else b->LeaveAfterWin();   // 一覧は暗いまま残し、画面が変わる時に閉じる
		}
		else m_rewardList.FadeOut();
		break;
	default: break;
	}
	return true;
}

// フィールドから開く窓：休憩・イベント。受け取ったら true
bool SceneManager::HandleFieldPanelInput(UiContext& ui)
{
	if (m_event.IsOpen())
	{
		EventPanel::Request rq = m_event.HandleInput(ui);   // 窓の外でやること（窓は頼むだけ）
		auto& pd = PlayerDataManager::GetData();
		const bool preview = m_event.IsPreview();           // 編集ツールから試しに開いた
		if (pd.startBlessing && m_event.Chosen() && !preview) { pd.startBlessing = false; PlayerDataManager::Save(); }   // 旅立ち：選んだら済み
		if (!rq.showCards.empty())                          // 呪いなど、手に入る瞬間を見せる
		{
			for (auto& c : rq.showCards) m_craftFxQueue.push_back({ c, false });
			PlayNextCardFx();
		}
		if (preview && QuickPlay::Active() && (rq.go == EventPanel::Request::Go::Battle || rq.go == EventPanel::Request::Go::Shop))
			rq.go = EventPanel::Request::Go::Close;         // クイックプレイにはマップが無く、移ると戻れない
		switch (rq.go)
		{
		case EventPanel::Request::Go::Battle:
		{
			EncCategory cat = (rq.param == "event") ? EncCategory::Event : EncCategory::Normal;
			m_nextBattle = FieldMap::EventBattle(cat, rq.param);
			ChangeScene(SceneType::Battle);
			break;
		}
		case EventPanel::Request::Go::Map:        Proceed(); break;
		case EventPanel::Request::Go::Close:      // 戦闘・ショップ・休憩はそのまま続き、部屋は元のイベントを開き直す
			m_event.Close();
			if (m_currentType == SceneType::Field && !m_rest.Active()) EnterRoom();
			break;
		case EventPanel::Request::Go::Shop:       ChangeScene(SceneType::Shop); break;
		case EventPanel::Request::Go::CardSelect: m_cardMode = rq.param; OpenCardReward(CardChoices::Make(rq.param), false); break;
		default: break;
		}
		return true;
	}

	if (m_rest.IsShown())
	{
		switch (m_rest.HandleInput(ui))   // 窓の外でやること（窓は頼むだけ）
		{
		case RestPanel::Action::Proceed: Proceed(); break;
		case RestPanel::Action::Upgrade: m_rest.Hide(); m_deck.Open(DeckPanel::Mode::Upgrade); break;
		default: break;
		}
		return true;
	}
	return false;
}

// シーンへ：窓を閉じたクリックは渡さない（ボタンを離したら解除）／窓で読んだホイールをシーンへ戻す
void SceneManager::PassInputToScene()
{
	// モーダルを閉じたクリックはシーンに渡さない（ボタンを離したら解除）
	if (m_swallowSceneClick)
	{
		if (m_uiInput.GetMouseButtonPress(0)) return;
		m_swallowSceneClick = false;
	}

	// m_uiInputが消費したホイールをシーンへ戻す（ズーム等が効くように）
	Input::SetWheelDelta(m_uiInput.GetMouseWheelDelta());
	if (m_currentScene) m_currentScene->HandleInput();
}

// 初めての時に1回だけチュートリアルを出す（既読なら出さない → 既読にして保存 → 出す／遅らせる）
void SceneManager::ShowTutorialOnce(TutorialId id)
{
	for (auto& d : TutorialDefs())
	{
		if (d.id != id) continue;
		auto& pd = PlayerDataManager::GetData();
		if (pd.*d.seen) return;
		pd.*d.seen = true;
		PlayerDataManager::Save();
		if (d.delay > 0.0f) m_tutorial.ShowDelayed(d.pages, d.delay);
		else                m_tutorial.Show(d.pages);
		return;
	}
}

// チュートリアルで照らす場所：ページの指定。戦闘の物（手札のカード・当たりマーカー・敵のパネル）ならその今の位置
URect SceneManager::TutorialSpot(const TutorialPanel::Page& pg) const
{
	URect r{ pg.hx, pg.hy, pg.hw, pg.hh };
	{
		float x, y, w, h;
		if (pg.rewardCards && m_cardReward.CardsRect(x, y, w, h)) r = { x, y, w, h };   // カード報酬：今の枚数の並び
	}
	if (pg.barStat >= 0) r = BarStatRect(pg.barStat);   // 上の帯の項目（描く所と同じ位置）
	if (auto battle = dynamic_cast<BattleScene*>(m_currentScene))
	{
		float x, y, w, h;
		if (pg.hoverCard >= 0 && battle->GetCardRect(pg.hoverCard, x, y, w, h)) r = { x, y, w, h };
		if (pg.showHitmark && battle->GetHitmarkRect(x, y, w, h)) r = { x, y, w, h };
		if (pg.enemyPanel && battle->GetEnemyPanelRect(x, y, w, h)) r = { x, y, w, h };
	}
	return r;
}

std::vector<URect> SceneManager::CraftTutorialSpots(bool clickable) const
{
	return m_craftTut.Spots(m_rewardList, m_items, BarButtonRect(1), clickable);
}

bool SceneManager::BattleTutorialActive() const
{
	auto b = dynamic_cast<BattleScene*>(m_currentScene);
	return b && b->TutorialActive();
}


void SceneManager::DrawBarTips()
{
	if (AnyModalOpen()) return;   // モーダル表示中はバー説明を出さない

	Point mp = m_uiInput.GetMousePos();
	const URect b0 = BarButtonRect(0);   // 帯のボタンの高さの範囲（マウスの時は今と同じ 5〜35）
	if (mp.y < b0.y || mp.y > b0.y + b0.h) return;

	struct Tip { float x0, x1; const wchar_t* title; const wchar_t* desc; bool hideOnField; };
	URect hs = BarStatRect(0), ss = BarStatRect(1), ls = BarStatRect(2), gs = BarStatRect(3);
	URect mb = BarButtonRect(0), ib = BarButtonRect(1), db = BarButtonRect(2);
	Tip tips[] = {
		{ hs.x, hs.x + hs.w, L"体力", L"0でゲームオーバー", false },
		{ ss.x, ss.x + ss.w, L"歩数", L"0を超えて進むと敵が強くなる", false },
		{ ls.x, ls.x + ls.w, L"層",   L"ダンジョンの階層(全3層)。深いほど敵が強い", false },
		{ gs.x, gs.x + gs.w, L"ゴールド", L"ショップやイベントで消費する", false },
		{ mb.x, mb.x + mb.w, L"マップ",   L"マップを開く",   false },
		{ ib.x, ib.x + ib.w, L"アイテム", L"アイテムを見る", false },
		{ db.x, db.x + db.w, L"デッキ",   L"デッキを見る",   false },
	};

	const Tip* hit = nullptr;
	for (auto& t : tips)
	{
		if (mp.x < t.x0 || mp.x > t.x1) continue;
		if (t.hideOnField && m_currentType == SceneType::Field) continue;   // マップはフィールドで非表示
		hit = &t; break;
	}
	if (!hit) return;

	float w = 360.0f, h = 56.0f, ty = UiContext::BarH() + 44.0f + RelicManager::BarExtraHeight(m_screenWidth);
	float x = hit->x0;
	if (x + w > m_screenWidth - 6.0f) x = m_screenWidth - 6.0f - w;   // 右端はみ出し防止

	TextureRef white = TextureManager::Get("white");
	m_uiSprite->Begin();
	UiWindow::Draw(m_uiSprite, white, x, ty, w, h);
	m_uiSprite->End();
	m_textRenderer->Begin();
	m_textRenderer->DrawString(hit->title, x + 10.0f, ty + 6.0f, 16.0f, Rgba(1.0f, 0.9f, 0.6f));
	m_textRenderer->DrawString(hit->desc, x + 10.0f, ty + 30.0f, 14.0f, Rgba(0.95f, 0.8f, 0.6f));
	m_textRenderer->End();
}

void SceneManager::Update(float deltaTime)
{
	if (m_booting) { UpdateBoot(deltaTime); return; }   // 起動ロゴ（読み込みもここで進む）

	HoverLift::Tick(deltaTime);   // ホバーで浮く動きの時計
	CardGainFx::Update(deltaTime);   // 暗転中も止めない（着いた所の輪と粒が固まらないように）
	{   // 報酬のアイコンが飛ぶ先
		URect g = BarStatRect(3), it = BarButtonRect(1);
		IconGainFx::SetPos(IconGainFx::To::Gold, g.x + 19.0f * UiContext::BarScale(), g.y + g.h / 2.0f);
		IconGainFx::SetPos(IconGainFx::To::Items, it.x + it.w / 2.0f, it.y + it.h / 2.0f);
		float x, y, w, h; GetRelicRect((int)PlayerDataManager::GetData().relics.size(), x, y, w, h);   // 次に入る枠
		IconGainFx::SetPos(IconGainFx::To::Relic, x + w / 2.0f, y + h / 2.0f);
		IconGainFx::Update(deltaTime);
	}
	RelicLabelFx::Update(deltaTime, m_textRenderer, (float)m_screenWidth, [this](const std::string& id, float& cx, float& bottom) {   // 発動したレリックの名前の札
		auto& rs = PlayerDataManager::GetData().relics;
		auto it = std::find(rs.begin(), rs.end(), id);
		if (it == rs.end()) return false;
		float x, y, w, h; GetRelicRect((int)(it - rs.begin()), x, y, w, h);
		cx = x + w / 2.0f; bottom = y + h;
		return true;
		});
	RemoveFx::Update(deltaTime);
	m_settings.Update(deltaTime);
	m_glossary.Update(deltaTime);
	m_map.Update(deltaTime);
	if (m_fadeState == Fade::Out)
	{
		m_fadeAlpha += FADE_SPEED * deltaTime;
		if (m_fadeAlpha >= 1.0f) {
			m_fadeAlpha = 1.0f;
			if (m_onBlack) { m_onBlack(); m_onBlack = nullptr; }   // ← 真っ黒で書き換え
			m_packWait = !AssetPacks::Ready(PackFor(m_pendingScene));   // 要る素材の束がまだ届いていない：真っ黒のまま待つ（届いたコマで進む）
			if (m_packWait) return;
			AssetPacks::LoadArrived();   // 裏で届いた束の絵を、暗転の中で読み足す
			DoChangeScene(m_pendingScene);
			m_fadeState = Fade::In;
		}
		return;   // 暗転中はシーンを止める
	}

	// 初勝利：もらったコアと素材で1枚作る、行動で進む合成のチュートリアル（一覧を少し見せてから。中身は CraftTutorial）
	{
		auto& pd = PlayerDataManager::GetData();
		if (!pd.tutorialCraft && !m_craftTut.Active() && m_craftTutWait < 0.0f && m_rewardList.IsOpen())
			for (auto& r : pd.rewards)
				if (r.id == CraftTutorial::CORE) { m_craftTutWait = 1.0f; break; }
		if (m_craftTutWait >= 0.0f && (m_craftTutWait -= deltaTime) < 0.0f)
		{
			m_craftTut.Start();
			m_rewardList.SetHold(true);   // 作り終わるまで、報酬の画面から自動で進まない
		}
		m_craftTut.Update(deltaTime, m_items);
		if (m_craftTut.ConsumeFinished())   // 作った／スキップした：もう出さない。報酬の画面も自動で進めるように戻す
		{
			pd.tutorialCraft = true;
			PlayerDataManager::Save();
			m_rewardList.SetHold(false);
		}
	}

	m_tutorial.Update(deltaTime);   // 遅れて出すチュートリアルの待ち時間

	if (m_fadeState == Fade::In)
	{
		m_fadeAlpha -= FADE_SPEED * deltaTime;
		if (m_fadeAlpha <= 0.0f) { m_fadeAlpha = 0.0f; m_fadeState = Fade::None; }
	}

	SyncOpenNode();

	// 報酬を受け取る途中でゲームを閉じていた：フィールドで続きを開く
	if (!PlayerDataManager::GetData().rewards.empty() && !m_rewardList.IsOpen() && !m_event.IsOpen() && !m_tutorial.Active()
		&& m_fadeState == Fade::None && m_currentType == SceneType::Field)
		m_rewardList.Open(false);

	// 部屋に何も無い（つづきから始めて、もう選び終わっている）：マップを開く。初めてマップで進める時は説明
	if (m_autoMap && m_currentType == SceneType::Field && m_fadeState == Fade::None && !m_rewardList.IsOpen())   // 残っていた報酬は、受け取り終わるまで待つ
	{
		m_autoMap = false;
		if (!AnyModalOpen()) Proceed();
	}
	if (m_map.IsOpen() && !m_map.Animating() && !TravelBlock()) ShowTutorialOnce(TutorialId::Field);

	m_uiTime += deltaTime;

	if (!m_tutorial.IsOpen() && !BattleTutorialActive()) Hint::Update(deltaTime);   // ページ型の説明中・行動で進むチュートリアル中は止める

	if (std::string up = m_deck.TakeUpgraded(); !up.empty()) StartCardFx(up, true);   // デッキで強化したカードの出現演出
	for (auto& id : PlayerDataManager::TakeRelicUpgrades()) m_craftFxQueue.push_back({ id, true });   // 磨き石
	if (m_craftFxTimer <= 0.0f && !m_craftFxQueue.empty()) PlayNextCardFx();
	if (m_craftFxTimer > 0.0f)
	{
		m_craftFxTimer -= deltaTime;
		if (m_craftFxTimer <= 0.0f)
		{
			m_craftFxTimer = 0.0f;
			CardGainFx::Start(m_craftFxCard, m_screenWidth / 2.0f, 280.0f, m_craftFxForge ? 1.3f : 1.2f, false);   // 演出の後、デッキへ飛ぶ
			if (!m_craftFxQueue.empty()) PlayNextCardFx();   // 続きのカード
			else if (m_rest.Active() && m_deck.IsOpen())        // 休憩での強化：演出の後、休憩の画面に戻る
			{
				m_rest.UpgradeDone();
				m_deck.Close();
				m_rest.Show();
			}
		}
	}

	UiContext ui = Ui();
	m_deck.Update(ui, deltaTime);   // デッキ：スクロール（ホイールを読むのはイベントより先）
	m_items.Update(ui, deltaTime, m_mDrag);   // 合成の下の一覧のスクロール（ドラッグ中ははみ出しを戻さない）

	m_rest.Update(deltaTime);
	m_event.Update(ui, deltaTime);   // イベント：揺れ・表示HP・変わる演出・カード選択の一覧（デッキ閲覧の後でホイールを読む）
	m_cardReward.Update(deltaTime);
	m_rewardList.Update(deltaTime);
	m_bossRelic.Update(deltaTime);


	if (auto battle = dynamic_cast<BattleScene*>(m_currentScene))
		battle->SetUiBlocked(AnyModalOpen() && !m_tutorial.IsOpen());   // チュートリアルは自前でホバーを動かすので除く
	if (PanelPausesScene()) return;

	// チュートリアル中：カード強制ホバー＋戦闘はフリールックで駆動
	if (m_tutorial.IsOpen())
	{
		if (auto battle = dynamic_cast<BattleScene*>(m_currentScene))
		{
			battle->SetHoveredCard(m_tutorial.Current().hoverCard);
			battle->SetFreeLook(true);
			battle->SetForceHitmark(m_tutorial.Current().showHitmark);
			battle->FreeLookStep(m_uiInput, deltaTime);
		}
	}
	else if (auto battle = dynamic_cast<BattleScene*>(m_currentScene))
	{
		battle->SetFreeLook(false);
		battle->SetForceHitmark(false);
	}

	if (m_currentScene) m_currentScene->Update(deltaTime);   // 戦闘はfreeLook中は早期return
}

void SceneManager::DrawItemTooltip(const std::string& id, Point mp)
{
	TextureRef white = TextureManager::Get("white");
	ItemTooltip::Draw(m_uiSprite, m_textRenderer, white, id,
		(float)mp.x + 16.0f, (float)mp.y + 8.0f, m_screenWidth, m_screenHeight, false);
}

const wchar_t* SceneManager::TravelBlock() const
{
	auto& pd = PlayerDataManager::GetData();
	if (QuickPlay::Active() || !FieldMap::Exists()) return L"";
	if (m_fadeState != Fade::None || m_craftFxTimer > 0.0f || m_tutorial.Active()) return L"";
	if (auto b = dynamic_cast<BattleScene*>(m_currentScene))
	{
		if (b->GetBattleResult() == BattleResult::None) return L"";
		if (!b->WonNotLast() || !m_rewardList.IsOpen()) return L"";
	}
	if (pd.startBlessing) return L"旅立ちの品を選ぶと進める";
	if (m_event.IsOpen() && !m_event.Finished()) return L"イベントを選び終わると進める";
	for (auto& r : pd.rewards) if (r.kind == "bossRelic") return L"ボスのレリックを選ぶと進める";
	return nullptr;
}

// 取っていない報酬・終わったイベント・休憩は、置いていく
void SceneManager::Travel(int col, int row)
{
	auto& pd = PlayerDataManager::GetData();
	if (m_rewardList.IsOpen()) m_rewardList.Abandon();
	pd.rewards.clear();
	m_cardReward.Close();
	if (m_rest.Active()) m_rest.Leave();

	const FieldMap::Step s = FieldMap::Enter(col, row);
	Se::Play(Se::StepFile(true), 0.2f);   // ざっざっざ
	if (pd.fieldSteps <= 0) Hint::Request("steps");
	pd.openNode = (s.go == FieldMap::Step::Go::Rest) ? "rest" : s.eventId;   // 部屋で開くもの（EnterRoom）
	PlayerDataManager::Save();
	switch (s.go)
	{
	case FieldMap::Step::Go::Battle: m_nextBattle = s.battle; ChangeScene(SceneType::Battle); break;
	case FieldMap::Step::Go::Shop:   ChangeScene(SceneType::Shop); break;
	case FieldMap::Step::Go::Rest:
	case FieldMap::Step::Go::Event:  ChangeScene(SceneType::Field); break;
	default: if (m_currentType == SceneType::Field) m_rewardList.Close(); break;   // 通ったマス：マップは開いたまま、印だけ動く
	}
}

void SceneManager::Proceed()
{
	if (QuickPlay::Active()) ChangeScene(SceneType::Field);   // マップが無い。次の戦闘などに読み替わる（DoChangeScene）
	else m_map.Open(BarButtonRect(0));
}

void SceneManager::OpenRest()
{
	m_rest.Open();
	Audio::PlayBGM("Assets/Sound/bgm/Rest.mp3");
}

// 部屋に入った（暗転の中で開くので、明けた時にはもう出ている）
void SceneManager::EnterRoom()
{
	auto& pd = PlayerDataManager::GetData();
	if (pd.startBlessing)                     m_event.Open("run_start");   // ランの始めの「旅立ち」
	else if (pd.openNode == "rest")           OpenRest();
	else if (EventDataBase::Get(pd.openNode)) m_event.Open(pd.openNode);
	else                                      pd.openNode.clear();          // 何も無い／もう無いイベント
	m_autoMap = !m_event.IsOpen() && !m_rest.Active();
}

// イベント・休憩は、開く前に「通った」と保存される。選び終わるまで名前をセーブに残し、つづきから開き直す（EnterRoom）
void SceneManager::SyncOpenNode()
{
	if (m_fadeState != Fade::None || m_currentType != SceneType::Field || ((!m_event.IsOpen() || m_event.IsPreview()) && !m_rest.Active())) return;   // 試しに開いた物は覚えない
	std::string now;   // 今、選び終わっていないもの
	if (m_rest.Active()) { if (!m_rest.Used() && m_craftFxTimer <= 0.0f) now = "rest"; }   // 強化の演出が始まったら済み
	else if (!m_event.Chosen() && m_event.Id() != "run_start") now = m_event.Id();          // 旅立ちは startBlessing が覚えている
	std::string& saved = PlayerDataManager::GetData().openNode;
	if (now != saved) { saved = now; PlayerDataManager::Save(); }
}

// カードの出現演出を始める。forge＝鍛冶（強化・合成）／それ以外（呪いをもらう時など）は今までの演出
void SceneManager::StartCardFx(const std::string& id, bool forge)
{
	m_craftFxCard = id;
	m_craftFxForge = forge;
	m_craftFxTimer = forge ? ForgeFx::DURATION : CRAFT_FX_DURATION;
}

// 鍛冶の演出（ForgeFx）：カードが叩かれて傾き、火花が飛ぶ
void SceneManager::DrawForgeFx(const CardData* card)
{
	TextureRef white = TextureManager::Get("white");
	float el = ForgeFx::DURATION - m_craftFxTimer;
	float cx = m_screenWidth / 2.0f, cy = 280.0f + ForgeFx::Jolt(el);   // プレビューと同じ中心（叩かれて少し下へ）
	float pop = el < 0.06f ? 0.8f + 0.2f * (el / 0.06f) : 1.0f;           // 出る瞬間に少し大きく
	float s = 1.3f * pop * ForgeFx::Punch(el), rot = ForgeFx::Tilt(el);
	float bx = cx - CardVisual::CARD_W / 2.0f, by = cy - CardVisual::CARD_H / 2.0f;

	m_uiSprite->Begin();
	ForgeFx::DrawLight(m_uiSprite, (float)m_screenWidth, (float)m_screenHeight, el);
	if (card)
	{
		CardVisual::DrawBase(m_uiSprite, white, bx, by, s, rot, CardVisual::GetCardColor(card->type), card, m_uiTime);
	}
	m_uiSprite->End();

	if (card)
	{
		m_textRenderer->Begin();
		CardVisual::DrawTexts(m_textRenderer, card, nullptr, bx, by, s, rot, 1.0f);
		m_textRenderer->End();
	}
	m_uiSprite->Begin();
	ForgeFx::DrawSparks(m_uiSprite, cx, cy, s, el);   // 火花は文字より上
	m_uiSprite->End();
}

void SceneManager::DrawCraftFx()
{
	if (m_craftFxForge) { DrawForgeFx(CardDataBase::Get(m_craftFxCard)); return; }   // 強化・合成
	TextureRef white = TextureManager::Get("white");
	const CardData* card = CardDataBase::Get(m_craftFxCard);
	float t = 1.0f - m_craftFxTimer / CRAFT_FX_DURATION;   // 0→1
	if (t < 0) t = 0; if (t > 1) t = 1;

	float cx = m_screenWidth / 2.0f;
	float cy = 280.0f;                                     // プレビューと同じ中心

	m_uiSprite->Begin();

	// フラッシュ（前半で白く光ってフェード）
	bool curse = card && card->type == CardType::Curse;    // 呪いは暗い紫に光らせる
	float flash = 1.0f - t * 2.0f;
	if (flash > 0.0f)
		m_uiSprite->DrawSprite(white, 0, 0, (float)m_screenWidth, (float)m_screenHeight, 0.0f,
			curse ? XMFLOAT4(0.22f, 0.04f, 0.32f, flash * 0.85f) : XMFLOAT4(1, 1, 1, flash * 0.7f));

	// パーティクル（中心から放射）
	XMFLOAT4 pcol = curse ? XMFLOAT4(0.7f, 0.3f, 1.0f, 1.0f)
		: card ? CardVisual::GetCardColor(card->type) : XMFLOAT4(1, 1, 1, 1);
	int N = 14;
	float r = t * 300.0f;
	float psize = 14.0f * (1.0f - t);
	float palpha = 1.0f - t;
	for (int k = 0; k < N; k++)
	{
		float ang = (float)k / N * 6.2831853f;
		float px = cx + cosf(ang) * r;
		float py = cy + sinf(ang) * r;
		m_uiSprite->DrawSprite(white, px - psize / 2, py - psize / 2, psize, psize, 0.0f,
			XMFLOAT4(pcol.x, pcol.y, pcol.z, palpha));
	}

	// カード出現（小→大→少し戻す＝オーバーシュート）
	float s = (t < 0.6f) ? 0.4f + (t / 0.6f) * 1.0f
		: 1.4f - ((t - 0.6f) / 0.4f) * 0.2f;
	if (card)
	{
		float bx = cx - CardVisual::CARD_W / 2.0f;
		float by = cy - CardVisual::CARD_H / 2.0f;
		CardVisual::DrawBase(m_uiSprite, white, bx, by, s, 0.0f,
			CardVisual::GetCardColor(card->type), card, m_uiTime);
	}
	m_uiSprite->End();

	if (card)
	{
		float bx = cx - CardVisual::CARD_W / 2.0f;
		float by = cy - CardVisual::CARD_H / 2.0f;
		m_textRenderer->Begin();
		CardVisual::DrawTexts(m_textRenderer, card, nullptr, bx, by, s, 0.0f, 1.0f);
		m_textRenderer->End();
	}
}

void SceneManager::GetBackBtnRect(float& x, float& y, float& w, float& h) const
{
	w = 160.0f; h = 50.0f;
	x = m_screenWidth - w - 20.0f;      // 右下（各画面で被りにくい位置）
	y = m_screenHeight - h - 16.0f;
}

bool SceneManager::BackBtnHit(Point m) const
{
	float x, y, w, h; GetBackBtnRect(x, y, w, h);
	return m.x >= x && m.x <= x + w && m.y >= y && m.y <= y + h;
}

void SceneManager::DrawBackButton()
{
	TextureRef white = TextureManager::Get("white");
	float x, y, w, h; GetBackBtnRect(x, y, w, h);
	float dy = BackBtnHit(m_uiInput.GetMousePos()) ? -3.0f : 0.0f;
	m_uiSprite->Begin();
	UiWindow::Button(m_uiSprite, white, x, y + dy, w, h, XMFLOAT4(0.35f, 0.30f, 0.30f, 0.95f));
	m_uiSprite->End();
	m_textRenderer->Begin();
	m_textRenderer->DrawTextCentered(L"戻る", x + w / 2.0f, y + dy, w, 22.0f, Rgba(1, 1, 1), h);
	m_textRenderer->End();
}

void SceneManager::GetRelicRect(int i, float& x, float& y, float& w, float& h) const
{
	w = 48.0f; h = 34.0f;
	int per = RelicManager::BarPerRow(m_screenWidth);
	int col = i % per, row = i / per;
	x = 10.0f + col * (w + 4.0f);
	y = UiContext::BarH() + 4.0f + row * (h + 4.0f);   // はみ出したら下の行へ
}

std::string SceneManager::HoveredRelic(Point mp) const
{
	auto& relics = PlayerDataManager::GetData().relics;
	for (int i = 0; i < (int)relics.size(); i++)
	{
		if (IconGainFx::FlyingRelic(relics[i])) continue;   // 飛んでいる途中（まだ列に出さない）
		float x, y, w, h; GetRelicRect(i, x, y, w, h);
		if (mp.x >= x && mp.x <= x + w && mp.y >= y && mp.y <= y + h) return relics[i];
	}
	return "";
}

void SceneManager::DrawRelicBar()
{
	auto& relics = PlayerDataManager::GetData().relics;
	if (relics.empty()) return;
	TextureRef white = TextureManager::Get("white");

	BattleScene* battle = (m_currentType == SceneType::Battle)
		? dynamic_cast<BattleScene*>(m_currentScene) : nullptr;
	auto& counters = PlayerDataManager::GetData().relicCounters;
	float pulse = 0.5f + 0.5f * sinf((float)Clock::NowMs() * 0.004f);

	m_uiSprite->Begin();
	for (int i = 0; i < (int)relics.size(); i++)
	{
		if (IconGainFx::FlyingRelic(relics[i])) continue;   // 飛んでいる途中（まだ列に出さない）
		float x, y, w, h; GetRelicRect(i, x, y, w, h);
		const float age = RelicManager::FiredAge(relics[i]);   // 発動した：枠がはずみ、アイコンが白く光る
		const bool fired = age >= 0.0f && age < 0.6f;
		const float z = (age >= 0.0f && age < 0.3f) ? 1.0f + 0.35f * sinf(age / 0.3f * XM_PI) : 1.0f;
		x -= w * (z - 1.0f) / 2.0f; y -= h * (z - 1.0f) / 2.0f; w *= z; h *= z;
		auto rd = RelicManager::Get(relics[i]);
		XMFLOAT4 frame = rd ? RelicManager::RarityColor(rd->rarity) : XMFLOAT4(0.55f, 0.55f, 0.55f, 1);

		bool spent = battle && battle->IsRelicSpent(relics[i]);
		bool aboutToFire = false;
		if (rd && rd->count > 0)
		{
			auto it = counters.find(relics[i]);
			if (it != counters.end() && it->second == rd->count - 1) aboutToFire = true;
		}

		if (!spent && aboutToFire)   // 発動直前：金色に脈動する縁
		{
			float p = 4.0f + 4.0f * pulse;
			m_uiSprite->DrawSprite(white, x - p, y - p, w + p * 2, h + p * 2, 0.0f,
				XMFLOAT4(1.0f, 0.95f, 0.4f, 0.45f + 0.4f * pulse));
		}
		// 窓の枠（レア度の色を薄く乗せる）。使い切りは暗く沈める
		XMFLOAT4 winTint = spent ? XMFLOAT4(0.2f, 0.2f, 0.22f, 1.0f)
			: XMFLOAT4(0.45f + 0.55f * frame.x, 0.45f + 0.55f * frame.y, 0.45f + 0.55f * frame.z, 1.0f);
		UiWindow::Draw(m_uiSprite, white, x, y, w, h, winTint);

		TextureRef icon = (rd && !rd->icon.empty()) ? TextureManager::Get(rd->icon) : nullptr;
		if (icon)   // アイコン：影で輪郭を立たせ、レア度の色で染める
		{
			float is = h - 8.0f * z, ix = x + (w - is) / 2.0f, iy = y + 4.0f * z;
			const float k = fired ? 1.0f - age / 0.6f : 0.0f;
			XMFLOAT4 ic = (spent && !fired) ? XMFLOAT4(0.22f, 0.22f, 0.24f, 0.8f)
				: XMFLOAT4(frame.x + (1.0f - frame.x) * k, frame.y + (1.0f - frame.y) * k, frame.z + (1.0f - frame.z) * k, 1.0f);
			m_uiSprite->DrawSprite(icon, ix + 1.5f, iy + 1.5f, is, is, 0.0f, XMFLOAT4(0, 0, 0, 0.65f));
			m_uiSprite->DrawSprite(icon, ix, iy, is, is, 0.0f, ic);
		}
	}
	m_uiSprite->End();

	m_textRenderer->Begin();
	for (int i = 0; i < (int)relics.size(); i++)
	{
		if (IconGainFx::FlyingRelic(relics[i])) continue;   // 飛んでいる途中（まだ列に出さない）
		float x, y, w, h; GetRelicRect(i, x, y, w, h);
		auto d = RelicManager::Get(relics[i]);
		std::wstring lb = d ? ToWString(d->name).substr(0, 2) : L"?";
		bool spentT = (m_currentType == SceneType::Battle)
			&& dynamic_cast<BattleScene*>(m_currentScene)
			&& dynamic_cast<BattleScene*>(m_currentScene)->IsRelicSpent(relics[i]);
		Rgba nameCol = spentT ? Rgba(0.45f, 0.45f, 0.45f) : Rgba(1, 1, 1);
		bool hasIcon = d && !d->icon.empty() && TextureManager::Get(d->icon);
		if (!hasIcon) m_textRenderer->DrawString(lb.c_str(), x + 6.0f, y + 8.0f, 18.0f, nameCol);
		if (d && d->count > 0)
		{
			auto& rc = PlayerDataManager::GetData().relicCounters;
			auto it = rc.find(relics[i]);
			int cur = (it != rc.end()) ? it->second : 0;
			wchar_t cnt[16]; std::swprintf(cnt, std::size(cnt), L"%d/%d", cur, d->count);
			const float fs = 12.0f;   // 枠の中の右下に収める（枠の下に出すと、下の段のレリックや左上のバフ欄と重なる）
			TextSize sz = m_textRenderer->Measure(cnt, fs);
			m_textRenderer->DrawOutlinedText(cnt, x + w - sz.width - 3.0f, y + h - sz.height - 1.0f, fs,
				Rgba(1.0f, 0.9f, 0.4f), Rgba(0, 0, 0), 1.0f);
		}
	}
	m_textRenderer->End();
	RelicLabelFx::Draw(m_uiSprite, m_textRenderer, UiContext::BarH() + 10.0f + RelicManager::BarTotalHeight(m_screenWidth));   // 発動したレリックの名前の札

	std::string rid = HoveredRelic(m_uiInput.GetMousePos());
	if (!rid.empty()) DrawItemTooltip(rid, m_uiInput.GetMousePos());
}

void SceneManager::PlayNextCardFx()
{
	CardFx f = m_craftFxQueue.front();
	m_craftFxQueue.erase(m_craftFxQueue.begin());
	StartCardFx(f.id, f.forge);          // 強化は鍛冶、呪いなどは今までの演出
	Se::Play(f.forge ? Se::Upgrade : "debuff.wav");
}

void SceneManager::PlayGeneralBGM()
{
	int layer = PlayerDataManager::GetData().layer;
	if (m_generalBgmLayer != layer)   // 層が変わったら選び直し
	{
		static const std::vector<std::vector<const char*>> pool = {
			{ "Assets/Sound/bgm/Field1.mp3" },   // 層1
			{ "Assets/Sound/bgm/Field2.mp3" },   // 層2
			{ "Assets/Sound/bgm/Field3.mp3" },   // 層3
		};
		int li = (layer >= 1 && layer <= 3) ? layer - 1 : 0;
		auto& tracks = pool[li];
		m_generalBgm = tracks[rand() % tracks.size()];   // 層内に複数あればランダム
		m_generalBgmLayer = layer;
	}
	Audio::PlayBGM(m_generalBgm);
}

// カードの説明を残せない画面（説明より手前に出るもの）
bool SceneManager::TooltipBlocked() const
{
	return m_glossary.IsOpen() || m_settings.IsOpen() || m_tutorial.IsOpen() || CardConfirm::Active()
		|| m_craftFxTimer > 0.0f || m_event.Animating();   // 強化・合成・イベントのカード演出中も（演出後に閉じた画面の説明を残さない）
}

// シーンの Update を止める窓（チュートリアルは止めない：戦闘はフリールックで動かす。設定はタイトルだけ止めない：裏の盤面が動いて見える）
bool SceneManager::PanelPausesScene() const
{
	return m_deck.IsOpen() || m_items.IsOpen() || m_rest.IsShown() || m_map.IsOpen() || m_event.IsOpen() || m_craftFxTimer > 0.0f
		|| (m_settings.IsOpen() && m_currentType != SceneType::Title)   // 設定：タイトル以外は裏を止める（タイトルは裏の盤面が動いて見える）
		|| ((m_cardReward.IsOpen() || m_rewardList.IsOpen() || m_bossRelic.IsOpen()) && m_currentType == SceneType::Field);   // 報酬の一覧・カード獲得：フィールドは止める（戦闘は後ろで動いたまま）
}

bool SceneManager::AnyModalOpen() const
{
	return m_tutorial.IsOpen() || m_deck.IsOpen() || m_items.IsOpen()
		|| m_map.IsOpen() || m_rest.IsShown() || m_event.IsOpen() || m_settings.IsOpen() || m_glossary.IsOpen() || CardConfirm::Active()
		|| m_bossRelic.IsOpen() || m_cardReward.IsOpen() || m_rewardList.IsOpen();
}
