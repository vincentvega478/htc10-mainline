/* mhz: real speed of each core, from a chain of additions that takes one clock each */
#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
int main(void){int n=sysconf(_SC_NPROCESSORS_ONLN);for(int c=0;c<n;c++){cpu_set_t s;CPU_ZERO(&s);CPU_SET(c,&s);if(sched_setaffinity(0,sizeof s,&s))continue;double best=0;for(int r=0;r<5;r++){struct timespec a,b;unsigned long i=1000000,x=0;clock_gettime(CLOCK_MONOTONIC,&a);
__asm__ volatile("1:\n.rept 100\nadd %0,%0,#1\n.endr\nsubs %1,%1,#1\nb.ne 1b\n":"+r"(x),"+r"(i)::"cc");clock_gettime(CLOCK_MONOTONIC,&b);double t=(b.tv_sec-a.tv_sec)+(b.tv_nsec-a.tv_nsec)/1e9,m=100e6/t/1e6;if(m>best)best=m;}printf("core %d: %.0f MHz\n",c,best);}return 0;}
