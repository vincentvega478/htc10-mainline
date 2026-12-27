/* chipbench: how long does the graphics chip need? Draws into a 1440x2560 picture in memory, nothing on the screen. */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static int cmp(const void *a, const void *b) { double x = *(double *)a - *(double *)b; return x < 0 ? -1 : x > 0; }
#define W 1440
#define H 2560
static GLuint sh(GLenum t, const char *s) { GLuint x = glCreateShader(t); glShaderSource(x, 1, &s, 0); glCompileShader(x); GLint ok; glGetShaderiv(x, GL_COMPILE_STATUS, &ok); if (!ok) { char l[500]; glGetShaderInfoLog(x, 500, 0, l); puts(l); exit(1); } return x; }
static GLuint tex, prog, fbt[3], fb[3]; static int cur;
static void quad(int n) { glUseProgram(prog); glBindTexture(GL_TEXTURE_2D, tex); for (int i = 0; i < n; i++) glDrawArrays(GL_TRIANGLES, 0, 3); }
static void job(int k)
{
	cur = (cur + 1) % 3; glBindFramebuffer(GL_FRAMEBUFFER, fb[cur]); glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND);
	switch (k) {
	case 0: glEnable(GL_SCISSOR_TEST); glScissor(0, 0, 16, 16); glClear(GL_COLOR_BUFFER_BIT); break;
	case 1: glClear(GL_COLOR_BUFFER_BIT); break;
	case 2: glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, (GLenum[]){GL_COLOR_ATTACHMENT0}); quad(1); break;
	case 3: quad(1); break;
	case 4: glClear(GL_COLOR_BUFFER_BIT); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); quad(4); break;
	case 5: glEnable(GL_SCISSOR_TEST); glScissor(600, 600, 200, 200); quad(1); break;
	}
}
int main(int c, char **v)
{
	static const char *n[] = {"empty job (16x16)", "clear full screen", "one full picture", "same, old kept", "clear + 4 layers", "200x200 patch, old kept"};
	EGLDisplay d = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, 0, 0); EGLint a, b; if (!eglInitialize(d, &a, &b)) { puts("no EGL"); return 1; }
	eglBindAPI(EGL_OPENGL_ES_API); EGLConfig cf; EGLint nc, ca[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, 0, EGL_NONE}; eglChooseConfig(d, ca, &cf, 1, &nc);
	EGLContext x = eglCreateContext(d, cf, 0, (EGLint[]){EGL_CONTEXT_MAJOR_VERSION, 3, EGL_NONE}); if (!eglMakeCurrent(d, 0, 0, x)) { puts("no context"); return 1; }
	printf("%s\n", glGetString(GL_RENDERER));
	prog = glCreateProgram(); glAttachShader(prog, sh(GL_VERTEX_SHADER, "#version 300 es\nout vec2 t;void main(){vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));t=p;gl_Position=vec4(p*2.-1.,0,1);}")); glAttachShader(prog, sh(GL_FRAGMENT_SHADER, "#version 300 es\nprecision mediump float;in vec2 t;uniform sampler2D s;out vec4 o;void main(){o=texture(s,t)*.9;}")); glLinkProgram(prog);
	glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex); glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, W, H); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glGenTextures(3, fbt); glGenFramebuffers(3, fb); for (int i = 0; i < 3; i++) { glBindTexture(GL_TEXTURE_2D, fbt[i]); glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, W, H); glBindFramebuffer(GL_FRAMEBUFFER, fb[i]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fbt[i], 0); }
	GLuint va; glGenVertexArrays(1, &va); glBindVertexArray(va); glViewport(0, 0, W, H);
	int gap = c > 1 ? atoi(v[1]) : 0;
	for (int k = 0; k < 6; k++) { double T[40]; for (int i = 0; i < 6; i++) { job(k); glFinish(); } for (int i = 0; i < 40; i++) { if (gap) usleep(gap * 1000); double t = now(); job(k); glFinish(); T[i] = now() - t; } qsort(T, 40, sizeof *T, cmp); printf("%-26s middle %6.2f ms, best %6.2f, worst %6.2f\n", n[k], T[20], T[0], T[39]); }
	return 0;
}
