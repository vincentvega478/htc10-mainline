/* shaders-ahead.c: the graphics driver takes 2..30 ms to get a shader program of GTK ready, in every run of a program, and the picture stands still meanwhile. This remembers which ones were
 * needed (~/.cache/settings-list/shaders-<GTK version>) and gets them ready ahead of time in the next run, one at a time, while nothing is moving. GTK (gskgldevice.c) makes both shaders first, then asks
 * for a program: if there is a ready one for exactly these two texts, it gets that one. Everything runs on the main thread, in GTK's own drawing context. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define MAXP 64
#define MAXS 4096
#define MAXT (1 << 20)
struct text { unsigned len; unsigned long h; char *s; };
struct prog { unsigned long hv, hf; unsigned id; char *v, *f; unsigned nv, nf, na; struct { unsigned i; char name[60]; } a[16]; int done; };
struct rec { char magic[8]; unsigned nv, nf, na, sum; };
static struct prog P[MAXP]; static int np, nfile, off;
static struct text T[MAXS]; static unsigned type_of[MAXS], lastv, lastf, given[MAXP], ngiven;
static struct prog now_p; static unsigned now_id;	/* the program GTK is putting together */
static void *ctx; static double drawn; static char file[512];
static unsigned (*createS)(unsigned), (*createP)(void); static void (*src)(unsigned, int, const char *const *, const int *), (*comp)(unsigned), (*att)(unsigned, unsigned), (*det)(unsigned, unsigned), (*lnk)(unsigned),
	(*use)(unsigned), (*bind)(unsigned, unsigned, const char *), (*geti)(unsigned, unsigned, int *), (*delS)(unsigned), (*delP)(unsigned); static void *(*current)(void);

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static unsigned long hash(const char *s, unsigned n) { unsigned long h = 0xcbf29ce484222325; while (n--) h = (h ^ (unsigned char)*s++) * 0x100000001b3; return h; }
static double t0; static int say;
#define SAY(...) do { if (say) { fprintf(stderr, "AHEAD %.0f ", now() - t0); fprintf(stderr, __VA_ARGS__); } } while (0)
static int is_given(unsigned p) { unsigned i; for (i = 0; i < ngiven; i++) if (given[i] == p) return 1; return 0; }

static unsigned my_createS(unsigned type) { unsigned s = createS(type); if (s < MAXS) type_of[s] = type; return s; }
static void my_src(unsigned s, int c, const char *const *v, const int *l)
{
	unsigned n = 0, k; int i; char *b = 0;

	src(s, c, v, l);
	if (off || s >= MAXS) return;
	for (i = 0; i < c; i++) n += l && l[i] >= 0 ? (unsigned)l[i] : strlen(v[i]);
	free(T[s].s); T[s].s = 0;
	if (n && n < MAXT && (b = malloc(n))) {
		for (i = 0, n = 0; i < c; i++, n += k) { k = l && l[i] >= 0 ? (unsigned)l[i] : strlen(v[i]); memcpy(b + n, v[i], k); }
		T[s].s = b; T[s].len = n; T[s].h = hash(b, n);
	}
	if (type_of[s] == 0x8B31) lastv = b ? s : 0; else lastf = b ? s : 0; /* vertex, fragment */
}
static unsigned my_createP(void)
{
	unsigned k; int i;

	now_id = 0;
	if (!off && lastv && lastf && current() == ctx)
		for (i = 0; i < np; i++)
			if (P[i].id && P[i].hv == T[lastv].h && P[i].hf == T[lastf].h && ngiven < MAXP) { now_id = given[ngiven++] = P[i].id; P[i].id = 0; SAY("GTK gets ready program %d\n", i); return now_id; }
	memset(&now_p, 0, sizeof now_p);
	now_id = createP();
	for (k = 0; k < ngiven; k++) if (given[k] == now_id) given[k] = given[--ngiven]; /* deleted by GTK since, and the number is in use again */
	return now_id;
}
static void my_att(unsigned p, unsigned s)
{
	if (is_given(p)) return;
	att(p, s);
	if (off || p != now_id || s >= MAXS || !T[s].s) return;
	if (type_of[s] == 0x8B31) { now_p.hv = T[s].h; now_p.v = T[s].s; now_p.nv = T[s].len; } else { now_p.hf = T[s].h; now_p.f = T[s].s; now_p.nf = T[s].len; }
}
static void my_det(unsigned p, unsigned s) { if (!is_given(p)) det(p, s); }
static void my_bind(unsigned p, unsigned i, const char *n)
{
	if (is_given(p)) return;
	bind(p, i, n);
	if (p != now_id) return;
	if (now_p.na < 16 && strlen(n) < 60) { now_p.a[now_p.na].i = i; strcpy(now_p.a[now_p.na++].name, n); } else now_p.nv = 0; /* can't be written down: leave it out */
}
static void linked(unsigned p)
{
	struct rec r = { "SHA1", now_p.nv, now_p.nf, now_p.na, 0 }; FILE *f; int i, ok = 0;

	if (is_given(p)) return;
	lnk(p); drawn = now();
	if (off || p != now_id || !now_p.nv || !now_p.nf) return;
	if (ctx != current()) SAY("context %p -> %p\n", ctx, current());
	ctx = current(); now_id = 0;
	SAY("GTK links one itself\n");
	for (i = 0; i < np; i++) if (P[i].hv == now_p.hv && P[i].hf == now_p.hf) { P[i].done = 1; return; } /* known, only not ready yet */
	geti(p, 0x8B82, &ok);
	if (!ok || nfile >= MAXP || !*file || !(f = fopen(file, "ab"))) return;
	r.sum = (unsigned)(now_p.hv ^ now_p.hf); nfile++;
	fwrite(&r, sizeof r, 1, f); fwrite(now_p.a, sizeof now_p.a[0], now_p.na, f); fwrite(now_p.v, 1, now_p.nv, f); fwrite(now_p.f, 1, now_p.nf, f); fclose(f);
}
static void drop(unsigned s) { if (s < MAXS) { free(T[s].s); T[s].s = 0; } }
static void my_lnk(unsigned p) { linked(p); drop(lastv); drop(lastf); lastv = lastf = 0; memset(&now_p, 0, sizeof now_p); }
static void my_use(unsigned p) { drawn = now(); use(p); }

static unsigned shader(unsigned type, const char *s, int n) { unsigned x = createS(type); src(x, 1, &s, &n); comp(x); return x; }

/* Every 40 ms, only when the program has nothing else to do: one program, if nothing was drawn for 0.15 s. */
static int tick(void *d)
{
	static int at, late; unsigned v, f, k; int ok = 0;

	while (at < np && (P[at].done || P[at].id)) at++;
	if (off || at >= np || late > 1500) { for (at = 0; at < np; at++) { free(P[at].v); free(P[at].f); P[at].v = P[at].f = 0; } return 0; }
	if (!ctx || current() != ctx || now() - drawn < 150) { late++; SAY("wait %d: context %p, mine %p, drawn %.0f ms ago\n", late, current(), ctx, now() - drawn); return 1; }
	v = shader(0x8B31, P[at].v, P[at].nv); f = shader(0x8B30, P[at].f, P[at].nf); P[at].id = createP();
	att(P[at].id, v); att(P[at].id, f);
	for (k = 0; k < P[at].na; k++) bind(P[at].id, P[at].a[k].i, P[at].a[k].name);
	lnk(P[at].id); geti(P[at].id, 0x8B82, &ok);
	det(P[at].id, v); det(P[at].id, f); delS(v); delS(f);
	if (!ok) { delP(P[at].id); P[at].id = 0; }
	SAY("program %d ready: %d\n", at, ok);
	P[at++].done = 1;
	return 1;
}

static void load(void)
{
	FILE *f = fopen(file, "rb"); struct rec r; struct prog *p;

	if (!f) return;
	while (np < MAXP && fread(&r, sizeof r, 1, f) == 1 && !memcmp(r.magic, "SHA1", 5) && r.nv && r.nf && r.nv < MAXT && r.nf < MAXT && r.na <= 16) {
		p = &P[np]; memset(p, 0, sizeof *p); p->v = malloc(r.nv); p->f = malloc(r.nf); p->nv = r.nv; p->nf = r.nf; p->na = r.na;
		if (!p->v || !p->f || fread(p->a, sizeof p->a[0], r.na, f) != r.na || fread(p->v, 1, r.nv, f) != r.nv || fread(p->f, 1, r.nf, f) != r.nf) break;
		p->hv = hash(p->v, p->nv); p->hf = hash(p->f, p->nf);
		if ((unsigned)(p->hv ^ p->hf) != r.sum) break;
		np++;
	}
	if (np < MAXP && !feof(f)) { np = 0; fclose(f); unlink(file); return; } /* damaged: start over */
	nfile = np; fclose(f);
}

__attribute__((constructor)) static void start(void)
{
	void *(*get)(const char *) = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "eglGetProcAddress"), *(*add)(int, unsigned, int (*)(void *), void *, void *) = (void *(*)(int, unsigned, int (*)(void *), void *, void *))dlsym(RTLD_DEFAULT, "g_timeout_add_full");
	unsigned (*v1)(void) = (unsigned (*)(void))dlsym(RTLD_DEFAULT, "gtk_get_minor_version"), (*v2)(void) = (unsigned (*)(void))dlsym(RTLD_DEFAULT, "gtk_get_micro_version");
	const char *home = getenv("HOME"), *cache = getenv("XDG_CACHE_HOME"); void *h, **e; unsigned i;
	struct { const char *n; void **real, *mine; } L[] = { { "glCreateShader", (void **)&createS, my_createS }, { "glShaderSource", (void **)&src, my_src }, { "glCreateProgram", (void **)&createP, my_createP },
		{ "glAttachShader", (void **)&att, my_att }, { "glDetachShader", (void **)&det, my_det }, { "glBindAttribLocation", (void **)&bind, my_bind }, { "glLinkProgram", (void **)&lnk, my_lnk },
		{ "glUseProgram", (void **)&use, my_use }, { "glCompileShader", (void **)&comp, 0 }, { "glGetProgramiv", (void **)&geti, 0 }, { "glDeleteShader", (void **)&delS, 0 }, { "glDeleteProgram", (void **)&delP, 0 } };
	char n[64];

	t0 = now(); say = !!getenv("SHADERS_AHEAD_LOG");
	if (!get && (h = dlopen("libEGL.so.1", RTLD_NOW | RTLD_GLOBAL))) get = (void *(*)(const char *))dlsym(h, "eglGetProcAddress");
	if (!get || !add || !v1 || !v2 || !(current = (void *(*)(void))get("eglGetCurrentContext")) || (!home && !cache)) return;
	for (i = 0; i < sizeof L / sizeof *L; i++) { snprintf(n, sizeof n, "epoxy_%s", L[i].n); if (!(*L[i].real = get(L[i].n)) || !dlsym(RTLD_DEFAULT, n)) return; }
	/* The variables of the epoxy library, through which GTK calls these. */
	for (i = 0; i < sizeof L / sizeof *L; i++) if (L[i].mine) { snprintf(n, sizeof n, "epoxy_%s", L[i].n); e = dlsym(RTLD_DEFAULT, n); *e = L[i].mine; }
	if (snprintf(file, sizeof file, "%s%s/settings-list/shaders-4.%u.%u", cache ? cache : home, cache ? "" : "/.cache", v1(), v2()) >= (int)sizeof file) { file[0] = 0; return; }
	load();
	if (np) add(300, 40, tick, 0, 0); /* 300: only when there is nothing else to do */
}
