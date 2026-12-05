#!/usr/bin/env python3
"""Standard-library PE32 audit for the pinned Stronghold HD executable."""
from __future__ import annotations
import argparse, hashlib, json, struct, sys
from pathlib import Path

EXPECTED_SHA256 = "90436b1cb5eaf69729cf1db61b1f413f7931f9217515b8617a71b188542be9a0"
EXPECTED_SIZE = 2_787_616
MAX_SECTIONS = 96
MAX_IMPORTS = 4096
MAX_DESCRIPTORS = 1024

class PEError(ValueError):
    pass

def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def fit(total, off, size): return off >= 0 and size >= 0 and off <= total and size <= total - off

class PE32:
    def __init__(self, path: Path):
        self.path = path
        self.data = path.read_bytes()
        self.sha256 = hashlib.sha256(self.data).hexdigest()
        self.parse_headers()

    def parse_headers(self):
        b = self.data
        if len(b) < 64 or b[:2] != b'MZ': raise PEError('invalid DOS header')
        nt = u32(b, 0x3c)
        if not fit(len(b), nt, 24) or b[nt:nt+4] != b'PE\0\0': raise PEError('invalid PE signature')
        coff = nt + 4
        self.machine = u16(b, coff)
        self.section_count = u16(b, coff + 2)
        self.optional_size = u16(b, coff + 16)
        self.characteristics = u16(b, coff + 18)
        if self.machine != 0x14c: raise PEError(f'not i386: machine={self.machine:#x}')
        if not 1 <= self.section_count <= MAX_SECTIONS: raise PEError('invalid section count')
        opt = coff + 20
        if not fit(len(b), opt, self.optional_size) or self.optional_size < 96 or u16(b, opt) != 0x10b:
            raise PEError('not a bounded PE32 optional header')
        self.image_base = u32(b, opt + 28)
        self.entry_rva = u32(b, opt + 16)
        self.section_alignment = u32(b, opt + 32)
        self.file_alignment = u32(b, opt + 36)
        self.size_image = u32(b, opt + 56)
        self.size_headers = u32(b, opt + 60)
        self.subsystem = u16(b, opt + 68)
        n_dirs = u32(b, opt + 92)
        max_dirs = (self.optional_size - 96) // 8
        if n_dirs > max_dirs: raise PEError('data directory count exceeds optional header')
        dirs = []
        for i in range(n_dirs):
            dirs.append((u32(b, opt + 96 + i*8), u32(b, opt + 100 + i*8)))
        def directory(i): return dirs[i] if i < len(dirs) else (0, 0)
        self.import_dir = directory(1)
        self.security_dir = directory(4) # file offset, not RVA
        self.reloc_dir = directory(5)
        self.tls_dir = directory(9)
        self.iat_dir = directory(12)
        self.section_table = opt + self.optional_size
        if not fit(len(b), self.section_table, self.section_count * 40): raise PEError('section table outside file')
        if self.size_headers > len(b) or self.size_headers < self.section_table + self.section_count*40:
            raise PEError('invalid SizeOfHeaders')
        if (not self.section_alignment or self.section_alignment & (self.section_alignment - 1) or
            not self.file_alignment or self.file_alignment & (self.file_alignment - 1) or
            self.file_alignment < 512 or self.file_alignment > 65536 or
            self.size_image == 0 or self.entry_rva >= self.size_image or
            self.size_image % self.section_alignment or
            self.size_headers % self.file_alignment or
            self.image_base + self.size_image > 0x100000000):
            raise PEError('invalid PE32 alignment/image range')
        self.sections = []
        for i in range(self.section_count):
            o = self.section_table + i*40
            name = b[o:o+8].split(b'\0',1)[0].decode('ascii','replace')
            vs, va, rs, ro, ch = u32(b,o+8),u32(b,o+12),u32(b,o+16),u32(b,o+20),u32(b,o+36)
            mapped = max(vs, rs)
            if (not mapped or va % self.section_alignment or
                va + mapped > self.size_image):
                raise PEError(f'invalid virtual section range: {name}')
            if rs and (ro % self.file_alignment or ro < self.size_headers or not fit(len(b),ro,rs)):
                raise PEError(f'invalid raw section range: {name}')
            self.sections.append(dict(name=name,virtual_size=vs,virtual_address=va,raw_size=rs,raw_offset=ro,mapped_size=mapped,characteristics=ch))
        for i,a in enumerate(self.sections):
            for z in self.sections[i+1:]:
                if a['mapped_size'] and z['mapped_size'] and a['virtual_address'] < z['virtual_address']+z['mapped_size'] and z['virtual_address'] < a['virtual_address']+a['mapped_size']:
                    raise PEError(f"overlapping virtual sections: {a['name']} / {z['name']}")
                if a['raw_size'] and z['raw_size'] and a['raw_offset'] < z['raw_offset']+z['raw_size'] and z['raw_offset'] < a['raw_offset']+a['raw_size']:
                    raise PEError(f"overlapping raw sections: {a['name']} / {z['name']}")
        if not any((s['characteristics'] & 0x20000000) and s['virtual_address'] <= self.entry_rva < s['virtual_address']+s['mapped_size'] for s in self.sections):
            raise PEError('entry point is not inside an executable section')

    def rva_to_offset(self, rva, size=1):
        if rva < self.size_headers and fit(self.size_headers, rva, size): return rva
        for s in self.sections:
            lo, hi = s['virtual_address'], s['virtual_address'] + s['mapped_size']
            if lo <= rva and rva + size <= hi:
                delta = rva - lo
                if delta + size > s['raw_size']: raise PEError(f"RVA {rva:#x} lies in zero-fill tail of {s['name']}")
                off = s['raw_offset'] + delta
                if not fit(len(self.data), off, size): raise PEError('RVA maps outside file')
                return off
        raise PEError(f'unmapped RVA {rva:#x}+{size:#x}')

    def read_rva(self, rva, size):
        off = self.rva_to_offset(rva,size)
        return self.data[off:off+size]

    def read_rva_cstr(self, rva, limit=512):
        out = bytearray()
        for i in range(limit):
            ch = self.read_rva(rva+i,1)[0]
            if ch == 0:
                try: return out.decode('ascii')
                except UnicodeDecodeError as e: raise PEError(f'non-ASCII string at RVA {rva:#x}') from e
            if ch < 0x20 or ch > 0x7e: raise PEError(f'non-printable string at RVA {rva:#x}')
            out.append(ch)
        raise PEError(f'unterminated string at RVA {rva:#x}')

    def imports(self):
        rva,size = self.import_dir
        if (rva == 0) != (size == 0): raise PEError('inconsistent import directory')
        if not size: return []
        if size % 20 or size // 20 > MAX_DESCRIPTORS: raise PEError('invalid import descriptor size')
        result=[]; terminated=False
        for d in range(size//20):
            o=self.rva_to_offset(rva+d*20,20)
            oft,ts,fc,nr,ft=struct.unpack_from('<IIIII',self.data,o)
            if not (oft or ts or fc or nr or ft): terminated=True; break
            if not nr or not ft: raise PEError('import descriptor missing Name/FirstThunk')
            module=self.read_rva_cstr(nr,64)
            lookup=oft or ft
            for i in range(MAX_IMPORTS+1):
                slot=lookup+i*4
                thunk=u32(self.data,self.rva_to_offset(slot,4))
                if thunk==0: break
                iat_rva=ft+i*4
                self.rva_to_offset(iat_rva,4)
                if thunk & 0x80000000:
                    if thunk & 0x7fff0000: raise PEError('reserved ordinal thunk bits set')
                    if (thunk & 0xffff) == 0: raise PEError('zero import ordinal')
                    symbol={'ordinal':thunk & 0xffff}
                else:
                    hint=u16(self.data,self.rva_to_offset(thunk,2))
                    symbol={'name':self.read_rva_cstr(thunk+2,128),'hint':hint}
                result.append({'module':module,'iat_rva':iat_rva,**symbol})
                if len(result)>MAX_IMPORTS: raise PEError('import count exceeds limit')
            else: raise PEError('unterminated import thunk array')
        if not terminated: raise PEError('missing import descriptor terminator')
        return result

    def report(self):
        imps=self.imports()
        by_module={}
        for x in imps: by_module.setdefault(x['module'],[]).append(x)
        return {
          'input':{'filename':self.path.name,'size_bytes':len(self.data),'sha256':self.sha256},
          'pe32':{'machine':f'0x{self.machine:04X}','image_base':f'0x{self.image_base:08X}','entry_rva':f'0x{self.entry_rva:08X}','entry_va':f'0x{self.image_base+self.entry_rva:08X}','size_of_image':f'0x{self.size_image:08X}','size_of_headers':f'0x{self.size_headers:08X}','section_alignment':self.section_alignment,'file_alignment':self.file_alignment,'subsystem':self.subsystem,'characteristics':f'0x{self.characteristics:04X}'},
          'directories':{'import':self.import_dir,'iat':self.iat_dir,'base_relocation':self.reloc_dir,'tls':self.tls_dir,'security_file_offset':self.security_dir},
          'sections':self.sections,
          'import_summary':{'dll_count':len(by_module),'symbol_count':len(imps),'named_count':sum('name' in x for x in imps),'ordinal_count':sum('ordinal' in x for x in imps),'by_module':{k:len(v) for k,v in by_module.items()}},
          'imports':imps
        }

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('exe',type=Path)
    ap.add_argument('--json',type=Path)
    ap.add_argument('--verify-known',action='store_true')
    a=ap.parse_args()
    pe=PE32(a.exe); report=pe.report()
    if a.verify_known and (len(pe.data)!=EXPECTED_SIZE or pe.sha256!=EXPECTED_SHA256):
        raise SystemExit(f"wrong Stronghold HD input: size={len(pe.data)} sha256={pe.sha256}")
    if a.json: a.json.write_text(json.dumps(report,indent=2)+'\n')
    s=report['import_summary']
    print(f"PE32 i386 {a.exe.name}: {len(pe.data):,} bytes SHA256={pe.sha256}")
    print(f"ImageBase={pe.image_base:#010x} Entry={pe.image_base+pe.entry_rva:#010x} SizeOfImage={pe.size_image:#x}")
    print(f"Sections={len(pe.sections)} DLLs={s['dll_count']} imports={s['symbol_count']} named={s['named_count']} ordinal={s['ordinal_count']}")
    for module,count in s['by_module'].items(): print(f"  {module}: {count}")
    if a.json: print(f"JSON: {a.json}")

if __name__=='__main__':
    try: main()
    except (OSError, PEError, struct.error) as e:
        print(f"ERROR: {e}",file=sys.stderr); raise SystemExit(1)
