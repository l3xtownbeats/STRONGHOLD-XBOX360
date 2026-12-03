#include "xenos_draw.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
static uint32_t calls, primitive, address, count;
static bool is32;
void xsdk_gpu_draw_indexed(uint32_t p,uint32_t a,uint32_t n,bool b){++calls;primitive=p;address=a;count=n;is32=b;}
int main(void){
 assert(!stronghold_xenos_draw_indexed(0,3,true));
 assert(!stronghold_xenos_draw_indexed(0x1000,4,true));
 assert(!stronghold_xenos_draw_indexed(0x1002,3,true));
 assert(!stronghold_xenos_draw_indexed(0x1001,3,false));
 assert(!stronghold_xenos_draw_indexed(0x1000,65538,true));
 assert(calls==0);
 assert(stronghold_xenos_draw_indexed(0x1000,65535,true));
 assert(calls==1 && primitive==4 && address==0x1000 && count==65535 && is32);
 assert(stronghold_xenos_draw_indexed(0x1002,6,false));
 assert(calls==2 && !is32);
 return 0;
}
