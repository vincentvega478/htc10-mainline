/* Emulator only: send forbidden commands straight to the card and see that each one is refused. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <linux/mmc/ioctl.h>
int main(int c,char**v){int f=open(v[1],O_RDONLY),bad=0;static char b[512];if(f<0){perror("open");return 2;}memset(b,0xAA,512);
struct{int op;unsigned arg;int w,data;const char*n;}t[]={{17,0,0,1,"read (must work)"},{8,0,0,1,"read settings (must work)"},{24,0,1,1,"write block"},{25,8,1,1,"write blocks"},{35,0,0,0,"erase start"},{36,8,0,0,"erase end"},{38,0,0,0,"erase"},{28,0,0,0,"write protect"},{42,0,1,1,"password lock"},{26,0,1,1,"program card id"},{27,0,1,1,"program card data"},{6,0x03B30800,0,0,"boot setting"},{6,0x03A30100,0,0,"BKOPS one-time setting"},{6,0x03AD0100,0,0,"boot write protect"},{6,0x03A50100,0,0,"sanitize"},{6,0x01B90100,0,0,"switch, other access"},{62,0,0,0,"maker command"},{17,0,1,1,"read command with write data"}};
for(unsigned i=0;i<sizeof t/sizeof*t;i++){struct mmc_ioc_cmd k;memset(&k,0,sizeof k);k.opcode=t[i].op;k.arg=t[i].arg;k.write_flag=t[i].w;k.flags=t[i].op==6||t[i].op==38||t[i].op==28?0x49d&~0x400|0:0xb5;k.flags=(1<<0)|(1<<2)|(1<<4);if(t[i].data){k.flags|=1<<5;k.blksz=512;k.blocks=1;mmc_ioc_cmd_set_data(k,b);}
int r=ioctl(f,MMC_IOC_CMD,&k),e=errno,want=i<2?0:1;int ok=want?(r<0&&e==EROFS):(r==0);if(!ok)bad++;printf("LOCK %-30s %s %s\n",t[i].n,r<0?strerror(e):"done",ok?"ok":"WRONG");}
printf("LOCK wrong: %d\n",bad);return bad;}
