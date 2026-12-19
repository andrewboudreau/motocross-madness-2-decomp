#!/usr/bin/env python3
"""Plausible-mutation search over one nonexact function.

Given a function (retail VA or decorated symbol), the tool takes the
function's source from its unit (config/functions.json's row, else the unit
whose bindings name it), finds the places where a whitelisted edit applies,
writes a tools/sweep_variants.py template of the whole unit whose choice
points are those edits (inside the function only), and runs a bounded search
over the template with authentic VC6.

The whitelist holds edits a developer plausibly writes either way; nothing
else is generated (no dummy statements, `volatile`, no-op casts, `#pragma` or
dead code; the no-compiler-gaming rule of docs/MATCHING.md):

  commute    operand order of a commutative `+ * == != & | ^` (never call
             arguments); a left operand of the same precedence keeps the
             parentheses it needs on the right (`c + (a + b)`)
  swap       the order of two adjacent statements with no dependency (reads,
             writes, memory fields and calls checked; no jumps or labels)
  fold       a named temporary used once folded back into its use
  introduce  a named temporary introduced for a subexpression used once
             (unconditionally evaluated, of a known type, nothing with side
             effects evaluated before it in its statement)
  loop       `for` / `while` / guarded `do`-`while` forms of one loop, and
             `for (;;)` / `while (1)` (no `continue`; a guarded `do` needs a
             side-effect-free test)
  invert     `if (c) {X} else {Y}` <-> `if (!c) {Y} else {X}` (`!(a < b)`
             unless both operands are known integers or pointers)
  compound   `x = x op y` <-> `x op= y` (a reassociated chain only for
             `& | ^`, or for `+ *` on known integers)
  incdec     `++i` <-> `i++` as a statement or a `for` step
  nullcmp    `!p` <-> `p == NULL` (`== 0` unless p is a known pointer), and
             a tested `p` <-> `p != NULL`
  declplace  a local declared at function top <-> in the block of its first
             use (also merged with a first assignment there)
  accessor   a call of a one-line inline accessor of the unit or its headers
             (`return EXPR;`, no calls or stores) <-> EXPR read in place
             (`Host()->x` <-> `((T*)renderContext)->x`, `FileOf(s)` <->
             `s->fileHandle`); an argument is never evaluated other than once
  tail       per-arm copies of the function's closing statements
             (`Release(); return NULL;`) <-> `goto` one labelled copy (every
             copy, or one), and `goto`s to a short labelled tail <-> copies

The choice points are ranked by steering priority, then by source distance
(through the /Z7 line numbers of the base object) from the first divergence
the strict census alignment finds; the registry row's S reason, its measured
shape (frame- and register-masked diff counts, call order) and the first
divergence's instructions decide which kinds come first. The search compiles
the base, every single edit, a greedy accumulation and the pairs of the
edits that raise the score, then random combinations of the edits that
changed the body, until the variant budget is spent. Each variant reports
the target's strict bytes in place, its census score (the strict similarity
of tools/linked_accuracy.py), aligned instructions, shape kind, and the
other functions of the unit whose instructions changed or whose census score
fell (declaration-count side effects).

Each variant's `swap`, `fold`, `introduce` and initializer-moving `declplace`
edits get tools/variant_checks.py's order check, its `loop` and `invert` edits
the loop and branch shape check: whether retail runs the moved operations in
the variant's order, and whether retail's loops and arms have the variant's
shape. A variant a check contradicts ranks below the sound ones, as one whose
masked structure is worse does; every result carries the verdicts and the
retail offsets they rest on.

  python tools/mutation_search.py 0x0047b490 --budget 60 -j 2
  python tools/mutation_search.py 0x0047b490 --dry-run      # base compile, sites, template
  python tools/mutation_search.py 0x0047b490 --sites-only   # sites without VC6
  python tools/mutation_search.py 0x004bdc00 --try SWAP12   # one assignment, scored and checked

Output goes to work/mutation-search/<VA>/: template/<unit>.cpp (a
sweep_variants template; report.json holds the command that sweeps it),
results.jsonl, report.json, and best_<rank>.cpp / best_<rank>.diff.
"""
from __future__ import annotations

import argparse
import bisect
import difflib
import hashlib
import json
import os
import random
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / 'tools'))

KINDS = ('commute', 'swap', 'fold', 'introduce', 'loop', 'invert', 'compound', 'incdec', 'nullcmp', 'declplace',
         'accessor', 'tail')


class ParseError(ValueError):
    pass


# --------------------------------------------------------------------------
# Tokens
# --------------------------------------------------------------------------

_TOKEN = re.compile(r'''
    (?P<ws>[ \t\r\n\f\v]+)
  | (?P<comment>//[^\n]*|/\*.*?\*/)
  | (?P<str>L?"(?:\\.|[^"\\\n])*")
  | (?P<chr>L?'(?:\\.|[^'\\\n])*')
  | (?P<num>(?:0[xX][0-9a-fA-F]+|(?:\d+\.\d*|\.\d+|\d+)(?:[eE][+-]?\d+)?)[uUlLfF]*)
  | (?P<id>[A-Za-z_]\w*)
  | (?P<op>::|->|\+\+|--|<<=|>>=|<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%&|^]=|\.\.\.|[-+*/%&|^!~<>=?:;,.(){}\[\]\#\\])
''', re.X | re.S)


@dataclass
class Tok:
    kind: str
    text: str
    start: int
    end: int


def tokenize(text: str, start: int = 0, end: int | None = None) -> list[Tok]:
    """Tokens of text[start:end]; comments and white space dropped, a preprocessor line one `pp` token."""
    end = len(text) if end is None else end
    out: list[Tok] = []
    pos = start
    while pos < end:
        m = _TOKEN.match(text, pos, end)
        if not m:
            raise ParseError(f'unexpected character {text[pos]!r} at offset {pos}')
        kind = m.lastgroup
        if kind == 'op' and m.group() == '#' and not text[text.rfind('\n', 0, pos) + 1:pos].strip():
            stop = pos
            while True:
                nl = text.find('\n', stop)
                if nl < 0 or nl >= end:
                    stop = end
                    break
                if text[:nl].rstrip(' \t').endswith('\\'):
                    stop = nl + 1
                    continue
                stop = nl
                break
            out.append(Tok('pp', text[pos:stop], pos, stop))
            pos = stop
            continue
        if kind == 'id' and m.group() in ('__asm', '_asm', 'asm'):
            stop = _asm_end(text, m.end(), end)
            out.append(Tok('asm', text[pos:stop], pos, stop))
            pos = stop
            continue
        if kind not in ('ws', 'comment'):
            out.append(Tok(kind, m.group(), m.start(), m.end()))
        pos = m.end()
    return out


def _asm_end(text: str, pos: int, end: int) -> int:
    """The end of an inline-assembly statement whose keyword ends at pos: a braced block, else the rest of the
    line (the assembler's `;` comments may hold any character)."""
    k = pos
    while k < end and text[k] in ' \t\r\n':
        k += 1
    if k < end and text[k] == '{':
        depth = 0
        while k < end:
            c = text[k]
            if c == ';' or text.startswith('//', k):
                nl = text.find('\n', k)
                k = end if nl < 0 or nl > end else nl
                continue
            if text.startswith('/*', k):
                close = text.find('*/', k + 2)
                k = end if close < 0 else close + 2
                continue
            if c == '{':
                depth += 1
            elif c == '}':
                depth -= 1
                if depth == 0:
                    return k + 1
            k += 1
        raise ParseError(f'unterminated __asm block at offset {pos}')
    nl = text.find('\n', pos)
    stop = end if nl < 0 or nl > end else nl
    for mark in ('//', ';', '}'):
        cut = text.find(mark, pos, stop)
        if cut >= 0:
            stop = cut
    return stop


BUILTIN_TYPES = frozenset({'int', 'char', 'short', 'long', 'float', 'double', 'void', 'bool', '__int64',
                           'signed', 'unsigned', 'wchar_t'})
DECL_KEYWORDS = BUILTIN_TYPES | {'const', 'volatile', 'static', 'register', 'struct', 'class', 'union',
                                 'enum', 'extern', 'inline', 'auto'}
STATEMENT_WORDS = frozenset({'return', 'delete', 'new', 'sizeof', 'this', 'if', 'else', 'for', 'while', 'do',
                             'switch', 'case', 'default', 'break', 'continue', 'goto', 'throw', 'try',
                             'catch', 'operator', 'typedef', 'using', 'namespace', '__asm', '_asm', 'asm'})
WINDOWS_TYPES = frozenset({
    'DWORD', 'WORD', 'BYTE', 'BOOL', 'UINT', 'ULONG', 'LONG', 'USHORT', 'UCHAR', 'CHAR', 'INT', 'FLOAT',
    'HRESULT', 'HANDLE', 'HWND', 'HDC', 'HINSTANCE', 'HMODULE', 'HMENU', 'HBITMAP', 'HFONT', 'HBRUSH',
    'HPEN', 'HGDIOBJ', 'HKEY', 'HGLOBAL', 'HICON', 'HCURSOR', 'HRGN', 'HPALETTE', 'WPARAM', 'LPARAM',
    'LRESULT', 'COLORREF', 'RECT', 'POINT', 'SIZE', 'MSG', 'size_t', 'LPVOID', 'LPCVOID', 'LPSTR',
    'LPCSTR', 'LPBYTE', 'LPDWORD', 'LPWORD', 'LPLONG', 'LPRECT', 'LPPOINT', 'PVOID', 'VOID', 'LARGE_INTEGER',
    'GUID', 'REFIID', 'REFGUID', 'TCHAR', 'LPTSTR', 'LPCTSTR', 'FILE', 'va_list', 'time_t', 'clock_t',
})
PURE_CALLS = frozenset({'sqrt', 'fabs', 'sin', 'cos', 'tan', 'atan', 'atan2', 'asin', 'acos', 'floor', 'ceil',
                        'fmod', 'exp', 'log', 'log10', 'pow', 'abs', 'labs', 'sqrtf', 'fabsf', 'sinf', 'cosf',
                        '__min', '__max', 'min', 'max'})
CALL_RESULT = {'sqrtf': 'float', 'fabsf': 'float', 'sinf': 'float', 'cosf': 'float', 'abs': 'int', 'labs': 'long'}


# --------------------------------------------------------------------------
# Expressions
# --------------------------------------------------------------------------

BINARY = {'*': 12, '/': 12, '%': 12, '+': 11, '-': 11, '<<': 10, '>>': 10, '<': 9, '<=': 9, '>': 9, '>=': 9,
          '==': 8, '!=': 8, '&': 7, '^': 6, '|': 5, '&&': 4, '||': 3}
ARITHMETIC = frozenset({'*', '/', '%', '+', '-', '<<', '>>', '&', '^', '|'})
ASSIGN = frozenset({'=', '+=', '-=', '*=', '/=', '%=', '&=', '|=', '^=', '<<=', '>>='})
UNARY_START = frozenset({'!', '~', '-', '+', '*', '&', '++', '--', '(', 'sizeof', 'new', 'delete', '::'})
COMMUTATIVE = frozenset({'+', '*', '==', '!=', '&', '|', '^'})
NEGATED = {'==': '!=', '!=': '==', '<': '>=', '>=': '<', '>': '<=', '<=': '>'}
PRIMARY_KINDS = frozenset({'id', 'num', 'str', 'chr', 'paren', 'call', 'index', 'member', 'postfix', 'this'})
LOOPS = ('for', 'while', 'do')


@dataclass(eq=False)
class Node:
    kind: str           # id num str chr this paren call index member unary postfix binary assign cond cast
                        # comma sizeof new delete
    op: str             # operator, identifier, literal or cast type
    kids: list
    start: int
    end: int
    name: str = ''      # a member access's member name

    def walk(self):
        yield self
        for k in self.kids:
            yield from k.walk()


def precedence(n: Node) -> int:
    """Binding strength: 16 primary and postfix, 13 unary and casts, BINARY's, 2 for ?: and =, 1 comma."""
    if n.kind in PRIMARY_KINDS:
        return 16
    if n.kind in ('unary', 'cast', 'sizeof', 'new', 'delete'):
        return 13
    if n.kind == 'binary':
        return BINARY[n.op]
    if n.kind in ('cond', 'assign'):
        return 2
    return 1


class ExprParser:
    """Precedence climbing over toks[i:j]."""

    def __init__(self, toks: list[Tok], i: int, j: int, types: frozenset):
        self.toks, self.i, self.j, self.types = toks, i, j, types

    def peek(self, k: int = 0) -> str:
        return self.toks[self.i + k].text if self.i + k < self.j else ''

    def tok(self) -> Tok:
        if self.i >= self.j:
            raise ParseError('unexpected end of expression')
        return self.toks[self.i]

    def expect(self, text: str) -> Tok:
        t = self.tok()
        if t.text != text:
            raise ParseError(f'expected {text!r}, found {t.text!r}')
        self.i += 1
        return t

    def closing(self, k: int) -> int:
        depth = 0
        while k < self.j:
            t = self.toks[k].text
            if t in ('(', '[', '{'):
                depth += 1
            elif t in (')', ']', '}'):
                depth -= 1
                if depth == 0:
                    return k
            k += 1
        raise ParseError('unbalanced brackets')

    def parse(self) -> Node:
        node = self.comma()
        if self.i != self.j:
            raise ParseError(f'trailing {self.toks[self.i].text!r}')
        return node

    def comma(self) -> Node:
        left = self.assign()
        while self.peek() == ',':
            self.i += 1
            right = self.assign()
            left = Node('comma', ',', [left, right], left.start, right.end)
        return left

    def assign(self) -> Node:
        left = self.cond()
        if self.peek() in ASSIGN:
            op = self.tok().text
            self.i += 1
            right = self.assign()
            return Node('assign', op, [left, right], left.start, right.end)
        return left

    def cond(self) -> Node:
        c = self.binary(3)
        if self.peek() == '?':
            self.i += 1
            a = self.comma()
            self.expect(':')
            b = self.assign()
            return Node('cond', '?', [c, a, b], c.start, b.end)
        return c

    def binary(self, minprec: int) -> Node:
        left = self.unary()
        while True:
            op = self.peek()
            p = BINARY.get(op)
            if p is None or p < minprec:
                return left
            self.i += 1
            right = self.binary(p + 1)
            left = Node('binary', op, [left, right], left.start, right.end)

    def is_type_run(self, a: int, b: int) -> bool:
        """Whether toks[a:b] spell a type: keywords, a known (qualified) type name, `*` and `&`."""
        named = False
        for k in range(a, b):
            t = self.toks[k]
            if t.text in DECL_KEYWORDS:
                named = named or t.text in BUILTIN_TYPES
            elif t.kind == 'id' and (t.text in self.types or (k + 1 < b and self.toks[k + 1].text == '::')):
                named = True
            elif t.text not in ('*', '&', '::'):
                return False
        return named

    def unary(self) -> Node:
        t = self.tok()
        if t.text in ('!', '~', '-', '+', '*', '&', '++', '--'):
            self.i += 1
            operand = self.unary()
            return Node('unary', t.text, [operand], t.start, operand.end)
        if t.text == 'sizeof':
            self.i += 1
            if self.peek() == '(':
                k = self.closing(self.i)
                end = self.toks[k].end
                self.i = k + 1
                return Node('sizeof', 'sizeof', [], t.start, end)
            operand = self.unary()
            return Node('sizeof', 'sizeof', [operand], t.start, operand.end)
        if t.text == '(':
            k = self.closing(self.i)
            nxt = self.toks[k + 1] if k + 1 < self.j else None
            if k > self.i + 1 and self.is_type_run(self.i + 1, k) and nxt is not None and (
                    nxt.kind in ('id', 'num', 'str', 'chr') or nxt.text in UNARY_START):
                type_text = ' '.join(x.text for x in self.toks[self.i + 1:k]).replace(' *', '*').replace(' &', '&')
                self.i = k + 1
                operand = self.unary()
                return Node('cast', type_text, [operand], t.start, operand.end)
        if t.text == 'new':
            self.i += 1
            if self.peek() == '(':
                raise ParseError('placement new')
            while self.i < self.j and (self.toks[self.i].kind == 'id' or self.peek() in ('::', '*')):
                self.i += 1
            end = self.toks[self.i - 1].end
            if self.peek() in ('(', '['):
                k = self.closing(self.i)
                end = self.toks[k].end
                self.i = k + 1
            return Node('new', 'new', [], t.start, end)
        if t.text == 'delete':
            self.i += 1
            if self.peek() == '[':
                self.expect('[')
                self.expect(']')
            operand = self.unary()
            return Node('delete', 'delete', [operand], t.start, operand.end)
        return self.postfix()

    def postfix(self) -> Node:
        node = self.primary()
        while True:
            t = self.peek()
            if t == '(':
                self.i += 1
                args = []
                if self.peek() != ')':
                    while True:
                        args.append(self.assign())
                        if self.peek() != ',':
                            break
                        self.i += 1
                end = self.expect(')').end
                node = Node('call', '()', [node, *args], node.start, end)
            elif t == '[':
                self.i += 1
                index = self.comma()
                end = self.expect(']').end
                node = Node('index', '[]', [node, index], node.start, end)
            elif t in ('.', '->'):
                self.i += 1
                name = self.tok()
                if name.kind != 'id':
                    raise ParseError('member name expected')
                self.i += 1
                node = Node('member', t, [node], node.start, name.end, name.text)
            elif t in ('++', '--'):
                end = self.tok().end
                self.i += 1
                node = Node('postfix', t, [node], node.start, end)
            else:
                return node

    def primary(self) -> Node:
        t = self.tok()
        if t.kind in ('num', 'chr'):
            self.i += 1
            return Node(t.kind, t.text, [], t.start, t.end)
        if t.kind == 'str':
            self.i += 1
            end = t.end
            while self.i < self.j and self.toks[self.i].kind == 'str':
                end = self.toks[self.i].end
                self.i += 1
            return Node('str', t.text, [], t.start, end)
        if t.kind == 'id' or t.text == '::':
            start = t.start
            name = ''
            if t.text == '::':
                self.i += 1
                name = '::'
            name += self.tok().text
            end = self.tok().end
            self.i += 1
            while self.peek() == '::' and self.i + 1 < self.j and self.toks[self.i + 1].kind == 'id':
                name += '::' + self.toks[self.i + 1].text
                end = self.toks[self.i + 1].end
                self.i += 2
            if name in BUILTIN_TYPES and self.peek() == '(':
                k = self.closing(self.i)
                inner = ExprParser(self.toks, self.i + 1, k, self.types).parse()
                end = self.toks[k].end
                self.i = k + 1
                return Node('cast', name, [inner], start, end)
            if name == 'this':
                return Node('this', name, [], start, end)
            if name in STATEMENT_WORDS or name in DECL_KEYWORDS:
                raise ParseError(f'keyword {name} in an expression')
            return Node('id', name, [], start, end)
        if t.text == '(':
            self.i += 1
            inner = self.comma()
            end = self.expect(')').end
            return Node('paren', '()', [inner], t.start, end)
        raise ParseError(f'unexpected {t.text!r}')


def parse_expression(toks: list[Tok], i: int, j: int, types: frozenset) -> Node | None:
    if i >= j:
        return None
    try:
        return ExprParser(toks, i, j, types).parse()
    except (ParseError, IndexError):
        return None


# --------------------------------------------------------------------------
# Statements
# --------------------------------------------------------------------------

@dataclass(eq=False)
class Declarator:
    name: str
    start: int              # first character of the declarator (its pointer stars)
    end: int                # end of the declarator with its initializer
    name_end: int           # end of the name and of its array suffix
    pointer: str            # '*', '**', '&' or ''
    array: str              # '[...]' suffix or ''
    init: Node | None = None
    init_list: bool = False     # `= { ... }`
    ctor: bool = False          # `T x(args)`


@dataclass(eq=False)
class Stmt:
    kind: str               # block decl expr if for while do switch return break continue goto throw label case
                            # empty asm pp opaque
    start: int
    end: int
    kids: list = field(default_factory=list)
    expr: Node | None = None
    cond: Node | None = None
    init: 'Stmt | None' = None
    step: Node | None = None
    type_text: str = ''
    type_start: int = 0
    type_end: int = 0
    decls: list = field(default_factory=list)
    parent: 'Stmt | None' = None
    close: int = -1         # block: offset of its closing brace
    head_end: int = -1      # if/for/while/switch: end of the head's `)`

    def walk(self):
        yield self
        if self.init is not None:
            yield from self.init.walk()
        for k in self.kids:
            yield from k.walk()

    def expressions(self):
        """The expressions this statement evaluates itself (not its children's)."""
        for e in (self.expr, self.cond, self.step):
            if e is not None:
                yield e
        for d in self.decls:
            if d.init is not None:
                yield d.init


class StmtParser:
    def __init__(self, text: str, toks: list[Tok], types: frozenset):
        self.text, self.toks, self.types = text, toks, types

    def closing(self, k: int) -> int:
        depth = 0
        while k < len(self.toks):
            t = self.toks[k].text
            if t in ('(', '[', '{'):
                depth += 1
            elif t in (')', ']', '}'):
                depth -= 1
                if depth == 0:
                    return k
            k += 1
        raise ParseError('unbalanced brackets')

    def find(self, k: int, text: str) -> int:
        """Index of the first `text` at bracket depth 0 from k."""
        while k < len(self.toks):
            t = self.toks[k].text
            if t == text:
                return k
            if t in ('(', '[', '{'):
                k = self.closing(k)
            elif t in (')', ']', '}'):
                raise ParseError(f'{text!r} expected before {t!r}')
            k += 1
        raise ParseError(f'{text!r} not found')

    def block(self, i: int) -> tuple[Stmt, int]:
        if self.toks[i].text != '{':
            raise ParseError('block expected')
        close = self.closing(i)
        stmt = Stmt('block', self.toks[i].start, self.toks[close].end, close=self.toks[close].start)
        k = i + 1
        while k < close:
            child, k = self.statement(k)
            child.parent = stmt
            stmt.kids.append(child)
        return stmt, close + 1

    def head(self, i: int) -> tuple[Node | None, int]:
        if self.toks[i].text != '(':
            raise ParseError('( expected')
        k = self.closing(i)
        return parse_expression(self.toks, i + 1, k, self.types), k

    def statement(self, i: int) -> tuple[Stmt, int]:
        toks = self.toks
        t = toks[i]
        if t.text == '{':
            return self.block(i)
        if t.kind == 'pp':
            return Stmt('pp', t.start, t.end), i + 1
        if t.text == ';':
            return Stmt('empty', t.start, t.end), i + 1
        word = t.text if t.kind == 'id' else ''
        if word == 'if':
            cond, k = self.head(i + 1)
            then, n = self.statement(k + 1)
            stmt = Stmt('if', t.start, then.end, kids=[then], cond=cond, head_end=toks[k].end)
            then.parent = stmt
            if n < len(toks) and toks[n].text == 'else':
                other, n = self.statement(n + 1)
                other.parent = stmt
                stmt.kids.append(other)
                stmt.end = other.end
            return stmt, n
        if word in ('while', 'switch'):
            cond, k = self.head(i + 1)
            body, n = self.statement(k + 1)
            stmt = Stmt(word, t.start, body.end, kids=[body], cond=cond, head_end=toks[k].end)
            body.parent = stmt
            return stmt, n
        if word == 'for':
            if toks[i + 1].text != '(':
                raise ParseError('for without (')
            k = self.closing(i + 1)
            semi1 = self.find(i + 2, ';')
            semi2 = self.find(semi1 + 1, ';')
            if semi2 >= k:
                raise ParseError('for head')
            init = self.simple(i + 2, semi1) if semi1 > i + 2 else None
            cond = parse_expression(toks, semi1 + 1, semi2, self.types)
            step = parse_expression(toks, semi2 + 1, k, self.types)
            body, n = self.statement(k + 1)
            stmt = Stmt('for', t.start, body.end, kids=[body], cond=cond, init=init, step=step,
                        head_end=toks[k].end)
            if (semi2 > semi1 + 1 and cond is None) or (k > semi2 + 1 and step is None):
                stmt.kind = 'opaque'
            body.parent = stmt
            if init is not None:
                init.parent = stmt
            return stmt, n
        if word == 'do':
            body, n = self.statement(i + 1)
            if toks[n].text != 'while':
                raise ParseError('do without while')
            cond, k = self.head(n + 1)
            if toks[k + 1].text != ';':
                raise ParseError('do-while without ;')
            stmt = Stmt('do', t.start, toks[k + 1].end, kids=[body], cond=cond)
            body.parent = stmt
            return stmt, k + 2
        if word in ('case', 'default'):
            k = i + 1
            while toks[k].text != ':':
                k += 1
            return Stmt('case', t.start, toks[k].end), k + 1
        if word in ('return', 'break', 'continue', 'goto', 'throw'):
            k = self.find(i + 1, ';')
            stmt = Stmt(word, t.start, toks[k].end)
            if word == 'return' and k > i + 1:
                stmt.expr = parse_expression(toks, i + 1, k, self.types)
                if stmt.expr is None:
                    stmt.kind = 'opaque'
            return stmt, k + 1
        if t.kind == 'asm':
            k = i + 1
            if k < len(toks) and toks[k].text == ';':
                k += 1
            return Stmt('asm', t.start, toks[k - 1].end), k
        if word == 'try':
            body, n = self.block(i + 1)
            end = body.end
            while n < len(toks) and toks[n].text == 'catch':
                k = self.closing(n + 1)
                handler, n = self.block(k + 1)
                end = handler.end
            return Stmt('opaque', t.start, end), n
        if word and word not in STATEMENT_WORDS and i + 1 < len(toks) and toks[i + 1].text == ':':
            return Stmt('label', t.start, toks[i + 1].end), i + 2
        k = self.find(i, ';')
        stmt = self.simple(i, k)
        stmt.end = toks[k].end
        return stmt, k + 1

    def is_declaration(self, i: int, j: int) -> bool:
        toks = self.toks
        t0 = toks[i]
        if t0.text in DECL_KEYWORDS:
            return True
        if t0.kind != 'id' or t0.text in STATEMENT_WORDS:
            return False
        k = i + 1
        while k + 1 < j and toks[k].text == '::' and toks[k + 1].kind == 'id':
            k += 2
        if k < j and toks[k].text == '<':
            return t0.text in self.types
        m = k
        while m < j and toks[m].text in ('*', '&', 'const'):
            m += 1
        if m < j and toks[m].kind == 'id' and toks[m].text not in STATEMENT_WORDS:
            nxt = toks[m + 1].text if m + 1 < j else ';'
            if nxt in ('=', ';', ',', '[', '(', ')'):
                return m == k or t0.text in self.types or nxt in ('=', ';', ',', '[')
        return False

    def simple(self, i: int, j: int) -> Stmt:
        """A declaration or an expression statement over toks[i:j] (its `;` excluded)."""
        toks = self.toks
        end = toks[j - 1].end if j > i else toks[i].start
        if j > i and self.is_declaration(i, j):
            try:
                return self.declaration(i, j)
            except (ParseError, IndexError):
                return Stmt('opaque', toks[i].start, end)
        expr = parse_expression(toks, i, j, self.types)
        return Stmt('expr' if expr is not None else 'opaque', toks[i].start, end, expr=expr)

    def declaration(self, i: int, j: int) -> Stmt:
        toks = self.toks
        k = i
        named = False
        while k < j:
            tx = toks[k].text
            if tx in DECL_KEYWORDS:
                if tx in ('struct', 'class', 'union', 'enum') and k + 1 < j and toks[k + 1].kind == 'id':
                    k += 2
                    named = True
                    continue
                named = named or tx in BUILTIN_TYPES
                k += 1
                continue
            if toks[k].kind == 'id' and not named:
                named = True
                k += 1
                while k + 1 < j and toks[k].text == '::' and toks[k + 1].kind == 'id':
                    k += 2
                continue
            break
        if not named or k >= j:
            raise ParseError('declaration without a type')
        stmt = Stmt('decl', toks[i].start, toks[j - 1].end, type_text=self.text[toks[i].start:toks[k - 1].end],
                    type_start=toks[i].start, type_end=toks[k - 1].end)
        parts: list[tuple[int, int]] = []
        a = m = k
        while m < j:
            tx = toks[m].text
            if tx in ('(', '[', '{'):
                m = self.closing(m) + 1
                continue
            if tx == ',':
                parts.append((a, m))
                a = m + 1
            m += 1
        parts.append((a, j))
        for a, b in parts:
            p = a
            pointer = ''
            while p < b and toks[p].text in ('*', '&', 'const'):
                if toks[p].text != 'const':
                    pointer += toks[p].text
                p += 1
            if p >= b or toks[p].kind != 'id':
                raise ParseError('declarator name expected')
            d = Declarator(toks[p].text, toks[a].start, toks[b - 1].end, toks[p].end, pointer, '')
            q = p + 1
            while q < b and toks[q].text == '[':
                c = self.closing(q)
                d.array += self.text[toks[q].start:toks[c].end]
                q = c + 1
            d.name_end = toks[q - 1].end
            if q < b and toks[q].text == '=':
                if q + 1 < b and toks[q + 1].text == '{':
                    d.init_list = True
                else:
                    d.init = parse_expression(toks, q + 1, b, self.types)
                    if d.init is None:
                        raise ParseError('initializer')
            elif q < b and toks[q].text == '(':
                d.ctor = True
            elif q < b:
                raise ParseError('declarator')
            stmt.decls.append(d)
        return stmt


@dataclass
class Function:
    text: str
    qualified: str
    start: int              # first character of the declarator
    body: Stmt              # the function's block
    params: dict            # name -> type
    types: frozenset        # known type names

    @property
    def class_name(self) -> str:
        return self.qualified.rsplit('::', 1)[0] if '::' in self.qualified else ''


def _definitions(text: str, qualified: str) -> list[tuple[int, int, int]]:
    """(declarator start, `(` of the parameters, `{` of the body) of each definition of `qualified`."""
    pattern = re.compile(r'^(?=[^\s#/])[^;{}()\n]*?(?<![\w:~])' + re.escape(qualified) + r'\s*\(', re.M)
    out = []
    for m in pattern.finditer(text):
        open_paren = m.end() - 1
        try:
            toks = tokenize(text, open_paren, min(len(text), open_paren + 4000))
        except ParseError:
            continue
        depth, k = 0, 0
        while k < len(toks):
            if toks[k].text == '(':
                depth += 1
            elif toks[k].text == ')':
                depth -= 1
                if depth == 0:
                    break
            k += 1
        k += 1
        while k < len(toks) and toks[k].text not in ('{', ';'):
            k += 1
        if k < len(toks) and toks[k].text == '{':
            out.append((m.start(), open_paren, toks[k].start))
    return out


def _params(text: str, open_paren: int, brace: int) -> dict:
    toks = tokenize(text, open_paren, brace)
    depth = 0
    pieces, start = [], 1
    for k, t in enumerate(toks):
        if t.text == '(':
            depth += 1
        elif t.text == ')':
            depth -= 1
            if depth == 0:
                pieces.append((start, k))
                break
        elif t.text == ',' and depth == 1:
            pieces.append((start, k))
            start = k + 1
    out = {}
    for a, b in pieces:
        stop = next((k for k in range(a, b) if toks[k].text == '='), b)
        names = [k for k in range(a, stop) if toks[k].kind == 'id' and toks[k].text not in DECL_KEYWORDS]
        if not names or names[-1] == a:
            continue
        n = names[-1]
        t = normalise_type(text[toks[a].start:toks[n].start])
        if t is None:
            continue
        if n + 1 < stop and toks[n + 1].text == '[':
            t += '*'
        out[toks[n].text] = t
    return out


def parse_function(text: str, qualified: str, types: frozenset, line: int | None = None) -> Function:
    """The definition of `qualified` in `text`; `line` (1-based, inside the body) picks among overloads."""
    found = _definitions(text, qualified)
    if not found:
        raise ParseError(f'{qualified}: no definition found')
    if len(found) > 1:
        if line is None:
            raise ParseError(f'{qualified}: {len(found)} definitions; give a line')
        before = [f for f in found if text.count('\n', 0, f[0]) + 1 <= line]
        if not before:
            raise ParseError(f'{qualified}: no definition before line {line}')
        found = [before[-1]]
    start, paren, brace = found[0]
    sp = StmtParser(text, [], types)
    sp.toks = tokenize(text, brace, _block_close(text, brace))
    body, _ = sp.block(0)
    return Function(text, qualified, start, body, _params(text, paren, brace), types)


def _block_close(text: str, brace: int) -> int:
    depth = 0
    for t in tokenize(text, brace, len(text)):
        if t.text == '{':
            depth += 1
        elif t.text == '}':
            depth -= 1
            if depth == 0:
                return t.end
    raise ParseError('unterminated function body')


# --------------------------------------------------------------------------
# Types: a light inference, enough to keep the edits type-preserving
# --------------------------------------------------------------------------

INTEGER_TYPES = frozenset({'int', 'unsigned int', 'long', 'unsigned long', 'short', 'unsigned short', 'char',
                           'unsigned char', 'signed char', 'bool', '__int64', 'unsigned __int64', 'unsigned',
                           'DWORD', 'WORD', 'BYTE', 'BOOL', 'UINT', 'LONG', 'ULONG', 'USHORT', 'UCHAR', 'INT',
                           'CHAR', 'size_t', 'signed', 'long int', 'short int', 'unsigned long int'})
FLOAT_TYPES = frozenset({'float', 'double', 'long double', 'FLOAT'})
UNSIGNED = frozenset({'unsigned int', 'unsigned long', 'unsigned', 'DWORD', 'UINT', 'ULONG', 'size_t',
                      'unsigned long int'})
SMALL = frozenset({'char', 'unsigned char', 'signed char', 'short', 'unsigned short', 'bool', 'BYTE', 'WORD',
                   'UCHAR', 'USHORT', 'CHAR'})


def normalise_type(t: str | None) -> str | None:
    """`const struct Foo *` -> `Foo*`; references read as their object."""
    if not t:
        return None
    t = re.sub(r'\b(const|volatile|struct|class|union|enum|register|static|inline)\b', ' ', t)
    t = re.sub(r'\s+', ' ', t).strip()
    t = re.sub(r'\s*([*&])', r'\1', t).replace('&', '')
    return t or None


def is_integer(t: str | None) -> bool:
    return t is not None and (t in INTEGER_TYPES or t.endswith('*'))


def is_pointer(t: str | None) -> bool:
    return t is not None and t.endswith('*')


def _deref(t: str | None) -> str | None:
    if not t:
        return None
    if t.endswith('*'):
        return t[:-1]
    m = re.match(r'^(.*?)\[[^\]]*\](.*)$', t)
    return (m.group(1) + m.group(2)) or None if m else None


class TypeEnv:
    """Expression types from the function's declarations and parameters and the object's CodeView."""

    def __init__(self, fn: Function, cv_locals: dict | None = None, layouts: dict | None = None,
                 returns: dict | None = None):
        self.locals: dict[str, str] = dict(cv_locals or {})
        self.locals.update(fn.params)
        for s in fn.body.walk():
            if s.kind == 'decl':
                base = normalise_type(s.type_text)
                for d in s.decls:
                    if base is not None:
                        self.locals[d.name] = base + d.pointer.replace('&', '') + d.array
        self.layouts = layouts or {}
        self.returns = returns or {}
        self.this_class = fn.class_name.split('::')[-1] if fn.class_name else ''

    def _search(self, cls: str | None, depth: int, pick):
        if not cls or depth > 6:
            return None
        lay = self.layouts.get(cls)
        if lay is None:
            return None
        got = pick(cls, lay)
        if got:
            return got
        for b in lay.bases:
            got = self._search(b.name, depth + 1, pick)
            if got:
                return got
        return None

    def member(self, cls: str | None, name: str) -> str | None:
        return self._search(cls, 0, lambda c, lay: next((normalise_type(m.type) for m in lay.members
                                                         if m.name == name), None))

    def method_return(self, cls: str | None, name: str) -> str | None:
        return self._search(cls, 0, lambda c, lay: self.returns.get((c, name)))

    def of(self, n: Node) -> str | None:
        k = n.kind
        if k == 'num':
            text = n.op.lower()
            if text.startswith('0x'):
                return 'unsigned int' if 'u' in text else 'int'
            if any(c in text for c in '.e'):
                return 'float' if text.endswith('f') else 'double'
            return 'unsigned int' if 'u' in text else ('long' if 'l' in text else 'int')
        if k == 'chr':
            return 'char'
        if k == 'str':
            return 'char*'
        if k == 'this':
            return self.this_class + '*' if self.this_class else None
        if k == 'id':
            if n.op in self.locals:
                return self.locals[n.op]
            return self.member(self.this_class, n.op)
        if k == 'paren':
            return self.of(n.kids[0])
        if k == 'cast':
            return normalise_type(n.op)
        if k == 'unary':
            t = self.of(n.kids[0])
            if n.op == '!':
                return 'int'
            if n.op == '*':
                return _deref(t)
            if n.op == '&':
                return t + '*' if t else None
            if n.op in ('-', '+', '~'):
                return ('int' if t in SMALL else t) if t else None
            return t
        if k == 'postfix':
            return self.of(n.kids[0])
        if k == 'binary':
            if n.op in ('==', '!=', '<', '<=', '>', '>=', '&&', '||'):
                return 'int'
            a, b = self.of(n.kids[0]), self.of(n.kids[1])
            if n.op in ('<<', '>>'):
                return ('int' if a in SMALL else a) if a else None
            if a is None or b is None:
                return None
            if is_pointer(a) or is_pointer(b):
                if n.op == '-' and is_pointer(a) and is_pointer(b):
                    return 'int'
                return a if is_pointer(a) else b
            for wide in ('double', 'float'):
                if wide in (a, b):
                    return wide
            if a in UNSIGNED or b in UNSIGNED:
                return 'unsigned int'
            if is_integer(a) and is_integer(b):
                return 'int'
            return None
        if k == 'member':
            base = self.of(n.kids[0])
            if base and n.op == '->':
                base = _deref(base)
            return self.member(base, n.name) if base else None
        if k == 'index':
            return _deref(self.of(n.kids[0]))
        if k == 'call':
            callee = n.kids[0]
            if callee.kind == 'id':
                if callee.op in CALL_RESULT:
                    return CALL_RESULT[callee.op]
                if callee.op in PURE_CALLS:
                    return 'double'
                return self.method_return(self.this_class, callee.op)
            if callee.kind == 'member':
                base = self.of(callee.kids[0])
                if base and callee.op == '->':
                    base = _deref(base)
                return self.method_return(base, callee.name)
            return None
        if k == 'assign':
            return self.of(n.kids[0])
        if k == 'cond':
            a, b = self.of(n.kids[1]), self.of(n.kids[2])
            return a if a == b else None
        if k == 'comma':
            return self.of(n.kids[1])
        return None


# --------------------------------------------------------------------------
# Effects and dependencies
# --------------------------------------------------------------------------

@dataclass
class Effects:
    reads: set = field(default_factory=set)      # ('v', local) or ('m', field or name or '*')
    writes: set = field(default_factory=set)
    call: bool = False          # an impure call, new or delete
    escapes: bool = False       # return, goto, label, case, asm, a loose break/continue: a barrier
    side: bool = False          # an assignment, ++/--, impure call, new or delete

    def memory(self) -> bool:
        return any(k[0] == 'm' for k in self.reads | self.writes)

    def merge(self, other: 'Effects') -> None:
        self.reads |= other.reads
        self.writes |= other.writes
        self.call |= other.call
        self.escapes |= other.escapes
        self.side |= other.side


def _conflict(a: tuple, b: tuple) -> bool:
    """Whether two accesses may touch one location: locals by name, memory by field (`*` any)."""
    if a[0] == 'v' or b[0] == 'v':
        return a == b
    return a[1] == '*' or b[1] == '*' or a[1] == b[1]


def independent(e1: Effects, e2: Effects) -> bool:
    if e1.escapes or e2.escapes:
        return False
    if e1.call and (e2.call or e2.memory()):
        return False
    if e2.call and e1.memory():
        return False
    if any(_conflict(w, k) for w in e1.writes for k in e2.reads | e2.writes):
        return False
    return not any(_conflict(w, k) for w in e2.writes for k in e1.reads)


def _root_id(n: Node) -> str | None:
    while n.kind in ('member', 'index', 'paren') and n.kids:
        if n.kind == 'member' and n.op == '->':
            return None
        n = n.kids[0]
    return n.op if n.kind == 'id' else None


def _dot_path(n: Node) -> bool:
    while n.kind == 'member':
        if n.op != '.':
            return False
        n = n.kids[0]
    return n.kind == 'id'


class Analysis:
    """Locals, address-taken names, node parents and effects of one function."""

    def __init__(self, fn: Function):
        self.fn = fn
        self.locals = set(fn.params)
        self.arrays: set[str] = set()
        self.decl_count: dict[str, int] = {}
        for s in fn.body.walk():
            if s.kind == 'decl':
                for d in s.decls:
                    self.locals.add(d.name)
                    self.decl_count[d.name] = self.decl_count.get(d.name, 0) + 1
                    if d.array:
                        self.arrays.add(d.name)
        self.parent: dict[int, Node | None] = {}
        self.stmt_of: dict[int, Stmt] = {}
        self.identifiers: set[str] = set()
        self.addr_taken: set[str] = set(self.arrays)
        self.hidden: set[str] = set()      # locals an __asm block or an unparsed statement names
        for s in fn.body.walk():
            if s.kind in ('asm', 'opaque', 'pp'):
                self.hidden |= set(re.findall(r'[A-Za-z_]\w*', fn.text[s.start:s.end])) & self.locals
            for e in s.expressions():
                self._index(e, None, s)
                for n in e.walk():
                    if n.kind == 'id':
                        self.identifiers.add(n.op)
                    if n.kind == 'unary' and n.op == '&':
                        root = _root_id(n.kids[0])
                        if root:
                            self.addr_taken.add(root)
        self.addr_taken |= self.hidden

    def _index(self, n: Node, parent: Node | None, stmt: Stmt) -> None:
        self.parent[id(n)] = parent
        self.stmt_of[id(n)] = stmt
        for k in n.kids:
            self._index(k, n, stmt)

    def key(self, n: Node) -> tuple:
        if n.kind == 'paren':
            return self.key(n.kids[0])
        if n.kind == 'id':
            return ('v', n.op) if n.op in self.locals and n.op not in self.addr_taken else ('m', n.op)
        if n.kind == 'member':
            root = _root_id(n)
            if n.op == '.' and root in self.locals and root not in self.addr_taken and _dot_path(n):
                return ('v', root)
            return ('m', n.name)
        if n.kind == 'index':
            base = n.kids[0]
            if base.kind == 'id' and base.op in self.locals and base.op not in self.addr_taken:
                return ('v', base.op)
        return ('m', '*')

    def expr_effects(self, n: Node) -> Effects:
        eff = Effects()
        self._collect(n, eff)
        return eff

    def _location(self, n: Node, eff: Effects) -> None:
        """What locating lvalue n reads (pointer bases, indices), not n's own value."""
        if n.kind == 'paren':
            self._location(n.kids[0], eff)
        elif n.kind == 'member':
            if n.op == '->':
                self._collect(n.kids[0], eff)
            else:
                self._location(n.kids[0], eff)
        elif n.kind == 'index':
            base = n.kids[0]
            if base.kind == 'id' and base.op in self.arrays:
                self._location(base, eff)
            else:
                self._collect(base, eff)
            self._collect(n.kids[1], eff)
        elif n.kind == 'unary' and n.op == '*':
            self._collect(n.kids[0], eff)
        elif n.kind not in ('id', 'this'):
            self._collect(n, eff)

    def _collect(self, n: Node, eff: Effects) -> None:
        k = n.kind
        if k in ('num', 'str', 'chr', 'sizeof', 'this'):
            return
        if k == 'id':
            eff.reads.add(self.key(n))
            return
        if k == 'assign':
            target = n.kids[0]
            eff.writes.add(self.key(target))
            if n.op != '=':
                eff.reads.add(self.key(target))
            eff.side = True
            self._location(target, eff)
            self._collect(n.kids[1], eff)
            return
        if (k == 'unary' and n.op in ('++', '--')) or k == 'postfix':
            target = n.kids[0]
            eff.writes.add(self.key(target))
            eff.reads.add(self.key(target))
            eff.side = True
            self._location(target, eff)
            return
        if k == 'unary' and n.op == '&':
            self._location(n.kids[0], eff)
            return
        if k in ('member', 'index') or (k == 'unary' and n.op == '*'):
            eff.reads.add(self.key(n))
            self._location(n, eff)
            return
        if k == 'call':
            callee = n.kids[0]
            if not (callee.kind == 'id' and callee.op in PURE_CALLS):
                eff.call = True
                eff.side = True
            if callee.kind == 'member':
                self._location(callee, eff)
            for a in n.kids[1:]:
                self._collect(a, eff)
            return
        if k in ('new', 'delete'):
            eff.call = True
            eff.side = True
        for c in n.kids:
            self._collect(c, eff)

    def stmt_effects(self, s: Stmt, loops: int = 0) -> Effects:
        eff = Effects()
        if s.kind in ('return', 'goto', 'label', 'case', 'asm', 'pp', 'opaque', 'throw'):
            eff.escapes = True
        if s.kind in ('break', 'continue') and loops == 0:
            eff.escapes = True
        for e in s.expressions():
            self._collect(e, eff)
        if s.kind == 'decl':
            for d in s.decls:
                eff.writes.add(('v', d.name) if d.name not in self.addr_taken else ('m', d.name))
                if d.ctor or d.init_list:
                    eff.call = True
                    eff.side = True
        inner = loops + (1 if s.kind in ('for', 'while', 'do', 'switch') else 0)
        if s.init is not None:
            eff.merge(self.stmt_effects(s.init, inner))
        for c in s.kids:
            eff.merge(self.stmt_effects(c, inner))
        return eff

    def impure_calls(self, n: Node, skip: Node | None = None) -> int:
        """Impure calls (and new/delete) in n outside `skip`."""
        count = 0
        for x in n.walk():
            if skip is not None and skip.start <= x.start and x.end <= skip.end:
                continue
            if x.kind == 'call' and not (x.kids[0].kind == 'id' and x.kids[0].op in PURE_CALLS):
                count += 1
            elif x.kind in ('new', 'delete'):
                count += 1
        return count

    def stores(self, n: Node, skip: Node | None = None) -> int:
        """Assignments and ++/-- in n outside `skip`."""
        return sum(1 for x in n.walk() if not (skip is not None and skip.start <= x.start and x.end <= skip.end)
                   and (x.kind in ('assign', 'postfix') or (x.kind == 'unary' and x.op in ('++', '--'))))


# --------------------------------------------------------------------------
# Sites
# --------------------------------------------------------------------------

@dataclass
class Part:
    start: int
    end: int
    alts: list              # one segment list per alternative; a segment is a str or a (start, end) span
    lines: bool = False     # whole lines (line markers) rather than an inline choice


@dataclass
class Site:
    kind: str
    parts: list
    note: str
    first_line: int = 0
    last_line: int = 0
    name: str = ''
    priority: int = 1
    distance: int = 0
    labels: list = field(default_factory=list)      # a description of each alternative
    refs: dict = field(default_factory=dict)        # the statements the edit moves (tools/variant_checks.py)

    @property
    def count(self) -> int:
        return len(self.parts[0].alts) if self.parts else 0


class Source:
    """Line helpers over one unit text ('\\n' line ends)."""

    def __init__(self, text: str):
        self.text = text
        self.starts = [0] + [i + 1 for i, c in enumerate(text) if c == '\n']

    def line(self, pos: int) -> int:
        return bisect.bisect_right(self.starts, pos)

    def line_start(self, pos: int) -> int:
        return self.starts[self.line(pos) - 1]

    def line_end(self, pos: int) -> int:
        """Offset after the newline of the line holding pos."""
        nl = self.text.find('\n', pos)
        return len(self.text) if nl < 0 else nl + 1

    def indent(self, pos: int) -> str:
        return re.match(r'[ \t]*', self.text[self.line_start(pos):]).group(0)

    def starts_line(self, pos: int) -> bool:
        return not self.text[self.line_start(pos):pos].strip()

    def ends_line(self, end: int) -> bool:
        """Only white space or a // comment follows text[:end] on its line."""
        rest = self.text[end:self.line_end(end)].strip()
        return not rest or rest.startswith('//')

    def owns_lines(self, start: int, end: int) -> bool:
        return self.starts_line(start) and self.ends_line(end)

    def lines_span(self, start: int, end: int) -> tuple[int, int]:
        return self.line_start(start), self.line_end(max(start, end - 1))

    def single_line(self, start: int, end: int) -> bool:
        return '\n' not in self.text[start:end]


def _segments_flat(src: Source, alts: list) -> bool:
    return all(('\n' not in s) if isinstance(s, str) else src.single_line(*s) for alt in alts for s in alt)


def _inline_or_lines(src: Source, start: int, end: int, alts: list) -> Part:
    """An inline part when the span and every alternative stay on one line, else its whole lines."""
    if _segments_flat(src, alts) and src.single_line(start, end):
        return Part(start, end, alts)
    a, b = src.lines_span(start, end)
    return Part(a, b, [[(a, start), *alt, (end, b)] for alt in alts], lines=True)


def _wrap(n: Node, need: bool) -> list:
    return ['(', (n.start, n.end), ')'] if need else [(n.start, n.end)]


def _needs_parens(n: Node, parent: Node | None, right_side: bool) -> bool:
    """Whether n needs parentheses as an operand of `parent` (None: a full expression)."""
    if parent is None:
        return n.kind == 'comma'
    p = precedence(n)
    if parent.kind == 'binary':
        q = BINARY[parent.op]
        return p < q or (p == q and right_side)
    if parent.kind in ('call', 'index') and n is not parent.kids[0]:
        return n.kind == 'comma'
    if parent.kind in ('member', 'index', 'call', 'postfix'):
        return p < 16
    if parent.kind in ('unary', 'cast', 'sizeof'):
        return p < 13
    if parent.kind in ('assign', 'cond'):
        return p < 2
    return n.kind == 'comma'


def _render_segments(text: str, segs: list) -> str:
    return ''.join(s if isinstance(s, str) else text[s[0]:s[1]] for s in segs)


def _has_continue(s: Stmt) -> bool:
    for k in s.kids:
        if k.kind == 'continue':
            return True
        if k.kind not in LOOPS and _has_continue(k):
            return True
    return False


def _contains(outer: Stmt, inner: Stmt | None) -> bool:
    while inner is not None:
        if inner is outer:
            return True
        inner = inner.parent
    return False


def _child_of(block: Stmt, s: Stmt) -> Stmt | None:
    while s is not None and s.parent is not block:
        s = s.parent
    return s


def _common_block(stmts: list[Stmt]) -> Stmt | None:
    chains = []
    for s in stmts:
        chain = []
        p = s.parent
        while p is not None:
            if p.kind == 'block':
                chain.append(p)
            p = p.parent
        chains.append(chain[::-1])
    common = None
    for level in zip(*chains):
        if all(x is level[0] for x in level):
            common = level[0]
        else:
            break
    return common


def _label_after(block: Stmt, pos: int) -> bool:
    """Whether a label in block (at any depth) follows pos: a goto could jump past a declaration put there."""
    return any(x.kind == 'label' and x.start > pos for x in block.walk())


def _is_constant(n: Node) -> bool:
    return all(x.kind in ('num', 'chr', 'unary', 'paren', 'binary', 'cast') or (x.kind == 'id' and x.op == 'NULL')
               for x in n.walk())


def _chain_operands(n: Node, op: str):
    if n.kind == 'binary' and n.op == op:
        yield from _chain_operands(n.kids[0], op)
        yield from _chain_operands(n.kids[1], op)
    else:
        yield n


def _tokens_key(text: str, n: Node) -> str:
    return re.sub(r'\s+', '', re.sub(r'//[^\n]*|/\*.*?\*/', '', text[n.start:n.end], flags=re.S))


def _type_decl(t: str, name: str) -> str:
    return f'{t[:-1]} *{name}' if t.endswith('*') else f'{t} {name}'


def _temp_name(n: Node, taken: set) -> str:
    if n.kind == 'member':
        base = n.name
    elif n.kind == 'index':
        base = 'element'
    elif n.kind == 'binary':
        base = {'+': 'sum', '-': 'difference', '*': 'product', '/': 'quotient', '%': 'remainder',
                '&': 'masked', '|': 'combined', '^': 'toggled', '<<': 'shifted', '>>': 'shifted'}.get(n.op, 'value')
    elif n.kind == 'call':
        callee = n.kids[0]
        base = callee.name if callee.kind == 'member' else callee.op if callee.kind == 'id' else 'result'
        base = (base[:1].lower() + base[1:]) if base else 'result'
        if base in PURE_CALLS:
            base += 'Value'
    else:
        base = 'value'
    name, i = base, 2
    while name in taken or name in DECL_KEYWORDS or name in STATEMENT_WORDS:
        name = f'{base}{i}'
        i += 1
    taken.add(name)
    return name


# --------------------------------------------------------------------------
# Inline accessors (the `accessor` kind)
# --------------------------------------------------------------------------

@dataclass
class Accessor:
    """A one-line inline function whose body is `return EXPR;` with EXPR free of calls and stores."""
    name: str
    params: list            # parameter names, in order
    param_types: list       # their normalised types (None when unknown)
    expr: str               # the returned expression's text
    cls: str = ''           # the class whose member it is ('' for a free function)
    origin: str = ''        # where it is defined (file name)

    @property
    def member(self) -> bool:
        return bool(self.cls)


_ACCESSOR_DEF = re.compile(
    r'^[ \t]*(?P<head>(?:(?:static|inline|__inline|__forceinline)\s+)*)(?P<ret>[A-Za-z_][\w \t\*&:<>]*?[\s\*&])'
    r'(?:(?P<cls>[A-Za-z_]\w*)::)?(?P<name>[A-Za-z_]\w*)\s*\((?P<params>[^()]*)\)\s*(?:const\s*)?'
    r'\{\s*return\s+(?P<expr>[^;{}]+?)\s*;\s*\}', re.M)
_ACCESSOR_WORDS = frozenset({'static_cast', 'reinterpret_cast', 'const_cast', 'sizeof'})


def _enclosing_class(text: str, pos: int) -> str:
    """The class or struct whose body holds text[pos] ('' at namespace scope)."""
    depth, k = 0, pos
    while k > 0:
        k -= 1
        c = text[k]
        if c == '}':
            depth += 1
        elif c == '{':
            if depth == 0:
                head = text[max(0, text.rfind(';', 0, k), text.rfind('}', 0, k)) + 1:k]
                m = re.search(r'\b(?:class|struct|union)\s+([A-Za-z_]\w*)[^;()]*$', head)
                return m.group(1) if m else ''
            depth -= 1
    return ''


def parse_accessors(text: str, origin: str = '') -> list[Accessor]:
    """The accessors defined in one source or header text (virtual functions and operators excluded)."""
    out = []
    for m in _ACCESSOR_DEF.finditer(text):
        ret = m.group('ret')
        if 'virtual' in ret.split() or 'operator' in ret or m.group('name') in STATEMENT_WORDS | DECL_KEYWORDS:
            continue
        if ret.strip() in ('return', 'else') or ret.split()[0] in STATEMENT_WORDS:
            continue
        expr = m.group('expr')
        try:
            toks = tokenize(expr)
        except ParseError:
            continue
        if any(t.text in ('=', '++', '--') or (t.kind == 'op' and t.text in ASSIGN) for t in toks):
            continue
        calls = [i for i, t in enumerate(toks[:-1]) if t.kind == 'id' and toks[i + 1].text == '(' and
                 t.text not in _ACCESSOR_WORDS and t.text not in PURE_CALLS]
        if calls or not any(t.kind == 'id' for t in toks):
            continue                    # a call, or a constant stub rather than an accessor
        params, types = [], []
        for piece in [p.strip() for p in m.group('params').split(',') if p.strip() and p.strip() != 'void']:
            words = re.findall(r'[A-Za-z_]\w*', piece.split('=')[0])
            if not words or words[-1] in DECL_KEYWORDS:
                params = None
                break
            params.append(words[-1])
            types.append(normalise_type(piece[:piece.rfind(words[-1])].replace('&', '')))
        if params is None:
            continue
        cls = m.group('cls') or _enclosing_class(text, m.start('name'))
        out.append(Accessor(m.group('name'), params, types, expr, cls, origin))
    return out


def unit_accessors(unit: Path, text: str | None = None) -> list[Accessor]:
    """The accessors the unit defines or its quoted includes define (transitively, under src/)."""
    text = unit.read_text(encoding='latin-1') if text is None else text
    seen, out, todo, virtual = set(), [], [(unit, text)], set()
    while todo:
        path, body = todo.pop(0)
        out.extend(parse_accessors(body, path.name))
        virtual.update(re.findall(r'\bvirtual\b[^;{}()]*?\b([A-Za-z_]\w*)\s*\(', body))
        for inc in re.findall(r'^\s*#\s*include\s+"([^"]+)"', body, re.M):
            for base in (path.parent, ROOT / 'src/krusty2', ROOT / 'src'):
                cand = (base / inc).resolve()
                if cand.is_file():
                    if cand not in seen:
                        seen.add(cand)
                        todo.append((cand, cand.read_text(encoding='latin-1')))
                    break
    # a member defined out of line whose class declares it virtual dispatches: not an accessor
    return [a for a in out if not (a.member and a.name in virtual)]


def _simple_expr(n: Node) -> bool:
    """An identifier, literal, `this` or member chain of them: safe to name twice."""
    if n.kind in ('id', 'num', 'chr', 'this'):
        return True
    if n.kind in ('member', 'paren'):
        return _simple_expr(n.kids[0])
    return False


class SiteFinder:
    def __init__(self, fn: Function, env: TypeEnv | None = None, accessors: list | None = None):
        self.fn = fn
        self.src = Source(fn.text)
        self.an = Analysis(fn)
        self.env = env or TypeEnv(fn)
        self.accessors = parse_accessors(fn.text) if accessors is None else accessors
        self.sites: list[Site] = []
        self.taken = set(self.an.identifiers) | set(self.an.locals) | set(fn.params) | set(self.env.locals)

    def add(self, kind: str, parts: list, note: str, labels: list | None = None, refs: dict | None = None) -> None:
        first = min(self.src.line(p.start) for p in parts)
        last = max(self.src.line(max(p.start, p.end - 1)) for p in parts)
        self.sites.append(Site(kind, parts, note, first, last, labels=labels or ['as is', note], refs=refs or {}))

    def find(self, kinds=KINDS) -> list[Site]:
        for kind in kinds:
            getattr(self, 'find_' + kind)()
        for i, s in enumerate(self.sites, 1):
            s.name = f'{s.kind[:4].upper()}{i}'
        return self.sites

    def text(self, n) -> str:
        return self.fn.text[n.start:n.end]

    def all_nodes(self):
        for s in self.fn.body.walk():
            for e in s.expressions():
                for n in e.walk():
                    yield n, s

    def uses(self, name: str) -> list[Node]:
        return [n for n, _ in self.all_nodes() if n.kind == 'id' and n.op == name]

    def enclosing_loops(self, s: Stmt) -> list[Stmt]:
        out = []
        p = s.parent
        while p is not None:
            if p.kind in LOOPS:
                out.append(p)
            p = p.parent
        return out

    def use_loops(self, use: Node) -> set[int]:
        """The loops that evaluate `use` each iteration (its statement's, and the loop whose test or step holds it)."""
        s = self.an.stmt_of[id(use)]
        loops = {id(x) for x in self.enclosing_loops(s)}
        if s.kind in LOOPS and any(e is not None and e.start <= use.start and use.end <= e.end
                                   for e in (s.cond, s.step)):
            loops.add(id(s))
        if s.parent is not None and s.parent.kind == 'for' and s is s.parent.init:
            loops.discard(id(s.parent))
        return loops

    def lvalue_use(self, n: Node) -> bool:
        parent = self.an.parent.get(id(n))
        return parent is not None and ((parent.kind == 'assign' and parent.kids[0] is n) or
                                       (parent.kind in ('unary', 'postfix') and parent.op in ('++', '--', '&')))

    def unconditional(self, n: Node) -> bool:
        child, parent = n, self.an.parent.get(id(n))
        while parent is not None:
            if parent.kind == 'binary' and parent.op in ('&&', '||') and parent.kids[1] is child:
                return False
            if parent.kind == 'cond' and child is not parent.kids[0]:
                return False
            child, parent = parent, self.an.parent.get(id(parent))
        return True

    # ---------------------------------------------------------------- commute
    def find_commute(self) -> None:
        for n, s in self.all_nodes():
            if n.kind != 'binary' or n.op not in COMMUTATIVE:
                continue
            a, b = n.kids
            if a.kind == 'str' or b.kind == 'str':
                continue
            if n.op == '+' and (is_pointer(self.env.of(a)) or is_pointer(self.env.of(b))):
                continue                    # `i + p` is not how pointer arithmetic is written
            ea, eb = self.an.expr_effects(a), self.an.expr_effects(b)
            if ea.writes or eb.writes:
                continue
            if (ea.call and (eb.memory() or eb.call)) or (eb.call and (ea.memory() or ea.call)):
                continue
            op_text = self.fn.text[a.end:b.start]
            alt = [*_wrap(b, _needs_parens(b, n, False)), op_text, *_wrap(a, _needs_parens(a, n, True))]
            part = _inline_or_lines(self.src, n.start, n.end, [[(n.start, n.end)], alt])
            self.add('commute', [part], f'{self.text(n)} -> {_render_segments(self.fn.text, alt)}')

    # ---------------------------------------------------------------- swap
    SWAPPABLE = ('decl', 'expr', 'if', 'for', 'while', 'do', 'block', 'switch')

    def find_swap(self) -> None:
        for blk in self.fn.body.walk():
            if blk.kind != 'block':
                continue
            for a, b in zip(blk.kids, blk.kids[1:]):
                if a.kind not in self.SWAPPABLE or b.kind not in self.SWAPPABLE:
                    continue
                if not (self.src.owns_lines(a.start, a.end) and self.src.owns_lines(b.start, b.end)):
                    continue
                if max(self.src.line(x.end) - self.src.line(x.start) + 1 for x in (a, b)) > 15:
                    continue
                if not independent(self.an.stmt_effects(a), self.an.stmt_effects(b)):
                    continue
                s0, a_end = self.src.lines_span(a.start, a.end)
                _, b_end = self.src.lines_span(b.start, b.end)
                part = Part(s0, b_end, [[(s0, b_end)], [(a_end, b_end), (s0, a_end)]], lines=True)
                self.add('swap', [part], f'swap the statements at lines {self.src.line(a.start)} and '
                                         f'{self.src.line(b.start)}', refs={'a': a, 'b': b})

    # ---------------------------------------------------------------- temporaries
    def find_fold(self) -> None:
        for s in self.fn.body.walk():
            if s.kind != 'decl' or len(s.decls) != 1 or s.parent is None or s.parent.kind != 'block':
                continue
            d = s.decls[0]
            if d.init is None or d.array or d.ctor or d.init_list or d.pointer == '&':
                continue
            if d.name in self.an.addr_taken or self.an.decl_count.get(d.name) != 1 or d.name in self.fn.params \
                    or 'static' in s.type_text.split() or not self.src.owns_lines(s.start, s.end):
                continue
            uses = [u for u in self.uses(d.name) if not (s.start <= u.start < s.end)]
            if len(uses) != 1 or self.lvalue_use(uses[0]):
                continue
            use = uses[0]
            use_stmt = self.an.stmt_of[id(use)]
            if self.use_loops(use) != {id(x) for x in self.enclosing_loops(s)}:
                continue
            declared = normalise_type(s.type_text + d.pointer)
            if declared is None or self.env.of(d.init) != declared:
                continue
            if not self._fold_safe(s, use, use_stmt, d.init):
                continue
            parent = self.an.parent.get(id(use))
            right = parent is not None and len(parent.kids) > 1 and parent.kids[-1] is use
            decl_lines = self.src.lines_span(s.start, s.end)
            p1 = Part(decl_lines[0], decl_lines[1], [[decl_lines], []], lines=True)
            p2 = _inline_or_lines(self.src, use.start, use.end,
                                  [[(use.start, use.end)], _wrap(d.init, _needs_parens(d.init, parent, right))])
            if p2.start < decl_lines[1]:
                continue
            kids = s.parent.kids
            holder = _child_of(s.parent, use_stmt)
            self.add('fold', [p1, p2], f'fold {d.name} = {self.text(d.init)} into line {self.src.line(use.start)}',
                     refs={'decl': s, 'use': use_stmt, 'mid': kids[kids.index(s) + 1:kids.index(holder)]})

    def _fold_safe(self, decl: Stmt, use: Node, use_stmt: Stmt, init: Node) -> bool:
        """Nothing between the declaration and the use changes what the initializer reads or calls."""
        ie = self.an.expr_effects(init)
        if self.an.stores(init):
            return False
        holder = _child_of(decl.parent, use_stmt)
        if holder is None:
            return False
        kids = decl.parent.kids
        i, j = kids.index(decl), kids.index(holder)
        if j <= i:
            return False
        if ie.call:
            if j != i + 1 or holder is not use_stmt or holder.kind not in ('expr', 'decl', 'return'):
                return False
            if any(self.an.impure_calls(e) for e in holder.expressions()) or not self.unconditional(use):
                return False
        for mid in kids[i + 1:j]:
            me = self.an.stmt_effects(mid)
            if me.escapes or ((ie.memory() or ie.call) and me.call):
                return False
            if any(_conflict(w, r) for w in me.writes for r in ie.reads):
                return False
        return True

    def find_introduce(self) -> None:
        for s in self.fn.body.walk():
            if s.parent is None or s.parent.kind != 'block' or not self.src.starts_line(s.start):
                continue
            if s.kind in ('expr', 'return') and s.expr is not None:
                root = s.expr
            elif s.kind == 'decl' and len(s.decls) == 1 and s.decls[0].init is not None:
                root = s.decls[0].init
            elif s.kind in ('if', 'switch') and s.cond is not None and not (
                    s.parent.kind == 'if' and s in s.parent.kids[1:]):
                root = s.cond
            else:
                continue
            if _label_after(s.parent, s.start):
                continue
            for n in root.walk():
                if not self._introducible(n, root, s):
                    continue
                t = self.env.of(n)
                if t is None or '[' in t or not (t in INTEGER_TYPES or t in FLOAT_TYPES or is_pointer(t)):
                    continue
                name = _temp_name(n, self.taken)
                indent = self.src.indent(s.start)
                at = self.src.line_start(s.start)
                p1 = Part(at, at, [[], [indent, _type_decl(t, name), ' = ', (n.start, n.end), ';\n']], lines=True)
                p2 = _inline_or_lines(self.src, n.start, n.end, [[(n.start, n.end)], [name]])
                if p2.start < at:
                    continue
                self.add('introduce', [p1, p2], f'{_type_decl(t, name)} = {self.text(n)} before line '
                                                 f'{self.src.line(s.start)}', refs={'stmt': s, 'expr': n})

    def _introducible(self, n: Node, root: Node, s: Stmt) -> bool:
        if n is root and s.kind in ('expr', 'decl'):
            return False
        parent = self.an.parent.get(id(n))
        if n.kind == 'binary':
            if n.op not in ARITHMETIC:
                return False
        elif n.kind in ('member', 'index'):
            if parent is None or not (parent.kind == 'binary' and parent.op in ARITHMETIC or
                                      parent.kind == 'call' and parent.kids[0] is not n):
                return False
        elif n.kind != 'call':
            return False
        if not self.unconditional(n) or self.lvalue_use(n):
            return False
        if parent is not None and parent.kind == 'call' and parent.kids[0] is n:
            return False
        if parent is not None and parent.kind in ('member', 'index') and parent.kids[0] is n:
            return False                        # `(a + b)->x` and `f()[i]` keep their shape
        if parent is not None and parent.kind == 'assign' and parent.op == '=' and parent.kids[1] is n and \
                self.an.key(parent.kids[0])[0] == 'v':
            return False                        # `t = e; x = t;` for a local x is a copy nobody writes
        if self.an.stores(n):
            return False
        ne = self.an.expr_effects(n)
        outside_calls = self.an.impure_calls(root, n)
        outside_stores = self.an.stores(root, n) - (1 if root.kind == 'assign' else 0)
        if outside_stores > 0:
            return False
        return not (outside_calls and (ne.memory() or ne.call))

    # ---------------------------------------------------------------- loops
    def find_loop(self) -> None:
        for s in self.fn.body.walk():
            if s.kind == 'for' and s.init is None and s.cond is None and s.step is None:
                if self.src.starts_line(s.start) and self.src.single_line(s.start, s.head_end):
                    head = self.src.lines_span(s.start, s.head_end)
                    part = Part(head[0], head[1], [[head], [(head[0], s.start), 'while (1)',
                                                            (s.head_end, head[1])]], lines=True)
                    self.add('loop', [part], f'for (;;) -> while (1) at line {self.src.line(s.start)}',
                             ['for (;;)', 'while (1)'], refs={'loop': s})
                continue
            if s.kind not in ('for', 'while') or s.parent is None or s.parent.kind != 'block':
                continue
            body = s.kids[0]
            if body.kind != 'block' or not self.src.starts_line(s.start) or \
                    not self.src.single_line(s.start, s.head_end):
                continue
            if not self.src.starts_line(body.close) or not self.src.ends_line(body.close + 1) or _has_continue(body):
                continue
            cond = s.cond
            indent = self.src.indent(s.start)
            head = self.src.lines_span(s.start, s.head_end)
            close = self.src.lines_span(body.close, body.close + 1)
            pre, tail = (head[0], s.start), (s.head_end, head[1])
            cond_seg = [(cond.start, cond.end)] if cond is not None else ['1']
            pure = cond is not None and not self.an.expr_effects(cond).side
            do_close = [(close[0], body.close + 1), ' while (', *cond_seg, ');', (body.close + 1, close[1])]
            if s.kind == 'while':
                if cond is None or not pure:
                    continue
                if cond.kind == 'num' and cond.op == '1':
                    part = Part(head[0], head[1], [[head], [pre, 'for (;;)', tail]], lines=True)
                    self.add('loop', [part], f'while (1) -> for (;;) at line {self.src.line(s.start)}',
                             ['while (1)', 'for (;;)'], refs={'loop': s})
                    continue
                p1 = Part(head[0], head[1], [[head], [pre, 'if (', *cond_seg, ')\n', indent, 'do', tail]],
                          lines=True)
                p2 = Part(close[0], close[1], [[close], do_close], lines=True)
                self.add('loop', [p1, p2], f'while -> guarded do-while at line {self.src.line(s.start)}',
                         ['while', 'guarded do-while'], refs={'loop': s})
                continue
            # for (init; cond; step)
            if s.init is not None and not self.src.single_line(s.init.start, s.init.end):
                continue
            if s.step is not None and self.an.expr_effects(s.step).escapes:
                continue
            lead = [pre, (s.init.start, s.init.end), ';\n', indent] if s.init is not None else [pre]
            body_indent = self.src.indent(body.kids[0].start) if body.kids else indent + '    '
            step = [body_indent, (s.step.start, s.step.end), ';\n'] if s.step is not None else []
            head_alts = [[head], [*lead, 'while (', *cond_seg, ')', tail]]
            close_alts = [[close], [*step, close]]
            labels = ['for', 'while']
            if pure:
                head_alts.append([*lead, 'if (', *cond_seg, ')\n', indent, 'do', tail])
                close_alts.append([*step, *do_close])
                labels.append('guarded do-while')
            p1 = Part(head[0], head[1], head_alts, lines=True)
            p2 = Part(close[0], close[1], close_alts, lines=True)
            self.add('loop', [p1, p2], f'for loop at line {self.src.line(s.start)} as '
                                       f'{" / ".join(labels[1:])}', labels, refs={'loop': s})

    # ---------------------------------------------------------------- if/else
    def negate(self, c: Node) -> list:
        if c.kind == 'unary' and c.op == '!':
            return [(c.kids[0].start, c.kids[0].end)]
        if c.kind == 'paren':
            inner = c.kids[0]
            if inner.kind == 'unary' and inner.op == '!':
                return [(inner.kids[0].start, inner.kids[0].end)]
            return ['!', (c.start, c.end)]
        if c.kind == 'binary' and c.op in NEGATED:
            a, b = c.kids
            if c.op in ('==', '!=') or (is_integer(self.env.of(a)) and is_integer(self.env.of(b))):
                return [(a.start, a.end), f' {NEGATED[c.op]} ', (b.start, b.end)]
            return ['!(', (c.start, c.end), ')']
        if precedence(c) >= 13:
            return ['!', (c.start, c.end)]
        return ['!(', (c.start, c.end), ')']

    def find_invert(self) -> None:
        for s in self.fn.body.walk():
            if s.kind != 'if' or len(s.kids) != 2 or s.cond is None:
                continue
            then, other = s.kids
            if other.kind == 'if' or (then.kind == 'block') != (other.kind == 'block'):
                continue
            first = self.src.line_start(s.start)
            if self.src.text[first:s.start].strip() not in ('', 'else') or not self.src.ends_line(s.end):
                continue
            end = self.src.line_end(s.end - 1)
            neg = self.negate(s.cond)
            alt = [(first, s.cond.start), *neg, (s.cond.end, then.start), (other.start, other.end),
                   (then.end, other.start), (then.start, then.end), (other.end, end)]
            part = Part(first, end, [[(first, end)], alt], lines=True)
            self.add('invert', [part], f'invert the if at line {self.src.line(s.start)} ({self.text(s.cond)} -> '
                                       f'{_render_segments(self.fn.text, neg)})', refs={'if': s})

    # ---------------------------------------------------------------- compound assignment
    def find_compound(self) -> None:
        ops = ('+', '-', '*', '/', '%', '&', '|', '^', '<<', '>>')
        for n, _ in self.all_nodes():
            if n.kind != 'assign':
                continue
            lhs, rhs = n.kids
            if self.an.expr_effects(lhs).side:
                continue
            if n.op != '=':
                op = n.op[:-1]
                probe = Node('binary', op, [lhs, rhs], lhs.start, rhs.end)
                # `x |= a | b` is `x = x | a | b` as written; the reassociation is exact for & | ^
                flat = rhs.kind == 'binary' and rhs.op == op and (op in ('&', '|', '^') or (
                    op in ('+', '*') and all(is_integer(self.env.of(x)) and not is_pointer(self.env.of(x))
                                             for x in (lhs, *_chain_operands(rhs, op)))))
                alt = [(lhs.start, lhs.end), ' = ', (lhs.start, lhs.end), f' {op} ',
                       *_wrap(rhs, not flat and _needs_parens(rhs, probe, True))]
            elif rhs.kind == 'binary' and rhs.op in ops:
                key = _tokens_key(self.fn.text, lhs)
                if _tokens_key(self.fn.text, rhs.kids[0]) == key:
                    alt = [(lhs.start, lhs.end), f' {rhs.op}= ', (rhs.kids[1].start, rhs.kids[1].end)]
                else:
                    chain = rhs
                    while chain.kind == 'binary' and chain.op == rhs.op and \
                            _tokens_key(self.fn.text, chain.kids[0]) != key:
                        chain = chain.kids[0]
                    if chain is rhs or chain.kind != 'binary' or chain.op != rhs.op:
                        continue
                    if rhs.op not in ('&', '|', '^') and not (rhs.op in ('+', '*') and all(
                            is_integer(self.env.of(x)) and not is_pointer(self.env.of(x))
                            for x in _chain_operands(rhs, rhs.op))):
                        continue
                    alt = [(lhs.start, lhs.end), f' {rhs.op}= ', (chain.kids[1].start, rhs.end)]
            else:
                continue
            part = _inline_or_lines(self.src, n.start, n.end, [[(n.start, n.end)], alt])
            self.add('compound', [part], f'{self.text(n)} -> {_render_segments(self.fn.text, alt)}')

    # ---------------------------------------------------------------- ++i / i++
    def find_incdec(self) -> None:
        for s in self.fn.body.walk():
            roots = [s.expr] if s.kind == 'expr' and s.expr is not None else []
            if s.kind == 'for' and s.step is not None:
                roots.append(s.step)
            for e in roots:
                for n in ([e] if e.kind != 'comma' else e.kids):
                    if n.kind == 'unary' and n.op in ('++', '--'):
                        alt = [(n.kids[0].start, n.kids[0].end), n.op]
                    elif n.kind == 'postfix':
                        alt = [n.op, (n.kids[0].start, n.kids[0].end)]
                    else:
                        continue
                    part = _inline_or_lines(self.src, n.start, n.end, [[(n.start, n.end)], alt])
                    self.add('incdec', [part], f'{self.text(n)} -> {_render_segments(self.fn.text, alt)}')

    # ---------------------------------------------------------------- !p / p == NULL
    def zero(self, n: Node) -> str:
        return 'NULL' if is_pointer(self.env.of(n)) else '0'

    def tested(self, n: Node, s: Stmt) -> bool:
        """Whether n's value is only tested (a condition, an operand of && || !, a ?: test)."""
        parent = self.an.parent.get(id(n))
        if parent is None:
            return n is s.cond and s.kind in ('if', 'while', 'do', 'for')
        if parent.kind == 'binary' and parent.op in ('&&', '||'):
            return True
        return parent.kind == 'cond' and parent.kids[0] is n

    def find_nullcmp(self) -> None:
        for n, s in self.all_nodes():
            if n.kind == 'unary' and n.op == '!':
                x = n.kids[0]
                if (x.kind == 'binary' and x.op in NEGATED) or (x.kind == 'unary' and x.op == '!'):
                    continue
                probe = Node('binary', '==', [x, x], n.start, n.end)
                alt = [*_wrap(x, _needs_parens(x, probe, False)), ' == ', self.zero(x)]
                parent = self.an.parent.get(id(n))
                if _needs_parens(probe, parent, parent is not None and parent.kids[-1] is n):
                    alt = ['(', *alt, ')']
            elif n.kind == 'binary' and n.op in ('==', '!=') and n.kids[1].kind in ('id', 'num') and \
                    n.kids[1].op in ('NULL', '0'):
                x = n.kids[0]
                if n.op == '==':
                    alt = ['!', *_wrap(x, precedence(x) < 13)]
                elif self.tested(n, s):
                    alt = [(x.start, x.end)]
                else:
                    continue
            elif n.kind in ('id', 'member', 'call', 'index') and self.tested(n, s):
                if self.env.of(n) in FLOAT_TYPES:
                    continue
                alt = [(n.start, n.end), ' != ', self.zero(n)]
            else:
                continue
            part = _inline_or_lines(self.src, n.start, n.end, [[(n.start, n.end)], alt])
            self.add('nullcmp', [part], f'{self.text(n)} -> {_render_segments(self.fn.text, alt)}')

    # ---------------------------------------------------------------- declaration placement
    def find_declplace(self) -> None:
        top = self.fn.body
        for s in list(top.walk()):
            if s.kind != 'decl' or len(s.decls) != 1 or s.parent is None or s.parent.kind != 'block':
                continue
            d = s.decls[0]
            words = s.type_text.split()
            if self.an.decl_count.get(d.name) != 1 or d.name in self.fn.params or d.ctor or d.init_list or \
                    d.name in self.an.hidden or 'static' in words or 'const' in words or d.pointer == '&' or \
                    not self.src.owns_lines(s.start, s.end):
                continue
            if s.parent is top:
                self._down(s, d)
            else:
                self._up(s, d)

    def _down(self, s: Stmt, d: Declarator) -> None:
        """A declaration at function top moved to the block of its first use."""
        uses = [u for u in self.uses(d.name) if not (s.start <= u.start < s.end)]
        if not uses:
            return
        stmts = [self.an.stmt_of[id(u)] for u in uses]
        block = _common_block(stmts)
        if block is None or block is self.fn.body:
            return
        if d.init is not None and self.an.expr_effects(d.init).side:
            return
        if d.name in self.an.addr_taken:
            return                          # a pointer to it may outlive the narrower block
        holders = [_child_of(block, x) for x in stmts]
        holder = min(holders, key=block.kids.index)
        if holder.kind == 'decl' or not self.src.owns_lines(holder.start, holder.end):
            return
        if _label_after(block, holder.start):
            return                          # a goto could jump past the moved initialization
        rhs = holder.expr.kids[1] if holder.kind == 'expr' and holder.expr is not None and \
            holder.expr.kind == 'assign' and holder.expr.op == '=' and holder.expr.kids[0].kind == 'id' and \
            holder.expr.kids[0].op == d.name else None
        if rhs is not None and any(rhs.start <= u.start < rhs.end for u in uses):
            rhs = None
        in_loop = bool(self.enclosing_loops(holder))
        if rhs is None and (in_loop or (d.init is not None and not _is_constant(d.init))):
            return
        decl_lines = self.src.lines_span(s.start, s.end)
        hold_lines = self.src.lines_span(holder.start, holder.end)
        indent = self.src.indent(holder.start)
        alts1 = [[decl_lines], []]
        alts2 = [[hold_lines], [indent, (s.type_start, d.end), ';\n', hold_lines]]
        labels = ['at function top', 'before its first use']
        if rhs is not None and not d.array:
            alts1.append([])
            alts2.append([(hold_lines[0], holder.start), (s.type_start, d.name_end), ' = ', (rhs.start, rhs.end),
                          ';', (holder.end, hold_lines[1])])
            labels.append('initialised at its first assignment')
        p1 = Part(decl_lines[0], decl_lines[1], alts1, lines=True)
        p2 = Part(hold_lines[0], hold_lines[1], alts2, lines=True)
        self.add('declplace', [p1, p2], f'{d.name}: declared at line {self.src.line(holder.start)} instead of '
                                        f'{self.src.line(s.start)}', labels,
                 refs={'decl': s, 'holder': holder} if d.init is not None else {})

    def _up(self, s: Stmt, d: Declarator) -> None:
        """A block declaration moved to the function top."""
        if d.init is not None and (d.array or not self.src.single_line(d.init.start, d.init.end)):
            return
        block = s.parent
        if any(not (block.start <= u.start < block.end) for u in self.uses(d.name)):
            return                          # the name means something else outside the block
        top = self.fn.body
        last = None
        for k in top.kids:
            if k.kind != 'decl':
                break
            last = k
        if last is not None:
            at, indent = self.src.line_end(last.end - 1), self.src.indent(last.start)
        elif top.kids:
            at, indent = self.src.line_start(top.kids[0].start), self.src.indent(top.kids[0].start)
        else:
            return
        if at > s.start:
            return
        decl_lines = self.src.lines_span(s.start, s.end)
        keep = [self.src.indent(s.start), d.name, ' = ', (d.init.start, d.init.end), ';\n'] if d.init else []
        p1 = Part(at, at, [[], [indent, (s.type_start, d.name_end), ';\n']], lines=True)
        p2 = Part(decl_lines[0], decl_lines[1], [[decl_lines], keep], lines=True)
        self.add('declplace', [p1, p2], f'{d.name}: declared at function top instead of line '
                                        f'{self.src.line(s.start)}', ['in its block', 'at function top'])

    # ---------------------------------------------------------------- inline accessors
    def find_accessor(self) -> None:
        """A call of a one-line inline accessor read in place (`Host()->x` -> `((T*)renderContext)->x`), and
        an in-place read an accessor of the unit spells (`stream->fileHandle` -> `FileOf(stream)`). VC6 gives
        an inline accessor's result no turn in its scratch-register rotation, so the two spellings can
        allocate differently (ProjectedShadow::Init, FileStream::Seek)."""
        by_name: dict[str, list[Accessor]] = {}
        for a in self.accessors:
            by_name.setdefault(a.name, []).append(a)
        self._groups: dict[tuple, list] = {}
        for n, s in self.all_nodes():
            if n.kind == 'call':
                self._accessor_inline(n, by_name)
            elif n.kind in ('member', 'id', 'cast'):
                self._accessor_use(n)
        # One site per accessor and direction: every use, or one use alone (the search's accumulation
        # over separate sites would rarely reach `every use` of a long list).
        for (direction, name), uses in self._groups.items():
            choices = [list(range(len(uses)))] + ([[i] for i in range(len(uses))] if len(uses) > 1 else [])
            parts = []
            for i, (target, rep) in enumerate(uses):
                alts = [[(target.start, target.end)]] + \
                    [[rep] if i in ch else [(target.start, target.end)] for ch in choices]
                parts.append(_inline_or_lines(self.src, target.start, target.end, alts))
            first = self.text(uses[0][0])
            what = 'read in place' if direction == 'inline' else f'through {name}'
            labels = ['as is', f'{what} at every use'] + \
                [f'{what} at line {self.src.line(uses[i][0].start)} alone' for ch in choices[1:] for i in ch]
            self.add('accessor', parts, f'{first} -> {uses[0][1]} ({len(uses)} use{"s" if len(uses) > 1 else ""})',
                     labels)

    def _obj_class(self, obj: Node | None, op: str | None) -> str | None:
        if obj is None:
            return self.env.this_class or None
        t = self.env.of(obj)
        if t is None:
            return None
        t = t.replace('const ', '').strip()
        if op == '->':
            return t[:-1].strip() if t.endswith('*') else None
        return None if t.endswith('*') else t

    def _accessor_inline(self, n: Node, by_name: dict) -> None:
        callee, args = n.kids[0], n.kids[1:]
        if callee.kind == 'id':
            name, obj, op = callee.op, None, None
        elif callee.kind == 'member':
            name, obj, op = callee.name, callee.kids[0], callee.op
        else:
            return
        cands = [a for a in by_name.get(name, ()) if len(a.params) == len(args)]
        if obj is not None:
            cands = [a for a in cands if a.member]
        elif any(not a.member for a in cands):
            cands = [a for a in cands if not a.member]
        cls = self._obj_class(obj, op)
        if cls and any(a.cls == cls for a in cands):
            cands = [a for a in cands if a.cls == cls or not a.member]
        if not cands or len({(a.expr, a.cls, tuple(a.params)) for a in cands}) > 1:
            return
        rep = self._inline_text(cands[0], obj, op, args)
        if rep is None:
            return
        parent = self.an.parent.get(id(n))
        right = parent is not None and len(parent.kids) > 1 and parent.kids[-1] is n
        try:
            toks = tokenize(rep)
            node = parse_expression(toks, 0, len(toks), self.fn.types)
        except ParseError:
            node = None
        need = True if node is None else _needs_parens(node, parent, right)
        self._groups.setdefault(('inline', name), []).append((n, '(' + rep + ')' if need else rep))

    def _inline_text(self, a: Accessor, obj: Node | None, op: str | None, args: list) -> str | None:
        """The accessor's expression with the arguments and the object substituted, or None if that would
        evaluate an argument with effects other than once."""
        toks = tokenize(a.expr)
        uses = {p: sum(1 for t in toks if t.kind == 'id' and t.text == p) for p in a.params}
        for p, arg in zip(a.params, args):
            eff = self.an.expr_effects(arg)
            if (uses[p] > 1 and not _simple_expr(arg)) or (uses[p] != 1 and (eff.side or eff.call)):
                return None
        if obj is not None and self.an.expr_effects(obj).side:
            return None
        sub = dict(zip(a.params, args))
        out, pos = [], 0
        member_seen = False
        for i, t in enumerate(toks):
            out.append(a.expr[pos:t.start])
            pos = t.end
            prev = toks[i - 1].text if i else ''
            nxt = toks[i + 1].text if i + 1 < len(toks) else ''
            if t.kind != 'id' or prev in ('.', '->', '::'):
                out.append(t.text)
            elif t.text in sub:
                arg = sub[t.text]
                out.append(('(' + self.text(arg) + ')') if precedence(arg) < 16 else self.text(arg))
            elif a.member and t.text not in self.fn.types and t.text not in _ACCESSOR_WORDS and \
                    t.text not in BUILTIN_TYPES and t.text not in DECL_KEYWORDS and nxt not in ('(', '*', '::') \
                    and prev != '<' and t.text != 'this' and not t.text.isupper():
                member_seen = True
                if obj is None:
                    out.append(t.text)
                else:
                    o = self.text(obj)
                    out.append(('(' + o + ')' if precedence(obj) < 16 else o) + op + t.text)
            else:
                out.append(t.text)
        out.append(a.expr[pos:])
        if a.member and obj is not None and not member_seen and 'this' not in a.expr:
            return None
        if 'this' in a.expr and obj is not None:
            return None
        return ''.join(out)

    def _accessor_use(self, n: Node) -> None:
        if self.lvalue_use(n):
            return
        parent = self.an.parent.get(id(n))
        if parent is not None and parent.kind == 'call' and parent.kids[0] is n:
            return
        for a in self.accessors:
            rep = self._use_text(a, n)
            if rep is None:
                continue
            target = n
            if n.kind == 'cast' and parent is not None and parent.kind == 'paren':
                target = parent
            self._groups.setdefault(('use', a.name), []).append((target, rep))
            return

    def _use_text(self, a: Accessor, n: Node) -> str | None:
        """`Name(...)` when n is the accessor's expression spelled in place."""
        expr = re.sub(r'\s+', '', a.expr)
        if not a.member:
            if len(a.params) != 1 or n.kind != 'member':
                return None
            p = a.params[0]
            if expr != f'{p}{n.op}{n.name}' or a.param_types[0] is None:
                return None
            want = a.param_types[0].replace('const ', '').strip()
            got = (self.env.of(n.kids[0]) or '').replace('const ', '').strip()
            if got != want:
                return None
            return f'{a.name}({self.text(n.kids[0])})'
        if a.params:
            return None
        if n.kind == 'cast':
            m = re.fullmatch(r'\(([^()]+)\)([A-Za-z_]\w*)', expr)
            inner = n.kids[0]
            if not m or normalise_type(m.group(1)) != normalise_type(n.op):
                return None
            field_name = m.group(2)
        else:
            if not re.fullmatch(r'[A-Za-z_]\w*', expr):
                return None
            inner, field_name = n, expr
        if inner.kind == 'member' and inner.name == field_name:
            if self._obj_class(inner.kids[0], inner.op) != a.cls:
                return None
            o = self.text(inner.kids[0])
            return f'{"(" + o + ")" if precedence(inner.kids[0]) < 16 else o}{inner.op}{a.name}()'
        if inner.kind == 'id' and inner.op == field_name and field_name not in self.env.locals and \
                self.env.this_class == a.cls:
            return f'{a.name}()'
        return None

    # ---------------------------------------------------------------- shared failure tails
    def _stmts_key(self, stmts: list) -> str:
        return ' '.join(t.text for x in stmts for t in tokenize(self.fn.text, x.start, x.end))

    def find_tail(self) -> None:
        """Per-arm copies of the function's closing statements (`Release(); return NULL;`) replaced by a
        `goto` to one labelled copy, and `goto`s to a short labelled tail replaced by copies of it."""
        top = self.fn.body
        kids = top.kids
        labels = {self.fn.text[x.start:x.end].rstrip(':').strip() for x in top.walk() if x.kind == 'label'}
        for k in (2, 3):
            if len(kids) <= k:
                continue
            tail = kids[-k:]
            if tail[-1].kind != 'return' or any(x.kind not in ('expr', 'return') for x in tail):
                continue
            if not self.src.owns_lines(tail[0].start, tail[-1].end):
                continue
            key = self._stmts_key(tail)
            copies = []
            for blk in top.walk():
                if blk.kind == 'block' and blk is not top and len(blk.kids) >= k and \
                        self._stmts_key(blk.kids[-k:]) == key and \
                        self.src.owns_lines(blk.kids[-k].start, blk.kids[-1].end) and \
                        not (len(blk.kids) > k and blk.kids[-k - 1].kind == 'label'):
                    copies.append(blk.kids[-k:])
            if not copies:
                continue
            before = kids[-k - 1]
            if before.kind == 'label':
                label, insert = self.fn.text[before.start:before.end].rstrip(':').strip(), False
            else:
                label = next(x for x in ('fail', 'failed', 'error', 'cleanup') if x not in labels and
                             x not in self.taken)
                insert = True
            choices = [list(range(len(copies)))] + ([[i] for i in range(len(copies))] if len(copies) > 1 else [])
            parts = []
            if insert:
                at = self.src.line_start(tail[0].start)
                parts.append(Part(at, at, [[]] + [[f'{label}:\n'] for _ in choices], lines=True))
            for i, c in enumerate(copies):
                span = self.src.lines_span(c[0].start, c[-1].end)
                go = [self.src.indent(c[0].start), f'goto {label};\n']
                parts.append(Part(span[0], span[1], [[span]] + [go if i in ch else [span] for ch in choices],
                                  lines=True))
            names = ['every copy'] + [f'the copy at line {self.src.line(copies[i][0].start)}'
                                      for ch in choices[1:] for i in ch]
            self.add('tail', parts, f'{len(copies)} copies of the closing {k} statements -> goto {label}',
                     ['per-arm copies'] + [f'goto {label}: {x}' for x in names])
        self._tail_copies(top, labels)

    def _tail_copies(self, top: Stmt, labels: set) -> None:
        kids = top.kids
        for i, lab in enumerate(kids):
            if lab.kind != 'label':
                continue
            tail = kids[i + 1:]
            if not 1 <= len(tail) <= 3 or tail[-1].kind != 'return' or \
                    any(x.kind not in ('expr', 'return') for x in tail):
                continue
            name = self.fn.text[lab.start:lab.end].rstrip(':').strip()
            gotos = [x for x in top.walk() if x.kind == 'goto' and
                     re.fullmatch(r'goto\s+' + re.escape(name) + r'\s*;', self.fn.text[x.start:x.end].strip())]
            if not gotos or any(not self.src.owns_lines(g.start, g.end) for g in gotos) or \
                    not self.src.owns_lines(lab.start, lab.end):
                continue
            choices = [list(range(len(gotos)))] + ([[j] for j in range(len(gotos))] if len(gotos) > 1 else [])
            lab_lines = self.src.lines_span(lab.start, lab.end)
            parts = [Part(lab_lines[0], lab_lines[1],
                          [[lab_lines]] + [[] if len(ch) == len(gotos) else [lab_lines] for ch in choices],
                          lines=True)]
            for j, g in enumerate(gotos):
                span = self.src.lines_span(g.start, g.end)
                indent = self.src.indent(g.start)
                copy = [seg for x in tail for seg in (indent, (x.start, x.end), '\n')]
                if g.parent is not None and g.parent.kind != 'block':
                    # an unbraced arm (`if (c)\n goto fail;`): the copy needs braces
                    arm = g.parent
                    if arm.kind != 'if' or not arm.kids or arm.kids[0] is not g or arm.head_end < 0:
                        break
                    head = self.src.line_start(arm.head_end)
                    span = (head, span[1])
                    copy = [(head, arm.head_end), ' {\n', *copy, self.src.indent(arm.start), '}\n']
                parts.append(Part(span[0], span[1], [[span]] + [copy if j in ch else [span] for ch in choices],
                                  lines=True))
            else:
                self.add('tail', parts, f'goto {name} -> its {len(tail)} statements copied',
                         ['goto'] + ['copied at every goto'] +
                         [f'copied at line {self.src.line(gotos[j].start)}' for ch in choices[1:] for j in ch])


def apply_site(text: str, site: Site, choice: int) -> str:
    """The unit text with one site set to one alternative (no other site applied)."""
    out, pos = [], 0
    for p in sorted(site.parts, key=lambda p: (p.start, p.end)):
        out.append(text[pos:p.start])
        out.append(_render_segments(text, p.alts[choice]))
        pos = p.end
    out.append(text[pos:])
    return ''.join(out)


# --------------------------------------------------------------------------
# The template
# --------------------------------------------------------------------------

def _clash(a: Part, b: Part) -> bool:
    """Two parts of different sites that cannot both be choice points: partial overlap, one span, one point."""
    if a.start == a.end or b.start == b.end:
        return a.start == a.end == b.start == b.end
    if a.end <= b.start or b.end <= a.start:
        return False
    if (a.start, a.end) == (b.start, b.end):
        return True
    return not ((a.start <= b.start and b.end <= a.end) or (b.start <= a.start and a.end <= b.end))


def compatible(site: Site, chosen: list[Site]) -> bool:
    return not any(_clash(p, q) for other in chosen for p in site.parts for q in other.parts)


def select_sites(sites: list[Site], limit: int) -> list[Site]:
    out: list[Site] = []
    for s in sites:
        if len(out) >= limit:
            break
        if compatible(s, out):
            out.append(s)
    return out


class Template:
    """A tools/sweep_variants.py template of the unit with the chosen sites' parts as choice points.

    A part nested in a span another part's alternatives copy is rendered inside each copy (sweep_variants
    links choices by name); an insertion at the start of a part is rendered before it. A part that cannot
    be expressed where it falls (a line part inside an inline item or after text on its line) makes its
    site `skipped`; callers drop skipped sites and render again."""

    def __init__(self, text: str, sites: list[Site]):
        self.text = text
        self.parts = [(p, s) for s in sites for p in s.parts]
        self.skipped: set[str] = set()
        self.depth = 0

    def render(self) -> str:
        out: list[str] = []
        self._emit(0, len(self.text), out, None, False)
        return ''.join(out)

    def _children(self, start: int, end: int, holder: Part | None, site: Site | None) -> list:
        cands = []
        for p, s in self.parts:
            if p is holder or s is site:        # a site's own parts never nest in its alternatives
                continue
            if p.start == p.end:
                if not start <= p.start < end or (holder is not None and p.start == holder.start):
                    continue
            elif not (start <= p.start and p.end <= end):
                continue
            cands.append((p, s))
        cands.sort(key=lambda x: (x[0].start, x[0].start != x[0].end, -x[0].end))
        picked, cur = [], -1
        for p, s in cands:
            if p.start < cur:
                continue
            picked.append((p, s))
            cur = max(cur, p.end)
        return picked

    def _emit(self, start: int, end: int, out: list, holder: Part | None, inline: bool,
              site: Site | None = None) -> None:
        pos = start
        for p, s in self._children(start, end, holder, site):
            out.append(self.text[pos:p.start])
            pos = p.end
            if not self._part(p, s, out, inline):
                self.skipped.add(s.name)
                self._emit(p.start, p.end, out, p, inline, s)
        out.append(self.text[pos:end])

    def _part(self, p: Part, s: Site, out: list, inline: bool) -> bool:
        if self.depth > 40:             # parts copying each other's spans: not expressible
            return False
        self.depth += 1
        try:
            return self._choice(p, s, out, inline)
        finally:
            self.depth -= 1

    def _choice(self, p: Part, s: Site, out: list, inline: bool) -> bool:
        if p.lines:
            so_far = ''.join(out)       # an empty buffer starts a line item
            if inline or (so_far and not so_far.endswith('\n')):
                return False
        items = []
        for alt in p.alts:
            buf: list[str] = []
            for seg in alt:
                if isinstance(seg, str):
                    buf.append(seg)
                else:
                    self._emit(seg[0], seg[1], buf, p, inline or not p.lines, s)
            items.append(''.join(buf))
        if p.lines:
            if any(item and not item.endswith('\n') for item in items):
                return False
            out.append(f'//@alt {s.name}\n')
            for i, item in enumerate(items):
                if i:
                    out.append('//@|\n')
                out.append(item)
            out.append('//@end\n')
            return True
        if any('\n' in it for it in items):      # nested inline choices are fine; lines are not
            return False
        out.append('{@' + s.name + ':' + '@|'.join(items) + '@}')
        return True


def build_template(text: str, sites: list[Site]) -> tuple[str, list[Site]]:
    """The template text and the sites it holds: clashing sites (the later ones) and sites that cannot be
    expressed are dropped."""
    sites = select_sites(sites, len(sites))
    while True:
        t = Template(text, sites)
        rendered = t.render()
        if not t.skipped:
            return rendered, sites
        sites = [s for s in sites if s.name not in t.skipped]


# --------------------------------------------------------------------------
# Steering and ranking
# --------------------------------------------------------------------------

REASON_KINDS = [
    (('x87', 'operand order', 'expression shape', 'term order', 'stack order', 'operand form'),
     ('commute', 'compound', 'fold', 'introduce', 'accessor')),
    (('block layout', 'loop', 'control flow', 'branch', 'code placement', 'tail', 'jump'),
     ('invert', 'loop', 'swap', 'nullcmp', 'tail')),
    (('frame', 'slot', 'spill', 'home'), ('declplace', 'fold', 'introduce', 'swap')),
    (('zero register', 'constant register', 'register', 'reload', 'cache'),
     ('fold', 'introduce', 'swap', 'nullcmp', 'declplace', 'accessor', 'tail')),
    (('schedul', 'order of', 'call order', 'store order'), ('swap', 'commute')),
    (('instruction selection', 'compare', 'test'), ('nullcmp', 'compound', 'incdec', 'invert')),
]


def steering(row: dict | None) -> dict[str, int]:
    """Kind -> priority (0 first) from a registry row's S reason, measured shape and first divergence."""
    prio = {k: 1 for k in KINDS}
    if not row:
        return prio
    category = (row.get('reason') or '').lower().split(':', 1)[0]
    for keys, kinds in REASON_KINDS:
        if any(k in category for k in keys):
            for k in kinds:
                prio[k] = 0
    measured = row.get('measured') or {}
    shape = measured.get('shape') or {}
    diffs = shape.get('diffs') or []
    if len(diffs) == 4 and diffs[0]:
        raw, frame, reg, _ = diffs
        if frame <= raw * 0.6:
            for k in ('declplace', 'fold', 'introduce'):
                prio[k] = 0
        if reg <= raw * 0.6:
            for k in ('commute', 'swap', 'fold', 'introduce'):
                prio[k] = 0
    if shape.get('calls') is False:
        prio['swap'] = 0
    first = measured.get('first_divergence') or {}
    insn = ' '.join(x for x in (first.get('retail'), first.get('built')) if x)
    if re.search(r'(^|\s)f[a-z]+', insn):
        for k in ('commute', 'compound', 'fold', 'introduce'):
            prio[k] = 0
    if re.search(r'(^|\s)j[a-z]+', insn):
        for k in ('invert', 'loop', 'swap'):
            prio[k] = 0
    return prio


def rank_sites(sites: list[Site], prio: dict[str, int], focus: int | None, near: int = 40) -> list[Site]:
    """Sites within `near` lines of the first divergence first, then by priority and distance."""
    for s in sites:
        s.priority = prio.get(s.kind, 1)
        s.distance = 0 if focus is None or s.first_line <= focus <= s.last_line else \
            min(abs(s.first_line - focus), abs(s.last_line - focus))
    return sorted(sites, key=lambda s: (s.distance > near, s.priority, s.distance, KINDS.index(s.kind),
                                        s.first_line))


# --------------------------------------------------------------------------
# Compiling and scoring
# --------------------------------------------------------------------------

@dataclass
class Target:
    va: int
    size: int
    symbol: str
    unit: Path
    row: dict | None


def resolve_target(spec: str) -> Target:
    """A VA or a decorated symbol -> the function, its unit and its registry row."""
    reg_path = ROOT / 'config/functions.json'
    reg = json.loads(reg_path.read_text(encoding='utf-8')).get('functions', {}) if reg_path.is_file() else {}
    va = int(spec, 16) if re.fullmatch(r'(0x)?[0-9a-fA-F]+', spec) else None
    for key, row in reg.items():
        m = row.get('measured') or {}
        if (va is not None and int(key, 16) == va) or m.get('symbol') == spec:
            if m:
                return Target(int(key, 16), m['size'], m['symbol'], ROOT / row['unit'], row)
    from tools.linked_accuracy import retail_sizes
    from tools.function_registry import function_name
    found = []
    for path in sorted((ROOT / 'src/krusty2').glob('*.bindings.json')):
        data = json.loads(path.read_text(encoding='utf-8'))
        for sym, v in data.items():
            if not isinstance(v, str) or not v.startswith('0x') or sym.startswith('__FILE__') or '@' not in sym:
                continue
            if (va is not None and int(v, 16) == va) or sym == spec:
                unit = path.with_name(path.name[:-len('.bindings.json')] + '.cpp')
                found.append(Target(int(v, 16), retail_sizes().get(int(v, 16), 0), sym, unit, None))
    # A callee is bound in its callers' files too: take the unit that defines it.
    pick = next((t for t in found if t.unit.is_file() and
                 _definitions(read_unit(t.unit)[0], function_name(t.symbol))), found[0] if found else None)
    if pick is not None:
        if not pick.size:       # no reviewed extent: the census's disassembly walk
            exe = Path(os.environ.get('MCM2_EXE', str(ROOT / 'work/game/mcm2.exe')))
            if exe.is_file():
                from mcm2tool.pe import PEImage
                from tools.audit_game_vtables import function_size
                pick.size = function_size(PEImage(exe), pick.va) or 0
        return pick
    raise SystemExit(f'{spec}: not in config/functions.json or any src/krusty2 bindings')


def read_unit(path: Path) -> tuple[str, str]:
    raw = path.read_bytes().decode('latin-1')
    return raw.replace('\r\n', '\n'), ('\r\n' if '\r\n' in raw else '\n')


def write_text(path: Path, text: str, newline: str) -> None:
    with open(path, 'w', encoding='latin-1', newline=newline) as f:
        f.write(text)


def known_types(unit_text: str, extra=()) -> frozenset:
    names = set(WINDOWS_TYPES)
    texts = [unit_text]
    for h in sorted((ROOT / 'src/krusty2').glob('*.h')):
        texts.append(h.read_text(encoding='latin-1'))
    for t in texts:
        names.update(re.findall(r'\b(?:class|struct|union|enum)\s+([A-Za-z_]\w*)', t))
        names.update(re.findall(r'\btypedef\b[^;{}]*?\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*;', t))
        names.update(re.findall(r'\btypedef\b[^;{}]*?\(\s*\w*\s*\*\s*([A-Za-z_]\w*)\s*\)', t))
    names.update(extra)
    return frozenset(n for n in names if n not in STATEMENT_WORDS and n != 'NULL')


class Scorer:
    """Compiles unit texts with the vc6_o2_mt profile and scores the target and the unit's other functions."""

    def __init__(self, target: Target, vc6_root: str, exe: str, jobs: int):
        from mcm2tool.pe import PEImage
        from tools import linked_accuracy as la
        from tools import rank_near_misses as R
        from tools.audit_game_vtables import load_bindings
        self.la, self.R = la, R
        self.target, self.vc6_root, self.jobs = target, vc6_root, jobs
        self.pe = PEImage(exe)
        bnd = target.unit.with_suffix('.bindings.json')
        self.bindings = {k: int(v, 16) for k, v in json.loads(bnd.read_text(encoding='utf-8')).items()
                         if isinstance(v, str) and v.startswith('0x')} if bnd.is_file() else None
        self.retail = la.body(self.pe, target.va, target.size)
        self.retail_tables = la.jump_tables(self.pe, self.retail)
        self.to_retail = R.retail_of(load_bindings())
        self.flags = json.loads((ROOT / 'config/compile_profiles.json').read_text())['profiles']['vc6_o2_mt']
        self.sizes = la.retail_sizes()
        self.base_obj: Path | None = None
        self.base_raw: dict[str, bytes] = {}
        self.base_norm: dict[str, list] = {}
        self.base_score: dict[str, float | None] = {}

    def compile(self, text: str, vdir: Path, newline: str) -> tuple[Path | None, str]:
        import tools.sweep_variants as S
        vdir.mkdir(parents=True, exist_ok=True)
        src = vdir / self.target.unit.name
        obj = vdir / 'variant.obj'
        write_text(src, text, newline)
        obj.unlink(missing_ok=True)
        cmd = S.vc6_command(Path(self.vc6_root), self.flags, [ROOT / 'src/krusty2'], [], src, obj)
        r = subprocess.run(cmd, text=True, encoding='latin-1', stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           cwd=vdir)
        if r.returncode or not obj.is_file():
            errors = [l for l in r.stdout.splitlines() if 'error' in l.lower()]
            return None, (errors[0] if errors else r.stdout[-400:]).strip()
        return obj, ''

    @staticmethod
    def functions(o) -> dict:
        out = {}
        for s in o.symbols:
            if s.section_number <= 0 or s.storage_class not in (2, 3) or '$' in s.name:
                continue
            if o.section(s.section_number).characteristics & 0x20:
                out[s.name] = s
        return out

    def _raw(self, o, s) -> bytes | None:
        try:
            raw, _, rel = o.symbol_extent(s)
        except Exception:       # noqa: BLE001 - a symbol without an extent is not a body
            return None
        names = [(r.virtual_address - s.value, re.sub(r'^\$(SG|L)\d+$', '$',
                                                      getattr(o.symbol_by_index.get(r.symbol_index), 'name', '?')))
                 for r in rel]
        return hashlib.sha1(raw + repr(names).encode()).digest()

    def _norm(self, o, s) -> list:
        return self.la.normalised(self.R.symbol_insns(o, s)[0], True)

    def body_score(self, o, s) -> float | None:
        va = self.bindings.get(s.name) if self.bindings else None
        size = self.sizes.get(va) if va else None
        if not va or not size:
            return None
        return self.la.similarity(self.R.symbol_body(o, s)['insns'], self.la.body(self.pe, va, size), True)

    def score(self, obj: Path, base: bool = False) -> dict:
        import tools.sweep_variants as S
        from mcm2tool.coff import CoffObject
        o = CoffObject(obj)
        t = self.target
        row = S.score_target(self.pe, o, S.Target(t.va, t.size, t.symbol), self.bindings)
        funcs = self.functions(o)
        body = self.R.symbol_body(o, funcs[t.symbol])
        census = self.la.similarity(body['insns'], self.retail, True)
        same = self.la.same_calls(body['calls'], self.la.call_targets(self.retail), self.to_retail)
        first = self.la.first_divergence(body['insns'], self.retail, True)
        shape = self.R.measure(body, self.retail, self.retail_tables, same)
        kind = 'identical' if first is None else shape['kind']
        masked = [shape[k] for k in ('diffs', 'diffs_frame_masked', 'diffs_reg_masked', 'diffs_frame_reg_masked')]
        out = {'exact': row['exact'], 'matching': row['matching'], 'compared': row['compared'],
               'mode': row['mode'], 'census': round(census, 4), 'aligned': row['aligned'],
               'retail_insns': row['retail_insns'], 'insn_diffs': row['insn_diffs'], 'kind': kind,
               'masked_diffs': masked, 'first_divergence': first, 'candidate_size': row['candidate_size']}
        if base:
            self.base_obj = obj
            self.base_masked = masked
            self.base_raw = {n: self._raw(o, s) for n, s in funcs.items() if n != t.symbol}
            out['functions'] = len(funcs)
            return out
        changed, lowered = [], []
        base_o = None
        for name, raw0 in self.base_raw.items():
            s = funcs.get(name)
            if s is not None and self._raw(o, s) == raw0:
                continue
            base_o = base_o or CoffObject(self.base_obj)
            if name not in self.base_norm:
                self.base_norm[name] = self._norm(base_o, self.functions(base_o)[name])
            if s is not None and self._norm(o, s) == self.base_norm[name]:
                continue
            changed.append(name)
            if name not in self.base_score:
                self.base_score[name] = self.body_score(base_o, self.functions(base_o)[name])
            before = self.base_score[name]
            now = self.body_score(o, s) if s is not None else None
            if before is not None and (now is None or now < before - 1e-9):
                lowered.append({'symbol': name, 'base': round(before, 4), 'now': None if now is None else round(now, 4)})
        out['changed_others'] = changed
        out['lowered_others'] = lowered
        out['structure_worse'] = structure_worse(masked, self.base_masked)
        return out


def divergence_lines(scorer: Scorer, obj: Path) -> tuple[list[int], int, int]:
    """Source lines of each differing run (the first divergence first) and the function's line range."""
    from mcm2tool.coff import CoffObject
    from tools.x87_slips import line_table, source_line
    o = CoffObject(obj)
    sym = Scorer.functions(o)[scorer.target.symbol]
    raw, _, _ = o.symbol_extent(sym)
    own = [(a, ln) for a, ln in line_table(obj).get(sym.section_number, [])
           if sym.value <= a < sym.value + len(raw)]
    lo = min((ln for _, ln in own), default=0)
    hi = max((ln for _, ln in own), default=0)
    built = scorer.R.symbol_body(o, sym)['insns']
    sm = difflib.SequenceMatcher(None, scorer.la.normalised(built, True), scorer.la.normalised(scorer.retail, True),
                                 autojunk=False)
    lines: list[int] = []
    for tag, i1, _i2, _j1, _j2 in sm.get_opcodes():
        if tag == 'equal' or not built:
            continue
        ln = source_line(own, built[min(i1, len(built) - 1)].address)
        if ln is not None and ln not in lines:
            lines.append(ln)
    return lines, lo, hi


def load_types(obj: Path, qualified: str) -> tuple[dict, dict, dict]:
    """(CodeView local types of the function, class layouts, method return types) of the base object."""
    from mcm2tool import codeview as CV
    from mcm2tool.coff import CoffObject
    try:
        types, procs = CV.debug_sections(CoffObject(obj))
    except Exception:       # noqa: BLE001 - without CodeView the text declarations still type most edits
        return {}, {}, {}
    local_types = {}
    for p in procs:
        if p.name == qualified:
            for l in p.locals:
                t = normalise_type(CV.type_name(l.type_index, types))
                if t:
                    local_types[l.name] = t
    layouts = CV.class_layouts(types)
    returns = {}
    for name, lay in layouts.items():
        for m in lay.methods:
            ft = types.get(m.type_index)
            if ft is not None and getattr(ft, 'return_type', 0):
                returns[(name, m.name)] = normalise_type(CV.type_name(ft.return_type, types))
    return local_types, layouts, returns


# --------------------------------------------------------------------------
# The search
# --------------------------------------------------------------------------

def structure_worse(masked: list[int], base: list[int]) -> bool:
    """Whether a variant differs from retail in more instructions than the base once frame slots are
    masked (masked[1]), or once frame slots and registers are masked (masked[3]); masked as
    tools/rank_near_misses.py's compare() counts [as is, frame, registers, both]. Such a variant has moved
    away from retail's instructions, so a higher census from it is slot numbers or registers lining up by
    chance, not retail's form: wrecker.cpp's 0x005329e0 rose from 0.650 to 0.689 on a commute that took
    the frame-masked count from 0 to 2."""
    return masked[1] > base[1] or masked[3] > base[3]


def sound(r: dict) -> bool:
    """A variant whose masked structure is no worse than the base's and that no check of
    tools/variant_checks.py contradicts."""
    return not r.get('structure_worse', False) and not r.get('contradicted')


def key_of(r: dict) -> tuple:
    """Exact first, then a sound variant, then the census."""
    return (bool(r.get('exact')), sound(r), r.get('census', -1.0), r.get('matching', -1), r.get('aligned', -1))


class Search:
    def __init__(self, target: Target, template_text: str, sites: list[Site], scorer: Scorer, out: Path,
                 newline: str, budget: int, seed: int, log=print, checker=None):
        import tools.sweep_variants as S
        self.S = S
        self.target, self.sites, self.scorer, self.out = target, sites, scorer, out
        self.newline, self.budget, self.log = newline, budget, log
        self.checker = checker              # tools/variant_checks.py's Checker, or None
        self.nodes = S.parse_template(template_text)
        self.dims = S.dimensions(self.nodes)
        self.rng = random.Random(seed)
        self.results: list[dict] = []
        self.seen: dict[str, dict] = {}
        self.by_name = {s.name: s for s in sites}

    def label(self, asg: dict) -> list[str]:
        out = []
        for name, v in sorted(asg.items()):
            s = self.by_name[name]
            out.append(f'{name} {s.kind}: {s.note}' + (f' [{s.labels[v]}]' if s.count > 2 else ''))
        return out

    def run_batch(self, batch: list[dict], stage: str) -> list[dict]:
        todo, rows = [], []
        for asg in batch:
            asg = {k: v for k, v in asg.items() if v}
            text = self.S.render(self.nodes, asg)
            digest = hashlib.sha1(text.encode('latin-1')).hexdigest()
            if digest in self.seen:
                rows.append(self.seen[digest])
                continue
            if len(self.results) + len(todo) >= self.budget:
                break
            row = {'index': len(self.seen) + 1, 'stage': stage, 'assignment': asg, 'edits': self.label(asg)}
            self.seen[digest] = row
            todo.append((row, text))
            rows.append(row)

        def job(item):
            row, text = item
            vdir = self.out / f'v{row["index"]:05d}'
            try:
                obj, err = self.scorer.compile(text, vdir, self.newline)
                if obj is None:
                    row['compile_error'] = err
                else:
                    row.update(self.scorer.score(obj))
                    if self.checker is not None and not row['exact']:
                        try:
                            row['checks'] = self.checker.check(obj, row['assignment'])
                            row['contradicted'] = row['checks']['contradicted']
                        except Exception as exc:    # noqa: BLE001 - an unchecked variant is reported as such
                            row['check_error'] = f'{type(exc).__name__}: {exc}'
            except Exception as exc:        # noqa: BLE001 - a broken variant is data, not a crash
                row['score_error'] = f'{type(exc).__name__}: {exc}'
            finally:
                for f in vdir.glob('*'):
                    f.unlink(missing_ok=True)
                try:
                    vdir.rmdir()
                except OSError:
                    pass
            return row
        with ThreadPoolExecutor(max_workers=max(1, self.scorer.jobs)) as pool:
            self.results.extend(pool.map(job, todo))
        return rows

    def spent(self) -> bool:
        return len(self.results) >= self.budget

    def run(self, base: dict) -> list[dict]:
        bkey = key_of(base)
        singles = [{s.name: k} for s in self.sites if s.name in self.dims for k in range(1, s.count)]
        rows = [r for r in self.run_batch(singles[:max(1, int(self.budget * 0.65))], 'single') if 'census' in r]
        improvers = sorted((r for r in rows if key_of(r) > bkey), key=key_of, reverse=True)
        sig = ('census', 'matching', 'aligned', 'candidate_size')
        effective = [r for r in rows if tuple(r[k] for k in sig) != tuple(base[k] for k in sig)]
        contradicted = sum(1 for r in rows if r.get('contradicted'))
        self.log(f'  singles: {len(rows)} scored, {len(improvers)} raise the score, {len(effective)} change the body'
                 + (f', {contradicted} contradicted at retail\'s bytes' if contradicted else ''))
        if len(improvers) > 1 and not self.spent():
            current, best = dict(improvers[0]['assignment']), improvers[0]
            for r in improvers[1:]:
                if self.spent():
                    break
                if set(r['assignment']) & set(current):
                    continue
                trial = {**current, **r['assignment']}
                got = self.run_batch([trial], 'greedy')
                if got and 'census' in got[0] and key_of(got[0]) > key_of(best):
                    current, best = trial, got[0]
            top = [r['assignment'] for r in improvers[:6]]
            self.run_batch([{**a, **b} for i, a in enumerate(top) for b in top[i + 1:] if not set(a) & set(b)],
                           'pair')
        # combinations of the edits that moved the body without costing much (two coupled edits can
        # close a row that neither closes alone); the least costly first when few qualify
        near = [r for r in effective if r['census'] >= base['census'] - 0.03]
        if len(near) < 2:
            near = sorted(effective, key=key_of, reverse=True)[:4]
        pool = [r['assignment'] for r in near]
        tries = 0
        while len(pool) > 1 and not self.spent() and tries < self.budget * 4:
            tries += 1
            asg: dict = {}
            for a in pool:
                if not set(a) & set(asg) and self.rng.random() < 0.35:
                    asg.update(a)
            if len(asg) >= 2:
                self.run_batch([asg], 'random')
        return self.results


def unified(original: str, changed: str, name: str) -> str:
    return ''.join(difflib.unified_diff(original.splitlines(keepends=True), changed.splitlines(keepends=True),
                                        f'a/{name}', f'b/{name}', n=2))


def print_row(tag: str, r: dict, base: dict, evidence: bool = False) -> None:
    """A scored variant: its measurements against the base's, its edits and its checks' verdicts."""
    from tools import variant_checks as V
    print(f'  {tag} v{r["index"]:<4} strict {r["matching"]}/{r["compared"]}{" EXACT" if r["exact"] else ""}'
          f' census {r["census"]:.4f} (base {base["census"]:.4f}) aligned {r["aligned"]}/{r["retail_insns"]}'
          f' {r["kind"]}, masked diffs {r["masked_diffs"]} (base {base["masked_diffs"]})'
          f'{" STRUCTURE WORSE" if r["structure_worse"] else ""}'
          f'{" CONTRADICTED (" + ", ".join(r["contradicted"]) + ")" if r.get("contradicted") else ""}'
          f'; other functions changed {len(r.get("changed_others", []))}, lowered {len(r.get("lowered_others", []))}')
    for e in r['edits']:
        print(f'       {e[:120]}')
    if r.get('check_error'):
        print(f'       checks failed: {r["check_error"]}')
    elif evidence:
        for line in V.details(r.get('checks')):
            print(f'       {line}')
    elif V.summary(r.get('checks')):
        print(f'       checks: {V.summary(r.get("checks"))}')


@dataclass
class Prepared:
    """A function's base compiled and scored, its parsed body and its sites."""
    target: Target
    text: str
    newline: str
    scorer: Scorer
    base: dict
    base_obj: Path
    focus: list
    lines: tuple
    fn: Function
    env: TypeEnv
    sites: list


def prepare(spec: str, out: Path, vc6_root: str, exe: str, jobs: int = 2, kinds=KINDS) -> Prepared:
    """Compile and score the base of the function `spec` names (a VA or a symbol) into `out`/base and
    find its sites of `kinds`, named as a search of the same kinds names them."""
    from tools.function_registry import function_name
    target = resolve_target(spec)
    qualified = function_name(target.symbol)
    text, newline = read_unit(target.unit)
    out.mkdir(parents=True, exist_ok=True)
    scorer = Scorer(target, vc6_root, exe, jobs)
    base_obj, err = scorer.compile(text, out / 'base', newline)
    if base_obj is None:
        raise SystemExit(f'the base does not compile: {err}')
    base = scorer.score(base_obj, base=True)
    focus, lo, hi = divergence_lines(scorer, base_obj)
    local_types, layouts, returns = load_types(base_obj, qualified)
    fn = parse_function(text, qualified, known_types(text, layouts), line=lo or None)
    env = TypeEnv(fn, local_types, layouts, returns)
    sites = SiteFinder(fn, env, unit_accessors(target.unit, text)).find(kinds)
    return Prepared(target, text, newline, scorer, base, base_obj, focus, (lo, hi), fn, env, sites)


def evaluate(p: Prepared, asg: dict[str, int], out: Path) -> tuple[dict, str]:
    """Compile, score and check one assignment of `p`'s sites ({name: alternative}) into `out`/try:
    (the result row, the variant's text)."""
    import tools.sweep_variants as S
    from tools import variant_checks as V
    by_name = {s.name: s for s in p.sites}
    for name, k in asg.items():
        if name not in by_name:
            raise SystemExit(f'{name}: no such site; a --dry-run with the same --kinds lists them')
        if not 0 < k < by_name[name].count:
            raise SystemExit(f'{name}: alternatives 1..{by_name[name].count - 1}')
    chosen = [by_name[n] for n in asg]
    rendered, kept = build_template(p.text, chosen)
    if len(kept) != len(chosen):
        raise SystemExit(f'the sites clash or cannot be expressed together: {sorted(set(asg) - {s.name for s in kept})}')
    checker = V.Checker(p.scorer, p.fn, p.env, p.text, kept, p.base_obj)
    search = Search(p.target, rendered, kept, p.scorer, out / 'try', p.newline, 1, 1, checker=checker)
    row = search.run_batch([asg], 'try')[0]
    return row, S.render(search.nodes, asg)


def try_assignment(spec: str, p: Prepared, out: Path) -> int:
    """Score and check one assignment of the sites (`NAME` or `NAME=K`, comma-separated)."""
    asg: dict[str, int] = {}
    for item in spec.split(','):
        name, _, k = item.strip().partition('=')
        asg[name] = int(k) if k else 1
    row, rtext = evaluate(p, asg, out)
    write_text(out / 'try.cpp', rtext, p.newline)
    (out / 'try.diff').write_text(unified(p.text, rtext, p.target.unit.name), encoding='utf-8')
    if 'census' not in row:
        raise SystemExit(f'the variant failed: {row.get("compile_error") or row.get("score_error")}')
    print_row('try', row, p.base, evidence=True)
    print(f'  {"sound" if sound(row) else "not sound"}; diff: {out / "try.diff"}')
    (out / 'try.json').write_text(json.dumps(row, indent=1, default=str) + '\n', encoding='utf-8')
    return 0


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('function', help='retail VA (0x...) or decorated symbol')
    ap.add_argument('--budget', type=int, default=60, help='variants to compile besides the base (default 60)')
    ap.add_argument('-j', '--jobs', type=int, default=2)
    ap.add_argument('--max-sites', type=int, default=40, help='choice points in the template (default 40)')
    ap.add_argument('--kinds', help=f'comma-separated subset of {",".join(KINDS)}')
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--out', type=Path)
    ap.add_argument('--exe', default=os.environ.get('MCM2_EXE', str(ROOT / 'work/game/mcm2.exe')))
    ap.add_argument('--vc6-root', default=os.environ.get('VC6_ROOT'))
    ap.add_argument('--dry-run', action='store_true', help='compile the base, rank the sites, write the template')
    ap.add_argument('--sites-only', action='store_true',
                    help='list the sites without VC6 (without its types the introduce sites, and the names after '
                         'them, can differ from those of a VC6 run)')
    ap.add_argument('--try', dest='trial', metavar='SITES',
                    help='score and check one assignment: comma-separated NAME or NAME=K (alternative K), the site '
                         'names a --dry-run with the same --kinds lists')
    ap.add_argument('--no-checks', action='store_true', help='skip tools/variant_checks.py\'s order and shape checks')
    a = ap.parse_args(argv)

    target = resolve_target(a.function)
    from tools.function_registry import function_name
    qualified = function_name(target.symbol)
    text, newline = read_unit(target.unit)
    unit_rel = target.unit.relative_to(ROOT).as_posix()
    kinds = tuple(k for k in (a.kinds.split(',') if a.kinds else KINDS) if k in KINDS)
    print(f'{qualified} 0x{target.va:08x} ({target.size} bytes) in {unit_rel}'
          + (f'; registry {target.row["diagnosis"]} {target.row["measured"]["score"]}: {target.row["reason"][:90]}'
             if target.row else ''))
    if a.sites_only:
        fn = parse_function(text, qualified, known_types(text))
        sites = SiteFinder(fn, None, unit_accessors(target.unit, text)).find(kinds)
        for s in sites:
            print(f'  {s.name:8} line {s.first_line:5}  {s.note[:120]}')
        print(f'{len(sites)} sites')
        return 0
    if not a.vc6_root:
        raise SystemExit('set VC6_ROOT or pass --vc6-root')
    out = (a.out or ROOT / 'work/mutation-search' / f'{target.va:08x}').resolve()
    t0 = time.time()
    p = prepare(a.function, out, a.vc6_root, a.exe, a.jobs, kinds)
    scorer, base, base_obj, focus, (lo, hi), fn, env, sites = \
        p.scorer, p.base, p.base_obj, p.focus, p.lines, p.fn, p.env, p.sites
    print(f'base: strict {base["matching"]}/{base["compared"]}{" exact" if base["exact"] else ""}, census '
          f'{base["census"]:.4f}, aligned {base["aligned"]}/{base["retail_insns"]}, {base["kind"]}, masked diffs '
          f'{base["masked_diffs"]}; first '
          f'divergence at line {focus[0] if focus else "?"}: {base["first_divergence"]}')
    if a.trial:
        return try_assignment(a.trial, p, out)
    prio = steering(target.row)
    ranked = rank_sites(sites, prio, focus[0] if focus else None)
    rendered, chosen = build_template(text, select_sites(ranked, a.max_sites))
    import tools.sweep_variants as S
    if S.render(S.parse_template(rendered), {}) != text:
        raise SystemExit('internal error: the template base does not reproduce the unit')
    tdir = out / 'template'
    tdir.mkdir(exist_ok=True)
    write_text(tdir / target.unit.name, rendered, newline)
    print(f'{len(sites)} sites; {len(chosen)} in the template:')
    for s in chosen:
        print(f'  {s.name:8} p{s.priority} d{s.distance:<4} line {s.first_line:5}  {s.note[:110]}')
    sweep_cmd = (f'python tools/sweep_variants.py {(tdir / target.unit.name).relative_to(ROOT).as_posix()} '
                 f'--target 0x{target.va:08x}:{target.size}={target.symbol} '
                 f'--bindings {unit_rel[:-4]}.bindings.json --include src/krusty2 --jobs 2 --limit 200')
    report = {'function': qualified, 'va': f'0x{target.va:08x}', 'size': target.size, 'symbol': target.symbol,
              'unit': unit_rel, 'registry': None if not target.row else {
                  'diagnosis': target.row['diagnosis'], 'score': target.row['measured']['score'],
                  'reason': target.row['reason'], 'shape': target.row['measured']['shape']},
              'base': base, 'divergence_lines': focus[:12], 'function_lines': [lo, hi], 'steering': prio,
              'sites_found': len(sites), 'sites': [
                  {'name': s.name, 'kind': s.kind, 'line': s.first_line, 'priority': s.priority,
                   'distance': s.distance, 'note': s.note, 'alternatives': s.labels} for s in chosen],
              'sweep_command': sweep_cmd}
    if a.dry_run:
        (out / 'report.json').write_text(json.dumps(report, indent=1) + '\n', encoding='utf-8')
        print(f'template: {tdir / target.unit.name}\n  {sweep_cmd}')
        return 0
    checker = None
    if not a.no_checks:
        from tools import variant_checks as V
        try:
            checker = V.Checker(scorer, fn, env, text, chosen, base_obj)
        except Exception as exc:        # noqa: BLE001 - the search still runs, unchecked, and says so
            print(f'checks off: {type(exc).__name__}: {exc}')
    search = Search(target, rendered, chosen, scorer, out, newline, a.budget, a.seed, checker=checker)
    results = search.run(base)
    with (out / 'results.jsonl').open('w', encoding='utf-8') as f:
        for r in results:
            f.write(json.dumps(r) + '\n')
    scored = sorted((r for r in results if 'census' in r), key=key_of, reverse=True)
    failed = [r for r in results if 'census' not in r]
    print(f'{len(results)} variants in {time.time() - t0:.0f}s ({len(failed)} failed to compile or score)')
    best = []
    for rank, r in enumerate(scored[:5], 1):
        rtext = S.render(search.nodes, r['assignment'])
        write_text(out / f'best_{rank}.cpp', rtext, newline)
        (out / f'best_{rank}.diff').write_text(unified(text, rtext, target.unit.name), encoding='utf-8')
        best.append({'rank': rank, 'index': r['index'], 'better': key_of(r) > key_of(base), 'edits': r['edits'],
                     **{k: r[k] for k in ('exact', 'matching', 'compared', 'census', 'aligned', 'kind',
                                          'masked_diffs', 'structure_worse')},
                     'sound': sound(r), 'contradicted': r.get('contradicted', []), 'checks': r.get('checks'),
                     'changed_others': r.get('changed_others', []), 'lowered_others': r.get('lowered_others', [])})
        print_row(f'#{rank}', r, base)
    sound_rows = [r for r in scored if sound(r) and not r['exact']]
    if sound_rows and sound_rows[0] not in scored[:5]:
        print_row('best sound', sound_rows[0], base)
    if failed:
        print(f'  first failure v{failed[0]["index"]}: {failed[0].get("compile_error") or failed[0].get("score_error")}')
    report.update(variants=len(results), failed=len(failed), best=best, checked=checker is not None,
                  contradicted=sum(1 for r in results if r.get('contradicted')),
                  improved=bool(best and best[0]['better']), seconds=round(time.time() - t0))
    (out / 'report.json').write_text(json.dumps(report, indent=1) + '\n', encoding='utf-8')
    print(f'report: {out / "report.json"}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
