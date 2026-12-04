#include "xenia_headless_present.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "xsdk/gpu.h"
enum { BYTES=4096u, WORDS=BYTES/4u };
static uint32_t memory[WORDS], allocations, frees, fail_alloc, zero_address;
volatile uint32_t *xsdk_gpu_alloc(uint32_t n){if(n>BYTES||allocations||fail_alloc)return NULL;++allocations;return memory;}
void xsdk_gpu_free(volatile uint32_t *p){assert(p==memory);++frees;}
uint32_t xsdk_gpu_address(volatile const uint32_t *p){assert(p==memory);return zero_address?0u:0x10000u;}
uint32_t xsdk_gpu_resolve_bytes(uint32_t w,uint32_t h){return w*h*4u;}
static void reset(void){allocations=frees=fail_alloc=zero_address=0u;}
static void test_persistent_target(void){
 reset(); StrongholdXeniaPresent p={0}; uint32_t a=0;
 assert(stronghold_xenia_present_open(&p,32,32)); assert(allocations==1&&frees==0);
 for(uint32_t i=0;i<1000;i++){assert(stronghold_xenia_present_begin(&p,&a,100));assert(a==0x10000u);assert(!stronghold_xenia_present_begin(&p,&a,100));assert(stronghold_xenia_present_end(&p));assert(!stronghold_xenia_present_end(&p));}
 assert(stronghold_xenia_present_close(&p));assert(!p.open&&!p.frame_open&&p.buffer==memory);assert(allocations==1&&frees==0);
}
static void test_rejects_bad_shapes_and_targets(void){
 reset();StrongholdXeniaPresent p={0};assert(!stronghold_xenia_present_open(&p,31,32));assert(!stronghold_xenia_present_open(&p,32,0));assert(!stronghold_xenia_present_open(&p,8192,32));assert(!allocations);
 fail_alloc=1;assert(!stronghold_xenia_present_open(&p,32,32));assert(!allocations&&!frees);
 fail_alloc=0;zero_address=1;assert(!stronghold_xenia_present_open(&p,32,32));assert(allocations==1&&frees==1&&!p.open&&!p.buffer);
}
int main(void){test_persistent_target();test_rejects_bad_shapes_and_targets();puts("PASS: Xenia offscreen presenter uses one ordered target without unsupported fence waits");return 0;}
