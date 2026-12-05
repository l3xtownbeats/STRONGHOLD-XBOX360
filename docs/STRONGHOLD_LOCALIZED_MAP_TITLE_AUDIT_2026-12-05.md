# Stronghold HD — exact localized MAP title matches

**Audit date:** 2026-12-05  
**Scope:** exact normalized equality between Russian `sh.tex` records and MAP filename stems.

## Pinned sources

| Source | Bytes / files | SHA-256 |
|---|---:|---|
| `Stronghold HD.rar` | 132,672,590 | `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82` |
| `sh.tex` | 201,000 | `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e` |
| `data/maps` | 179 MAP files | private source archive above |

## Result

- MAP files scanned: **179**
- Structurally parsed: **179/179**
- Structural failures: **0**
- Exact Russian title ↔ MAP filename matches: **17**
- MAP filenames without an exact title match: **162**
- Supported map sides across the full corpus: 160, 200, 300 and 400.

## Exact matches

| MAP file | `sh.tex` section / record | Map side | Bytes | SHA-256 |
|---|---:|---:|---:|---|
| `8 игроков в чистом поле..map` | 219 / 23 | 400 | 742,589 | `b916ff6d1156e792cc79c95f33cce5c32dc7779b62e238d073fd5da140fe2191` |
| `Благословение крестьян.map` | 229 / 4 | 300 | 632,637 | `9040a31ca6755c328cc7365b618bc2c8731678bd53bda956f420c7c6e64f7b5e` |
| `Гадючье гнездо.map` | 223 / 0 | 400 | 824,925 | `ce607cc59f28031266c6dd950c0f1d07be10e9e288913e9fb1cab99b0cc75291` |
| `Горная крепость.map` | 219 / 25 | 300 | 589,352 | `dd6c8648b04aa708936cd07178036b467b13fa1ed25a073f1617ad5e9e9747f0` |
| `Лес.map` | 229 / 3 | 300 | 627,431 | `1f6861f3e704e700a8ef0fe12c45197131f98c1e4adda48cd9097857a1fca7ba` |
| `Месть Крысы.map` | 222 / 1 | 300 | 617,076 | `fa12adacba242b094cea66c8f09332c5203150d933e27620f680a816b1ac2766` |
| `Остров Бабочек.map` | 219 / 29 | 300 | 549,564 | `fd428f5946044662085f09293e6412f3068000f645c5970167343a2c20fd89db` |
| `Островной замок.map` | 219 / 31 | 200 | 437,426 | `f0a3eb65fe3ed3cf0e2d85cab3f0b66adddbbd5a136421a2349177e98accae2f` |
| `Отсталый город.map` | 229 / 5 | 400 | 754,940 | `716aa0d880ab575236cfc4bf11e937ae5fd0a078689ebcaaae76bca8b6b049a9` |
| `Просьба короля.map` | 229 / 1 | 200 | 474,308 | `4cf1910414ebe6e6c7e4814effe318db8c91c119fd9dbcb9a435fa3effd594f7` |
| `Река разветвляется.map` | 219 / 32 | 300 | 572,549 | `548a83ad9dc061d723f981f39cb45b01d14b40f850947d04e0d11594e46c477c` |
| `Стена к стене.map` | 219 / 28 | 300 | 551,568 | `99d95c4add960fa6b5b65147cf1fbd60b8569a88ffe13e5843c81b4a3d6dbe54` |
| `Тактик.map` | 219 / 26 | 300 | 593,400 | `0f4c637b08e74fd6ccbec50e6a36144a2799e307946c133868b23d9297ee526d` |
| `Тиран.map` | 229 / 2 | 300 | 577,652 | `7dc854f0012c534e2a75205841de626668896646b93ea0afb31f0b147fd04848` |
| `Убей их! (8 игроков).map` | 219 / 22 | 400 | 765,207 | `8c3081114ad3b1ca474bdd6e5e36cc4824bcd041958a2ed6fdd5f70f2f861329` |
| `Царь горы.map` | 12 / 8 | 400 | 766,881 | `1afbb2a1d00fc6424b7aae9be874c2b3c0314610ee0bc64107bf4f23c053c9ee` |
| `Четыре замка.map` | 219 / 27 | 300 | 623,441 | `700e7160141414c74bd949a78722443bafaf66b8e4773083b4acac7d13ef9e52` |

## Interpretation limits

- A match proves only that a normalized non-empty Russian `sh.tex` record exactly equals the MAP filename stem.
- It does **not** prove that the MAP is a military campaign mission, economic mission, tutorial, siege, multiplayer or standalone scenario.
- English and Russian duplicate filenames may refer to byte-identical payloads; this audit does not pair translations by content hash.
- No map semantics, objectives, starting stockpiles, triggers, units, victory conditions or campaign order are inferred.

## Engineering consequence

These exact title bindings can safely populate a localized MAP browser or scenario catalogue once the relevant mode's eligibility rules are independently established. Campaign launch routing remains blocked on a proven mission-to-MAP join; numeric `missionN.map` files remain unassigned by this audit.
