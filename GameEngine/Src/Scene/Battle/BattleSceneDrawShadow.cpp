#include "BattleScene.h"
#include "Renderer3D.h"
#include "TextureManager.h"
#include "Player.h"
#include "Enemy.h"

// 落ち影（シャドウマップ）。光から見た深さの絵を先に描いておき、地面とマスがそれを見て暗くなる

// 光から見た深さの絵を描く（装飾・敵・プレイヤー）
void BattleScene::DrawShadowPass(const BattleTheme& th)
{
    if (!m_useShadowMap || !m_renderer3D->HasShadowMap()) return;
    m_renderer3D->BeginShadowPass(BattleStage::LightDir(), XMFLOAT3(0, 0, 0), BattleStage::SHADOW_VIEW);
    m_stage.DrawShadowCasters(m_renderer3D, th);
    for (auto enemy : m_enemies) enemy->DrawShadowCaster(m_renderer3D);
    m_player->DrawShadowCaster(m_renderer3D);
    m_renderer3D->EndShadowPass();
}
