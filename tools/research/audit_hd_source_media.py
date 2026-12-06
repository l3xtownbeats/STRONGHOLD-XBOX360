#!/usr/bin/env python3
"""Metadata-only inventory of the owner-locked 23-volume Stronghold HD source archive."""
from __future__ import annotations
import argparse, collections, hashlib, json, re, struct, subprocess, shutil
from datetime import datetime, timezone
from pathlib import Path

MEDIA_EXT={".wav",".raw",".bik",".bink",".mp3",".ogg",".flac",".webm",".mp4",".avi",".mid",".midi",".xm",".mod",".it",".s3m",".wma",".aif",".aiff"}

def sha(path):
    h=hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda:f.read(1024*1024),b""): h.update(block)
    return h.hexdigest()

def git_blob(path):
    h=hashlib.sha1(); h.update(f"blob {path.stat().st_size}\0".encode())
    with path.open("rb") as f:
        for block in iter(lambda:f.read(1024*1024),b""): h.update(block)
    return h.hexdigest()

def wav_header(path):
    out={"valid_riff_wave":False}
    with path.open("rb") as f:
        h=f.read(12)
        if len(h)<12 or h[:4]!=b"RIFF" or h[8:]!=b"WAVE": return out
        out["valid_riff_wave"]=True
        limit=min(path.stat().st_size,struct.unpack_from("<I",h,4)[0]+8)
        fmt=None; data=None
        while f.tell()+8<=limit:
            x=f.read(8)
            if len(x)<8: break
            cid,n=x[:4],struct.unpack_from("<I",x,4)[0]; start=f.tell()
            if cid==b"fmt ":
                b=f.read(min(n,64))
                if len(b)>=16:
                    tag,ch,rate,br,align,bits=struct.unpack_from("<HHIIHH",b)
                    fmt={"format_tag":tag,"channels":ch,"sample_rate_hz":rate,"byte_rate":br,"bits_per_sample":bits}
            elif cid==b"data": data=n
            f.seek(start+n+(n&1))
        if fmt: out.update(fmt)
        if data is not None:
            out["data_bytes"]=data
            if out.get("byte_rate"): out["duration_seconds"]=round(data/out["byte_rate"],6)
    return out

def ffprobe(path):
    tool=shutil.which("ffprobe")
    if not tool: return {"status":"UNAVAILABLE"}
    try:
        r=subprocess.run([tool,"-v","error","-show_streams","-show_format","-of","json",str(path)],capture_output=True,text=True,timeout=30)
        if r.returncode: return {"status":"ERROR","stderr":r.stderr[-500:]}
        data=json.loads(r.stdout); streams=[]
        for x in data.get("streams",[]):
            streams.append({k:x.get(k) for k in ["codec_type","codec_name","profile","width","height","sample_rate","channels","channel_layout","r_frame_rate","avg_frame_rate","duration","bit_rate"]} | {"language":x.get("tags",{}).get("language")})
        return {"status":"PASS","format":data.get("format",{}).get("format_name"),"duration":data.get("format",{}).get("duration"),"streams":streams}
    except Exception as e: return {"status":"ERROR","error":f"{type(e).__name__}: {e}"}

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--root",type=Path,required=True); p.add_argument("--lock",type=Path,required=True)
    p.add_argument("--output",type=Path,required=True); p.add_argument("--revision",default="unknown")
    p.add_argument("--rar-tested",action="store_true"); a=p.parse_args()
    if not a.rar_tested: raise SystemExit("HD_SOURCE_AUDIT_BLOCKED: full RAR CRC test required")
    lock=json.loads(a.lock.read_text(encoding="utf-8"))
    rows=sorted((x for x in lock.get("tracked_files",[]) if x.get("set")=="HD"),key=lambda x:x["path"])
    if len(rows)!=23: raise SystemExit(f"HD_SOURCE_AUDIT_BLOCKED: expected 23 HD parts, got {len(rows)}")
    vol=[]
    for i,x in enumerate(rows,1):
        m=re.search(r"part(\d{2})\.rar$",x["path"],re.I)
        if not m or int(m.group(1))!=i: raise SystemExit(f"HD_SOURCE_AUDIT_BLOCKED: sequence error {x['path']}")
        f=Path(x["path"])
        if not f.is_file(): f=Path("ARHIVE")/f.name
        if not f.is_file() or f.stat().st_size!=int(x["size_bytes"]) or git_blob(f)!=x["git_blob_sha1"]:
            raise SystemExit(f"HD_SOURCE_AUDIT_BLOCKED: pinned identity mismatch {x['path']}")
        vol.append({"path":x["path"],"bytes":f.stat().st_size,"git_blob_sha1":git_blob(f),"sha256":sha(f)})
    root=a.root.resolve()
    if not root.is_dir(): raise SystemExit("HD_SOURCE_AUDIT_BLOCKED: extraction root absent")
    files=sorted((x for x in root.rglob("*") if x.is_file()),key=lambda x:x.as_posix().casefold())
    exts=collections.Counter(x.suffix.lower() or "[none]" for x in files)
    allrows=[]; media=[]
    for f in files:
        ext=f.suffix.lower()
        r={"path":f.relative_to(root).as_posix(),"bytes":f.stat().st_size,"extension":ext or "[none]","sha256":sha(f)}
        if ext in MEDIA_EXT:
            if ext==".wav": r["header"]=wav_header(f)
            if ext in {".bik",".bink",".webm",".mp4",".avi"}: r["ffprobe"]=ffprobe(f)
            media.append(r)
        allrows.append(r)
    buckets={e:[x for x in media if x["extension"]==e] for e in sorted(MEDIA_EXT)}
    counts={k:len(v) for k,v in buckets.items() if v}
    audio_bytes=sum(x["bytes"] for x in media if x["extension"] in {".wav",".raw",".mp3",".ogg",".flac",".wma",".aif",".aiff",".xm",".mod",".it",".s3m",".mid",".midi"})
    video_bytes=sum(x["bytes"] for x in media if x["extension"] in {".bik",".bink",".webm",".mp4",".avi"})
    wav_valid=sum(1 for x in buckets[".wav"] if x.get("header",{}).get("valid_riff_wave"))
    result={"schema":"stronghold_hd_source_media_audit_v1","created_at_utc":datetime.now(timezone.utc).isoformat(),"revision":a.revision,
      "source_set":{"id":"HD","volume_count":len(vol),"stored_bytes":sum(x["bytes"] for x in vol),"rar_crc":"PASS","extraction":"PASS","volumes":vol},
      "extraction":{"file_count":len(files),"total_bytes":sum(x.stat().st_size for x in files),"extension_counts":dict(sorted(exts.items())),"files":allrows},
      "media":{"counts":counts,"valid_wav_count":wav_valid,"audio_bytes":audio_bytes,"video_bytes":video_bytes,"files":media},
      "promotion":{"runtime_promoted":False,"release_included":False,"note":"Inventory only; raw formats, event mappings, language completeness, codec decode and Xbox runtime compatibility remain open."},
      "policy":"Metadata-only CI artifact. No extracted game payload is uploaded."}
    a.output.parent.mkdir(parents=True,exist_ok=True); a.output.write_text(json.dumps(result,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    print("HD_SOURCE_MEDIA_AUDIT_PASS "+f"files={len(files)} bytes={result['extraction']['total_bytes']} media={len(media)} counts={json.dumps(counts,sort_keys=True)}")
    print(f"REPORT={a.output}")
if __name__=="__main__": main()
