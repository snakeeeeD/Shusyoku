#pragma once
// 画面の絵を BMP に書き出す（Debug。F7）。D3D11 版と GL 版の描き方を、ピクセル単位で見比べるため（段階4f）
//   書き出すのは、窓に出す前の「画面の絵」（描く解像度のまま。ImGui は入らない）
//   置き場所：capture/<d3d11|gl>_<年月日_時分秒>.bmp（実行時のフォルダから）。見比べは tools/絵の見比べ.bat
namespace ScreenCapture
{
    void Request();           // 次のコマで書き出す（SceneManager。F7 を押した時）
    void SaveIfRequested();   // ゲームを描き終わった所で（main。ImGui より前）
}
