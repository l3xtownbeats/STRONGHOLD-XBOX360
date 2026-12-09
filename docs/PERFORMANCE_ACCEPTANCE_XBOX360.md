# Xbox 360 performance and stability acceptance

**Product:** Stronghold (2001), native Xbox 360 Xenon/Xenos port  
**Target hardware:** physical Xbox 360 Freeboot/RGH/JTAG  
**Status:** mandatory targets. None are achieved until the corresponding evidence is recorded on physical hardware.

## 1. Acceptance targets

| Metric | Target | Required evidence |
|---|---|---|
| Internal render resolution | 1280×720 | Runtime configuration/log and framebuffer verification |
| Display output | Console/hardware scaler may output progressive 1920×1080 | Console display mode and timing log; do not label this native 1080p rendering |
| Frame rate | Target 60 FPS | Physical-console capture for every representative workload |
| Frame-time budget | 16.67 ms | Average, P50, P95, P99 and worst-case frame time by scenario |
| Frame pacing | No critical drops, hangs or freezes | Per-frame trace, freeze/watchdog count and retained console log |
| Large battles | No gameplay degradation | Maximum-population stress maps; orders, movement, combat and AI remain responsive |
| Memory | No leaks, overflows or uncontrolled fragmentation | Every allocator's current/high-water usage, fragmentation and allocation-failure tests |
| Loads/transitions | No hangs | Repeated cold launch, campaign/map transitions and streaming tests with timeout logs |
| Save/load | 100% recovery of valid test saves | Round-trip state comparison, interrupted-write tests, corrupt-save rejection and recovery |
| Compatibility | Physical Xbox 360 Freeboot/RGH | Console model, dashboard/kernel, launch method, storage path, binary SHA-256 and test log |

The 60 FPS / 16.67 ms values are targets, not claims about the existing build. If a worst-case original-game scenario cannot sustain them on hardware, record the bottleneck and measured result before selecting a controlled fallback. Do not hide worst-case stalls behind average FPS.

## 2. Hardware envelope

- **CPU:** Xenon PowerPC, 3 cores / 6 hardware threads. Preserve deterministic simulation; measure main-thread and worker-thread costs before parallelizing.
- **Vector unit:** VMX128 is an optimization option only after a correct scalar baseline and a measured hot path exist. Keep scalar reference tests.
- **GPU:** native Xenos rendering. Profile draw submission, state changes, overdraw, texture traffic and render-target switches.
- **Memory:** 512 MiB unified system memory is shared with system/runtime reservations; it is not 512 MiB of title-owned heap. Track CPU heaps, map/simulation state, unit/AI state, pathfinding, audio, GPU resources, command buffers, stacks, staging buffers and fragmentation.
- **eDRAM:** 10 MiB embedded DRAM is for appropriate render/depth/MSAA target usage in the Xenos pipeline. It is not general-purpose texture memory.

## 3. Required optimization work

| Subsystem | Requirement | Acceptance evidence |
|---|---|---|
| CPU scheduling | Partition suitable work across up to six hardware threads without races or nondeterministic gameplay | Per-thread busy time, queue wait, job duration and deterministic replay |
| VMX128 | Vectorize only measured hot loops (e.g. suitable transforms, batch math or image conversion) | Scalar/vector differential tests and measured improvement |
| Xenos renderer | Batch compatible draws, minimize state churn, cull off-screen work and avoid unnecessary target changes | GPU/frame profiling and visual regression captures |
| Memory pools | Use bounded pools/arenas for known lifetimes; measure fragmentation and allocation failures | Per-pool budget, high-water marks and repeated load/unload tests |
| eDRAM | Allocate render/depth/MSAA buffers according to Xenos constraints | Render-target format/dimension/resolve correctness and accounting |
| HD assets | Per-resource selection; appropriate compression, atlases and mipmaps | Hash-locked input/output manifest, visual checks and memory budget |
| Map streaming | Load required resources on demand with bounded caches and deterministic release | Cold/warm load timing, peak memory and repeated transitions |
| AI/pathfinding | Use verified Stronghold 1 passability semantics; bound path queues and update budgets | Dense-unit stress, path correctness, timing percentiles and replay |
| Audio | Native Xbox adaptation with bounded voice/mix buffers and asynchronous I/O | Voice saturation, transition, latency and long-play tests on hardware |
| File I/O | Buffered/async reads where beneficial; validate short reads, corrupt inputs and cancellation | I/O stall attribution, integrity checks and fault injection |
| Save/load | Versioned format, validation, atomic commit strategy and recovery path | 100% valid-save round trip plus power-loss/truncated-write tests |

## 4. Required physical-console matrix

Run relevant scenarios at 1280×720 internal resolution. Record the XEX SHA-256, source/asset-manifest SHA-256, console model, dashboard/kernel, storage/path, map, unit/population counts, game speed, elapsed test time and raw log path.

1. Idle/front-end baseline.
2. Small/medium/large settlement with continuous production and construction.
3. Maximum practical unit population with simultaneous movement and pathfinding.
4. Large battle with combat, siege, projectiles, effects and AI.
5. Dense construction, economy and worker dispatch.
6. Repeated map loads, campaign transitions and resource streaming.
7. Repeated save/load, interrupted writes and corrupt-save recovery.
8. Minimum 30-minute soak for each representative stress scenario, followed by at least 8 hours before final release acceptance.

Capture individual frame times and calculate average/P50/P95/P99/max. A one-second average alone is insufficient. For memory, report per-pool current/high-water bytes, allocation/free counts, fragmentation, largest free block and failed allocations. For CPU, report main-thread time and each worker's active/idle/wait time. For I/O, report bytes, latency and stalls.

## 5. Evidence language

- **PASS:** the defined test completed and retained evidence covers its full stated scope.
- **DIAGNOSTIC PASS:** host/parser/renderer/emulator test passed, but does not prove complete gameplay or hardware acceptance.
- **SKIPPED:** not run or unavailable.
- **BLOCKED:** a named dependency prevents the test.
- **NOT IMPLEMENTED:** required code/system does not exist or is not integrated.
- **PHYSICAL CONSOLE PASS:** use only after the action was actually performed on a physical Xbox 360 and logs/artifacts were retained.

A successful compile, XEX2 container, host test, Xenia run, texture budget or one-second FPS window cannot be promoted into a physical-console or complete-game PASS.
