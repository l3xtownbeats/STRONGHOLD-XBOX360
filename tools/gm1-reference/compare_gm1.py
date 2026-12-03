#!/usr/bin/env python3
import csv, hashlib, json, os, struct, sys
from pathlib import Path
from PIL import Image, ImageChops

if len(sys.argv) != 4:
    raise SystemExit('usage: compare_gm1.py input.gm1 oracle-dir c-tiles.rgba')
gm1 = Path(sys.argv[1]).read_bytes()
root = Path(sys.argv[2])
cdata = Path(sys.argv[3]).read_bytes()
sha = hashlib.sha256(gm1).hexdigest()
manifest = list(csv.DictReader((root / 'manifest.csv').open(newline='')))
if len(manifest) != 512 or len(cdata) != 512 * 30 * 16 * 4:
    raise SystemExit('input count/size mismatch')
rows = [2,6,10,14,18,22,26,30,30,26,22,18,14,10,6,2]
matched = 0
pixel_compared = 0
mismatches = []
for i, rec in enumerate(manifest):
    if int(rec['first_image']) != i or int(rec['part_count']) != 1:
        raise SystemExit(f'non-1:1 record/group mapping at {i}')
    w, h = int(rec['width']), int(rec['height'])
    offy = int(rec['tile_offset_y'])
    raw = (root / f'group_{i:04d}.argb1555').read_bytes()
    if len(raw) != w*h*2 or w < 30 or h < offy+16:
        raise SystemExit(f'oracle image layout invalid at {i}: {w}x{h} offset={offy}')
    oracle = [struct.unpack_from('<H', raw, (y*w+x)*2)[0] for y in range(h) for x in range(w)]
    cbase = i*30*16*4
    tile_ok = True
    local_diff = 0
    for y, roww in enumerate(rows):
        left = (30-roww)//2
        for x in range(roww):
            ox, oy = left+x, offy+y
            p = oracle[oy*w+ox]
            expected = bytes((((p>>10)&31)<<3, ((p>>5)&31)<<3, (p&31)<<3, 255 if p&0x8000 else 0))
            ci = cbase + (y*30 + ox)*4
            actual = cdata[ci:ci+4]
            pixel_compared += 1
            if actual != expected:
                tile_ok = False
                local_diff += 1
    if tile_ok:
        matched += 1
    else:
        mismatches.append({'record':i,'pixel_mismatches':local_diff,'oracle_width':w,'oracle_height':h,'tile_offset_y':offy})

report = {
 'status':'BASE_DIAMOND_PIXEL_COMPARISON_ONLY',
 'gm1_sha256':sha,
 'gm1_bytes':len(gm1),
 'oracle_reference_revision':'8402c8ddd232739052ef1de059a031a7b59fdc90',
 'oracle_records':len(manifest),
 'one_to_one_groups':len(manifest),
 'matched_records':matched,
 'records_total':512,
 'diamond_pixels_compared':pixel_compared,
 'expected_diamond_pixels':512*256,
 'mismatch_records':mismatches,
 'overlay_comparison':'NOT_IMPLEMENTED: C runtime decoder currently exports base diamond only',
 'g3_closed':False
}
Path('g3-reference-output/pixel-diff-report.json').write_text(json.dumps(report,indent=2)+'\n')
# Deterministic PNGs for up to ten mismatching tiles: oracle diamond vs C tile.
for item in mismatches[:10]:
    i=item['record']; rec=manifest[i]; w=int(rec['width']); offy=int(rec['tile_offset_y'])
    raw=(root/f'group_{i:04d}.argb1555').read_bytes(); im=Image.new('RGBA',(30,16)); pix=[]
    for y,roww in enumerate(rows):
        left=(30-roww)//2
        for x in range(30):
            if left <= x < left+roww:
                p=struct.unpack_from('<H',raw,((offy+y)*w+x)*2)[0]
                pix.append((((p>>10)&31)<<3,((p>>5)&31)<<3,(p&31)<<3,255 if p&0x8000 else 0))
            else: pix.append((0,0,0,0))
    im.putdata(pix); im.save(f'g3-reference-output/diff_{i:04d}_oracle.png')
print(json.dumps(report,indent=2))
if matched != 512: raise SystemExit(1)
