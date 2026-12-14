#!/usr/bin/env python3
"""A near miss's score with code shifts normalised away (ROADMAP W7).

usage:
  PYTHONPATH=. python tools/shift_score.py [--va 0xVA ...] [--json] [--out DIR]

The census's strict score compares bytes in place, so one extra instruction
early in a function shifts every byte after it and every branch displacement
across it: a function that gains retail's shape and grows by a byte can lose
most of its strict score. This score measures the same function with the
shifts taken out.

1. Candidate (the /Z7 compile of the row's canonical unit, from
   tools/layout_report.py under work/layout/objects/) and retail are
   disassembled and aligned on their instruction text with absolute
   addresses and call targets masked, registers and frame offsets kept
   (difflib).
   The candidate's relocated fields (0 in the object) are masked like
   retail's addresses, and the switch tables after the code are left out of
   both sides.
2. An aligned pair counts when its text is equal and, for a relative jump,
   its target is the instruction aligned with retail's target (the
   displacement itself is ignored, which is the shift).
3. score = retail bytes of the counted pairs / retail bytes. A pair that
   differs only in a frame offset or a register does not count: this score
   only removes shifts, so it sits between the census's strict score and
   its masked one.

Rows: --va, or every registry row with a diagnosis (config/functions.json).
The report lists each row's strict census score, the shift-normalised score
and their difference, largest first: the rows a code shift hides most.
"""
from __future__ import annotations

import argparse
import difflib
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))

from frame_layout import disassemble  # noqa: E402

JUMP_RE = re.compile(r'^0x[0-9a-f]+$')


def text(ins, relocated: bool = False) -> str:
    """Instruction text with call targets, jump targets and absolute addresses masked.

    ``relocated``: the candidate's bytes hold a relocation here, whose field is
    0 in the object (``[0]``, ``[eax*4]``, ``push 0``); retail's holds the
    address, which the >= 5-hex-digit rule masks as G.
    """
    op = ins.op_str
    if ins.mnemonic == 'call':
        op = 'X'
    elif ins.mnemonic.startswith('j') or ins.mnemonic.startswith('loop'):
        op = 'T' if JUMP_RE.match(op) else op
    op = re.sub(r'\b0x[0-9a-f]{5,}\b', 'G', op)
    if relocated:
        op = op.replace('[0]', '[G]')
        if ins.mnemonic != 'lea' and 'G' not in op:
            # a register-only address whose displacement is the relocation: [eax*4] -> [eax*4 + G]
            op = re.sub(r'\[([a-z]{2,3}(?:\*\d)?(?: \+ [a-z]{2,3}(?:\*\d)?)?)\]', r'[\1 + G]', op)
        op = re.sub(r'(?<![\w\[])0(?![\w\]])', 'G', op)
    return f'{ins.mnemonic} {op}'


def code_end(retail, retail_size: int) -> int:
    """Bytes of retail code before its first switch table (``[reg*4 + table]`` inside the function)."""
    lo = retail[0].address if retail else 0
    end = lo + retail_size
    cut = end
    for ins in retail:
        for m in re.finditer(r'\*4 \+ (0x[0-9a-f]+)\]', ins.op_str):
            t = int(m.group(1), 16)
            if lo < t < cut:
                cut = t
    return cut - lo


def score(cand, retail, cand_relocs: set[int] | None = None, table_bytes: int = 0) -> dict:
    """``cand_relocs``: candidate byte offsets that a relocation covers; ``table_bytes``:
    trailing switch-table bytes, left out of both sides."""
    cand_relocs = cand_relocs or set()
    if table_bytes:
        cend = (cand[-1].address + cand[-1].size if cand else 0) - table_bytes
        rend = (retail[-1].address + retail[-1].size if retail else 0) - table_bytes
        cand = [i for i in cand if i.address < cend]
        retail = [i for i in retail if i.address < rend]
    def rel(ins) -> bool:
        return any(o in cand_relocs for o in range(ins.address, ins.address + ins.size))
    a = [text(i, rel(i)) for i in cand]
    b = [text(i) for i in retail]
    pairs = {}
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if tag == 'equal':
            pairs.update(zip(range(i1, i2), range(j1, j2)))
    cand_at = {ins.address: k for k, ins in enumerate(cand)}
    retail_at = {ins.address: k for k, ins in enumerate(retail)}
    counted = 0
    jumps_ok = jumps = 0
    for i, j in pairs.items():
        ci, ri = cand[i], retail[j]
        if (ci.mnemonic.startswith('j') or ci.mnemonic.startswith('loop')) and JUMP_RE.match(ci.op_str):
            jumps += 1
            ct = cand_at.get(int(ci.op_str, 16))
            rt = retail_at.get(int(ri.op_str, 16)) if JUMP_RE.match(ri.op_str) else None
            if ct is None or rt is None or pairs.get(ct) != rt:
                continue
            jumps_ok += 1
        counted += ri.size
    total = sum(i.size for i in retail)
    return {'score': round(counted / total, 3) if total else 0.0, 'counted_bytes': counted,
            'retail_bytes': total, 'aligned': len(pairs), 'retail_insns': len(retail),
            'jumps': jumps, 'jumps_kept': jumps_ok}


def run_row(va: str, row: dict, exe: str) -> dict:
    from mcm2tool.coff import CoffObject
    from mcm2tool.pe import PEImage
    m = row.get('measured') or {}
    unit = row.get('unit') or ''
    base = {'va': va, 'unit': unit, 'symbol': m.get('symbol'), 'strict': m.get('score'),
            'diagnosis': row.get('diagnosis'), 'shape': (m.get('shape') or {}).get('kind')}
    obj_path = ROOT / 'work' / 'layout' / 'objects' / (unit[:-4] + '.obj' if unit.endswith('.cpp') else unit)
    if not obj_path.exists():
        base['error'] = f'{obj_path.relative_to(ROOT)} missing: run tools/layout_report.py'
        return base
    obj = CoffObject(str(obj_path))
    sym = next((s for s in obj.symbols if s.name == m.get('symbol') and s.section_number > 0), None)
    if sym is None:
        base['error'] = 'symbol not in the /Z7 object'
        return base
    raw, _, relocs = obj.symbol_extent(sym)
    covered = {r.virtual_address - sym.value + k for r in relocs for k in range(4)}
    pe = PEImage(exe)
    size = m.get('size') or len(raw)
    retail = disassemble(pe.bytes_at_va(int(va, 16), size), int(va, 16))
    res = score(disassemble(raw), retail, covered, size - code_end(retail, size))
    base.update(res)
    base['shift'] = res['score']
    base['gain'] = round(res['score'] - (m.get('score') or 0.0), 3)
    return base


def markdown(results: list[dict]) -> str:
    ok = [r for r in results if 'error' not in r]
    ok.sort(key=lambda r: -r['gain'])
    lines = ['# Shift-normalised scores', '',
             'tools/shift_score.py: retail bytes of the aligned, equal instructions (relative jumps',
             'compared by target, not displacement) over retail bytes, beside the census strict score.', '',
             '| VA | Function | Diagnosis | Shape | Strict | Shift-normalised | Gain | Jumps kept |',
             '|---|---|---|---|---|---|---|---|']
    for r in ok:
        sym = (r.get('symbol') or '').split('@@')[0].lstrip('?')
        lines.append(f"| {r['va']} | `{sym}` | {r['diagnosis']} | {r['shape']} | {r['strict']} | "
                     f"{r['shift']} | {r['gain']:+.3f} | {r['jumps_kept']}/{r['jumps']} |")
    bad = [r for r in results if 'error' in r]
    if bad:
        lines += ['', 'Not scored: ' + ', '.join(f"{r['va']} ({r['error']})" for r in bad)]
    return '\n'.join(lines) + '\n'


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--va', action='append', help='a registry VA (repeatable)')
    ap.add_argument('--exe', default=os.environ.get('MCM2_EXE'))
    ap.add_argument('--json', action='store_true')
    ap.add_argument('--out', default=str(ROOT / 'work' / 'shift_score'))
    a = ap.parse_args()
    if not a.exe:
        raise SystemExit('set MCM2_EXE or pass --exe')
    data = json.loads((ROOT / 'config' / 'functions.json').read_text(encoding='utf-8'))
    rows = data.get('functions', data)
    if a.va:
        want = {'0x%08x' % int(v, 16) for v in a.va}
        items = [(va, r) for va, r in rows.items() if va in want]
    else:
        items = [(va, r) for va, r in rows.items() if r.get('diagnosis')]
    results = [run_row(va, r, a.exe) for va, r in items]
    md = markdown(results)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    (out / 'report.md').write_text(md, encoding='utf-8')
    (out / 'report.json').write_text(json.dumps(results, indent=1, default=str), encoding='utf-8')
    print(json.dumps(results, indent=1, default=str) if a.json else md, end='')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
