// ImGui の GL 版の描き方（External/imgui/backends/imgui_impl_opengl3.cpp）を、ここで1回だけビルドする
//   GLES3 として動かす（IMGUI_IMPL_OPENGL_ES3）。GL の関数は自前のローダー（GlApi.h）の物を使う
//   ImGui の方は GLES3 の .h（<GLES3/gl3.h>）を読みに行くので、同じ名前の Render/GLES3/gl3.h から GlApi.h を読ませる
#ifdef GFX_GL
#define IMGUI_IMPL_OPENGL_ES3
#include "backends/imgui_impl_opengl3.cpp"
#endif
