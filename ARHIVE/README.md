# Original asset source policy

This public directory contains metadata only. The original multi-volume archive payloads were removed from the current public tree in commit `a75a691420cabbac342d36c0d4248874913b1d4a`.

Historical inventory (metadata only; not a claim that binaries remain available here):

| Set | Prior volumes |
|---|---:|
| Stronghold original installation | 28 |
| MAP + GM1 + TGX ED reference | 32 |
| BINK videos | 3 |
| **Total** | **63** |

Original MAP/GM1/TGX/BINK/AUD assets for production bake belong in a private, immutable, commit-pinned source with `SHA256SUMS.txt`. The public repository must not contain proprietary asset payloads.

The private source lock remains `awaiting_private_source` until repository, immutable commit and manifest SHA-256 are configured and verified.

Removing files from the current branch does not rewrite earlier Git commits; historical Git objects remain in repository history unless history is separately rewritten.
