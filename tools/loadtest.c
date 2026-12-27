/* loadtest SECONDS: keep every core busy with whole numbers, fractions and memory; every round must give the same result as round 1 of core 0 at low speed */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define N (3u<<20)
static double end;static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static uint64_t round1(uint64_t*b){uint64_t h=0x9e3779b97f4a7c15ull,x=1;unsigned n=N/8;for(unsigned i=0;i<n;i++){x^=x<<13;x^=x>>7;x^=x<<17;b[i]=x;}
for(int p=0;p<3;p++){for(unsigned i=0;i<n;i+=1){h=(h^b[(i*4099u)%n])*0x100000001b3ull;h=(h<<23)|(h>>41);}memmove(b,b+1,N-8);b[n-1]=h;}
double d[8]={1.1,1.2,1.3,1.4,1.5,1.6,1.7,1.8};for(int i=0;i<400000;i++)for(int k=0;k<8;k++)d[k]=d[k]*1.0000001+0.5/d[(k+3)&7];
for(int k=0;k<8;k++){uint64_t u;memcpy(&u,&d[k],8);h^=u*(k*2+1);h*=0x100000001b3ull;}return h;}
struct r{int c;long n,bad;uint64_t h;pthread_t t;};static uint64_t want;
static void*run(void*a){struct r*r=a;cpu_set_t s;CPU_ZERO(&s);CPU_SET(r->c,&s);if(sched_setaffinity(0,sizeof s,&s)){r->n=-1;return 0;}uint64_t*b=aligned_alloc(64,N);while(now()<end){uint64_t h=round1(b);r->n++;if(h!=want)r->bad++;}free(b);return 0;}
static long rd(const char*p){FILE*f=fopen(p,"r");long v=-1;if(f){if(fscanf(f,"%ld",&v)!=1)v=-1;fclose(f);}return v;}
static long hot(void){long m=0;char p[80];for(int i=0;i<30;i++){snprintf(p,80,"/sys/class/thermal/thermal_zone%d/temp",i);long v=rd(p);if(v>m&&v<150000)m=v;}return m/1000;}
int main(int c,char**v){int sec=c>1?atoi(v[1]):10,k=sysconf(_SC_NPROCESSORS_ONLN);struct r r[8]={{0}};uint64_t*b=aligned_alloc(64,N);
if(c>2)want=strtoull(v[2],0,16);else want=round1(b);printf("expected %016llx, %d cores, %ld degrees\n",(unsigned long long)want,k,hot());fflush(stdout);end=now()+sec;for(int i=0;i<k;i++){r[i].c=i;pthread_create(&r[i].t,0,run,&r[i]);}
double t0=now();while(now()<end-.2){sleep(sec>12?5:2);printf("%3.0f s: %ld/%ld MHz, %ld degrees\n",now()-t0,rd("/sys/devices/system/cpu/cpufreq/policy0/scaling_cur_freq")/1000,rd("/sys/devices/system/cpu/cpufreq/policy2/scaling_cur_freq")/1000,hot());fflush(stdout);}
long bad=0;for(int i=0;i<k;i++){pthread_join(r[i].t,0);printf("core %d: %ld rounds, %ld wrong\n",i,r[i].n,r[i].bad);bad+=r[i].bad;}puts(bad?"WRONG RESULTS":"all results right");return bad!=0;}
