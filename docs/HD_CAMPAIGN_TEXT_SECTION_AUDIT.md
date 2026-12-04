# Stronghold HD — campaign text section audit

**Selected runtime source:** Stronghold HD `data/sh.tex`  
**Size:** 201,000 bytes  
**SHA-256:** `d1afe8003e7d9ff9436cb3105eda11c075bc0d3876250816a523c43b2e2ca34e`  
**Parser:** 249 bounded physical sections, CP1251-widened text decoded to Unicode/UTF-8.

## Military campaign mapping

The source-backed resolver in `game/campaign_text.c` maps the 21 military missions to narrative/dialogue, briefing, objectives and hint sections. Mission 1, 6, 12 and 16 do not have a separate narrative section in this mapping; their act-opening or briefing material remains in the other source sections.

| Mission | Narrative / dialogue | Briefing | Objectives | Hints |
|---:|---:|---:|---:|---:|
| 1 | — | 100 | 101 | 102 |
| 2 | 103 | 104 | 105 | 106 |
| 3 | 107 | 108 | 109 | 110 |
| 4 | 111 | 112 | 113 | 114 |
| 5 | 115 | 116 | 117 | 118 |
| 6 | — | 120 | 121 | 122 |
| 7 | 123 | 124 | 125 | 126 |
| 8 | 127 | 128 | 129 | 130 |
| 9 | 131 | 132 | 133 | 134 |
| 10 | 135 | 136 | 137 | 138 |
| 11 | 139 | 140 | 141 | 142 |
| 12 | — | 144 | 145 | 146 |
| 13 | 147 | 148 | 149 | 150 |
| 14 | 151 | 152 | 153 | 154 |
| 15 | 155 | 156 | 157 | 158 |
| 16 | — | 160 | 161 | 162 |
| 17 | 163 | 164 | 165 | 166 |
| 18 | 167 | 168 | 169 | 170 |
| 19 | 171 | 172 | 173 | 174 |
| 20 | 175 | 176 | 177 | 178 |
| 21 | 179 | 180 | 181 | 182 |

### Important objectives finding

All 21 mapped military objectives sections (101, 105, 109, …, 181) contain exactly one non-empty record: a parenthesized section caption such as `(Цели 1-й миссии)`. There is **no objective body text** in these sections. The runtime preview therefore intentionally returns “no content” for these caption-only sections; it does not show the heading as if it were a player objective.

This is not a translation omission in the HD Russian source. It is a source-data boundary: actual objective conditions/text must be derived from mission scripting, MAP/objective data or original game logic and then connected to the objective UI. Do not invent objective text from the section caption.

Briefing sections normally contain a caption followed by the actual briefing string. Hint sections normally contain a caption followed by one or more hints. Some mission briefs have special multi-record content and are read from the physical records in order.

## Economic campaign mapping

| Mission | Hint section | Russian hint records after heading |
|---:|---:|---:|
| 1 | 191 | 1 |
| 2 | 192 | 2 |
| 3 | 193 | 3 |
| 4 | 194 | 2 |
| 5 | 195 | 3 |

All five economic briefings share section 196. Physical record 0 is the common heading; records 1–5 are the mission-specific briefings for economic missions 1–5. The runtime preview starts at the requested mission number and requires the exact record to be found. It must never wrap to another mission's briefing when a record is missing.

## Runtime integration and tests

- `game/campaign_text.c/.h` resolves campaign/milestone keys to the verified section IDs.
- Full lookup uses physical record indices and does not truncate UTF-8.
- Preview lookup skips parenthesized captions, returns a UTF-8-safe prefix for long entries and reports truncation.
- Caption-only objective sections return unavailable.
- Economic mission N's shared brief resolves to record N in section 196.
- Host tests cover all 21 military × 4 text-kind mappings, all five economic brief/hint mappings, caption skipping, caption-only sections, UTF-8 preview bounds and economic mission 5 returning its own record (`Э5`) rather than mission 1's record.

The diagnostic XEX overlay currently previews military mission 1's brief and hints. This establishes a source lookup and rendered text path, not a complete campaign UI or objective simulation. Mission selection, mission-specific objective-condition decoding, objective state, victory/defeat transitions and physical-console testing remain separate gameplay tasks.
