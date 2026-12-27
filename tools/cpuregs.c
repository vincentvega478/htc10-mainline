/* cpuregs: read (never write) the processor's clock and supply settings. Fixed list, one at a time. */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
static const struct{unsigned long a;const char*n;}r[]={
{0x9a10014,"supply status"},{0x9a1001c,"supply request"},{0x9a10020,"supply auto control"},{0x9a10024,"supply auto limits"},{0x9a1004c,"supply data 3"},
{0x99e0098,"memory supply mode"},{0x99e00a8,"memory supply status"},{0x99e00c0,"memory timing"},{0x99e00e0,"core gates"},
{0x99a2008,"slow pair LDO voltage"},{0x99a2018,"slow pair LDO/direct"},{0x99d2008,"fast pair LDO voltage"},{0x99d2018,"fast pair LDO/direct"},
{0x6400000,"slow PLL mode"},{0x6400004,"slow PLL L"},{0x6400008,"slow PLL alpha"},{0x6400010,"slow PLL user"},{0x6400018,"slow PLL config"},{0x640001c,"slow PLL config hi"},{0x6400040,"slow mux"},{0x6400044,"slow clock control"},{0x6400100,"slow alt mode"},{0x6400104,"slow alt L"},
{0x6480000,"fast PLL mode"},{0x6480004,"fast PLL L"},{0x6480008,"fast PLL alpha"},{0x6480010,"fast PLL user"},{0x6480018,"fast PLL config"},{0x648001c,"fast PLL config hi"},{0x6480040,"fast mux"},{0x6480044,"fast clock control"},{0x6480100,"fast alt mode"},{0x6480104,"fast alt L"},
{0x9a11000,"cache PLL mode/mux"},{0x9a11018,"cache mux"},{0x9a20000,"cache PLL mode"},{0x9a20008,"cache PLL L"},{0x9a20018,"cache PLL user"}};
int main(void){int f=open("/dev/mem",O_RDONLY|O_SYNC);if(f<0){perror("mem");return 1;}
for(unsigned i=0;i<sizeof r/sizeof*r;i++){volatile uint32_t*m=mmap(0,4096,PROT_READ,MAP_SHARED,f,r[i].a&~4095UL);printf("%07lx %-24s ",r[i].a,r[i].n);fflush(stdout);
if(m==MAP_FAILED){puts("no map");continue;}usleep(60000);printf("%08x\n",m[(r[i].a&4095)/4]);fflush(stdout);munmap((void*)m,4096);}return 0;}
