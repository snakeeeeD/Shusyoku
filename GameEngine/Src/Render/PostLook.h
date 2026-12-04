#pragma once
#include "Renderer3D.h"

#include <string>

// 戦闘の画面の仕上げ（後処理・光る物・点光源）の数値。層ごとに Assets/Data/post_look.json に書く（コードに数値を持たない）
namespace PostLook
{
    struct Layer
    {
        Renderer3D::PostParams post;               // ブルーム・明るさ・色・ビネット
        float fxGlow = 1.0f;                       // エフェクトを何倍の明るさで描くか
        std::string glowDeco;                      // 光る飾り（テクスチャ名に含む文字。空なら無し）
        float decoGlow = 1.0f;                     // その倍率
        bool lights = false;                       // 点光源を使うか（"lights" を書いた層だけ）
        XMFLOAT3 ambient = { 1.0f, 1.0f, 1.0f };   // 背景（地面・光らない飾り）の明るさ。マスとキャラは暗くしない
        float lightCap = 1.0f;                     // 足した光の上限
        XMFLOAT4 decoLight = { 0, 0, 0, 0 };       // 光る飾りの光：rgb＝色×強さ w＝届く距離
    };
    const Layer& ForLayer(int layer);   // 無い層は layer 1、ファイルが無ければ何もしない値
    void Reload();                       // post_look.json を読み直す
    bool Apply(const std::string& text); // 中身（文字列）から読み直す（エフェクト調整エディタの「その場で反映」）。読めなければ false
}
