#pragma once

#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || defined(SLIP_TEST_ES)
#define SLIP_GLES
#include <GLES3/gl3.h>
inline void loadOpenGL() {}
#elif !defined(_WIN32)
#include <epoxy/gl.h>
inline void loadOpenGL() {}
#else
#include <SDL_video.h>
#include <cstdint>
#include <stdexcept>
#include <string>

// SDL's bundled GL headers only need the calling convention from windows.h.
// Supplying it here avoids importing the Windows macros into every renderer.
#ifndef APIENTRY
#define APIENTRY __stdcall
#endif
#ifndef GL_GLEXT_PROTOTYPES
#define GL_GLEXT_PROTOTYPES 1
#define SLIP_OWN_GL_PROTOTYPES
#endif
#include <SDL_opengl.h>
#ifdef SLIP_OWN_GL_PROTOTYPES
#undef GL_GLEXT_PROTOTYPES
#undef SLIP_OWN_GL_PROTOTYPES
#endif

// Resolve every entry (including OpenGL 1.1) from the current SDL context.
// Use the SDL declarations for the ABI, never untyped calls or opengl32 imports.
#define SLIP_GL_ENTRIES(X)                                                                                   \
    X(glBindFramebuffer) X(glGenFramebuffers) X(glFramebufferTexture2D) X(glCheckFramebufferStatus) \
    X(glActiveTexture)                                                                                       \
    X(glAttachShader) X(glBindBuffer) X(glBindTexture) X(glBindVertexArray) X(glBlendFunc) X(glBufferData)   \
        X(glClear) X(glClearColor) X(glCompileShader) X(glCreateProgram) X(glCreateShader) X(glDeleteShader) \
            X(glDepthFunc) X(glDepthMask) X(glDisable) X(glDisableVertexAttribArray) X(glDrawArrays)         \
                X(glDrawElements) X(glDrawElementsInstanced) X(glEnable) X(glEnableVertexAttribArray)        \
                    X(glFinish) X(glGenBuffers) X(glGenTextures) X(glGenVertexArrays) X(glGenerateMipmap)    \
                        X(glGetError) X(glGetProgramInfoLog) X(glGetProgramiv) X(glGetShaderInfoLog)         \
                            X(glGetShaderiv) X(glGetString) X(glGetUniformLocation) X(glLinkProgram)         \
                                X(glPixelStorei) X(glReadPixels) X(glScissor) X(glShaderSource)              \
                                    X(glTexImage2D) X(glTexImage3D) X(glTexParameterf) X(glTexParameteri)    \
                                        X(glUniform1f) X(glUniform1i) X(glUniform2f) X(glUniform3f)          \
                                            X(glUniform3fv) X(glUniformMatrix4fv) X(glUseProgram)            \
                                                X(glVertexAttrib3f) X(glVertexAttribIPointer)                \
                                                    X(glVertexAttribPointer) X(glViewport)

#ifdef SLIPSTREAM_VR
#define SLIP_GL_VR(X) X(glBlendFuncSeparate) X(glDeleteFramebuffers) X(glGenRenderbuffers) X(glDeleteRenderbuffers) X(glBindRenderbuffer) X(glRenderbufferStorage) X(glFramebufferRenderbuffer) X(glDeleteTextures) X(glDeleteProgram) X(glDeleteVertexArrays) X(glBlitFramebuffer) X(glFlush)
#else
#define SLIP_GL_VR(X)
#endif
namespace slipGL {
#define SLIP_DECLARE(name) inline decltype(&::name) p_##name = nullptr;
SLIP_GL_ENTRIES(SLIP_DECLARE)
SLIP_GL_VR(SLIP_DECLARE)
#undef SLIP_DECLARE

inline void *resolve(const char *name) {
    auto address = SDL_GL_GetProcAddress(name);
    // Some WGL drivers return small sentinel values or -1 on failure.
    auto value = reinterpret_cast<std::uintptr_t>(address);
    if (value <= 3 || value == UINTPTR_MAX)
        throw std::runtime_error(std::string("OpenGL 3.3 driver missing ").append(name));
    return address;
}
} // namespace slipGL

inline void loadOpenGL() {
#define SLIP_BIND(name) slipGL::p_##name = reinterpret_cast<decltype(&::name)>(slipGL::resolve(#name));
    SLIP_GL_ENTRIES(SLIP_BIND)
    SLIP_GL_VR(SLIP_BIND)
#undef SLIP_BIND
}
#undef SLIP_GL_ENTRIES
#undef SLIP_GL_VR
#ifdef SLIPSTREAM_VR
#define glBlendFuncSeparate ::slipGL::p_glBlendFuncSeparate
#define glDeleteFramebuffers ::slipGL::p_glDeleteFramebuffers
#define glGenRenderbuffers ::slipGL::p_glGenRenderbuffers
#define glDeleteRenderbuffers ::slipGL::p_glDeleteRenderbuffers
#define glBindRenderbuffer ::slipGL::p_glBindRenderbuffer
#define glRenderbufferStorage ::slipGL::p_glRenderbufferStorage
#define glFramebufferRenderbuffer ::slipGL::p_glFramebufferRenderbuffer
#define glDeleteTextures ::slipGL::p_glDeleteTextures
#define glDeleteProgram ::slipGL::p_glDeleteProgram
#define glDeleteVertexArrays ::slipGL::p_glDeleteVertexArrays
#define glBlitFramebuffer ::slipGL::p_glBlitFramebuffer
#define glFlush ::slipGL::p_glFlush
#endif

#define glBindFramebuffer ::slipGL::p_glBindFramebuffer
#define glGenFramebuffers ::slipGL::p_glGenFramebuffers
#define glFramebufferTexture2D ::slipGL::p_glFramebufferTexture2D
#define glCheckFramebufferStatus ::slipGL::p_glCheckFramebufferStatus
#define glActiveTexture ::slipGL::p_glActiveTexture
#define glAttachShader ::slipGL::p_glAttachShader
#define glBindBuffer ::slipGL::p_glBindBuffer
#define glBindTexture ::slipGL::p_glBindTexture
#define glBindVertexArray ::slipGL::p_glBindVertexArray
#define glBlendFunc ::slipGL::p_glBlendFunc
#define glBufferData ::slipGL::p_glBufferData
#define glClear ::slipGL::p_glClear
#define glClearColor ::slipGL::p_glClearColor
#define glCompileShader ::slipGL::p_glCompileShader
#define glCreateProgram ::slipGL::p_glCreateProgram
#define glCreateShader ::slipGL::p_glCreateShader
#define glDeleteShader ::slipGL::p_glDeleteShader
#define glDepthFunc ::slipGL::p_glDepthFunc
#define glDepthMask ::slipGL::p_glDepthMask
#define glDisable ::slipGL::p_glDisable
#define glDisableVertexAttribArray ::slipGL::p_glDisableVertexAttribArray
#define glDrawArrays ::slipGL::p_glDrawArrays
#define glDrawElements ::slipGL::p_glDrawElements
#define glDrawElementsInstanced ::slipGL::p_glDrawElementsInstanced
#define glEnable ::slipGL::p_glEnable
#define glEnableVertexAttribArray ::slipGL::p_glEnableVertexAttribArray
#define glFinish ::slipGL::p_glFinish
#define glGenBuffers ::slipGL::p_glGenBuffers
#define glGenTextures ::slipGL::p_glGenTextures
#define glGenVertexArrays ::slipGL::p_glGenVertexArrays
#define glGenerateMipmap ::slipGL::p_glGenerateMipmap
#define glGetError ::slipGL::p_glGetError
#define glGetProgramInfoLog ::slipGL::p_glGetProgramInfoLog
#define glGetProgramiv ::slipGL::p_glGetProgramiv
#define glGetShaderInfoLog ::slipGL::p_glGetShaderInfoLog
#define glGetShaderiv ::slipGL::p_glGetShaderiv
#define glGetString ::slipGL::p_glGetString
#define glGetUniformLocation ::slipGL::p_glGetUniformLocation
#define glLinkProgram ::slipGL::p_glLinkProgram
#define glPixelStorei ::slipGL::p_glPixelStorei
#define glReadPixels ::slipGL::p_glReadPixels
#define glScissor ::slipGL::p_glScissor
#define glShaderSource ::slipGL::p_glShaderSource
#define glTexImage2D ::slipGL::p_glTexImage2D
#define glTexImage3D ::slipGL::p_glTexImage3D
#define glTexParameterf ::slipGL::p_glTexParameterf
#define glTexParameteri ::slipGL::p_glTexParameteri
#define glUniform1f ::slipGL::p_glUniform1f
#define glUniform1i ::slipGL::p_glUniform1i
#define glUniform2f ::slipGL::p_glUniform2f
#define glUniform3f ::slipGL::p_glUniform3f
#define glUniform3fv ::slipGL::p_glUniform3fv
#define glUniformMatrix4fv ::slipGL::p_glUniformMatrix4fv
#define glUseProgram ::slipGL::p_glUseProgram
#define glVertexAttrib3f ::slipGL::p_glVertexAttrib3f
#define glVertexAttribIPointer ::slipGL::p_glVertexAttribIPointer
#define glVertexAttribPointer ::slipGL::p_glVertexAttribPointer
#define glViewport ::slipGL::p_glViewport
#endif

inline void setShaderSource(GLuint shaderID, const char *source) {
#ifdef SLIP_GLES
    // Desktop GLSL 330 and ES 300 share these vertex layouts and samplers.
    // Keep high precision for camera transforms and the distant horizon.
    const char *body = source;
    if (*body == '#')
        while (*body && *body++ != '\n') {
        }
    const char *parts[] = {"#version 300 es\nprecision highp float;\nprecision highp int;\n"
                           "precision highp sampler2D;\nprecision highp sampler3D;\n"
                           "precision highp sampler2DArray;\n",
                           body};
    glShaderSource(shaderID, 2, parts, nullptr);
#else
    glShaderSource(shaderID, 1, &source, nullptr);
#endif
}
