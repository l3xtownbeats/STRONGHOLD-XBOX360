#!/usr/bin/env python3
"""Metadata-only CRC/source inventory for owner-provided Stronghold HD VIDEO parts."""
from __future__ import annotations
import argparse, collections, hashlib, json, re, struct, shutil, subprocess
from datetime import datetime, timezone
from pathlib import Path

def sha256(path: Path) -> str:
    h=hashlib.sha256()
    with path.open("rb") as f:
        for b in iter(lambda:f.read(1024*1024),b""): h.update(b)
    return h.hexdigest()

def blob_sha1(path: Path) -> str:
    h=hashlib.sha1()
    h.update(f"blob {path.stat().st_size}\0".encode())
    with path.open("rb") as f:
        for b in iter(lambda:f.read(1024*1024),b""): h.update(b)
    return h.hexdigest()

def wav_info(path: Path) -> dict:
    out={"valid_riff_wave":False}
    with path.open("rb") as f:
        h=f.read(12)
        if len(h)!=12 or h[:4]!=b"RIFF" or h[8:]!=b"WAVE": return out
        out["valid_riff_wave"]=True
        limit=min(path.stat().st_size,struct.unpack_from("<I",h,4)[0]+8)
        fmt=None; data_size=None
        while f.tell()+8<=limit:
            ch=f.read(8)
            if len(ch)!=8: break
            cid,size=ch[:4],struct.unpack_from("<I",ch,4)[0]
            start=f.tell()
            if cid==b"fmt ":
                body=f.read(min(size,64))
                if len(body)>=16:
                    tag,channels,rate,byte_rate,align,bits=struct.unpack_from("<HHIIHH",body)
                    fmt={"format_tag":tag,"channels":channels,"sample_rate_hz":rate,"byte_rate":byte_rate,"block_align":align,"bits_per_sample":bits}
            elif cid==b"data": data_size=size
            f.seek(start+size+(size&1))
        if fmt: out.update(fmt)
        if data_size is not None:
            out["data_bytes"]=data_size
            if out.get("byte_rate"): out["duration_seconds"]=round(data_size/out["byte_rate"],6)
    return out

def sniff(path: Path) -> dict:
    ext=path.suffix.lower()
    with path.open("rb") as f: h=f.read(32)
    out={"first_16_hex":h[:16].hex()}
    if ext==".wav": out.update(wav_info(path))
    elif ext in {".bik",".bk2"}:
        out["container"]="Bink" if h[:4] in {b"BIKi",b"BIKf"} else ("Bink2" if h[:3]==b"KB2" else "unknown")
        out["magic_ascii"]=h[:4].decode("ascii",errors="replace")
    elif ext==".raw": out["container"]="raw-unknown-needs-callsite-format"
    elif ext==".mp3": out["container"]="MP3-ID3" if h.startswith(b"ID3") else "MP3-frame-candidate"
    elif ext==".ogg" or h.startswith(b"OggS"): out["container"]="Ogg"
    elif ext==".flac" or h.startswith(b"fLaC"): out["container"]="FLAC"
    elif ext==".webm": out["container"]="WebM/EBML" if h.startswith(bytes.fromhex("1a45dfa3")) else "unknown"
    elif ext in {".mp4",".m4v",".mov"}: out["container"]="ISO-BMFF" if h[4:8]==b"ftyp" else "unknown"
    else: out["container"]="unclassified"
    return out

def summarize_ffprobe(parsed: dict) -> dict:
    streams=[]
    for st in parsed.get("streams",[]):
        row={
            "index":st.get("index"),
            "codec_type":st.get("codec_type"),
            "codec_name":st.get("codec_name"),
            "profile":st.get("profile"),
            "width":st.get("width"),
            "height":st.get("height"),
            "sample_rate_hz":int(st["sample_rate"]) if st.get("sample_rate","").isdigit() else None,
            "channels":st.get("channels"),
            "channel_layout":st.get("channel_layout"),
            "r_frame_rate":st.get("r_frame_rate"),
            "avg_frame_rate":st.get("avg_frame_rate"),
            "duration":st.get("duration"),
            "bit_rate":st.get("bit_rate"),
            "language":st.get("tags",{}).get("language"),
            "title":st.get("tags",{}).get("title"),
        }
        streams.append(row)
    fmt=parsed.get("format",{})
    return {
        "status":"PASS",
        "format_name":fmt.get("format_name"),
        "duration":fmt.get("duration"),
        "format_bit_rate":fmt.get("bit_rate"),
        "streams":streams,
    }

def ffprobe_info(path: Path) -> dict:
    executable=shutil.which("ffprobe")
    if executable is None: return {"status":"FFPROBE_UNAVAILABLE"}
    try:
        r=subprocess.run(
            [executable,"-v","error","-show_streams","-show_format","-of","json",str(path)],
            text=True,capture_output=True,timeout=30,check=False
        )
        if r.returncode!=0:
            return {"status":"ERROR","returncode":r.returncode,"stderr":r.stderr[-1000:]}
        return summarize_ffprobe(json.loads(r.stdout))
    except (OSError,subprocess.TimeoutExpired,json.JSONDecodeError) as exc:
        return {"status":"ERROR","error":f"{type(exc).__name__}: {exc}"}

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--root",type=Path,required=True)
    ap.add_argument("--lock",type=Path,required=True)
    ap.add_argument("--output",type=Path,required=True)
    ap.add_argument("--revision",default="unknown")
    ap.add_argument("--rar-tested",action="store_true")
    a=ap.parse_args()
    if not a.rar_tested: raise SystemExit("HD_VIDEO_AUDIT_BLOCKED: require successful full RAR CRC test")
    lock=json.loads(a.lock.read_text(encoding="utf-8"))
    vols=sorted((x for x in lock.get("tracked_files",[]) if x.get("set")=="HD_VIDEO"),key=lambda x:x["path"])
    if len(vols)!=21: raise SystemExit(f"HD_VIDEO_AUDIT_BLOCKED: expected 21 pinned volumes, found {len(vols)}")
    vrows=[]
    for n,x in enumerate(vols,1):
        m=re.search(r"part(\d{2})\.rar$",x["path"],re.I)
        if not m or int(m.group(1))!=n: raise SystemExit(f"HD_VIDEO_AUDIT_BLOCKED: non-contiguous volume set at {x['path']}")
        p=Path(x["path"])
        if not p.is_file(): p=Path("ARHIVE")/p.name
        if not p.is_file() or p.stat().st_size!=int(x["size_bytes"]) or blob_sha1(p)!=x["git_blob_sha1"]:
            raise SystemExit(f"HD_VIDEO_AUDIT_BLOCKED: locked identity mismatch {x['path']}")
        vrows.append({"path":x["path"],"bytes":p.stat().st_size,"git_blob_sha1":blob_sha1(p),"sha256":sha256(p)})
    root=a.root.resolve()
    if not root.is_dir(): raise SystemExit("HD_VIDEO_AUDIT_BLOCKED: extraction directory missing")
    files=sorted((p for p in root.rglob("*") if p.is_file()),key=lambda p:p.as_posix().casefold())
    ext_counts=collections.Counter(p.suffix.lower() or "[none]" for p in files)
    media_ext={".bik",".bk2",".wav",".raw",".mp3",".ogg",".flac",".webm",".mp4",".m4v",".mov",".wma",".aif",".aiff"}
    rows=[]
    for p in files:
        row={"path":p.relative_to(root).as_posix(),"bytes":p.stat().st_size,"extension":p.suffix.lower() or "[none]","sha256":sha256(p)}
        if p.suffix.lower() in media_ext:
            row["header"]=sniff(p)
            if p.suffix.lower() in {".bik",".bk2",".webm",".mp4",".m4v",".mov"}:
                row["ffprobe"]=ffprobe_info(p)
        rows.append(row)
    buckets={
      "bink_video":[x for x in rows if x["extension"] in {".bik",".bk2"}],
      "wav_audio":[x for x in rows if x["extension"]==".wav"],
      "raw_audio":[x for x in rows if x["extension"]==".raw"],
      "other_audio":[x for x in rows if x["extension"] in {".mp3",".ogg",".flac",".wma",".aif",".aiff"}],
      "other_video":[x for x in rows if x["extension"] in {".webm",".mp4",".m4v",".mov"}],
    }
    valid_wav=[x for x in buckets["wav_audio"] if x.get("header",{}).get("valid_riff_wave")]
    wav_formats=collections.Counter(f"{x['header'].get('sample_rate_hz')}Hz/{x['header'].get('channels')}ch/{x['header'].get('bits_per_sample')}bit/tag{x['header'].get('format_tag')}" for x in valid_wav)
    probed=[x for x in rows if x.get("ffprobe",{}).get("status")=="PASS"]
    audio_codecs=collections.Counter(st.get("codec_name") for x in probed for st in x["ffprobe"]["streams"] if st.get("codec_type")=="audio")
    video_codecs=collections.Counter(st.get("codec_name") for x in probed for st in x["ffprobe"]["streams"] if st.get("codec_type")=="video")
    audio_files={x["path"] for x in probed if any(st.get("codec_type")=="audio" for st in x["ffprobe"]["streams"])}
    video_files={x["path"] for x in probed if any(st.get("codec_type")=="video" for st in x["ffprobe"]["streams"])}
    languages=collections.Counter(st.get("language") or "[untagged]" for x in probed for st in x["ffprobe"]["streams"] if st.get("codec_type")=="audio")
    ffprobe_errors=sum(1 for x in rows if "ffprobe" in x and x["ffprobe"].get("status")!="PASS")
    stream_audit={
        "ffprobe_available":shutil.which("ffprobe") is not None,
        "files_probed":len(probed),
        "probe_errors":ffprobe_errors,
        "files_with_audio_stream":len(audio_files),
        "files_without_audio_stream":max(0,len(probed)-len(audio_files)),
        "audio_codec_counts":dict(sorted(audio_codecs.items())),
        "video_codec_counts":dict(sorted(video_codecs.items())),
        "audio_language_tags":dict(sorted(languages.items())),
        "audio_file_paths":sorted(audio_files),
        "video_file_paths":sorted(video_files),
    }
    report={
      "schema":"stronghold_hd_video_media_audit_v1",
      "created_at_utc":datetime.now(timezone.utc).isoformat(),
      "repository_revision":a.revision,
      "source_set":{"id":"HD_VIDEO","volume_count":len(vrows),"stored_bytes":sum(x["bytes"] for x in vrows),"rar_crc_test":"PASS","extraction":"PASS","volumes":vrows},
      "extraction":{"file_count":len(files),"total_uncompressed_bytes":sum(p.stat().st_size for p in files),"extension_counts":dict(sorted(ext_counts.items())),"files":rows},
      "media":{"counts":{k:len(v) for k,v in buckets.items()},"valid_wav_count":len(valid_wav),"wav_formats":dict(sorted(wav_formats.items())),"stream_audit":stream_audit,"buckets":buckets},
      "promotion":{"runtime_promoted":False,"release_included":False,"note":"Inventory/header checks only; media codec, timing, Russian coverage and Xbox runtime compatibility remain unverified."},
      "payload_policy":"Metadata-only CI artifact; extracted media payloads are not uploaded or committed."
    }
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(json.dumps(report,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    print("HD_VIDEO_AUDIT_PASS "+ " ".join(f"{k}={len(v)}" for k,v in buckets.items())+f" files={len(files)} bytes={report['extraction']['total_uncompressed_bytes']}")
    print(f"REPORT={a.output}")
if __name__=="__main__": main()
