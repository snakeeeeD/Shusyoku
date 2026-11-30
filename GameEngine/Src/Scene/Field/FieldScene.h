#pragma once
#include "Scene.h"
#include "SceneType.h"
#include "SpriteRenderer.h"
#include "TextRenderer.h"
#include "TextureManager.h"
#include "input.h"
#include "FieldNode.h"
#include "PlayerDataManager.h"
#include "EncounterData.h"
#include <vector>
#include <functional>

class FieldScene : public Scene
{
public:
    static constexpr int   GRID_COLS = 12;   // フィールドのマスの数（マップの窓でも使う）
    static constexpr int   GRID_ROWS = 7;

    FieldScene();
    ~FieldScene();

    bool Init(ID3D11Device* device, ID3D11DeviceContext* context,
        int screenWidth, int screenHeight, HWND hWnd,
        IDXGISwapChain* swapChain) override;
    void Update(float deltaTime) override;
    void Draw() override;
    void HandleInput() override;

    std::function<void(SceneType)> onChangeScene;
    std::function<void()> onRest;
    const std::string& GetCurrentBattleEnemyId() const { return m_currentEnemyId; }

    int m_currentBattleSeed = 0;
    int m_currentBattleOverflow = 0;
    EncCategory m_currentBattleCategory = EncCategory::Normal;
    int GetCurrentBattleSeed() const { return m_currentBattleSeed; }
    int GetCurrentBattleOverflow() const { return m_currentBattleOverflow; }
    int OverflowNow() const;   // 歩数切れで敵が強くなる段階（忍び足の外套の分は引く）
    EncCategory GetCurrentBattleCategory() const { return m_currentBattleCategory; }

    std::function<void(const std::string&)> onEvent;

    int m_currentBattleTier = 1;
    int GetCurrentBattleTier() const { return m_currentBattleTier; }

    void SetupEventBattle(EncCategory cat, const std::string& param = "");

    void SetHoverEnabled(bool e) { m_hoverEnabled = e; }

private:
    void GenerateMap();
    void SaveProgress();
    bool CanMove(int col, int row) const;
    int  GetNodeIndex(int col, int row) const;
    XMFLOAT2 GetNodeScreenPos(int col, int row) const;

    void DrawImGui() override;
    const char* DebugName() const override { return "Field"; }

    SpriteRenderer* m_spriteRenderer;
    TextRenderer* m_textRenderer;
    Input           m_input;
    ID3D11ShaderResourceView* m_whiteTexture;

    int m_screenWidth;
    int m_screenHeight;
    HWND m_hWnd;

    std::vector<FieldNode> m_nodes; // グリッド上の全マス（col * GRID_ROWS + row）

    int m_playerCol;
    int m_playerRow;

    int m_steps;
    int m_maxSteps;

    std::string m_currentEnemyId;
    void AvoidConsecutive(int idx, bool writeNode = true);   // 直前と同じ敵・この層で戦った組み合わせを避けて決める（writeNode＝マスに書き残す）

    float m_highlightTimer = 0.0f;

    static constexpr int   INITIAL_STEPS = 20;
    static constexpr int   MIN_STEPS = -5;   // 歩数はここで止まる（敵の強化もここまで）
    static constexpr float CELL_SIZE = 60.0f;
    static constexpr float CELL_GAP = 20.0f;

    int m_hoverIdxPrev = -1;

    bool m_resumeBattle = false;
    bool m_freeMove = false;

    bool m_hoverEnabled = true;
};