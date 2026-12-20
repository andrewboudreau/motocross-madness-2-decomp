#!/usr/bin/env python3
"""The placeholder ledger: every name in src/krusty2 that still stands in for an
unknown one, with the reason it stays.

A placeholder is a declared member `field_0xNN...`, or any identifier containing
`Unknown` (`UnknownVirtualSlotN`, `UnknownMethodN`, `s_UnknownStatic578e8c`, ...).
Members are keyed `Owner::name` by the class, struct or union whose body declares
them; `Unknown` identifiers declared in a class body are keyed the same way, the
rest by their name alone. Comments and string literals are skipped.

config/placeholders.json maps each key to {"reason": ..., "doc": "DOC.md#anchor"}.
The reason says why the name stays (no evidence for a purpose, a name fixed by
retail's .bss or COMDAT order, ...) and the doc is where that is shown.

  --check    every placeholder has an entry and no entry is stale (exit 1 if not);
             with --strict every entry also needs a reason and a doc
  --sync     add missing keys with empty reasons, drop stale ones
  --list     print the placeholders, one per line, with their file
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
SOURCE = ROOT / "src" / "krusty2"
LEDGER = ROOT / "config" / "placeholders.json"

FIELD = re.compile(r"\bfield_0x[0-9A-Fa-f]+\w*")
UNKNOWN = re.compile(r"\b\w*Unknown\w*")
NOT_TYPES = {
    "delete", "return", "if", "case", "else", "sizeof", "goto", "new", "throw",
    "while", "for", "switch", "do", "typedef", "using", "operator",
}
TYPE_BEFORE = re.compile(r"([A-Za-z_][\w:<>]*)\s*[*&]*\s*(?:const\s*)?[*&]*\s*$")
QUALIFIER_END = re.compile(
    r"\b(?:unsigned|signed|const|struct|class|union|static|volatile|extern|enum|mutable)$")
LEADING_DECL = re.compile(
    r"^\s*(?:(?:unsigned|signed|const|struct|class|union|static|volatile|mutable)\s+)*"
    r"[A-Za-z_][\w:<>]*\s*[*&]*\s*\w+")
SDK_NAMES = {"IUnknown", "LPUNKNOWN"}
CLASS_HEAD = re.compile(r"\b(struct|class|union)\s+(?:__declspec\([^)]*\)\s*)?(\w+)?")
STRING_OR_COMMENT = re.compile(
    r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)


def strip(text: str) -> str:
    """Blank comments and literals, keeping line breaks and offsets."""
    def blank(m: re.Match) -> str:
        return re.sub(r"[^\n]", " ", m.group(0))
    return STRING_OR_COMMENT.sub(blank, text)


def source_files(root: Path) -> list[Path]:
    src = root / "src" / "krusty2"
    return sorted(p for p in src.rglob("*") if p.suffix in (".h", ".cpp"))


def is_declaration(code: str, start: int, end: int) -> bool:
    """A field name directly preceded by a type and followed by ; , [ : = or )."""
    line_start = code.rfind("\n", 0, start) + 1
    before = code[line_start:start]
    if re.search(r"(->|\.|::)\s*$", before):
        return False
    after = code[end:end + 40].lstrip()
    if before.rstrip().endswith(",") and LEADING_DECL.match(before) and "(" not in before:
        # the second name of `char field_0x08[0x0c], field_0x14;`
        return bool(after) and after[0] in ";,[:="
    m = TYPE_BEFORE.search(before)
    if not m or m.group(1) in NOT_TYPES or "&&" in before[m.end(1):]:
        return False
    prefix = before[:m.start()].rstrip()
    if prefix and prefix[-1] not in "(,{;:" and not QUALIFIER_END.search(prefix):
        return False
    if re.search(r"\b(?:if|while|for|switch|return|sizeof)\s*\($", prefix):
        return False
    return bool(after) and after[0] in ";,[:=)"


def scan_file(path: Path, root: Path) -> dict[str, str]:
    """Map each placeholder key declared or used in this file to the file."""
    code = strip(path.read_text(encoding="utf-8", errors="replace"))
    rel = path.relative_to(root).as_posix()
    found: dict[str, str] = {}
    # Owner of each offset: a stack of class names pushed at the brace that opens
    # a class body, None for any other brace.
    owners: list[str | None] = []
    owner_at: list[tuple[int, str | None]] = []
    last = 0
    for m in re.finditer(r"[{};]", code):
        ch = m.group(0)
        if ch == "{":
            head = code[last:m.start()]
            cm = None
            for cm in CLASS_HEAD.finditer(head):
                pass
            name = None
            if cm and not re.search(r"[()]", head[cm.end():]):
                name = cm.group(2) or (owners[-1] if owners else None)
            owners.append(name)
        elif ch == "}":
            if owners:
                owners.pop()
        last = m.end()
        owner_at.append((m.end(), owners[-1] if owners else None))

    def owner(offset: int) -> str | None:
        lo, hi = 0, len(owner_at)
        while lo < hi:
            mid = (lo + hi) // 2
            if owner_at[mid][0] <= offset:
                lo = mid + 1
            else:
                hi = mid
        return owner_at[lo - 1][1] if lo else None

    for m in FIELD.finditer(code):
        if is_declaration(code, m.start(), m.end()):
            o = owner(m.start())
            found[f"{o}::{m.group(0)}" if o else m.group(0)] = rel
    for m in UNKNOWN.finditer(code):
        name = m.group(0)
        if name in SDK_NAMES:
            continue
        o = owner(m.start())
        if o and o != name:
            found.setdefault(f"{o}::{name}", rel)
        else:
            found.setdefault(name, rel)
    return found


def scan(root: Path = ROOT) -> dict[str, str]:
    """All placeholder keys with the first file that declares or names them."""
    keys: dict[str, str] = {}
    for path in source_files(root):
        for key, rel in scan_file(path, root).items():
            keys.setdefault(key, rel)
    # An Unknown name seen bare in one file and owned in another is one placeholder:
    # keep the owned key.
    owned = {k.split("::", 1)[1] for k in keys if "::" in k}
    for k in [k for k in keys if "::" not in k and not k.startswith("field_0x")]:
        if k in owned:
            del keys[k]
    return dict(sorted(keys.items()))


def load(path: Path = LEDGER) -> dict:
    if not path.exists():
        return {}
    return json.loads(path.read_text(encoding="utf-8"))


def save(data: dict, path: Path = LEDGER) -> None:
    text = json.dumps(dict(sorted(data.items())), indent=1, ensure_ascii=False) + "\n"
    path.write_text(text, encoding="utf-8", newline="\n")


_ANCHORS: dict[Path, list[str]] = {}


def doc_problem(doc: str, root: Path) -> str | None:
    """None if DOC.md#anchor names a doc under docs/ and one of its headings."""
    name, _, anchor = doc.partition("#")
    path = root / "docs" / name
    if not path.is_file():
        return f"doc {doc} does not exist"
    if anchor:
        if path not in _ANCHORS:
            import doc_lint
            _ANCHORS[path] = doc_lint.anchors(path.read_text(encoding="utf-8").split("\n"))
        if anchor not in _ANCHORS[path]:
            return f"doc {doc}: no such heading"
    return None


def problems(keys: dict[str, str], ledger: dict, strict: bool, root: Path = ROOT) -> list[str]:
    out = []
    for k, rel in keys.items():
        if k not in ledger:
            out.append(f"{k} ({rel}): no ledger entry")
    for k in ledger:
        if k not in keys:
            out.append(f"{k}: stale ledger entry (no longer in the source)")
    for k, entry in ledger.items():
        doc = entry.get("doc", "")
        if doc:
            problem = doc_problem(doc, root)
            if problem:
                out.append(f"{k}: {problem}")
        if strict and k in keys and not (entry.get("reason") and doc):
            out.append(f"{k} ({keys[k]}): no reason recorded")
    return out


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--strict", action="store_true")
    ap.add_argument("--sync", action="store_true")
    ap.add_argument("--list", action="store_true")
    args = ap.parse_args(argv)
    keys = scan()
    ledger = load()
    if args.list:
        for k, rel in keys.items():
            print(f"{k}\t{rel}")
        return 0
    if args.sync:
        for k in keys:
            ledger.setdefault(k, {"reason": "", "doc": ""})
        for k in [k for k in ledger if k not in keys]:
            del ledger[k]
        save(ledger)
    found = problems(keys, ledger, args.strict)
    pending = sum(1 for k in keys if not (ledger.get(k, {}).get("reason")))
    for p in found:
        print(p)
    print(f"{len(keys)} placeholders, {len(keys) - pending} with a reason, {pending} without")
    return 1 if (args.check or args.sync) and found else 0


if __name__ == "__main__":
    sys.exit(main())
