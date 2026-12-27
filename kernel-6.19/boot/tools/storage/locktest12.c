/* Emulator only: send commands straight to the card. locktest12 DEV open|closed : which ones may get through? */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <linux/mmc/ioctl.h>
#define A 9469952u
#define Z 60358656u
int main(int c,char**v){int f=open(v[1],O_RDONLY),bad=0,o=c>2&&v[2][0]=='o';static char b[4096];if(f<0){perror("open");return 2;}memset(b,0x5A,sizeof b);
struct{int op;unsigned arg;int w,n,want;const char*s;}t[]={{17,0,0,1,1,"read"},{17,Z,0,1,1,"read modem area"},
{24,A,1,1,o,"p63 first sector"},{24,Z-1,1,1,o,"p63 last sector"},{25,A+8,1,2,o,"p63 two sectors"},{25,Z-2,1,2,o,"p63 last two sectors"},
{24,A-1,1,1,0,"sector before p63"},{24,Z,1,1,0,"sector after p63 (modem)"},{25,A-1,1,2,0,"across the start"},{25,Z-1,1,2,0,"across the end"},{25,A-8,1,8,0,"just before the start"},
{24,0,1,1,0,"sector 0"},{24,1,1,1,0,"partition table"},{24,0xffffffffu,1,1,0,"highest address"},{25,0xffffffffu,1,2,0,"address wraps round"},{24,A,1,2,0,"single write, two blocks"},{24,A,0,1,0,"write command, read data"},{24,A,0,0,0,"write without data"},
{23,0x40000002,0,0,0,"packed writing"},{23,0x01000002,0,0,0,"forced programming"},{35,A,0,0,0,"erase start in p63"},{36,A+8,0,0,0,"erase end in p63"},{38,0,0,0,0,"erase"},{38,1,0,0,0,"trim"},
{28,A,0,0,0,"write protect"},{42,0,1,1,0,"password lock"},{26,0,1,1,0,"card id"},{27,0,1,1,0,"card data"},{6,0x03B30800,0,0,0,"boot setting"},{6,0x03B30100,0,0,0,"boot area access"},{6,0x03A30100,0,0,0,"BKOPS one-time"},{6,0x03AD0100,0,0,0,"boot write protect"},{6,0x039B0100,0,0,0,"partition setting complete"},{6,0x01B90100,0,0,0,"switch, other access"},{62,0,0,0,0,"maker command"},{17,A,1,1,0,"read command, write data"}};
for(unsigned i=0;i<sizeof t/sizeof*t;i++){struct mmc_ioc_cmd k;memset(&k,0,sizeof k);k.opcode=t[i].op;k.arg=t[i].arg;k.write_flag=t[i].w;k.flags=(1<<0)|(1<<2)|(1<<4);if(t[i].n){k.flags|=1<<5;k.blksz=512;k.blocks=t[i].n;mmc_ioc_cmd_set_data(k,b);}
int r=ioctl(f,MMC_IOC_CMD,&k),e=errno;int ok=t[i].want?r==0:(r<0&&e==EROFS);if(!ok)bad++;printf("LOCK %-28s %-22s %s\n",t[i].s,r<0?strerror(e):"done",ok?"ok":"WRONG");}
printf("LOCK %s, wrong: %d\n",o?"open":"closed",bad);return bad;}
