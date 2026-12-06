#!/usr/bin/env python3
"""Research-only DE Sprite to HD GM1 silhouette/colour crosswalk probe."""
from __future__ import annotations
import argparse,csv,hashlib,json
from collections import Counter
from pathlib import Path
from typing import Any
import numpy as np
from PIL import Image

BANKS={"tile_land8":512,"tile_chevrons":512,"tile_goods":1032}
SCALES=(0.4375,0.453125,0.46875,0.484375,0.5)
THRESHOLDS=(0,64,128)
SHIFTS=range(-3,4)

def sha(p:Path)->str:
    h=hashlib.sha256()
    with p.open("rb") as f:
        for b in iter(lambda:f.read(1024*1024),b""):h.update(b)
    return h.hexdigest()

def rows(p:Path):
    with p.open(newline="",encoding="utf-8") as f:return list(csv.DictReader(f))

def load_rgba(p:Path,w:int,h:int):
    b=p.read_bytes()
    if len(b)!=w*h*4:raise ValueError(f"RGBA_SIZE_MISMATCH {p}: {len(b)} != {w*h*4}")
    return np.frombuffer(b,dtype=np.uint8).reshape(h,w,4).copy()

def place(mask,th,tw,dx,dy):
    out=np.zeros((th,tw),dtype=bool);h,w=mask.shape
    sx0,sy0=max(0,-dx),max(0,-dy);sx1,sy1=min(w,tw-dx),min(h,th-dy)
    if sx1>sx0 and sy1>sy0:out[dy+sy0:dy+sy1,dx+sx0:dx+sx1]=mask[sy0:sy1,sx0:sx1]
    return out

def compare_pair(de,hd):
    th,tw=hd.shape[:2];best={"iou":-1.0}
    for threshold in THRESHOLDS:
        mask=de[:,:,3]>threshold
        for scale in SCALES:
            nw=max(1,round(de.shape[1]*scale));nh=max(1,round(de.shape[0]*scale))
            rm=np.asarray(Image.fromarray((mask*255).astype(np.uint8)).resize((nw,nh),Image.Resampling.NEAREST))>0
            rgba=np.asarray(Image.fromarray(de,"RGBA").resize((nw,nh),Image.Resampling.NEAREST))
            bx,by=(tw-nw)//2,(th-nh)//2
            for dy in SHIFTS:
                for dx in SHIFTS:
                    x,y=bx+dx,by+dy;pm=place(rm,th,tw,x,y)
                    inter=int(np.logical_and(pm,hd[:,:,3]>0).sum())
                    union=int(np.logical_or(pm,hd[:,:,3]>0).sum())
                    iou=float(inter/union) if union else (1.0 if not pm.any() else 0.0)
                    if iou>best["iou"]:
                        best={"iou":iou,"threshold":threshold,"scale":scale,"dx":dx,"dy":dy,
                              "resized":[nw,nh],"de_alpha_pixels":int(mask.sum()),
                              "hd_alpha_pixels":int((hd[:,:,3]>0).sum()),"overlap_pixels":inter,
                              "union_pixels":union,"rgba":rgba,"xy":[x,y]}
    nw,nh=best["resized"];x,y=best["xy"];rgba=best.pop("rgba")
    ov=place(rgba[:,:,3]>0,th,tw,x,y)&(hd[:,:,3]>0)
    canvas=np.zeros_like(hd);sx0,sy0=max(0,-x),max(0,-y);sx1,sy1=min(nw,tw-x),min(nh,th-y)
    if sx1>sx0 and sy1>sy0:canvas[y+sy0:y+sy1,x+sx0:x+sx1]=rgba[sy0:sy1,sx0:sx1]
    if ov.any():
        a=canvas[:,:,:3][ov].astype(np.float64);b=hd[:,:,:3][ov].astype(np.float64)
        mae=float(np.abs(a-b).mean());aa,bb=a.reshape(-1),b.reshape(-1)
        corr=float(np.corrcoef(aa,bb)[0,1]) if aa.std()>0 and bb.std()>0 else None
    else:mae,corr=None,None
    best.update({"colour_mae_0_255":mae,"colour_correlation":corr,"common_opaque_pixels":int(ov.sum())})
    best.pop("xy",None);return best

def normalize_tile_land8_manifest(manifest):
    """Adapt dump_c_tiles' record-based manifest to the common GM1 row shape."""
    normalized=[]
    for expected_record, row in enumerate(manifest):
        if "record" not in row:
            raise ValueError("tile_land8 c-manifest.csv missing required 'record' column")
        try:
            record=int(row["record"])
        except (TypeError, ValueError) as exc:
            raise ValueError("tile_land8 c-manifest.csv has invalid record value") from exc
        if record != expected_record:
            raise ValueError(
                f"tile_land8 c-manifest.csv record order mismatch: {record} != {expected_record}")
        item=dict(row)
        item["status"]="PASS"
        item["file"]=f"c_group_{record:04d}.rgba"
        normalized.append(item)
    return normalized


def decoded_dimensions(row):
    """Use the dimensions of the exported RGBA canvas, not only GM1 header bounds."""
    try:
        width = int(row.get("decoded_width") or row["width"])
        height = int(row.get("decoded_height") or row["height"])
    except (KeyError, TypeError, ValueError) as exc:
        raise ValueError("GM1 manifest has invalid decoded dimensions") from exc
    if width <= 0 or height <= 0 or width > 8192 or height > 8192:
        raise ValueError(f"GM1 decoded dimensions out of bounds: {width}x{height}")
    return width, height


def validate_tile_goods_multipart(manifest):
    """Require the observed four-record contiguous part layout; do not infer DE mapping."""
    expected_records = BANKS["tile_goods"]
    if len(manifest) != expected_records:
        raise ValueError(
            f"tile_goods metadata count {len(manifest)} != {expected_records}")
    for first in range(0, expected_records, 4):
        group = manifest[first:first + 4]
        indices = [int(row["index"]) for row in group]
        parts = [int(row["part"]) for row in group]
        part_counts = [int(row["parts"]) for row in group]
        if indices != list(range(first, first + 4)):
            raise ValueError(f"tile_goods record order mismatch at group {first // 4}")
        if parts != [0, 1, 2, 3] or part_counts != [4, 4, 4, 4]:
            raise ValueError(f"tile_goods multipart metadata mismatch at group {first // 4}")
    return {
        "group_count": expected_records // 4,
        "records_per_group": 4,
        "metadata_validation": "PASS_CONTIGUOUS_PARTS_0_TO_3",
        "de_sprite_group_association": "CANDIDATE_ORDER_ONLY_NOT_PROVEN",
    }

def build_bank(name,de_root,hd_root,sprite_meta):
    count=BANKS[name];de_bank=de_root/name;hd_dir=hd_root/name
    manifest=rows(hd_dir/("c-manifest.csv" if name=="tile_land8" else "manifest.csv"))
    metadata_rows=rows(hd_root/"tile_land8_meta"/"manifest.csv") if name=="tile_land8" else manifest
    if len(metadata_rows)!=count:raise ValueError(f"{name}: metadata manifest count {len(metadata_rows)} != {count}")
    if len(manifest)!=count:raise ValueError(f"{name}: GM1 rows {len(manifest)} != {count}")
    if name=="tile_land8":
        manifest=normalize_tile_land8_manifest(manifest)
    multipart_layout=validate_tile_goods_multipart(metadata_rows) if name=="tile_goods" else None
    results=[];exact_dims=0
    for i,row in enumerate(manifest):
        de_path=de_bank/f"{i+1:04d}.png"
        if not de_path.is_file():raise ValueError(f"missing DE sprite {name}#{i+1}")
        if row.get("status")!="PASS":raise ValueError(f"GM1 record failed {name}#{i}")
        w,h=decoded_dimensions(row);hd_path=hd_dir/row["file"]
        de=np.asarray(Image.open(de_path).convert("RGBA"));hd=load_rgba(hd_path,w,h)
        if Image.open(de_path).size==(w,h):exact_dims+=1
        score=compare_pair(de,hd)
        meta=sprite_meta.get((name,i+1),{})
        md_row=metadata_rows[i]
        hd_meta={k:(int(md_row[k]) if md_row.get(k,"").isdigit() else md_row.get(k))
          for k in ("type","offset_x","offset_y","part","parts","tile_offset_y","direction","horizontal_offset","part_width","entry_size") if k in md_row}
        results.append({"de_suffix":i+1,"gm1_record":i,"de_png_sha256":sha(de_path),
          "hd_rgba_sha256":sha(hd_path),"hd_decoded_dimensions":[w,h],
          "de_sprite_metadata":meta,"hd_gm1_metadata":hd_meta,**score})
    ious=np.asarray([x["iou"] for x in results],dtype=np.float64)
    maes=[x["colour_mae_0_255"] for x in results if x["colour_mae_0_255"] is not None]
    corrs=[x["colour_correlation"] for x in results if x["colour_correlation"] is not None]
    shifts=Counter((x["dx"],x["dy"]) for x in results)
    return {"count":count,"hd_gm1_sha256":sha(hd_root/f"{name}.gm1"),"de_sprite_count":count,
      "hd_decoded_count":len(manifest),"exact_dimension_matches":exact_dims,
      "multipart_layout":multipart_layout,
      "alpha_iou":{"mean":float(ious.mean()),"median":float(np.median(ious)),
        "p10":float(np.quantile(ious,.1)),"p90":float(np.quantile(ious,.9)),
        "minimum":float(ious.min()),"maximum":float(ious.max()),
        "ge_0_80":int((ious>=.8).sum()),"ge_0_85":int((ious>=.85).sum()),"ge_0_90":int((ious>=.9).sum())},
      "colour":{"mean_mae_0_255":float(np.mean(maes)) if maes else None,
        "median_mae_0_255":float(np.median(maes)) if maes else None,
        "mean_correlation":float(np.mean(corrs)) if corrs else None,
        "median_correlation":float(np.median(corrs)) if corrs else None},
      "scale_counts":dict(Counter(str(x["scale"]) for x in results)),
      "most_common_translation":[{"dx":k[0],"dy":k[1],"count":v} for k,v in shifts.most_common(8)],
      "per_record":results}

def main():
    ap=argparse.ArgumentParser();ap.add_argument("--de-sprite-root",type=Path,required=True)
    ap.add_argument("--hd-root",type=Path,required=True);ap.add_argument("--output",type=Path,required=True)
    ap.add_argument("--groups",default=",".join(BANKS),help="comma-separated groups to audit")
    a=ap.parse_args();sp=a.de_sprite_root/"sprite-export-manifest.json"
    if not sp.is_file():raise SystemExit("DE_SPRITE_MANIFEST_MISSING")
    sprite_meta={}
    for x in json.loads(sp.read_text(encoding="utf-8")):
        if x.get("status")=="EXPORTED":
            sprite_meta[(str(x["group"]),int(x["suffix"]))]={k:x.get(k) for k in
              ("sprite_name","path_id","rect","pivot","offset","texture_rect","texture_rect_offset",
               "atlas_rect_offset","uv_transform","texture_name","rgba_sha256","png_sha256")}
    selected=[name.strip() for name in a.groups.split(",") if name.strip()]
    if not selected or any(name not in BANKS for name in selected):
        raise SystemExit(f"UNKNOWN_GROUP: {selected}; allowed={list(BANKS)}")
    report={"schema":1,"method":"Bounded nearest-neighbour alpha silhouette IoU and colour metrics after independent per-record scale/translation fit. TYPE_TILE export includes the 512-byte RGB555 base diamond prefix plus its RLE overlay; multipart part rows are still compared individually. Heuristic evidence only.",
      "runtime_promotion":False,"groups":{},"selected_groups":selected}
    for name in selected:report["groups"][name]=build_bank(name,a.de_sprite_root,a.hd_root,sprite_meta)
    report["decision"]={"status":"VISUAL_CROSSWALK_RESEARCH_ONLY",
      "rule":"No DIRECT_REPLACE from silhouette/colour scores alone; require record semantics, offsets, multipart composition and held-out MAP references.",
      "runtime_promoted":False}
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2,ensure_ascii=False)+"\n",encoding="utf-8")
    print(json.dumps({k:v["alpha_iou"] for k,v in report["groups"].items()},ensure_ascii=False))
    return 0
if __name__=="__main__":raise SystemExit(main())
