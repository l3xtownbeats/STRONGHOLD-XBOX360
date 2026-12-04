#!/usr/bin/env python3
"""Bake SHA-256-verified source-derived RGBA8 pixels into console SHBE v1."""
from __future__ import annotations
import argparse,hashlib,json,re,struct,sys,zlib
from pathlib import Path,PurePosixPath
HEADER=struct.Struct(">4sHHII"); PREFIX=struct.Struct(">II")
MAGIC,VERSION,KIND=b"SHBE",1,2
MAX_DIMENSION=8192; MAX_FILE_BYTES=8*1024*1024
HASH_LINE=re.compile(r"^([0-9a-f]{64})[ \t]+\*?(.+)$")
def safe_path(root:Path,relative:str)->Path:
 p=PurePosixPath(relative)
 if p.is_absolute() or not p.parts or any(x in ("",".","..") for x in p.parts):
  raise ValueError("source asset path must be relative and traversal-free")
 result=(root/Path(*p.parts)).resolve(strict=True)
 if not result.is_relative_to(root.resolve()) or not result.is_file():
  raise ValueError("source asset is outside source root or is not a regular file")
 return result
def verify(root:Path,manifest:Path,manifest_sha:str,asset:str)->tuple[str,str]:
 source=safe_path(root,asset)
 if not re.fullmatch(r"[0-9a-f]{64}",manifest_sha): raise ValueError("invalid manifest SHA-256")
 raw=manifest.read_bytes(); actual_manifest=hashlib.sha256(raw).hexdigest()
 if actual_manifest!=manifest_sha: raise ValueError("SHA256SUMS.txt manifest digest mismatch")
 expected=None
 for number,line in enumerate(raw.decode("utf-8").splitlines(),1):
  match=HASH_LINE.fullmatch(line)
  if not match: raise ValueError(f"malformed SHA256SUMS.txt line {number}")
  digest,path=match.groups()
  if path==asset: expected=digest;break
 if expected is None: raise ValueError("source asset is not listed in SHA256SUMS.txt")
 actual=hashlib.sha256(source.read_bytes()).hexdigest()
 if actual!=expected: raise ValueError("source asset SHA-256 mismatch; refusing bake")
 return actual,actual_manifest
def encode(rgba:bytes,width:int,height:int)->bytes:
 if width<=0 or height<=0 or width>MAX_DIMENSION or height>MAX_DIMENSION: raise ValueError("invalid SHBE dimensions")
 pixels=width*height
 if pixels>0xFFFFFFFF or len(rgba)!=pixels*4: raise ValueError("RGBA byte count does not match dimensions")
 payload=PREFIX.pack(width,height)+rgba
 result=HEADER.pack(MAGIC,VERSION,KIND,pixels,zlib.crc32(payload)&0xFFFFFFFF)+payload
 if len(result)>MAX_FILE_BYTES: raise ValueError("SHBE image exceeds 8 MiB runtime file-read limit")
 return result
def atomic_write(path:Path,data:bytes)->None:
 path.parent.mkdir(parents=True,exist_ok=True);tmp=path.with_name(path.name+".tmp");tmp.write_bytes(data);tmp.replace(path)
def main()->int:
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument("--source-root",type=Path,required=True);p.add_argument("--manifest",type=Path,required=True)
 p.add_argument("--manifest-sha256",required=True);p.add_argument("--source-asset",required=True)
 p.add_argument("--rgba",type=Path,required=True);p.add_argument("--decode-report",type=Path,required=True)
 p.add_argument("--width",type=int,required=True);p.add_argument("--height",type=int,required=True);p.add_argument("--output",type=Path,required=True);a=p.parse_args()
 try:
  root=a.source_root.resolve(strict=True);manifest=a.manifest.resolve(strict=True)
  if not manifest.is_relative_to(root): raise ValueError("source manifest must be inside source root")
  source_sha,manifest_sha=verify(root,manifest,a.manifest_sha256,a.source_asset)
  rgba=a.rgba.read_bytes();rgba_sha=hashlib.sha256(rgba).hexdigest()
  report_raw=a.decode_report.read_bytes()
  report=json.loads(report_raw.decode("utf-8"))
  if not isinstance(report,dict):
   raise ValueError("decoder report must be a JSON object")
  if report.get("source_asset")!=a.source_asset or report.get("source_asset_sha256")!=source_sha:
   raise ValueError("decoder report does not bind to the manifest-verified source asset")
  if report.get("decoded_rgba_sha256")!=rgba_sha:
   raise ValueError("decoder report does not bind to the supplied RGBA bytes")
  decoder=report.get("decoder")
  decoder_commit=report.get("decoder_commit")
  decoder_license=report.get("decoder_license")
  if not isinstance(decoder,str) or not decoder.strip():
   raise ValueError("decoder report requires a non-empty decoder name")
  if not isinstance(decoder_commit,str) or not re.fullmatch(r"[0-9a-f]{40}",decoder_commit):
   raise ValueError("decoder report requires an immutable 40-character commit")
  if not isinstance(decoder_license,str) or not decoder_license.strip():
   raise ValueError("decoder report requires the decoder license")
  if report.get("width")!=a.width or report.get("height")!=a.height:
   raise ValueError("decoder report dimensions do not match the SHBE output")
  source_dimensions=report.get("source_dimensions",[a.width,a.height])
  if (not isinstance(source_dimensions,list) or len(source_dimensions)!=2
      or any(not isinstance(v,int) or isinstance(v,bool) or v<=0 for v in source_dimensions)):
   raise ValueError("decoder report source_dimensions must be two positive integers")
  processing=report.get("processing",{"operation":"none"})
  if not isinstance(processing,dict) or not isinstance(processing.get("operation"),str):
   raise ValueError("decoder report processing must be a named object")
  encoded=encode(rgba,a.width,a.height);atomic_write(a.output,encoded)
  metadata={"format":"SHBE","version":VERSION,"kind":"RGBA8_IMAGE","width":a.width,"height":a.height,
   "source_asset":a.source_asset,"source_asset_sha256":source_sha,"source_manifest_sha256":manifest_sha,
   "decoder":decoder,"decoder_commit":decoder_commit,"decoder_license":decoder_license,
   "decoder_report_sha256":hashlib.sha256(report_raw).hexdigest(),"decoded_rgba_sha256":rgba_sha,
   "source_dimensions":source_dimensions,"processing":processing,
   "output_sha256":hashlib.sha256(encoded).hexdigest(),"output_bytes":len(encoded)}
  atomic_write(a.output.with_name(a.output.name+".provenance.json"),(json.dumps(metadata,indent=2,sort_keys=True)+"\n").encode())
 except (OSError,UnicodeDecodeError,ValueError,struct.error,json.JSONDecodeError) as exc:
  print(f"SHBE_BAKE_FAIL: {exc}",file=sys.stderr);return 1
 print(f"SHBE_BAKE_PASS file={a.output.name} dimensions={a.width}x{a.height} bytes={len(encoded)} source_sha256={source_sha} output_sha256={hashlib.sha256(encoded).hexdigest()}")
 return 0
if __name__=="__main__": raise SystemExit(main())
