#!/usr/bin/env python3
"""Fold one doc into another as a section, or rename it, and point every reference at it.

usage:
  PYTHONPATH=. python tools/merge_doc.py docs/SRC.md docs/DST.md [--title TEXT] [--write]

When DST does not exist the doc is renamed (git mv): its text and anchors are
unchanged and every reference names DST, anchors kept. DST may be in another
folder (docs/compiler/X.md): references then name it by its path from the
source's folder, so a prefix such as docs/ still holds, the moved doc's own
relative links are re-rooted, and a link that now leaves and re-enters its
folder (../compiler/Y.md from docs/compiler) is shortened (Y.md).

The source's text becomes the destination's last section: its title (the
source's first heading, or --title) a level-2 heading, its other headings one
level deeper. The destination's own headings and their anchors are unchanged,
since the section is appended. Each anchor of the source maps to the anchor
its heading has in the merged doc (GitHub slugs, repeats numbered, as
tools/doc_lint.py computes them).

Every tracked text file is then rewritten where it names the source:

  SRC.md#anchor   -> DST.md#mapped-anchor   (any path prefix kept)
  SRC.md          -> DST.md#section          in Markdown, C/C++ and other prose
                  -> DST.md                  in .py and .json, where it may be a path
  ](#anchor)      -> ](#mapped-anchor)       inside the moved text

An anchor the source does not have is kept as written (doc_lint reports it).
The source is then removed with git rm. Without --write nothing changes and
the plan is printed. Prove the result with `PYTHONPATH=. python
tools/doc_lint.py`.
"""
from __future__ import annotations

import argparse
import os
import posixpath
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from tools.doc_lint import ATX, anchors, content_lines  # noqa: E402

TEXT_SUFFIXES = {'.md', '.py', '.json', '.cpp', '.h', '.c', '.txt', '.yml', '.yaml', '.mk', ''}
PATH_ONLY_SUFFIXES = {'.py', '.json'}


def read(path: Path) -> tuple[str, str]:
    """(text with \\n line ends, the file's own line end)."""
    raw = path.read_bytes().decode('utf-8')
    return raw.replace('\r\n', '\n'), '\r\n' if '\r\n' in raw else '\n'


def write(path: Path, text: str, newline: str) -> None:
    path.write_bytes(text.replace('\n', newline).encode('utf-8'))


def demoted(src_text: str, title: str | None) -> tuple[str, str]:
    """(the section text, its title): the first heading becomes `## title`, the rest go one deeper."""
    lines = src_text.split('\n')
    heading_lines = {number for number, text in content_lines(lines) if text is not None and ATX.match(text)}
    out, section_title = [], None
    for index, line in enumerate(lines, 1):
        m = ATX.match(line) if index in heading_lines else None
        if m and section_title is None:
            raw = re.sub(r'(?:^|[ \t]+)#+$', '', m.group(2).strip()).strip()
            section_title = title or raw
            out.append('## ' + section_title)
        elif m:
            level = min(len(m.group(1)) + 1, 6)
            out.append('#' * level + m.group(2))
        else:
            out.append(line)
    if section_title is None:
        raise SystemExit('the source has no heading')
    return '\n'.join(out).strip('\n') + '\n', section_title


def plan(src: Path, dst: Path, title: str | None):
    src_text, _ = read(src)
    dst_text, dst_newline = read(dst)
    section, section_title = demoted(src_text, title)
    merged = dst_text.rstrip('\n') + '\n\n' + section
    old = anchors(src_text.split('\n'))
    new_all = anchors(merged.split('\n'))
    before = anchors(dst_text.split('\n'))
    if new_all[:len(before)] != before:
        raise SystemExit('merging would change an anchor of the destination')
    new = new_all[len(before):]
    if len(new) != len(old):
        raise SystemExit(f'heading count changed in the move ({len(old)} -> {len(new)})')
    mapping = dict(zip(old, new))
    # Links inside the moved text to its own anchors.
    moved = re.sub(r'\]\(#([A-Za-z0-9_-]+)\)',
                   lambda m: f'](#{mapping.get(m.group(1), m.group(1))})', section)
    merged = dst_text.rstrip('\n') + '\n\n' + moved
    return merged, dst_newline, mapping, new[0]


def tracked_files() -> list[Path]:
    out = subprocess.run(['git', 'ls-files', '-z'], cwd=ROOT, capture_output=True, check=True).stdout
    return [ROOT / p for p in out.decode('utf-8').split('\0') if p]


def substitute(text: str, src_name: str, dst_name: str, mapping: dict[str, str], section: str,
               path_only: bool) -> tuple[str, int]:
    """Rewrite the references to src_name in text. A Markdown link's text takes the
    bare new name; its target, and any other mention, the mapped anchor. dst_name
    may carry a folder (compiler/X.md); a link's text takes only its file name."""
    bare = r'(?<![\w-])' + re.escape(src_name) + r'(?![\w])(#[A-Za-z0-9_-]+)?'
    pattern = re.compile(r'\[([^\]\n]*)\]\(([^)\s]*)\)|' + bare)
    single = re.compile(bare)
    count = 0

    def target(m: re.Match) -> str:
        nonlocal count
        count += 1
        anchor = m.group(1)
        if anchor:
            return f'{dst_name}#{mapping.get(anchor[1:], anchor[1:])}'
        return dst_name if path_only or section is None else f'{dst_name}#{section}'

    def fix(m: re.Match) -> str:
        nonlocal count
        if m.group(0).startswith('[') and m.group(2) is not None:
            label, dest = m.group(1), m.group(2)
            new_dest = single.sub(target, dest)
            if new_dest == dest:
                return m.group(0)
            new_label = re.sub(r'(?<![\w-])' + re.escape(src_name) + r'(?![\w])', Path(dst_name).name, label)
            # A label naming the doc without .md takes the destination's bare name too.
            new_label = re.sub(r'(?<![\w-])' + re.escape(Path(src_name).stem) + r'(?![\w.])',
                               Path(dst_name).stem, new_label)
            return f'[{new_label}]({new_dest})'
        return target(re.match(bare, m.group(0)))
    return pattern.sub(fix, text), count


def self_links(text: str, dst_name: str) -> str:
    """A link from the merged doc to one of its own anchors needs no file name."""
    return re.sub(r'\]\(' + re.escape(dst_name) + r'#', '](#', text)


LINK_TARGET = re.compile(r'(\]\()([^)\s#]*)((?:#[^)\s]*)?\))')


def relative_link(target: str) -> bool:
    return bool(target) and not re.match(r'^[a-z][a-z0-9+.-]*:', target) and not target.startswith('/')


def reroot_links(text: str, prefix: str) -> str:
    """Put prefix (such as ../) before every relative link target."""
    return LINK_TARGET.sub(lambda m: m.group(1) + (prefix + m.group(2) if relative_link(m.group(2)) else m.group(2))
                           + m.group(3), text)


def tidy_links(text: str, folder: str) -> str:
    """Shorten a link target with .. segments to its plain path from folder (repo-relative)."""
    def fix(m: re.Match) -> str:
        target = m.group(2)
        if not relative_link(target) or '..' not in target.split('/'):
            return m.group(0)
        resolved = posixpath.normpath(posixpath.join(folder, target))
        return m.group(1) + posixpath.relpath(resolved, folder) + m.group(3)
    return LINK_TARGET.sub(fix, text)


def rewrite_references(src_name: str, dst_name: str, mapping: dict[str, str], section: str,
                       skip: set[Path]) -> dict[Path, tuple[str, str, int]]:
    changed = {}
    for path in tracked_files():
        if path in skip or path.suffix.lower() not in TEXT_SUFFIXES or not path.is_file():
            continue
        try:
            text, newline = read(path)
        except UnicodeDecodeError:
            continue
        if src_name not in text:
            continue
        new_text, count = substitute(text, src_name, dst_name, mapping, section,
                                     path.suffix.lower() in PATH_ONLY_SUFFIXES)
        if count:
            changed[path] = (new_text, newline, count)
    return changed


def rename(src: Path, dst: Path, apply: bool) -> int:
    text, newline = read(src)
    mapping = {anchor: anchor for anchor in anchors(text.split('\n'))}
    # The name references use: the destination's path from the source's folder.
    dst_ref = Path(os.path.relpath(dst, src.parent)).as_posix()
    changed = rewrite_references(src.name, dst_ref, mapping, None, {src})
    if dst.parent != src.parent:
        text = reroot_links(text, Path(os.path.relpath(src.parent, dst.parent)).as_posix() + '/')
    text, _ = substitute(text, src.name, dst_ref, mapping, None, False)
    folder = dst.parent.relative_to(ROOT).as_posix()
    text = self_links(tidy_links(text, folder), dst.name)
    for path, (new_text, nl, count) in list(changed.items()):
        if path.suffix.lower() == '.md':
            changed[path] = (tidy_links(new_text, path.parent.relative_to(ROOT).as_posix()), nl, count)
    print(f'{src.relative_to(ROOT).as_posix()} -> {dst.relative_to(ROOT).as_posix()} (renamed)')
    for path, (_, _, count) in sorted(changed.items()):
        print(f'  {path.relative_to(ROOT).as_posix()}: {count} reference(s)')
    if not apply:
        print('(dry run; --write applies)')
        return 0
    dst.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(['git', 'mv', '-f', src.relative_to(ROOT).as_posix(), dst.relative_to(ROOT).as_posix()],
                   cwd=ROOT, check=True)
    write(dst, text, newline)
    for path, (new_text, nl, _) in changed.items():
        write(path, new_text, nl)
    return 0


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description='Fold one doc into another as a section; rewrite references.')
    ap.add_argument('source')
    ap.add_argument('destination')
    ap.add_argument('--title', help='the section title (default: the source\'s first heading)')
    ap.add_argument('--write', action='store_true', help='apply (default: print the plan)')
    a = ap.parse_args(argv)
    src, dst = (ROOT / a.source).resolve(), (ROOT / a.destination).resolve()
    if src == dst or not src.is_file():
        raise SystemExit('give an existing doc and another name')
    if not dst.exists():
        return rename(src, dst, a.write)
    merged, newline, mapping, section = plan(src, dst, a.title)
    changed = rewrite_references(src.name, dst.name, mapping, section, {src, dst})
    # The destination's own references to the source become anchors within it.
    merged, _ = substitute(merged, src.name, dst.name, mapping, section, False)
    merged = self_links(merged, dst.name)
    print(f'{src.relative_to(ROOT).as_posix()} -> {dst.relative_to(ROOT).as_posix()}#{section}')
    for old, new in mapping.items():
        if old != new:
            print(f'  #{old} -> #{new}')
    for path, (_, _, count) in sorted(changed.items()):
        print(f'  {path.relative_to(ROOT).as_posix()}: {count} reference(s)')
    if not a.write:
        print('(dry run; --write applies)')
        return 0
    write(dst, merged, newline)
    for path, (text, nl, _) in changed.items():
        write(path, text, nl)
    subprocess.run(['git', 'rm', '-qf', src.relative_to(ROOT).as_posix()], cwd=ROOT, check=True)
    return 0


if __name__ == '__main__':
    sys.exit(main())
