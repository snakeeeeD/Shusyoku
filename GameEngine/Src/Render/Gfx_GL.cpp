// 描画の共通の窓口（Gfx.h）の GL 版（GLES3 / WebGL2）。GL の呼び出しは、ここに集める
//   GL 版の構成（DebugGL / ReleaseGL）だけでビルドされる（GFX_GL の印）
//   段階4b-3：GL の作業机（コンテキスト）・画面・塗りつぶし・表示。ほかはまだ何もしない（作った物は大きさだけ覚える）
//   4c で 2D、4d で 3D を本物にする
//
//   上下の向き：GL は「下から上」に行を数え、D3D は「上から下」。ここでは描き先の中身を D3D と同じ
//   「0行目＝上」で持つ（4c からシェーダーの出口で上下を返す）。そうすると、ビューポート（x, y）・
//   絵として読む時の uv・写すときの位置が、D3D 版とそのまま同じ数字で使える。
//   窓に出す時（Present）だけ、上下を返して写す。
#ifdef GFX_GL
#include "Gfx.h"
#include "GlApi.h"       // GL の関数の表（自前のローダー）
#include "PerfStats.h"
#include <SDL3/SDL.h>
#include <map>
#include <vector>
#include <string>

namespace Gfx
{
    struct Buffer
    {
        size_t bytes = 0;
    };

    struct Texture
    {
        int w = 0, h = 0;
        TexFormat format = TexFormat::RGBA8;
    };

    struct Program
    {
    };

    void BufferDeleter::operator()(Buffer* b) const { delete b; }
    void TextureDeleter::operator()(Texture* t) const { delete t; }

    namespace
    {
        SDL_Window* s_window = nullptr;
        SDL_GLContext s_context = nullptr;                              // GL の作業机
        int s_width = 0, s_height = 0;                                  // 画面の大きさ（描く解像度）
        GLuint s_screenFbo = 0, s_screenColor = 0;                      // 画面（描く解像度の絵。Present で窓の大きさに引き伸ばす）
        TextureRef s_target = nullptr;                                  // 今の描き先（nullptr＝画面）
        std::vector<TextureRef> s_targetStack;                          // PushRenderTarget で覚えた描き先
        std::map<std::wstring, std::unique_ptr<Program>> s_programs;    // "頂点|ピクセル" のパス → 組

        const char* GlString(GLenum name)
        {
            const GLubyte* s = glGetString(name);
            return s ? reinterpret_cast<const char*>(s) : "?";
        }
    }

    // ---------------- 用意・片付け・表示
    std::uint64_t PrepareWindow()
    {
        // GLES 3.0 の作業机を頼む（WebGL2 と同じ）。Windows ではグラボのドライバーの GLES を使う
        //   ドライバーに無ければ、SDL が exe の隣の libEGL.dll / libGLESv2.dll（ANGLE）を探す
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);     // 奥行きは自分で作る絵に持つ（窓の方には要らない）
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
        return SDL_WINDOW_OPENGL;
    }

    bool Init(SDL_Window* window, int width, int height)
    {
        s_window = window;
        s_width = width;
        s_height = height;

        s_context = SDL_GL_CreateContext(window);
        if (!s_context)
        {
            SDL_Log(u8"GL: 作業机を作れない（%s）", SDL_GetError());
            return false;
        }
        SDL_GL_MakeCurrent(window, s_context);
        SDL_GL_SetSwapInterval(0);   // 垂直同期は待たない（D3D 版の Present(0, 0) と同じ。コマの間隔は FramePacer がそろえる）
        if (!GlApi::Load())
            return false;
        SDL_Log("GL: %s / %s / %s / GLSL %s", GlString(GL_VENDOR), GlString(GL_RENDERER), GlString(GL_VERSION), GlString(GL_SHADING_LANGUAGE_VERSION));

        // 画面（描く解像度の絵）。窓の大きさとは別（D3D 版のスワップチェーンと同じく、表示の時に引き伸ばす）
        glGenRenderbuffers(1, &s_screenColor);
        glBindRenderbuffer(GL_RENDERBUFFER, s_screenColor);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
        glGenFramebuffers(1, &s_screenFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, s_screenFbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, s_screenColor);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            SDL_Log(u8"GL: 画面の絵を作れない");
            return false;
        }
        glViewport(0, 0, width, height);
        return glGetError() == GL_NO_ERROR;
    }

    void Shutdown()
    {
        s_programs.clear();
        s_targetStack.clear();
        s_target = nullptr;
        if (s_context)
        {
            if (s_screenFbo) glDeleteFramebuffers(1, &s_screenFbo);
            if (s_screenColor) glDeleteRenderbuffers(1, &s_screenColor);
            SDL_GL_DestroyContext(s_context);
        }
        s_screenFbo = s_screenColor = 0;
        s_context = nullptr;
        s_window = nullptr;
    }

    void Present()
    {
        // 画面の絵 → 窓。窓の大きさに引き伸ばし、上下を返す（中身は「0行目＝上」、窓は GL の決まりで「0行目＝下」）
        int dw = 0, dh = 0;
        SDL_GetWindowSizeInPixels(s_window, &dw, &dh);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_screenFbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glDisable(GL_SCISSOR_TEST);
        glBlitFramebuffer(0, 0, s_width, s_height, 0, dh, dw, 0, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        SDL_GL_SwapWindow(s_window);
        glBindFramebuffer(GL_FRAMEBUFFER, s_screenFbo);   // 次のコマも画面から
    }

    // ---------------- バッファ
    BufferPtr CreateBuffer(BufferKind, size_t bytes, const void*, bool)
    {
        BufferPtr b(new Buffer);
        b->bytes = bytes;
        return b;
    }

    void UpdateBuffer(Buffer*, const void*, size_t) {}

    // ---------------- 画像
    TexturePtr CreateTexture(int w, int h, TexFormat format, const void*, bool)
    {
        if (w <= 0 || h <= 0) return nullptr;
        TexturePtr t(new Texture);
        t->w = w; t->h = h; t->format = format;
        return t;
    }

    void UpdateTexture(Texture*, const void*, int, int, int) {}

    bool TextureSize(TextureRef texture, int& w, int& h)
    {
        w = texture ? texture->w : 0;
        h = texture ? texture->h : 0;
        return texture != nullptr;
    }

    std::uintptr_t NativeHandle(TextureRef) { return 0; }

    // ---------------- 描き先
    void SetRenderTarget(TextureRef target)
    {
        s_target = target;
        if (!target) glBindFramebuffer(GL_FRAMEBUFFER, s_screenFbo);   // 絵への描き先は 4c
    }
    void PushRenderTarget(TextureRef target, TextureRef)
    {
        s_targetStack.push_back(s_target);
        SetRenderTarget(target);
    }
    void PopRenderTarget()
    {
        if (s_targetStack.empty()) return;
        SetRenderTarget(s_targetStack.back());
        s_targetStack.pop_back();
    }
    void SetDepthTarget(TextureRef) {}

    void ClearColor(float r, float g, float b, float a)
    {
        if (s_target) return;   // 絵への描き先は 4c（今は画面だけ。絵を塗るつもりで画面を塗らないように）
        glClearColor(r, g, b, a);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    void ClearDepth(TextureRef) {}

    bool CopyCurrentTarget(TexturePtr& dst, bool* remade)
    {
        if (remade) *remade = false;
        if (!dst || dst->w != s_width || dst->h != s_height)   // 画面の大きさに合わせる
        {
            dst = CreateTexture(s_width, s_height, TexFormat::BGRA8, nullptr, true);
            if (remade) *remade = true;
        }
        return dst != nullptr;
    }

    void SetViewport(float x, float y, float w, float h)
    {
        glViewport((GLint)x, (GLint)y, (GLsizei)w, (GLsizei)h);   // 中身は「0行目＝上」なので、D3D と同じ数字のまま
    }

    struct StateGuard::Saved {};
    StateGuard::StateGuard() : m_saved(std::make_unique<Saved>()) {}
    StateGuard::~StateGuard() = default;

    // ---------------- シェーダー
    const Program* GetProgram(const wchar_t* vsPath, const wchar_t* psPath, const VertexAttr*, int)
    {
        const std::wstring key = std::wstring(vsPath) + L"|" + psPath;
        auto it = s_programs.find(key);
        if (it != s_programs.end()) return it->second.get();
        auto p = std::make_unique<Program>();
        const Program* raw = p.get();
        s_programs[key] = std::move(p);
        return raw;
    }

    // ---------------- 描く
    void SetProgram(const Program*) {}
    void SetVertexBuffer(const Buffer*, int) {}
    void SetIndexBuffer(const Buffer*) {}
    void SetUniform(int, int, const Buffer*) {}
    void SetTexture(int, TextureRef) {}
    void SetSampler(int, Sampler) {}
    void SetBlend(Blend) {}
    void SetDepth(Depth) {}
    void SetCull(Cull) {}
    void Draw(int, int) { PerfStats::CountDraw(); }
    void DrawIndexed(int, int, int) { PerfStats::CountDraw(); }
}
#endif
