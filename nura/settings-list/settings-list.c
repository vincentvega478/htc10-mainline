/* settings-list.c: GNOME Settings opens on its main list on the phone. At start it queues exactly one step for its window, "load the last page, or the first one";
 * on a narrow (folded) window that step is left out. Pages asked for by name (gnome-control-center wifi) take another path and still open.
 * It also keeps title bars from taking a tap that slides a little for "move the window": the back button in them ignored such taps. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
typedef void (*once_fn)(void *);
typedef unsigned (*idle_fn)(once_fn, void *);
struct job { once_fn f; void *win; int tries; };
#define SYM(n) dlsym(RTLD_DEFAULT, n)

__attribute__((constructor)) static void start(void) { unsetenv("LD_PRELOAD"); } /* not for programs started from Settings */

static int is_settings_window(void *p)
{
	void *(*tops)(void) = (void *(*)(void))SYM("gtk_window_get_toplevels");
	unsigned (*count)(void *) = (unsigned (*)(void *))SYM("g_list_model_get_n_items");
	void *(*item)(void *, unsigned) = (void *(*)(void *, unsigned))SYM("g_list_model_get_item");
	void (*unref)(void *) = (void (*)(void *))SYM("g_object_unref");
	const char *(*name)(void *) = (const char *(*)(void *))SYM("g_type_name_from_instance");
	void *l; unsigned i; int hit = 0;

	if (!p || !tops || !count || !item || !unref || !name || !(l = tops())) return 0;
	for (i = 0; i < count(l) && !hit; i++) { /* p is only looked into once it is known to be a window */
		void *w = item(l, i);
		if (w == p) { const char *n = name(w); hit = n && !strcmp(n, "CcWindow"); }
		if (w) unref(w);
	}
	return hit;
}

/* The cleaning up after "close" takes 0.2 s: take the window off the screen first. */
static int closing(void *win, void *d)
{
	void (*vis)(void *, int) = (void (*)(void *, int))SYM("gtk_widget_set_visible");

	void *(*disp)(void) = (void *(*)(void))SYM("gdk_display_get_default");
	void (*flush)(void *) = (void (*)(void *))SYM("gdk_display_flush");

	if (vis) vis(win, 0);
	if (disp && flush && disp()) flush(disp()); /* or the message waits until the cleaning up is done */
	return 0; /* go on and close */
}

/* Runs once the program is idle. The window is only registered, and only gets its size, some moments after the step was queued: wait for that (at most 3 s). */
static int look(void *d)
{
	static void *done; /* only the first queued step of a window is the page at start */
	struct job *j = d; int folded = 0;
	void (*get)(void *, const char *, ...) = (void (*)(void *, const char *, ...))SYM("g_object_get");
	int (*width)(void *) = (int (*)(void *))SYM("gtk_widget_get_width");

	if (get && width && j->win != done && is_settings_window(j->win)) {
		if (width(j->win) <= 0 && j->tries++ < 100) return 1;
		get(j->win, "collapsed", &folded, (void *)0);
		done = j->win;
		{
			unsigned long (*con)(void *, const char *, int (*)(void *, void *), void *, void *, int) = (unsigned long (*)(void *, const char *, int (*)(void *, void *), void *, void *, int))SYM("g_signal_connect_data");
			if (con) con(j->win, "close-request", closing, 0, 0, 0);
		}
	}
	if (!folded) j->f(j->win);
	free(j);
	return 0;
}

static void first(void *d)
{
	unsigned (*later)(unsigned, int (*)(void *), void *) = (unsigned (*)(unsigned, int (*)(void *), void *))SYM("g_timeout_add");

	if (look(d)) later(30, look, d);
}

unsigned g_idle_add_once(once_fn f, void *data)
{
	static idle_fn real; struct job *j;

	if (!real) real = (idle_fn)dlsym(RTLD_NEXT, "g_idle_add_once");
	if (data && SYM("g_timeout_add") && (j = malloc(sizeof *j))) { j->f = f; j->win = data; j->tries = 0; return real(first, j); }
	return real(f, data);
}

/* Title bars (GtkWindowHandle): switch their drag gestures off as soon as one is made. */
static void (*made_before)(void *);
static void made(void *w)
{
	void *(*ctl)(void *) = (void *(*)(void *))SYM("gtk_widget_observe_controllers");
	unsigned (*count)(void *) = (unsigned (*)(void *))SYM("g_list_model_get_n_items");
	void *(*item)(void *, unsigned) = (void *(*)(void *, unsigned))SYM("g_list_model_get_item");
	void (*unref)(void *) = (void (*)(void *))SYM("g_object_unref");
	const char *(*name)(void *) = (const char *(*)(void *))SYM("g_type_name_from_instance");
	void (*phase)(void *, int) = (void (*)(void *, int))SYM("gtk_event_controller_set_propagation_phase");
	void *l; unsigned i;

	if (made_before) made_before(w);
	if (!ctl || !count || !item || !unref || !name || !phase || !(l = ctl(w))) return;
	for (i = 0; i < count(l); i++) {
		void *c = item(l, i); const char *n = c ? name(c) : 0;
		if (n && !strcmp(n, "GtkGestureDrag")) phase(c, 0); /* GTK_PHASE_NONE */
		if (c) unref(c);
	}
	unref(l);
}

/* Views with pages one can swipe back from (AdwNavigationView): each has a click gesture for the back and forward buttons of a mouse. When a finger touches down it resets itself, and GTK then
 * takes the touch as used up (gtk_gesture_handle_event, "Recognition was triggered, but the gesture reset"). Settings has two such views inside each other: the outer one, which leads back to
 * the list, never saw a finger. Limit the gesture to the back button (8). Bug in libadwaita 1.10.0, back_forward_button_pressed_cb. */
static void (*view_before)(void *);
static void view(void *w)
{
	void *(*ctl)(void *) = (void *(*)(void *))SYM("gtk_widget_observe_controllers");
	unsigned (*count)(void *) = (unsigned (*)(void *))SYM("g_list_model_get_n_items");
	void *(*item)(void *, unsigned) = (void *(*)(void *, unsigned))SYM("g_list_model_get_item");
	void (*unref)(void *) = (void (*)(void *))SYM("g_object_unref");
	const char *(*name)(void *) = (const char *(*)(void *))SYM("g_type_name_from_instance");
	void (*button)(void *, unsigned) = (void (*)(void *, unsigned))SYM("gtk_gesture_single_set_button");
	void *l; unsigned i;

	if (view_before) view_before(w);
	if (!ctl || !count || !item || !unref || !name || !button || !(l = ctl(w))) return;
	for (i = 0; i < count(l); i++) {
		void *c = item(l, i); const char *n = c ? name(c) : 0;
		if (n && !strcmp(n, "GtkGestureClick")) button(c, 8);
		if (c) unref(c);
	}
	unref(l);
}

/* The first widget made from a template is the window itself: GTK is ready by then and no title bar exists yet. */
void gtk_widget_init_template(void *w)
{
	static void (*real)(void *); static int done;

	if (!real) real = (void (*)(void *))dlsym(RTLD_NEXT, "gtk_widget_init_template");
	if (!done) {
		unsigned long (*type)(void) = (unsigned long (*)(void))SYM("gtk_window_handle_get_type");
		void **(*cls)(unsigned long) = (void **(*)(unsigned long))SYM("g_type_class_ref");
		void **c = type && cls ? cls(type()) : 0;
		unsigned long (*vtype)(void) = (unsigned long (*)(void))SYM("adw_navigation_view_get_type");
		void **v = vtype && cls ? cls(vtype()) : 0;

		done = 1;
		if (c) { made_before = (void (*)(void *))c[9]; c[9] = (void *)made; } /* GObjectClass.constructed */
		if (v) { view_before = (void (*)(void *))v[9]; v[9] = (void *)view; }
	}
	real(w);
}

/* Drawings (SVG) on pages such as Multitasking: Settings has each one read by a helper program and stands still meanwhile, about 45 ms per drawing, every time. The result only depends on
 * the drawing and its size: keep it in ~/.cache/settings-list and use it the next time. Settings' own code (cc-texture-utils.c) calls, in this order: write_bytes, in the "size-prepared"
 * signal get_format, is_scalable and set_size, then close and get_pixbuf. Whatever doesn't fit goes the normal way. */
struct head { char magic[8]; int w, h, tw, th, stride, alpha; };	/* own size, wanted size */
#define MAGIC "HTCpic1"
#define G(ret, n, ...) static ret (*n)(__VA_ARGS__); if (!n) n = (ret (*)(__VA_ARGS__))SYM(#n)
#define REAL(ret, n, ...) static ret (*real)(__VA_ARGS__); if (!real) real = (ret (*)(__VA_ARGS__))dlsym(RTLD_NEXT, n)
static int asking, want_w, want_h;	/* only used on Settings' main thread, while one signal is being sent */

void *gdk_pixbuf_loader_get_format(void *l) { REAL(void *, "gdk_pixbuf_loader_get_format", void *); return asking ? 0 : real(l); }
int gdk_pixbuf_format_is_scalable(void *f) { REAL(int, "gdk_pixbuf_format_is_scalable", void *); return asking && !f ? 1 : real(f); }
void gdk_pixbuf_loader_set_size(void *l, int w, int h)
{
	REAL(void, "gdk_pixbuf_loader_set_size", void *, int, int);
	if (asking) { want_w = w; want_h = h; } else real(l, w, h);
}

static void own_size(void *l, int w, int h, int *s) { s[0] = w; s[1] = h; } /* the size the drawing itself has, for the file */

/* The file for this drawing, or 0 if it isn't one. */
static char *file_of(void *bytes)
{
	G(const char *, g_bytes_get_data, void *, unsigned long *);
	G(char *, g_compute_checksum_for_bytes, int, void *);
	G(const char *, g_get_user_cache_dir, void);
	G(char *, g_strconcat, const char *, ...);
	G(void, g_free, void *);
	unsigned long n = 0; const char *d; char *sum, *f; static const char **version;

	if (!g_bytes_get_data || !g_compute_checksum_for_bytes || !g_get_user_cache_dir || !g_strconcat || !g_free) return 0;
	d = g_bytes_get_data(bytes, &n);
	if (!d || n < 64 || (memcmp(d, "<svg", 4) && memcmp(d, "<?xml", 5))) return 0;
	if (!version) version = (const char **)SYM("gdk_pixbuf_version");
	sum = g_compute_checksum_for_bytes(2, bytes); /* SHA-256 */
	f = g_strconcat(g_get_user_cache_dir(), "/settings-list/", sum, "-", version ? *version : "0", (void *)0);
	g_free(sum);
	return f;
}

static void *from_file(void *l, const char *file)
{
	G(void *, g_mapped_file_new, const char *, int, void *);
	G(void *, g_mapped_file_get_bytes, void *);
	G(void, g_mapped_file_unref, void *);
	G(const char *, g_bytes_get_data, void *, unsigned long *);
	G(void *, g_bytes_new_from_bytes, void *, unsigned long, unsigned long);
	G(void, g_bytes_unref, void *);
	G(void *, gdk_pixbuf_new_from_bytes, void *, int, int, int, int, int, int);
	G(void, g_signal_emit_by_name, void *, const char *, ...);
	void *m, *all, *part, *pic = 0; unsigned long n = 0; struct head h;

	if (!g_mapped_file_new || !g_mapped_file_get_bytes || !g_mapped_file_unref || !g_bytes_get_data || !g_bytes_new_from_bytes || !g_bytes_unref || !gdk_pixbuf_new_from_bytes || !g_signal_emit_by_name) return 0;
	if (!(m = g_mapped_file_new(file, 0, 0))) return 0;
	all = g_mapped_file_get_bytes(m); g_mapped_file_unref(m);
	{ const char *d = g_bytes_get_data(all, &n); if (d && n > sizeof h) memcpy(&h, d, sizeof h); else h.magic[0] = 0; }
	if (!memcmp(h.magic, MAGIC, 8) && h.w > 0 && h.h > 0 && h.tw > 0 && h.th > 0 && h.tw <= 8192 && h.th <= 8192 && h.stride >= h.tw * (h.alpha ? 4 : 3) && h.stride <= 8192 * 4 + 64 &&
	    n == sizeof h + (unsigned long)h.stride * h.th) {
		want_w = h.w; want_h = h.h;
		asking = 1; g_signal_emit_by_name(l, "size-prepared", h.w, h.h); asking = 0;
		if (want_w == h.tw && want_h == h.th) {
			part = g_bytes_new_from_bytes(all, sizeof h, n - sizeof h);
			pic = gdk_pixbuf_new_from_bytes(part, 0, !!h.alpha, 8, h.tw, h.th, h.stride);
			g_bytes_unref(part);
		}
	}
	g_bytes_unref(all);
	return pic;
}

int gdk_pixbuf_loader_write_bytes(void *l, void *bytes, void *err)
{
	REAL(int, "gdk_pixbuf_loader_write_bytes", void *, void *, void *);
	G(void, g_object_set_data_full, void *, const char *, void *, void (*)(void *));
	G(void, g_object_unref, void *);
	G(void, g_free, void *);
	G(void *, g_malloc0, unsigned long);
	G(unsigned long, g_signal_connect_data, void *, const char *, void *, void *, void *, int);
	char *f = g_object_set_data_full && g_object_unref && g_malloc0 && g_signal_connect_data ? file_of(bytes) : 0; void *pic; int *s;

	if (!f) return real(l, bytes, err);
	if ((pic = from_file(l, f))) { g_free(f); g_object_set_data_full(l, "htc-pic", pic, g_object_unref); return 1; }
	s = g_malloc0(2 * sizeof *s);
	g_signal_connect_data(l, "size-prepared", (void *)own_size, s, 0, 0);
	g_object_set_data_full(l, "htc-size", s, g_free);
	g_object_set_data_full(l, "htc-file", f, g_free);
	return real(l, bytes, err);
}

static void keep(void *pic, const char *file, const int *s)
{
	G(int, gdk_pixbuf_get_width, void *);
	G(int, gdk_pixbuf_get_height, void *);
	G(int, gdk_pixbuf_get_rowstride, void *);
	G(int, gdk_pixbuf_get_has_alpha, void *);
	G(int, gdk_pixbuf_get_bits_per_sample, void *);
	G(const char *, gdk_pixbuf_read_pixels, void *);
	G(char *, g_path_get_dirname, const char *);
	G(int, g_mkdir_with_parents, const char *, int);
	G(int, g_file_set_contents, const char *, const char *, long, void *);
	G(void, g_free, void *);
	struct head h = { .magic = MAGIC, .w = s[0], .h = s[1] }; char *b, *d; int i, row;

	if (!gdk_pixbuf_get_width || !gdk_pixbuf_get_height || !gdk_pixbuf_get_rowstride || !gdk_pixbuf_get_has_alpha || !gdk_pixbuf_get_bits_per_sample || !gdk_pixbuf_read_pixels || !g_path_get_dirname || !g_mkdir_with_parents || !g_file_set_contents || !g_free) return;
	h.tw = gdk_pixbuf_get_width(pic); h.th = gdk_pixbuf_get_height(pic); h.alpha = gdk_pixbuf_get_has_alpha(pic);
	if (h.w <= 0 || h.h <= 0 || gdk_pixbuf_get_bits_per_sample(pic) != 8 || h.tw > 8192 || h.th > 8192) return;
	row = h.tw * (h.alpha ? 4 : 3); h.stride = (row + 3) & ~3;
	if (!(b = calloc(1, sizeof h + (unsigned long)h.stride * h.th))) return;
	memcpy(b, &h, sizeof h);
	for (i = 0; i < h.th; i++) memcpy(b + sizeof h + (unsigned long)i * h.stride, gdk_pixbuf_read_pixels(pic) + (unsigned long)i * gdk_pixbuf_get_rowstride(pic), row);
	d = g_path_get_dirname(file); g_mkdir_with_parents(d, 0700); g_free(d);
	g_file_set_contents(file, b, sizeof h + (unsigned long)h.stride * h.th, 0); /* written next to it, then renamed: never half a file */
	free(b);
}

int gdk_pixbuf_loader_close(void *l, void *err)
{
	REAL(int, "gdk_pixbuf_loader_close", void *, void *);
	G(void *, g_object_get_data, void *, const char *);
	G(void *, gdk_pixbuf_loader_get_pixbuf, void *);
	void *f, *pic; int r;

	if (!g_object_get_data) return real(l, err);
	if (g_object_get_data(l, "htc-pic")) { real(l, 0); return 1; } /* nothing was written to it: this fails, but it must be closed */
	r = real(l, err);
	if (r && (f = g_object_get_data(l, "htc-file")) && gdk_pixbuf_loader_get_pixbuf && (pic = gdk_pixbuf_loader_get_pixbuf(l))) keep(pic, f, g_object_get_data(l, "htc-size"));
	return r;
}

void *gdk_pixbuf_loader_get_pixbuf(void *l)
{
	REAL(void *, "gdk_pixbuf_loader_get_pixbuf", void *);
	G(void *, g_object_get_data, void *, const char *);
	void *pic = g_object_get_data ? g_object_get_data(l, "htc-pic") : 0;

	return pic ? pic : real(l);
}
