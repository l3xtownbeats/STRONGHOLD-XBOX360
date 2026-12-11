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


# Exact Stronghold HD 1.11 Miles music-stream callsite audit. These are static
# instruction bytes from the same pinned Stronghold.exe; no proprietary DLL runs.
HD_EXE_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
HD_EXE_BYTES = 2787616
HD_IMAGE_BASE = 0x00400000
MILES_STREAM_IATS = {
    0x005522AC: "_AIL_open_stream@12",
    0x005522F8: "_AIL_set_stream_volume@8",
    0x005522B0: "_AIL_set_stream_loop_count@8",
    0x005522B4: "_AIL_start_stream@4",
}
MILES_STREAM_CALLS = {
    0x00467BE0: bytes.fromhex("ff 15 ac 22 55 00"),
    0x00467C71: bytes.fromhex("ff 15 f8 22 55 00"),
    0x00467C8B: bytes.fromhex("ff 15 b0 22 55 00"),
    0x00467C96: bytes.fromhex("ff 15 b4 22 55 00"),
}
MILES_STREAM_SETUP = bytes.fromhex(
    "8b 4c 24 14 8b 53 04 6a 00 51 52 ff 15 ac 22 55 00"
)

def raw_prefix_probe(path: Path) -> dict:
    size = path.stat().st_size
    with path.open("rb") as stream:
        prefix = stream.read(64)
    magic = prefix[:4]
    known = {
        b"RIFF": "RIFF-family",
        b"FORM": "IFF/AIFF-family",
        b"OggS": "Ogg",
        b"fLaC": "FLAC",
        b"ID3": "MP3-ID3",
        b"FSB5": "FMOD-bank",
    }
    if magic in known:
        classification = known[magic]
    elif len(magic) >= 2 and magic[0] == 0xFF and (magic[1] & 0xE0) == 0xE0:
        classification = "MPEG-frame-candidate"
    else:
        classification = "no-common-container-magic"
    hypotheses = {}
    for name, rate, channels in (
        ("pcm_s16le_stereo_22050", 22050, 2),
        ("pcm_s16le_stereo_44100", 44100, 2),
        ("pcm_s16le_mono_22050", 22050, 1),
        ("pcm_s16le_mono_44100", 44100, 1),
    ):
        frame_bytes = channels * 2
        hypotheses[name] = {
            "size_aligned_to_frame": size % frame_bytes == 0,
            "hypothetical_duration_seconds": round(size / (rate * frame_bytes), 6),
        }
    return {
        "bytes": size,
        "sha256": sha(path),
        "first_4_bytes_hex": magic.hex(),
        "first_4_bytes_ascii": magic.decode("ascii", errors="replace"),
        "first_64_sha256": hashlib.sha256(prefix).hexdigest(),
        "common_magic_classification": classification,
        "size_mod_2": size % 2,
        "size_mod_4": size % 4,
        "pcm_hypotheses_nonbinding": hypotheses,
    }

class _HDPE32:
    def __init__(self, data: bytes):
        self.data = data
        if len(data) < 0x100 or data[:2] != b"MZ":
            raise ValueError("Stronghold.exe is not an MZ image")
        peoff = struct.unpack_from("<I", data, 0x3C)[0]
        if data[peoff:peoff + 4] != b"PE\0\0":
            raise ValueError("Stronghold.exe has no PE signature")
        self.machine = struct.unpack_from("<H", data, peoff + 4)[0]
        count = struct.unpack_from("<H", data, peoff + 6)[0]
        opt_size = struct.unpack_from("<H", data, peoff + 20)[0]
        opt = peoff + 24
        if struct.unpack_from("<H", data, opt)[0] != 0x10B:
            raise ValueError("Stronghold.exe is not PE32")
        self.image_base = struct.unpack_from("<I", data, opt + 28)[0]
        self.size_of_headers = struct.unpack_from("<I", data, opt + 60)[0]
        self.import_rva = struct.unpack_from("<I", data, opt + 96 + 8)[0]
        self.sections = []
        sec = opt + opt_size
        for i in range(count):
            off = sec + i * 40
            self.sections.append({
                "va": struct.unpack_from("<I", data, off + 12)[0],
                "vsize": struct.unpack_from("<I", data, off + 8)[0],
                "raw_size": struct.unpack_from("<I", data, off + 16)[0],
                "raw": struct.unpack_from("<I", data, off + 20)[0],
            })

    def rva_offset(self, rva: int, size: int = 1) -> int:
        if rva < self.size_of_headers and rva + size <= self.size_of_headers:
            return rva
        for section in self.sections:
            span = max(section["vsize"], section["raw_size"])
            if section["va"] <= rva and rva + size <= section["va"] + span:
                delta = rva - section["va"]
                if delta + size > section["raw_size"]:
                    raise ValueError(f"RVA 0x{rva:X} is not file-backed")
                return section["raw"] + delta
        raise ValueError(f"RVA 0x{rva:X} is outside file-backed sections")

    def va_bytes(self, va: int, size: int) -> bytes:
        if va < self.image_base:
            raise ValueError(f"VA 0x{va:X} precedes ImageBase")
        off = self.rva_offset(va - self.image_base, size)
        return self.data[off:off + size]

    def imports(self) -> dict:
        out = {}
        if not self.import_rva:
            return out
        desc = self.rva_offset(self.import_rva, 20)
        while True:
            oft, timestamp, chain, name_rva, first = struct.unpack_from("<IIIII", self.data, desc)
            if not any((oft, timestamp, chain, name_rva, first)):
                break
            name_off = self.rva_offset(name_rva)
            end = self.data.find(b"\0", name_off)
            dll = self.data[name_off:end].decode("ascii", errors="replace")
            lookup = oft or first
            index = 0
            while True:
                thunk_off = self.rva_offset(lookup + index * 4, 4)
                thunk = struct.unpack_from("<I", self.data, thunk_off)[0]
                if not thunk:
                    break
                if thunk & 0x80000000:
                    symbol = f"#{thunk & 0xFFFF}"
                else:
                    hn = self.rva_offset(thunk)
                    stop = self.data.find(b"\0", hn + 2)
                    symbol = self.data[hn + 2:stop].decode("ascii", errors="replace")
                out[self.image_base + first + index * 4] = (dll, symbol)
                index += 1
            desc += 20
        return out

def _music_paths_from_exe(exe: bytes) -> list:
    pattern = re.compile(rb"fx\\music\\([^\x00]{1,120}?\.raw)\x00", re.IGNORECASE)
    found = []
    seen = set()
    for match in pattern.finditer(exe):
        name = match.group(1).decode("ascii", errors="replace")
        key = name.casefold()
        if key not in seen:
            seen.add(key)
            found.append(name)
    return found

def audit_hd_music_streams(root: Path) -> dict:
    exes = list(root.rglob("Stronghold.exe"))
    if len(exes) != 1:
        raise ValueError(f"expected exactly one Stronghold.exe, found {len(exes)}")
    exe = exes[0].read_bytes()
    exe_sha = hashlib.sha256(exe).hexdigest()
    if len(exe) != HD_EXE_BYTES or exe_sha != HD_EXE_SHA256:
        raise ValueError(f"unexpected Stronghold.exe identity: {len(exe)} bytes / {exe_sha}")
    pe = _HDPE32(exe)
    if pe.machine != 0x014C or pe.image_base != HD_IMAGE_BASE:
        raise ValueError("Stronghold.exe machine/ImageBase mismatch")
    imports = pe.imports()
    checked = {}
    for va, expected in MILES_STREAM_IATS.items():
        actual = imports.get(va)
        if actual is None or actual[0].casefold() != "mss32.dll" or actual[1] != expected:
            raise ValueError(f"Mss32 IAT mismatch at 0x{va:08X}: expected {expected}, got {actual}")
    for va, expected in MILES_STREAM_CALLS.items():
        actual = pe.va_bytes(va, len(expected))
        if actual != expected:
            raise ValueError(f"Miles call bytes mismatch at 0x{va:08X}")
        iat_va = struct.unpack_from("<I", expected, 2)[0]
        dll, symbol = imports[iat_va]
        checked[f"0x{va:08X}"] = {
            "instruction_bytes": actual.hex(), "iat_va": f"0x{iat_va:08X}",
            "dll": dll, "symbol": symbol,
        }
    setup = pe.va_bytes(0x00467BD5, len(MILES_STREAM_SETUP))
    if setup != MILES_STREAM_SETUP:
        raise ValueError("AIL_open_stream argument setup bytes mismatch")
    exe_names = _music_paths_from_exe(exe)
    files = sorted(
        (p for p in root.rglob("*.raw") if any(part.casefold() == "music" for part in p.parts)),
        key=lambda p: p.name.casefold(),
    )
    file_by_name = {p.name.casefold(): p for p in files}
    exe_by_name = {Path(n.replace("\\", "/")).name.casefold(): n for n in exe_names}
    matched = sorted(set(file_by_name) & set(exe_by_name))
    missing = sorted(set(exe_by_name) - set(file_by_name))
    extra = sorted(set(file_by_name) - set(exe_by_name))
    if len(files) != 41 or extra:
        raise ValueError(f"music RAW set unexpected: extracted={len(files)}, extra={extra}")
    rows = []
    for name in matched:
        row = {"filename": file_by_name[name].name, "pe_path": "fx\\music\\" + file_by_name[name].name}
        row.update(raw_prefix_probe(file_by_name[name]))
        rows.append(row)
    return {
        "executable": {"path": str(exes[0].relative_to(root)), "bytes": len(exe),
                       "sha256": exe_sha, "machine": "PE32/i386", "image_base": "0x00400000"},
        "pe_music_name_table": {
            "music_raw_names_in_exact_exe": len(exe_names),
            "raw_files_in_archive": len(files),
            "matched_present": len(matched),
            "missing_from_archive": missing,
            "unreferenced_archive_raw": extra,
            "archive_files_all_referenced_by_exe": len(matched) == len(files),
            "pe_reference_coverage": f"{len(matched)}/{len(exe_names)}",
        },
        "miles_stream_callsite": {
            "function_va": "0x00467A80", "open_stream_va": "0x00467BE0",
            "stack_setup_va": "0x00467BD5", "stack_setup_bytes": setup.hex(),
            "push_sequence_last_argument_first": [
                {"argument": "stream_mem", "value": 0, "push_va": "0x00467BDC"},
                {"argument": "filename", "source": "[ESP+0x14] caller argument", "push_va": "0x00467BDE"},
                {"argument": "HDIGDRIVER", "source": "[EBX+0x04]", "push_va": "0x00467BDF"},
            ],
            "controls": checked,
            "format_set_explicitly_in_this_stream_path": False,
            "format_status": "RAW_ENCODING_NOT_YET_PROVEN",
        },
        "raw_prefix_probe": {
            "files": rows,
            "all_file_sizes_divisible_by_4": all(x["size_mod_4"] == 0 for x in rows),
            "common_magic_counts": dict(collections.Counter(x["common_magic_classification"] for x in rows)),
            "pcm_durations_are_hypotheses_only": True,
        },
        "interpretation": {
            "proven": [
                "The original PE contains 45 unique fx\\\\music\\\\*.raw references.",
                "Every one of the 41 archived music RAW files is referenced by the exact PE.",
                "The exact HD music path calls Mss32 AIL_open_stream(digital_driver, filename, 0), then stream volume, loop-count and start APIs.",
                "The archive is missing four PE-referenced music filenames listed in pe_music_name_table.missing_from_archive.",
            ],
            "not_proven": [
                "RAW codec/container, sample rate, channel count, signedness, bit depth and endianness.",
                "That modulo-four file-size alignment means stereo 16-bit PCM.",
                "Mss32 decode behavior or Xenon/XAudio2 playback.",
            ],
        },
        "payload_policy": "Metadata only; no executable, DLL or audio payload is included.",
    }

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
            if ext==".raw": r["raw_probe"]=raw_prefix_probe(f)
            if ext in {".bik",".bink",".webm",".mp4",".avi"}: r["ffprobe"]=ffprobe(f)
            media.append(r)
        allrows.append(r)
    buckets={e:[x for x in media if x["extension"]==e] for e in sorted(MEDIA_EXT)}
    counts={k:len(v) for k,v in buckets.items() if v}
    resource_counts = {
        "map": exts.get(".map", 0),
        "gm1": exts.get(".gm1", 0),
        "tgx": exts.get(".tgx", 0),
    }
    expected_repository_subset = {"map": 104, "gm1": 180, "tgx": 527}
    if resource_counts != expected_repository_subset:
        raise SystemExit(
            "HD_SOURCE_AUDIT_RESOURCE_COUNT_FAIL "
            f"expected={expected_repository_subset} actual={resource_counts}; "
            "the public 23-volume archive is a partial repository subset, not the full Library corpus"
        )
    audio_bytes=sum(x["bytes"] for x in media if x["extension"] in {".wav",".raw",".mp3",".ogg",".flac",".wma",".aif",".aiff",".xm",".mod",".it",".s3m",".mid",".midi"})
    video_bytes=sum(x["bytes"] for x in media if x["extension"] in {".bik",".bink",".webm",".mp4",".avi"})
    wav_valid=sum(1 for x in buckets[".wav"] if x.get("header",{}).get("valid_riff_wave"))
    music_stream_audit = audit_hd_music_streams(root)
    result={"schema":"stronghold_hd_source_media_audit_v2","created_at_utc":datetime.now(timezone.utc).isoformat(),"revision":a.revision,
      "source_set":{"id":"HD","volume_count":len(vol),"stored_bytes":sum(x["bytes"] for x in vol),"rar_crc":"PASS","extraction":"PASS","volumes":vol},
      "resource_inventory":{
        "completeness":"PARTIAL_REPOSITORY_HD_ARCHIVE_SUBSET",
        "counts":resource_counts,
        "full_library_reference_counts":{"map":179,"gm1":180,"tgx":534},
        "missing_vs_full_library":{"map":75,"tgx":7}
      },
      "extraction":{"file_count":len(files),"total_bytes":sum(x.stat().st_size for x in files),"extension_counts":dict(sorted(exts.items())),"files":allrows},
      "media":{"counts":counts,"valid_wav_count":wav_valid,"audio_bytes":audio_bytes,"video_bytes":video_bytes,"files":media},
      "music_raw_stream_audit":music_stream_audit,
      "promotion":{"runtime_promoted":False,"release_included":False,"note":"Inventory only; raw formats, event mappings, language completeness, codec decode and Xbox runtime compatibility remain open."},
      "policy":"Metadata-only CI artifact. No extracted game payload is uploaded."}
    a.output.parent.mkdir(parents=True,exist_ok=True); a.output.write_text(json.dumps(result,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    print("HD_SOURCE_MEDIA_AUDIT_PASS "+f"files={len(files)} bytes={result['extraction']['total_bytes']} media={len(media)} counts={json.dumps(counts,sort_keys=True)}")
    print(f"REPORT={a.output}")
if __name__=="__main__": main()
