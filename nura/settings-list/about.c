/* about.c: part of settings-list.so. Fills in what the About page of Settings cannot find out on this phone:
 * - Processor: /proc/cpuinfo has no "model name" on ARM; the name comes from the device tree.
 * - Disk Capacity: Settings asks udisks2, which is not installed on purpose (it would look into all partitions of the internal storage, modem and security areas too); the size comes from /sys.
 * - Graphics: Mesa calls the chip "FD530"; its name is Adreno 530.
 * Device name, model and kernel come from openrc-settingsd (/etc/machine-info, started in nura-inside). */
#define _GNU_SOURCE
#include <ctype.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SYM(n) dlsym(RTLD_DEFAULT, n)
#define REAL(ret, n, ...) static ret (*real)(__VA_ARGS__); if (!real) real = (ret (*)(__VA_ARGS__))dlsym(RTLD_NEXT, n)

static const char *processor(void)
{
	static const struct { const char *chip, *name; } known[] = { { "qcom,msm8996", "Qualcomm Snapdragon 820" } };
	char b[256]; size_t n, i, k; FILE *f = fopen("/proc/device-tree/compatible", "r");

	if (!f) return 0;
	n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
	for (i = 0; i < n; i += strlen(b + i) + 1) for (k = 0; k < sizeof known / sizeof *known; k++) if (!strcmp(b + i, known[k].chip)) return known[k].name;
	return 0;
}

/* The start of libgtop's glibtop_sysinfo (glibtop/sysinfo.h) */
struct entry { void *labels, *values, *descriptions; };
struct sysinfo_gtop { unsigned long long flags, ncpu; struct entry cpu[]; };

const void *glibtop_get_sysinfo(void)
{
	static int done;
	REAL(struct sysinfo_gtop *, "glibtop_get_sysinfo", void);
	void *(*get)(void *, const void *) = (void *(*)(void *, const void *))SYM("g_hash_table_lookup");
	int (*put)(void *, void *, void *) = (int (*)(void *, void *, void *))SYM("g_hash_table_insert");
	char *(*dup)(const char *) = (char *(*)(const char *))SYM("g_strdup");
	struct sysinfo_gtop *s = real ? real() : 0; const char *name; unsigned long long i;

	if (!s || done || !get || !put || !dup || !(name = processor())) return s;
	done = 1;
	for (i = 0; i < s->ncpu && i < 16; i++) if (s->cpu[i].values && !get(s->cpu[i].values, "model name")) put(s->cpu[i].values, dup("model name"), dup(name));
	return s;
}

static char *disk(void)	/* free with g_free */
{
	char *(*size)(unsigned long long) = (char *(*)(unsigned long long))SYM("g_format_size");
	unsigned long long n = 0; FILE *f = fopen("/sys/class/block/mmcblk0/size", "r");

	if (!f) return 0;
	if (fscanf(f, "%llu", &n) != 1) n = 0;
	fclose(f);
	return n && size ? size(n * 512) : 0;
}

static const char *graphics(const char *s, char *b, size_t n)	/* "FD530" -> "Adreno 530" */
{
	if (!s || strncmp(s, "FD", 2) || !isdigit((unsigned char)s[2])) return s;
	snprintf(b, n, "Adreno %s", s + 2);
	return b;
}

void adw_action_row_set_subtitle(void *row, const char *text)
{
	REAL(void, "adw_action_row_set_subtitle", void *, const char *);
	const char *(*id)(void *) = (const char *(*)(void *))SYM("gtk_buildable_get_buildable_id");
	void (*gfree)(void *) = (void (*)(void *))SYM("g_free");
	const char *n = id && row ? id(row) : 0; char b[96], *d;

	if (n && !strcmp(n, "disk_row") && gfree && (d = disk())) { real(row, d); gfree(d); return; }
	real(row, graphics(text, b, sizeof b));
}

/* The Copy button puts its text together anew: the same two entries there. */
void gdk_clipboard_set_text(void *clip, const char *text)
{
	REAL(void, "gdk_clipboard_set_text", void *, const char *);
	void (*gfree)(void *) = (void (*)(void *))SYM("g_free");
	char *o, *d; const char *p = text; size_t n = 0, m;

	if (!text || !strstr(text, "**Disk Capacity:**") || !gfree || !(o = malloc(m = 2 * strlen(text) + 256))) { real(clip, text); return; }
	d = disk();
	while (*p && n < m - 100) { /* line by line */
		const char *e = strchr(p, '\n'), *v = strstr(p, ":**"); size_t l = e ? (size_t)(e - p) + 1 : strlen(p); int g, k;

		if (v && v < p + l) {
			for (v += 3; *v == ' '; v++);
			g = strstr(p, "**Graphics") && strstr(p, "**Graphics") < v && !strncmp(v, "FD", 2) && isdigit((unsigned char)v[2]);
			k = d && strstr(p, "**Disk Capacity:**") && strstr(p, "**Disk Capacity:**") < v;
			if (g || k) {
				memcpy(o + n, p, v - p); n += v - p;
				if (g) { n += sprintf(o + n, "Adreno "); v += 2; memcpy(o + n, v, p + l - v); n += p + l - v; }
				else { const char *t = p + l; while (t > v && isspace((unsigned char)t[-1])) t--; n += snprintf(o + n, 64, "%s", d); memcpy(o + n, t, p + l - t); n += p + l - t; }
				p += l; continue;
			}
		}
		memcpy(o + n, p, l); n += l; p += l;
	}
	o[n] = 0; real(clip, o); free(o); if (d) gfree(d);
}
