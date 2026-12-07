#!/usr/bin/env python3
"""Find references in the tracked Markdown to files and headings that do not exist, against a ratchet baseline.

usage:
  PYTHONPATH=. python tools/doc_lint.py                # check the docs against the baseline
  PYTHONPATH=. python tools/doc_lint.py --list         # every dead reference, with its likely new path
  PYTHONPATH=. python tools/doc_lint.py --summary      # totals per rule beside the baseline's
  PYTHONPATH=. python tools/doc_lint.py --file PATH    # one doc's dead references
  PYTHONPATH=. python tools/doc_lint.py --update [--allow-increase]
  options: --json (machine-readable), --baseline FILE, --root DIR

Every tracked *.md file (git ls-files) is read without rendering it. Fenced
code blocks and YAML front matter are skipped. Two kinds of reference are
checked:

  link       a Markdown link or image with a relative target, [text](path) or
             [text](path#anchor), resolved against the citing file's folder
             (a target that starts with / against the repository root)
  code span  an inline code span that is a repository path: its first word
             starts with a tracked top-level folder (src/, tools/, docs/,
             tests/, config/, ...) and resolves against the root, or it is a
             bare NAME.md, looked up in the citing file's folder, then the
             root, then docs/

Skipped: URLs (a scheme or //), ignored or generated locations (work/,
analysis/, generated/, input/, toolchains/, _site/, .claude/worktrees/ and
whatever .gitignore ignores), globs and placeholders (*, ?, <...>, {...}, |,
XXXX, ..., $VAR, %VAR%). A line number after a path (file.cpp:123,
file.cpp:12-30) is dropped and the file checked, as is a code span's #anchor;
a link's #anchor is checked only in a Markdown file.

Rules (a finding is one dead target on a line, however often the line cites it):

  dead-path    nothing at the resolved path is tracked: no file, and no folder holding one
  dead-anchor  a link's #anchor into a tracked Markdown file names no heading in it

Paths are compared with the tracked names case-sensitively, as GitHub links
are, so BikeRace.cpp is dead once the file is bikerace.cpp, even where the
file system ignores case. Anchors follow GitHub's slugs: the heading's text
in lower case, punctuation dropped, spaces to hyphens, -1, -2, ... appended
for repeats. A dead path is listed with its likely new path when a rename in
Git history leads from it to a tracked file, or when exactly one tracked file
or folder has its name (ignoring case when none has it exactly); a dead anchor
with the closest anchor of its file.

config/doc_lint_baseline.json holds the allowed count per citing file and
rule; a file or rule it does not list allows none. Exit 0 when no count is
above the baseline; 1 when one is (each file and rule is named with its new
findings, those on lines `git diff` marks as added since the commit that last
changed the baseline), or when --update would raise a count without
--allow-increase; 2 for bad input (a missing or malformed baseline, a --file
that is not a tracked Markdown file under the root). --update rewrites the
baseline to the current counts. A renamed doc needs --allow-increase, because
its counts move to another path.
"""
from __future__ import annotations

import argparse
import bisect
import difflib
import html
import json
import posixpath
import re
import subprocess
import sys
import unicodedata
import urllib.parse
from dataclasses import asdict, dataclass, replace
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASELINE = ROOT / 'config/doc_lint_baseline.json'
sys.path.insert(0, str(ROOT))

from tools.style_lint import added_lines, git  # noqa: E402


@dataclass(frozen=True)
class Rule:
    id: str
    description: str


RULES = (
    Rule('dead-path', 'nothing at the resolved path is tracked: no file, and no folder holding one'),
    Rule('dead-anchor', "a link's #anchor into a tracked Markdown file names no heading in it"),
)
RULE_IDS = tuple(rule.id for rule in RULES)

# Locations that hold generated or private files; nothing in them is tracked.
LOCAL_PREFIXES = ('work/', 'analysis/', 'generated/', 'input/', 'toolchains/', '_site/',
                  '.claude/worktrees/')
LOCAL_PARTS = {'__pycache__', '.git'}
PLACEHOLDER = re.compile(r'[*?<>{}|$%\u2026]|\.\.\.|XXX')
URL = re.compile(r'^(?:[A-Za-z][A-Za-z0-9+.-]*:|//)')
LINE_SUFFIX = re.compile(r':\d+(?:[-:]\d+)*$')
BARE_DOC = re.compile(r'^[^/\\\s]+\.md$', re.I)


@dataclass(frozen=True)
class Reference:
    line: int
    column: int
    source: str                 # 'link' or 'code'
    target: str                 # as written
    paths: tuple[str, ...]      # repository-relative candidates, any one tracked will do ('' is the root)
    anchor: str | None = None   # a link's #anchor, percent-decoded


@dataclass(frozen=True)
class Finding:
    rule: str
    line: int
    target: str                 # as written
    path: str                   # repository-relative, the first candidate
    hint: str = ''              # likely new path (dead-path) or closest anchor (dead-anchor)


# ---------------------------------------------------------------------------
# Markdown: blocks outside code, then code spans, links and headings in them.

FENCE_OPEN = re.compile(r'^\s*(`{3,}|~{3,})(.*)$')
ATX = re.compile(r'^ {0,3}(#{1,6})(?=[ \t]|$)(.*)$')
SETEXT = re.compile(r'^ {0,3}(?:=+|-+)[ \t]*$')
NEW_BLOCK = re.compile(r'^\s*(?:[-*+][ \t]|\d+[.)][ \t]|\|)')


def lines_of(text: str) -> list[str]:
    return text.replace('\r\n', '\n').replace('\r', '\n').split('\n')


def content_lines(lines: list[str]):
    """(line number, text) of each line outside YAML front matter and fenced code blocks.
    Fence lines and blank lines come through as None, so callers see the breaks."""
    start = 0
    if lines and lines[0].strip() == '---':
        for n in range(1, len(lines)):
            if lines[n].strip() in ('---', '...'):
                start = n + 1
                break
    fence = None
    for n in range(start, len(lines)):
        text = lines[n]
        if fence:
            m = re.match(r'^\s*(`{3,}|~{3,})[ \t]*$', text)
            if m and m.group(1)[0] == fence[0] and len(m.group(1)) >= len(fence):
                fence = None
            yield n + 1, None
            continue
        m = FENCE_OPEN.match(text)
        if m and not (m.group(1)[0] == '`' and '`' in m.group(2)):
            fence = m.group(1)
            yield n + 1, None
            continue
        yield n + 1, (text if text.strip() else None)


def blocks(lines: list[str]) -> list[tuple[int, str]]:
    """(first line, text) of each run of inline content: a paragraph, a heading, a table row or a
    list item. Code spans and links do not cross these."""
    out: list[tuple[int, list[str]]] = []
    current: list[str] | None = None
    for number, text in content_lines(lines):
        if text is None:
            current = None
            continue
        heading = ATX.match(text)
        if current is None or heading or NEW_BLOCK.match(text) or text.lstrip().startswith('|'):
            current = [text]
            out.append((number, current))
            if heading:
                current = None
        else:
            current.append(text)
    return [(number, '\n'.join(texts)) for number, texts in out]


def code_spans(text: str) -> list[tuple[int, int, str]]:
    """(start, end, content) of each code span, as CommonMark pairs backtick runs. A backslash
    escapes a backtick outside a span; inside one it is literal."""
    spans = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '\\':
            i += 2
            continue
        if c != '`':
            i += 1
            continue
        j = i
        while j < n and text[j] == '`':
            j += 1
        run, k, close = j - i, j, -1
        while True:
            k = text.find('`', k)
            if k < 0:
                break
            m = k
            while m < n and text[m] == '`':
                m += 1
            if m - k == run:
                close = k
                break
            k = m
        if close < 0:
            i = j               # an unmatched run is literal text
            continue
        content = text[j:close].replace('\n', ' ')
        if len(content) >= 2 and content[0] == ' ' and content[-1] == ' ' and content.strip():
            content = content[1:-1]
        spans.append((i, close + run, content))
        i = close + run
    return spans


def masked(text: str, spans: list[tuple[int, int, str]]) -> str:
    """`text` with code spans and backslash escapes blanked, offsets kept, for the link scan."""
    chars = list(text)
    for start, end, _ in spans:
        chars[start:end] = 'x' * (end - start)
    i = 0
    while i < len(chars) - 1:
        if chars[i] == '\\':
            chars[i] = chars[i + 1] = 'x'
            i += 2
        else:
            i += 1
    return ''.join(chars)


LINK = re.compile(r'''
    !?\[(?:[^\[\]]|\[[^\[\]]*\])*\]                     # [text], one level of nested brackets
    \(\s*
    (?: <(?P<angle>[^<>\n]*)>                           # <destination>
      | (?P<bare>(?:[^\s()]|\([^\s()]*\))*) )          # destination, balanced parentheses
    (?:\s+(?:"[^"]*"|'[^']*'|\([^()]*\)))?             # "title"
    \s*\)
''', re.X)


def inline_references(text: str):
    """('code', offset, content) and ('link', offset, destination) of a block's text. Every
    `[` is tried, so an image inside a link's text ([![badge](a.svg)](b)) is found too."""
    spans = code_spans(text)
    for start, _, content in spans:
        yield 'code', start, content
    hidden = masked(text, spans)
    seen = set()
    for bracket in re.finditer(r'\[', hidden):
        m = LINK.match(hidden, bracket.start())
        if m:
            group = 'angle' if m.group('angle') is not None else 'bare'
            if m.start(group) not in seen:
                seen.add(m.start(group))
                yield 'link', m.start(group), text[m.start(group):m.end(group)]


def offset_line(starts: list[int], offset: int) -> int:
    return bisect.bisect_right(starts, offset)


# ---------------------------------------------------------------------------
# Headings and GitHub's anchors.

INLINE_LINK = re.compile(r'(!?)\[((?:[^\[\]]|\[[^\[\]]*\])*)\]\([^()\s]*(?:\([^()\s]*\))?[^()]*\)')
HTML_TAG = re.compile(r'</?[A-Za-z][^<>]*>')
UNDERSCORE_EMPHASIS = re.compile(r'(?<!\w)(_{1,3})(?=\S)(.+?)(?<=\S)\1(?!\w)')
ESCAPE = re.compile(r'\\([!-/:-@\[-`{-~])')


def heading_text(raw: str) -> str:
    """The text GitHub renders for a heading's inline content: code literal, markup gone."""
    spans = code_spans(raw)
    pieces, pos = [], 0
    for start, end, content in spans:
        pieces.append(('text', raw[pos:start]))
        pieces.append(('code', content))
        pos = end
    pieces.append(('text', raw[pos:]))
    out = []
    for kind, piece in pieces:
        if kind == 'code':
            out.append(piece)
            continue
        piece = INLINE_LINK.sub(lambda m: '' if m.group(1) else m.group(2), piece)
        piece = HTML_TAG.sub('', piece)
        piece = UNDERSCORE_EMPHASIS.sub(r'\2', piece)
        piece = html.unescape(ESCAPE.sub(r'\1', piece))
        out.append(piece)
    return ''.join(out)


def github_slug(text: str) -> str:
    """github-slugger: lower case; keep letters, marks, digits, `_` and `-`; spaces to hyphens."""
    out = []
    for ch in text.strip().lower():
        if ch == ' ':
            out.append('-')
        elif ch == '-' or ch == '_':
            out.append(ch)
        else:
            category = unicodedata.category(ch)
            if category[0] in 'LM' or category in ('Nd', 'Nl', 'Pc'):
                out.append(ch)
    return ''.join(out)


def headings(lines: list[str]) -> list[tuple[int, str]]:
    """(line number, inline text) of each ATX and setext heading, in order, outside code and front
    matter; a setext heading is numbered by its text line."""
    found = []
    previous = None             # the last paragraph line and its number, for a setext underline
    for number, text in content_lines(lines):
        if text is None:
            previous = None
            continue
        m = ATX.match(text)
        if m:
            title = m.group(2).strip()
            title = re.sub(r'(?:^|[ \t]+)#+$', '', title).strip()
            found.append((number, title))
            previous = None
        elif SETEXT.match(text) and previous is not None:
            found.append((previous[0], previous[1].strip()))
            previous = None
        else:
            previous = None if NEW_BLOCK.match(text) or text.lstrip().startswith('>') else (number, text)
    return found


def heading_titles(lines: list[str]) -> list[str]:
    """The inline text of each ATX and setext heading, in order, outside code and front matter."""
    return [title for _, title in headings(lines)]


def anchors(lines: list[str]) -> list[str]:
    """The anchors GitHub gives the headings of a Markdown file, repeats numbered."""
    occurrences: dict[str, int] = {}
    out = []
    for title in heading_titles(lines):
        slug = original = github_slug(heading_text(title))
        while slug in occurrences:
            occurrences[original] += 1
            slug = f'{original}-{occurrences[original]}'
        occurrences[slug] = 0
        out.append(slug)
    return out


# ---------------------------------------------------------------------------
# References: what each one names, and whether it is skipped.

def is_local(path: str) -> bool:
    """A generated, ignored or private location: nothing there is tracked by design."""
    probe = path + '/'
    return probe.startswith(LOCAL_PREFIXES) or any(part in LOCAL_PARTS for part in path.split('/'))


def normalise(path: str) -> str:
    """A repository-relative path without . and .. steps, '' for the root ('../x' when it
    leaves the repository, where nothing is tracked)."""
    norm = posixpath.normpath(path) if path else '.'
    return '' if norm == '.' else norm


def link_reference(doc: str, line: int, column: int, destination: str) -> Reference | None:
    """The reference a link destination makes, or None for a URL, a placeholder or a local file."""
    target = destination.strip()
    if not target or URL.match(target):
        return None
    path, _, anchor = target.partition('#')
    path = urllib.parse.unquote(path.split('?', 1)[0])
    if PLACEHOLDER.search(path):
        return None
    if path:
        base = '' if path.startswith('/') else posixpath.dirname(doc)
        resolved = normalise(posixpath.join(base, path.lstrip('/')))
    else:
        resolved = doc            # #anchor in the citing file
    if is_local(resolved):
        return None
    return Reference(line, column, 'link', target, (resolved,), urllib.parse.unquote(anchor) or None)


def code_reference(doc: str, line: int, column: int, content: str,
                   top_dirs: set[str]) -> Reference | None:
    """The reference a code span makes when it is a repository path, else None."""
    words = content.split()
    if not words:
        return None
    word = words[0]
    path = LINE_SUFFIX.sub('', word.split('#', 1)[0]).rstrip(',;:')
    if not path or PLACEHOLDER.search(path) or '\\' in path:
        return None
    if '/' in path:
        if path.split('/', 1)[0] not in top_dirs:
            return None
        resolved = normalise(path)
        if resolved.startswith('../') or is_local(resolved):
            return None
        return Reference(line, column, 'code', word, (resolved,))
    if BARE_DOC.match(path):
        here = posixpath.dirname(doc)
        candidates = tuple(dict.fromkeys(posixpath.join(base, path) if base else path
                                         for base in (here, '', 'docs')))
        return Reference(line, column, 'code', word, candidates)
    return None


def references(doc: str, text: str, top_dirs: set[str]) -> list[Reference]:
    """Every checked reference of a Markdown file, in the order they appear."""
    out = []
    for first, block in blocks(lines_of(text)):
        starts = [0] + [m.end() for m in re.finditer('\n', block)]
        for source, offset, value in inline_references(block):
            index = offset_line(starts, offset) - 1
            line, column = first + index, offset - starts[index]
            ref = (link_reference(doc, line, column, value) if source == 'link'
                   else code_reference(doc, line, column, value, top_dirs))
            if ref is not None:
                out.append(ref)
    return sorted(out, key=lambda r: (r.line, r.column))


# ---------------------------------------------------------------------------
# The tree.

class Tree:
    """The tracked files of a checkout (every file on disk when it is not a git checkout)."""

    def __init__(self, root: Path):
        self.root = root
        listed = git(root, 'ls-files', '-z')
        self.is_git = listed is not None
        if listed is None:
            names = [p.relative_to(root).as_posix() for p in root.rglob('*')
                     if p.is_file() and '.git' not in p.relative_to(root).parts]
        else:
            names = [name for name in listed.split('\0') if name]
        self.files = set(names)
        self.dirs = {''}
        for name in names:
            parts = name.split('/')
            for n in range(1, len(parts)):
                self.dirs.add('/'.join(parts[:n]))
        self.top_dirs = {name.split('/', 1)[0] for name in names if '/' in name}
        self.docs = sorted(name for name in names if name.lower().endswith('.md')
                           and (root / name).is_file())
        self._anchors: dict[str, list[str]] = {}
        self._renames: dict[str, str] | None = None
        self._by_name: dict[str, list[str]] | None = None

    def exists(self, path: str) -> bool:
        return path in self.files or path in self.dirs

    def text(self, name: str) -> str:
        return (self.root / name).read_bytes().decode('utf-8', 'replace')

    def anchors(self, doc: str) -> list[str]:
        if doc not in self._anchors:
            self._anchors[doc] = anchors(lines_of(self.text(doc)))
        return self._anchors[doc]

    def ignored(self, paths: list[str]) -> set[str]:
        """Those of `paths` that .gitignore ignores, as a file or as a folder. A folder is probed
        through a child, because git 2.50 matches any path that ends in / against a blank line."""
        if not self.is_git or not paths:
            return set()
        child = '/doc-lint-probe'
        probes = sorted({p for path in paths for p in (path, path + child)})
        try:
            result = subprocess.run(['git', '-C', str(self.root), 'check-ignore', '--stdin', '-z'],
                                    input='\0'.join(probes) + '\0', capture_output=True,
                                    text=True, encoding='utf-8', errors='replace')
        except OSError:
            return set()
        hits = {name[:-len(child)] if name.endswith(child) else name
                for name in result.stdout.split('\0') if name}
        return {path for path in paths if path in hits}

    # Where a dead path went.

    def renames(self) -> dict[str, str]:
        """old path -> new path of every rename in history, the latest one winning."""
        if self._renames is None:
            self._renames = {}
            log = git(self.root, '-c', 'core.quotePath=false', 'log', '-M', '--diff-filter=R',
                      '--name-status', '--format=') or ''
            for row in reversed(log.splitlines()):
                fields = row.split('\t')
                if len(fields) == 3 and fields[0].startswith('R'):
                    self._renames[fields[1]] = fields[2]
        return self._renames

    def followed(self, path: str) -> str | None:
        """The tracked file a chain of renames leads `path` to."""
        renames, seen = self.renames(), set()
        while path in renames and path not in seen:
            seen.add(path)
            path = renames[path]
            if path in self.files:
                return path
        return None

    def moved_folder(self, folder: str) -> str | None:
        """The one tracked folder that the renamed files of `folder` all went to."""
        prefix, targets = folder + '/', set()
        for old in self.renames():
            if old.startswith(prefix):
                new = self.followed(old)
                tail = old[len(prefix):]
                if new and new.endswith('/' + tail):
                    targets.add(new[:-len(tail) - 1])
        return targets.pop() if len(targets) == 1 else None

    def same_name(self, path: str) -> str | None:
        """The one tracked file or folder named as `path` is, exactly or else ignoring case."""
        if self._by_name is None:
            self._by_name = {}
            for name in sorted(self.files | self.dirs):
                if name:
                    self._by_name.setdefault(posixpath.basename(name).lower(), []).append(name)
        base = posixpath.basename(path)
        found = self._by_name.get(base.lower(), [])
        exact = [name for name in found if posixpath.basename(name) == base]
        for group in (exact, found):
            if len(group) == 1:
                return group[0]
            if group:
                return None
        return None

    def likely_path(self, path: str) -> str:
        return (self.followed(path) or (path not in self.renames() and self.moved_folder(path))
                or self.same_name(path) or '')


def closest_anchor(anchor: str, choices: list[str]) -> str:
    found = difflib.get_close_matches(anchor, choices, n=1, cutoff=0.6)
    return '#' + found[0] if found else ''


# ---------------------------------------------------------------------------
# Findings.

def scan_doc(tree: Tree, doc: str) -> list[Finding]:
    """The dead references of one Markdown file in the order they appear, without hints."""
    found: dict[tuple[str, int, str], Finding] = {}
    for ref in references(doc, tree.text(doc), tree.top_dirs):
        alive = [path for path in ref.paths if tree.exists(path)]
        if not alive:
            key = ('dead-path', ref.line, ref.paths[0])
            found.setdefault(key, Finding('dead-path', ref.line, ref.target, ref.paths[0]))
            continue
        target = alive[0]
        if ref.anchor and target in tree.files and target.lower().endswith('.md'):
            if ref.anchor not in tree.anchors(target):
                key = ('dead-anchor', ref.line, f'{target}#{ref.anchor}')
                found.setdefault(key, Finding('dead-anchor', ref.line, ref.target, target))
    return list(found.values())


def scan_tree(tree: Tree, docs: list[str] | None = None) -> dict[str, list[Finding]]:
    """{doc: findings}; dead paths that .gitignore ignores are dropped."""
    names = tree.docs if docs is None else docs
    findings = {doc: scan_doc(tree, doc) for doc in names}
    dead = [f.path for found in findings.values() for f in found if f.rule == 'dead-path']
    ignored = tree.ignored(sorted(set(dead)))
    if ignored:
        findings = {doc: [f for f in found if not (f.rule == 'dead-path' and f.path in ignored)]
                    for doc, found in findings.items()}
    return findings


def with_hints(tree: Tree, findings: list[Finding]) -> list[Finding]:
    """`findings` with the likely new path of each dead path and the closest anchor of each
    dead anchor."""
    out = []
    for f in findings:
        if f.rule == 'dead-path':
            hint = tree.likely_path(f.path) if not f.path.startswith('../') else ''
        else:
            hint = closest_anchor(f.target.partition('#')[2], tree.anchors(f.path))
        out.append(replace(f, hint=hint))
    return out


def describe(doc: str, f: Finding) -> str:
    """`file:line: dead path: target`, and the hint."""
    text = f'{doc}:{f.line}: {f.rule.replace("-", " ")}: {f.target}'
    if f.rule == 'dead-path' and f.path not in (f.target, f.target.rstrip('/')):
        text += f' ({f.path})'
    if f.hint:
        text += f' -> likely {f.hint}' if f.rule == 'dead-path' else f' -> closest {f.hint}'
    return text


def counts(findings: list[Finding]) -> dict[str, int]:
    out: dict[str, int] = {}
    for f in findings:
        out[f.rule] = out.get(f.rule, 0) + 1
    return {rule: out[rule] for rule in RULE_IDS if rule in out}


# ---------------------------------------------------------------------------
# The baseline.

class InputError(ValueError):
    """Bad input (exit 2): a missing or malformed baseline, an unusable --file."""


def load_baseline(path: Path) -> dict[str, dict[str, int]]:
    """{doc: {rule: allowed count}}, validated; zero counts dropped."""
    try:
        data = json.loads(path.read_text(encoding='utf-8'))
    except FileNotFoundError:
        raise InputError(f'{path}: missing; create it with --update --allow-increase') from None
    except (OSError, ValueError) as exc:
        raise InputError(f'{path}: {exc}') from None
    files = data.get('files') if isinstance(data, dict) else None
    if not isinstance(files, dict):
        raise InputError(f'{path}: "files" must map each doc to its rule counts')
    out = {}
    for name, rules in files.items():
        if not isinstance(rules, dict):
            raise InputError(f'{path}: {name}: the counts must be an object')
        if '\\' in name or name.startswith('/') or ':' in name:
            raise InputError(f'{path}: {name}: use a repository-relative path with /')
        for rule, count in rules.items():
            if rule not in RULE_IDS:
                raise InputError(f'{path}: {name}: unknown rule {rule!r}')
            if not isinstance(count, int) or isinstance(count, bool) or count < 0:
                raise InputError(f'{path}: {name}: {rule} must be a count, not {count!r}')
        out[name] = {rule: rules[rule] for rule in RULE_IDS if rules.get(rule)}
    return out


NOTES = ('Ratchet baseline for tools/doc_lint.py: per tracked Markdown file, the number of dead '
         'path and dead anchor references it holds. static_check fails when a count rises above '
         'its entry; a file or rule not listed allows none. Lower the counts with '
         '`python tools/doc_lint.py --update`; raising one needs --allow-increase '
         '(the rules are in the tool\'s docstring).')


def render_baseline(current: dict[str, dict[str, int]]) -> str:
    rows = [f'    {json.dumps(name)}: {json.dumps(rules)}'
            for name, rules in sorted(current.items()) if rules]
    return ('{\n  "notes": ' + json.dumps(NOTES) + ',\n  "files": {\n' + ',\n'.join(rows)
            + ('\n' if rows else '') + '  }\n}\n')


@dataclass(frozen=True)
class Change:
    file: str
    rule: str
    count: int
    allowed: int


def compare(current: dict[str, dict[str, int]], baseline: dict[str, dict[str, int]],
            files: list[str] | None = None) -> tuple[list[Change], list[Change]]:
    """(increases, decreases) of the current counts against the baseline, for `files` or all."""
    names = sorted(set(current) | set(baseline)) if files is None else files
    up, down = [], []
    for name in names:
        for rule in RULE_IDS:
            count = current.get(name, {}).get(rule, 0)
            allowed = baseline.get(name, {}).get(rule, 0)
            if count != allowed:
                (up if count > allowed else down).append(Change(name, rule, count, allowed))
    return up, down


def totals(current: dict[str, dict[str, int]]) -> dict[str, int]:
    return {rule: sum(rules.get(rule, 0) for rules in current.values()) for rule in RULE_IDS}


# ---------------------------------------------------------------------------
# Reports.

def new_findings(findings: list[Finding], rule: str, added: set[int] | None) -> tuple[list[Finding], bool]:
    """The rule's findings on added lines, and whether that set was found (else all of them)."""
    mine = [f for f in findings if f.rule == rule]
    if added is None:
        return mine, True
    fresh = [f for f in mine if f.line in added]
    return (fresh, True) if fresh else (mine, False)


def render_increases(tree: Tree, baseline_path: Path, increases: list[Change],
                     findings: dict[str, list[Finding]], limit: int = 20) -> tuple[str, dict]:
    """The failure report, and its new findings per (file, rule) for --json."""
    lines, new = [], {}
    added_cache: dict[str, set[int] | None] = {}
    for change in increases:
        if change.file not in added_cache:
            added_cache[change.file] = added_lines(tree.root, change.file, baseline_path)
        fresh, located = new_findings(findings.get(change.file, []), change.rule,
                                      added_cache[change.file])
        fresh = with_hints(tree, fresh)
        new[change.file, change.rule] = fresh
        lines.append(f'{change.file}: {change.rule} {change.count} > {change.allowed} allowed')
        if not located:
            lines.append('  (no dead reference is on a line new since the baseline commit; all are listed)')
        for f in fresh[:limit]:
            lines.append('  ' + describe(change.file, f))
        if len(fresh) > limit:
            lines.append(f'  ... and {len(fresh) - limit} more (--file {change.file})')
    return '\n'.join(lines), new


def render_summary(current: dict[str, dict[str, int]], baseline: dict[str, dict[str, int]],
                   scanned: int) -> str:
    now, then = totals(current), totals(baseline)
    out = [f'{"rule":<12} {"refs":>6} {"baseline":>8} {"change":>7}  description']
    for rule in RULES:
        out.append(f'{rule.id:<12} {now[rule.id]:>6} {then[rule.id]:>8} '
                   f'{now[rule.id] - then[rule.id]:>+7}  {rule.description}')
    out.append(f'{"total":<12} {sum(now.values()):>6} {sum(then.values()):>8} '
               f'{sum(now.values()) - sum(then.values()):>+7}')
    flagged = sum(1 for rules in current.values() if rules)
    out.append(f'{flagged} of {scanned} docs have dead references')
    return '\n'.join(out)


@dataclass
class CheckResult:
    ok: bool
    report: str                 # the failure report ('' when ok)
    verdict: str                # one line
    increases: list[Change]
    decreases: list[Change]
    new: dict                   # (file, rule) -> new findings


def check(root: Path = ROOT, baseline_path: Path = BASELINE,
          findings: dict[str, list[Finding]] | None = None,
          baseline: dict[str, dict[str, int]] | None = None,
          files: list[str] | None = None, tree: Tree | None = None) -> CheckResult:
    """The docs (or `files`) against the baseline. Raises InputError for a bad baseline."""
    if baseline is None:
        baseline = load_baseline(baseline_path)
    tree = tree or Tree(root)
    if findings is None:
        findings = scan_tree(tree)
    current = {name: counts(found) for name, found in findings.items()}
    up, down = compare(current, baseline, files)
    try:
        shown = baseline_path.resolve().relative_to(root.resolve()).as_posix()
    except ValueError:
        shown = str(baseline_path)
    dead = sum(sum(rules.values()) for name, rules in current.items() if files is None or name in files)
    scope = f'{len(files)} doc(s)' if files is not None else f'{len(findings)} docs'
    if up:
        report, new = render_increases(tree, baseline_path, up, findings)
        changed_files = len({c.file for c in up})
        verdict = (f'doc-lint: FAIL ({len(up)} count(s) above {shown} in {changed_files} doc(s); '
                   'fix the new references, or justify the rise and run --update --allow-increase)')
        return CheckResult(False, report, verdict, up, down, new)
    note = f'; {len(down)} count(s) below the baseline, --update locks them in' if down else ''
    verdict = f'doc-lint: PASS ({dead} dead references in {scope}, none above {shown}{note})'
    return CheckResult(True, '', verdict, up, down, {})


def update(root: Path, baseline_path: Path, findings: dict[str, list[Finding]],
           allow_increase: bool) -> tuple[int, str]:
    """Rewrite the baseline to the current counts: (exit status, message)."""
    try:
        baseline = load_baseline(baseline_path) if baseline_path.exists() else {}
    except InputError as exc:
        return 2, str(exc)
    current = {name: counts(found) for name, found in findings.items()}
    up, down = compare(current, baseline)
    if up and not allow_increase:
        lines = [f'{c.file}: {c.rule} {c.allowed} -> {c.count}' for c in up[:40]]
        if len(up) > 40:
            lines.append(f'... and {len(up) - 40} more')
        return 1, (f'refusing to raise {len(up)} count(s) without --allow-increase (a renamed doc '
                   'moves its counts; check that the rule totals did not rise):\n  '
                   + '\n  '.join(lines))
    text = render_baseline(current)
    try:
        old = baseline_path.read_bytes().decode('utf-8').replace('\r\n', '\n')
    except OSError:
        old = None
    if old == text:
        return 0, f'{baseline_path.name} unchanged'
    baseline_path.parent.mkdir(parents=True, exist_ok=True)
    baseline_path.write_text(text, encoding='utf-8')     # platform line endings, as git checks out
    gone = sorted(set(baseline) - {name for name, rules in current.items() if rules})
    return 0, (f'{baseline_path.name}: {len(down)} count(s) lowered, {len(up)} raised'
               + (f', {len(gone)} doc(s) dropped' if gone else ''))


def resolve_file(tree: Tree, arg: str) -> str:
    """Repository-relative name of a --file argument (absolute, cwd- or root-relative)."""
    root = tree.root
    candidates = [Path(arg)] if Path(arg).is_absolute() else [Path.cwd() / arg, root / arg]
    for path in candidates:
        if path.is_file():
            try:
                name = path.resolve().relative_to(root.resolve()).as_posix()
            except ValueError:
                raise InputError(f'{arg}: not under {root}') from None
            if name not in tree.docs:
                raise InputError(f'{arg}: not a tracked Markdown file')
            return name
    raise InputError(f'{arg}: no such file')


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('--list', action='store_true', help='every dead reference, with its likely new path')
    ap.add_argument('--summary', action='store_true', help='totals per rule beside the baseline')
    ap.add_argument('--file', action='append', default=[], metavar='PATH',
                    help='list one doc\'s dead references (repeatable)')
    ap.add_argument('--json', action='store_true', help='machine-readable report')
    ap.add_argument('--update', action='store_true', help='rewrite the baseline to the current counts')
    ap.add_argument('--allow-increase', action='store_true', help='let --update raise counts')
    ap.add_argument('--baseline', type=Path, default=None, help='default: config/doc_lint_baseline.json')
    ap.add_argument('--root', type=Path, default=ROOT, help='repository root (default: this checkout)')
    args = ap.parse_args(argv)
    if hasattr(sys.stdout, 'reconfigure'):
        sys.stdout.reconfigure(errors='replace')
    root = args.root.resolve()
    baseline_path = args.baseline or root / 'config/doc_lint_baseline.json'
    if args.allow_increase and not args.update:
        print('--allow-increase only applies to --update', file=sys.stderr)
        return 2
    if args.update and (args.file or args.list):
        print('--update rewrites the whole baseline; it takes no --file or --list', file=sys.stderr)
        return 2
    tree = Tree(root)
    if args.update:
        status, message = update(root, baseline_path, scan_tree(tree), args.allow_increase)
        print(message, file=sys.stderr if status else sys.stdout)
        return status
    try:
        names = list(dict.fromkeys(resolve_file(tree, arg) for arg in args.file)) or None
        baseline = load_baseline(baseline_path)
    except InputError as exc:
        print(exc, file=sys.stderr)
        return 2
    findings = scan_tree(tree, names)
    result = check(root, baseline_path, findings, baseline, names, tree)
    current = {name: counts(found) for name, found in findings.items()}
    listed = names if names else (tree.docs if args.list else [])
    detailed = {name: with_hints(tree, findings[name]) for name in listed}
    if args.json:
        increases = [dict(asdict(c), new=[asdict(f) for f in result.new.get((c.file, c.rule), [])])
                     for c in result.increases]
        scope = baseline if names is None else {name: baseline.get(name, {}) for name in names}
        report = {'ok': result.ok, 'rules': {rule.id: rule.description for rule in RULES},
                  'docs_scanned': len(findings), 'totals': totals(current),
                  'baseline_totals': totals(scope), 'increases': increases,
                  'decreases': [asdict(c) for c in result.decreases],
                  'files': {name: rules for name, rules in current.items() if rules}}
        if listed:
            report['findings'] = {name: [asdict(f) for f in detailed[name]]
                                  for name in listed if detailed[name] or names}
        print(json.dumps(report, indent=2))
        return 0 if result.ok else 1
    for name in listed:
        for f in detailed[name]:
            print(describe(name, f))
        if names:
            allowed = baseline.get(name, {})
            shown = ', '.join(f'{rule} {current[name].get(rule, 0)}/{allowed.get(rule, 0)}'
                              for rule in RULE_IDS if rule in current[name] or rule in allowed)
            print(f'{name}: {shown or "no dead references"} (count/allowed)')
    if args.summary:
        print(render_summary(current, baseline if names is None else
                             {name: baseline.get(name, {}) for name in names}, len(findings)))
    if result.report:
        print(result.report)
    print(result.verdict)
    return 0 if result.ok else 1


if __name__ == '__main__':
    sys.exit(main())
