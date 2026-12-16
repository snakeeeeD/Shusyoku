// 描画の共通の窓口（Gfx.h）の GL 版（GLES3 / WebGL2）。GL の呼び出しは、ここに集める
//   GL 版の構成（DebugGL / ReleaseGL）だけでビルドされる（GFX_GL の印）
//
//   上下の向き：GL は「下から上」に行を数え、D3D は「上から下」。ここでは描き先の中身を D3D と同じ
//   「0行目＝上」で持つ（シェーダーは tools/shader_gl.py の変換で、頂点シェーダーの出口で上下を返してある）。
//   そうすると、ビューポート（x, y）・絵として読む時の uv・写すときの位置が、D3D 版とそのまま同じ数字で使える。
//   窓に出す時（Present）だけ、上下を返して写す。
//
//   シェーダーは Shaders/GL/○○.glsl（Shaders/○○.hlsl から変換した物）。名前で番号をつなぐ
//     頂点の入口 in_var_POSITION など／定数 CB0 → b0／絵 tex1_s1 → t1 の絵を s1 の読み方で
//
//   GL は「今つながっている物」を覚えておく仕組みなので、ここでも今の設定（s_state）を覚えておき、
//   描く直前（ApplyForDraw）に、シェーダーが使う物だけをつなぐ。D3D 版と同じ順番で呼べば、同じ結果になる
#ifdef GFX_GL
#include "Gfx.h"
#include "GlApi.h"       // GL の関数の表（自前のローダー）
#include "PerfStats.h"
#include <SDL3/SDL.h>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace Gfx
{
    struct Buffer
    {
        GLuint id = 0;
        GLenum target = GL_ARRAY_BUFFER;
        size_t bytes = 0;
        bool dynamic = false;
    };

    struct Texture
    {
        GLuint id = 0;
        int w = 0, h = 0;
        TexFormat format = TexFormat::RGBA8;
    };

    struct Program
    {
        GLuint id = 0;
        struct Attr { GLuint loc; GLint components; int offset; };
        std::vector<Attr> attrs;                       // 頂点の入口（使われていない物は入れない）
        struct Tex { int unit; int sampler; };        // 絵の番号（t）と読み方の番号（s）。GL の絵の差し込み口は t と同じ番号
        std::vector<Tex> textures;
        struct Block { int slot; GLint bytes; };      // 使う定数の箱（CB<番号>）と、その大きさ
        std::vector<Block> blocks;
        std::wstring name;                            // "頂点|ピクセル" のパス（知らせに出す）
        mutable unsigned warned = 0;                  // 知らせを出した箱の番号（ビット。1回だけ出す）
    };

    namespace
    {
        constexpr int MAX_SLOTS = 8;                  // 定数・絵・読み方の番号（HLSL の b / t / s）は 0〜7 まで
        constexpr GLuint SCRATCH_UNIT = 15;           // 絵を作る・書き換える時に使う差し込み口（描く時の 0〜7 を乱さない）

        struct Viewport { float x = 0, y = 0, w = 0, h = 0; };

        // 今の設定（D3D 版で言えば、つないである物）。StateGuard はこれを覚えて戻す
        struct State
        {
            const Program* program = nullptr;
            const Buffer* vertex = nullptr;
            int stride = 0;
            const Buffer* index = nullptr;
            const Buffer* uniforms[MAX_SLOTS] = {};
            TextureRef textures[MAX_SLOTS] = {};
            Sampler samplers[MAX_SLOTS] = {};
            Blend blend = Blend::Opaque;
            Depth depth = Depth::Off;
            Cull cull = Cull::None;
            TextureRef target = nullptr;              // 描き先（nullptr＝画面）
            TextureRef depthTarget = nullptr;         // 奥行き（nullptr＝使わない）
            bool depthOnly = false;                   // 色は描かない（PushDepthTarget。落ち影）
            Viewport viewport;
        };
        State s_state;
        std::vector<State> s_targetStack;             // PushRenderTarget で覚えた描き先・奥行き・ビューポート（State の一部だけ使う）

        SDL_Window* s_window = nullptr;
        SDL_GLContext s_context = nullptr;            // GL の作業机
        int s_width = 0, s_height = 0;                // 画面の大きさ（描く解像度）
        TexturePtr s_screen;                          // 画面（描く解像度の絵。Present で窓の大きさに引き伸ばす）
        GLuint s_drawFbo = 0;                         // 描く時の描き先（色と奥行きを、その時の絵に付け替える）
        GLuint s_readFbo = 0, s_copyFbo = 0;          // 写す時の、元と先（Present・CopyCurrentTarget・ClearDepth）
        GLuint s_vao = 0;                             // 頂点の並び（1つだけ作って、ずっとつないでおく）
        GLuint s_samplers[(int)Sampler::Count] = {};

        // GL に今つながっている物（同じ物をつなぎ直さないように）
        GLuint s_attachedColor = 0, s_attachedDepth = 0;
        GLuint s_boundTex[MAX_SLOTS] = {}, s_boundSampler[MAX_SLOTS] = {};
        GLuint s_boundIndex = 0;
        GLuint s_boundUbo[MAX_SLOTS] = {};            // 定数の箱
        GLuint s_zeroUbo = 0;                         // 0 だけが入った箱（つないでいない番号に、代わりにつなぐ）
        GLint s_zeroBytes = 0;
        GLuint s_enabledAttrs = 0;                    // 使っている頂点の入口（ビット）
        bool s_attrsDirty = true;                     // シェーダー・頂点バッファ・stride が変わった
        GLuint s_activeUnit = ~0u;
        bool s_overlay = false;                       // BeginOverlay の後（画面はもう窓に写した）

        std::map<std::wstring, std::unique_ptr<Program>> s_programs;   // "頂点|ピクセル" のパス → 組

        const char* GlString(GLenum name)
        {
            const GLubyte* s = glGetString(name);
            return s ? reinterpret_cast<const char*>(s) : "?";
        }

        void ActiveUnit(GLuint unit)
        {
            if (s_activeUnit == unit) return;
            glActiveTexture(GL_TEXTURE0 + unit);
            s_activeUnit = unit;
        }

        // ---- 絵の並び（GL の3つの数字：GPU での持ち方・送る画素の並び・1色の型）
        struct GlFormat { GLint internal; GLenum format; GLenum type; int bytesPerPixel; };
        GlFormat ToGl(TexFormat f)
        {
            switch (f)
            {
            case TexFormat::R8:         return { GL_R8, GL_RED, GL_UNSIGNED_BYTE, 1 };
            case TexFormat::R11G11B10F: return { GL_R11F_G11F_B10F, GL_RGB, GL_UNSIGNED_INT_10F_11F_11F_REV, 4 };
            case TexFormat::Depth:      return { GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT, 4 };
            default:                    return { GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, 4 };   // RGBA8・BGRA8（GL では RGBA の並びで持つ）
            }
        }

        // ---- 描き先：色と奥行きを、描く時の描き先（s_drawFbo）に付ける
        void ApplyTarget()
        {
            const TextureRef color = s_state.depthOnly ? nullptr : (s_state.target ? s_state.target : s_screen.get());
            const GLuint c = color ? color->id : 0;
            const GLuint d = s_state.depthTarget ? s_state.depthTarget->id : 0;
            glBindFramebuffer(GL_FRAMEBUFFER, s_drawFbo);
            if (c == s_attachedColor && d == s_attachedDepth) return;
            if (c != s_attachedColor) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, c, 0);
            if (d != s_attachedDepth) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, d, 0);
            s_attachedColor = c;
            s_attachedDepth = d;
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                SDL_Log(u8"GL: この絵には描けない（並び %d。小数の絵は GPU が対応していないと描けない）", color ? (int)color->format : -1);
        }

        // HDR の描き先の絵の中身を用意する。GLES3 では、小数の絵に描けるかは GPU しだい（拡張機能 EXT_color_buffer_float）
        //   描けるか実際に試して、だめなら半分の精度の小数（RGBA16F）→ 8bit（RGBA8）の順に代える
        //   8bit は 1 より明るい色を持てないので、光のにじみ（ブルーム）と光る物が弱くなる。色の調整・ビネット・帯のぼかしは同じ
        void StorageForHdrTarget(GLuint tex, int w, int h)
        {
            struct Try { GLint internal; GLenum format, type; const char* note; };
            static const Try tries[] = {
                { GL_R11F_G11F_B10F, GL_RGB, GL_UNSIGNED_INT_10F_11F_11F_REV, u8"R11G11B10F" },
                { GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, u8"RGBA16F（小数の絵に描けないので、半分の精度の小数で代用）" },
                { GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, u8"RGBA8（小数の絵に描けないので 8bit で代用。光のにじみが弱くなる）" },
            };
            static int s_choice = -1;   // 一度決めたら、後の絵も同じ並びにする（写す時は、元と先の並びがそろっていないといけない）
            if (s_choice >= 0)
            {
                const Try& c = tries[s_choice];
                glTexImage2D(GL_TEXTURE_2D, 0, c.internal, w, h, 0, c.format, c.type, nullptr);
                return;
            }
            int first = 0;
            if (const char* e = SDL_getenv("TOS_GL_HDR"))   // 試す用：16f＝半分の精度から、8＝8bit から（代わりの見た目を、描ける GPU でも確かめられる）
                first = (SDL_strcmp(e, "16f") == 0) ? 1 : (SDL_strcmp(e, "8") == 0) ? 2 : 0;
            s_choice = 2;   // 全部だめでも、最後の 8bit は GLES3 なら必ず描ける
            for (int i = first; i < 3; i++)
            {
                glTexImage2D(GL_TEXTURE_2D, 0, tries[i].internal, w, h, 0, tries[i].format, tries[i].type, nullptr);
                glBindFramebuffer(GL_FRAMEBUFFER, s_copyFbo);   // 写す用の描き先に付けて、描けるか聞く
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
                const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
                if (ok) { s_choice = i; break; }
            }
            glBindFramebuffer(GL_FRAMEBUFFER, s_drawFbo);   // 描く時の描き先に戻す（付けている物は変えていない）
            SDL_Log(u8"GL: HDR の描き先は %s", tries[s_choice].note);
        }

        void ApplyViewport()
        {
            const Viewport& v = s_state.viewport;
            glViewport((GLint)v.x, (GLint)v.y, (GLsizei)v.w, (GLsizei)v.h);   // 中身は「0行目＝上」なので、D3D と同じ数字のまま
        }

        // ---- 描く直前に：頂点の入口・番号の並び・絵と読み方を、今のシェーダーが使う分だけつなぐ
        // 0 だけが入った定数の箱（要る大きさまで広げる）
        GLuint ZeroUniform(GLint bytes)
        {
            if (bytes > s_zeroBytes)
            {
                if (!s_zeroUbo) glGenBuffers(1, &s_zeroUbo);
                const std::vector<char> zeros((size_t)bytes, 0);
                glBindBuffer(GL_UNIFORM_BUFFER, s_zeroUbo);
                glBufferData(GL_UNIFORM_BUFFER, bytes, zeros.data(), GL_STATIC_DRAW);
                s_zeroBytes = bytes;
                for (GLuint& b : s_boundUbo) if (b == s_zeroUbo) b = 0;   // 広げたので、つなぎ直す
            }
            return s_zeroUbo;
        }

        void ApplyForDraw()
        {
            const Program* p = s_state.program;
            if (s_attrsDirty && p && s_state.vertex)
            {
                glBindBuffer(GL_ARRAY_BUFFER, s_state.vertex->id);
                GLuint used = 0;
                for (const Program::Attr& a : p->attrs)
                {
                    glVertexAttribPointer(a.loc, a.components, GL_FLOAT, GL_FALSE, s_state.stride,
                        reinterpret_cast<const void*>((std::uintptr_t)a.offset));
                    used |= 1u << a.loc;
                }
                for (GLuint i = 0; i < 16; i++)
                {
                    const GLuint bit = 1u << i;
                    if ((used & bit) && !(s_enabledAttrs & bit)) glEnableVertexAttribArray(i);
                    if (!(used & bit) && (s_enabledAttrs & bit)) glDisableVertexAttribArray(i);
                }
                s_enabledAttrs = used;
                s_attrsDirty = false;
            }
            const GLuint ib = s_state.index ? s_state.index->id : 0;
            if (ib != s_boundIndex)
            {
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib);
                s_boundIndex = ib;
            }
            if (!p) return;
            // 定数の箱：D3D11 は、つないでいない箱を「全部 0」として読む。WebGL は、つないでいない箱があると描かない
            //   → つないでいない番号には、0 の入った箱をつなぐ（D3D11 と同じ動きになる）
            for (const Program::Block& b : p->blocks)
            {
                const Buffer* buf = s_state.uniforms[b.slot];
                if (buf && (GLint)buf->bytes >= b.bytes) continue;   // つないである（SetUniform がつないだ）
                if (buf && !(p->warned & (1u << b.slot)))
                {
                    p->warned |= 1u << b.slot;
                    SDL_Log(u8"GL: 定数の箱 CB%d が小さい（%d < %d バイト）%ls", b.slot, (int)buf->bytes, (int)b.bytes, p->name.c_str());
                }
                if (buf) continue;   // 小さい箱は、そのまま（中身が要る。直すのは使う側）
                const GLuint id = ZeroUniform(b.bytes);
                if (s_boundUbo[b.slot] != id)
                {
                    glBindBufferBase(GL_UNIFORM_BUFFER, (GLuint)b.slot, id);
                    s_boundUbo[b.slot] = id;
                }
            }
            for (const Program::Tex& t : p->textures)
            {
                const TextureRef tex = s_state.textures[t.unit];
                const GLuint id = tex ? tex->id : 0;
                if (s_boundTex[t.unit] != id)
                {
                    ActiveUnit((GLuint)t.unit);
                    glBindTexture(GL_TEXTURE_2D, id);
                    s_boundTex[t.unit] = id;
                }
                const GLuint smp = s_samplers[(int)s_state.samplers[t.sampler]];
                if (s_boundSampler[t.unit] != smp)
                {
                    glBindSampler((GLuint)t.unit, smp);
                    s_boundSampler[t.unit] = smp;
                }
            }
        }

        // ---- 読み方（D3D 版の SamplerState と同じ中身）
        void MakeSamplers()
        {
            glGenSamplers((GLsizei)Sampler::Count, s_samplers);
            for (int i = 0; i < (int)Sampler::Count; i++)
            {
                const GLuint s = s_samplers[i];
                const GLint wrap = (i == (int)Sampler::LinearWrap) ? GL_REPEAT : GL_CLAMP_TO_EDGE;
                glSamplerParameteri(s, GL_TEXTURE_MIN_FILTER, GL_LINEAR);   // 絵は縮小版（ミップマップ）を持たないので、なめらかに読むだけ
                glSamplerParameteri(s, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glSamplerParameteri(s, GL_TEXTURE_WRAP_S, wrap);
                glSamplerParameteri(s, GL_TEXTURE_WRAP_T, wrap);
            }
            // 落ち影：比べてから混ぜる。GLES3 には「絵の外は 1.0」の設定が無いので、端を伸ばす
            //   影の絵のふちには、ふつう何も描かれていない（＝一番奥 1.0）ので、絵の外も「影なし」になる
            const GLuint sc = s_samplers[(int)Sampler::ShadowCompare];
            glSamplerParameteri(sc, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
            glSamplerParameteri(sc, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        }

        // ---- シェーダー
        std::string LoadGlsl(const wchar_t* hlslPath)
        {
            // Shaders/○○.hlsl → Shaders/GL/○○.glsl（パスは英数字だけなので、そのまま1文字ずつ写す）
            std::string path;
            for (const wchar_t* p = hlslPath; *p; p++) path += (char)*p;
            const size_t slash = path.find_last_of("/\\");
            const size_t dot = path.rfind(".hlsl");
            if (dot == std::string::npos) return {};
            path = path.substr(0, slash + 1) + "GL/" + path.substr(slash + 1, dot - slash - 1) + ".glsl";
            std::ifstream f(path, std::ios::binary);
            if (!f)
            {
                SDL_Log(u8"GL: シェーダーが無い（%s）。tools/シェーダーGL変換.bat で作る", path.c_str());
                return {};
            }
            std::stringstream ss;
            ss << f.rdbuf();
            return ss.str();
        }

        GLuint Compile(GLenum type, const std::string& text, const wchar_t* path)
        {
            const GLuint s = glCreateShader(type);
            const GLchar* src = text.c_str();
            glShaderSource(s, 1, &src, nullptr);
            glCompileShader(s);
            GLint ok = 0;
            glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
            if (!ok)
            {
                GLint len = 0;
                glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
                std::string log((size_t)(len > 1 ? len : 1), '\0');
                glGetShaderInfoLog(s, (GLsizei)log.size(), nullptr, log.data());
                SDL_Log(u8"GL: シェーダーの翻訳に失敗（%ls）\n%s", path, log.c_str());
                glDeleteShader(s);
                return 0;
            }
            return s;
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
#ifdef __EMSCRIPTEN__
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);     // ブラウザ：窓は透けない（透けると、ブラウザがページの色と混ぜて出す）
#else
        SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
#endif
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

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);   // 画素の行は、すき間なく並んでいる（R8 の字の一覧表など、1行が4の倍数でなくても）
        glGenVertexArrays(1, &s_vao);
        glBindVertexArray(s_vao);
        glGenFramebuffers(1, &s_drawFbo);
        glGenFramebuffers(1, &s_readFbo);
        glGenFramebuffers(1, &s_copyFbo);
        MakeSamplers();

        // 画面（描く解像度の絵）。窓の大きさとは別（D3D 版のスワップチェーンと同じく、表示の時に引き伸ばす）
        s_screen = CreateTexture(width, height, TexFormat::RGBA8, nullptr, true);
        if (!s_screen) return false;
        s_state = State{};
        s_state.viewport = { 0, 0, (float)width, (float)height };
        SetBlend(Blend::Opaque);
        SetDepth(Depth::Off);
        SetCull(Cull::None);
        ApplyTarget();
        ApplyViewport();
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            SDL_Log(u8"GL: 画面の絵を作れない");
            return false;
        }
        return glGetError() == GL_NO_ERROR;
    }

    void Shutdown()
    {
        s_targetStack.clear();
        s_state = State{};
        if (s_context)
        {
            for (auto& [key, p] : s_programs) glDeleteProgram(p->id);
            s_screen.reset();
            glDeleteSamplers((GLsizei)Sampler::Count, s_samplers);
            const GLuint fbos[] = { s_drawFbo, s_readFbo, s_copyFbo };
            glDeleteFramebuffers(3, fbos);
            glDeleteVertexArrays(1, &s_vao);
            if (s_zeroUbo) glDeleteBuffers(1, &s_zeroUbo);
            SDL_GL_DestroyContext(s_context);
        }
        s_programs.clear();
        s_drawFbo = s_readFbo = s_copyFbo = s_vao = 0;
        s_zeroUbo = 0;
        s_zeroBytes = 0;
        for (GLuint& b : s_boundUbo) b = 0;
        s_context = nullptr;
        s_window = nullptr;
    }

    bool ResizeScreen(int width, int height)
    {
        TexturePtr t = CreateTexture(width, height, TexFormat::RGBA8, nullptr, true);
        if (!t) return false;
        s_screen = std::move(t);   // 古い絵は消える（描き先に付けていた印も外れる）
        s_width = width;
        s_height = height;
        s_state.viewport = { 0, 0, (float)width, (float)height };
        ApplyTarget();
        ApplyViewport();
        return true;
    }

    void BeginOverlay()
    {
        // 画面の絵 → 窓。窓の大きさに引き伸ばし、上下を返す（中身は「0行目＝上」、窓は GL の決まりで「0行目＝下」）
        int dw = 0, dh = 0;
        SDL_GetWindowSizeInPixels(s_window, &dw, &dh);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_readFbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_screen->id, 0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitFramebuffer(0, 0, s_width, s_height, 0, dh, dw, 0, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        // この後は窓に直接描く（ImGui は GL の決まりどおり「0行目＝下」で描くので、窓ならそのまま合う）
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);   // 透明度だけ書く設定のままだと、ImGui が見えない
        s_overlay = true;
    }

    void Present()
    {
#ifdef _DEBUG
        // GL の失敗は、呼んだ所では止まらずに記録だけ残る。1コマに1回まとめて見る（同じ失敗を何度も出さないよう、最初の数回だけ）
        static int s_reported = 0;
        for (GLenum e = glGetError(); e != GL_NO_ERROR && s_reported < 10; e = glGetError(), s_reported++)
            SDL_Log(u8"GL: 失敗 0x%04X", e);
#endif
        if (!s_overlay) BeginOverlay();   // ImGui が無い時（Release）も、ここで窓に写す
        SDL_GL_SwapWindow(s_window);
        s_overlay = false;
        ApplyTarget();            // 描き先を戻す（次のコマも、今の描き先から）
        SetBlend(s_state.blend);  // 色を書く・書かないの設定も戻す
    }

    // ---------------- バッファ
    void BufferDeleter::operator()(Buffer* b) const
    {
        if (!b) return;
        if (s_context)
        {
            if (b->id == s_boundIndex) s_boundIndex = 0;   // 消すと GL の方では外れる。覚えている方も合わせる
            glDeleteBuffers(1, &b->id);
        }
        delete b;
    }

    BufferPtr CreateBuffer(BufferKind kind, size_t bytes, const void* init, bool dynamic)
    {
        BufferPtr b(new Buffer);
        b->bytes = bytes;
        b->dynamic = dynamic;
        b->target = (kind == BufferKind::Index16) ? GL_ELEMENT_ARRAY_BUFFER
                  : (kind == BufferKind::Uniform) ? GL_UNIFORM_BUFFER : GL_ARRAY_BUFFER;
        glGenBuffers(1, &b->id);
        glBindBuffer(b->target, b->id);
        glBufferData(b->target, (GLsizeiptr)bytes, init, dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
        if (b->target == GL_ELEMENT_ARRAY_BUFFER) s_boundIndex = b->id;   // 番号の並びは、つなぐと今の頂点の並びに付く
        return b;
    }

    void UpdateBuffer(Buffer* buffer, const void* data, size_t bytes)
    {
        if (!buffer) return;
        glBindBuffer(buffer->target, buffer->id);
        if (buffer->dynamic)   // 前の中身は捨てて、書き直す（GPU がまだ使っていても待たない。D3D 版の WRITE_DISCARD と同じ）
            glBufferData(buffer->target, (GLsizeiptr)buffer->bytes, nullptr, GL_DYNAMIC_DRAW);
        glBufferSubData(buffer->target, 0, (GLsizeiptr)bytes, data);
        if (buffer->target == GL_ELEMENT_ARRAY_BUFFER) s_boundIndex = buffer->id;
    }

    // ---------------- 画像
    void TextureDeleter::operator()(Texture* t) const
    {
        if (!t) return;
        if (s_context)
        {
            // 消した番号は、次に作る絵に使い回される。つながっていると覚えている所から外しておく
            for (GLuint& b : s_boundTex) if (b == t->id) b = 0;
            if (s_attachedColor == t->id) s_attachedColor = ~0u;
            if (s_attachedDepth == t->id) s_attachedDepth = ~0u;
            glDeleteTextures(1, &t->id);
        }
        delete t;
    }

    TexturePtr CreateTexture(int w, int h, TexFormat format, const void* pixels, bool renderTarget)
    {
        if (w <= 0 || h <= 0) return nullptr;
        TexturePtr t(new Texture);
        t->w = w; t->h = h; t->format = format;
        const GlFormat f = ToGl(format);

        std::vector<std::uint8_t> swapped;
        if (pixels && format == TexFormat::BGRA8)   // GL は BGRA の並びを送れないので、青と赤を入れ替えてから送る
        {
            const std::uint8_t* src = static_cast<const std::uint8_t*>(pixels);
            swapped.assign(src, src + (size_t)w * h * 4);
            for (size_t i = 0; i < swapped.size(); i += 4) std::swap(swapped[i], swapped[i + 2]);
            pixels = swapped.data();
        }

        glGenTextures(1, &t->id);
        ActiveUnit(SCRATCH_UNIT);
        glBindTexture(GL_TEXTURE_2D, t->id);
        if (renderTarget && format == TexFormat::R11G11B10F)
            StorageForHdrTarget(t->id, w, h);   // GPU が描ける並びで持つ（描けなければ代わりの並び）
        else
            glTexImage2D(GL_TEXTURE_2D, 0, f.internal, w, h, 0, f.format, f.type, pixels);   // 0行目から順に入る（「0行目＝上」のまま）
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);   // 読み方は描く時に付け替えるが、絵の側も「縮小版なし」にしておく
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return t;
    }

    void UpdateTexture(Texture* texture, const void* pixels, int rowBytes, int y0, int y1)
    {
        if (!texture) return;
        if (y1 < 0 || y1 > texture->h) y1 = texture->h;
        if (y0 < 0) y0 = 0;
        if (y0 >= y1) return;
        const GlFormat f = ToGl(texture->format);
        ActiveUnit(SCRATCH_UNIT);
        glBindTexture(GL_TEXTURE_2D, texture->id);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, rowBytes / f.bytesPerPixel);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, y0, texture->w, y1 - y0, f.format, f.type,
            static_cast<const std::uint8_t*>(pixels) + (size_t)y0 * rowBytes);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }

    bool TextureSize(TextureRef texture, int& w, int& h)
    {
        w = texture ? texture->w : 0;
        h = texture ? texture->h : 0;
        return texture != nullptr;
    }

    std::uintptr_t NativeHandle(TextureRef texture)
    {
        return texture ? texture->id : 0;   // ImGui の GL 版は絵の番号を受け取る
    }

    // ---------------- 描き先
    void SetRenderTarget(TextureRef target)
    {
        s_state.target = target;
        s_state.depthTarget = nullptr;   // D3D 版と同じく、奥行きは外れる
        s_state.depthOnly = false;
        ApplyTarget();
    }

    void PushRenderTarget(TextureRef target, TextureRef depth)
    {
        s_targetStack.push_back(s_state);
        s_state.target = target;
        s_state.depthTarget = depth;
        s_state.depthOnly = false;
        ApplyTarget();   // ビューポートは変えない（変える時は SetViewport）
    }

    void PushDepthTarget(TextureRef depth)
    {
        s_targetStack.push_back(s_state);
        s_state.target = nullptr;
        s_state.depthTarget = depth;
        s_state.depthOnly = true;   // 色の描き先は無し（GL は奥行きだけの描き先も作れる）
        ApplyTarget();
    }

    void PopRenderTarget()
    {
        if (s_targetStack.empty()) return;
        const State& saved = s_targetStack.back();
        s_state.target = saved.target;
        s_state.depthTarget = saved.depthTarget;
        s_state.depthOnly = saved.depthOnly;
        s_state.viewport = saved.viewport;
        s_targetStack.pop_back();
        ApplyTarget();
        ApplyViewport();
    }

    void SetDepthTarget(TextureRef depth)
    {
        s_state.depthTarget = depth;
        ApplyTarget();
    }

    void ClearColor(float r, float g, float b, float a)
    {
        // GL の塗りつぶしは「色を書く・書かない」の設定に従う。D3D と同じく、いつも全部を塗る
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClearColor(r, g, b, a);
        glClear(GL_COLOR_BUFFER_BIT);
        SetBlend(s_state.blend);
    }

    void ClearDepth(TextureRef depth)
    {
        // D3D と同じく、今つないでいなくても、その奥行きを消す（写す用の描き先に一度だけ付けて消す）
        if (!depth) return;
        glBindFramebuffer(GL_FRAMEBUFFER, s_copyFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth->id, 0);
        glDepthMask(GL_TRUE);
        glClearDepthf(1.0f);
        glClear(GL_DEPTH_BUFFER_BIT);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
        SetDepth(s_state.depth);
        ApplyTarget();
    }

    bool CopyCurrentTarget(TexturePtr& dst, bool* remade)
    {
        if (remade) *remade = false;
        if (s_state.depthOnly) return false;   // 色の描き先が無い
        const TextureRef src = s_state.target ? s_state.target : s_screen.get();
        if (!src) return false;
        if (!dst || dst->w != src->w || dst->h != src->h || dst->format != src->format)   // 写すには、大きさも並びも同じでないといけない
        {
            dst = CreateTexture(src->w, src->h, src->format, nullptr, true);
            if (!dst) return false;
            if (remade) *remade = true;
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_readFbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, src->id, 0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_copyFbo);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dst->id, 0);
        glBlitFramebuffer(0, 0, src->w, src->h, 0, 0, src->w, src->h, GL_COLOR_BUFFER_BIT, GL_NEAREST);   // 同じ向きのまま写す
        ApplyTarget();
        return true;
    }

    bool ReadScreen(std::vector<std::uint8_t>& rgba, int& w, int& h)
    {
        if (!s_screen) return false;
        w = s_width; h = s_height;
        rgba.resize((size_t)w * h * 4);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, s_readFbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_screen->id, 0);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());   // 中身は「0行目＝上」なので、読んだ順のまま
        ApplyTarget();
        return true;
    }

    void SetViewport(float x, float y, float w, float h)
    {
        s_state.viewport = { x, y, w, h };
        ApplyViewport();
    }

    // ---------------- 設定を覚えて戻す（今の設定をまるごと覚えて、消える時に1つずつ設定し直す）
    struct StateGuard::Saved
    {
        State state;
    };

    StateGuard::StateGuard() : m_saved(std::make_unique<Saved>())
    {
        m_saved->state = s_state;
    }

    StateGuard::~StateGuard()
    {
        const State& s = m_saved->state;
        SetProgram(s.program);
        SetVertexBuffer(s.vertex, s.stride);
        SetIndexBuffer(s.index);
        for (int i = 0; i < MAX_SLOTS; i++)
        {
            SetUniform(VS | PS, i, s.uniforms[i]);
            SetTexture(i, s.textures[i]);
            SetSampler(i, s.samplers[i]);
        }
        SetBlend(s.blend);
        SetDepth(s.depth);
        SetCull(s.cull);
        s_state.target = s.target;
        s_state.depthTarget = s.depthTarget;
        s_state.depthOnly = s.depthOnly;
        ApplyTarget();
        SetViewport(s.viewport.x, s.viewport.y, s.viewport.w, s.viewport.h);
    }

    // ---------------- シェーダー
    const Program* GetProgram(const wchar_t* vsPath, const wchar_t* psPath, const VertexAttr* attrs, int attrCount)
    {
        const std::wstring key = std::wstring(vsPath) + L"|" + psPath;
        if (auto it = s_programs.find(key); it != s_programs.end()) return it->second.get();

        const std::string vsText = LoadGlsl(vsPath), psText = LoadGlsl(psPath);
        if (vsText.empty() || psText.empty()) return nullptr;
        const GLuint vs = Compile(GL_VERTEX_SHADER, vsText, vsPath);
        const GLuint ps = Compile(GL_FRAGMENT_SHADER, psText, psPath);
        if (!vs || !ps)
        {
            if (vs) glDeleteShader(vs);
            if (ps) glDeleteShader(ps);
            return nullptr;   // 失敗は覚えない（直したらもう一度作れるように）
        }
        auto p = std::make_unique<Program>();
        p->id = glCreateProgram();
        glAttachShader(p->id, vs);
        glAttachShader(p->id, ps);
        glLinkProgram(p->id);
        glDeleteShader(vs);   // 組に入れた後は、組が持っている
        glDeleteShader(ps);
        GLint ok = 0;
        glGetProgramiv(p->id, GL_LINK_STATUS, &ok);
        if (!ok)
        {
            char log[1024] = {};
            glGetProgramInfoLog(p->id, sizeof(log), nullptr, log);
            SDL_Log(u8"GL: シェーダーの組を作れない（%ls + %ls）\n%s", vsPath, psPath, log);
            glDeleteProgram(p->id);
            return nullptr;
        }

        // 頂点の入口：HLSL の意味の名前（TEXCOORD1 なら in_var_TEXCOORD1。0番は数字を書かない書き方もある）
        for (int i = 0; i < attrCount; i++)
        {
            const VertexAttr& a = attrs[i];
            std::string name = std::string("in_var_") + a.semantic;
            GLint loc = glGetAttribLocation(p->id, (a.semanticIndex ? name + std::to_string(a.semanticIndex) : name).c_str());
            if (loc < 0 && a.semanticIndex == 0) loc = glGetAttribLocation(p->id, (name + "0").c_str());
            if (loc < 0) continue;   // シェーダーが使っていない項目
            p->attrs.push_back({ (GLuint)loc, (GLint)a.format + 1, a.offset });   // Float1〜Float4 → 1〜4 個
        }

        // 定数の箱：CB0 → b0（大きさも覚える。描く時に、つないでいない番号を埋めるため）
        p->name = key;
        for (int i = 0; i < MAX_SLOTS; i++)
        {
            const GLuint block = glGetUniformBlockIndex(p->id, ("CB" + std::to_string(i)).c_str());
            if (block == GL_INVALID_INDEX) continue;
            glUniformBlockBinding(p->id, block, (GLuint)i);
            GLint bytes = 0;
            glGetActiveUniformBlockiv(p->id, block, GL_UNIFORM_BLOCK_DATA_SIZE, &bytes);
            p->blocks.push_back({ i, bytes });
        }

        // 絵と読み方：tex1_s1 → 差し込み口 1 に t1 の絵、読み方は s1
        glUseProgram(p->id);
        GLint count = 0;
        glGetProgramiv(p->id, GL_ACTIVE_UNIFORMS, &count);
        for (GLint i = 0; i < count; i++)
        {
            char name[64] = {};
            GLint size = 0;
            GLenum type = 0;
            glGetActiveUniform(p->id, (GLuint)i, sizeof(name), nullptr, &size, &type, name);
            if (type != GL_SAMPLER_2D && type != GL_SAMPLER_2D_SHADOW) continue;
            // "tex<t>_s<s>"（番号は 0〜7 の1けた）
            if (std::strlen(name) != 7 || std::strncmp(name, "tex", 3) != 0 || name[4] != '_' || name[5] != 's') continue;
            const int t = name[3] - '0', s = name[6] - '0';
            if (t < 0 || t >= MAX_SLOTS || s < 0 || s >= MAX_SLOTS) continue;
            glUniform1i(glGetUniformLocation(p->id, name), t);
            p->textures.push_back({ t, s });
        }
        glUseProgram(s_state.program ? s_state.program->id : 0);

        return (s_programs[key] = std::move(p)).get();
    }

    // ---------------- 描く
    void SetProgram(const Program* program)
    {
        if (s_state.program == program) return;
        s_state.program = program;
        glUseProgram(program ? program->id : 0);
        s_attrsDirty = true;
    }

    void SetVertexBuffer(const Buffer* buffer, int stride)
    {
        if (s_state.vertex == buffer && s_state.stride == stride) return;
        s_state.vertex = buffer;
        s_state.stride = stride;
        s_attrsDirty = true;
    }

    void SetIndexBuffer(const Buffer* buffer)
    {
        s_state.index = buffer;
    }

    void SetUniform(int, int slot, const Buffer* buffer)   // GL では VS と PS で同じ番号を共有する（今の使い方では、ぶつからない）
    {
        if (slot < 0 || slot >= MAX_SLOTS) return;
        s_state.uniforms[slot] = buffer;
        s_boundUbo[slot] = buffer ? buffer->id : 0;
        glBindBufferBase(GL_UNIFORM_BUFFER, (GLuint)slot, s_boundUbo[slot]);
    }

    void SetTexture(int slot, TextureRef texture)
    {
        if (slot >= 0 && slot < MAX_SLOTS) s_state.textures[slot] = texture;
    }

    void SetSampler(int slot, Sampler sampler)
    {
        if (slot >= 0 && slot < MAX_SLOTS) s_state.samplers[slot] = sampler;
    }

    void SetBlend(Blend blend)
    {
        s_state.blend = blend;
        const GLboolean rgb = (blend == Blend::AlphaOnly) ? GL_FALSE : GL_TRUE;
        glColorMask(rgb, rgb, rgb, GL_TRUE);
        switch (blend)
        {
        case Blend::Alpha:       // 透明度も重ねる（透明な別の絵に描いたとき、半透明の絵で穴があかないように）
            glEnable(GL_BLEND);
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            break;
        case Blend::AlphaSrcA:
            glEnable(GL_BLEND);
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ZERO);
            break;
        case Blend::Additive:    // 下の色に光を足す
            glEnable(GL_BLEND);
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ONE, GL_ZERO);
            break;
        default:                 // Opaque・AlphaOnly（重ねずに書く）
            glDisable(GL_BLEND);
            break;
        }
    }

    void SetDepth(Depth depth)
    {
        s_state.depth = depth;
        if (depth == Depth::Off)
        {
            glDisable(GL_DEPTH_TEST);
            return;
        }
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(depth == Depth::Write ? GL_TRUE : GL_FALSE);
    }

    void SetCull(Cull cull)
    {
        s_state.cull = cull;
        glDisable(GL_CULL_FACE);   // 今は「裏も消さない」だけ
    }

    void Draw(int vertexCount, int firstVertex)
    {
        ApplyForDraw();
        glDrawArrays(GL_TRIANGLES, firstVertex, vertexCount);
        PerfStats::CountDraw();
    }

    void DrawIndexed(int indexCount, int firstIndex, int baseVertex)
    {
        // GLES 3.0 には「頂点の番号に足す数」が無い。今は誰も使っていない（使う時は頂点の入口をずらす）
        SDL_assert(baseVertex == 0);
        (void)baseVertex;
        ApplyForDraw();
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_SHORT, reinterpret_cast<const void*>((std::uintptr_t)firstIndex * 2));
        PerfStats::CountDraw();
    }
}
#endif
