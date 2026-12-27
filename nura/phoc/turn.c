/* The animation for turning the picture. Plain OpenGL ES 2, no phoc or wlroots in here, so that it can be tested alone (test/frames.c). */
#include "turn.h"

#include <math.h>
#include <stddef.h>

/* The old picture made smaller and softer step by step, once per turn; the last one, enlarged again smoothly, is what lies behind the sheet */
enum { HALF, QUARTER, D8, D16, D32, WASH, N_TEX };

static const char vert[] =
  "attribute vec2 at; varying vec2 uv;\n"
  "void main() { uv = at; gl_Position = vec4(at * 2.0 - 1.0, 0.0, 1.0); }\n";

/* to half the size, softly */
static const char frag_down[] =
  "precision highp float; uniform sampler2D pic; uniform vec2 px; varying vec2 uv;\n"
  "void main() {\n"
  "  vec3 c = texture2D(pic, uv).rgb * 4.0;\n"
  "  c += texture2D(pic, uv + px).rgb + texture2D(pic, uv - px).rgb + texture2D(pic, uv + vec2(px.x, -px.y)).rgb + texture2D(pic, uv + vec2(-px.x, px.y)).rgb;\n"
  "  gl_FragColor = vec4(c / 8.0, 1.0);\n"
  "}\n";

/* enlarge without visible squares (cubic B-spline out of four samples); px = one pixel of pic, size = its size */
static const char frag_up[] =
  "precision highp float; uniform sampler2D pic; uniform vec2 px; varying vec2 uv;\n"
  "void main() {\n"
  "  vec2 p = uv / px - 0.5, f = fract(p); p -= f;\n"
  "  vec2 f2 = f * f, f3 = f2 * f, w0 = (1.0 - 3.0 * f + 3.0 * f2 - f3) / 6.0, w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0, w3 = f3 / 6.0, w2 = 1.0 - w0 - w1 - w3;\n"
  "  vec2 a = w0 + w1, b = w2 + w3, pa = (p - 0.5 + w1 / a) * px, pb = (p + 1.5 + w3 / b) * px;\n"
  "  vec3 c = a.y * (a.x * texture2D(pic, pa).rgb + b.x * texture2D(pic, vec2(pb.x, pa.y)).rgb) + b.y * (a.x * texture2D(pic, vec2(pa.x, pb.y)).rgb + b.x * texture2D(pic, pb).rgb);\n"
  "  gl_FragColor = vec4(c, 1.0);\n"
  "}\n";

/* All in the panel's pixels from its middle, y down. a = place in the old picture, b = the same place in the new one. */
static const char frag_turn[] =
  "precision highp float; uniform sampler2D old, new, wash; varying vec2 uv;\n"
  "uniform vec2 size, half_a, rot_a, rot_b; uniform float zoom_a, zoom_b, blend, radius;\n"
  "vec2 turned(vec2 p, vec2 r) { return vec2(p.x * r.x - p.y * r.y, p.x * r.y + p.y * r.x); }\n"
  "void main() {\n"
  "  vec2 p = (uv - 0.5) * size, a = turned(p, rot_a), b = turned(p, rot_b);\n"
  "  vec2 o = abs(a) - half_a + radius;\n"
  "  float d = length(max(o, 0.0)) + min(max(o.x, o.y), 0.0) - radius;\n"
  "  vec3 sheet = mix(texture2D(old, a / (size * zoom_a) + 0.5).rgb, texture2D(new, b / (size * zoom_b) + 0.5).rgb, blend);\n"
  "  gl_FragColor = vec4(mix(texture2D(wash, uv).rgb * 0.2, sheet, clamp(0.5 - d, 0.0, 1.0)), 1.0);\n"
  "}\n";

static struct {
  int state; /* 0 = not yet, 1 = ready, -1 = does not work */
  GLuint down, up, turn, tex[N_TEX], fbo[N_TEX], new; /* new: copy of the new picture */
  int w[N_TEX], h[N_TEX];
  GLint d_pic, d_px, u_pic, u_px, t_old, t_new, t_wash, t_size, t_half_a, t_rot_a, t_rot_b, t_zoom_a, t_zoom_b, t_blend, t_radius;
} gl;


static GLuint
make_prog (const char *frag)
{
  GLuint p = glCreateProgram (), s[2] = { glCreateShader (GL_VERTEX_SHADER), glCreateShader (GL_FRAGMENT_SHADER) };
  const char *src[2] = { vert, frag };
  GLint ok = 0;

  for (int i = 0; i < 2; i++) {
    glShaderSource (s[i], 1, &src[i], NULL);
    glCompileShader (s[i]);
    glAttachShader (p, s[i]);
  }
  glBindAttribLocation (p, 0, "at");
  glLinkProgram (p);
  glGetProgramiv (p, GL_LINK_STATUS, &ok);
  for (int i = 0; i < 2; i++)
    glDeleteShader (s[i]);
  if (!ok) {
    glDeleteProgram (p);
    return 0;
  }
  return p;
}


static void
quad (void)
{
  static const GLfloat at[] = { 0, 0, 1, 0, 0, 1, 1, 1 };

  glBindBuffer (GL_ARRAY_BUFFER, 0);
  glEnableVertexAttribArray (0);
  glVertexAttribPointer (0, 2, GL_FLOAT, GL_FALSE, 0, at);
  glDrawArrays (GL_TRIANGLE_STRIP, 0, 4);
  glDisableVertexAttribArray (0);
}


static void
use_texture (int unit, GLuint tex)
{
  glActiveTexture (GL_TEXTURE0 + unit);
  glBindTexture (GL_TEXTURE_2D, tex);
  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}


/* One step of the blur ladder: from a texture of the size w x h into texture number to */
static void
make_step (int up, GLuint from, int w, int h, int to)
{
  use_texture (0, from);
  glBindFramebuffer (GL_FRAMEBUFFER, gl.fbo[to]);
  glViewport (0, 0, gl.w[to], gl.h[to]);
  glUseProgram (up ? gl.up : gl.down);
  glUniform1i (up ? gl.u_pic : gl.d_pic, 0);
  glUniform2f (up ? gl.u_px : gl.d_px, 1.0f / w, 1.0f / h);
  quad ();
}


static void
make_ladder (GLuint tex, int width, int height)
{
  glDisable (GL_BLEND);
  make_step (0, tex, width, height, HALF);
  for (int i = QUARTER; i <= D32; i++)
    make_step (0, gl.tex[i - 1], gl.w[i - 1], gl.h[i - 1], i);
  make_step (1, gl.tex[D32], gl.w[D32], gl.h[D32], WASH);
}


/* Slow start, quick middle, soft landing: the curve cubic-bezier(0.4, 0, 0.2, 1) */
static float
ease (float x)
{
  float lo = 0, hi = 1, t = x;

  if (x <= 0 || x >= 1)
    return x <= 0 ? 0 : 1;
  for (int i = 0; i < 20; i++) {
    t = (lo + hi) / 2;
    if (3 * (1 - t) * (1 - t) * t * 0.4f + 3 * (1 - t) * t * t * 0.2f + t * t * t < x)
      lo = t;
    else
      hi = t;
  }
  return t * t * (3 - 2 * t);
}


static void
draw_turn (GLuint tex, GLuint new, int width, int height, int quarters, float progress)
{
  float e = ease (progress), full = (quarters == 3 ? -1 : quarters) * (float) M_PI_2, w = width, h = height;
  /* The sheet as the old picture sees it: it starts with the old screen's shape and ends with the new one's */
  float sw = quarters == 2 ? w : w + (h - w) * e, sh = quarters == 2 ? h : h + (w - h) * e;
  float bw = quarters == 2 ? sw : sh, bh = quarters == 2 ? sh : sw;
  float blend = e < 0.2f ? 0 : e > 0.75f ? 1 : (e - 0.2f) / 0.55f;

  use_texture (2, gl.tex[WASH]);
  use_texture (1, new);
  use_texture (0, tex);
  glDisable (GL_BLEND);
  glUseProgram (gl.turn);
  glUniform1i (gl.t_old, 0);
  glUniform1i (gl.t_new, 1);
  glUniform1i (gl.t_wash, 2);
  glUniform2f (gl.t_size, w, h);
  glUniform2f (gl.t_half_a, sw / 2, sh / 2);
  glUniform2f (gl.t_rot_a, cosf (full * e), sinf (full * e));
  glUniform2f (gl.t_rot_b, cosf (full * (e - 1)), sinf (full * (e - 1)));
  /* Both pictures always fill the sheet */
  glUniform1f (gl.t_zoom_a, fmaxf (sw / w, sh / h));
  glUniform1f (gl.t_zoom_b, fmaxf (bw / w, bh / h));
  glUniform1f (gl.t_blend, blend * blend * (3 - 2 * blend));
  glUniform1f (gl.t_radius, 0.16f * w * e * (1 - e));
  quad ();
}


/* leave things as wlroots expects them */
static void
clean_up (void)
{
  for (int i = 2; i >= 0; i--) {
    glActiveTexture (GL_TEXTURE0 + i);
    glBindTexture (GL_TEXTURE_2D, 0);
  }
  glUseProgram (0);
  glEnable (GL_BLEND);
}


bool
turn_prepare (int width, int height)
{
  static const int part[N_TEX] = { 2, 4, 8, 16, 32, 4 };
  static const unsigned char grey[4] = { 128, 128, 128, 255 };
  GLuint dummy;
  GLint fbo;

  if (gl.state)
    return gl.state > 0;

  gl.state = -1;
  gl.down = make_prog (frag_down);
  gl.up = make_prog (frag_up);
  gl.turn = make_prog (frag_turn);
  if (!gl.down || !gl.up || !gl.turn)
    return false;
  gl.d_pic = glGetUniformLocation (gl.down, "pic");
  gl.d_px = glGetUniformLocation (gl.down, "px");
  gl.u_pic = glGetUniformLocation (gl.up, "pic");
  gl.u_px = glGetUniformLocation (gl.up, "px");
  gl.t_old = glGetUniformLocation (gl.turn, "old");
  gl.t_new = glGetUniformLocation (gl.turn, "new");
  gl.t_wash = glGetUniformLocation (gl.turn, "wash");
  gl.t_size = glGetUniformLocation (gl.turn, "size");
  gl.t_half_a = glGetUniformLocation (gl.turn, "half_a");
  gl.t_rot_a = glGetUniformLocation (gl.turn, "rot_a");
  gl.t_rot_b = glGetUniformLocation (gl.turn, "rot_b");
  gl.t_zoom_a = glGetUniformLocation (gl.turn, "zoom_a");
  gl.t_zoom_b = glGetUniformLocation (gl.turn, "zoom_b");
  gl.t_blend = glGetUniformLocation (gl.turn, "blend");
  gl.t_radius = glGetUniformLocation (gl.turn, "radius");

  glGetIntegerv (GL_FRAMEBUFFER_BINDING, &fbo);
  glGenTextures (N_TEX, gl.tex);
  glGenFramebuffers (N_TEX, gl.fbo);
  glGenTextures (1, &gl.new);
  gl.state = 1;
  for (int i = 0; i < N_TEX; i++) {
    gl.w[i] = (width + part[i] - 1) / part[i];
    gl.h[i] = (height + part[i] - 1) / part[i];
    use_texture (0, gl.tex[i]);
    glTexImage2D (GL_TEXTURE_2D, 0, GL_RGBA, gl.w[i], gl.h[i], 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindFramebuffer (GL_FRAMEBUFFER, gl.fbo[i]);
    glFramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gl.tex[i], 0);
    if (glCheckFramebufferStatus (GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
      gl.state = -1;
  }
  if (gl.state > 0) {
    /* Draw with all of them once, out of sight: many drivers finish a program only then. Into HALF, which draw_turn does not read here. */
    glGenTextures (1, &dummy);
    use_texture (0, dummy);
    glTexImage2D (GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, grey);
    make_ladder (dummy, 1, 1);
    glBindFramebuffer (GL_FRAMEBUFFER, gl.fbo[HALF]);
    glViewport (0, 0, gl.w[HALF], gl.h[HALF]);
    draw_turn (dummy, dummy, gl.w[HALF], gl.h[HALF], 1, 0.5f);
    glDeleteTextures (1, &dummy);
  }
  clean_up ();
  glBindFramebuffer (GL_FRAMEBUFFER, fbo);
  glViewport (0, 0, width, height);
  return gl.state > 0;
}


bool
turn_draw (GLuint tex, int width, int height, int quarters, float progress, bool fresh)
{
  if (!turn_prepare (width, height))
    return false;

  use_texture (0, gl.new);
  if (fresh) {
    GLint fbo;

    while (glGetError ());
    glCopyTexImage2D (GL_TEXTURE_2D, 0, GL_RGB, 0, 0, width, height, 0);
    if (glGetError ()) {
      clean_up ();
      return false;
    }
    glGetIntegerv (GL_FRAMEBUFFER_BINDING, &fbo);
    make_ladder (tex, width, height);
    glBindFramebuffer (GL_FRAMEBUFFER, fbo);
    glViewport (0, 0, width, height);
  } else {
    glCopyTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
  }
  draw_turn (tex, gl.new, width, height, quarters, progress);
  clean_up ();
  return true;
}
