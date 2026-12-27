/* phosh-fast.so: makes Phosh redraw itself faster when the picture turns. Loaded into phosh only (LD_PRELOAD in nura-session).
 * Build: ./alp.sh "cd /src/nura/phosh-fast && gcc -O3 -Wall -shared -fPIC -o phosh-fast.so phosh-fast.c", then to /nura/usr/local/lib on the phone.
 *  h  big shared pictures (one is about 19 MB) come from 2 MB pages instead of 4 KB pages; needs shmem_enabled = advise
 *  s  the wallpaper is scaled by four threads instead of one; the result is the same, byte for byte (see check.c)
 *  c  the wallpaper is converted for drawing once, not at every drawing, and by four threads
 *  g  app grid: always three evenly spread columns (Phosh fits four, rows of three then looked shifted left)
 * PHOSH_FAST=letters switches on only these parts, for measuring; not set = all. Uses only public functions of the libraries, so it does not depend on Phosh's version. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
typedef void Pixbuf, Cairo, Surface;
static int on_h = 1, on_s = 1, on_c = 1, on_g = 1;
static void *(*real_mmap)(void *, size_t, int, int, int, off_t);
static void (*real_scale)(const Pixbuf *, Pixbuf *, int, int, int, int, double, double, double, double, int);
static void (*real_source)(Cairo *, const Pixbuf *, double, double);
#define NEXT(p, n) (*(void **)&(p) = dlsym(RTLD_NEXT, n))
#define FIND(n) dlsym(RTLD_DEFAULT, n)

__attribute__((constructor)) static void start(void)
{
	const char *e = getenv("PHOSH_FAST");
	if (e) { on_h = !!strchr(e, 'h'); on_s = !!strchr(e, 's'); on_c = !!strchr(e, 'c'); on_g = !!strchr(e, 'g'); }
	unsetenv("LD_PRELOAD"); /* the apps that Phosh starts must not get this library */
	NEXT(real_mmap, "mmap"); NEXT(real_scale, "gdk_pixbuf_scale"); NEXT(real_source, "gdk_cairo_set_source_pixbuf");
}

void *mmap(void *a, size_t n, int prot, int flags, int fd, off_t off)
{
	void *p;
	if (!real_mmap) NEXT(real_mmap, "mmap");
	p = real_mmap(a, n, prot, flags, fd, off);
	if (on_h && p != MAP_FAILED && fd >= 0 && n >= (4u << 20) && (flags & MAP_TYPE) == MAP_SHARED && (prot & PROT_WRITE))
		madvise(p, n, MADV_HUGEPAGE); /* if it does not work, small pages are used as before */
	return p;
}

struct part { const Pixbuf *src; Pixbuf *dst; int x, y, w, h; double ox, oy, sx, sy; int how; };
static void *scale_part(void *v)
{
	struct part *p = v;
	real_scale(p->src, p->dst, p->x, p->y, p->w, p->h, p->ox, p->oy, p->sx, p->sy, p->how);
	return NULL;
}
void gdk_pixbuf_scale(const Pixbuf *src, Pixbuf *dst, int x, int y, int w, int h, double ox, double oy, double sx, double sy, int how)
{
	enum { N = 4 };
	struct part p[N]; pthread_t t[N]; int ok[N] = {0}, i;
	unsigned char *(*pixels)(const Pixbuf *) = FIND("gdk_pixbuf_get_pixels");
	if (!on_s || !pixels || h < 400 || (long)w * h < 1000000) { real_scale(src, dst, x, y, w, h, ox, oy, sx, sy, how); return; }
	pixels(src); pixels(dst); /* so that the threads find both ready to use */
	for (i = 0; i < N; i++) {
		int a = (long)h * i / N, b = (long)h * (i + 1) / N;
		p[i] = (struct part){ src, dst, x, y + a, w, b - a, ox, oy, sx, sy, how };
		if (i) ok[i] = !pthread_create(&t[i], NULL, scale_part, &p[i]);
	}
	scale_part(&p[0]);
	for (i = 1; i < N; i++) if (ok[i]) pthread_join(t[i], NULL); else scale_part(&p[i]);
}

/* RGB picture to the form cairo draws (blue, green, red, unused), what gdk_cairo_surface_create_from_pixbuf does with one thread */
struct rows { const unsigned char *in; unsigned char *out; int w, h, is, os; };
static void *rows_part(void *v)
{
	struct rows *r = v;
	for (int y = 0; y < r->h; y++) {
		const unsigned char *restrict p = r->in + (size_t)y * r->is; unsigned char *restrict q = r->out + (size_t)y * r->os;
		for (int x = 0; x < r->w; x++) { q[4*x] = p[3*x+2]; q[4*x+1] = p[3*x+1]; q[4*x+2] = p[3*x]; q[4*x+3] = 255; }
	}
	return NULL;
}
Surface *phosh_fast_convert(const Pixbuf *pb)
{
	enum { N = 4 };
	int (*num)(const Pixbuf *); unsigned char *(*pixels)(const Pixbuf *) = FIND("gdk_pixbuf_get_pixels"), *(*data)(Surface *) = FIND("cairo_image_surface_get_data");
	Surface *(*create)(int, int, int) = FIND("cairo_image_surface_create"), *s; void (*flush)(Surface *) = FIND("cairo_surface_flush"), (*dirty)(Surface *) = FIND("cairo_surface_mark_dirty"), (*drop)(Surface *) = FIND("cairo_surface_destroy");
	int (*stride)(Surface *) = FIND("cairo_image_surface_get_stride"); struct rows p[N]; pthread_t t[N]; int ok[N] = {0}, i, w, h, is, os; const unsigned char *in; unsigned char *out;
	*(void **)&num = FIND("gdk_pixbuf_get_n_channels"); if (!num || num(pb) != 3 || !pixels || !data || !create || !flush || !dirty || !drop || !stride) return NULL;
	num = FIND("gdk_pixbuf_get_width"); w = num(pb); num = FIND("gdk_pixbuf_get_height"); h = num(pb); num = FIND("gdk_pixbuf_get_rowstride"); is = num(pb);
	s = create(1 /* RGB24 */, w, h); flush(s); in = pixels(pb); if (!(out = data(s))) { drop(s); return NULL; } os = stride(s);
	for (i = 0; i < N; i++) {
		int a = (long)h * i / N, b = (long)h * (i + 1) / N;
		p[i] = (struct rows){ in + (size_t)a * is, out + (size_t)a * os, w, b - a, is, os };
		if (i) ok[i] = !pthread_create(&t[i], NULL, rows_part, &p[i]);
	}
	rows_part(&p[0]);
	for (i = 1; i < N; i++) if (ok[i]) pthread_join(t[i], NULL); else rows_part(&p[i]);
	dirty(s); return s;
}

void gdk_cairo_set_source_pixbuf(Cairo *cr, const Pixbuf *pb, double x, double y)
{
	static const char key[] = "phosh-fast-surface";
	int (*width)(const Pixbuf *) = FIND("gdk_pixbuf_get_width"), (*height)(const Pixbuf *) = FIND("gdk_pixbuf_get_height");
	void *(*get)(void *, const char *) = FIND("g_object_get_data");
	void (*set)(void *, const char *, void *, void (*)(void *)) = FIND("g_object_set_data_full");
	Surface *(*make)(const Pixbuf *, int, void *) = FIND("gdk_cairo_surface_create_from_pixbuf");
	void (*source)(Cairo *, Surface *, double, double) = FIND("cairo_set_source_surface"), (*drop)(void *) = FIND("cairo_surface_destroy");
	Surface *s;
	if (!on_c || !width || !height || !get || !set || !make || !source || !drop || (long)width(pb) * height(pb) < 1000000) { real_source(cr, pb, x, y); return; }
	if (!(s = get((void *)pb, key))) { if (!(s = phosh_fast_convert(pb))) s = make(pb, 1, NULL); set((void *)pb, key, s, drop); } /* goes away together with the pixbuf */
	source(cr, s, x, y);
}

/* App grid: Phosh fills its three grids (favourites, apps, folder) with gtk_flow_box_bind_model. GtkFlowBox puts as many in a row as fit (four upright, five sideways),
 * so rows of three looked shifted left. Always three, spread evenly over the width. */
void gtk_flow_box_bind_model(void *box, void *model, void *create, void *data, void (*destroy)(void *))
{
	static void (*real)(void *, void *, void *, void *, void (*)(void *));
	void (*set)(void *, unsigned) = (void (*)(void *, unsigned))FIND("gtk_flow_box_set_max_children_per_line");
	if (!real) NEXT(real, "gtk_flow_box_bind_model");
	real(box, model, create, data, destroy);
	if (on_g && set) set(box, 3);
}
