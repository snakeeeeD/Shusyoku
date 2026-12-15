#pragma once
#include <cstdlib>

// 小数の乱数。中身はゲーム全体の乱数（rand）なので、引く順番も今まで通り
//   種を決めるのは SceneManager の BootLoadSteps の1か所だけ
//   前は (float)rand() / RAND_MAX をあちこちで書いていた。RAND_MAX は Windows では 32767、ブラウザでは約21億と違うので、ここ1か所で数える
namespace Random
{
    // 0〜1（両端を含む）
    inline float Unit() { return (float)std::rand() / (float)RAND_MAX; }

    // a〜b
    inline float Range(float a, float b) { return a + (b - a) * Unit(); }
}
