/* peek ADDR [COUNT]  or  peek ADDR =VALUE : read or set display registers (only 0x900000-0x9fffff). */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
int main(int c,char**v){if(c<2)return 1;unsigned long a=strtoul(v[1],0,16);int w=c>2&&v[2][0]=='=';long n=c>2&&!w?atol(v[2]):1;
if(a<0x900000||a+4*n>0xa00000||a&3||n<1){puts("outside the display area");return 1;}
int f=open("/dev/mem",O_RDWR|O_SYNC);if(f<0){perror("mem");return 1;}
volatile uint32_t*m=mmap(0,0x100000,PROT_READ|PROT_WRITE,MAP_SHARED,f,0x900000);if(m==MAP_FAILED){perror("map");return 1;}
m+=(a-0x900000)/4;if(w)*m=strtoul(v[2]+1,0,16);for(long i=0;i<n;i++)printf("%06lx: %08x\n",a+4*i,m[i]);return 0;}
