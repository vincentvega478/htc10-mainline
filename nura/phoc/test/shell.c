/* shell: stand-in for Phosh in the turning test. Says "shell is up" and shows a background: four coloured quarters, 3 green pixels around the edge (at buffer scale 4). */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>
#include "layer.h"
#include "copy.h"
#include "private.h"
static struct wl_compositor *comp; static struct wl_shm *shm; static struct zwlr_layer_shell_v1 *ls; static struct phosh_private *pp; static struct wl_surface *sf;
static void draw(int w, int h)
{
	int W = w * 4, H = h * 4, n = W * H * 4, fd = memfd_create("b", 0); if (ftruncate(fd, n)) exit(1);
	uint32_t *p = mmap(0, n, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0), q[4] = {0xffc83c3c, 0xff3c3cc8, 0xffc8c83c, 0xffa03cc8};
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) p[y * W + x] = x < 12 || y < 12 || x >= W - 12 || y >= H - 12 ? 0xff00ff00 : q[(y >= H / 2) * 2 + (x >= W / 2)];
	struct wl_shm_pool *o = wl_shm_create_pool(shm, fd, n); struct wl_buffer *b = wl_shm_pool_create_buffer(o, 0, W, H, W * 4, WL_SHM_FORMAT_XRGB8888);
	wl_shm_pool_destroy(o); munmap(p, n); close(fd); wl_surface_set_buffer_scale(sf, 4); wl_surface_attach(sf, b, 0, 0); wl_surface_damage(sf, 0, 0, w, h); wl_surface_commit(sf);
}
static void conf(void *d, struct zwlr_layer_surface_v1 *s, uint32_t n, uint32_t w, uint32_t h) { zwlr_layer_surface_v1_ack_configure(s, n); draw(w, h); }
static void closed(void *d, struct zwlr_layer_surface_v1 *s) { exit(0); }
static const struct zwlr_layer_surface_v1_listener lsl = { conf, closed };
static void glob(void *d, struct wl_registry *r, uint32_t n, const char *i, uint32_t v)
{
	if (!strcmp(i, "wl_compositor")) comp = wl_registry_bind(r, n, &wl_compositor_interface, 4);
	else if (!strcmp(i, "wl_shm")) shm = wl_registry_bind(r, n, &wl_shm_interface, 1);
	else if (!strcmp(i, "zwlr_layer_shell_v1")) ls = wl_registry_bind(r, n, &zwlr_layer_shell_v1_interface, 1);
	else if (!d && !strcmp(i, "phosh_private")) pp = wl_registry_bind(r, n, &phosh_private_interface, v < (uint32_t)phosh_private_interface.version ? v : (uint32_t)phosh_private_interface.version);
}
static void gone(void *d, struct wl_registry *r, uint32_t n) {}
static const struct wl_registry_listener rl = { glob, gone };
int main(int c, char **v)
{
	struct wl_display *d = wl_display_connect(0); if (!d) return 1; wl_registry_add_listener(wl_display_get_registry(d), &rl, c > 1 ? v : 0); wl_display_roundtrip(d);
	if (!comp || !shm || !ls || (!pp && c < 2)) { fprintf(stderr, "missing: %d %d %d %d\n", !!comp, !!shm, !!ls, !!pp); return 1; }
	sf = wl_compositor_create_surface(comp); struct zwlr_layer_surface_v1 *s = zwlr_layer_shell_v1_get_layer_surface(ls, sf, 0, c > 1 ? ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY : ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND, c > 1 ? v[1] : "phosh background");
	zwlr_layer_surface_v1_set_anchor(s, 15); zwlr_layer_surface_v1_set_exclusive_zone(s, -1); zwlr_layer_surface_v1_add_listener(s, &lsl, 0); wl_surface_commit(sf); wl_display_roundtrip(d);
	if (pp) phosh_private_set_shell_state(pp, PHOSH_PRIVATE_SHELL_STATE_UP);
	while (wl_display_dispatch(d) >= 0); return 0;
}
