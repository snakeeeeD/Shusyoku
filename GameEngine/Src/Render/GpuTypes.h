#pragma once

// 描画の「型」の窓口。ゲーム側は D3D の型を直接書かず、ここの名前を使う
//   今は D3D11 の型に別名を付けただけ（中身は同じ型なので、動きは変わらない）
//   段階4で GL 版（ブラウザ・スマホ）を作る時に、ここの中身を差し替える

struct ID3D11ShaderResourceView;   // d3d11.h を読まなくても名前だけ使えるように

// GPU に置いた画像の持ち手。TextureManager::Get などで受け取り、描く関数に渡す
using TextureRef = ID3D11ShaderResourceView*;
