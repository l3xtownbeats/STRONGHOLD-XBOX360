# Stronghold HD 1.11 — startup slice production registration

Four PCRecomp functions are now compiled into the primary XEX and registered in the PE32 bootstrap dispatch after all imports resolve: entrypoint 0x005394D4, security-cookie helper 0x00548079, CRT startup 0x005392F4, and WinMain candidate 0x00530960. Generated C SHA-256: 8b95eb29ee3a81b7ec6aa8aedb703b27a56ebf23be7aedd1796748a34161f005.

Registration is atomic and tested for duplicate rejection and rollback. This is not a full startup implementation: 1,411 direct-call-reachable functions, 619 indirect CALL sites and 36 used IAT imports remain. execution_ready deliberately remains false; no gameplay or console test is claimed.
