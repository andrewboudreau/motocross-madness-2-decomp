#!/usr/bin/env python3
"""Which variables sit in other registers than retail's (ROADMAP W7: register-web diagnosis).

usage:
  PYTHONPATH=. python tools/register_web.py [--va 0xVA ...] [--all-r] [--json] [--out DIR]

A near miss whose difference is registers only differs in VC6's register
allocation: the instructions are retail's, but a value lives in, say, esi
where retail has it in edi. This tool says which values those are.

1. The candidate (the /Z7 compile of the row's canonical unit that
   tools/layout_report.py keeps under work/layout/objects/) and retail are
   disassembled and aligned instruction by instruction on their text with
   registers, frame offsets and addresses masked (difflib).
2. Every aligned pair with the same masked text gives one vote per register
   operand position: candidate register -> retail register (8-, 16- and
   32-bit names fold onto the 32-bit register).
3. A run is a stretch of consecutive aligned pairs over which a candidate
   register keeps one retail partner. A register whose minority partners
   only hold runs of at most two operands, and whose main partner is
   itself, has point swaps: one short-lived value took another scratch
   register at that site (the report gives the sites). Anything longer is a
   web swap: a value kept across instructions lives in another register.
   The row's kind is "web" if any register has a web swap, else "point".
4. Variables: VC6 writes S_REGISTER records for locals it keeps in a
   register for the whole function. Those give a name to a candidate
   register; the frame locals (S_BPREL32) are not part of the answer.

Rows: --va, or by default the registry rows (config/functions.json) whose
measured shape is reg-only or frame+reg; --all-r takes every R row
(scheduling and spill rows included, whose webs are noisier).

The report goes to stdout and to DIR/report.md and DIR/report.json (default
work/register_web).
"""
from __future__ import annotations

import argparse
import difflib
import json
import os
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))

from frame_layout import disassemble, load_codeview  # noqa: E402
from frame_search import cv_name_for, load_rows  # noqa: E402

REG_SHAPES = ('reg-only', 'frame+reg')
R_SHAPES = ('reg-only', 'frame+reg', 'frame-only', 'scheduling', 'spill')

FOLD = {}
for r32, r16, lo, hi in (('eax', 'ax', 'al', 'ah'), ('ebx', 'bx', 'bl', 'bh'), ('ecx', 'cx', 'cl', 'ch'),
                         ('edx', 'dx', 'dl', 'dh')):
    FOLD.update({r32: r32, r16: r32, lo: r32, hi: r32})
for r32, r16 in (('esi', 'si'), ('edi', 'di'), ('ebp', 'bp'), ('esp', 'sp')):
    FOLD.update({r32: r32, r16: r32})
REG_RE = re.compile(r'\b(' + '|'.join(sorted(FOLD, key=len, reverse=True)) + r')\b')
# CodeView register numbers (CV_REG_*) for the x86 general registers.
CV_REG = {1: 'eax', 2: 'ecx', 3: 'edx', 4: 'ebx', 5: 'eax', 6: 'ecx', 7: 'edx', 8: 'ebx',
          9: 'eax', 10: 'ecx', 11: 'edx', 12: 'ebx', 13: 'esp', 14: 'ebp', 15: 'esi', 16: 'edi',
          17: 'eax', 18: 'ecx', 19: 'edx', 20: 'ebx', 21: 'esp', 22: 'ebp', 23: 'esi', 24: 'edi'}


def masked(mnemonic: str, op: str) -> str:
    if mnemonic.startswith('j') or mnemonic == 'call':
        op = 'X'
    op = re.sub(r'\b0x[0-9a-f]{5,}\b', 'G', op)
    op = re.sub(r'(?<=[+-] )(0x[0-9a-f]+|\d+)', 'N', op)
    op = REG_RE.sub('R', op)
    return f'{mnemonic} {op}'


def registers(op: str) -> list[str]:
    return [FOLD[m] for m in REG_RE.findall(op)]


def align(cand, retail) -> list[tuple[int, int]]:
    a = [masked(i.mnemonic, i.op_str) for i in cand]
    b = [masked(i.mnemonic, i.op_str) for i in retail]
    pairs = []
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
        if tag == 'equal':
            pairs.extend(zip(range(i1, i2), range(j1, j2)))
    return pairs


def webs(cand, retail, pairs) -> dict:
    """Per candidate register: its retail partners, with the runs of aligned pairs each holds."""
    votes: dict[str, Counter] = defaultdict(Counter)
    runs: dict[str, list[list]] = defaultdict(list)   # [partner, first_index, last_index, count]
    differing = 0
    for i, j in pairs:
        ra, rb = registers(cand[i].op_str), registers(retail[j].op_str)
        if len(ra) != len(rb):
            continue
        if ra != rb:
            differing += 1
        for x, y in zip(ra, rb):
            if 'esp' in (x, y) or (x == 'ebp' and y == 'ebp'):
                continue   # stack addressing: a frame difference, not an allocation
            votes[x][y] += 1
            rr = runs[x]
            if rr and rr[-1][0] == y:
                rr[-1][2] = i
                rr[-1][3] += 1
            else:
                rr.append([y, i, i, 1])
    out = {}
    for reg in sorted(votes):
        total = sum(votes[reg].values())
        partner, n = votes[reg].most_common(1)[0]
        out[reg] = {'partners': dict(votes[reg].most_common()), 'main': partner,
                    'agree': n, 'total': total,
                    'runs': [{'retail': p, 'from': cand[a].address, 'to': cand[b].address, 'votes': c}
                             for p, a, b, c in runs[reg]]}
    return {'registers': out, 'differing_pairs': differing}


def classify(web: dict) -> tuple[list[str], str]:
    """One line per register that does not map to itself, and the row's kind.

    A register's minority partners are point swaps when every run that holds
    them is at most POINT_RUN operands long: one short-lived value took
    another scratch register at that site. A longer run is a web swap: a
    value kept across several instructions sits in another register.
    """
    lines = []
    kind = 'same'
    for reg, w in web['registers'].items():
        if set(w['partners']) == {reg}:
            continue
        minority = [r for r in w['runs'] if r['retail'] != reg]
        sites = ', '.join(f"{r['from']:#x}" for r in minority[:4])
        if all(r['votes'] <= POINT_RUN for r in minority) and w['main'] == reg:
            lines.append(f"{reg}: point swap at {sites} ({'/'.join(sorted({r['retail'] for r in minority}))})")
            kind = 'point' if kind == 'same' else kind
        else:
            parts = ', '.join(f'{p} {n}' for p, n in w['partners'].items())
            lines.append(f"{reg}: web swap ({parts}; {len(w['runs'])} runs)")
            kind = 'web'
    return lines, kind


POINT_RUN = 2


def run_row(va: str, row: dict, exe: str) -> dict:
    from mcm2tool.coff import CoffObject
    from mcm2tool.pe import PEImage
    m = row.get('measured') or {}
    unit = row.get('unit') or ''
    obj_path = ROOT / 'work' / 'layout' / 'objects' / (unit[:-4] + '.obj' if unit.endswith('.cpp') else unit)
    base = {'va': va, 'unit': unit, 'symbol': m.get('symbol'), 'score': m.get('score'),
            'shape': (m.get('shape') or {}).get('kind')}
    if not obj_path.exists():
        base['error'] = f'{obj_path.relative_to(ROOT)} missing: run tools/layout_report.py'
        return base
    obj = CoffObject(str(obj_path))
    sym = next((s for s in obj.symbols if s.name == m.get('symbol') and s.section_number > 0), None)
    if sym is None:
        base['error'] = 'symbol not in the /Z7 object'
        return base
    raw, _, _ = obj.symbol_extent(sym)
    variables: dict[str, list[str]] = defaultdict(list)
    try:
        proc, _types = load_codeview(obj, cv_name_for(sym.name))
        for loc in proc.locals:
            if loc.register is not None:
                variables[CV_REG.get(loc.register & 0xff, f'r{loc.register}')].append(loc.name)
    except SystemExit:
        pass
    pe = PEImage(exe)
    size = m.get('size') or len(raw)
    retail = disassemble(pe.bytes_at_va(int(va, 16), size), int(va, 16))
    cand = disassemble(raw)
    pairs = align(cand, retail)
    w = webs(cand, retail, pairs)
    base.update({'aligned': len(pairs), 'candidate_insns': len(cand), 'retail_insns': len(retail),
                 'differing_pairs': w['differing_pairs'], 'registers': w['registers'],
                 'variables': dict(variables)})
    base['swaps'], base['kind'] = classify(w)
    named = []
    for reg, w1 in w['registers'].items():
        web_swap = w1['main'] != reg or any(r['retail'] != reg and r['votes'] > POINT_RUN for r in w1['runs'])
        if web_swap and variables.get(reg):
            others = ', '.join(f'{p} {n}' for p, n in w1['partners'].items() if p != reg)
            named.append(f"{'/'.join(variables[reg])} in {reg}: retail {others}")
    base['named'] = named
    return base


def markdown(results: list[dict]) -> str:
    lines = ['# Register webs', '',
             'tools/register_web.py: per near miss, the candidate registers whose aligned retail',
             'operands are other registers, and the S_REGISTER locals that live in them.', '',
             '| VA | Function | Shape | Aligned | Differing pairs | Kind | Registers off | Variables |',
             '|---|---|---|---|---|---|---|---|']
    for r in results:
        sym = (r.get('symbol') or '').split('@@')[0].lstrip('?')
        if 'error' in r:
            lines.append(f"| {r['va']} | `{sym}` | {r.get('shape')} | - | - | - | {r['error']} | |")
            continue
        lines.append(f"| {r['va']} | `{sym}` | {r['shape']} | {r['aligned']}/{r['retail_insns']} | "
                     f"{r['differing_pairs']} | {r['kind']} | {'; '.join(r['swaps']) or 'none'} | {'; '.join(r['named'])} |")
    return '\n'.join(lines) + '\n'


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--va', action='append', help='a registry VA (repeatable)')
    ap.add_argument('--all-r', action='store_true', help='every R row, not only the register shapes')
    ap.add_argument('--exe', default=os.environ.get('MCM2_EXE'))
    ap.add_argument('--json', action='store_true')
    ap.add_argument('--out', default=str(ROOT / 'work' / 'register_web'))
    a = ap.parse_args()
    if not a.exe:
        raise SystemExit('set MCM2_EXE or pass --exe')
    if a.va:
        rows = load_rows(a.va)
    else:
        data = json.loads((ROOT / 'config' / 'functions.json').read_text(encoding='utf-8'))
        allrows = data.get('functions', data)
        shapes = R_SHAPES if a.all_r else REG_SHAPES
        rows = [(va, r) for va, r in allrows.items()
                if r.get('diagnosis') == 'R' and ((r.get('measured') or {}).get('shape') or {}).get('kind') in shapes]
    results = [run_row(va, row, a.exe) for va, row in rows]
    md = markdown(results)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    (out / 'report.md').write_text(md, encoding='utf-8')
    (out / 'report.json').write_text(json.dumps(results, indent=1, default=str), encoding='utf-8')
    print(json.dumps(results, indent=1, default=str) if a.json else md, end='')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
