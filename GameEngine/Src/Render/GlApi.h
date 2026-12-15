#pragma once
// GL（GLES3 / WebGL2）の関数の表。自前のローダー（GL 版の Gfx_GL.cpp と、ImGui の GL 版 ImGuiGL.cpp が使う）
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
typedef char          GLchar;
typedef void          GLvoid;
typedef std::ptrdiff_t GLsizeiptr;
typedef std::ptrdiff_t GLintptr;

// ---- 数字（使う物だけ）
constexpr GLboolean GL_FALSE                  = 0;
constexpr GLboolean GL_TRUE                   = 1;
constexpr GLenum GL_NO_ERROR                  = 0;
constexpr GLenum GL_ZERO                      = 0;
constexpr GLenum GL_ONE                       = 1;
constexpr GLenum GL_TRIANGLES                 = 0x0004;
constexpr GLenum GL_FUNC_ADD                  = 0x8006;
constexpr GLenum GL_BLEND_EQUATION_RGB        = 0x8009;
constexpr GLenum GL_BLEND_DST_RGB             = 0x80C8;
constexpr GLenum GL_BLEND_SRC_RGB             = 0x80C9;
constexpr GLenum GL_BLEND_DST_ALPHA           = 0x80CA;
constexpr GLenum GL_BLEND_SRC_ALPHA           = 0x80CB;
constexpr GLenum GL_BLEND_EQUATION_ALPHA      = 0x883D;
constexpr GLbitfield GL_DEPTH_BUFFER_BIT      = 0x00000100;
constexpr GLbitfield GL_COLOR_BUFFER_BIT      = 0x00004000;
constexpr GLenum GL_LEQUAL                    = 0x0203;
constexpr GLenum GL_SRC_ALPHA                 = 0x0302;
constexpr GLenum GL_ONE_MINUS_SRC_ALPHA       = 0x0303;
constexpr GLenum GL_CULL_FACE                 = 0x0B44;
constexpr GLenum GL_DEPTH_TEST                = 0x0B71;
constexpr GLenum GL_BLEND                     = 0x0BE2;
constexpr GLenum GL_STENCIL_TEST              = 0x0B90;
constexpr GLenum GL_VIEWPORT                  = 0x0BA2;
constexpr GLenum GL_SCISSOR_BOX               = 0x0C10;
constexpr GLenum GL_SCISSOR_TEST              = 0x0C11;
constexpr GLenum GL_MAX_TEXTURE_SIZE          = 0x0D33;
constexpr GLenum GL_UNPACK_ROW_LENGTH         = 0x0CF2;
constexpr GLenum GL_UNPACK_ALIGNMENT          = 0x0CF5;
constexpr GLenum GL_TEXTURE_2D                = 0x0DE1;
constexpr GLenum GL_UNSIGNED_BYTE             = 0x1401;
constexpr GLenum GL_UNSIGNED_SHORT            = 0x1403;
constexpr GLenum GL_UNSIGNED_INT              = 0x1405;
constexpr GLenum GL_FLOAT                     = 0x1406;
constexpr GLenum GL_HALF_FLOAT                = 0x140B;
constexpr GLenum GL_DEPTH_COMPONENT           = 0x1902;
constexpr GLenum GL_RED                       = 0x1903;
constexpr GLenum GL_RGB                       = 0x1907;
constexpr GLenum GL_RGBA                      = 0x1908;
constexpr GLenum GL_VENDOR                    = 0x1F00;
constexpr GLenum GL_RENDERER                  = 0x1F01;
constexpr GLenum GL_VERSION                   = 0x1F02;
constexpr GLenum GL_NEAREST                   = 0x2600;
constexpr GLenum GL_LINEAR                    = 0x2601;
constexpr GLenum GL_TEXTURE_MAG_FILTER        = 0x2800;
constexpr GLenum GL_TEXTURE_MIN_FILTER        = 0x2801;
constexpr GLenum GL_TEXTURE_WRAP_S            = 0x2802;
constexpr GLenum GL_TEXTURE_WRAP_T            = 0x2803;
constexpr GLenum GL_REPEAT                    = 0x2901;
constexpr GLenum GL_RGBA8                     = 0x8058;
constexpr GLenum GL_TEXTURE_BINDING_2D        = 0x8069;
constexpr GLenum GL_CLAMP_TO_EDGE             = 0x812F;
constexpr GLenum GL_DEPTH_COMPONENT24         = 0x81A6;
constexpr GLenum GL_MAJOR_VERSION             = 0x821B;
constexpr GLenum GL_MINOR_VERSION             = 0x821C;
constexpr GLenum GL_R8                        = 0x8229;
constexpr GLenum GL_TEXTURE0                  = 0x84C0;
constexpr GLenum GL_ACTIVE_TEXTURE            = 0x84E0;
constexpr GLenum GL_VERTEX_ARRAY_BINDING      = 0x85B5;
constexpr GLenum GL_RGBA16F                   = 0x881A;
constexpr GLenum GL_TEXTURE_COMPARE_MODE      = 0x884C;
constexpr GLenum GL_TEXTURE_COMPARE_FUNC      = 0x884D;
constexpr GLenum GL_COMPARE_REF_TO_TEXTURE    = 0x884E;
constexpr GLenum GL_ARRAY_BUFFER              = 0x8892;
constexpr GLenum GL_ELEMENT_ARRAY_BUFFER      = 0x8893;
constexpr GLenum GL_ARRAY_BUFFER_BINDING      = 0x8894;
constexpr GLenum GL_ELEMENT_ARRAY_BUFFER_BINDING = 0x8895;
constexpr GLenum GL_STREAM_DRAW               = 0x88E0;
constexpr GLenum GL_STATIC_DRAW               = 0x88E4;
constexpr GLenum GL_DYNAMIC_DRAW              = 0x88E8;
constexpr GLenum GL_PIXEL_UNPACK_BUFFER       = 0x88EC;
constexpr GLenum GL_PIXEL_UNPACK_BUFFER_BINDING = 0x88EF;
constexpr GLenum GL_SAMPLER_BINDING           = 0x8919;
constexpr GLenum GL_UNIFORM_BUFFER            = 0x8A11;
constexpr GLenum GL_UNIFORM_BLOCK_DATA_SIZE   = 0x8A40;
constexpr GLenum GL_FRAGMENT_SHADER           = 0x8B30;
constexpr GLenum GL_VERTEX_SHADER             = 0x8B31;
constexpr GLenum GL_SAMPLER_2D                = 0x8B5E;
constexpr GLenum GL_SAMPLER_2D_SHADOW         = 0x8B62;
constexpr GLenum GL_COMPILE_STATUS            = 0x8B81;
constexpr GLenum GL_LINK_STATUS               = 0x8B82;
constexpr GLenum GL_INFO_LOG_LENGTH           = 0x8B84;
constexpr GLenum GL_ACTIVE_UNIFORMS           = 0x8B86;
constexpr GLenum GL_SHADING_LANGUAGE_VERSION  = 0x8B8C;
constexpr GLenum GL_CURRENT_PROGRAM           = 0x8B8D;
constexpr GLenum GL_R11F_G11F_B10F            = 0x8C3A;
constexpr GLenum GL_UNSIGNED_INT_10F_11F_11F_REV = 0x8C3B;
constexpr GLenum GL_DEPTH_COMPONENT32F        = 0x8CAC;
constexpr GLenum GL_READ_FRAMEBUFFER          = 0x8CA8;
constexpr GLenum GL_DRAW_FRAMEBUFFER          = 0x8CA9;
constexpr GLenum GL_FRAMEBUFFER_COMPLETE      = 0x8CD5;
constexpr GLenum GL_COLOR_ATTACHMENT0         = 0x8CE0;
constexpr GLenum GL_DEPTH_ATTACHMENT          = 0x8D00;
constexpr GLenum GL_FRAMEBUFFER               = 0x8D40;
constexpr GLuint GL_INVALID_INDEX             = 0xFFFFFFFFu;

// ---- 関数の一覧（戻り値の型, 名前, 引数）
#define GL_FUNCS(X) \
    /* 全体 */ \
    X(GLenum,         glGetError,               (void)) \
    X(const GLubyte*, glGetString,              (GLenum name)) \
    X(void,           glGetIntegerv,            (GLenum pname, GLint* data)) \
    X(void,           glEnable,                 (GLenum cap)) \
    X(void,           glDisable,                (GLenum cap)) \
    X(GLboolean,      glIsEnabled,              (GLenum cap)) \
    X(void,           glPixelStorei,            (GLenum pname, GLint param)) \
    /* 塗りつぶし・ビューポート・描き方 */ \
    X(void,           glClearColor,             (GLfloat r, GLfloat g, GLfloat b, GLfloat a)) \
    X(void,           glClearDepthf,            (GLfloat d)) \
    X(void,           glClear,                  (GLbitfield mask)) \
    X(void,           glViewport,               (GLint x, GLint y, GLsizei w, GLsizei h)) \
    X(void,           glScissor,                (GLint x, GLint y, GLsizei w, GLsizei h)) \
    X(void,           glColorMask,              (GLboolean r, GLboolean g, GLboolean b, GLboolean a)) \
    X(void,           glDepthMask,              (GLboolean flag)) \
    X(void,           glDepthFunc,              (GLenum func)) \
    X(void,           glBlendFuncSeparate,      (GLenum srcRGB, GLenum dstRGB, GLenum srcA, GLenum dstA)) \
    X(void,           glBlendEquation,          (GLenum mode)) \
    X(void,           glBlendEquationSeparate,  (GLenum modeRGB, GLenum modeA)) \
    /* 描き先 */ \
    X(void,           glGenFramebuffers,        (GLsizei n, GLuint* ids)) \
    X(void,           glDeleteFramebuffers,     (GLsizei n, const GLuint* ids)) \
    X(void,           glBindFramebuffer,        (GLenum target, GLuint id)) \
    X(GLenum,         glCheckFramebufferStatus, (GLenum target)) \
    X(void,           glFramebufferTexture2D,   (GLenum target, GLenum attachment, GLenum texTarget, GLuint tex, GLint level)) \
    X(void,           glBlitFramebuffer,        (GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1, GLbitfield mask, GLenum filter)) \
    X(void,           glReadPixels,             (GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void* pixels)) \
    /* 絵・読み方 */ \
    X(void,           glGenTextures,            (GLsizei n, GLuint* ids)) \
    X(void,           glDeleteTextures,         (GLsizei n, const GLuint* ids)) \
    X(void,           glBindTexture,            (GLenum target, GLuint id)) \
    X(void,           glActiveTexture,          (GLenum unit)) \
    X(void,           glTexImage2D,             (GLenum target, GLint level, GLint internalFormat, GLsizei w, GLsizei h, GLint border, GLenum format, GLenum type, const void* pixels)) \
    X(void,           glTexSubImage2D,          (GLenum target, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, const void* pixels)) \
    X(void,           glTexParameteri,          (GLenum target, GLenum pname, GLint param)) \
    X(void,           glGenSamplers,            (GLsizei n, GLuint* ids)) \
    X(void,           glDeleteSamplers,         (GLsizei n, const GLuint* ids)) \
    X(void,           glBindSampler,            (GLuint unit, GLuint sampler)) \
    X(void,           glSamplerParameteri,      (GLuint sampler, GLenum pname, GLint param)) \
    /* バッファ・頂点の並び */ \
    X(void,           glGenBuffers,             (GLsizei n, GLuint* ids)) \
    X(void,           glDeleteBuffers,          (GLsizei n, const GLuint* ids)) \
    X(void,           glBindBuffer,             (GLenum target, GLuint id)) \
    X(void,           glBindBufferBase,         (GLenum target, GLuint index, GLuint id)) \
    X(void,           glBufferData,             (GLenum target, GLsizeiptr bytes, const void* data, GLenum usage)) \
    X(void,           glBufferSubData,          (GLenum target, GLintptr offset, GLsizeiptr bytes, const void* data)) \
    X(void,           glGenVertexArrays,        (GLsizei n, GLuint* ids)) \
    X(void,           glDeleteVertexArrays,     (GLsizei n, const GLuint* ids)) \
    X(void,           glBindVertexArray,        (GLuint id)) \
    X(void,           glEnableVertexAttribArray, (GLuint index)) \
    X(void,           glDisableVertexAttribArray,(GLuint index)) \
    X(void,           glVertexAttribPointer,    (GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void* offset)) \
    /* シェーダー */ \
    X(GLuint,         glCreateShader,           (GLenum type)) \
    X(void,           glDeleteShader,           (GLuint shader)) \
    X(void,           glShaderSource,           (GLuint shader, GLsizei count, const GLchar* const* text, const GLint* length)) \
    X(void,           glCompileShader,          (GLuint shader)) \
    X(void,           glGetShaderiv,            (GLuint shader, GLenum pname, GLint* value)) \
    X(void,           glGetShaderInfoLog,       (GLuint shader, GLsizei bufSize, GLsizei* length, GLchar* log)) \
    X(GLuint,         glCreateProgram,          (void)) \
    X(void,           glDeleteProgram,          (GLuint program)) \
    X(void,           glAttachShader,           (GLuint program, GLuint shader)) \
    X(void,           glDetachShader,           (GLuint program, GLuint shader)) \
    X(GLboolean,      glIsProgram,              (GLuint program)) \
    X(void,           glLinkProgram,            (GLuint program)) \
    X(void,           glGetProgramiv,           (GLuint program, GLenum pname, GLint* value)) \
    X(void,           glGetProgramInfoLog,      (GLuint program, GLsizei bufSize, GLsizei* length, GLchar* log)) \
    X(void,           glUseProgram,             (GLuint program)) \
    X(GLint,          glGetAttribLocation,      (GLuint program, const GLchar* name)) \
    X(GLuint,         glGetUniformBlockIndex,   (GLuint program, const GLchar* name)) \
    X(void,           glUniformBlockBinding,    (GLuint program, GLuint blockIndex, GLuint binding)) \
    X(void,           glGetActiveUniformBlockiv, (GLuint program, GLuint blockIndex, GLenum pname, GLint* params)) \
    X(void,           glGetActiveUniform,       (GLuint program, GLuint index, GLsizei bufSize, GLsizei* length, GLint* size, GLenum* type, GLchar* name)) \
    X(GLint,          glGetUniformLocation,     (GLuint program, const GLchar* name)) \
    X(void,           glUniform1i,              (GLint location, GLint value)) \
    X(void,           glUniformMatrix4fv,       (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value)) \
    /* 描く */ \
    X(void,           glDrawArrays,             (GLenum mode, GLint first, GLsizei count)) \
    X(void,           glDrawElements,           (GLenum mode, GLsizei count, GLenum type, const void* offset))

// 関数の住所を入れる所（GlApi.cpp で中身を作る）
#define GL_DECLARE(ret, name, args) extern ret (GL_APIENTRY* name) args;
GL_FUNCS(GL_DECLARE)
#undef GL_DECLARE

namespace GlApi
{
    // GL の作業机を作った後に1回。全部の住所が分かれば true（足りない関数の名前はログに出す）
    bool Load();
}
