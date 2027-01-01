// High quality (Graphics quality: High / Ultra): a pass over the race's rendered view that rebuilds the scene from
// the depth buffer with the game's own camera, projection and light (decomp race.c, gx3d_set_view) and adds
//  - shadows of the sun by ray tracing in screen space: from each pixel a ray towards the light is marched through
//    the depth buffer; a pixel whose ray passes behind something nearer the camera is in shade (karts, walls,
//    bridges, trees cast shadows on the course and on each other); faces turned from the light are in shade too;
//  - ambient occlusion (corners, contact under the karts, the foot of walls get darker), from samples in the
//    hemisphere over each pixel;
//  - bloom (bright parts glow) and FXAA (smoothed edges), and a slight grade.
// Ultra traces at the full resolution with more samples and steps; High at half the resolution.
#include "port.h"
#include "gl3d.h"

#include <GLES3/gl3.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static volatile int s_level_asked;
void gl3d_set_post_level(int level) { s_level_asked = level < 0 ? 0 : level > 2 ? 2 : level; }
int gl3d_post_level(void) { return s_level_asked; }

static const char *VS = "#version 300 es\n"
                        "out vec2 uv;\n"
                        "void main() {\n"
                        "  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
                        "  uv = p;\n"
                        "  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
                        "}\n";

// The view position of a pixel from its depth, and back (DS matrices: row vectors).
static const char *COMMON = "#version 300 es\n"
                            "precision highp float;\n"
                            "uniform highp sampler2D depth_tex;\n"
                            "uniform vec4 pa;\n" // m0 m5 m8 m9
                            "uniform vec4 pb;\n" // m10 m11 m14 m15
                            "uniform vec2 pc;\n" // m12 m13
                            "in vec2 uv;\n"
                            "out vec4 o;\n"
                            "vec3 view_at(vec2 p, float d) {\n"
                            "  float z = d * 2.0 - 1.0;\n"
                            "  float vz = (pb.z - z * pb.w) / (z * pb.y - pb.x);\n"
                            "  float w = vz * pb.y + pb.w;\n"
                            "  vec2 n = p * 2.0 - 1.0;\n"
                            "  return vec3((n.x * w - vz * pa.z - pc.x) / pa.x, (n.y * w - vz * pa.w - pc.y) / pa.y, vz);\n"
                            "}\n"
                            "vec3 view_pos(vec2 p) { return view_at(p, texture(depth_tex, p).r); }\n"
                            "vec3 project(vec3 v) {\n" // uv and w
                            "  float w = v.z * pb.y + pb.w;\n"
                            "  vec2 c = vec2(v.x * pa.x + v.z * pa.z + pc.x, v.y * pa.y + v.z * pa.w + pc.y);\n"
                            "  return vec3(c / w * 0.5 + 0.5, w);\n"
                            "}\n";

static const char *FS_TRACE =
    "uniform vec3 sun;\n"      // towards the light, view space
    "uniform vec2 texel;\n"    // of the depth
    "uniform float radius;\n"  // of the occlusion, view units
    "uniform int samples;\n"
    "uniform int steps;\n"
    "uniform float thick;\n"
    "uniform float stride;\n"   // how deep a surface of the depth buffer is taken to be
    "float noise(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }\n"
    "void main() {\n"
    // At half the resolution a pixel's centre falls between two of the depth's: take one of them, else the depth
    // of one row meets the position of another (bands of false shadow).
    "  vec2 uv = (floor(uv / texel) + 0.5) * texel;\n"
    "  float d = texture(depth_tex, uv).r;\n"
    "  if (d >= 0.999999) { o = vec4(1.0); return; }\n"
    "  vec3 P = view_at(uv, d);\n"
    "  vec3 x1 = view_pos(uv + vec2(texel.x, 0.0)), x0 = view_pos(uv - vec2(texel.x, 0.0));\n"
    "  vec3 y1 = view_pos(uv + vec2(0.0, texel.y)), y0 = view_pos(uv - vec2(0.0, texel.y));\n"
    "  vec3 dx = abs(x1.z - P.z) < abs(P.z - x0.z) ? x1 - P : P - x0;\n"
    "  vec3 dy = abs(y1.z - P.z) < abs(P.z - y0.z) ? y1 - P : P - y0;\n"
    "  vec3 N = normalize(cross(dx, dy));\n"
    "  if (dot(N, P) > 0.0) N = -N;\n"
    "  float r0 = noise(gl_FragCoord.xy);\n"
    "  float dist = length(P);\n"
    "  vec3 T = normalize(abs(N.y) < 0.9 ? cross(N, vec3(0.0, 1.0, 0.0)) : cross(N, vec3(1.0, 0.0, 0.0)));\n"
    "  vec3 B = cross(N, T);\n"
    // Ambient occlusion.
    "  float occ = 0.0;\n"
    "  float rad = radius * (1.0 + dist * 0.01);\n"
    "  for (int i = 0; i < samples; i++) {\n"
    "    float h = (float(i) + 0.5) / float(samples);\n"
    "    float a = (float(i) + r0) * 2.39996;\n"
    "    float s = sqrt(h);\n"
    "    vec3 dir = T * (cos(a) * s) + B * (sin(a) * s) + N * sqrt(1.0 - h);\n"
    "    vec3 S = P + dir * rad * (0.25 + 0.75 * fract(r0 + h * 7.31));\n"
    "    vec3 q = project(S);\n"
    "    if (q.z <= 0.0 || q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0) continue;\n"
    "    float sz = view_pos(q.xy).z;\n"
    "    float diff = sz - S.z;\n"
    "    occ += step(0.03 * rad, diff) * smoothstep(0.0, 1.0, rad / max(abs(sz - P.z), 1e-4));\n"
    "  }\n"
    "  float ao = 1.0 - occ / float(samples);\n"
    // Shadow: a ray towards the light through the depth buffer.
    "  float ndl = dot(N, sun);\n"
    "  float vis = smoothstep(0.0, 0.2, ndl);\n"
    "  if (vis > 0.0) {\n"
    "    float bias = 0.03 + dist * 0.004;\n"
    "    vec3 start = P + N * bias;\n"
    "    float t = (0.08 + dist * 0.004) * (0.5 + r0);\n"
    "    for (int i = 0; i < steps; i++) {\n"
    "      vec3 Q = start + sun * t;\n"
    "      vec3 q = project(Q);\n"
    "      if (q.z <= 0.0 || q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0) break;\n"
    "      float sz = view_pos(q.xy).z;\n"
    "      float diff = sz - Q.z;\n"
    "      if (diff > bias + t * 0.02 && diff < thick + t * 0.25) { vis = 0.0; break; }\n"
    "      t *= stride;\n"
    "    }\n"
    "  }\n"
    "  o = vec4(ao, vis, 1.0, 1.0);\n"
    "}\n";

static const char *FS_BRIGHT = "uniform sampler2D color_tex;\n"
                               "void main() {\n"
                               "  vec3 c = texture(color_tex, uv).rgb;\n"
                               "  float l = max(c.r, max(c.g, c.b));\n"
                               "  o = vec4(c * smoothstep(0.72, 1.0, l), 1.0);\n"
                               "}\n";

static const char *FS_BLUR = "uniform sampler2D src;\n"
                             "uniform vec2 dir;\n" // one texel along the blur
                             "void main() {\n"
                             "  vec3 c = texture(src, uv).rgb * 0.227;\n"
                             "  c += (texture(src, uv + dir * 1.385).rgb + texture(src, uv - dir * 1.385).rgb) * 0.316;\n"
                             "  c += (texture(src, uv + dir * 3.231).rgb + texture(src, uv - dir * 3.231).rgb) * 0.070;\n"
                             "  o = vec4(c, 1.0);\n"
                             "}\n";

static const char *FS_COMPOSE =
    "uniform sampler2D color_tex;\n"
    "uniform sampler2D fx_tex;\n"
    "uniform sampler2D bloom_tex;\n"
    "uniform vec2 texel;\n"    // of the colour
    "uniform vec2 fx_texel;\n"
    "uniform int debug_fx;\n"
    "float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }\n"
    "vec3 col(vec2 p) { return texture(color_tex, p).rgb; }\n"
    "vec3 fxaa() {\n"
    "  vec3 nw = col(uv + vec2(-1.0, -1.0) * texel), ne = col(uv + vec2(1.0, -1.0) * texel);\n"
    "  vec3 sw = col(uv + vec2(-1.0, 1.0) * texel), se = col(uv + vec2(1.0, 1.0) * texel), m = col(uv);\n"
    "  float lnw = luma(nw), lne = luma(ne), lsw = luma(sw), lse = luma(se), lm = luma(m);\n"
    "  float lmin = min(lm, min(min(lnw, lne), min(lsw, lse))), lmax = max(lm, max(max(lnw, lne), max(lsw, lse)));\n"
    "  vec2 d = vec2(-((lnw + lne) - (lsw + lse)), (lnw + lsw) - (lne + lse));\n"
    "  float red = max((lnw + lne + lsw + lse) * 0.03125, 1.0 / 128.0);\n"
    "  d = clamp(d / (min(abs(d.x), abs(d.y)) + red), -8.0, 8.0) * texel;\n"
    "  vec3 a = 0.5 * (col(uv + d * (1.0 / 3.0 - 0.5)) + col(uv + d * (2.0 / 3.0 - 0.5)));\n"
    "  vec3 b = a * 0.5 + 0.25 * (col(uv - d * 0.5) + col(uv + d * 0.5));\n"
    "  float lb = luma(b);\n"
    "  return lb < lmin || lb > lmax ? a : b;\n"
    "}\n"
    "void main() {\n"
    "  vec4 base = texture(color_tex, uv);\n"
    "  vec3 c = fxaa();\n"
    "  float d = texture(depth_tex, uv).r;\n"
    "  if (d < 0.999999) {\n"
    // The traced terms, smoothed over the pixels of the same surface (depth-aware).
    "    float z0 = view_at(uv, d).z;\n"
    "    vec2 acc = vec2(0.0);\n"
    "    float wsum = 0.0;\n"
    "    for (int j = -1; j <= 1; j++) {\n"
    "      for (int i = -1; i <= 1; i++) {\n"
    "        vec2 p = uv + vec2(float(i), float(j)) * fx_texel;\n"
    "        float z = view_pos(p).z;\n"
    "        float w = exp(-abs(z - z0) / (0.02 * abs(z0) + 0.05)) * (i == 0 && j == 0 ? 2.0 : 1.0);\n"
    "        acc += texture(fx_tex, p).rg * w;\n"
    "        wsum += w;\n"
    "      }\n"
    "    }\n"
    "    acc /= max(wsum, 1e-4);\n"
    "    if (debug_fx != 0) { o = vec4(acc.x, acc.y, 0.0, 1.0); return; }\n"
    "    float ao = mix(1.0, acc.x, 0.85);\n"
    "    float light = ao * (0.58 + 0.42 * acc.y);\n"
    "    c *= light * 1.08;\n"
    "  }\n"
    "  c += texture(bloom_tex, uv).rgb * 0.35;\n"
    "  float l = luma(c);\n"
    "  c = mix(vec3(l), c, 1.1);\n"                     // a little more colour
    "  c = (c - 0.5) * 1.04 + 0.5;\n"                   // and contrast
    "  o = vec4(clamp(c, 0.0, 1.0), base.a);\n"
    "}\n";

typedef struct Prog {
    GLuint id;
    GLint pa, pb, pc, sun, texel, radius, samples, steps, dir, fx_texel;
} Prog;
static Prog s_trace, s_bright, s_blur, s_compose;
static GLuint s_vao;

static GLuint shader(GLenum type, const char *a, const char *b) {
    GLuint s = glCreateShader(type);
    const char *src[2] = {a, b};
    glShaderSource(s, b ? 2 : 1, src, NULL);
    glCompileShader(s);
    GLint ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        port_log("post: shader: %s", log);
    }
    return s;
}

static void program(Prog *p, const char *fs) {
    p->id = glCreateProgram();
    glAttachShader(p->id, shader(GL_VERTEX_SHADER, VS, NULL));
    glAttachShader(p->id, shader(GL_FRAGMENT_SHADER, COMMON, fs));
    glLinkProgram(p->id);
    GLint ok;
    glGetProgramiv(p->id, GL_LINK_STATUS, &ok);
    if (!ok) port_log("post: program not linked");
    glUseProgram(p->id);
    p->pa = glGetUniformLocation(p->id, "pa");
    p->pb = glGetUniformLocation(p->id, "pb");
    p->pc = glGetUniformLocation(p->id, "pc");
    p->sun = glGetUniformLocation(p->id, "sun");
    p->texel = glGetUniformLocation(p->id, "texel");
    p->radius = glGetUniformLocation(p->id, "radius");
    p->samples = glGetUniformLocation(p->id, "samples");
    p->steps = glGetUniformLocation(p->id, "steps");
    p->dir = glGetUniformLocation(p->id, "dir");
    p->fx_texel = glGetUniformLocation(p->id, "fx_texel");
    // Texture units: 0 depth, 1 colour, 2 traced terms, 3 bloom (src of the blur).
    glUniform1i(glGetUniformLocation(p->id, "depth_tex"), 0);
    glUniform1i(glGetUniformLocation(p->id, "color_tex"), 1);
    glUniform1i(glGetUniformLocation(p->id, "fx_tex"), 2);
    glUniform1i(glGetUniformLocation(p->id, "bloom_tex"), 3);
    glUniform1i(glGetUniformLocation(p->id, "src"), 3);
}

typedef struct Rt {
    GLuint fbo, tex;
    int w, h;
} Rt;

static void rt_ensure(Rt *r, int w, int h) {
    if (r->tex && r->w == w && r->h == h) return;
    if (r->tex) {
        glDeleteFramebuffers(1, &r->fbo);
        glDeleteTextures(1, &r->tex);
    }
    r->w = w;
    r->h = h;
    glGenTextures(1, &r->tex);
    glBindTexture(GL_TEXTURE_2D, r->tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &r->fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, r->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, r->tex, 0);
}

static Rt s_out[2], s_fx, s_bloom[2];

static void bind(int unit, GLuint tex) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, tex);
}

static void draw_to(const Rt *r) {
    glBindFramebuffer(GL_FRAMEBUFFER, r->fbo);
    glViewport(0, 0, r->w, r->h);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

static void set_projection(const Prog *p, const float *m) {
    glUniform4f(p->pa, m[0], m[5], m[8], m[9]);
    glUniform4f(p->pb, m[10], m[11], m[14], m[15]);
    glUniform2f(p->pc, m[12], m[13]);
}

uint32_t gl3d_post(uint32_t color, uint32_t depth, int w, int h, const Gx3dFrame *f, int slot) {
    const float *m = f->proj;
    if (m[11] == 0 || m[0] == 0 || m[5] == 0) return color; // not a perspective view
    if (!s_trace.id) {
        program(&s_trace, FS_TRACE);
        program(&s_bright, FS_BRIGHT);
        program(&s_blur, FS_BLUR);
        program(&s_compose, FS_COMPOSE);
        glGenVertexArrays(1, &s_vao);
        port_log("post: high quality ready");
    }
    int level = s_level_asked;
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    Rt *out = &s_out[slot & 1];
    rt_ensure(out, w, h);
    int fw = level >= 2 ? w : (w + 1) / 2, fh = level >= 2 ? h : (h + 1) / 2;
    rt_ensure(&s_fx, fw, fh);
    int bw = (w + 3) / 4, bh = (h + 3) / 4;
    rt_ensure(&s_bloom[0], bw, bh);
    rt_ensure(&s_bloom[1], bw, bh);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glBindVertexArray(s_vao);

    // Towards the light, in view space. The courses light from straight above (that would hide every shadow under
    // its caster), so the sun keeps a fixed place over the camera's left shoulder, about 45 degrees high and
    // ahead: karts, walls and pillars throw their shadows towards the camera and to the right, as in a sunny
    // afternoon. A course with a slanted light of its own keeps it.
    const float *v = f->view;
    float lx = -f->light[0], ly = -f->light[1], lz = -f->light[2];
    float sx = -0.62f, sy = 0.66f, sz = -0.42f;
    if (ly < 0.8f) {
        sx = lx * v[0] + ly * v[3] + lz * v[6];
        sy = lx * v[1] + ly * v[4] + lz * v[7];
        sz = lx * v[2] + ly * v[5] + lz * v[8];
    }
    float sl = sqrtf(sx * sx + sy * sy + sz * sz);
    if (sl > 0) sx /= sl, sy /= sl, sz /= sl;

    bind(0, depth);
    bind(1, color);
    glUseProgram(s_trace.id);
    set_projection(&s_trace, m);
    glUniform3f(s_trace.sun, sx, sy, sz);
    glUniform2f(s_trace.texel, 1.0f / w, 1.0f / h);
    glUniform1f(s_trace.radius, 0.9f);
    glUniform1i(s_trace.samples, level >= 2 ? 12 : 8);
    glUniform1i(s_trace.steps, level >= 2 ? 24 : 16);
    glUniform1f(glGetUniformLocation(s_trace.id, "thick"), 0.35f);
    glUniform1f(glGetUniformLocation(s_trace.id, "stride"), level >= 2 ? 1.22f : 1.32f);
    draw_to(&s_fx);

    glUseProgram(s_bright.id);
    draw_to(&s_bloom[0]);
    glUseProgram(s_blur.id);
    bind(3, s_bloom[0].tex);
    glUniform2f(s_blur.dir, 1.0f / bw, 0);
    draw_to(&s_bloom[1]);
    bind(3, s_bloom[1].tex);
    glUniform2f(s_blur.dir, 0, 1.0f / bh);
    draw_to(&s_bloom[0]);

    glUseProgram(s_compose.id);
    set_projection(&s_compose, m);
    bind(2, s_fx.tex);
    bind(3, s_bloom[0].tex);
    glUniform2f(s_compose.texel, 1.0f / w, 1.0f / h);
    glUniform2f(s_compose.fx_texel, 1.0f / fw, 1.0f / fh);
    static int debug = -1;
    if (debug < 0) debug = getenv("MKDS_POST_DEBUG") != NULL;
    glUniform1i(glGetUniformLocation(s_compose.id, "debug_fx"), debug);
    draw_to(out);

    for (int i = 3; i >= 0; i--) bind(i, 0);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    return out->tex;
}

// ---------------------------------------------------------------------------------------------- the blur of boosts
// On the DS (decomp disp_cap.c, DISP_CAP_MODE_BLEND, never turned on) the display capture blends each frame with the
// one before. Here the race's 3D view alone is blended, at its own resolution: what is drawn over it stays sharp.
static const char *FS_MOTION = "uniform sampler2D color_tex;\n"
                               "uniform sampler2D fx_tex;\n" // the view shown before
                               "uniform float keep;\n"
                               "void main() {\n"
                               "  vec4 c = texture(color_tex, uv);\n"
                               "  o = vec4(mix(c.rgb, texture(fx_tex, uv).rgb, keep), c.a);\n"
                               "}\n";
static Prog s_motion;
static Rt s_trail[2][2];
static struct {
    int cur;
    bool valid;
    double when;
} s_trail_state[2];

uint32_t gl3d_motion_blur(uint32_t color, int w, int h, int slot, int keep, double when) {
    slot &= 1;
    if (keep <= 0) {
        s_trail_state[slot].valid = false;
        return color;
    }
    if (keep > 15) keep = 15;
    if (!s_motion.id) {
        program(&s_motion, FS_MOTION);
        if (!s_vao) glGenVertexArrays(1, &s_vao);
    }
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    int next = s_trail_state[slot].cur ^ 1;
    Rt *to = &s_trail[slot][next], *from = &s_trail[slot][s_trail_state[slot].cur];
    double passed = when - s_trail_state[slot].when;
    // A cut, a long stop or another size: nothing to blend with. The same moment drawn again stays as it was.
    if (from->w != w || from->h != h || passed < -2 || passed > 8) s_trail_state[slot].valid = false;
    if (passed < 0) passed = 0;
    float k = s_trail_state[slot].valid ? powf(keep / 16.0f, (float) passed) : 0.0f;
    rt_ensure(to, w, h);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glBindVertexArray(s_vao);
    glUseProgram(s_motion.id);
    glUniform1f(glGetUniformLocation(s_motion.id, "keep"), k);
    bind(2, s_trail_state[slot].valid ? from->tex : color);
    bind(1, color);
    draw_to(to);
    for (int i = 2; i >= 0; i--) bind(i, 0);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    s_trail_state[slot].cur = next;
    s_trail_state[slot].valid = true;
    s_trail_state[slot].when = when;
    return to->tex;
}
