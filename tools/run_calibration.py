#!/usr/bin/env python3
"""Compile and compare the calibration cases of config/calibration_cases.json."""
from __future__ import annotations
import argparse, json, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from mcm2tool.coff import CoffObject  # noqa: E402
from mcm2tool.pe import PEImage  # noqa: E402
from match import compare  # noqa: E402
from mcm2tool.calibration import load_cases  # noqa: E402

# The cases are data: config/calibration_cases.json (mcm2tool/calibration.py).
CASES = load_cases()


def main():
    ap=argparse.ArgumentParser(description='Run compiler-calibration targets. Non-exact results are data, not failure.')
    ap.add_argument('--exe',default='work/game/mcm2.exe')
    ap.add_argument('--compiler',choices=['clang-cl','vc6'],default='clang-cl')
    ap.add_argument('--vc6-root',default=os.environ.get('VC6_ROOT'))
    ap.add_argument('--profile')
    ap.add_argument('--jobs',type=int,default=4,help='parallel compiles')
    args=ap.parse_args()
    if args.compiler=='vc6' and not args.vc6_root:
        raise SystemExit('VC6 run requested: set VC6_ROOT or pass --vc6-root')
    rows=[]
    with tempfile.TemporaryDirectory() as td:
        # Each source is compiled once per run (in parallel); cases sharing a
        # file reuse the object, and matching runs in-process.
        sources=list(dict.fromkeys(c['source'] for c in CASES))
        def build(item):
            index,source=item
            obj=Path(td)/f'cal{index}.obj'
            cmd=[sys.executable,'tools/compile.py',source,'-o',str(obj),'--compiler',args.compiler]
            for include in dict.fromkeys(include for case in CASES if case['source']==source
                                         for include in case.get('includes', [])):
                cmd += ['--include',include]
            if args.profile: cmd += ['--profile',args.profile]
            if args.compiler=='vc6': cmd += ['--vc6-root',args.vc6_root]
            cr=subprocess.run(cmd,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
            return source,(obj,cr.returncode,cr.stdout)
        with ThreadPoolExecutor(max_workers=max(1,args.jobs)) as pool:
            compiled=dict(pool.map(build,enumerate(sources)))
        pe=PEImage(args.exe)
        objects={}
        for c in CASES:
            obj,rc,out=compiled[c['source']]
            if rc:
                rows.append({**c,'compile_error':out}); continue
            if obj not in objects: objects[obj]=CoffObject(obj)
            try:
                result=compare(pe,objects[obj],c['symbol'],int(c['target_va'],16),c['target_size'],c.get('bindings'))
            except Exception as exc:
                result={'match_error':str(exc)}
            rows.append({**c,'compiler':args.compiler,'result':result})
    print(json.dumps(rows,indent=2))

if __name__=='__main__': main()
