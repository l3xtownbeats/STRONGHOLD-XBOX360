# First-boot acceptance — FreeBoot / RGH / JTAG

This is a manual console checklist. A successful CI XEX2 build or import inspection is not a physical-console PASS.

## A. Prerequisites

- [ ] Console target and dashboard/kernel build recorded.
- [ ] FreeBoot/RGH/JTAG confirmed; unsigned homebrew XEX2 execution is enabled.
- [ ] Aurora and/or XeXMenu version recorded.
- [ ] DashLaunch configuration recorded, if used.
- [ ] Project Release asset SHA-256 manifest verified on the console-side source copy.
- [ ] Original game data copied by the owner from a legally obtained installation; no game data is part of the project release archive.

## B. Mandatory XEX checks

- [ ] Inspect the primary XEX2 file `StrongholdHD.xex`; record its hash and XEX2 metadata.
- [ ] Copy the JTAG folder to `Hdd1:\Games\StrongholdHD\` or the corresponding USB Games directory.
- [ ] Verify the game folder contains exactly one `.xex` file: `StrongholdHD.xex`.
- [ ] **Launch `Hdd1:\Games\StrongholdHD\StrongholdHD.xex` successfully.**
- [ ] Launch the same primary file from Aurora's manual path / file manager.
- [ ] Launch the same primary file from XeXMenu.
- [ ] If DashLaunch Default is used, configure it to the full path of `StrongholdHD.xex`; do not create or rename a second executable.
- [ ] Repeat launch from USB and record whether storage-path behavior matches HDD.
- [ ] Record first frame, resolution, controller response, exit-to-dashboard behavior, and any crash/log.

## C. GOD checks — only after M-GOD closes

- [ ] Confirm the release actually contains a GOD asset; absence means skip this section, not a failed/pretend install.
- [ ] Install the GOD package through the documented Aurora/NXE path.
- [ ] **Verify the GOD container mounts and appears/launches as an ordinary game tile.**
- [ ] Verify the XEX inside the mounted GOD container is byte-identical to the F-1 release XEX (hash match after extraction).
- [ ] Record TitleID, content metadata, package hash, mount path, dashboard tile details, launch and exit results.

## D. Stability and evidence

- [ ] Test cold boot and repeated launches.
- [ ] Test Back/Guide/return-to-dashboard behavior.
- [ ] Save XBDM/UART/log evidence and console photographs/screenshots.
- [ ] Run the specified soak duration and record start/end times, errors, memory and frame pacing.
- [ ] Attach raw evidence, console/kernel/dashboard details, and SHA-256 values to the gate evidence record.

A checked box requires an actual observation and retained evidence. CI-only results must not be used to mark physical-console items complete.
