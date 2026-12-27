/* dips POLICY CORE FROM_KHZ KHZ...: set FROM, then each speed, 12 times; measure the real speed 20 times over ~40 ms. Needs the userspace governor. */
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static double one(void){double best=0;for(int k=0;k<3;k++){unsigned long i=6000,x=0;double a=now();__asm__ volatile("1:\n.rept 100\nadd %0,%0,#1\n.endr\nsubs %1,%1,#1\nb.ne 1b\n":"+r"(x),"+r"(i)::"cc");double m=0.6/(now()-a);if(m>best)best=m;}return best;}
int main(int c,char**v){char p[99];snprintf(p,99,"/sys/devices/system/cpu/cpufreq/policy%s/scaling_setspeed",v[1]);cpu_set_t s;CPU_ZERO(&s);CPU_SET(atoi(v[2]),&s);if(sched_setaffinity(0,sizeof s,&s))return 1;
for(int a=4;a<c;a++){double w=atof(v[a])/1000,sum=0,lo=1e9;int half=0,n=0,rounds=0;for(int r=0;r<12;r++){FILE*f=fopen(p,"w");fprintf(f,"%s",v[3]);fclose(f);usleep(3000);f=fopen(p,"w");fprintf(f,"%s",v[a]);if(fclose(f)){puts("not set");return 1;}int h=0;for(int i=0;i<20;i++){double m=one();sum+=m;n++;if(m<lo)lo=m;if(m<w*.9){half++;h=1;}usleep(500);}rounds+=h;}
printf("%6.0f MHz: real %6.0f on average, lowest %5.0f, slowed in %3d%% of looks, in %2d of 12 tries\n",w,sum/n,lo,half*100/n,rounds);fflush(stdout);}return 0;}
