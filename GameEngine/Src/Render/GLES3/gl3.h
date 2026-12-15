#pragma once
// ImGui の GL 版（imgui_impl_opengl3.cpp）が読みに行く GLES3 の .h の代わり（Windows には無いので）
//   中身は自前のローダーの GL の関数の表（GlApi.h）。ImGuiGL.cpp からだけ読まれる
#include "../GlApi.h"
