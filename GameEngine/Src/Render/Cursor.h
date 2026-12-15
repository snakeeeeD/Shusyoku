#pragma once
// マウスカーソルの見た目。毎フレーム頭で Begin → シーンが Request → 描画の後に Apply
// 種類を増やす時は enum と FILES に1行ずつ（後ろほど優先）。絵は tools/cursors/make_cursors.py で作る
// 中身（SDL3 のカーソル）は Cursor.cpp。ここには SDL も Windows も出てこない
enum class CursorKind { Normal, Hover, Camera, Count };   // 後ろほど優先

namespace Cursor
{
    // { ふだんの絵, 左ボタンを押している間の絵（nullptr＝変えない） }
    inline const wchar_t* FILES[][2] = {
        { L"Assets/UI/Cursor/normal.cur", nullptr },
        { L"Assets/UI/Cursor/hover.cur",  L"Assets/UI/Cursor/hover_press.cur" },   // 押すと人差し指を折る
        { L"Assets/UI/Cursor/camera.cur", nullptr },
    };
    inline CursorKind s_want = CursorKind::Normal;

    void Load();     // 窓を作った後に1回
    void Unload();   // 窓を消す前に1回
    void Apply();    // 描画の後に毎フレーム。変わった時だけ差し替える
    void Reset();    // ふつうの矢印に戻す（デバッグの ImGui の窓の上に来た時。ImGui が自分でカーソルを決める）

    inline void Begin() { s_want = CursorKind::Normal; }
    inline void Request(CursorKind k) { if ((int)k > (int)s_want) s_want = k; }   // 優先度の高い方を残す
}
