# Stronghold HD — Bink/Miles IAT cross-reference audit

**Audit date:** 2026-12-05  
**Executable:** `Stronghold.exe`, SHA-256 `90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0`  
**ImageBase:** `0x00400000`  
**Disassembler:** GNU `objdump -d -Mintel`

## Aggregate references

The IAT slots were matched using their **guest virtual addresses** (`ImageBase + IAT RVA`). GNU objdump's import-table `vma` field here is the IAT RVA; treating it as an absolute VA would be wrong.

| Module | Symbols | IAT references | Direct calls | Jumps | Loads / other | No static xrefs |
|---|---:|---:|---:|---:|---:|---:|
| `binkw32.dll` | 11 | 18 | 14 | 0 | 4 | 0 |
| `Mss32.dll` | 34 | 57 | 42 | 3 | 12 | 0 |
| **Total** | **45** | **75** | **56** | **3** | **16** | **0** |

Every Bink/Miles imported symbol has at least one static IAT reference in the executable.

## Bink — call-site inventory

| Import | IAT RVA | Guest VA | Static references |
|---|---:|---:|---|
| `_BinkOpenMiles@4` | `0x00152244` | `0x00552244` | `0x0040830c` load |
| `_BinkSetSoundSystem@8` | `0x00152248` | `0x00552248` | `0x00408314` call |
| `_BinkClose@4` | `0x0015224c` | `0x0055224c` | `0x00408331` call |
| `_BinkOpen@8` | `0x00152250` | `0x00552250` | `0x00408411`, `0x0040842d` calls |
| `_BinkSetVolume@12` | `0x00152254` | `0x00552254` | `0x004083f1` load |
| `_BinkDoFrame@4` | `0x00152258` | `0x00552258` | `0x00408525`, `0x00408708` calls |
| `_BinkPause@8` | `0x0015225c` | `0x0055225c` | `0x004906ca`, `0x004906fa` loads |
| `_BinkDDSurfaceType@4` | `0x00152260` | `0x00552260` | `0x0045d4da`, `0x0045d595` calls |
| `_BinkCopyToBuffer@28` | `0x00152264` | `0x00552264` | `0x004085ec`, `0x00408677` calls |
| `_BinkNextFrame@4` | `0x00152268` | `0x00552268` | `0x00408556`, `0x00408732` calls |
| `_BinkWait@4` | `0x0015226c` | `0x0055226c` | `0x00408517`, `0x004086fa` calls |

## Miles — call-site inventory

| Import | IAT RVA | Guest VA | Static references |
|---|---:|---:|---|
| `_AIL_close_stream@4` | `0x00152280` | `0x00552280` | `0x0046654c` call |
| `_AIL_set_redist_directory@4` | `0x00152284` | `0x00552284` | `0x00468f7e` call |
| `_AIL_startup@0` | `0x00152288` | `0x00552288` | `0x00468f89` call |
| `_AIL_waveOutOpen@16` | `0x0015228c` | `0x0055228c` | `0x00468fd8` call |
| `_AIL_allocate_sample_handle@4` | `0x00152290` | `0x00552290` | `0x00469000` load |
| `_AIL_minimum_sample_buffer_size@12` | `0x00152294` | `0x00552294` | `0x0046907c` call |
| `_AIL_mem_alloc_lock@4` | `0x00152298` | `0x00552298` | `0x0046909f` load |
| `_AIL_init_sample@4` | `0x0015229c` | `0x0055229c` | `0x00467aeb` call |
| `_AIL_set_sample_type@12` | `0x001522a0` | `0x005522a0` | `0x00467b10`, `0x00467b21` calls |
| `_AIL_stream_status@4` | `0x001522a4` | `0x005522a4` | `0x0046653c`, `0x00466598` calls; `0x00466685` load |
| `_AIL_set_sample_playback_rate@8` | `0x001522a8` | `0x005522a8` | `0x00467b45` call |
| `_AIL_open_stream@12` | `0x001522ac` | `0x005522ac` | `0x00467be0` call |
| `_AIL_set_stream_loop_count@8` | `0x001522b0` | `0x005522b0` | `0x00467c8b` call |
| `_AIL_start_stream@4` | `0x001522b4` | `0x005522b4` | `0x00467c96` call |
| `_AIL_sample_buffer_ready@4` | `0x001522b8` | `0x005522b8` | `0x0046737f` call |
| `_AIL_load_sample_buffer@16` | `0x001522bc` | `0x005522bc` | `0x004674a5` call |
| `_AIL_release_sample_handle@4` | `0x001522c0` | `0x005522c0` | `0x004672d8`, `0x00467330` calls |
| `_AIL_mem_free_lock@4` | `0x001522c4` | `0x005522c4` | `0x004672e6` load |
| `_AIL_close_digital_driver@4` | `0x001522c8` | `0x005522c8` | `0x0046733a` call |
| `_AIL_shutdown@0` | `0x001522cc` | `0x005522cc` | `0x00467340` call; `0x00532ac8` jump |
| `_AIL_resume_sample@4` | `0x001522d0` | `0x005522d0` | `0x00466bbd`, `0x00466c0f` calls |
| `_AIL_pause_stream@8` | `0x001522d4` | `0x005522d4` | `0x00466ad8`, `0x00466b99` loads |
| `_AIL_stop_sample@4` | `0x001522d8` | `0x005522d8` | `0x00466b03`, `0x00466b5c` calls |
| `_AIL_set_named_sample_file@20` | `0x001522dc` | `0x005522dc` | `0x0046692d` call |
| `_AIL_start_sample@4` | `0x001522e0` | `0x005522e0` | `0x00466947` jump |
| `_AIL_set_sample_pan@8` | `0x001522e4` | `0x005522e4` | `0x00466862`, `0x00467b54` calls |
| `_AIL_set_sample_loop_count@8` | `0x001522e8` | `0x005522e8` | `0x00466879` call |
| `_AIL_file_read@8` | `0x001522ec` | `0x005522ec` | `0x00466738` call |
| `_AIL_file_size@4` | `0x001522f0` | `0x005522f0` | `0x0046674c` call |
| `_AIL_set_sample_volume@8` | `0x001522f4` | `0x005522f4` | `0x0046662d`, `0x00466848`, `0x00467b7a`, `0x00467c33` calls; `0x0046668c`, `0x0046697a` loads; `0x004669fa` jump |
| `_AIL_set_stream_volume@8` | `0x001522f8` | `0x005522f8` | `0x00466656`, `0x00466a1e`, `0x00467c71` calls |
| `_AIL_sample_status@4` | `0x001522fc` | `0x005522fc` | `0x0046657c`, `0x004668b7`, `0x00467fad` calls |
| `_AIL_end_sample@4` | `0x00152300` | `0x00552300` | `0x004664d7` call; `0x00466a5e`, `0x004672bf`, `0x004674df`, `0x0046757e` loads |
| `_AIL_set_sample_adpcm_block_size@8` | `0x00152304` | `0x00552304` | `0x00467b33` call |

## Interpretation limits

- An indirect `call [IAT]` or `jmp [IAT]` is a direct code reference to the imported function slot.
- A `mov reg, [IAT]` loads a function pointer. It may be invoked later through the register; this xref pass does not prove that the loaded value is called or enumerate every call path.
- These are static reference counts, not dynamic runtime call frequencies.
- This analysis does not infer C parameter types, structure layouts, callback ownership, buffer lifetimes, or sound/video timing semantics. The decorated stdcall suffix is preserved as observed, not treated as a full prototype.
- No Bink/Miles function is claimed to be implemented or executable on Xenon by this report.
