#include "ImageFile.h"
#include <algorithm>
#include <climits>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <thread>

#pragma warning(push, 0)   // 外部ライブラリの警告は出さない（中身は触らない）
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO      // ファイルは自分で読む（日本語のパスも開けるように）
#include "External/stb/stb_image.h"
#pragma warning(pop)

bool ImageFile::Load(const std::filesystem::path& path, ImageRGBA& out)
{
    out = ImageRGBA{};
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    const std::streamsize size = f.tellg();
    if (size <= 0 || size > INT_MAX) return false;
    std::vector<uint8_t> bytes((size_t)size);
    f.seekg(0);
    if (!f.read(reinterpret_cast<char*>(bytes.data()), size)) return false;

    int w = 0, h = 0, comp = 0;
    stbi_uc* px = stbi_load_from_memory(bytes.data(), (int)size, &w, &h, &comp, 4);   // 何色の画像でも RGBA にそろえる
    if (!px) return false;
    out.w = w; out.h = h;
    out.pixels.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    return true;
}

void ImageFile::LoadMany(const std::vector<std::filesystem::path>& paths,
                         const std::function<void(size_t index, ImageRGBA& img, bool ok)>& onLoaded)
{
    const size_t n = paths.size();
    const unsigned hw = std::thread::hardware_concurrency();
    // 読む係の数：コアの数 − 1（1つは GPU に置く係＝呼んだ側に残す）。多すぎても速くならないので 8 まで
    const size_t workers = (std::min)(n, (size_t)std::clamp(hw > 1 ? hw - 1 : 1u, 1u, 8u));
    if (workers <= 1)   // コアが1つ（スレッドが使えない環境も）：順番に読む
    {
        for (size_t i = 0; i < n; i++) { ImageRGBA img; bool ok = Load(paths[i], img); onLoaded(i, img, ok); }
        return;
    }

    struct Done { size_t index = 0; ImageRGBA img; bool ok = false; };
    const size_t MAX_WAITING = workers * 2;   // 読み終わって GPU に置かれるのを待つ画像の上限
    std::mutex mtx;
    std::condition_variable cvDone, cvRoom;
    std::deque<Done> done;
    size_t next = 0;   // 次に読む番号（mtx で守る）

    auto work = [&] {
        for (;;)
        {
            size_t i;
            {
                std::unique_lock<std::mutex> lk(mtx);
                cvRoom.wait(lk, [&] { return next >= n || done.size() < MAX_WAITING; });
                if (next >= n) return;
                i = next++;
            }
            Done d;
            d.index = i;
            d.ok = Load(paths[i], d.img);
            {
                std::lock_guard<std::mutex> lk(mtx);
                done.push_back(std::move(d));
            }
            cvDone.notify_one();
        }
    };
    std::vector<std::thread> threads;
    for (size_t t = 0; t < workers; t++) threads.emplace_back(work);

    for (size_t got = 0; got < n; got++)   // 読めたものから、呼んだ側で受け取る
    {
        Done d;
        {
            std::unique_lock<std::mutex> lk(mtx);
            cvDone.wait(lk, [&] { return !done.empty(); });
            d = std::move(done.front());
            done.pop_front();
        }
        cvRoom.notify_one();
        onLoaded(d.index, d.img, d.ok);
    }
    for (auto& t : threads) t.join();
}
