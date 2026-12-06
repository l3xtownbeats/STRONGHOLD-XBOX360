#include "stronghold_hd_startup_registry.h"
#include <assert.h>
#include <stdio.h>
static void occupied(StrongholdX86CpuState *cpu) { (void)cpu; }
int main(void) {
    StrongholdRecompDispatch d; StrongholdRecompEntry e[4];
    assert(stronghold_recomp_dispatch_init(&d, e, 4));
    assert(stronghold_hd_register_startup_slice(&d));
    assert(d.count == 4);
    const uint32_t va[] = { STRONGHOLD_HD_PE_ENTRY_POINT_VA,
        STRONGHOLD_HD_SECURITY_COOKIE_VA, STRONGHOLD_HD_CRT_STARTUP_VA,
        STRONGHOLD_HD_WINMAIN_VA };
    for (size_t i=0;i<4;i++) {
        bool found=false;
        for (size_t j=0;j<d.count;j++)
            if (d.entries[j].guest_va==va[i] && d.entries[j].function) found=true;
        assert(found);
    }
    assert(!stronghold_hd_register_startup_slice(&d) && d.count==4);
    StrongholdRecompDispatch p; StrongholdRecompEntry pe[4];
    assert(stronghold_recomp_dispatch_init(&p, pe, 4));
    assert(stronghold_recomp_bind(&p, STRONGHOLD_HD_CRT_STARTUP_VA, occupied)
           == STRONGHOLD_RECOMP_DISPATCH_OK);
    assert(!stronghold_hd_register_startup_slice(&p) && p.count==1);
    assert(p.entries[0].guest_va==STRONGHOLD_HD_CRT_STARTUP_VA);
    assert(p.entries[0].function==occupied);
    puts("stronghold_hd_startup_registry: PASS"); return 0;
}
