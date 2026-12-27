// Windows: the OpenGL ES 3 calls of gl/ on desktop OpenGL 3.3 (core profile). OpenGL 1.1 comes from opengl32.dll;
// the rest is loaded at start (windows/gl_loader.c); glShaderSource turns "#version 300 es" into "#version 330 core".
#pragma once
#include <SDL2/SDL_opengl.h>
#undef near // windows.h
#undef far

#ifdef __cplusplus
extern "C" {
#endif
void port_gl_load(void);
void port_glShaderSource(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length);
#define glShaderSource port_glShaderSource
#define glClearDepthf(d) glClearDepth((double) (d))
extern PFNGLACTIVETEXTUREPROC port_glActiveTexture;
#define glActiveTexture port_glActiveTexture
extern PFNGLATTACHSHADERPROC port_glAttachShader;
#define glAttachShader port_glAttachShader
extern PFNGLBINDBUFFERPROC port_glBindBuffer;
#define glBindBuffer port_glBindBuffer
extern PFNGLBINDFRAMEBUFFERPROC port_glBindFramebuffer;
#define glBindFramebuffer port_glBindFramebuffer
extern PFNGLBINDVERTEXARRAYPROC port_glBindVertexArray;
#define glBindVertexArray port_glBindVertexArray
extern PFNGLBLENDFUNCSEPARATEPROC port_glBlendFuncSeparate;
#define glBlendFuncSeparate port_glBlendFuncSeparate
extern PFNGLBUFFERDATAPROC port_glBufferData;
#define glBufferData port_glBufferData
extern PFNGLCHECKFRAMEBUFFERSTATUSPROC port_glCheckFramebufferStatus;
#define glCheckFramebufferStatus port_glCheckFramebufferStatus
extern PFNGLCOMPILESHADERPROC port_glCompileShader;
#define glCompileShader port_glCompileShader
extern PFNGLCREATEPROGRAMPROC port_glCreateProgram;
#define glCreateProgram port_glCreateProgram
extern PFNGLCREATESHADERPROC port_glCreateShader;
#define glCreateShader port_glCreateShader
extern PFNGLDELETEFRAMEBUFFERSPROC port_glDeleteFramebuffers;
#define glDeleteFramebuffers port_glDeleteFramebuffers
extern PFNGLENABLEVERTEXATTRIBARRAYPROC port_glEnableVertexAttribArray;
#define glEnableVertexAttribArray port_glEnableVertexAttribArray
extern PFNGLFRAMEBUFFERTEXTURE2DPROC port_glFramebufferTexture2D;
#define glFramebufferTexture2D port_glFramebufferTexture2D
extern PFNGLGENBUFFERSPROC port_glGenBuffers;
#define glGenBuffers port_glGenBuffers
extern PFNGLGENFRAMEBUFFERSPROC port_glGenFramebuffers;
#define glGenFramebuffers port_glGenFramebuffers
extern PFNGLGENVERTEXARRAYSPROC port_glGenVertexArrays;
#define glGenVertexArrays port_glGenVertexArrays
extern PFNGLGENERATEMIPMAPPROC port_glGenerateMipmap;
#define glGenerateMipmap port_glGenerateMipmap
extern PFNGLGETPROGRAMIVPROC port_glGetProgramiv;
#define glGetProgramiv port_glGetProgramiv
extern PFNGLGETSHADERINFOLOGPROC port_glGetShaderInfoLog;
#define glGetShaderInfoLog port_glGetShaderInfoLog
extern PFNGLGETSHADERIVPROC port_glGetShaderiv;
#define glGetShaderiv port_glGetShaderiv
extern PFNGLGETUNIFORMLOCATIONPROC port_glGetUniformLocation;
#define glGetUniformLocation port_glGetUniformLocation
extern PFNGLLINKPROGRAMPROC port_glLinkProgram;
#define glLinkProgram port_glLinkProgram
extern PFNGLUNIFORM1FPROC port_glUniform1f;
#define glUniform1f port_glUniform1f
extern PFNGLUNIFORM1FVPROC port_glUniform1fv;
#define glUniform1fv port_glUniform1fv
extern PFNGLUNIFORM1IPROC port_glUniform1i;
#define glUniform1i port_glUniform1i
extern PFNGLUNIFORM2FPROC port_glUniform2f;
#define glUniform2f port_glUniform2f
extern PFNGLUNIFORM3FPROC port_glUniform3f;
#define glUniform3f port_glUniform3f
extern PFNGLUNIFORM3FVPROC port_glUniform3fv;
#define glUniform3fv port_glUniform3fv
extern PFNGLUNIFORM4FPROC port_glUniform4f;
#define glUniform4f port_glUniform4f
extern PFNGLUSEPROGRAMPROC port_glUseProgram;
#define glUseProgram port_glUseProgram
extern PFNGLVERTEXATTRIBPOINTERPROC port_glVertexAttribPointer;
#define glVertexAttribPointer port_glVertexAttribPointer
#ifdef __cplusplus
}
#endif
