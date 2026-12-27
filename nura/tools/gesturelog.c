/* gesturelog.c: measuring only. Prints which gesture of which widget takes or refuses a finger, and what the swipe trackers of libadwaita do. Lines start with GES. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#define S(n) dlsym(RTLD_DEFAULT, n)
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static const char *(*tn)(void *); static void *(*vbox)(const void *); static int (*point)(void *, void *, double *, double *); static void *(*vobj)(const void *); static int (*venum)(const void *); static void *(*wid)(void *); static int (*phase)(void *); static void *(*parent)(void *); static void *(*sw)(void *); static const char *(*cname)(void *);
#define V(i) ((const char *)v + 24 * (i))
static void path(void *w) { int i; for (i = 0; w && i < 9; i++, w = parent(w)) { const char *n = tn(w); fprintf(stderr, " %s", !strncmp(n, "Gtk", 3) || !strncmp(n, "Adw", 3) ? n + 3 : n); }; fprintf(stderr, "\n"); }
static int st(void *h, unsigned n, const void *v, void *d)
{
	void *g = vobj(V(0)); static const char *N[] = { "none", "TAKES", "refuses" }, *P[] = { "off", "capture", "bubble", "target" }; int s = venum(V(2)); double x = -1, y = -1; point(g, vbox(V(1)), &x, &y);
	fprintf(stderr, "GES %.0f %-7s at %.0f,%.0f %s(%s) of", now(), N[s & 3], x, y, tn(g) + 3, P[phase(g) & 3]); path(wid(g)); return 1;
}
static int ev(void *h, unsigned n, const void *v, void *d)
{
	void *g = vobj(V(0)), *w = wid(g); static int upd; if (!w || strcmp(tn(w), "AdwNavigationView")) return 1;
	if (!strcmp(d, "update") && upd++ > 12) return 1;
	fprintf(stderr, "GES %.0f   %s %s(%s) of %p", now(), (char *)d, tn(g) + 3, phase(g) == 1 ? "capture" : phase(g) == 2 ? "bubble" : "off", w); path(w); return 1;
}
static int sig(void *h, unsigned n, const void *v, void *d)
{
	static int upd; void *t = vobj(V(0)); if (!strcmp(d, "update-swipe") && upd++ % 8) return 1;
	fprintf(stderr, "GES %.0f SWIPE %s of", now(), (char *)d); path(sw(t)); return 1;
}
void gtk_widget_init_template(void *w)
{
	static void (*real)(void *); static int done; if (!real) real = dlsym(RTLD_NEXT, "gtk_widget_init_template");
	if (!done) {
		void *(*ref)(unsigned long) = S("g_type_class_ref"); unsigned (*look)(const char *, unsigned long) = S("g_signal_lookup"); unsigned long (*hook)(unsigned, unsigned, void *, void *, void *) = S("g_signal_add_emission_hook");
		unsigned long (*tg)(void) = S("gtk_gesture_get_type"), (*ta)(void) = S("adw_swipe_tracker_get_type"); static const char *n[] = { "prepare", "begin-swipe", "update-swipe", "end-swipe" }; int i;
		done = 1; tn = S("g_type_name_from_instance"); vobj = S("g_value_get_object"); venum = S("g_value_get_enum"); vbox = S("g_value_get_boxed"); point = S("gtk_gesture_get_point"); wid = S("gtk_event_controller_get_widget"); phase = S("gtk_event_controller_get_propagation_phase"); parent = S("gtk_widget_get_parent"); sw = S("adw_swipe_tracker_get_swipeable");
		ref(tg()); ref(ta()); hook(look("sequence-state-changed", tg()), 0, st, 0, 0);
		{ static const char *e[] = { "begin", "update", "end", "cancel" }; for (i = 0; i < 4; i++) hook(look(e[i], tg()), 0, ev, (void *)e[i], 0); }
		for (i = 0; i < 4; i++) hook(look(n[i], ta()), 0, sig, (void *)n[i], 0);
	}
	real(w);
}
