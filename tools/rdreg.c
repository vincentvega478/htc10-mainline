/* rdreg: read (never write) one fixed register: the graphics memory timing select. */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
int main(void){unsigned long a[]={0x7af004};int f=open("/dev/mem",O_RDONLY|O_SYNC);if(f<0){perror("mem");return 1;}
for(int i=0;i<1;i++){volatile uint32_t*m=mmap(0,4096,PROT_READ,MAP_SHARED,f,a[i]&~4095UL);if(m==MAP_FAILED){perror("map");return 1;}
uint32_t v=m[(a[i]&4095)/4];printf("%06lx: %08x\n",a[i],v);}return 0;}
