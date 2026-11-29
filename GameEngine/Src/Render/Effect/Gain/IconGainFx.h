#pragma once
#include <string>
#include <DirectXMath.h>
class SpriteRenderer;

// 報酬のアイコン（ゴールド・素材・レリック）が、帯の置き場所へ飛ぶ演出
namespace IconGainFx
{
    enum class To { Gold, Items, Relic };
    constexpr float DUR = 0.70f;                           // 飛び始めから着くまでの目安（秒）
    void SetPos(To to, float x, float y);                  // 飛ぶ先（レリックは次に入る枠。SceneManager が毎フレーム渡す）
    // (x, y)＝アイコンの中心。n＝個数（ゴールドは数個に分かれる）。gold＝着いた分だけ帯の数字を増やす。relic＝着くまで列に出さない id
    void Start(const std::string& tex, const DirectX::XMFLOAT4& color, float x, float y, float size, To to,
        int n = 1, int gold = 0, const std::string& relic = "", float delay = 0.0f);
    void Update(float dt);
    void Draw(SpriteRenderer* sr);
    int   PendingGold();                                   // まだ着いていないゴールド（帯の数字から引く）
    bool  FlyingRelic(const std::string& id);              // 飛んでいる途中のレリックか
    float Scale(To to);                                    // 着いた所の弾み
    void  Clear();
}
