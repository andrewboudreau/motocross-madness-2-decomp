"""C++ declarations of one source file without a compiler: classes, members, methods and their lines.

tools/layout_report.py uses this to tie a comment to the declaration it is
about. The scan is lexical and tuned to the reconstructed sources (VC6-era
C++): comments and literal contents are blanked and preprocessor lines skipped
(both branches of an #if are read), then the tokens are walked with a scope
stack. Function bodies, initialisers and enum bodies are skipped whole.

What it records:

- every class, struct and union definition (`ClassDef`): its name as written,
  the qualified name CodeView gives it (enclosing classes joined with `::`; an
  unnamed `typedef struct {...} Name;` takes the typedef name), the lines of
  its head, `{` and `}`, whether it is a template, and the declarators that
  follow its `}` (`struct {...} inner;`);
- every declaration statement in a class body (`Decl`): data members with
  their declarator names (`int a, *b, c[3];`, bit-fields, function pointers),
  static members, methods with `virtual`, `= 0` and the parameter count,
  typedefs and friends. Members of an anonymous union or struct belong to it;
  `ClassDef.named_owner` walks up to the class CodeView flattens them into;
- every function definition at namespace scope (`Decl` kind `method-def` when
  the name is qualified, `X::Y(...) {`, else `function`);
- the `//` comment of each line (`Comment`), with whether code precedes it.

A declaration spans `first_line` (its first token) to `last_line` (its `;` or
`{`). Lines inside a `/* */` comment carry no `Comment`.
"""
from __future__ import annotations

import re
from dataclasses import dataclass, field

CLASS_KEYS = frozenset({'class', 'struct', 'union'})
ACCESS_KEYS = frozenset({'public', 'private', 'protected'})
CALLING = frozenset({'__stdcall', '__cdecl', '__fastcall', 'WINAPI', 'CALLBACK', 'APIENTRY',
                     'STDMETHODCALLTYPE', 'PASCAL', 'FAR', 'NEAR'})
NOT_NAMES = frozenset({
    'const', 'volatile', 'unsigned', 'signed', 'short', 'long', 'int', 'char', 'float', 'double',
    'void', 'bool', 'static', 'virtual', 'inline', 'mutable', 'register', 'extern', 'struct',
    'class', 'union', 'enum', 'typedef', 'friend', 'explicit', 'operator', '__declspec', '__int64',
    'wchar_t', '__inline', '__forceinline',
}) | CALLING
IDENT = re.compile(r'[A-Za-z_]\w*$')


@dataclass
class ClassDef:
    name: str                       # as written; '' when anonymous
    kind: str                       # class, struct, union
    head_line: int                  # first line of the head (a template<> line included)
    open_line: int                  # line of '{'
    close_line: int = 0
    parent: 'ClassDef | None' = None
    template: bool = False
    typedef: bool = False
    bases: str = ''
    declarators: list[str] = field(default_factory=list)   # objects declared after its '}'

    @property
    def anonymous(self) -> bool:
        return not self.name

    @property
    def qualified(self) -> str:
        """The CodeView name: enclosing classes joined with '::'."""
        parts = []
        node: ClassDef | None = self
        while node is not None:
            parts.append(node.name or '<unnamed-tag>')
            node = node.parent
        return '::'.join(reversed(parts))

    @property
    def named_owner(self) -> 'ClassDef | None':
        """This class or, for an anonymous union/struct without a declarator, the
        nearest enclosing class: CodeView lists such members in that class."""
        node: ClassDef | None = self
        while node is not None and node.anonymous and not node.declarators:
            node = node.parent
        return node


@dataclass
class Decl:
    kind: str                       # data, static, method, method-def, function, typedef, friend, class
    owner: ClassDef | None          # the class whose body holds it
    names: list[str]
    first_line: int
    last_line: int
    virtual: bool = False
    pure: bool = False
    params: int | None = None       # parameter count of a method
    qualifier: str = ''             # out-of-class definition: 'UIButton' of UIButton::ContainsPoint
    definition: bool = False
    class_def: ClassDef | None = None   # kind 'class': the class it defines; data after '}': its type


@dataclass
class Comment:
    line: int
    column: int                     # of the '//'
    text: str                       # after the '//'
    trailing: bool                  # code precedes it on the line


@dataclass
class SourceDecls:
    classes: list[ClassDef] = field(default_factory=list)
    decls: list[Decl] = field(default_factory=list)
    comments: dict[int, Comment] = field(default_factory=dict)
    lines: list[str] = field(default_factory=list)      # the physical lines, without line ends

    def starting_on(self, line: int) -> list[Decl]:
        return [d for d in self.decls if d.first_line == line]

    def ending_on(self, line: int) -> list[Decl]:
        return [d for d in self.decls if d.last_line == line]

    def covering(self, line: int) -> list[Decl]:
        return [d for d in self.decls if d.first_line <= line <= d.last_line]


LEXEME = re.compile(r'''
    //(?:[^\\\n]|\\[\s\S])*         # line comment; a backslash-newline continues it
  | /\*[\s\S]*?(?:\*/|\Z)           # block comment
  | "(?:[^"\\\n]|\\[\s\S])*"?       # string literal
  | '(?:[^'\\\n]|\\[\s\S])*'?       # character literal
''', re.X)
TOKEN = re.compile(r'''
    (?P<id>[A-Za-z_$][A-Za-z0-9_$]*)
  | (?P<num>\.?\d(?:[eEpP][+-]|[A-Za-z0-9_.])*)
  | (?P<str>"[^"\n]*"?|'[^'\n]*'?)
  | (?P<punct>::|->\*?|\.\.\.|<<=?|>>=?|[-+*/%&|^!=<>]=|&&|\|\||\+\+|--|[{}()\[\];:,<>=*&~+\-/!%^|?.#@\\])
''', re.X)
NOT_NEWLINE = re.compile(r'[^\n]')


def blank(text: str) -> tuple[list[str], dict[int, Comment]]:
    """Code lines with comments, literal contents and preprocessor lines blanked; each line's // comment."""
    text = text.replace('\r\n', '\n').replace('\r', '\n')
    starts = [0] + [m.end() for m in re.finditer('\n', text)]
    comments: dict[int, Comment] = {}
    parts: list[str] = []
    pos = 0
    line = 1
    for m in LEXEME.finditer(text):
        gap = text[pos:m.start()]
        parts.append(gap)
        line += gap.count('\n')
        token = m.group()
        if token.startswith('//'):
            before = text[starts[line - 1]:m.start()]
            comments[line] = Comment(line, m.start() - starts[line - 1],
                                     token[2:].split('\n')[0].rstrip('\\'), bool(before.strip()))
            parts.append(NOT_NEWLINE.sub(' ', token))
        elif token.startswith('/*'):
            parts.append(NOT_NEWLINE.sub(' ', token))
        else:
            quote = token[0]
            closed = len(token) > 1 and token[-1] == quote
            inner = token[1:-1] if closed else token[1:]
            parts.append(quote + NOT_NEWLINE.sub(' ', inner) + (quote if closed else ''))
        line += token.count('\n')
        pos = m.end()
    parts.append(text[pos:])
    code = ''.join(parts).split('\n')
    continued = False
    for i, row in enumerate(code):
        if continued or row.lstrip().startswith('#'):
            continued = row.rstrip().endswith('\\')
            code[i] = ''
    return code, comments


@dataclass
class _Tok:
    text: str
    line: int


def _tokens(code_lines: list[str]) -> list[_Tok]:
    return [_Tok(m.group(), number) for number, row in enumerate(code_lines, 1) for m in TOKEN.finditer(row)]


def _is_template_open(prev: str | None) -> bool:
    return prev is not None and bool(IDENT.match(prev)) and prev not in ('operator', 'return')


def _depth_split(toks: list[_Tok], sep: str) -> list[list[_Tok]]:
    """Split at `sep` outside (), [], {} and template angle brackets."""
    parts: list[list[_Tok]] = [[]]
    depth = angle = 0
    prev = None
    for t in toks:
        x = t.text
        if x in ('(', '[', '{'):
            depth += 1
        elif x in (')', ']', '}'):
            depth -= 1
        elif x == '<' and _is_template_open(prev):
            angle += 1
        elif x == '>' and angle:
            angle -= 1
        if x == sep and depth == 0 and angle == 0:
            parts.append([])
        else:
            parts[-1].append(t)
        prev = x
    return parts


def _first_paren(toks: list[_Tok]) -> int:
    """Index of the first '(' outside template angle brackets, -1 when none."""
    angle = 0
    prev = None
    for i, t in enumerate(toks):
        if t.text == '<' and _is_template_open(prev):
            angle += 1
        elif t.text == '>' and angle:
            angle -= 1
        elif t.text == '(' and angle == 0:
            return i
        prev = t.text
    return -1


def _matching(toks: list[_Tok], open_index: int) -> int:
    depth = 0
    for i in range(open_index, len(toks)):
        if toks[i].text in ('(', '['):
            depth += 1
        elif toks[i].text in (')', ']'):
            depth -= 1
            if depth == 0:
                return i
    return len(toks) - 1


def _param_count(toks: list[_Tok], open_index: int) -> int:
    inner = toks[open_index + 1:_matching(toks, open_index)]
    if not inner or [t.text for t in inner] == ['void']:
        return 0
    return len([p for p in _depth_split(inner, ',') if p])


def _strip_template(toks: list[_Tok]) -> tuple[list[_Tok], bool]:
    if not toks or toks[0].text != 'template':
        return toks, False
    depth = 0
    for i, t in enumerate(toks[1:], 1):
        if t.text == '<':
            depth += 1
        elif t.text == '>':
            depth -= 1
            if depth == 0:
                return toks[i + 1:], True
    return [], True


def _pointer_declarator(texts: list[str], paren: int) -> str | None:
    """The name of `T (*name)(...)`, `T (C::*name)(...)` or `T (*name)[4]`, else None."""
    inner = [x for x in texts[paren + 1:] if x not in CALLING]
    if not inner:
        return None
    if inner[0] in ('*', '&'):
        rest = inner[1:]
    elif len(inner) >= 3 and IDENT.match(inner[0]) and inner[1] == '::' and inner[2] == '*':
        rest = inner[3:]
    else:
        return None
    while rest and rest[0] in ('*', 'const'):
        rest = rest[1:]
    return rest[0] if rest and IDENT.match(rest[0]) and rest[0] not in NOT_NAMES else None


def _declarator_name(part: list[_Tok]) -> str | None:
    """The name a declarator declares: `*b`, `c[3]`, `mode : 3`, `(*callback)(int)`, `x = 1`."""
    texts = [t.text for t in part]
    paren = _first_paren(part)
    if paren >= 0:
        name = _pointer_declarator(texts, paren)
        if name:
            return name
    angle = 0
    best = None
    prev = None
    for x in texts:
        if x == '<' and _is_template_open(prev):
            angle += 1
        elif x == '>' and angle:
            angle -= 1
        elif angle == 0:
            if x in ('[', ':', '=', '('):
                break
            if IDENT.match(x) and x not in NOT_NAMES:
                best = x
        prev = x
    return best


def _function_name(toks: list[_Tok], paren: int) -> tuple[str, str]:
    """(qualifier, name) of the function whose parameter list opens at `paren`."""
    i = paren - 1
    if i < 0:
        return '', ''
    if toks[i].text == 'operator':
        name, i = 'operator()', i - 1          # the '(' after operator is operator()'s own pair
    elif i >= 1 and toks[i - 1].text == 'operator':
        name, i = 'operator' + toks[i].text, i - 2
    elif i >= 2 and toks[i - 2].text == 'operator':
        name, i = 'operator' + toks[i - 1].text + toks[i].text, i - 3
    elif IDENT.match(toks[i].text):
        name = toks[i].text
        if i >= 1 and toks[i - 1].text == '~':
            name, i = '~' + name, i - 2
        else:
            i -= 1
    else:
        return '', ''
    quals: list[str] = []
    while i >= 1 and toks[i].text == '::' and IDENT.match(toks[i - 1].text):
        quals.insert(0, toks[i - 1].text)
        i -= 2
    return '::'.join(quals), name


def _class_head(toks: list[_Tok]) -> tuple[str, str, str, bool, bool] | None:
    """(kind, name, bases, typedef, template) when the statement before '{' heads a class."""
    toks, template = _strip_template(toks)
    typedef = bool(toks) and toks[0].text == 'typedef'
    if typedef:
        toks = toks[1:]
    texts = [t.text for t in toks]
    key = next((i for i, x in enumerate(texts) if x in CLASS_KEYS), None)
    if key is None or any(x in ('(', '=') for x in texts[:key]):
        return None
    rest = texts[key + 1:]
    j = 0
    if rest[:1] == ['__declspec'] and ')' in rest:
        j = rest.index(')') + 1
    name_parts: list[str] = []
    while j < len(rest) and IDENT.match(rest[j]):
        name_parts.append(rest[j])
        j += 1
        if j < len(rest) and rest[j] == '::':
            j += 1
            continue
        break
    tail = rest[j:]
    if tail and tail[0] != ':':
        return None        # `struct X* f(...)`, `struct X y`, an elaborated type
    return texts[key], '::'.join(name_parts), ' '.join(tail[1:]), typedef, template


@dataclass
class _Scope:
    kind: str                       # file, namespace, extern, class, function, init, enum, other
    class_def: ClassDef | None = None
    stmt: list[_Tok] = field(default_factory=list)
    pending: ClassDef | None = None     # a class just closed: the next declarators have its type
    pending_enum: bool = False          # an enum just closed
    pending_typedef: bool = False       # ... and its head began with typedef
    init_open: bool = False             # the statement holds a skipped '= {...}' initialiser


def scan(text: str) -> SourceDecls:
    """The classes, declarations and // comments of one source text."""
    code, comments = blank(text)
    out = SourceDecls(comments=comments, lines=text.replace('\r\n', '\n').replace('\r', '\n').split('\n'))
    scopes: list[_Scope] = [_Scope('file')]

    def enclosing_class() -> ClassDef | None:
        for scope in reversed(scopes):
            if scope.kind == 'class':
                return scope.class_def
        return None

    def finish(scope: _Scope, end_line: int) -> None:
        stmt, scope.stmt = scope.stmt, []
        pending, scope.pending = scope.pending, None
        pending_enum, scope.pending_enum = scope.pending_enum, False
        pending_typedef, scope.pending_typedef = scope.pending_typedef, False
        scope.init_open = False
        if not stmt:
            return
        texts = [t.text for t in stmt]
        cls = scope.class_def if scope.kind == 'class' else None
        if pending is not None or pending_enum:
            names = [n for n in (_declarator_name(p) for p in _depth_split(stmt, ',') if p) if n]
            if pending_typedef:
                if pending is not None and pending.anonymous and names:
                    pending.name = names[0]
                return
            if pending is not None:
                pending.declarators.extend(names)
            if cls is not None:
                out.decls.append(Decl('data', cls, names, stmt[0].line, end_line, class_def=pending))
            return
        if cls is None:
            return
        first = texts[0]
        if first in ('typedef', 'friend'):
            out.decls.append(Decl(first, cls, [], stmt[0].line, end_line))
            return
        if first in ('using', 'template'):
            return
        static = 'static' in texts
        paren = _first_paren(stmt)
        if paren >= 0 and not (paren >= 1 and texts[paren - 1] == 'operator'):
            pointer = _pointer_declarator(texts, paren)
            if pointer:
                out.decls.append(Decl('static' if static else 'data', cls, [pointer], stmt[0].line, end_line))
                return
        if paren >= 0:
            qualifier, method = _function_name(stmt, paren)
            close = _matching(stmt, paren)
            out.decls.append(Decl('method', cls, [method] if method else [], stmt[0].line, end_line,
                                  virtual='virtual' in texts[:paren],
                                  pure=texts[close + 1:close + 3] == ['=', '0'],
                                  params=_param_count(stmt, paren), qualifier=qualifier))
            return
        names = [n for n in (_declarator_name(p) for p in _depth_split(stmt, ',') if p) if n]
        out.decls.append(Decl('static' if static else 'data', cls, names, stmt[0].line, end_line))

    def open_block(top: _Scope, tok: _Tok) -> None:
        stmt = top.stmt
        texts = [t.text for t in stmt]
        paren = _first_paren(stmt)
        eq = texts.index('=') if '=' in texts else -1
        if top.init_open or (eq >= 0 and (paren < 0 or eq < paren)):
            scopes.append(_Scope('init'))
            return
        head = _class_head(stmt) if any(x in CLASS_KEYS for x in texts) else None
        if head is not None:
            kind, name, bases, typedef, template = head
            first_line = stmt[0].line if stmt else tok.line
            parent = enclosing_class()
            cls = ClassDef(name, kind, first_line, tok.line, parent=None if '::' in name else parent,
                           template=template, typedef=typedef, bases=bases)
            out.classes.append(cls)
            out.decls.append(Decl('class', parent, [name], first_line, tok.line, class_def=cls))
            top.stmt = []
            top.pending_typedef = typedef
            scopes.append(_Scope('class', cls))
            return
        top.stmt = []
        if texts[:1] == ['enum'] or texts[:2] == ['typedef', 'enum']:
            top.pending_typedef = texts[0] == 'typedef'
            scopes.append(_Scope('enum'))
        elif texts[:1] == ['namespace']:
            scopes.append(_Scope('namespace'))
        elif texts[:1] == ['extern'] and len(texts) <= 2:
            scopes.append(_Scope('extern'))
        elif paren >= 0:
            qualifier, name = _function_name(stmt, paren)
            stripped, _ = _strip_template(stmt)
            first_line = stripped[0].line if stripped else stmt[0].line
            if top.kind == 'class':
                out.decls.append(Decl('method', top.class_def, [name] if name else [], first_line, tok.line,
                                      virtual='virtual' in texts[:paren], params=_param_count(stmt, paren),
                                      qualifier=qualifier, definition=True))
            elif name:
                out.decls.append(Decl('method-def' if qualifier else 'function', None, [name], first_line,
                                      tok.line, params=_param_count(stmt, paren), qualifier=qualifier,
                                      definition=True))
            scopes.append(_Scope('function'))
        else:
            scopes.append(_Scope('other'))

    for tok in _tokens(code):
        x = tok.text
        top = scopes[-1]
        if top.kind in ('function', 'init', 'enum', 'other'):
            if x == '{':
                scopes.append(_Scope('other'))
            elif x == '}':
                closed = scopes.pop()
                parent = scopes[-1]
                if closed.kind == 'enum':
                    parent.pending_enum = True
                elif closed.kind == 'init':
                    parent.init_open = True
                elif closed.kind == 'function':
                    parent.stmt = []
            continue
        if x == '{':
            open_block(top, tok)
        elif x == '}':
            if len(scopes) == 1:
                continue        # unbalanced: ignore
            closed = scopes.pop()
            if closed.stmt:
                finish(closed, tok.line)
            if closed.kind == 'class':
                closed.class_def.close_line = tok.line
                scopes[-1].pending = closed.class_def
            else:
                scopes[-1].stmt = []
        elif x == ';':
            finish(top, tok.line)
        elif x == ':' and top.kind == 'class' and len(top.stmt) == 1 and top.stmt[0].text in ACCESS_KEYS:
            top.stmt = []
        else:
            top.stmt.append(tok)
    return out
