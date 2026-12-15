#pragma once
// GL（GLES3 / WebGL2）の関数の表。自前のローダー（GL 版の Gfx_GL.cpp だけが使う）
//   GL の関数は、最初は住所が分からない。起動時に SDL_GL_GetProcAddress で1つずつ聞いて、ここに入れる
//   使う関数は下の GL_FUNCS に1行ずつ足す（型・名前・引数）。名前は GL の説明書と同じ（glClear など）
//   GL の型・数字も、ここで自分で決める（Windows には GLES3 の .h が無い。ほかの GL の .h は読まない）
#include <cstdint>
#include <cstddef>

#ifdef _WIN32
#define GL_APIENTRY __stdcall
#else
#define GL_APIENTRY
#endif

// ---- 型（GLES3 の説明書と同じ大きさ）
typedef unsigned int  GLenum;
typedef unsigned int  GLuint;
typedef int           GLint;
typedef int           GLsizei;
typedef float         GLfloat;
typedef unsigned int  GLbitfield;
typedef unsigned char GLboolean;
typedef unsigned char GLubyte;

// ---- 数字（使う物だけ）
constexpr GLenum GL_NO_ERROR                  = 0;
constexpr GLbitfield GL_COLOR_BUFFER_BIT      = 0x00004000;
constexpr GLenum GL_SCISSOR_TEST              = 0x0C11;
constexpr GLenum GL_VENDOR                    = 0x1F00;
constexpr GLenum GL_RENDERER                  = 0x1F01;
constexpr GLenum GL_VERSION                   = 0x1F02;
constexpr GLenum GL_NEAREST                   = 0x2600;
constexpr GLenum GL_LINEAR                    = 0x2601;
constexpr GLenum GL_RGBA8                     = 0x8058;
constexpr GLenum GL_SHADING_LANGUAGE_VERSION  = 0x8B8C;
constexpr GLenum GL_READ_FRAMEBUFFER          = 0x8CA8;
constexpr GLenum GL_DRAW_FRAMEBUFFER          = 0x8CA9;
constexpr GLenum GL_FRAMEBUFFER_COMPLETE      = 0x8CD5;
constexpr GLenum GL_COLOR_ATTACHMENT0         = 0x8CE0;
constexpr GLenum GL_FRAMEBUFFER               = 0x8D40;
constexpr GLenum GL_RENDERBUFFER              = 0x8D41;

// ---- 関数の一覧（戻り値の型, 名前, 引数）
#define GL_FUNCS(X) \
    X(GLenum,         glGetError,               (void)) \
    X(const GLubyte*, glGetString,              (GLenum name)) \
    X(void,           glGetIntegerv,            (GLenum pname, GLint* data)) \
    X(void,           glDisable,                (GLenum cap)) \
    X(void,           glClearColor,             (GLfloat r, GLfloat g, GLfloat b, GLfloat a)) \
    X(void,           glClear,                  (GLbitfield mask)) \
    X(void,           glViewport,               (GLint x, GLint y, GLsizei w, GLsizei h)) \
    X(void,           glGenFramebuffers,        (GLsizei n, GLuint* ids)) \
    X(void,           glDeleteFramebuffers,     (GLsizei n, const GLuint* ids)) \
    X(void,           glBindFramebuffer,        (GLenum target, GLuint id)) \
    X(GLenum,         glCheckFramebufferStatus, (GLenum target)) \
    X(void,           glFramebufferRenderbuffer,(GLenum target, GLenum attachment, GLenum rbTarget, GLuint rb)) \
    X(void,           glGenRenderbuffers,       (GLsizei n, GLuint* ids)) \
    X(void,           glDeleteRenderbuffers,    (GLsizei n, const GLuint* ids)) \
    X(void,           glBindRenderbuffer,       (GLenum target, GLuint id)) \
    X(void,           glRenderbufferStorage,    (GLenum target, GLenum format, GLsizei w, GLsizei h)) \
    X(void,           glBlitFramebuffer,        (GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1, GLbitfield mask, GLenum filter))

// 関数の住所を入れる所（GlApi.cpp で中身を作る）
#define GL_DECLARE(ret, name, args) extern ret (GL_APIENTRY* name) args;
GL_FUNCS(GL_DECLARE)
#undef GL_DECLARE

namespace GlApi
{
    // GL の作業机を作った後に1回。全部の住所が分かれば true（足りない関数の名前はログに出す）
    bool Load();
}
