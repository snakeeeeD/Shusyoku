#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <vector>

// 画像ファイル（png / jpg）を、1画素4byte（RGBA）の並びに読む
//   中身は stb_image（どの機種でも動く）。GPU に置くのは TextureLoader の役目
//   前は Windows 専用の WIC で読んでいた（ブラウザ・スマホには無い）
struct ImageRGBA
{
    int w = 0, h = 0;
    std::vector<uint8_t> pixels;   // 左上から右へ、1画素 R,G,B,A の順。1行 w*4 byte
};

namespace ImageFile
{
    bool Load(const std::filesystem::path& path, ImageRGBA& out);   // 読めなければ false（out は空）

    // たくさんの画像を、複数のコアで同時に読む
    //   読めた順に onLoaded(何番目か, 画像, 読めたか) を「呼んだ側のスレッド」で呼ぶ（GPU に置くのはそこで）
    //   読み終わって待っている画像は数枚まで（全部を一度にメモリに持たない）
    void LoadMany(const std::vector<std::filesystem::path>& paths,
                  const std::function<void(size_t index, ImageRGBA& img, bool ok)>& onLoaded);
}
