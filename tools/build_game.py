#!/usr/bin/env python3
"""Compile the reconstructed game and attempt a normal VC6 Windows link.

This is a source build, independent of the retail EXE and matching bindings.
Missing providers are link errors; a successful link still needs runtime testing.
Each invocation uses a fresh directory so failed builds cannot reuse old output.
The resource script is compiled and linked only when a game copy supplies its
icon (``--retail`` or $MCM2_EXE); the icon is rebuilt in the build directory.
"""
from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from mcm2tool.coff import CoffObject
from mcm2tool.pe import PEImage
from mcm2tool.resources import compare_images, describe, icon_file, read_tree
from mcm2tool.toolchain import (find_child_ci, find_vc6_bin, infer_vc98_root,
                               sha256_file)
from mcm2tool.vc6_runtime import executable_command, runner_kind, windows_path

DEFAULT_RETAIL = ROOT / 'work/game/mcm2.exe'


# Unit-wide flags a reviewed unit may add. `/QIfist` stands for retail's inline
# fistp helper; `/Op` for a binary32 spill that helper forces. `/Oy-` stands for
# the EBP frame the helper's `__asm` gives each function that contains it, so it
# is accepted only together with `/QIfist`, and only for a unit whose every
# function is framed in retail (docs/BUILDING.md#frame-pointer-units).
CANDIDATE_FLAGS = ('/QIfist', '/Op', '/Oy-')
BRINGUP_FLAGS = ('/QIfist', '/Oy-')


def valid_unit_flags(flags, allowed: tuple[str, ...]) -> bool:
    return (isinstance(flags, list) and all(flag in allowed for flag in flags)
            and len(set(flags)) == len(flags)
            and ('/Oy-' not in flags or '/QIfist' in flags))


def source_files(root: Path, spec: dict) -> list[Path]:
    sources = {p.resolve() for name in spec['source_roots']
               for p in (root / name).rglob('*.cpp')}
    for candidate in spec.get('candidate_sources', []):
        path = (root / candidate['path']).resolve()
        try:
            relative = path.relative_to(root.resolve())
        except ValueError:
            raise ValueError('candidate source escapes repository') from None
        if (relative.parts[0] != 'samples' or path.suffix != '.cpp'
                or not path.is_file()):
            raise ValueError(f'candidate must name an existing samples C++ file: {relative}')
        if (candidate.get('status') not in ('reviewed-nonexact', 'best-guess-unreviewed')
                or not candidate.get('reason') or not candidate.get('evidence')):
            raise ValueError(f'candidate lacks nonexact review evidence: {relative}')
        if not valid_unit_flags(candidate.get('extra_flags', []), CANDIDATE_FLAGS):
            raise ValueError(f'unsupported candidate compiler flags: {relative}')
        sources.add(path)
    # A source file that another compiled source #includes is part of that
    # translation unit (e.g. a method body shared by a calibration case and its
    # owning unit); compiling it on its own as well would define it twice.
    # Quoted includes resolve against the owner's directory, then the
    # configured include paths, as CL.EXE does.
    include_dirs = [(root / name).resolve() for name in spec.get('includes', [])]
    for fragment in spec.get('included_sources', []):
        path = (root / fragment['path']).resolve()
        owner = (root / fragment.get('included_by', '')).resolve()
        if path not in sources or owner not in sources or path == owner:
            raise ValueError(f"included source must name two compiled sources: {fragment['path']}")
        if not fragment.get('reason'):
            raise ValueError(f"included source lacks a reason: {fragment['path']}")
        includes = re.findall(r'^\s*#\s*include\s+"([^"]+)"', owner.read_text(encoding='latin1'), re.M)
        if not any((base / name).resolve() == path
                   for name in includes for base in [owner.parent] + include_dirs):
            raise ValueError(f"{fragment['included_by']} does not #include {fragment['path']}")
        sources.discard(path)
    if not sources:
        raise ValueError('no C++ sources found')
    # Original source xrefs support alphabetical unit order. Relative paths
    # break ties; this does not claim recovered original TU composition.
    return sorted(sources, key=lambda p: (p.name.casefold(), p.as_posix().casefold()))


def compile_flags(root: Path, spec: dict) -> dict[Path, tuple[str, ...]]:
    """Per-source extra compiler flags: reviewed candidates' `extra_flags` and
    `bringup_flags` entries for src/bringup units. Bring-up stand-ins are compiled
    only by this build (calibration and the physics runner compile canonical
    source and samples), so a unit-wide flag there changes no scored object."""
    flags = {(root / candidate['path']).resolve(): tuple(candidate.get('extra_flags', []))
             for candidate in spec.get('candidate_sources', [])}
    for entry in spec.get('bringup_flags', []):
        path = (root / entry['path']).resolve()
        try:
            relative = path.relative_to(root.resolve())
        except ValueError:
            raise ValueError('bring-up flag source escapes repository') from None
        if (relative.parts[:2] != ('src', 'bringup') or path.suffix != '.cpp'
                or not path.is_file()):
            raise ValueError(f'bring-up flags must name an existing src/bringup C++ file: {relative}')
        unit_flags = entry.get('extra_flags')
        if not unit_flags or not valid_unit_flags(unit_flags, BRINGUP_FLAGS):
            raise ValueError(f'unsupported bring-up compiler flags: {relative}')
        if not entry.get('reason'):
            raise ValueError(f'bring-up flags lack a reason: {relative}')
        if path in flags:
            raise ValueError(f'bring-up flags listed twice: {relative}')
        flags[path] = tuple(unit_flags)
    return flags


def header_hashes(root: Path) -> dict[str, str]:
    """Conservative inventory including headers shared by admitted candidates."""
    return {p.relative_to(root).as_posix(): sha256_file(p)
            for name in ('src', 'samples')
            for p in sorted((root / name).rglob('*'))
            if p.is_file() and p.suffix.lower() in ('.h', '.hpp', '.inl')}


def verify_toolchain(vc6: Path) -> dict:
    """Use the installed private bundle's pinned compiler/linker/CRT hashes."""
    expected = json.loads((ROOT / 'config/private_bundle_expected.json').read_text())
    vc98 = infer_vc98_root(vc6)
    hashes = {}
    for relative, digest in expected['core_files'].items():
        path = vc98
        for part in Path(relative).parts[1:]:
            child = find_child_ci(path, part)
            if child is None:
                raise ValueError(f'missing VC6 SP3 component: {relative}')
            path = child
        actual = sha256_file(path)
        if actual != digest:
            raise ValueError(f'VC6 SP3 component hash mismatch: {relative}')
        hashes[relative] = actual
    return hashes


def run_command(command: list[str], cwd: Path, env: dict, log: Path) -> dict:
    try:
        result = subprocess.run(command, cwd=cwd, env=env, capture_output=True,
                                text=True, encoding='latin-1')
        output = result.stdout + result.stderr
        code = result.returncode
    except OSError as exc:
        output, code = str(exc), -1
    log.parent.mkdir(parents=True, exist_ok=True)
    log.write_text(output, encoding='utf-8')
    return {'command': command, 'returncode': code, 'log': str(log)}


def valid_object(path: Path) -> bool:
    if not path.is_file():
        return False
    obj = CoffObject(path)
    # A globals/GUID provider can contain data without executable code. Common
    # symbols reserve zero-filled storage without contributing section bytes.
    return obj.machine == 0x14c and (
        any(sec.raw_size and sec.characteristics & 0xe0 for sec in obj.sections)
        or any(sym.storage_class == 2 and sym.section_number == 0 and sym.value > 0
               for sym in obj.symbols))


# The folder retail compiled every unit from, and the one unit its __FILE__ literals
# spell differently from our file name (0x00568994).
UNIT_FOLDER = ROOT / 'src/krusty2'
RETAIL_SPELLING = {'D3DIMSoulTree.cpp': 'D3DIMSoulTree.CPP'}


def check_source_dir(folder: Path) -> None:
    """``folder`` must be src/krusty2 itself under another name (a junction), never a copy."""
    if not folder.is_dir() or not os.path.samefile(folder, UNIT_FOLDER):
        raise ValueError(f'{folder} is not a link to {UNIT_FOLDER}')


def through_source_dir(path: Path, folder: Path | None) -> Path:
    """The path CL.EXE is given, which is what __FILE__ spells."""
    if folder is None or not path.is_relative_to(UNIT_FOLDER):
        return path
    relative = path.relative_to(UNIT_FOLDER)
    return folder / relative.with_name(RETAIL_SPELLING.get(path.name, path.name)) if relative.name else folder


def compile_source(source: Path, build: Path, vc6: Path, includes: list[Path],
                   profile: str, env: dict, extra_flags: tuple[str, ...] = (),
                   source_dir: Path | None = None) -> dict:
    relative = source.relative_to(ROOT)
    obj = (build / 'objects' / relative).with_suffix('.obj')
    obj.parent.mkdir(parents=True, exist_ok=True)
    command = [sys.executable, str(ROOT / 'tools/compile.py'), str(through_source_dir(source, source_dir)),
               '-o', str(obj), '--compiler', 'vc6', '--vc6-root', str(vc6),
               '--profile', profile]
    for include in includes:
        command.extend(['--include', str(through_source_dir(include, source_dir))])
    for flag in extra_flags:
        command.extend(['--extra', flag])
    if source_dir:
        command.append('--as-named')
    row = run_command(command, ROOT, env, obj.with_suffix('.log'))
    row.update(source=relative.as_posix(), source_sha256=sha256_file(source),
               object=str(obj), compiled=False)
    if row['returncode'] == 0:
        try:
            row['compiled'] = valid_object(obj)
        except (ValueError, OSError) as exc:
            row['object_error'] = str(exc)
    return row


def response_file(path: Path, args: list[str]) -> None:
    # LINK's response format accepts quoted paths with spaces; it is not a shell.
    if any(any(c in arg for c in '\r\n"') for arg in args):
        raise ValueError('unsupported quote/newline in linker argument')
    path.write_text('\n'.join('"' + arg + '"' for arg in args) + '\n',
                    encoding='ascii')


def write_alias_object(path: Path, aliases: dict) -> None:
    """Emit a COFF object of weak externals: each alias resolves to its target.

    The retail binary has one object where reconstructed sources spell the same
    address with two C++ types (two mangled names). Run-only link aid; it adds
    no code or data and never changes a matched translation unit.
    """
    strings = bytearray(4)
    def name_field(name: str) -> bytes:
        raw = name.encode('ascii')
        if len(raw) <= 8:
            return raw.ljust(8, bytes(1))
        offset = len(strings)
        strings.extend(raw + bytes(1))
        return struct.pack('<II', 0, offset)
    symbols = bytearray()
    for index, (alias, target) in enumerate(sorted(aliases.items())):
        symbols += name_field(target) + struct.pack('<IhHBB', 0, 0, 0, 2, 0)
        symbols += name_field(alias) + struct.pack('<IhHBB', 0, 0, 0, 105, 1)
        symbols += struct.pack('<II10x', index * 3, 3)
    struct.pack_into('<I', strings, 0, len(strings))
    header = struct.pack('<HHIIIHH', 0x14c, 0, 0, 20, len(symbols) // 18, 0, 0)
    path.write_bytes(header + bytes(symbols) + bytes(strings))


def resource_config(root: Path, spec: dict) -> dict | None:
    """The configured resource script and the icon files it names, checked."""
    config = spec.get('resources')
    if not config:
        return None
    script = (root / config.get('script', '')).resolve()
    try:
        relative = script.relative_to(root.resolve())
    except ValueError:
        raise ValueError('resource script escapes repository') from None
    if relative.parts[0] != 'src' or script.suffix.lower() != '.rc' or not script.is_file():
        raise ValueError(f'resources must name an existing src resource script: {relative}')
    icons = config.get('icons', {})
    for name, group in icons.items():
        if (Path(name).name != name or Path(name).suffix.lower() != '.ico'
                or not isinstance(group, int) or not 0 < group < 0x10000):
            raise ValueError(f'bad icon entry {name!r}: {group!r}')
    return {'script': script, 'icons': dict(icons)}


def resource_compiler(vc6: Path) -> Path | None:
    """VC6's RC.EXE beside its RCDLL.DLL: in VC98/Bin (the private bundle) or
    Common/MSDev98/Bin (the VC6 disc layout)."""
    bins = [find_vc6_bin(vc6)]
    common = infer_vc98_root(vc6).parent
    for part in ('Common', 'MSDev98', 'Bin'):
        common = find_child_ci(common, part) if common else None
    bins.append(common)
    for directory in bins:
        if directory is None:
            continue
        rc = find_child_ci(directory, 'rc.exe')
        if rc is not None and find_child_ci(directory, 'rcdll.dll') is not None:
            return rc
    return None


def compile_resources(build: Path, vc6: Path, runner: str, env: dict,
                      config: dict, retail: Path) -> dict:
    """Rebuild the script's icons from the user's game copy, then run VC6 RC on it.

    The icons go into ``build/resources``, which is RC's working directory, so
    the script finds them by bare name; they are never written to the tree.
    RC runs from a copy of RC.EXE and RCDLL.DLL in ``build/resources/rc``:
    on Windows 11 the Program Compatibility Assistant opens a dialog for each
    run of RC.EXE in the IDE's Common/MSDev98/Bin (beside MSDEV.EXE), and for
    none of the same file elsewhere. Returns the report row; ``res`` names the
    compiled ``.res`` when RC succeeded.
    """
    script = config['script']
    directory = build / 'resources'
    directory.mkdir(parents=True, exist_ok=True)
    row = {'built': False, 'script': script.relative_to(ROOT).as_posix(),
           'script_sha256': sha256_file(script), 'retail': str(retail),
           'retail_sha256': sha256_file(retail), 'icons': {}}
    tree = read_tree(PEImage(retail))
    for name, group in config['icons'].items():
        icon = directory / name
        icon.write_bytes(icon_file(tree, group))
        row['icons'][name] = {'group': group, 'bytes': icon.stat().st_size}
    found = resource_compiler(vc6)
    if found is None:
        raise ValueError('VC6 RC.EXE (with RCDLL.DLL) missing')
    tools = directory / 'rc'
    tools.mkdir(exist_ok=True)
    for name in ('rc.exe', 'rcdll.dll'):
        original = find_child_ci(found.parent, name)
        shutil.copyfile(original, tools / original.name)
    rc = tools / found.name
    row['rc'] = str(found)
    row['rc_sha256'] = sha256_file(rc)
    vc98 = infer_vc98_root(vc6)
    mfc = find_child_ci(vc98, 'MFC')
    includes = [path for path in (find_child_ci(vc98, 'Include'),
                                  find_child_ci(mfc, 'Include') if mfc else None) if path]
    res = directory / (script.stem + '.res')
    # The VC6 IDE's release command line (/l 0x409 /d NDEBUG); /x keeps the
    # host's INCLUDE variable out, so only VC6's headers are searched.
    command = [*executable_command(rc, runner), '/l', '0x409', '/d', 'NDEBUG', '/x']
    for include in includes:
        command.extend(['/i', windows_path(include, runner)])
    command.extend(['/fo' + windows_path(res, runner), windows_path(script, runner)])
    row.update(run_command(command, directory, env, directory / 'rc.log'))
    row['built'] = row['returncode'] == 0 and res.is_file() and res.stat().st_size > 32
    if row['built']:
        row['res'] = str(res)
        row['res_sha256'] = sha256_file(res)
    return row


def build_resources(build: Path, vc6: Path, runner: str, env: dict, spec: dict,
                    retail: Path | None, enabled: bool = True) -> dict:
    """The resource stage: a compiled ``.res`` (``built``), or the ``reason`` there is none.

    Resources are optional: without a game copy to take the icons from, the
    game links without them and has no ``.rsrc`` section. A row that is not
    built and gives no reason is a failed RC run.
    """
    config = resource_config(ROOT, spec)
    if not config:
        return {'built': False, 'reason': 'no resource script is configured'}
    if not enabled:
        return {'built': False, 'reason': 'resources are disabled (--no-resources)'}
    if retail is None or not retail.is_file():
        return {'built': False, 'reason': 'there is no game copy to take the icon from '
                                          '(set MCM2_EXE or pass --retail)'}
    return compile_resources(build, vc6, runner, env, config, retail)


def link_game(build: Path, objects: list[Path], libraries: list[Path],
              vc6: Path, runner: str, env: dict, resources: list[Path] = ()) -> dict:
    linker = find_child_ci(find_vc6_bin(vc6), 'link.exe')
    if linker is None:
        raise ValueError('VC6 LINK.EXE missing')
    exe = build / 'mcm2.exe'
    # A .res follows the objects, as the IDE lists a project's compiled
    # resource script; LINK converts it with CVTRES into the .rsrc section.
    args = ['/nologo', '/MACHINE:I386', '/SUBSYSTEM:WINDOWS', '/INCREMENTAL:NO',
            '/OUT:' + windows_path(exe, runner),
            '/MAP:' + windows_path(build / 'mcm2.map', runner),
            *[windows_path(p, runner) for p in [*objects, *resources, *libraries]]]
    rsp = build / 'link.rsp'
    response_file(rsp, args)
    row = run_command([*executable_command(linker, runner),
                       '@' + windows_path(rsp, runner)], build, env, build / 'link.log')
    row['linked'] = row['returncode'] == 0 and exe.is_file() and exe.stat().st_size > 0
    row['executable'] = str(exe) if row['linked'] else None
    if row['linked']:
        row['sha256'] = sha256_file(exe)
    return row


IMPORT_NAME_UNDECORATE = 3  # WINNT.H IMPORT_OBJECT_NAME_UNDECORATE


def named_imports(definition: Path) -> set[str]:
    """The ``.def`` exports given as ``name@N @hint`` without NONAME.

    Retail imports these by undecorated name with that hint, as an SDK import
    library holds them. VC6 LIB writes such a line as an import by ordinal
    (the hint), and has no ``.def`` form for an undecorated name.
    """
    names = set()
    for line in definition.read_text(encoding='ascii').splitlines():
        words = line.split(';', 1)[0].split()
        if len(words) >= 2 and words[1].startswith('@') and 'NONAME' not in words:
            names.add(words[0])
    return names


def undecorate_imports(library: Path, names: set[str]) -> int:
    """Turn VC6 LIB's import-by-ordinal members for ``names`` into imports by name.

    Each short import member (IMPORT_OBJECT_HEADER) keeps its symbol and its
    ordinal field, which becomes the hint; only the name type changes, to
    IMPORT_OBJECT_NAME_UNDECORATE (``_DirectInputCreateEx@20`` imports
    ``DirectInputCreateEx``). VC6 LINK reads that type. Returns the count.
    """
    data = bytearray(library.read_bytes())
    position, changed = 8, 0
    while position + 60 <= len(data):
        size = int(data[position + 48:position + 58])
        body = position + 60
        if data[body:body + 4] == b'\0\0\xff\xff':
            symbol = bytes(data[body + 20:body + size]).split(b'\0', 1)[0].decode('ascii')
            kind = struct.unpack_from('<H', data, body + 18)[0]
            if symbol.lstrip('_') in names and (kind >> 2) & 7 == 0:
                kind = (kind & ~(7 << 2)) | (IMPORT_NAME_UNDECORATE << 2)
                struct.pack_into('<H', data, body + 18, kind)
                changed += 1
        position = body + size + (size & 1)
    library.write_bytes(bytes(data))
    return changed


def source_revision(root: Path) -> dict:
    """The commit the build starts from and whether tracked files differ from it."""
    try:
        commit = subprocess.run(['git', 'rev-parse', 'HEAD'], cwd=root, capture_output=True,
                                text=True, check=True).stdout.strip()
        changed = subprocess.run(['git', 'status', '--porcelain', '--untracked-files=no'],
                                 cwd=root, capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return {'commit': None, 'dirty': None}
    return {'commit': commit, 'dirty': bool(changed.strip())}


def default_retail() -> Path | None:
    """The user's game copy: $MCM2_EXE, else work/game/mcm2.exe when present."""
    if os.environ.get('MCM2_EXE'):
        return Path(os.environ['MCM2_EXE'])
    return DEFAULT_RETAIL if DEFAULT_RETAIL.is_file() else None


def build_game(vc6: Path, jobs: int, compile_only: bool = False,
               retail: Path | None = None, resources: bool = True,
               source_dir: Path | None = None) -> tuple[dict, Path]:
    if source_dir:
        check_source_dir(source_dir)
    config = ROOT / 'config/game_build.json'
    spec = json.loads(config.read_text())
    output = ROOT / 'work/game-build'
    output.mkdir(parents=True, exist_ok=True)
    build = Path(tempfile.mkdtemp(prefix='build-', dir=output))
    report = {'stage': 'toolchain', 'compiled': False, 'linked': False,
              'runtime_verified': False, 'build_directory': str(build),
              'source_dir': str(source_dir) if source_dir else None,
              'config_sha256': sha256_file(config), 'source_revision': source_revision(ROOT)}
    try:
        report['toolchain_hashes'] = verify_toolchain(vc6)
        runner = runner_kind()
        vc98 = infer_vc98_root(vc6)
        libdir = find_child_ci(vc98, 'lib')
        if libdir is None:
            raise ValueError('VC6 library directory missing')
        env = dict(os.environ)
        env['PYTHONPATH'] = str(ROOT)
        env['LIB'] = windows_path(libdir, runner)
        env['PATH'] = str(find_vc6_bin(vc6)) + os.pathsep + env.get('PATH', '')
        sources = source_files(ROOT, spec)
        resource_config(ROOT, spec)  # a malformed entry fails before anything compiles
        source_flags = compile_flags(ROOT, spec)
        outside = sorted(str(path) for path in source_flags if path not in sources)
        if outside:
            raise ValueError(f'compiler flags name sources outside the build: {outside}')
        includes = [ROOT / name for name in spec['includes']]
        report['profile'] = spec['profile']
        report['candidate_sources'] = spec.get('candidate_sources', [])
        report['bringup_flags'] = spec.get('bringup_flags', [])
        report['profile_sha256'] = sha256_file(ROOT / 'config/compile_profiles.json')
        report['headers'] = header_hashes(ROOT)
        report['stage'] = 'compile'
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            report['sources'] = list(pool.map(
                lambda source: compile_source(source, build, vc6, includes,
                                              spec['profile'], env, source_flags.get(source, ()), source_dir), sources))
        passed = sum(row['compiled'] for row in report['sources'])
        print(f'VC6 compiled {passed}/{len(sources)} C++ translation units')
        report['compiled'] = passed == len(sources)
        if not report['compiled'] or compile_only:
            return report, build
        report['stage'] = 'import_libraries'
        librarian = find_child_ci(find_vc6_bin(vc6), 'lib.exe')
        if librarian is None:
            raise ValueError('VC6 LIB.EXE missing')
        libraries = []
        report['import_libraries'] = []
        for name in spec['import_definitions']:
            definition = ROOT / name
            library = build / (definition.stem + '-imports.lib')
            row = run_command([*executable_command(librarian, runner), '/nologo',
                               '/MACHINE:I386', '/DEF:' + windows_path(definition, runner),
                               '/OUT:' + windows_path(library, runner)],
                              build, env, build / (definition.stem + '-imports.log'))
            row['definition_sha256'] = sha256_file(definition)
            report['import_libraries'].append(row)
            if row['returncode'] or not library.is_file():
                return report, build
            named = named_imports(definition)
            row['imported_by_name'] = undecorate_imports(library, named)
            if row['imported_by_name'] != len(named):
                raise ValueError(f'{definition.name}: {row["imported_by_name"]} of '
                                 f'{len(named)} named imports found in {library.name}')
            libraries.append(library)
        for name in spec['libraries']:
            library = find_child_ci(libdir, name)
            if library is None:
                raise ValueError(f'missing import library: {name}')
            libraries.append(library)
        report['stage'] = 'resources'
        report['resources'] = build_resources(build, vc6, runner, env, spec, retail, resources)
        if not report['resources']['built'] and 'reason' not in report['resources']:
            return report, build
        compiled_resources = ([Path(report['resources']['res'])]
                              if report['resources']['built'] else [])
        report['stage'] = 'link'
        alias_objects = []
        if spec.get('link_aliases'):
            alias_object = build / 'link-aliases.obj'
            write_alias_object(alias_object, spec['link_aliases'])
            alias_objects.append(alias_object)
        report['link'] = link_game(build, [Path(r['object']) for r in report['sources']] + alias_objects,
                                   libraries, vc6, runner, env, compiled_resources)
        report['linked'] = report['link']['linked']
        if report['linked']:
            report['stage'] = 'linked_runtime_unverified'
            if compiled_resources:
                report['resources']['rsrc'] = compare_images(
                    PEImage(report['link']['executable']), PEImage(retail))
        return report, build
    except (ValueError, OSError) as exc:
        report['error'] = str(exc)
        return report, build
    finally:
        (build / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
        (output / 'latest.json').write_text(json.dumps(report, indent=2) + '\n')


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--vc6-root', type=Path,
                        default=os.environ.get('VC6_ROOT', str(ROOT / 'work/vc6sp3-disc')))
    parser.add_argument('-j', '--jobs', type=int, default=4)
    parser.add_argument('--compile-only', action='store_true')
    parser.add_argument('--retail', type=Path, default=default_retail(),
                        help='the game copy the resource icons come from (default $MCM2_EXE)')
    parser.add_argument('--no-resources', action='store_true',
                        help='link without the resource script (no .rsrc section)')
    parser.add_argument('--source-dir', type=Path,
                        help='compile src/krusty2 through this junction to it, so __FILE__ spells '
                             'retail\'s path (D:\\aardvark\\VC\\krusty2)')
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error('--jobs must be positive')
    report, build = build_game(args.vc6_root.resolve(), args.jobs, args.compile_only,
                               args.retail, not args.no_resources, args.source_dir)
    print(f'Report: {build / "report.json"}')
    if report.get('error'):
        print(report['error'], file=sys.stderr)
    if args.compile_only and report['compiled']:
        print('Compilation passed; linking and gameplay remain unverified.')
        return 0
    resources = report.get('resources', {})
    if resources.get('built'):
        print(f'Resources: compiled {resources["script"]} with VC6 RC')
        for line in describe(resources['rsrc']) if 'rsrc' in resources else ():
            print(line)
    elif resources.get('reason'):
        print(f'Resources: none linked, {resources["reason"]}; the image has no .rsrc section.')
    elif resources:
        print(f'Resources: VC6 RC failed; see {resources.get("log")}', file=sys.stderr)
    if report['linked']:
        print(f'Linked {report["link"]["executable"]}; gameplay remains unverified.')
        return 0
    print(f'Game build failed during {report["stage"]}; see the report and logs.', file=sys.stderr)
    return 1


if __name__ == '__main__':
    raise SystemExit(main())
