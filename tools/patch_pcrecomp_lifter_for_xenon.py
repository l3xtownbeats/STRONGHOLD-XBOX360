#!/usr/bin/env python3
"""Reproduce the Xenon-safe pcrecomp lifter from the pinned upstream source."""
from __future__ import annotations
import argparse
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "third_party/pcrecomp/tools/lift/lift32_cpu.py"
OUTPUT = ROOT / "third_party/pcrecomp/tools/lift/lift32_cpu_xenon.py"
X87_FPU_METHOD = r"""    def fpu(self, insn):
        m = insn.mnemonic
        ops = insn.operands
        memop = ops[0] if ops and ops[0].type == X86_OP_MEM else None

        def st_index(op):
            name = self.md.reg_name(op.reg) if op.type == X86_OP_REG else ""
            match = re.match(r"st(?:\((\d)\))?", name)
            return int(match.group(1)) if match and match.group(1) else 0

        if m == "fld1":
            return ["(void)stronghold_x87_fld1(c);"]
        if m == "fldz":
            return ["(void)stronghold_x87_fldz(c);"]
        if m == "fldpi":
            return ["(void)stronghold_x87_fldpi(c);"]
        if m == "fnclex":
            return ["stronghold_x87_fnclex(c);"]
        if m == "fninit":
            return ["stronghold_x87_reset(c);"]
        if m in ("fwait", "wait"):
            return ["/* x87 WAIT: guest exceptions are masked by the default control word. */"]
        if m in ("fchs", "fabs"):
            helper = "stronghold_x87_fchs" if m == "fchs" else "stronghold_x87_fabs"
            return [f"(void){helper}(c);"]
        if m == "fxch":
            index = st_index(ops[-1]) if ops else 1
            return [f"(void)stronghold_x87_fxch(c, {index}u);"]
        if m in ("fsqrt", "fsin", "fcos", "fptan", "fpatan", "fprem1"):
            return [f"(void)stronghold_x87_{m}(c);"]

        if m in ("fld",):
            if memop is not None:
                widths = {4: "m32", 8: "m64", 10: "m80"}
                suffix = widths.get(memop.size)
                if suffix is not None:
                    address = self.addr_expr(insn, memop)
                    return [f"(void)stronghold_x87_fld_{suffix}(c, {address});"]
            elif ops and ops[0].type == X86_OP_REG:
                return [f"(void)stronghold_x87_fld_st(c, {st_index(ops[0])}u);"]

        if m == "fild" and memop is not None:
            widths = {2: "m16", 4: "m32", 8: "m64"}
            suffix = widths.get(memop.size)
            if suffix is not None:
                address = self.addr_expr(insn, memop)
                return [f"(void)stronghold_x87_fild_{suffix}(c, {address});"]

        if m in ("fst", "fstp"):
            pop = "true" if m == "fstp" else "false"
            if memop is not None:
                widths = {4: "m32", 8: "m64", 10: "m80"}
                suffix = widths.get(memop.size)
                if suffix is not None:
                    address = self.addr_expr(insn, memop)
                    return [f"(void)stronghold_x87_fst_{suffix}(c, {address}, {pop});"]
            elif ops and ops[0].type == X86_OP_REG:
                return [f"(void)stronghold_x87_fst_st(c, {st_index(ops[0])}u, {pop});"]

        if m == "fistp" and memop is not None:
            widths = {2: "m16", 4: "m32", 8: "m64"}
            suffix = widths.get(memop.size)
            if suffix is not None:
                address = self.addr_expr(insn, memop)
                return [f"(void)stronghold_x87_fistp_{suffix}(c, {address});"]

        if m in ("fcompp", "fucompp"):
            quiet = "true" if m.startswith("fu") else "false"
            return [f"(void)stronghold_x87_fcompp(c, {quiet});"]

        if m in ("fcom", "fcomp", "fucom", "fucomp"):
            pop = 1 if m in ("fcomp", "fucomp") else 0
            quiet = "true" if m.startswith("fu") else "false"
            if memop is not None:
                widths = {4: "m32", 8: "m64"}
                suffix = widths.get(memop.size)
                if suffix is not None:
                    address = self.addr_expr(insn, memop)
                    return [f"(void)stronghold_x87_fcom_{suffix}(c, {address}, {pop}u, {quiet});"]
            elif ops:
                index = st_index(ops[-1])
                return [f"(void)stronghold_x87_fcom_st(c, {index}u, {pop}u, {quiet});"]

        if m in ("fldcw", "fnstcw", "fnstsw") and ops:
            if m == "fldcw" and memop is not None and memop.size == 2:
                return [f"(void)stronghold_x87_fldcw(c, {self.addr_expr(insn, memop)});"]
            if m == "fnstcw" and memop is not None and memop.size == 2:
                return [f"(void)stronghold_x87_fnstcw(c, {self.addr_expr(insn, memop)});"]
            if m == "fnstsw":
                if ops[0].type == X86_OP_REG and self.md.reg_name(ops[0].reg) in ("ax", "eax"):
                    return ["SET16(c->eax, stronghold_x87_fnstsw_ax(c));"]
                if memop is not None and memop.size == 2:
                    return [f"(void)stronghold_x87_fnstsw(c, {self.addr_expr(insn, memop)});"]

        if m == "fimul" and memop is not None and memop.size == 4:
            address = self.addr_expr(insn, memop)
            return [f"(void)stronghold_x87_fimul_m32(c, {address});"]

        arith = {
            "fadd": ("STRONGHOLD_X87_OP_ADD", False, False),
            "faddp": ("STRONGHOLD_X87_OP_ADD", True, False),
            "fmul": ("STRONGHOLD_X87_OP_MUL", False, False),
            "fmulp": ("STRONGHOLD_X87_OP_MUL", True, False),
            "fsub": ("STRONGHOLD_X87_OP_SUB", False, False),
            "fsubr": ("STRONGHOLD_X87_OP_SUBR", False, False),
            "fsubp": ("STRONGHOLD_X87_OP_SUB", True, False),
            "fsubrp": ("STRONGHOLD_X87_OP_SUBR", True, False),
            "fdiv": ("STRONGHOLD_X87_OP_DIV", False, False),
            "fdivr": ("STRONGHOLD_X87_OP_DIVR", False, False),
            "fdivp": ("STRONGHOLD_X87_OP_DIV", True, False),
            "fdivrp": ("STRONGHOLD_X87_OP_DIVR", True, False),
        }
        if m in arith:
            op_name, pop_form, _ = arith[m]
            if memop is not None:
                if pop_form:
                    return [f'RECOMP_TODO(0x{insn.address:08X}u, "unsupported x87 pop memory form: {m}");']
                widths = {4: "m32", 8: "m64"}
                suffix = widths.get(memop.size)
                if suffix is not None:
                    address = self.addr_expr(insn, memop)
                    helper = f"stronghold_x87_arith_{suffix}"
                    return [f"(void){helper}(c, {address}, {op_name});"]
            if len(ops) == 1 and ops[0].type == X86_OP_REG:
                src = st_index(ops[0])
                return [f"(void)stronghold_x87_arith_st(c, 0u, {src}u, {op_name}, {'true' if pop_form else 'false'});"]
            if len(ops) >= 2 and ops[0].type == X86_OP_REG and ops[1].type == X86_OP_REG:
                dest = st_index(ops[0])
                src = st_index(ops[1])
                return [f"(void)stronghold_x87_arith_st(c, {dest}u, {src}u, {op_name}, {'true' if pop_form else 'false'});"]

        return [f'RECOMP_TODO(0x{insn.address:08X}u, "unsupported x87: {m} {insn.op_str}");']
"""


REPLACEMENTS = (
    ('        if m.startswith("prefetch"):', '        if m == "cpuid":\n            return ["{ uint32_t _leaf = c->eax; if (_leaf == 0u) { c->eax = 1u; c->ebx = 0x756E6547u; c->edx = 0x49656E69u; c->ecx = 0x6C65746Eu; } else if (_leaf == 1u) { c->eax = 0x000006F2u; c->ebx = 0u; c->ecx = 0u; c->edx = 0x06008001u; } else { c->eax = 0u; c->ebx = 0u; c->ecx = 0u; c->edx = 0u; } }"]\n\n        if m == "sti":\n            return ["c->eflags |= STRONGHOLD_X86_IF;"]\n        if m == "cli":\n            return ["c->eflags &= ~STRONGHOLD_X86_IF;"]\n\n        if m.startswith("prefetch"):'),
    ("        if parts[0] in REP_PREFIXES or parts[0] in STRING_OPS:\n            rep = parts[0] if len(parts) > 1 else None\n            base = parts[1] if rep else parts[0]\n            esz = {\"b\":1,\"w\":2,\"d\":4}[base[-1]]\n            wfn = {1:\"wr8\",2:\"wr16\",4:\"wr32\"}[esz]; rfn = {1:\"rd8\",2:\"rd16\",4:\"rd32\"}[esz]\n            areg = {1:\"R8L(c->eax)\",2:\"R16(c->eax)\",4:\"c->eax\"}[esz]\n            if base.startswith(\"stos\"): body = f\"{wfn}(c, c->edi, {areg}); c->edi += {esz};\"\n            elif base.startswith(\"movs\"): body = f\"{wfn}(c, c->edi, {rfn}(c, c->esi)); c->esi += {esz}; c->edi += {esz};\"\n            elif base.startswith(\"lods\"): body = f\"{('SET8L(c->eax,'+rfn+'(c,c->esi))') if esz==1 else (('SET16(c->eax,'+rfn+'(c,c->esi))') if esz==2 else 'c->eax = '+rfn+'(c,c->esi)')}; c->esi += {esz};\"\n            elif base.startswith(\"scas\"):\n                cmp = f\"flags_sub(c, {areg}, {rfn}(c, c->edi), {esz}); c->edi += {esz};\"\n                if rep in (\"repe\",\"repz\"):  return [f\"while (c->ecx) {{ c->ecx--; {cmp} if (!c->zf) break; }}\"]\n                if rep in (\"repne\",\"repnz\"):return [f\"while (c->ecx) {{ c->ecx--; {cmp} if (c->zf) break; }}\"]\n                return [cmp]\n            elif base.startswith(\"cmps\"):\n                cmp = f\"flags_sub(c, {rfn}(c, c->esi), {rfn}(c, c->edi), {esz}); c->esi += {esz}; c->edi += {esz};\"\n                if rep in (\"repe\",\"repz\"):  return [f\"while (c->ecx) {{ c->ecx--; {cmp} if (!c->zf) break; }}\"]\n                if rep in (\"repne\",\"repnz\"):return [f\"while (c->ecx) {{ c->ecx--; {cmp} if (c->zf) break; }}\"]\n                return [cmp]\n            else:\n                return [_todo(ea, f\"string {m} {insn.op_str}\")]\n            if rep: return [f\"while (c->ecx) {{ {body} c->ecx--; }}\"]\n            return [body]\n",
     "        if parts[0] in REP_PREFIXES or parts[0] in STRING_OPS:\n            rep = parts[0] if len(parts) > 1 else None\n            base = parts[1] if rep else parts[0]\n            esz = {\"b\":1,\"w\":2,\"d\":4}[base[-1]]\n            wfn = {1:\"wr8\",2:\"wr16\",4:\"wr32\"}[esz]; rfn = {1:\"rd8\",2:\"rd16\",4:\"rd32\"}[esz]\n            areg = {1:\"R8L(c->eax)\",2:\"R16(c->eax)\",4:\"c->eax\"}[esz]\n            if base.startswith(\"stos\"): body = f\"{wfn}(c, c->edi, {areg}); c->edi += {esz};\"\n            elif base.startswith(\"movs\"): body = f\"{wfn}(c, c->edi, {rfn}(c, c->esi)); c->esi += {esz}; c->edi += {esz};\"\n            elif base.startswith(\"lods\"): body = f\"{('SET8L(c->eax,'+rfn+'(c->esi))') if esz==1 else (('SET16(c->eax,'+rfn+'(c->esi))') if esz==2 else 'c->eax = '+rfn+'(c,c->esi)')}; c->esi += {esz};\"\n            elif base.startswith(\"scas\"):\n                cmp = f\"flags_sub(c, {areg}, {rfn}(c, c->edi), {esz}); c->edi += {esz};\"\n                if rep in (\"repe\",\"repz\"):  return [f\"while (c->ecx) {{ c->ecx--; {cmp} if (!c->zf) break; }}\"]\n                if rep in (\"repne\",\"repnz\"):return [f\"while (c->ecx) {{ c->ecx--; {cmp} if (c->zf) break; }}\"]\n                return [cmp]\n            elif base.startswith(\"cmps\"):\n                cmp = f\"flags_sub(c, {rfn}(c, c->esi), {rfn}(c, c->edi), {esz}); c->esi += {esz}; c->edi += {esz};\"\n                if rep in (\"repe\",\"repz\"):  return [f\"while (c->ecx) {{ c->ecx--; {cmp} if (!c->zf) break; }}\"]\n                if rep in (\"repne\",\"repnz\"):return [f\"while (c->ecx) {{ c->ecx--; {cmp} if (c->zf) break; }}\"]\n                return [cmp]\n            else:\n                return [_todo(ea, f\"string {m} {insn.op_str}\")]\n            if rep: return [f\"while (c->ecx) {{ {body} c->ecx--; }}\"]\n            return [body]\n"),
    ('    def fpu(self, insn):\n', X87_FPU_METHOD.rstrip("\n")),
    ('#include "cpu.h"', '#include "recomp_pcrecomp_abi_guestmem.h"'),
    ('        if m == "ret":\n            n = (ops[0].imm if ops and ops[0].type == X86_OP_IMM else 0)\n            return [f"c->esp += {4 + n}; return;"]\n',
     '        if m == "ret":\n            n = (ops[0].imm if ops and ops[0].type == X86_OP_IMM else 0)\n            return [f"{{ c->eip = 0x{ea:08X}u; uint32_t _return_va = pop32(c); if (c->exception_code != 0u) return; c->esp += {n}; c->eip = _return_va; return; }}"]\n'),
    ('f"rd8({a})"', 'f"rd8(c, {a})"'),
    ('f"rd16({a})"', 'f"rd16(c, {a})"'),
    ('f"rd32({a})"', 'f"rd32(c, {a})"'),
    ('f"wr8({a}, {val});"', 'f"wr8(c, {a}, {val});"'),
    ('f"wr16({a}, {val});"', 'f"wr16(c, {a}, {val});"'),
    ('f"wr32({a}, {val});"', 'f"wr32(c, {a}, {val});"'),
    ('atomic_xadd32(%s, %s)', 'atomic_xadd32(c, %s, %s)'),
    ('atomic_xadd32({a}, _v)', 'atomic_xadd32(c, {a}, _v)'),
    ('atomic_cmpxchg32({a}, c->eax, {self.src(insn,s)})',
     'atomic_cmpxchg32(c, {a}, c->eax, {self.src(insn,s)})'),
    ('rd32({addr})', 'rd32(c, {addr})'),
    ('c->%s = rd16(_a + %d); }', 'c->%s = rd16(c, _a + %d); }'),
    ('"rd%d(_a)" % (sz * 8)', '"rd%d(c, _a)" % (sz * 8)'),
    ('f"rdf80({a})"', 'f"rdf80(c, {a})"'),
    ('f"rdf32({a})"', 'f"rdf32(c, {a})"'),
    ('f"rdf64({a})"', 'f"rdf64(c, {a})"'),
    ('f"rdi16({a})"', 'f"rdi16(c, {a})"'),
    ('f"rdi32({a})"', 'f"rdi32(c, {a})"'),
    ('f"rdi64({a})"', 'f"rdi64(c, {a})"'),
    ('f"{st}({a}, *fst(c, 0)){pop}"',
     'f"{st}(c, {a}, *fst(c, 0)){pop}"'),
    ('f"{st}({self.addr_expr(insn, d)}, {rd_(insn, s)});"',
     'f"{st}(c, {self.addr_expr(insn, d)}, {rd_(insn, s)});"'),
    ('f"rdss({self.addr_expr(insn, op)})"',
     'f"rdss(c, {self.addr_expr(insn, op)})"'),
    ('f"rdsd({self.addr_expr(insn, op)})"',
     'f"rdsd(c, {self.addr_expr(insn, op)})"'),
    ('f"rdxm({self.addr_expr(insn, op)})"',
     'f"rdxm(c, {self.addr_expr(insn, op)})"'),
    ('f"rdxm({self.addr_expr(insn, s)}).u64[0];"',
     'f"rdxm(c, {self.addr_expr(insn, s)}).u64[0];"'),
    ('f"wrsd({self.addr_expr(insn, d)}, c->xmm[{self._xi(s)}].f64[0]);"',
     'f"wrsd(c, {self.addr_expr(insn, d)}, c->xmm[{self._xi(s)}].f64[0]);"'),
    ('f"wrxm({self.addr_expr(insn, d)}, c->xmm[{self._xi(s)}]);"',
     'f"wrxm(c, {self.addr_expr(insn, d)}, c->xmm[{self._xi(s)}]);"'),
    ('f" rd64({self.addr_expr(insn, s)});"',
     'f" rd64(c, {self.addr_expr(insn, s)});"'),
    ('f"wr64({self.addr_expr(insn, d)},"',
     'f"wr64(c, {self.addr_expr(insn, d)},"'),
    ('f" float _a = rdf32(_p), _b = rdf32(_p + 4u);"',
     'f" float _a = rdf32(c, _p), _b = rdf32(c, _p + 4u);"'),
    ('            for line in self.translate(ins, labels):\n                out.append(f"    {line:<60} /* {ins.address:08X}: {ins.mnemonic} {ins.op_str} */")\n',
     '            ins_text = ins.mnemonic\n            if ins.op_str:\n                ins_text += f" {ins.op_str}"\n            for line in self.translate(ins, labels):\n                out.append(f"    {line:<60} /* {ins.address:08X}: {ins_text} */")\n            out.append("    if (c->exception_code != 0u) return;")\n'),
)

def build():
    if not SOURCE.is_file():
        raise SystemExit(f"missing pinned upstream lifter: {SOURCE}")
    text = SOURCE.read_text(encoding="utf-8")

    # Normalize the upstream string-op block as one exact, deterministic unit.
    # Upstream recently changed helper calls back to CPU-less signatures; the
    # Xenon runtime requires every guest-memory access to carry CPU context.
    start = text.find("        # string ops (")
    end = text.find("\n        # stack\n", start)
    if start < 0 or end < 0:
        raise SystemExit("pcrecomp source drift: string-op block anchors missing")
    string_ops = """        # string ops (assume DF=0 / forward; rep prefix loops on ECX)
        parts = m.split()
        # F3/F2 on a non-string instruction is a hint, e.g. repz ret.
        if parts[0] in REP_PREFIXES and len(parts) > 1 and parts[1] not in STRING_OPS:
            m = parts[1]
            parts = [m]
        if parts[0] in REP_PREFIXES or parts[0] in STRING_OPS:
            rep = parts[0] if len(parts) > 1 else None
            base = parts[1] if rep else parts[0]
            esz = {"b":1,"w":2,"d":4}[base[-1]]
            wfn = {1:"wr8",2:"wr16",4:"wr32"}[esz]
            rfn = {1:"rd8",2:"rd16",4:"rd32"}[esz]
            areg = {1:"R8L(c->eax)",2:"R16(c->eax)",4:"c->eax"}[esz]
            if base.startswith("stos"):
                body = f"{wfn}(c, c->edi, {areg}); c->edi += {esz};"
            elif base.startswith("movs"):
                body = f"{wfn}(c, c->edi, {rfn}(c, c->esi)); c->esi += {esz}; c->edi += {esz};"
            elif base.startswith("lods"):
                value = f"{rfn}(c, c->esi)"
                if esz == 1:
                    body = f"SET8L(c->eax, {value}); c->esi += {esz};"
                elif esz == 2:
                    body = f"SET16(c->eax, {value}); c->esi += {esz};"
                else:
                    body = f"c->eax = {value}; c->esi += {esz};"
            elif base.startswith("scas"):
                cmp = f"flags_sub(c, {areg}, {rfn}(c, c->edi), {esz}); c->edi += {esz};"
                if rep in ("repe","repz"): return [f"while (c->ecx) {{ c->ecx--; {cmp} if (!c->zf) break; }}"]
                if rep in ("repne","repnz"): return [f"while (c->ecx) {{ c->ecx--; {cmp} if (c->zf) break; }}"]
                return [cmp]
            elif base == "insb":
                body = "do { if (!stronghold_x86_insb(c)) { return; } c->edi += 1u; } while (0);"
            elif base.startswith("cmps"):
                cmp = f"flags_sub(c, {rfn}(c, c->esi), {rfn}(c, c->edi), {esz}); c->esi += {esz}; c->edi += {esz};"
                if rep in ("repe","repz"): return [f"while (c->ecx) {{ c->ecx--; {cmp} if (!c->zf) break; }}"]
                if rep in ("repne","repnz"): return [f"while (c->ecx) {{ c->ecx--; {cmp} if (c->zf) break; }}"]
                return [cmp]
            else:
                return [_todo(ea, f"string {m} {insn.op_str}")]
            if rep: return [f"while (c->ecx) {{ {body} c->ecx--; }}"]
            return [body]
"""
    text = text[:start] + string_ops + text[end:]

    # Replace the entire upstream x87 method, not just its def line. Replacing
    # only the line leaves the old double-based implementation unreachable
    # below the new raw-80 method, making the generated file differ from the
    # reproducible patch and obscuring which implementation is authoritative.
    fpu_start = text.find("    def fpu(self, insn):")
    fpu_end = text.find("\n    # ---- SSE ----", fpu_start)
    if fpu_start < 0 or fpu_end < 0:
        raise SystemExit("pcrecomp source drift: x87 method anchors missing")
    # Preserve the separator before the following SSE class methods.
    # Dropping fpu_end's leading newline made generated output sensitive to
    # whether the replacement literal itself ended with a newline; on one
    # generator revision it joined the final x87 return with the next method's
    # first statement and produced an invalid Python module.
    text = (
        text[:fpu_start]
        + X87_FPU_METHOD.rstrip("\r\n")
        + "\n"
        + text[fpu_end:]
    )

    # Inject STI/CLI at the unique control-flow dispatch point after all
    # upstream method rewrites. This avoids dependence on the prefetch layout
    # of the pinned upstream source.
    control_anchor = '        # control flow\n        if m in ("jmp", "call")'
    if control_anchor not in text:
        raise SystemExit("pcrecomp source drift: control-flow anchor missing")
    control_insert = (
        '        # CPUID exposes only the guest x86 feature subset implemented here.\n'
        '        if m == "cpuid":\n'
        '            return ["{ uint32_t _leaf = c->eax; if (_leaf == 0u) { c->eax = 1u; c->ebx = 0x756E6547u; c->edx = 0x49656E69u; c->ecx = 0x6C65746Eu; } else if (_leaf == 1u) { c->eax = 0x000006F2u; c->ebx = 0u; c->ecx = 0u; c->edx = 0x06008001u; } else { c->eax = 0u; c->ebx = 0u; c->ecx = 0u; c->edx = 0u; } }"]\n'
        '        # x86 interrupt-enable flag instructions.\n'
        '        if m == "sti":\n'
        '            return ["c->eflags |= STRONGHOLD_X86_IF;"]\n'
        '        if m == "cli":\n'
        '            return ["c->eflags &= ~STRONGHOLD_X86_IF;"]\n'
        '\n'
        '        # control flow\n'
        '        if m in ("jmp", "call")'
    )
    text = text.replace(control_anchor, control_insert, 1)

    # Track exact guest instruction addresses through the FLS capability
    # resolver, pointer-transform helpers, indirect FlsAlloc fallback thunk,
    # CRT PTD initializer, and EH3 prolog/epilog/handler.
    # All other lifted functions retain the no-extra-EIP-write fast path.
    eip_trace_anchor = (
        '        for ins in insns:\n'
        '            if ins.address in labels:\n'
        '                out.append(f"L_{ins.address:08X}:")\n'
        '            for line in self.translate(ins, labels):'
    )
    eip_trace_insert = (
        '        for ins in insns:\n'
        '            if ins.address in labels:\n'
        '                out.append(f"L_{ins.address:08X}:")\n'
        '            if start in (0x00460D20, 0x00530960, 0x0047D010, 0x00533FA0, 0x00464600, 0x00462F00, 0x00464520, 0x00462D30, 0x00535701, 0x00534E0D, 0x0053490A, 0x00459EC0, 0x00460400, 0x005345F2, 0x00534095, 0x00536003, 0x00539E35, 0x0053ED90, 0x0053EE07, 0x0053EE75, 0x0053EFAC, 0x0053F15C, 0x0053F384, 0x0053F3C9, 0x0053F3E0, 0x0053F6DE, 0x0053F7A1, 0x00540885, 0x005406E5, 0x005380F5, 0x00542706, 0x00542A3C, 0x00543195, 0x00544CEC):\n'
        '                out.append(f"    c->eip = 0x{ins.address:08X}u;")\n'
        '            for line in self.translate(ins, labels):'
    )
    if text.count(eip_trace_anchor) != 1:
        raise SystemExit("pcrecomp source drift: EH3 EIP trace anchor missing or ambiguous")
    text = text.replace(eip_trace_anchor, eip_trace_insert, 1)

    # Recover intra-function jump-table blocks that a linear sweep can miss
    # when inline table bytes overlap the code interval. These are local basic
    # blocks, not independent guest functions: emit them as C labels in the
    # owning function so their real epilogues execute before returning.
    block_recovery_anchor = (
        '        out = []\n'
        '        out.append(f"void L_{start:08X}(CPU *c)")\n'
    )
    block_recovery_insert = r"""        # A linear sweep can mistake inline jump tables for instructions.
        # Decode real switch targets inside this function independently.
        recovered_blocks = {}
        recovered_instruction_starts = set()
        recovered_fallthrough = {}
        pending_blocks = []
        pending_seen = set()

        def queue_internal_block(target):
            target = int(target) & 0xFFFFFFFF
            if (start <= target < end and target not in insn_addrs
                    and target not in recovered_instruction_starts
                    and target not in pending_seen):
                pending_seen.add(target)
                pending_blocks.append(target)

        for _targets in self.jumptables.values():
            for _target in _targets:
                if start <= _target < end:
                    labels.add(_target)
                    queue_internal_block(_target)

        recovered_instruction_count = 0
        while pending_blocks:
            if len(recovered_blocks) >= 2048:
                raise RuntimeError(
                    f"internal block recovery limit exceeded at 0x{start:08X}")
            block_start = pending_blocks.pop()
            if (block_start in insn_addrs
                    or block_start in recovered_instruction_starts):
                continue
            try:
                block_bytes = self.read_va(block_start, end - block_start)
            except Exception as exc:
                raise RuntimeError(
                    f"cannot read internal block 0x{block_start:08X}") from exc
            if not block_bytes:
                raise RuntimeError(
                    f"empty internal block at 0x{block_start:08X}")

            block_insns = []
            block_terminated = False
            for block_ins in self.md.disasm(block_bytes, block_start):
                if (block_ins.address < block_start
                        or block_ins.address + block_ins.size > end):
                    break
                if (block_ins.address != block_start
                        and (block_ins.address in insn_addrs
                             or block_ins.address in recovered_instruction_starts)):
                    recovered_fallthrough[block_start] = block_ins.address
                    labels.add(block_ins.address)
                    block_terminated = True
                    break

                block_insns.append(block_ins)
                recovered_instruction_starts.add(block_ins.address)
                recovered_instruction_count += 1
                if recovered_instruction_count > 32768:
                    raise RuntimeError(
                        f"internal instruction recovery limit exceeded at 0x{start:08X}")

                mnemonic = block_ins.mnemonic.split()[-1]
                operands = block_ins.operands
                if mnemonic in ("ret", "retn", "retf", "iret", "iretd",
                                "hlt", "int3", "ud2"):
                    block_terminated = True
                    break

                if mnemonic == "jmp":
                    if operands:
                        operand = operands[0]
                        if operand.type == X86_OP_IMM:
                            target = int(operand.imm) & 0xFFFFFFFF
                            if start <= target < end:
                                labels.add(target)
                                queue_internal_block(target)
                        elif operand.type == X86_OP_MEM:
                            table_va = operand.mem.disp & 0xFFFFFFFF
                            if (operand.mem.index and operand.mem.scale == 4
                                    and self.in_image(table_va)):
                                targets = self.resolve_jumptable(table_va)
                                if targets:
                                    self.jumptables[block_ins.address] = targets
                                    for target in targets:
                                        if start <= target < end:
                                            labels.add(target)
                                            queue_internal_block(target)
                    block_terminated = True
                    break

                if (mnemonic.startswith("j")
                        or mnemonic in ("loop", "loopne", "loope",
                                        "loopz", "loopnz")):
                    for operand in operands:
                        if operand.type == X86_OP_IMM:
                            target = int(operand.imm) & 0xFFFFFFFF
                            if start <= target < end:
                                labels.add(target)
                                queue_internal_block(target)

            if not block_insns:
                raise RuntimeError(
                    f"cannot decode internal block at 0x{block_start:08X}")
            recovered_blocks[block_start] = block_insns
            labels.add(block_start)

            if not block_terminated:
                next_address = block_insns[-1].address + block_insns[-1].size
                if next_address >= end:
                    raise RuntimeError(
                        f"internal block falls out of function 0x{start:08X} "
                        f"from 0x{block_start:08X}")
                recovered_fallthrough[block_start] = next_address
                labels.add(next_address)
                queue_internal_block(next_address)

"""
    if block_recovery_anchor not in text or text.count(block_recovery_anchor) != 1:
        raise SystemExit("pcrecomp source drift: local jump-table block anchor missing or ambiguous")
    text = text.replace(
        block_recovery_anchor,
        block_recovery_insert + block_recovery_anchor,
        1,
    )

    recovered_emit_anchor = (
        '        # A body whose last instruction is not a transfer falls THROUGH into\n'
    )
    recovered_emit_insert = r"""        # Emit recovered local blocks after the linear sweep. Keeping their
        # labels separate also handles legal x86 overlapping code/data views.
        for block_start in sorted(recovered_blocks):
            out.append(f"L_{block_start:08X}:")
            for block_ins in recovered_blocks[block_start]:
                if block_ins.address in labels and block_ins.address != block_start:
                    out.append(f"L_{block_ins.address:08X}:")
                if start in (0x00460D20, 0x00530960, 0x0047D010, 0x00533FA0,
                             0x00464600, 0x00462F00, 0x00464520, 0x00462D30,
                             0x00535701, 0x00534E0D, 0x0053490A, 0x00459EC0,
                             0x00460400, 0x005345F2, 0x00534095, 0x00536003,
                             0x00539E35, 0x0053ED90, 0x0053EE07, 0x0053EE75,
                             0x0053EFAC, 0x0053F15C, 0x0053F384, 0x0053F3C9,
                             0x0053F3E0, 0x0053F6DE, 0x0053F7A1, 0x00540885,
                             0x005406E5, 0x005380F5, 0x00542706, 0x00542A3C,
                             0x00543195, 0x00544CEC, 0x00536990):
                    out.append(f"    c->eip = 0x{block_ins.address:08X}u;")
                block_ins_text = block_ins.mnemonic
                if block_ins.op_str:
                    block_ins_text += f" {block_ins.op_str}"
                for line in self.translate(block_ins, labels):
                    out.append(
                        f"    {line:<60} /* {block_ins.address:08X}: "
                        f"{block_ins_text} */")
                out.append("    if (c->exception_code != 0u) return;")
            fallthrough = recovered_fallthrough.get(block_start)
            if fallthrough is not None:
                out.append(f"    goto L_{fallthrough:08X};")

"""
    if recovered_emit_anchor not in text or text.count(recovered_emit_anchor) != 1:
        raise SystemExit("pcrecomp source drift: recovered block emit anchor missing or ambiguous")
    text = text.replace(
        recovered_emit_anchor,
        recovered_emit_insert + recovered_emit_anchor,
        1,
    )


    # Final generated-output invariants: these are checked before the file is
    # written, so a change in upstream source cannot silently drop a fix.
    required_patterns = {
        "fimul": "stronghold_x87_fimul_m32",
        "sti": "c->eflags |= STRONGHOLD_X86_IF",
        "cli": "c->eflags &= ~STRONGHOLD_X86_IF",
        "cpuid": "if m == \"cpuid\":",
        "sse_128bit_moves": "if m in SSE_MOV128:",
        "insb": "do { if (!stronghold_x86_insb(c)) { return; } c->edi += 1u; } while (0);",
        "fault_path_instruction_eip": "if start in (0x00460D20, 0x00530960, 0x0047D010, 0x00533FA0, 0x00464600, 0x00462F00, 0x00464520, 0x00462D30, 0x00535701, 0x00534E0D, 0x0053490A, 0x00459EC0, 0x00460400, 0x005345F2, 0x00534095, 0x00536003, 0x00539E35, 0x0053ED90, 0x0053EE07, 0x0053EE75, 0x0053EFAC, 0x0053F15C, 0x0053F384, 0x0053F3C9, 0x0053F3E0, 0x0053F6DE, 0x0053F7A1, 0x00540885, 0x005406E5, 0x005380F5, 0x00542706, 0x00542A3C, 0x00543195, 0x00544CEC)",
        "eh3_instruction_eip_emit": 'out.append(f"    c->eip = 0x{ins.address:08X}u;")',
        "internal_jump_table_block_recovery": "recovered_blocks = {}",
        "internal_jump_table_block_dispatch": "queue_internal_block(target)",
        "internal_jump_table_block_local_labels": 'out.append(f"L_{block_start:08X}:")',
    }
    missing = [name for name, needle in required_patterns.items() if needle not in text]
    if missing:
        raise SystemExit("FINAL_LIFTER_GENERATION_FAIL:" + ",".join(missing))
    sse_start = text.find("    def sse(self, insn):")
    if sse_start < 0 or "unsupported SSE/MMX" in text[sse_start:sse_start + 180]:
        raise SystemExit("FINAL_LIFTER_GENERATION_FAIL:sse_path_is_disabled")

    # REPLACEMENTS[1] is the obsolete string-op block and REPLACEMENTS[2]
    # is the old x87 method; both were replaced structurally above and MUST
    # be excluded from this loop. Reapplying REPLACEMENTS[2] matched the new
    # method's own definition and duplicated its body, yielding invalid Python.
    obsolete_x87_double_helpers = (
        "rdf80(", "rdf32(", "rdf64(", "rdi16(", "rdi32(", "rdi64(",
        "fst(c", "rdss(", "rdsd(", "rdxm(", "wrsd(", "wrxm(",
        " rd64(", "wr64(", "float _a = rdf32(",
    )
    for old, new in REPLACEMENTS[3:]:
        if old not in text:
            # Some anchors belonged only to the replaced double-based x87
            # implementation. Keep the full SSE translator enabled and patch
            # any matching guest-memory helpers in its remaining method body.
            if any(token in old for token in obsolete_x87_double_helpers):
                continue
            raise SystemExit(f"pcrecomp source drift: patch anchor missing: {old}")
        text = text.replace(old, new)
    if text.count("    def fpu(self, insn):") != 1:
        raise SystemExit("pcrecomp source invariant failed: expected exactly one x87 method")
    if text.count("    def sse(self, insn):") != 1:
        raise SystemExit("pcrecomp source invariant failed: expected exactly one SSE method")

    # Parse the generated source before it is written. Pattern checks alone
    # cannot catch accidental token joining or indentation errors.
    try:
        compile(text, str(OUTPUT), "exec")
    except SyntaxError as exc:
        source_lines = text.splitlines()
        first = max(1, (exc.lineno or 1) - 4)
        last = min(len(source_lines), (exc.lineno or 1) + 4)
        context = "\\n".join(
            f"{number}: {source_lines[number - 1]!r}"
            for number in range(first, last + 1)
        )
        raise SystemExit(
            f"pcrecomp Xenon lifter generation produced invalid Python: "
            f"{exc.msg} at line {exc.lineno}, offset {exc.offset}\\n{context}"
        ) from exc
    return text

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    generated = build()
    if args.check:
        if not OUTPUT.is_file() or OUTPUT.read_text(encoding="utf-8") != generated:
            raise SystemExit("Xenon lifter is stale; rerun without --check")
        print("pcrecomp Xenon lifter patch: PASS")
        return 0
    OUTPUT.write_text(generated, encoding="utf-8")
    print(f"wrote {OUTPUT.relative_to(ROOT)}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
