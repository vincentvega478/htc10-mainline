/* shaderlog.c: measuring only. Logs every shader program GTK prepares: when, how long linking takes, and which one. Output on stderr, lines start with SH. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/syscall.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static char name[4096][120]; static unsigned long hash[4096]; static int sh[4096][2]; static double t0, sum; static int n;
static void (*src)(unsigned, int, const char *const *, const int *), (*comp)(unsigned), (*att)(unsigned, unsigned), (*lnk)(unsigned), (*use)(unsigned);
static void my_src(unsigned s, int c, const char *const *v, const int *l)
{
	int i, k = 0; unsigned long h = 5381; char *o = name[s & 4095];
	o[0] = 0;
	for (i = 0; i < c; i++) {
		const char *p = v[i]; long len = l && l[i] >= 0 ? l[i] : (long)strlen(p), j;
		for (j = 0; j < len; j++) h = h * 33 + (unsigned char)p[j];
		if (len < 60 && k + len < 110) { memcpy(o + k, p, len); k += len; o[k] = 0; }
	}
	for (i = 0; o[i]; i++) if (o[i] == '\n') o[i] = ' ';
	hash[s & 4095] = h; src(s, c, v, l);
}
static void my_comp(unsigned s) { double a = now(); comp(s); a = now() - a; sum += a; if (a > 1) fprintf(stderr, "SH   compile %u: %.1f ms\n", s, a); }
static void my_att(unsigned p, unsigned s) { int *q = sh[p & 4095]; q[q[0] ? 1 : 0] = s; att(p, s); }
static void my_lnk(unsigned p)
{
	double a = now(), d; lnk(p); d = now() - a; sum += d; n++;
	fprintf(stderr, "SH %7.0f program %2d (%u, thread %s): link %5.1f ms, total %.0f; %08lx %08lx %s\n", a - t0, n, p, syscall(SYS_gettid) == getpid() ? "main" : "other", d, sum, hash[sh[p & 4095][0] & 4095] & 0xffffffff, hash[sh[p & 4095][1] & 4095] & 0xffffffff, name[sh[p & 4095][1] & 4095]);
}
static void my_use(unsigned p) { static char seen[4096]; double a = now(); use(p); a = now() - a; if (!seen[p & 4095]) { seen[p & 4095] = 1; sum += a; if (a > 1) fprintf(stderr, "SH   first use of %u: %.1f ms\n", p, a); } }
/* The library's variable first points to a stub that looks at that same variable: never call the stub, ask EGL for the real function. */
#define HOOK(v, f, w) do { void **e = dlsym(RTLD_DEFAULT, "epoxy_" f); v = get ? (void *)get(f) : 0; if (e && v) *e = (void *)w; else fprintf(stderr, "SH no %s\n", f); } while (0)
__attribute__((constructor)) static void start(void)
{
	void *(*get)(const char *) = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "eglGetProcAddress");

	if (!get) { void *h = dlopen("libEGL.so.1", RTLD_NOW | RTLD_GLOBAL); if (h) get = (void *(*)(const char *))dlsym(h, "eglGetProcAddress"); }
	t0 = now();
	HOOK(src, "glShaderSource", my_src); HOOK(comp, "glCompileShader", my_comp); HOOK(att, "glAttachShader", my_att); HOOK(lnk, "glLinkProgram", my_lnk); HOOK(use, "glUseProgram", my_use);
}
