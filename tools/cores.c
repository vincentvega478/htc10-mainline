/* Real clock speed (one dependent add per cycle) and memory speed of every core. Changes nothing. */
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(void)
{
	size_t n = 32 << 20; char *a = malloc(n), *b = malloc(n);
	memset(a, 1, n); memset(b, 2, n);
	for (int c = 0; c < 4; c++) {
		cpu_set_t s; CPU_ZERO(&s); CPU_SET(c, &s);
		if (sched_setaffinity(0, sizeof(s), &s)) { printf("cpu%d: not available\n", c); continue; }
		unsigned long x = 0, i = 20000000; double t = now();
		asm volatile("1: add %0,%0,#1\n add %0,%0,#1\n add %0,%0,#1\n add %0,%0,#1\n add %0,%0,#1\n add %0,%0,#1\n add %0,%0,#1\n add %0,%0,#1\n subs %1,%1,#1\n b.ne 1b" : "+r"(x), "+r"(i) :: "cc");
		double e = now() - t; t = now();
		for (int k = 0; k < 4; k++) { memcpy(a, b, n); asm volatile("" ::: "memory"); }
		double m = now() - t; size_t *p = (size_t *)b, z = 0, q = n / 64; /* random reads: memory delay */
		for (size_t k = 0; k < q; k++) *(size_t *)(b + k * 64) = ((k * 40503 + 12345) % q) * 64;
		t = now(); for (int k = 0; k < 300000; k++) z = *(size_t *)(b + z);
		double l = now() - t; asm volatile("" :: "r"(z), "r"(p));
		printf("cpu%d: about %.0f MHz, copying %.0f MB/s, memory delay %.0f ns\n", c, x / e / 1e6, 4.0 * n / m / 1e6, l / 300000 * 1e9);
	}
	return 0;
}
