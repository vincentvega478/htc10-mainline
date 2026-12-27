/* frames: draws the turning animation without phoc, computed by the processor, into f-NN.ppm (panel pixels, width/4): frames OLD.ppm NEW.ppm QUARTERS [STEPS] (both as the panel sees them) */
#include <math.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../turn.h"
static GLuint load(const char *f, int *w, int *h)
{
	FILE *i = fopen(f, "rb"); GLuint t; if (!i || fscanf(i, "P6 %d %d 255", w, h) != 2) exit(3); fgetc(i); unsigned char *p = malloc(*w * *h * 3); if (!fread(p, 1, *w * *h * 3, i)) exit(3); fclose(i);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, *w, *h, 0, GL_RGB, GL_UNSIGNED_BYTE, p); free(p); return t;
}
int main(int c, char **v)
{
	EGLDisplay d = ((PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT"))(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, 0); EGLConfig k; EGLint n;
	if (!eglInitialize(d, 0, 0)) return 1; eglBindAPI(EGL_OPENGL_ES_API); eglChooseConfig(d, (EGLint[]){EGL_SURFACE_TYPE, 0, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE}, &k, 1, &n);
	EGLContext x = eglCreateContext(d, k, 0, (EGLint[]){EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}); if (!eglMakeCurrent(d, 0, 0, x)) return 2;
	int w, h; GLuint a = load(v[1], &w, &h), b = load(v[2], &w, &h), t, f, fb; int q = atoi(v[3]); printf("%s, %dx%d\n", glGetString(GL_RENDERER), w, h);
	glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0); glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
	glGenFramebuffers(1, &fb); glViewport(0, 0, w, h); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); unsigned char *p = malloc(w * h * 4), *o = malloc(w * h * 4);
	glBindFramebuffer(GL_FRAMEBUFFER, fb); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, a, 0); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, o);
	unsigned char *z = malloc(w * h * 4); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, b, 0); glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, z);
	int n2 = c > 4 ? atoi(v[4]) : 14;
	for (int i = 0; i <= n2; i++) {
		/* the new desktop underneath */
		glBindFramebuffer(GL_FRAMEBUFFER, fb); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, b, 0); glBindTexture(GL_TEXTURE_2D, t); glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w, h);
		glBindFramebuffer(GL_FRAMEBUFFER, f); if (!turn_draw(a, w, h, q, (float)i / n2, i == 0)) { puts("does not work"); return 4; }
		glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, p);
		if (!i || i == n2) { unsigned char *r = i ? z : o; int m = 0; for (int j = 0; j < w * h * 4; j++) if (j % 4 < 3 && abs(p[j] - r[j]) > m) m = abs(p[j] - r[j]); printf("%s: largest difference %d of 255\n", i ? "last step against the new picture" : "first step against the old picture", m); }
		char nm[32]; sprintf(nm, "f-%02d.ppm", i); FILE *u = fopen(nm, "wb"); fprintf(u, "P6\n%d %d\n255\n", w / 4, h / 4); for (int y = 0; y < h / 4; y++) for (int j = 0; j < w / 4; j++) fwrite(p + ((y * 4) * w + j * 4) * 4, 1, 3, u); fclose(u);
	}
	printf("errors %x\n", glGetError()); return 0;
}
