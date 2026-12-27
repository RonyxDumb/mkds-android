// Windows: the OpenGL calls above 1.1 (windows/include/GLES3/gl3.h), loaded once a context is current.
#include <GLES3/gl3.h>
#include <SDL2/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"

PFNGLACTIVETEXTUREPROC port_glActiveTexture;
PFNGLATTACHSHADERPROC port_glAttachShader;
PFNGLBINDBUFFERPROC port_glBindBuffer;
PFNGLBINDFRAMEBUFFERPROC port_glBindFramebuffer;
PFNGLBINDVERTEXARRAYPROC port_glBindVertexArray;
PFNGLBLENDFUNCSEPARATEPROC port_glBlendFuncSeparate;
PFNGLBUFFERDATAPROC port_glBufferData;
PFNGLCHECKFRAMEBUFFERSTATUSPROC port_glCheckFramebufferStatus;
PFNGLCOMPILESHADERPROC port_glCompileShader;
PFNGLCREATEPROGRAMPROC port_glCreateProgram;
PFNGLCREATESHADERPROC port_glCreateShader;
PFNGLDELETEFRAMEBUFFERSPROC port_glDeleteFramebuffers;
PFNGLENABLEVERTEXATTRIBARRAYPROC port_glEnableVertexAttribArray;
PFNGLFRAMEBUFFERTEXTURE2DPROC port_glFramebufferTexture2D;
PFNGLGENBUFFERSPROC port_glGenBuffers;
PFNGLGENFRAMEBUFFERSPROC port_glGenFramebuffers;
PFNGLGENVERTEXARRAYSPROC port_glGenVertexArrays;
PFNGLGENERATEMIPMAPPROC port_glGenerateMipmap;
PFNGLGETPROGRAMIVPROC port_glGetProgramiv;
PFNGLGETSHADERINFOLOGPROC port_glGetShaderInfoLog;
PFNGLGETSHADERIVPROC port_glGetShaderiv;
PFNGLGETUNIFORMLOCATIONPROC port_glGetUniformLocation;
PFNGLLINKPROGRAMPROC port_glLinkProgram;
PFNGLUNIFORM1FPROC port_glUniform1f;
PFNGLUNIFORM1FVPROC port_glUniform1fv;
PFNGLUNIFORM1IPROC port_glUniform1i;
PFNGLUNIFORM2FPROC port_glUniform2f;
PFNGLUNIFORM3FPROC port_glUniform3f;
PFNGLUNIFORM3FVPROC port_glUniform3fv;
PFNGLUNIFORM4FPROC port_glUniform4f;
PFNGLUSEPROGRAMPROC port_glUseProgram;
PFNGLVERTEXATTRIBPOINTERPROC port_glVertexAttribPointer;
static PFNGLSHADERSOURCEPROC s_shader_source;

void port_gl_load(void) {
    port_glActiveTexture = (PFNGLACTIVETEXTUREPROC) SDL_GL_GetProcAddress("glActiveTexture");
    if (!port_glActiveTexture) port_log("gl: no glActiveTexture");
    port_glAttachShader = (PFNGLATTACHSHADERPROC) SDL_GL_GetProcAddress("glAttachShader");
    if (!port_glAttachShader) port_log("gl: no glAttachShader");
    port_glBindBuffer = (PFNGLBINDBUFFERPROC) SDL_GL_GetProcAddress("glBindBuffer");
    if (!port_glBindBuffer) port_log("gl: no glBindBuffer");
    port_glBindFramebuffer = (PFNGLBINDFRAMEBUFFERPROC) SDL_GL_GetProcAddress("glBindFramebuffer");
    if (!port_glBindFramebuffer) port_log("gl: no glBindFramebuffer");
    port_glBindVertexArray = (PFNGLBINDVERTEXARRAYPROC) SDL_GL_GetProcAddress("glBindVertexArray");
    if (!port_glBindVertexArray) port_log("gl: no glBindVertexArray");
    port_glBlendFuncSeparate = (PFNGLBLENDFUNCSEPARATEPROC) SDL_GL_GetProcAddress("glBlendFuncSeparate");
    if (!port_glBlendFuncSeparate) port_log("gl: no glBlendFuncSeparate");
    port_glBufferData = (PFNGLBUFFERDATAPROC) SDL_GL_GetProcAddress("glBufferData");
    if (!port_glBufferData) port_log("gl: no glBufferData");
    port_glCheckFramebufferStatus = (PFNGLCHECKFRAMEBUFFERSTATUSPROC) SDL_GL_GetProcAddress("glCheckFramebufferStatus");
    if (!port_glCheckFramebufferStatus) port_log("gl: no glCheckFramebufferStatus");
    port_glCompileShader = (PFNGLCOMPILESHADERPROC) SDL_GL_GetProcAddress("glCompileShader");
    if (!port_glCompileShader) port_log("gl: no glCompileShader");
    port_glCreateProgram = (PFNGLCREATEPROGRAMPROC) SDL_GL_GetProcAddress("glCreateProgram");
    if (!port_glCreateProgram) port_log("gl: no glCreateProgram");
    port_glCreateShader = (PFNGLCREATESHADERPROC) SDL_GL_GetProcAddress("glCreateShader");
    if (!port_glCreateShader) port_log("gl: no glCreateShader");
    port_glDeleteFramebuffers = (PFNGLDELETEFRAMEBUFFERSPROC) SDL_GL_GetProcAddress("glDeleteFramebuffers");
    if (!port_glDeleteFramebuffers) port_log("gl: no glDeleteFramebuffers");
    port_glEnableVertexAttribArray = (PFNGLENABLEVERTEXATTRIBARRAYPROC) SDL_GL_GetProcAddress("glEnableVertexAttribArray");
    if (!port_glEnableVertexAttribArray) port_log("gl: no glEnableVertexAttribArray");
    port_glFramebufferTexture2D = (PFNGLFRAMEBUFFERTEXTURE2DPROC) SDL_GL_GetProcAddress("glFramebufferTexture2D");
    if (!port_glFramebufferTexture2D) port_log("gl: no glFramebufferTexture2D");
    port_glGenBuffers = (PFNGLGENBUFFERSPROC) SDL_GL_GetProcAddress("glGenBuffers");
    if (!port_glGenBuffers) port_log("gl: no glGenBuffers");
    port_glGenFramebuffers = (PFNGLGENFRAMEBUFFERSPROC) SDL_GL_GetProcAddress("glGenFramebuffers");
    if (!port_glGenFramebuffers) port_log("gl: no glGenFramebuffers");
    port_glGenVertexArrays = (PFNGLGENVERTEXARRAYSPROC) SDL_GL_GetProcAddress("glGenVertexArrays");
    if (!port_glGenVertexArrays) port_log("gl: no glGenVertexArrays");
    port_glGenerateMipmap = (PFNGLGENERATEMIPMAPPROC) SDL_GL_GetProcAddress("glGenerateMipmap");
    if (!port_glGenerateMipmap) port_log("gl: no glGenerateMipmap");
    port_glGetProgramiv = (PFNGLGETPROGRAMIVPROC) SDL_GL_GetProcAddress("glGetProgramiv");
    if (!port_glGetProgramiv) port_log("gl: no glGetProgramiv");
    port_glGetShaderInfoLog = (PFNGLGETSHADERINFOLOGPROC) SDL_GL_GetProcAddress("glGetShaderInfoLog");
    if (!port_glGetShaderInfoLog) port_log("gl: no glGetShaderInfoLog");
    port_glGetShaderiv = (PFNGLGETSHADERIVPROC) SDL_GL_GetProcAddress("glGetShaderiv");
    if (!port_glGetShaderiv) port_log("gl: no glGetShaderiv");
    port_glGetUniformLocation = (PFNGLGETUNIFORMLOCATIONPROC) SDL_GL_GetProcAddress("glGetUniformLocation");
    if (!port_glGetUniformLocation) port_log("gl: no glGetUniformLocation");
    port_glLinkProgram = (PFNGLLINKPROGRAMPROC) SDL_GL_GetProcAddress("glLinkProgram");
    if (!port_glLinkProgram) port_log("gl: no glLinkProgram");
    port_glUniform1f = (PFNGLUNIFORM1FPROC) SDL_GL_GetProcAddress("glUniform1f");
    if (!port_glUniform1f) port_log("gl: no glUniform1f");
    port_glUniform1fv = (PFNGLUNIFORM1FVPROC) SDL_GL_GetProcAddress("glUniform1fv");
    if (!port_glUniform1fv) port_log("gl: no glUniform1fv");
    port_glUniform1i = (PFNGLUNIFORM1IPROC) SDL_GL_GetProcAddress("glUniform1i");
    if (!port_glUniform1i) port_log("gl: no glUniform1i");
    port_glUniform2f = (PFNGLUNIFORM2FPROC) SDL_GL_GetProcAddress("glUniform2f");
    if (!port_glUniform2f) port_log("gl: no glUniform2f");
    port_glUniform3f = (PFNGLUNIFORM3FPROC) SDL_GL_GetProcAddress("glUniform3f");
    if (!port_glUniform3f) port_log("gl: no glUniform3f");
    port_glUniform3fv = (PFNGLUNIFORM3FVPROC) SDL_GL_GetProcAddress("glUniform3fv");
    if (!port_glUniform3fv) port_log("gl: no glUniform3fv");
    port_glUniform4f = (PFNGLUNIFORM4FPROC) SDL_GL_GetProcAddress("glUniform4f");
    if (!port_glUniform4f) port_log("gl: no glUniform4f");
    port_glUseProgram = (PFNGLUSEPROGRAMPROC) SDL_GL_GetProcAddress("glUseProgram");
    if (!port_glUseProgram) port_log("gl: no glUseProgram");
    port_glVertexAttribPointer = (PFNGLVERTEXATTRIBPOINTERPROC) SDL_GL_GetProcAddress("glVertexAttribPointer");
    if (!port_glVertexAttribPointer) port_log("gl: no glVertexAttribPointer");
    s_shader_source = (PFNGLSHADERSOURCEPROC) SDL_GL_GetProcAddress("glShaderSource");
}

// The shaders are written for OpenGL ES 3.0; GLSL 3.30 takes them with its own version line (precision qualifiers
// are accepted and ignored).
void port_glShaderSource(GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length) {
    const char *es = "#version 300 es";
    if (count >= 1 && string[0] && strncmp(string[0], es, strlen(es)) == 0 && !length) {
        size_t n = strlen(string[0]);
        char *copy = malloc(n + 8);
        memcpy(copy, "#version 330 core", 17);
        memcpy(copy + 17, string[0] + strlen(es), n - strlen(es) + 1);
        const GLchar **all = malloc(sizeof(*all) * (size_t) count);
        all[0] = copy;
        for (GLsizei i = 1; i < count; i++) all[i] = string[i];
        s_shader_source(shader, count, all, NULL);
        free(all);
        free(copy);
        return;
    }
    s_shader_source(shader, count, string, length);
}
