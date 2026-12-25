#!/usr/bin/env python3
from __future__ import annotations
import argparse, json, os, shutil, subprocess
from pathlib import Path
from mcm2tool.toolchain import find_vc6_bin, find_child_ci, infer_vc98_root
from mcm2tool.vc6_runtime import executable_command, runner_kind, windows_path

def load_profiles(path: Path): return json.loads(path.read_text())['profiles']

# src/sdk stands in for the DirectX/EAX/Win32 SDK headers that VC98 lacks (DirectX 7
# values, EAX 1.0 names); like an SDK include directory on INCLUDE, every compile
# searches it after the project's own directories and before VC98's headers.
SDK_INCLUDE=Path(__file__).resolve().parents[1]/'src'/'sdk'

def with_sdk(includes:list[Path])->list[Path]:
    includes=[Path(p) for p in includes]
    if SDK_INCLUDE.is_dir() and SDK_INCLUDE not in [p.resolve() for p in includes]: includes.append(SDK_INCLUDE)
    return includes

def run_vc6(root:Path,src:Path,out:Path,flags:list[str],extra:list[str],user_includes:list[Path]=(),as_named:bool=False):
    bindir=find_vc6_bin(root); cl=find_child_ci(bindir,'cl.exe')
    vc98=infer_vc98_root(root)
    includes=with_sdk(user_includes)
    inc=find_child_ci(vc98,'Include')
    if inc and inc.is_dir(): includes.append(inc)
    mfc=find_child_ci(vc98,'MFC')
    if mfc:
        mi=find_child_ci(mfc,'Include')
        if mi and mi.is_dir(): includes.append(mi)
    out.parent.mkdir(parents=True,exist_ok=True)
    runner = runner_kind()
    # windows_path resolves links; as_named keeps a junction's own name, which __FILE__ spells.
    if as_named and runner!='windows': raise SystemExit('--as-named needs Windows')
    named=(lambda p,_: os.path.abspath(p)) if as_named else windows_path
    cmd = [*executable_command(cl, runner), *flags,
           *[f'/I{named(p, runner)}' for p in includes], *extra,
           named(src, runner), f'/Fo{windows_path(out, runner)}']
    env=os.environ.copy(); env.setdefault('WINEDEBUG','-all')
    print('+',' '.join(cmd))
    # VC6 diagnostics are in the installation's ANSI code page, not UTF-8.
    r=subprocess.run(cmd,text=True,encoding='latin-1',stdout=subprocess.PIPE,stderr=subprocess.STDOUT,env=env)
    print(r.stdout,end='')
    if r.returncode: raise SystemExit(r.returncode)

def run_clang(src:Path,out:Path,flags:list[str],extra:list[str]):
    cc=shutil.which('clang-cl')
    if not cc: raise SystemExit('clang-cl not found')
    out.parent.mkdir(parents=True,exist_ok=True)
    cmd=[cc,'--target=i686-pc-windows-msvc',*flags,*extra,str(src.resolve()),f'/Fo{out.resolve()}']
    print('+',' '.join(cmd)); raise_on=subprocess.run(cmd).returncode
    if raise_on: raise SystemExit(raise_on)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('source'); ap.add_argument('-o','--out',required=True)
    ap.add_argument('--compiler',choices=['vc6','clang-cl'],default='vc6')
    ap.add_argument('--vc6-root',default=os.environ.get('VC6_ROOT'))
    ap.add_argument('--profile',default=None); ap.add_argument('--profiles',default='config/compile_profiles.json')
    ap.add_argument('--extra',action='append',default=[],help='additional compiler flag (repeatable)')
    ap.add_argument('--include',action='append',default=[],help='project include directory, searched before src/sdk and the VC6 headers (repeatable)')
    ap.add_argument('--as-named',action='store_true',help='give CL.EXE the source and include paths as named, without following links')
    a=ap.parse_args(); profiles=load_profiles(Path(a.profiles))
    # VC6 default: /O2 without /G6 is the only tested profile that matches every
    # calibration target (docs/MATCHING.md); /MT follows the LIBCMT runtime
    # proof. A working hypothesis, not a confirmed project setting.
    profile=a.profile or ('clang_probe' if a.compiler=='clang-cl' else 'vc6_o2_mt')
    if profile not in profiles: raise SystemExit(f'unknown profile {profile}; choices={list(profiles)}')
    src=Path(a.source); out=Path(a.out); flags=profiles[profile]
    # never leave a stale object behind: a failed compile must not let match.py
    # silently compare the previous build's code
    out.unlink(missing_ok=True)
    if a.compiler=='clang-cl': run_clang(src,out,flags,a.extra+[f'/I{Path(p).resolve()}' for p in with_sdk(a.include)])
    else:
        if not a.vc6_root: raise SystemExit('set VC6_ROOT or pass --vc6-root; Microsoft VC6 files are intentionally not bundled')
        run_vc6(Path(a.vc6_root),src,out,flags,a.extra,[Path(p).absolute() if a.as_named else Path(p).resolve() for p in a.include],a.as_named)
    if not out.is_file(): raise SystemExit(f'compiler exited 0 but wrote no object: {out}')
if __name__=='__main__': main()
