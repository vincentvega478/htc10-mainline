/* timeline SECONDS CORE...: keep the cores busy and print each core's real speed per 100 ms (one letter = share of the first core's best: 9=full, 5=half) plus summary */
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static double t0,secs;struct w{int c,n;double m[400];pthread_t t;};
static void*run(void*a){struct w*w=a;cpu_set_t s;CPU_ZERO(&s);CPU_SET(w->c,&s);sched_setaffinity(0,sizeof s,&s);double slot=t0+.1,best=0;while(now()<t0+secs&&w->n<400){unsigned long i=4000,x=0;double b=now();__asm__ volatile("1:\n.rept 100\nadd %0,%0,#1\n.endr\nsubs %1,%1,#1\nb.ne 1b\n":"+r"(x),"+r"(i)::"cc");double e=now(),m=.4/(e-b);if(m>best)best=m;if(e>slot){w->m[w->n++]=best;best=0;slot+=.1;}}return 0;}
int main(int c,char**v){static struct w w[4];secs=atof(v[1]);int k=c-2;t0=now();for(int i=0;i<k;i++){w[i].c=atoi(v[i+2]);pthread_create(&w[i].t,0,run,&w[i]);}for(int i=0;i<k;i++)pthread_join(w[i].t,0);
for(int i=0;i<k;i++){double mx=0,sum=0;for(int j=0;j<w[i].n;j++){sum+=w[i].m[j];if(w[i].m[j]>mx)mx=w[i].m[j];}printf("  core %d top %4.0f avg %4.0f ",w[i].c,mx,sum/w[i].n);for(int j=0;j<w[i].n;j++)putchar('0'+(int)(w[i].m[j]/mx*9.49));puts("");}return 0;}
