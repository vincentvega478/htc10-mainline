/* gpu-test: open the graphics chip (this powers it up the first time) and ask for its number, memory and top speed. */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/ioctl.h>
struct p{uint32_t pipe,param;uint64_t value;uint32_t len,pad;};
#define GET _IOWR('d',0x40,struct p)
int main(int c,char**v){int f=open(c>1?v[1]:"/dev/dri/renderD128",O_RDWR);if(f<0){perror("open");return 1;}
struct{int n;const char*s;}q[]={{1,"chip"},{2,"own memory"},{3,"chip id"},{4,"top speed"},{5,"time stamp"},{5,"time stamp again"}};int bad=0;
for(int i=0;i<6;i++){struct p a;memset(&a,0,sizeof a);a.pipe=0x10;a.param=q[i].n;if(i==5)usleep(100000);
if(ioctl(f,GET,&a)){printf("%s: error %s\n",q[i].s,strerror(errno));bad=1;}else printf("%s: %llu (0x%llx)\n",q[i].s,(unsigned long long)a.value,(unsigned long long)a.value);}
return bad;}
