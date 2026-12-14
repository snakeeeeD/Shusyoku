#pragma once
// シェーダーを一度だけ作って、使い回す（2回目からはファイルを読まない・コンパイルしない・作り直さない）
//   今までは描画の部品（SpriteRenderer・Renderer3D など）を作るたびにコンパイルしていた（戦闘に入るたびに約190ms）
//   作ったものはここが持ち続け、終了時（main の CleanupDevice）に Clear で手放す
//   戻り値はここが持っているもの。受け取る側は ComPtr に入れてよい（入れると参照が1つ増えるだけ）
#include <d3d11.h>

namespace ShaderCache
{
    // path＝.hlsl のファイル（入口の関数は main）。失敗したら nullptr（エラーの中身は出力ウィンドウへ）
    ID3D11VertexShader* VS(ID3D11Device* device, const wchar_t* path);
    ID3D11PixelShader*  PS(ID3D11Device* device, const wchar_t* path);

    // 頂点の並び（入力レイアウト）。頂点シェーダー vsPath と組にして1つだけ作る（同じ vsPath には同じ desc を渡すこと）
    ID3D11InputLayout*  Layout(ID3D11Device* device, const wchar_t* vsPath, const D3D11_INPUT_ELEMENT_DESC* desc, UINT count);

    void Clear();   // 全部手放す（デバイスを消す前に呼ぶ）
}
