# Stronghold HD — standalone mission title ↔ MAP binding audit

**Audit date:** 2026-12-05  
**Authoritative text source:** private HD `sh.tex`, 201,000 bytes, SHA-256 `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`  
**Authoritative map source:** `Stronghold HD.rar`, 132,672,590 bytes, SHA-256 `6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82`

## Result

- `sh.tex` section **219** is explicitly captioned **«Названия одиночных миссий»**.
- It contains **25** standalone-mission titles after the caption.
- The HD `data/maps` corpus contains **179** MAP files; all 179 passed structural framing and section-1050 map-size checks.
- **23/25** titles match Russian MAP filename stems exactly after normalization.
- **2/25** differ only by a terminal question mark in the text title versus the Russian filename.
- **25/25** titles have an ASCII English MAP counterpart.
- **25/25** English/Russian pairs are byte-identical: same byte length and SHA-256.

## Complete standalone-mission binding

| # | Russian title | Russian MAP | ASCII MAP path | Match | Side | Bytes | SHA-256 (both files) |
|---:|---|---|---|---|---:|---:|---|
| 1 | Убей их! (8 игроков) | `Убей их! (8 игроков).map` | `8 Player Mayhem.map` | exact | 400 | 765,207 | `8c3081114ad3b1ca474bdd6e5e36cc4824bcd041958a2ed6fdd5f70f2f861329` |
| 2 | 8 игроков в чистом поле. | `8 игроков в чистом поле..map` | `8 Player - no walls.map` | exact | 400 | 742,589 | `b916ff6d1156e792cc79c95f33cce5c32dc7779b62e238d073fd5da140fe2191` |
| 3 | Нужны союзники? | `Нужны союзники.map` | `Need an Ally.map` | punctuation_only | 300 | 544,414 | `18a20fd01b28b9eed260e76ed19c6112ae377494ac04ef5eb7468aedb69ae054` |
| 4 | Горная крепость | `Горная крепость.map` | `Mountain Fortress.map` | exact | 300 | 589,352 | `dd6c8648b04aa708936cd07178036b467b13fa1ed25a073f1617ad5e9e9747f0` |
| 5 | Тактик | `Тактик.map` | `The tactician.map` | exact | 300 | 593,400 | `0f4c637b08e74fd6ccbec50e6a36144a2799e307946c133868b23d9297ee526d` |
| 6 | Четыре замка | `Четыре замка.map` | `The four castles.map` | exact | 300 | 623,441 | `700e7160141414c74bd949a78722443bafaf66b8e4773083b4acac7d13ef9e52` |
| 7 | Стена к стене | `Стена к стене.map` | `Wall to Wall.map` | exact | 300 | 551,568 | `99d95c4add960fa6b5b65147cf1fbd60b8569a88ffe13e5843c81b4a3d6dbe54` |
| 8 | Остров Бабочек | `Остров Бабочек.map` | `Butterfly Island.map` | exact | 300 | 549,564 | `fd428f5946044662085f09293e6412f3068000f645c5970167343a2c20fd89db` |
| 9 | Царь горы | `Царь горы.map` | `King of the Hill.map` | exact | 400 | 766,881 | `1afbb2a1d00fc6424b7aae9be874c2b3c0314610ee0bc64107bf4f23c053c9ee` |
| 10 | Островной замок | `Островной замок.map` | `The Island Castle.map` | exact | 200 | 437,426 | `f0a3eb65fe3ed3cf0e2d85cab3f0b66adddbbd5a136421a2349177e98accae2f` |
| 11 | Река разветвляется | `Река разветвляется.map` | `Fork in the River.map` | exact | 300 | 572,549 | `548a83ad9dc061d723f981f39cb45b01d14b40f850947d04e0d11594e46c477c` |
| 12 | Луга | `Луга.map` | `Grasslands.map` | exact | 400 | 734,499 | `e6df6e6aef33a1a923894610afbda9e8841a16ee4cc126070b093e1b5584015b` |
| 13 | Папоротниковая гавань | `Папоротниковая гавань.map` | `Fernhaven.map` | exact | 400 | 721,320 | `c53116266e8d13cb534c5260014f92b2f7081fd6fcc7347713b14fec28bc0b84` |
| 14 | Долина водопада | `Долина водопада.map` | `Waterfall Valley.map` | exact | 300 | 608,965 | `85de16ce5ba7afdb773c737bdbea758de76da3715d586144e8754d40caa08bf3` |
| 15 | Месть Крысы | `Месть Крысы.map` | `The Rat's Revenge.map` | exact | 300 | 617,076 | `fa12adacba242b094cea66c8f09332c5203150d933e27620f680a816b1ac2766` |
| 16 | Гадючье гнездо | `Гадючье гнездо.map` | `The Vipers Nest.map` | exact | 400 | 824,925 | `ce607cc59f28031266c6dd950c0f1d07be10e9e288913e9fb1cab99b0cc75291` |
| 17 | Жирный кабан (хрю-хрю) | `Жирный кабан (хрю-хрю).map` | `The Fat Pig (oink, oink).map` | exact | 300 | 572,131 | `3d4589e2ab3c87f9c5758b13aed817b1603447dd0d6d73f1f740fba33a17d162` |
| 18 | Вам не страшен серый волк? | `Вам не страшен серый волк.map` | `Who's afraid of the big bad wolf.map` | punctuation_only | 300 | 524,171 | `d909486c02601f2f5a82f022ff9f2210c02088a52291ae47ec64b12d2dba1726` |
| 19 | Хилый, гадкий, толстый и скользкий | `Хилый, гадкий, толстый и скользкий.map` | `The weak, the bad, the fat and the slippery.map` | exact | 300 | 674,758 | `7d975bdf8b6cc839a684e593a3a69c429283ebd89997684f31f7961023955a24` |
| 20 | Защитники родины | `Защитники родины.map` | `Defending the homeland.map` | exact | 300 | 591,258 | `da22cdc804c40a4196fce326a3c19d3ebf8f20fa74fbce6ea69872ee5a8e5516` |
| 21 | Просьба короля | `Просьба короля.map` | `A request from the King.map` | exact | 200 | 474,308 | `4cf1910414ebe6e6c7e4814effe318db8c91c119fd9dbcb9a435fa3effd594f7` |
| 22 | Тиран | `Тиран.map` | `The Tyrant.map` | exact | 300 | 577,652 | `7dc854f0012c534e2a75205841de626668896646b93ea0afb31f0b147fd04848` |
| 23 | Лес | `Лес.map` | `The Forest.map` | exact | 300 | 627,431 | `1f6861f3e704e700a8ef0fe12c45197131f98c1e4adda48cd9097857a1fca7ba` |
| 24 | Благословение крестьян | `Благословение крестьян.map` | `Blessing the Peasants.map` | exact | 300 | 632,637 | `9040a31ca6755c328cc7365b618bc2c8731678bd53bda956f420c7c6e64f7b5e` |
| 25 | Отсталый город | `Отсталый город.map` | `The Emerging City.map` | exact | 400 | 754,940 | `716aa0d880ab575236cfc4bf11e937ae5fd0a078689ebcaaae76bca8b6b049a9` |

## Interpretation boundary

These are **standalone missions** because the source section caption explicitly says so. This table does not assign the 29 numeric `missionN.map` files to the 21-mission military campaign or five-mission economic campaign. It also does not decode objectives, triggers, stockpiles, unit rosters or victory/defeat conditions.

## Runtime consequence

The Xbox 360 runtime can use the verified ASCII English filenames while displaying Russian titles from section 219. The 25 corresponding MAP payloads are byte-identical, so this avoids relying on Unicode filesystem paths without changing map data. Campaign launch routing remains a separate unresolved task.
