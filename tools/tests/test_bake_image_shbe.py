#!/usr/bin/env python3
from __future__ import annotations
import hashlib,json,subprocess,sys,tempfile,zlib
from pathlib import Path
script=Path("tools/bake/rgba8_image_shbe.py").resolve()
def run(args): return subprocess.run([sys.executable,str(script),*args],capture_output=True,text=True)
with tempfile.TemporaryDirectory() as td:
 root=Path(td);(root/"data/gfx").mkdir(parents=True);source=b"unit-test-only input bytes"
 (root/"data/gfx/logo1.tgx").write_bytes(source);sha=hashlib.sha256(source).hexdigest()
 manifest=f"{sha}  data/gfx/logo1.tgx\n".encode();(root/"SHA256SUMS.txt").write_bytes(manifest);msha=hashlib.sha256(manifest).hexdigest()
 rgba=bytes([255,0,0,255,0,255,0,255]);rp=root/"logo.rgba";rp.write_bytes(rgba);out=root/"out/logo.shbe"
 report={"source_asset":"data/gfx/logo1.tgx","source_asset_sha256":sha,"decoded_rgba_sha256":hashlib.sha256(rgba).hexdigest(),
  "decoder":"unit-test-fixture","decoder_commit":"a"*40,"decoder_license":"MIT","width":2,"height":1}
 report_path=root/"decode-report.json";report_path.write_text(json.dumps(report))
 args=["--source-root",str(root),"--manifest",str(root/"SHA256SUMS.txt"),"--manifest-sha256",msha,
 "--source-asset","data/gfx/logo1.tgx","--rgba",str(rp),"--decode-report",str(report_path),
 "--width","2","--height","1","--output",str(out)]
 result=run(args);assert result.returncode==0,result.stderr
 encoded=out.read_bytes();assert encoded[:4]==b"SHBE" and len(encoded)==32
 assert int.from_bytes(encoded[8:12],"big")==2
 assert int.from_bytes(encoded[12:16],"big")==zlib.crc32(encoded[16:])&0xFFFFFFFF
 meta=json.loads(out.with_name(out.name+".provenance.json").read_text())
 assert meta["source_asset_sha256"]==sha and meta["source_manifest_sha256"]==msha
 assert meta["decoder_commit"]=="a"*40 and meta["decoded_rgba_sha256"]==hashlib.sha256(rgba).hexdigest()
 bad=args.copy();bad[bad.index("--manifest-sha256")+1]="0"*64;bad[bad.index("--output")+1]=str(root/"out/bad.shbe")
 result=run(bad);assert result.returncode==1 and "manifest digest mismatch" in result.stderr
 (root/"data/gfx/logo1.tgx").write_bytes(b"tampered");bad=args.copy();bad[bad.index("--output")+1]=str(root/"out/tampered.shbe")
 result=run(bad);assert result.returncode==1 and "source asset SHA-256 mismatch" in result.stderr
 bad=args.copy();bad[bad.index("--source-asset")+1]="../logo.rgba";bad[bad.index("--output")+1]=str(root/"out/traversal.shbe")
 result=run(bad);assert result.returncode==1 and "traversal-free" in result.stderr
 bad=args.copy();bad[bad.index("--decode-report")+1]=str(root/"missing-report.json");bad[bad.index("--output")+1]=str(root/"out/no-report.shbe")
 result=run(bad);assert result.returncode==1
 (root/"data/gfx/logo1.tgx").write_bytes(source)
    # A syntactically valid but wrong JSON shape is rejected cleanly.
    with tempfile.TemporaryDirectory() as extra:
        malformed_report = Path(extra) / "report.json"
        malformed_report.write_text("[]")
        malformed = args.copy()
        malformed[malformed.index("--decode-report") + 1] = str(malformed_report)
        malformed[malformed.index("--output") + 1] = str(Path(extra) / "bad-shape.shbe")
        failed = run(malformed)
        assert failed.returncode == 1 and "JSON object" in failed.stderr
    
        wrong_dimensions = report.copy()
        wrong_dimensions["width"] = 3
        malformed_report.write_text(json.dumps(wrong_dimensions))
        failed = run(malformed)
        assert failed.returncode == 1 and "dimensions" in failed.stderr
    
print("PASS: SHBE bake binds original source, decoder report and manifest digests")
