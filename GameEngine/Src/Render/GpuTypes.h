#pragma once

// 描画の「型」の窓口。ゲーム側は D3D・GL の型を直接書かず、ここの名前を使う
//   画像の中身（Gfx::Texture）は Gfx の中（Gfx_D3D11.cpp）だけが知っている。段階4b で GL 版も同じ名前で作る

namespace Gfx { struct Texture; }   // GPU に置いた画像（中身はここからは見えない）

// GPU に置いた画像の持ち手。TextureManager::Get などで受け取り、描く関数に渡す（消すのは持ち主の TextureManager などの方）
using TextureRef = const Gfx::Texture*;
