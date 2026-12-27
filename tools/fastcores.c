/* fastcores [MASK]: allow every task only the cores in MASK (default 3 = cpu0 and cpu1, the ones that run at full speed). New programs inherit it. */
#define _GNU_SOURCE
#include <dirent.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
int main(int c, char **v)
{
	unsigned long m = c > 1 ? strtoul(v[1], 0, 0) : 3; cpu_set_t s; int ok = 0, no = 0; char p[300]; struct dirent *d, *t;
	DIR *P = opendir("/proc");

	CPU_ZERO(&s); for (int i = 0; i < 4; i++) if (m >> i & 1) CPU_SET(i, &s);
	while (P && (d = readdir(P))) {
		if (d->d_name[0] < '1' || d->d_name[0] > '9') continue;
		snprintf(p, sizeof(p), "/proc/%s/task", d->d_name); DIR *T = opendir(p);
		while (T && (t = readdir(T))) if (t->d_name[0] != '.') sched_setaffinity(atoi(t->d_name), sizeof(s), &s) ? no++ : ok++;
		if (T) closedir(T);
	}
	FILE *f = fopen("/sys/devices/virtual/workqueue/cpumask", "w"); if (f) { fprintf(f, "%lx\n", m); fclose(f); }
	printf("moved %d tasks, %d are tied to their core\n", ok, no); return 0;
}
