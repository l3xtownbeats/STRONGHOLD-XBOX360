# First-boot acceptance — FreeBoot / RGH / JTAG

This is a manual console checklist. A successful CI XEX2 build or import inspection is not a physical-console PASS.

## A. Prerequisites

- [ ] Console target and dashboard/kernel build recorded.
- [ ] FreeBoot/RGH/JTAG confirmed; unsigned homebrew XEX2 execution is enabled.
- [ ] Aurora and/or XeXMenu version recorded.
- [ ] DashLaunch configuration and default title target recorded, if used.
- [ ] Project Release asset SHA-256 manifest verified on the console-side source copy.
- [ ] Original game data copied by the owner from a legally obtained installation; no game data is part of the project release archive.

## B. Mandatory XEX checks

- [ ] Build and inspect \`hello-xenos.xex\` before the Stronghold game XEX; record whether it launches and exits cleanly.
- [ ] Copy the XEX2 folder to \`Hdd1:\\Games\\Stronghold360\\\`.
- [ ] Verify \`StrongholdXbox360.xex\` and \`default.xex\` are byte-identical (\`cmp=0\` on a host copy).
- [ ] **Launch from the FreeBoot path \`Hdd1:\\Games\\Stronghold360\\\` successfully.**
- [ ] Launch from Aurora's manual path / file manager.
- [ ] Launch from XeXMenu.
- [ ] Configure DashLaunch Default to \`Hdd1:\\Games\\Stronghold360\\default.xex\` and verify launch.
- [ ] Record first frame, resolution, controller response, exit-to-dashboard behavior, and any crash/log.

## C. GOD checks — only after M-GOD closes

- [ ] Confirm the release actually contains a GOD asset; absence means skip this section, not a failed/pretend install.
- [ ] Install the GOD package through the documented Aurora/NXE path.
- [ ] **Verify the GOD container mounts and appears/launches as an ordinary game tile.**
- [ ] Verify the XEX inside the mounted GOD container is byte-identical to the F-1 release XEX (\`cmp=0\` after extraction).
- [ ] Record TitleID, content metadata, package hash, mount path, dashboard tile details, launch and exit results.

## D. Stability and evidence

- [ ] Test cold boot and repeated launches.
- [ ] Test Back/Guide/return-to-dashboard behavior.
- [ ] Save XBDM/UART/log evidence and console photographs/screenshots.
- [ ] Run the specified soak duration and record start/end times, errors, memory and frame pacing.
- [ ] Attach raw evidence, console/kernel/dashboard details, and SHA-256 values to the gate evidence record.

A checked box requires an actual observation and retained evidence. CI-only results must not be used to mark physical-console items complete.
