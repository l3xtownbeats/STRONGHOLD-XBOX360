# Stronghold 2001 / HD — numeric mission MAP inventory

**Date:** 2026-12-05  
**Purpose:** source-backed file inventory and byte-identity comparison.  
**Important:** mission file numbers are not assigned to campaigns or modes by this report.

## Input archive identities

| Source | Bytes | SHA-256 |
|---|---:|---|
| Stronghold 2001.rar | 91,185,404 | 8ab2debb2a967be4c2f642c4554eae498e98d1a6d2ac4a5471dfb24a287a6e95 |
| Stronghold HD.rar | 132,672,590 | 6b645c260113a6bdee8f36f51fbf5a4d94b0a63203865b6ff6c89fc4669d0b82 |

## Result

- Original numeric mission maps: **29**
- HD numeric mission maps: **29**
- Matching numeric IDs: **29**
- Matching payload SHA-256 and byte sizes: **29 / 29**
- IDs absent in original: **none**
- IDs absent in HD: **none**

Section 1050 is validated as an uncompressed four-byte value and resolves to a supported map side (160, 200, 300 or 400). This catalogue performs MAP framing validation; it does not replace the separate full compressed-section size/CRC audit in STRONGHOLD_REAL_MAP_GEOMETRY_AUDIT_2026-12-05.md.

## Per-file catalogue

| File | Map side | Bytes | SHA-256 |
|---|---:|---:|---|
| mission0.map | 200 | 713,666 | ab7fe991204080f7c24dd6188fe8f59f08e7f208e458ef0c84902c65c62674d4 |
| mission1.map | 160 | 685,750 | a8bcd312d6ad8ae2f500a1bab1e0f23d3dd1ae81ebe6495112ac8e3c436d3738 |
| mission2.map | 160 | 416,285 | 79309e9ec0829d8c47a94302bc63ae13268b03817628ae9652428acb82bd78f9 |
| mission3.map | 160 | 416,339 | b55c8f3a9bb3e4ceef76b0a82983196764525d744ce8bb816c2cbcb8d468eb12 |
| mission4.map | 200 | 426,220 | 99c6d4c607947957b943ffb1955f1271ab22507a99c63bd2cba4a6a1b414f8e2 |
| mission5.map | 200 | 447,974 | 246d50da646017b520a97c068f553dbf908d67a72f4acb4cdb5968493c8c4c45 |
| mission6.map | 200 | 443,483 | 683afec80cabe13ff727f9c2f242c5e966107e16b539c8250eb4b15fc260fa5a |
| mission7.map | 300 | 627,818 | 5f35595d820a249c83e759c18481e2a1b991813cb66c187cb6787aecce198f5d |
| mission8.map | 200 | 453,729 | 7f9fe5eb6ef501450c90bd42e4076f9faba13632540fc048cb040f464a6c52d9 |
| mission9.map | 200 | 469,380 | e3f53981785ec25451c4e4c86da98cfdab59094f677a113766c0cd5f1f3ce9cb |
| mission10.map | 300 | 600,819 | e195954d9d62b3e550b0abacc3da70e60a7c1d94109c582e3098bc83563580b6 |
| mission11.map | 400 | 720,111 | a06a9315670a28da75b1cc1d30f3a8d29d4b2431fef10cf86836b8f9ca58d6b8 |
| mission12.map | 300 | 695,256 | 2783671d87ed498c191ccaa26f874a01012faaa60ab04469f6979869632d28a3 |
| mission13.map | 400 | 762,243 | 1e0df6ffdfaff54b683fb144c8b2bff85ec0526d8ad864ac5cb0bd4ac85bc81d |
| mission14.map | 400 | 928,434 | 11f1f562392fa217d553f4321d4a8211a54fe0ec0aa971728911c99c7a307a4c |
| mission15.map | 400 | 837,110 | 606964b8b37adb88bea1216174390ff3fe0a8d82b4419185b404b8cb6c627f33 |
| mission16.map | 400 | 746,420 | 563e8dd8df162080a7fee2c55ae087ead3401f032698ea1eb997b8c274421c44 |
| mission17.map | 400 | 811,665 | 209e27ddd99d807bcdcb03c5ba5ffdd4f96e72745ce138c6a8d530818e6ea5c3 |
| mission18.map | 400 | 995,491 | 8187a87330991c3365cae60efe4513f1841660f0c49a52fe7c182b23fb3ea6ae |
| mission19.map | 200 | 482,127 | 052d1d5645ad8c5828cfc1d4859eacf5f6b69f7358e6f643cee747d8c7735af1 |
| mission20.map | 300 | 624,395 | cd76a9ed8c82e88c188ad92f4af2d6c1dbc55f1c5d6c57f83bbc0a23fa314441 |
| mission21.map | 400 | 815,501 | cacd61509b456a203e699dae6dbf7095c38d4d5ccbd4e3913e67e398884a9a73 |
| mission22.map | 300 | 570,329 | c1265de39e539edd418a0ae594fa0083211ab1001fce78dd8043a5cef8da5e86 |
| mission30.map | 160 | 401,691 | 093a38ed43a6910bf0f38193189e9740a3e028387325a9324b2c6adb0c9beb34 |
| mission33.map | 160 | 411,059 | a3fb84ff50239e57bc77ed7947a2713795446a18f09cb50d35889ca024fe1bb9 |
| mission34.map | 200 | 472,631 | eb8eccfeb6f94c332bcdaf9f1ab097d9415571898e7c85091e18d094fa5654c0 |
| mission35.map | 200 | 452,111 | c25d0d1cc7abc34909227458b4aeaccb7428002ac0e37d299e0fd85bf417bade |
| mission36.map | 300 | 637,798 | f76ffa02f09ca487c7584914e3d63e0115cb1bed1bd9e0b279f53386fbb01e13 |
| mission37.map | 300 | 529,392 | c568b0bbb676bbd0175658d50899418c3874f1d4ffeacd1ed5ff1f5046a600a8 |

## Interpretation limits

- The names mission0.map, mission1.map, etc. are filenames only. This report does **not** assign them to military/economic campaigns, tutorial, siege, combat, or other modes.
- The localization table has 21 military mission mappings and 5 economic mission mappings, but this inventory does not supply a proven join from numeric MAP files to menu/campaign entries.
- No objective, wave schedule, starting stockpile, building unlock, unit roster, or victory/defeat rule is inferred from filename, file size or hash.
- No source archive or original file is modified, and no proprietary MAP payload is embedded in this report.
