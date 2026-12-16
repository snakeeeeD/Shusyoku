#pragma once
// 戦闘のカメラ：位置・ズーム・手での操作・狙いカメラ・操作デモ
// 盤面やカードの事情は知らない（知っているのは盤面の大きさだけ）。BattleScene が「どこへ寄せたいか」を渡す
#include "Point.h"   // 画面の上の点
#include "Settings.h"

class Input;
class Renderer3D;

class BattleCamera
{
public:
    static constexpr float ZOOM_MIN = 0.5f;
    static constexpr float ZOOM_MAX = 0.8f;
    static constexpr float ZOOM_SPEED = 0.1f;

    // ---- 基本
    void  Home(float px, float pz);                   // 初期位置（プレイヤーの少し奥・ズーム最大）へすぐ
    void  LookAt(float x, float z) { m_x = x; m_z = z; }
    float Zoom() const { return m_zoom; }
    void  Apply(Renderer3D* r) const;                 // 画面揺れと戦闘開始の動きを足してカメラを設定
    // 覚醒演出・タイトルなど、好きな位置で（tilt 1＝今までの角度）。low＝戦闘開始の低い角度へ寄せる割合（0〜1）
    static void ApplyAt(Renderer3D* r, float x, float z, float zoom, float tilt = 1.0f, float low = 0.0f);
    void  StartIntro(float arrive);                   // 戦闘開始：低い角度・寄りから、arrive 秒後に設定の角度へ着く

    // ---- 傾き（設定のカメラの傾き）。眺める時は斜め、カードを選んでいる間と、使った後の待ちの間は真上寄り
    void  UpdateTilt(bool aiming, CameraTilt mode, float dt);
    void  SnapTilt(CameraTilt mode) { m_tilt = (mode == CameraTilt::Off) ? 1.0f : 0.0f; }   // 戦闘の始まり：補間せずに合わせる（傾けたまま・切り替える物は斜めから）
    void  NotifyCardPlayed() { m_sincePlay = 0.0f; }   // カードを使った（ここから待ちを数える）

    // ---- 手での操作（ホイール：ズーム／右ドラッグ：パン／ホイールクリック：初期位置）
    // 戻り値：右クリックをドラッグせずに離した（＝カード選択を解除する合図）
    bool  HandleInput(Input& in, int cols, int rows, float px, float pz);
    bool  Dragging() const { return m_dragging || m_pinching || m_oneDrag; }
    bool  UserPanning() const { return (m_dragging && m_dragged) || m_pinching || m_oneDrag; }
    void  AllowOneFingerPan(bool on) { m_oneOk = on; }   // 指：1本指でなぞって動かしてよいか（触れ始めにシーンが決める）
    void  RequestHome() { m_homeRequest = true; }        // 戻すボタン（指）：次の HandleInput で初期位置へ（ホイールクリックと同じ扱い）
    bool  OneFingerPanned() const { return m_onePanned; } // 指：今の（最後の）1本指で、カメラを動かしたか（離した時のタップと区別）

    // ---- 狙いカメラ（カードでマスを選んでいる間だけ寄せる）
    void  BeginAimFrame() { m_autoMoving = false; }      // 毎フレーム、狙いの処理の前に
    bool  AimPan(float dX, float dZ, float speed, float dt);   // 寄せる（最初に元の位置を覚える）。動いたら true
    bool  AimFollow(float goalX, float goalZ, float dt);        // ゴーストへ（遊びつき）。動いたら true
    void  AimEnd();                                     // 選択が終わった → 移動していなければ元の位置へ戻す
    void  AimCancel() { m_aimPanned = false; m_aimReturning = false; }   // 手でパンした → 寄せた記録を捨てる
    void  SetAimKeep(bool keep) { m_aimKeep = keep; }   // 移動カードで動いた → 戻さない
    bool  AutoMoving() const { return m_autoMoving; }   // 今フレーム、狙いカメラが自動で動いたか

    // ---- この1フレームでプレイヤーがしたカメラ操作（カメラ操作のチュートリアルが見る）。HandleInput の最初で空にする
    struct UserOps { float pan = 0.0f; bool zoom = false, home = false; };   // pan＝右ドラッグで動かした量（ワールド）
    const UserOps& Ops() const { return m_ops; }

    // 毎フレーム：戦闘開始の動き・狙いから元に戻る動き
    void  Update(float dt);

private:
    void  HandleTouch(Input& in, int cols, int rows);         // 指：2本指でなぞる・ピンチ
    void  PanByScreen(float dx, float dy, int cols, int rows);   // 指：画面の上で動いた分だけ動かす（盤面が指についてくる向き）
    void  ClampToBoard(int cols, int rows);                    // 盤面の外へ行きすぎない
    float IntroLow() const;                                    // 戦闘開始の低い角度の割合（1＝始まり → 0＝設定の角度）

    static constexpr float AIM_FOLLOW_SPEED = 4.0f;   // ゴーストへ寄る速さ（大きいほど速い。手札に隠れるマスを出す時は 8）
    static constexpr float AIM_FOLLOW_START = 1.6f;   // ゴーストがこれ以上離れたら寄り始める（1マス＝1.1）
    static constexpr float TOUCH_PAN = 0.02f;         // 2本指でなぞった時の動く量（1px あたり。右ドラッグと同じ）
    static constexpr float TOUCH_DRAG_START = 12.0f;  // 1本指：これだけ動かしたら動き始める（論理 px。ただのタップと分ける）

    float m_x = 0.0f, m_z = 0.0f;        // 注視点
    float m_zoom = ZOOM_MAX;
    float m_tilt = 1.0f;                 // 0＝斜め 1＝真上寄り
    float m_sincePlay = 99.0f;           // 最後にカードを使ってからの秒
    float m_intro = -1.0f;               // 戦闘開始の動きの経過秒（-1＝していない）
    float m_introMove = 1.0f;            // 戦闘開始の、動いている秒

    bool  m_dragging = false;            // 右ボタンを押している
    bool  m_dragged = false;             // 押している間に動かした（単押しと区別）
    Point m_dragStart = { 0, 0 };
    bool  m_pinching = false;            // 指：2本で触れている
    float m_pinchX = 0.0f, m_pinchY = 0.0f, m_pinchDist = 0.0f;   // 前のフレームの2本指の真ん中と間の長さ
    bool  m_oneOk = false;               // 指：1本指で動かしてよい（触れ始めにシーンが決める）
    bool  m_oneDrag = false;             // 指：1本指で動かしている
    bool  m_onePanned = false;           // 指：今の1本指で動かした（次に触れるまで残す）
    float m_oneX = 0.0f, m_oneY = 0.0f;  // 指：1本指の前の位置（動き始める前は触れ始めた位置）
    bool  m_homeRequest = false;         // 戻すボタンが押された

    bool  m_aimPanned = false;           // この選択でカメラを寄せたか
    bool  m_aimKeep = false;             // 移動カードを使った → 戻さない
    bool  m_aimReturning = false;        // 元の位置へ戻している途中
    float m_aimStartX = 0.0f, m_aimStartZ = 0.0f;   // 寄せる前の位置
    bool  m_autoMoving = false;
    bool  m_ghostFollowing = false;      // 今、ゴーストへ寄っている途中か

    UserOps m_ops;                       // このフレームのプレイヤーのカメラ操作
};
