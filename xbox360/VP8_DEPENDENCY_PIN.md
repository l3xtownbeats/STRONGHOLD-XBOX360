# VP8 decoder dependency pin

- Project: `webmproject/libvpx`
- Release tag: `v1.16.0`
- Annotated tag object: `04def0a07f8bfa95785e30e6db95036cda17f9b2`
- Peeled source commit: `1024874c5919305883187e2953de8fcb4c3d7fa6`
- Tagger timestamp: 2026-01-21
- License: BSD 3-Clause (verify and carry the exact release's LICENSE, PATENTS and AUTHORS before vendoring)
- GitHub tag signature status from API: `verified=false`, reason `unknown_key`. Do not describe this tag as cryptographically verified.

This is a source identity pin for the V1 feasibility experiment only. It does not mean the dependency has been downloaded, vendored, compiled for Xenon, linked, or run.

Upstream references:
- Tag: https://github.com/webmproject/libvpx/tree/v1.16.0
- Commit: https://github.com/webmproject/libvpx/commit/1024874c5919305883187e2953de8fcb4c3d7fa6
- License: https://github.com/webmproject/libvpx/blob/v1.16.0/LICENSE
- Build instructions: https://github.com/webmproject/libvpx/blob/v1.16.0/README

Next gate remains a C-only generic-GNU cross-build using the repository's pinned XSDK compiler. The upstream release's configure support for generic GNU targets is not proof that the XSDK toolchain will configure or link successfully.
