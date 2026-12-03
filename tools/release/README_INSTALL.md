# Stronghold Xbox 360 — release installation guide

## 1. Release scope and requirements

This package is the native XEX2 delivery format (F-1) for Xbox 360 FreeBoot/RGH/JTAG. It is an unsigned homebrew XEX2; unsigned execution is expected on the stated modified-console target. A retail-signed package is not claimed.

Requirements:
- Xbox 360 with FreeBoot/RGH/JTAG.
- Aurora, XeXMenu, or DashLaunch for the corresponding launch path.
- A legally owned copy of Stronghold (2001) and its original installed game data.
- Enough HDD space for the XEX package and the user's own game data directory.

The project TitleID SSOT is \`0x53545250\`. The built XEX's execution-info TitleID is checked against that one source during CI.

## 2. Installation

### 2.1 FreeBoot / RGH / JTAG — XEX2 folder (available format)

1. Download the ZIP from this repository's GitHub Release page only. Do not use third-party mirrors.
2. Extract \`Stronghold360\` into \`Hdd1:\\Games\\Stronghold360\\\`.
3. From your own legal Stronghold installation, copy the contents of its \`App_Executables\` directory into \`Hdd1:\\Games\\Stronghold360\\data\\\`.
4. The resulting directory must contain:
   - \`default.xex\`
   - \`StrongholdXbox360.xex\`
   - \`data\\stronghold.mlb\`
   - \`data\\sh.tex\`
   - \`data\\gm\\\`, \`data\\gfx\\\`, \`data\\gfx8\\\`, \`data\\fx\\\`, \`data\\maps\\\`, \`data\\help\\\`, and, for the complete original file set, \`data\\binks\\\`.
5. In Aurora, add the folder as a manual scan path or use the file manager to launch \`default.xex\`. In XeXMenu, browse to the same folder and launch \`default.xex\`. For DashLaunch Default, select \`Hdd1:\\Games\\Stronghold360\\default.xex\`.
6. The release includes both XEX names; CI requires \`cmp StrongholdXbox360.xex default.xex = 0\`.

### 2.2 GOD package — not available until M-GOD closes

No GOD package is included in this release. M-GOD remains OPEN because the repository does not yet contain a verified real GOD reference package for structural/metadata comparison and no successful console mount test has been recorded. Do not rename the XEX ZIP or treat it as a GOD container.

After M-GOD closes, a separate verified GOD package will be attached to a GitHub Release and this section will be replaced with exact NXE/Aurora installation steps. Until then use section 2.1 only.

## 3. What works / what does not

The current native build is an incremental port scaffold. CI has verified host parser tests, one-record smoke, one-MAP format checks, XEX2 packaging, and the G3 reference comparison for the covered single-part GM1 tile objects.

The current renderer/build is not a finished playable Stronghold game. Do not expect complete campaign flow, full terrain rendering from verified MAP semantics, complete building/unit simulation, menus, save/load, music, sound or Bink video playback. MAP section semantics for terrain remain open. No physical FreeBoot console launch or long-duration console soak is claimed by this document; consult the release CHANGELOG and project status for exact evidence.

## 4. Legal asset handling

The release archive contains project XEX binaries and documentation only. It does **not** contain the original game's \`data\\\` directory or any original \`gm\\\`, \`gfx\\\`, \`gfx8\\\`, \`fx\\\`, \`maps\\\`, \`help\\\`, \`binks\\\`, \`stronghold.mlb\`, or \`sh.tex\` assets. Do not redistribute extracted/ripped game assets through this project. Copy these files only from your own legally obtained installation.

No Aurora plugin is included; the project does not own or distribute an Aurora plugin. Use Aurora's normal scan/manual-path functionality.

## 5. Integrity

- Verify the SHA-256 manifest attached to the same GitHub Release.
- The release description lists the SHA-256 hash of every downloadable Release asset.
- \`default.xex\` must be byte-identical to \`StrongholdXbox360.xex\`.
- The archive's internal \`CHANGELOG.md\` lists hashes of the payload binaries and README. Because an archive cannot contain its own final hash without a self-referential archive rebuild, the GitHub Release description is the external hash anchor for the ZIP and every separately attached asset.

## 6. Single download source

Official downloads are published only on the GitHub Releases page for this repository. A CI artifact, commit attachment, mirror, or third-party file host is not an official release download.
