#pragma once
// GPU の窓口の「印」。描画の部品（SpriteRenderer・TextRenderer など）の Init が受け取る
//   中身は無い（GPU と画面は Gfx が持つ）。受け取る引数ごと消すのは、段階4の後にまとめて行う
struct Gpu {};
