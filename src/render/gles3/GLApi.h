#pragma once
// The subset of OpenGL ES 3.0 used by the backend, loaded at runtime through
// platform::GLGetProcAddress. Every function here exists with the same
// signature in desktop OpenGL 3.3 core and WebGL 2, so one loader serves all
// six targets without a GL loader library or platform GL headers.
#include <cstddef>
#include <cstdint>

#if defined(_WIN32) && !defined(__MINGW32__)
#define SQ_GLAPIENTRY __stdcall
#elif defined(_WIN32)
#define SQ_GLAPIENTRY __attribute__((__stdcall__))
#else
#define SQ_GLAPIENTRY
#endif

namespace XBJam::gles3 {

using GLenum = unsigned int;
using GLboolean = unsigned char;
using GLbitfield = unsigned int;
using GLint = int;
using GLuint = unsigned int;
using GLsizei = int;
using GLfloat = float;
using GLchar = char;
using GLubyte = unsigned char;
using GLsizeiptr = std::ptrdiff_t;
using GLintptr = std::ptrdiff_t;

enum : GLenum {
    GL_NO_ERROR = 0,
    GL_FALSE = 0,
    GL_TRUE = 1,
    GL_POINTS = 0x0000, GL_LINES = 0x0001, GL_LINE_STRIP = 0x0003,
    GL_TRIANGLES = 0x0004, GL_TRIANGLE_STRIP = 0x0005, GL_TRIANGLE_FAN = 0x0006,
    GL_ZERO = 0, GL_ONE = 1, GL_SRC_ALPHA = 0x0302, GL_ONE_MINUS_SRC_ALPHA = 0x0303, GL_DST_COLOR = 0x0306,
    GL_FRONT = 0x0404, GL_BACK = 0x0405, GL_CW = 0x0900, GL_CCW = 0x0901,
    GL_CULL_FACE = 0x0B44, GL_DEPTH_TEST = 0x0B71, GL_BLEND = 0x0BE2, GL_SCISSOR_TEST = 0x0C11,
    GL_UNPACK_ALIGNMENT = 0x0CF5,
    GL_TEXTURE_2D = 0x0DE1,
    GL_UNSIGNED_BYTE = 0x1401, GL_UNSIGNED_SHORT = 0x1403, GL_FLOAT = 0x1406, GL_HALF_FLOAT = 0x140B,
    GL_RGBA = 0x1908, GL_RG = 0x8227, GL_RG16F = 0x822F, GL_RGBA8 = 0x8058,
    GL_VENDOR = 0x1F00, GL_RENDERER = 0x1F01, GL_VERSION = 0x1F02,
    GL_NEAREST = 0x2600, GL_LINEAR = 0x2601, GL_LINEAR_MIPMAP_LINEAR = 0x2703,
    GL_TEXTURE_MAG_FILTER = 0x2800, GL_TEXTURE_MIN_FILTER = 0x2801,
    GL_TEXTURE_WRAP_S = 0x2802, GL_TEXTURE_WRAP_T = 0x2803, GL_REPEAT = 0x2901, GL_CLAMP_TO_EDGE = 0x812F,
    GL_LEQUAL = 0x0203, GL_LESS = 0x0201,
    GL_DEPTH_BUFFER_BIT = 0x0100, GL_STENCIL_BUFFER_BIT = 0x0400, GL_COLOR_BUFFER_BIT = 0x4000,
    GL_TEXTURE0 = 0x84C0,
    GL_ARRAY_BUFFER = 0x8892, GL_ELEMENT_ARRAY_BUFFER = 0x8893,
    GL_STATIC_DRAW = 0x88E4, GL_DYNAMIC_DRAW = 0x88E8,
    GL_FRAGMENT_SHADER = 0x8B30, GL_VERTEX_SHADER = 0x8B31,
    GL_COMPILE_STATUS = 0x8B81, GL_LINK_STATUS = 0x8B82, GL_INFO_LOG_LENGTH = 0x8B84,
    GL_FRAMEBUFFER = 0x8D40, GL_RENDERBUFFER = 0x8D41, GL_COLOR_ATTACHMENT0 = 0x8CE0,
    GL_DEPTH_STENCIL_ATTACHMENT = 0x821A, GL_DEPTH24_STENCIL8 = 0x88F0, GL_FRAMEBUFFER_COMPLETE = 0x8CD5,
};

#define SQ_GL_FUNCTIONS(X)                                                                          \
    X(const GLubyte*, glGetString, (GLenum name))                                                    \
    X(GLenum, glGetError, (void))                                                                    \
    X(void, glViewport, (GLint x, GLint y, GLsizei w, GLsizei h))                                    \
    X(void, glScissor, (GLint x, GLint y, GLsizei w, GLsizei h))                                     \
    X(void, glEnable, (GLenum cap))                                                                  \
    X(void, glDisable, (GLenum cap))                                                                 \
    X(void, glClearColor, (GLfloat r, GLfloat g, GLfloat b, GLfloat a))                              \
    X(void, glClearStencil, (GLint s))                                                               \
    X(void, glClear, (GLbitfield mask))                                                              \
    X(void, glBlendFunc, (GLenum s, GLenum d))                                                       \
    X(void, glDepthFunc, (GLenum f))                                                                 \
    X(void, glDepthMask, (GLboolean m))                                                              \
    X(void, glColorMask, (GLboolean r, GLboolean g, GLboolean b, GLboolean a))                       \
    X(void, glCullFace, (GLenum m))                                                                  \
    X(void, glFrontFace, (GLenum m))                                                                 \
    X(void, glPixelStorei, (GLenum p, GLint v))                                                      \
    X(void, glGenTextures, (GLsizei n, GLuint* t))                                                   \
    X(void, glDeleteTextures, (GLsizei n, const GLuint* t))                                          \
    X(void, glBindTexture, (GLenum target, GLuint t))                                                \
    X(void, glActiveTexture, (GLenum unit))                                                          \
    X(void, glTexImage2D, (GLenum t, GLint l, GLint ifmt, GLsizei w, GLsizei h, GLint b, GLenum f,   \
                           GLenum type, const void* p))                                              \
    X(void, glTexSubImage2D, (GLenum t, GLint l, GLint x, GLint y, GLsizei w, GLsizei h, GLenum f,   \
                              GLenum type, const void* p))                                           \
    X(void, glTexParameteri, (GLenum t, GLenum p, GLint v))                                          \
    X(void, glGenerateMipmap, (GLenum t))                                                            \
    X(void, glGenBuffers, (GLsizei n, GLuint* b))                                                    \
    X(void, glDeleteBuffers, (GLsizei n, const GLuint* b))                                           \
    X(void, glBindBuffer, (GLenum t, GLuint b))                                                      \
    X(void, glBufferData, (GLenum t, GLsizeiptr size, const void* data, GLenum usage))               \
    X(void, glBufferSubData, (GLenum t, GLintptr off, GLsizeiptr size, const void* data))            \
    X(void, glGenVertexArrays, (GLsizei n, GLuint* a))                                               \
    X(void, glDeleteVertexArrays, (GLsizei n, const GLuint* a))                                      \
    X(void, glBindVertexArray, (GLuint a))                                                           \
    X(void, glEnableVertexAttribArray, (GLuint i))                                                   \
    X(void, glDisableVertexAttribArray, (GLuint i))                                                  \
    X(void, glVertexAttribPointer, (GLuint i, GLint n, GLenum type, GLboolean norm, GLsizei stride,  \
                                    const void* p))                                                  \
    X(void, glVertexAttrib4f, (GLuint i, GLfloat x, GLfloat y, GLfloat z, GLfloat w))                \
    X(void, glDrawArrays, (GLenum mode, GLint first, GLsizei count))                                 \
    X(void, glDrawElements, (GLenum mode, GLsizei count, GLenum type, const void* indices))          \
    X(GLuint, glCreateShader, (GLenum type))                                                         \
    X(void, glShaderSource, (GLuint s, GLsizei n, const GLchar* const* src, const GLint* len))       \
    X(void, glCompileShader, (GLuint s))                                                             \
    X(void, glGetShaderiv, (GLuint s, GLenum p, GLint* v))                                           \
    X(void, glGetShaderInfoLog, (GLuint s, GLsizei max, GLsizei* len, GLchar* log))                  \
    X(void, glDeleteShader, (GLuint s))                                                              \
    X(GLuint, glCreateProgram, (void))                                                               \
    X(void, glAttachShader, (GLuint p, GLuint s))                                                    \
    X(void, glLinkProgram, (GLuint p))                                                               \
    X(void, glGetProgramiv, (GLuint p, GLenum e, GLint* v))                                          \
    X(void, glGetProgramInfoLog, (GLuint p, GLsizei max, GLsizei* len, GLchar* log))                 \
    X(void, glDeleteProgram, (GLuint p))                                                             \
    X(void, glUseProgram, (GLuint p))                                                                \
    X(GLint, glGetUniformLocation, (GLuint p, const GLchar* name))                                   \
    X(void, glUniform1i, (GLint loc, GLint v))                                                       \
    X(void, glUniform1f, (GLint loc, GLfloat v))                                                     \
    X(void, glUniform3fv, (GLint loc, GLsizei n, const GLfloat* v))                                  \
    X(void, glUniform4fv, (GLint loc, GLsizei n, const GLfloat* v))                                  \
    X(void, glUniformMatrix4fv, (GLint loc, GLsizei n, GLboolean transpose, const GLfloat* v))       \
    X(void, glGenFramebuffers, (GLsizei n, GLuint* f))                                               \
    X(void, glDeleteFramebuffers, (GLsizei n, const GLuint* f))                                      \
    X(void, glBindFramebuffer, (GLenum t, GLuint f))                                                 \
    X(void, glFramebufferTexture2D, (GLenum t, GLenum a, GLenum tt, GLuint tex, GLint level))        \
    X(void, glFramebufferRenderbuffer, (GLenum t, GLenum a, GLenum rt, GLuint rb))                   \
    X(GLenum, glCheckFramebufferStatus, (GLenum t))                                                  \
    X(void, glGenRenderbuffers, (GLsizei n, GLuint* r))                                              \
    X(void, glDeleteRenderbuffers, (GLsizei n, const GLuint* r))                                     \
    X(void, glBindRenderbuffer, (GLenum t, GLuint r))                                                \
    X(void, glRenderbufferStorage, (GLenum t, GLenum f, GLsizei w, GLsizei h))                       \
    X(void, glReadPixels, (GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum type, void* p))

struct GLApi {
#define SQ_GL_MEMBER(ret, name, args) ret(SQ_GLAPIENTRY* name) args = nullptr;
    SQ_GL_FUNCTIONS(SQ_GL_MEMBER)
#undef SQ_GL_MEMBER
    // glClearDepthf is GLES / GL 4.1; older desktop GL only has glClearDepth(double).
    void(SQ_GLAPIENTRY* glClearDepthf)(GLfloat d) = nullptr;
    void(SQ_GLAPIENTRY* glClearDepth)(double d) = nullptr;
    void ClearDepth(float d) const {
        if (glClearDepthf) glClearDepthf(d);
        else if (glClearDepth) glClearDepth(d);
    }
    // Loads every entry point; returns the name of the first missing one, or nullptr.
    const char* Load(void* (*getProc)(const char*));
};

} // namespace XBJam::gles3
