/* check: is the wallpaper scaled in four parts the same as in one? With LD_PRELOAD=phosh-fast.so gdk_pixbuf_scale is ours, the plain one comes from the library itself. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
typedef void P;
extern P *gdk_pixbuf_new(int, int, int, int, int); extern unsigned char *gdk_pixbuf_get_pixels(const P *); extern unsigned long gdk_pixbuf_get_byte_length(const P *); extern void g_object_unref(void *);
extern void gdk_pixbuf_scale(const P *, P *, int, int, int, int, double, double, double, double, int);
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
int main(void)
{
	static const int in[][3] = {{3840, 2160, 0}, {1080, 1920, 0}, {4096, 4096, 1}, {2561, 1441, 0}}, out[][2] = {{1648, 2796}, {2928, 1516}};
	void *lib = dlopen("libgdk_pixbuf-2.0.so.0", RTLD_NOW); int bad = 0;
	void (*plain)(const P *, P *, int, int, int, int, double, double, double, double, int); *(void **)&plain = dlsym(lib, "gdk_pixbuf_scale");
	if ((void *)plain == dlsym(RTLD_DEFAULT, "gdk_pixbuf_scale")) { puts("the library is not loaded"); return 2; }
	for (int i = 0; i < 4; i++) for (int o = 0; o < 2; o++) {
		int sw = in[i][0], sh = in[i][1], w = out[o][0], h = out[o][1]; double f = (double)w / sw > (double)h / sh ? (double)w / sw : (double)h / sh, a, b, c;
		P *s = gdk_pixbuf_new(0, in[i][2], 8, sw, sh), *x = gdk_pixbuf_new(0, in[i][2], 8, w, h), *y = gdk_pixbuf_new(0, in[i][2], 8, w, h);
		unsigned char *p = gdk_pixbuf_get_pixels(s); unsigned long n = gdk_pixbuf_get_byte_length(s), r = 1;
		for (unsigned long k = 0; k < n; k++) { r = r * 6364136223846793005ul + 1; p[k] = r >> 56; }
		memset(gdk_pixbuf_get_pixels(x), 1, gdk_pixbuf_get_byte_length(x)); memset(gdk_pixbuf_get_pixels(y), 2, gdk_pixbuf_get_byte_length(y));
		int nw = sw * f + .5, nh = sh * f + .5; a = now();
		plain(s, x, 0, 0, w, h, (nw - w) / -2, (nh - h) / -2, f, f, 2); b = now(); gdk_pixbuf_scale(s, y, 0, 0, w, h, (nw - w) / -2, (nh - h) / -2, f, f, 2); c = now();
		int d = 0; for (int l = 0; l < h; l++) d |= memcmp(gdk_pixbuf_get_pixels(x) + (size_t)l * (gdk_pixbuf_get_byte_length(x) / h + 0), gdk_pixbuf_get_pixels(y) + (size_t)l * (gdk_pixbuf_get_byte_length(y) / h + 0), w * (in[i][2] ? 4 : 3)) != 0;
		printf("%dx%d -> %dx%d: %.0f ms, four parts %.0f ms, %s\n", sw, sh, w, h, b - a, c - b, d ? "DIFFERENT" : "same"); bad |= d;
		g_object_unref(s); g_object_unref(x); g_object_unref(y);
	}
	/* and the conversion for drawing, against GTK's own */
	void *gdk = dlopen("libgdk-3.so.0", RTLD_NOW | RTLD_GLOBAL), *(*ours)(const P *) = dlsym(RTLD_DEFAULT, "phosh_fast_convert");
	void (*theirs)(void *, const P *, double, double) = dlsym(gdk, "gdk_cairo_set_source_pixbuf"), *(*cr_new)(void *) = dlsym(RTLD_DEFAULT, "cairo_create"), *(*img)(int, int, int) = dlsym(RTLD_DEFAULT, "cairo_image_surface_create"), *(*src)(void *) = dlsym(RTLD_DEFAULT, "cairo_get_source"); int (*surf)(void *, void **) = dlsym(RTLD_DEFAULT, "cairo_pattern_get_surface"); void *cr = cr_new(img(0, 8, 8)), *x;
	unsigned char *(*data)(void *) = dlsym(RTLD_DEFAULT, "cairo_image_surface_get_data"); int (*stride)(void *) = dlsym(RTLD_DEFAULT, "cairo_image_surface_get_stride");
	for (int o = 0; o < 2; o++) {
		int w = out[o][0] - o, h = out[o][1]; P *s = gdk_pixbuf_new(0, 0, 8, w, h); unsigned char *p = gdk_pixbuf_get_pixels(s); unsigned long n = gdk_pixbuf_get_byte_length(s), r = 1; double a, b, c; int d = 0;
		for (unsigned long k = 0; k < n; k++) { r = r * 6364136223846793005ul + 1; p[k] = r >> 56; }
		a = now(); theirs(cr, s, 0, 0); b = now(); surf(src(cr), &x); void *y = ours(s); c = now(); if (stride(x) != stride(y)) d = 1;
		for (int l = 0; l < h && !d; l++) for (int k = 0; k < w; k++) d |= memcmp(data(x) + (size_t)l * stride(x) + 4 * k, data(y) + (size_t)l * stride(y) + 4 * k, 3) != 0;
		printf("convert %dx%d: %.0f ms, four parts %.0f ms, %s\n", w, h, b - a, c - b, d ? "DIFFERENT" : "same"); bad |= d;
	}
	return bad;
}
