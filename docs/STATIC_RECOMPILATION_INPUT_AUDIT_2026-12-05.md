# Stronghold HD static-recompilation input audit

**Audit date:** 2026-12-05  
**Repository target:** `l3xtownbeats/STRONGHOLD-XBOX360`, branch `integration/gamepad-native-v6`  
**Scope:** byte-level identity check of the Stronghold archives already present in the user's Library, plus comparison with the pinned public static-recompilation reference. No proprietary executable or DLL is committed.

## 1. Source archives located and verified

| Library source | Bytes | SHA-256 |
|---|---:|---|
| `Stronghold HD.rar` | 132,672,590 | `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` |
| `Stronghold 2001.rar` | 91,185,404 | `8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95` |

Both archive hashes match the existing source-audit records. RAR5 entries were read from the Library copies using libarchive; only the named executable/DLL inputs below were extracted to a temporary working directory for identity checking.

## 2. Extracted executable and DLL identities

| Source | File | Bytes | SHA-256 |
|---|---|---:|---|
| HD archive | `Stronghold.exe` | 2,787,616 | `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0` |
| Original 2001 archive | `Stronghold.exe` | 2,352,416 | `03ab4f6078420f0e659e3ba30b030fe5cdd000ec1469ff11f104e05711bd79bd` |
| HD archive | `Mss32.dll` | 348,160 | `2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd` |
| HD archive | `binkw32.dll` | 310,835 | `ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48` |
| HD archive | `shfolder.dll` | 22,800 | `fd3f175e7d31a16e116616ab29c1b672ae4ed08d397fac014d1279b969af3b68` |
| HD archive | `unicows.dll` | 258,352 | `f06f36fa03d5db4980c9d1120ada1d9e558515be73eff5b7cd34c48c0d9afd35` |

The extracted HD executable is a 32-bit Intel PE GUI image. Its PE timestamp is 2013-10-31 10:19:01 UTC, image base `0x00400000`, entry VA `0x005394d4`, and `.text` raw size `0x001507b6`. The original 2001 executable is also PE32/i386 but is a different binary (PE timestamp 2009-09-02 16:14:51 UTC).

## 3. Comparison with the pinned static-recompilation reference

Reference repository: [phys-winner/pc_decomp_strhld](https://github.com/phys-winner/pc_decomp_strhld)  
Pinned revision: `3fac0075033415ba624f0e4ca87207605295a170`  
Pinned `config/inputs.json` identifies:

| Reference input | Expected bytes | Expected SHA-256 |
|---|---:|---|
| `Stronghold.exe` | 4,755,456 | `8b581f48df4d14b65b596f3a34ca2ee37b388ed93e7b1e505cceb0b1dadbcede` |
| `Mss32.dll` | 348,160 | `2a515199cc7a2e1ccd8d756efdaab07cedd5c3052309ef1c7499c2560e2097bd` |
| `binkw32.dll` | 310,835 | `ee68dcf51e8e3b482f9fb5ef617f44a2d9e970d03f3ed21fe26d40cd63c57a48` |

**Result:** both DLLs match the pinned reference byte-for-byte. Neither executable in the two Library archives matches the reference Stronghold HD executable. The HD archive's executable is 1,967,840 bytes smaller and has a different SHA-256.

## 4. Engineering decision

- Reuse of the pinned Miles/Bink input binaries is identity-verified.
- Do **not** reuse the reference Stronghold function seeds, address hooks, or generated Stronghold C against the 2,787,616-byte Library executable. The reference lifter has an explicit SHA-256 gate, and the engine binary identity is different.
- Do **not** substitute the 2001 executable for the HD executable.
- Keep the existing PowerPC/XEX diagnostic runtime and the reference recompilation path separate.
- Next gate: either locate the exact 4,755,456-byte reference executable in the already available Library/GitHub materials, or create a separate, explicitly versioned profile for the 2,787,616-byte executable. A new profile requires a fresh PE analysis, function catalogue, call-graph closure, rejected-entry/trap report, and address-hook audit before the resulting C can be considered a candidate for Xenon compilation.

This audit establishes input identity only. It does not claim that the original game has been lifted, that an Xbox gameplay XEX has been built, or that campaigns/rendering/audio/save-load are working.
