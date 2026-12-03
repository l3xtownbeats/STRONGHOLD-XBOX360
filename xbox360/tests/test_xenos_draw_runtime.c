#include "xenos_draw.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
static uint32_t calls;
static uint32_t primitives[4], addresses[4], counts[4];
static bool widths32[4];
void xsdk_gpu_draw_indexed(uint32_t p,uint32_t a,uint32_t n,bool b){
 assert(calls < 4);
 primitives[calls]=p; addresses[calls]=a; counts[calls]=n; widths32[calls]=b; ++calls;
}
int main(void){
 assert(!stronghold_xenos_draw_indexed(0,3,true));
 assert(!stronghold_xenos_draw_indexed(0x1000,4,true));
 assert(!stronghold_xenos_draw_indexed(0x1002,3,true));
 assert(!stronghold_xenos_draw_indexed(0x1001,3,false));
 assert(calls==0);
 /* 65,538 indices are split into two complete-triangle batches. */
 assert(stronghold_xenos_draw_indexed(0x1000,65538,true));
 assert(calls==2);
 assert(primitives[0]==4 && addresses[0]==0x1000 && counts[0]==65535 && widths32[0]);
 assert(primitives[1]==4 && addresses[1]==0x1000+65535u*4u && counts[1]==3 && widths32[1]);
 assert(stronghold_xenos_draw_indexed(0x2000,65535,true));
 assert(calls==3 && addresses[2]==0x2000 && counts[2]==65535 && widths32[2]);
 assert(stronghold_xenos_draw_indexed(0x3002,6,false));
 assert(calls==4 && addresses[3]==0x3002 && counts[3]==6 && !widths32[3]);
 return 0;
}
