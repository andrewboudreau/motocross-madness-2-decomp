"""Scene::ReadAnimations 0x004edfe0, the scene file's animations and random sets (tools/emu_diff.py
case, call-record/replay mode).

The linked body is src/reconstructed/SceneManager.cpp. The scene's ParameterBlock (+0xdc) is a
model of the section-table path of SelectSection 0x004b78f0 / GetString 0x004b7ec0 / GetInt
0x004b7f10 / GetFloat 0x004b7f40 over the case's sections: keys match case-insensitively, the
first line wins, one pair of quotes is stripped, a bounded copy is strncpy's (padded) plus the
terminator at min(size, length), a missing key copies the default, GetInt reads T/F/ON/OFF/Y/N
and else strtol base 0, GetFloat atof; a failed SelectSection keeps the lines it had. Each call
is noted with its key and output (stack pointers as 'stack'). sprintf 0x00534aaf (%s %d, copying
the counted characters one at a time as _output does, so an overlapping source reads what it has
written), new 0x004a3010 (size and line noted, the block filled with pointers to one universal
object), LogParameter 0x004de580 (the folded overloads; a stack value is noted as its string),
LogMessage 0x00464e80, strtok, atoi, atof, _stricmp and _strnicmp are modelled;
strcspn/strncpy/strrchr/strstr run natively. ReadVector 0x004eb160 and ReadSoundSettings
0x004ef9c0 run as part of the body. Every other call is replayed and logged:
- the FileStream, CollisionCharacter, CarProcedural and SoultreeSoundEmitter constructors answer
  `this` and lay out what the body reads: a character's vbptr (+4) leads to its GameObject base
  (Disable at slot 4) and its model node is at +0x1a0; a car's vtable has Disable (slot 4) and
  Create (slot 27, 16 arguments) and its model node is at +0x34;
- OpenArchiveFile 0x004e9cd0 writes the opened name (_splitpath's name and extension) or clears
  `out`; a VUE named "lost..." is never found and 30% of the .col files are missing;
- ResolveSltPath 0x004f0ec0 leaves the path or replaces it with a content path;
- Load 0x004319c0, Create and CreateFollowing 0x004029f0 answer the object, except for a file named
  "broken..." or a sound named "mute...", and note the strings and position they are handed;
- AppendChild 0x00469190 answers its child; OrientationAxesFromAngles 0x004b5d00 writes seeded axes.
The progress callback is a cdecl stub whose argument is noted, or null.

Inputs: 1..5 animations of key-framed, procedural and untyped entries, an occasional missing
section (later entries then read the previous section's lines), present or defaulted FPS,
LagDistance (zero, -0 or not), FrontWheelsTurn and NumberOfTires, MCF/SLT names short, with
0x13..0x20 characters before the first dot, and 0xfc..0x120 characters long (GetString keeps
0x104; an SLT name of 0x100 or more overflows sltPath, see below), VUE names with 0x3b..0x41
characters before ".vue", Position, Offset or neither, Heading (+Pitch), LookVector (+UpVector,
else up keeps its old value) or no axes, 0..3 motions with sequences whose first index clamps or
not, sound files that are empty, NONE, with or without ".wav", sound settings, an AuralScape or
none, 0..3 random sets (a set index past the last animation reads beyond the entries, as retail
does) whose NumberInSequence is copied over the set's count byte (so the count is the first
character's code), and intervals of 1..64, negative or 0x7fffffff. 45% of the cases plant one
failure: no [Animations], an unnamed scene, NumberOfAnimations missing or below one, a missing
VUE/MCF/SLT/MotionToPlay/MotionSequence key, an unopened VUE, a failed Load or Create, a zero
sequence length, or a missing set section, set key or an invalid set member.

Not driven (the game does not survive them): operator new failing (the null arms after each
`new T`), interval 0 (#DE), a NumberInSequence missing from a random set (strcpy from NULL),
a sequence length of 128..255 or set member outside the entries, vectors of fewer than three
components (atof(NULL)) and file names without a dot (strcpy to NULL). Driven but not probed, as
no instruction is theirs alone: the 0x103-character clamp of the .col copy (0x004ee547 is the
other side), no axes (0x004ee8f2 joins the three orientation paths) and an empty random set
(0x004ef381 joins it).

Known difference (LONG_SLT): for a procedural entry whose SLT name has L >= 0x100 characters,
sprintf(sltPath, "%s\\%s", "Res", file) (retail 0x004ee4b3) writes 4 + L + 1 bytes into the
0x104-byte sltPath. Retail's frame has vuePath right after sltPath (esp+0xaf4 and esp+0xbf8 after
`sub esp, 0xcfc`), so Create (slot 27, retail 0x004ee7f9) is handed the name's last L - 0x100
characters as the VUE file ("" for L = 0x100). The candidate's frame has list after sltPath
(esp+0xa70, list esp+0xb74, vuePath esp+0xbf8); list is written before it is read, and its Create
gets the opened VUE name. With LONG_SLT = False no SLT name comes near 0x100 characters (so the
.col copy's 0x103 clamp is not taken either), and no input differs.
"""
import random
import re
import struct

RETAIL_VA = 0x004edfe0
SYMBOL = '?ReadAnimations@Scene@@QAEHPAVLightManager@@PAVTextureMapManager@@PBUTextureContext@@P6AXH@ZH@Z'
SOURCE = 'src/reconstructed/SceneManager.cpp'
PROBES = {
    0x004ef46a: 'no animations data', 0x004ee047: 'NumberOfAnimations missing',
    0x004ef457: 'fewer than one animation', 0x004ee122: 'progress',
    0x004ee192: 'AnimationType missing', 0x004ee1e6: 'procedural', 0x004ee40e: 'other type',
    0x004ef1bf: 'VUE missing', 0x004ef1f2: 'VUE not opened',
    0x004ee2fa: 'FPS default', 0x004ee30b: 'FPS', 0x004ee338: 'LagDistance default',
    0x004ee349: 'LagDistance', 0x004ee39d: 'wheels turn without lag', 0x004ee3a7: 'wheels fixed by lag',
    0x004ee3b1: 'FrontWheelsTurn', 0x004ee3de: 'NumberOfTires default', 0x004ee3f6: 'NumberOfTires',
    0x004ef224: 'MCF missing', 0x004ef23a: 'SLT missing', 0x004ee4ca: 'ResolveSltPath',
    0x004ee4f5: 'name clamped', 0x004ee62e: 'no .col', 0x004ee675: 'Offset',
    0x004ef24d: 'character not created', 0x004ef25c: 'car not created',
    0x004ee85b: 'Heading', 0x004ee8a6: 'LookVector', 0x004ee8cc: 'UpVector',
    0x004ee976: 'key-framed axes', 0x004eed04: 'procedural axes',
    0x004eea3a: 'motions', 0x004ef286: 'MotionToPlay missing', 0x004eeb3d: 'MotionSequence',
    0x004ef2d3: 'MotionSequence missing', 0x004ef29f: 'sequence length zero',
    0x004eec75: 'sequence index clamped', 0x004eecb1: 'RestartEntry',
    0x004eef1f: 'no AuralScape', 0x004eedd0: 'sound named', 0x004eee46: 'car sound node',
    0x004eeeec: 'emitter not created', 0x004eef13: 'emitter appended',
    0x004ef441: 'no random sets', 0x004eefcb: 'random set', 0x004ef3a9: 'RandomSet section missing',
    0x004ef3d9: 'RandomSet missing', 0x004ef09a: 'set members', 0x004ef40f: 'invalid member',
    0x004ef19a: 'key-framed Disable', 0x004ef318: 'procedural Disable', 0x004ef444: 'success'}

SELECT, GET_STRING, GET_INT, GET_FLOAT = 0x004b78f0, 0x004b7ec0, 0x004b7f10, 0x004b7f40
SPRINTF, NEW = 0x00534aaf, 0x004a3010
LOG_PARAMETER, LOG_MESSAGE = 0x004de580, 0x00464e80
STRTOK, ATOI, ATOF, STRICMP, STRNICMP = 0x00536397, 0x00536057, 0x00536340, 0x00536070, 0x005476f0
STRCSPN, STRNCPY, STRRCHR, STRSTR = 0x00537f60, 0x00534b10, 0x00534a60, 0x005362c0
STREAM_CTOR, OPEN_ARCHIVE, RESOLVE_SLT = 0x00460d10, 0x004e9cd0, 0x004f0ec0
READ_VECTOR, READ_SOUND = 0x004eb160, 0x004ef9c0
CHARACTER_CTOR, CHARACTER_LOAD, CAR_CTOR = 0x004318d0, 0x004319c0, 0x0042f390
APPEND_CHILD, AXES_FROM_ANGLES, FIND_MOTION = 0x00469190, 0x004b5d00, 0x004a6b30
EMITTER_CTOR, CREATE_FOLLOWING = 0x00402980, 0x004029f0
TRACK_GAME, RESOURCE_MANAGER, MEM_TAGS = 0x0056e26c, 0x00572b44, 0x0056df04
# The emulated stack (tools/emu_diff.py STACK_TOP/STACK_SIZE): stack addresses are noted as 'stack'.
STACK_LO, STACK_HI = 0x2ff00000, 0x30000000
VBOFF = 0x20                    # a character's GameObject base: vbptr (+4) + VBOFF
NODE_SIZE, UNIVERSAL_SIZE = 0x200, 0x400

# Procedural SLT names of 0x100 characters or more: sprintf(sltPath, "%s\\%s", "Res", file) writes
# past sltPath (0x104) into the next frame buffer, which Create reads in retail (vuePath).
LONG_SLT = True

CRT_SPACE = b' \t\n\v\f\r'
NUMBER = re.compile(rb'^[ \t\n\v\f\r]*[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?')


def _tok(v):
    return 'stack' if STACK_LO <= v < STACK_HI else v


def _cstr(ctx, at, limit=0x1000):
    out = b''
    while len(out) < limit:
        try:
            chunk = ctx.read(at + len(out), 0x40)
        except Exception:
            chunk = ctx.read(at + len(out), 1)
        k = chunk.find(0)
        if k >= 0:
            return out + chunk[:k]
        out += chunk
    return out[:limit]


def _f32_bits(x: float) -> bytes:
    try:
        return struct.pack('<f', x)
    except OverflowError:
        return struct.pack('<f', float('inf') if x > 0 else float('-inf'))


def _atof(text: bytes) -> float:
    m = NUMBER.match(text)
    return float(m.group(0)) if m else 0.0


def _atol(text: bytes) -> int:
    i = 0
    while i < len(text) and text[i] in CRT_SPACE:
        i += 1
    negative = i < len(text) and text[i] == 0x2d
    if i < len(text) and text[i] in b'+-':
        i += 1
    value = 0
    while i < len(text) and 0x30 <= text[i] <= 0x39:
        value = (value * 10 + text[i] - 0x30) & 0xffffffff
        i += 1
    return (-value) & 0xffffffff if negative else value


def _strtol0(text: bytes) -> int:
    """strtol(text, &end, 0) as LIBCMT does it, clamped to LONG_MIN..LONG_MAX."""
    i = 0
    while i < len(text) and text[i] in CRT_SPACE:
        i += 1
    negative = i < len(text) and text[i] == 0x2d
    if i < len(text) and text[i] in b'+-':
        i += 1
    base = 10
    if text[i:i + 1] == b'0':
        base = 8
        if text[i + 1:i + 2] in (b'x', b'X'):
            base, i = 16, i + 2
    value = 0
    while i < len(text):
        c = chr(text[i]).lower()
        digit = int(c, 36) if c.isalnum() else 99
        if digit >= base:
            break
        value = value * base + digit
        i += 1
    if negative:
        return 0x80000000 if value > 0x80000000 else (-value) & 0xffffffff
    return min(value, 0x7fffffff)


def _lower_cmp(a: bytes, b: bytes, n=None) -> int:
    if n is not None:
        a, b = a[:n], b[:n]
    for x, y in zip(a + b'\0', b + b'\0'):
        x = x + 32 if 0x41 <= x <= 0x5a else x
        y = y + 32 if 0x41 <= y <= 0x5a else y
        if x != y or not x:
            return (x - y) & 0xffffffff
    return 0


# ---------------------------------------------------------------- the ParameterBlock model

def _read_string(ctx, key: bytes, out: int, size: int):
    """ReadString: the value written for `key` in the loaded lines, or None (out := "")."""
    for name, value in ctx.data['current']:
        if _lower_cmp(name, key) == 0:
            if value[:1] == b'"':
                value = value[1:]
            if value[-1:] == b'"':
                value = value[:-1]
            if size == -1:
                ctx.write(out, value + b'\0')
            else:
                ctx.write(out, value[:size].ljust(size, b'\0'))
                ctx.write(out + min(size, len(value)), b'\0')
            return value
    ctx.write(out, b'\0')
    return None


def _select(ctx, rec):
    name = _cstr(ctx, rec.args[0])
    lines = ctx.data['sections'].get(name.lower())
    if lines is not None:
        ctx.data['current'] = lines
    ctx.note('SelectSection', rec.ecx, name, lines is not None)
    return int(lines is not None)


def _get_string(ctx, rec):
    key, default, out, size = rec.args
    size = size - (1 << 32) if size & 0x80000000 else size
    name = _cstr(ctx, key)
    value = _read_string(ctx, name, out, size)
    if value is None:
        text = _cstr(ctx, default)
        ctx.write(out, text + b'\0')
    ctx.note('GetString', rec.ecx, name, _cstr(ctx, default) if default else None, _tok(out), size,
             value is not None)
    return int(value is not None)


def _read_int(value: bytes) -> int:
    for prefix, result in ((b't', 1), (b'f', 0)):
        if value[:1].lower() == prefix:
            return result
    if value.lower() == b'on':
        return 1
    if value.lower() == b'off':
        return 0
    for prefix, result in ((b'y', 1), (b'n', 0)):
        if value[:1].lower() == prefix:
            return result
    return _strtol0(value)


def _get_int(ctx, rec):
    key, default, out = rec.args
    name = _cstr(ctx, key)
    scratch = ctx.data['scratch']
    value = _read_string(ctx, name, scratch, -1)
    ctx.pack(out, 'I', default if value is None else _read_int(value))
    ctx.note('GetInt', rec.ecx, name, default, _tok(out), value is not None)
    return int(value is not None)


def _get_float(ctx, rec):
    key, default, out = rec.args
    name = _cstr(ctx, key)
    value = _read_string(ctx, name, ctx.data['scratch'], -1)
    ctx.write(out, struct.pack('<I', default) if value is None else _f32_bits(_atof(value)))
    ctx.note('GetFloat', rec.ecx, name, default, _tok(out), value is not None)
    return int(value is not None)


# ---------------------------------------------------------------- CRT and logging models

def _sprintf(ctx, rec):
    out, fmt = rec.args[0], _cstr(ctx, rec.args[1])
    arg = rec.esp + 8
    pos, produced, i = out, bytearray(), 0
    while i < len(fmt):
        if fmt[i] == 0x25 and i + 1 < len(fmt):
            spec = fmt[i + 1]
            i += 2
            if spec == 0x25:
                chunk = b'%'
            else:
                word = ctx.unpack(arg, 'I')[0]
                arg += 4
                if spec == ord('s'):
                    n = len(_cstr(ctx, word))
                    if word + n <= pos or pos + n <= word:
                        chunk = ctx.read(word, n)
                    else:
                        for k in range(n):         # _output copies one character at a time
                            b = ctx.read(word + k, 1)
                            ctx.write(pos, b)
                            pos += 1
                            produced += b
                        continue
                else:
                    chunk = str(word - (1 << 32) if word & 0x80000000 else word).encode()
        else:
            j = fmt.find(b'%', i)
            j = len(fmt) if j < 0 else j
            chunk, i = fmt[i:j], j
        ctx.write(pos, chunk)
        pos += len(chunk)
        produced += chunk
    ctx.write(pos, b'\0')
    ctx.note('sprintf', fmt, bytes(produced))
    return len(produced)


def _new(ctx, rec):
    size, line = rec.args[0], rec.args[2]
    ctx.note('new', size, line)
    if size > 0x100000:
        return 0
    words = (size + 0x13) // 4
    at = ctx.alloc(4 * words)
    ctx.write(at, struct.pack('<I', ctx.data['universal']) * words)
    return at


def _log_parameter(ctx, rec):
    section, key, value = rec.args
    ctx.note('LogParameter', rec.ecx, _cstr(ctx, section), _cstr(ctx, key),
             _cstr(ctx, value) if STACK_LO <= value < STACK_HI else value)


def _log_message(ctx, rec):
    ctx.note('LogMessage', rec.ecx, _cstr(ctx, rec.args[0]))


def _strtok(ctx, rec):
    text, delimiters = rec.args
    delimiters = _cstr(ctx, delimiters)
    p = text or ctx.data['saved']
    if not p:
        return 0
    while ctx.read(p, 1)[0] and ctx.read(p, 1)[0] in delimiters:
        p += 1
    if not ctx.read(p, 1)[0]:
        ctx.data['saved'] = p
        return 0
    start = p
    while ctx.read(p, 1)[0] and ctx.read(p, 1)[0] not in delimiters:
        p += 1
    if ctx.read(p, 1)[0]:
        ctx.write(p, b'\0')
        p += 1
    ctx.data['saved'] = p
    return start


def _atoi_model(ctx, rec):
    return _atol(_cstr(ctx, rec.args[0]))


def _atof_model(ctx, rec):
    return 0, _atof(_cstr(ctx, rec.args[0]))


def _stricmp(ctx, rec):
    return _lower_cmp(_cstr(ctx, rec.args[0]), _cstr(ctx, rec.args[1]))


def _strnicmp(ctx, rec):
    return _lower_cmp(_cstr(ctx, rec.args[0]), _cstr(ctx, rec.args[1]), rec.args[2])


# ---------------------------------------------------------------- object models

def _this(ctx, rec):
    return rec.ecx


def _node(ctx):
    node = ctx.alloc(NODE_SIZE)
    ctx.write(node, struct.pack('<I', ctx.data['universal']) * (NODE_SIZE // 4))
    ctx.pack(node, 'I', ctx.data['vt_node'])
    return node


def _character(ctx, rec):
    obj = rec.ecx
    ctx.pack(obj, 'II', ctx.data['vt_character'], ctx.data['vbtable'])
    ctx.pack(obj + 4 + VBOFF, 'I', ctx.data['vt_base'])
    ctx.pack(obj + 0x1a0, 'I', _node(ctx))
    return obj


def _car(ctx, rec):
    obj = rec.ecx
    ctx.pack(obj, 'I', ctx.data['vt_car'])
    ctx.pack(obj + 0x34, 'I', _node(ctx))
    return obj


def _splitname(path: bytes) -> bytes:
    """_splitpath's file name and extension (each at most 255 characters), joined."""
    cut = max(path.rfind(b'\\'), path.rfind(b'/'), path.rfind(b':'))
    tail = path[cut + 1:]
    dot = tail.rfind(b'.')
    name, ext = (tail[:dot], tail[dot:]) if dot >= 0 else (tail, b'')
    return name[:255] + ext[:255]


def _open_archive(ctx, rec):
    stream, name, mode, out = rec.args
    path = _cstr(ctx, name)
    ctx.note('OpenArchiveFile', path, _cstr(ctx, mode))
    if path.lower().endswith(b'.col'):
        found = rec.rng.random() >= 0.3
    else:
        found = b'lost' not in path
    if out:
        ctx.write(out, (_splitname(path) if found else b'') + b'\0')
    return int(found)


def _resolve_slt(ctx, rec):
    if rec.rng.random() < 0.5:
        return 0
    path = rec.rng.choice(ctx.data['case']['content'])
    ctx.write(rec.args[0], path.encode() + b'\0')
    return 1


def _strings(ctx, *pointers):
    return tuple(_cstr(ctx, p) for p in pointers)


def _load(ctx, rec):
    ctx.note('Load', *_strings(ctx, rec.args[1], rec.args[2]))
    return 0 if b'broken' in _cstr(ctx, rec.args[1]) else rec.ecx


def _create(ctx, rec):
    a = rec.args
    ctx.note('Create', *_strings(ctx, a[1], a[2], a[6]), ctx.read(a[7], 12).hex())
    return 0 if b'broken' in _cstr(ctx, a[1]) else rec.ecx


def _create_following(ctx, rec):
    sound, attach = _strings(ctx, rec.args[1], rec.args[2])
    ctx.note('CreateFollowing', sound, attach)
    return 0 if b'mute' in sound else rec.ecx


def _append(ctx, rec):
    return rec.args[0]


def _axes(ctx, rec):
    for out in rec.args[:2]:
        ctx.write(out, struct.pack('<3f', *[rec.rng.uniform(-1.0, 1.0) for _ in range(3)]))
    return 1


def _find_motion(ctx, rec):
    ctx.note('FindMotion', _cstr(ctx, rec.args[0]))
    return 0x60000000 + 0x100 * rec.rng.randrange(0x100)


CDECL = (SPRINTF, NEW, STRTOK, ATOI, ATOF, STRICMP, STRNICMP)
REPLAY = dict(
    returns={SELECT: _select, GET_STRING: _get_string, GET_INT: _get_int, GET_FLOAT: _get_float,
             SPRINTF: _sprintf, NEW: _new, LOG_PARAMETER: _log_parameter, LOG_MESSAGE: _log_message,
             STRTOK: _strtok, ATOI: _atoi_model, ATOF: _atof_model, STRICMP: _stricmp, STRNICMP: _strnicmp,
             STREAM_CTOR: _this, CHARACTER_CTOR: _character, CAR_CTOR: _car, EMITTER_CTOR: _this,
             OPEN_ARCHIVE: _open_archive, RESOLVE_SLT: _resolve_slt, CHARACTER_LOAD: _load,
             APPEND_CHILD: _append, AXES_FROM_ANGLES: _axes, FIND_MOTION: _find_motion,
             CREATE_FOLLOWING: _create_following},
    # The constructor of a class with a virtual base takes the most-derived flag too.
    args={SPRINTF: 2, NEW: 3, STRTOK: 2, ATOI: 1, ATOF: 1, STRICMP: 2, STRNICMP: 3, CHARACTER_CTOR: 2},
    ecx={t: False for t in CDECL},
    float_returns=(ATOF,),
    unlogged=(SELECT, GET_STRING, GET_INT, GET_FLOAT, SPRINTF, NEW, LOG_PARAMETER, LOG_MESSAGE,
              STRTOK, ATOI, ATOF, STRICMP, STRNICMP),
    passthrough=(STRCSPN, STRNCPY, STRRCHR, STRSTR),
    inline=(READ_VECTOR, READ_SOUND),
    sizes={'Vector3': 12, 'DS3DBuffer': 0x40},
    out_writes=False)


# ---------------------------------------------------------------- inputs

KEYFRAMED = ['KeyFramed', 'keyframed', 'Motion', 'Pr', 'PRX']
PROCEDURAL = ['Procedural', 'PROCEDURAL', 'pro', 'Procedurally']
FPS = ['30', '15.5', '0', '-1', '1e2', '60']
LAG = ['0', '0.0', '-0', '2.5', '-1', '12']
WHEELS = ['0', '1', 'T', 'F', '2']
TIRES = ['4', '2', '0x6', '010', '-3']
SWITCH = ['0', '1', 'ON', 'OFF', 'Yes', 'no', 'T', 'F', '2', '0x0']
COMPONENTS = ['0', '0.0', '1', '-2.5', '1e2', '3.25', '-0', '100.125', '7x', '.5']
SOUNDS = ['""', 'NONE', 'none', 'engine', 'engine.wav', 'Crowd.WAV', 'mute_horn', 'idle.wav.bak']
FAULTS = ('no section', 'unnamed', 'count missing', 'count < 1', 'VUE missing', 'VUE lost',
          'MCF missing', 'SLT missing', 'character', 'car', 'MotionToPlay', 'MotionSequence',
          'sequence zero', 'set section', 'set key', 'set member')
ENTRY_FAULT_KIND = {'VUE missing': 'procedural', 'VUE lost': 'procedural', 'SLT missing': 'procedural',
                    'car': 'procedural', 'MCF missing': 'keyframed', 'character': 'keyframed',
                    'MotionToPlay': 'keyframed', 'MotionSequence': 'keyframed', 'sequence zero': 'keyframed'}
NAME_CHARS = 'abcdefgh0123_\\'


def _vector(rng):
    parts = [rng.choice(COMPONENTS) for _ in range(rng.choice([3, 3, 3, 4]))]
    return ','.join(parts)


def _model_name(rng, ext, long_names):
    kind = rng.choice(['short', 'short', 'short', 'clamp', 'long'] if long_names else ['short', 'short', 'clamp'])
    if kind == 'short':
        return rng.choice(['Riders\\rider01', 'Cars\\truck', 'x', 'dir.v2\\crowd', 'a.b', '.hidden']) + ext
    if kind == 'clamp':                       # characters before the first dot: around 0x14
        return ''.join(rng.choice('abcdefgh') for _ in range(rng.choice([0x13, 0x14, 0x15, 0x20]))) + ext
    length = rng.choice([0xfc, 0xff, 0x100, 0x101, 0x102, 0x103, 0x104, 0x105, 0x120])
    body = [rng.choice(NAME_CHARS) for _ in range(length)]
    if length <= 0x103:
        body[-len(ext):] = list(ext)
    else:                                     # GetString keeps 0x104; a dot inside the first 0x103
        body[rng.choice([0x50, 0xff, 0x100, 0x102])] = '.'
    return ''.join(body)


def _vue_name(rng):
    if rng.random() < 0.2:
        return ''.join(rng.choice(NAME_CHARS) for _ in range(rng.choice([0x3b, 0x3f, 0x40, 0x41]))) + '.vue'
    return rng.choice(['Paths\\truck01.vue', 'car.vue', 'a.b\\c.vue', 'loop'])


def _optional(rng, lines, key, values, p=0.6):
    if rng.random() < p:
        lines.append((key, rng.choice(values)))


def _entry(rng, kind, fault, long_slt):
    """The [AnimationN] lines for one entry ('keyframed', 'procedural' or 'untyped')."""
    lines = []
    if kind == 'procedural':
        lines.append(('AnimationType', rng.choice(PROCEDURAL)))
    elif kind == 'keyframed':
        lines.append(('AnimationType', rng.choice(KEYFRAMED)))
    if kind == 'procedural':
        if fault != 'VUE missing':
            lines.append(('VUE', ('lost_' if fault == 'VUE lost' else '') + _vue_name(rng)))
        _optional(rng, lines, 'FPS', FPS)
        _optional(rng, lines, 'LagDistance', LAG)
        _optional(rng, lines, 'FrontWheelsTurn', WHEELS)
        _optional(rng, lines, 'NumberOfTires', TIRES)
        if fault != 'SLT missing':
            lines.append(('SLT', ('broken_' if fault == 'car' else '') + _model_name(rng, '.slt', long_slt)))
    elif fault != 'MCF missing':
        lines.append(('MCF', ('broken_' if fault == 'character' else '') + _model_name(rng, '.mcf', True)))
    r = rng.random()
    if r < 0.7:
        lines.append(('Position', _vector(rng)))
    elif r < 0.85:
        lines.append(('Offset', _vector(rng)))
    _optional(rng, lines, 'UseLighting', SWITCH, 0.5)
    r = rng.random()
    if r < 0.35:
        lines.append(('Heading', rng.choice(['90', '-45.5', '0', '370', '1e1'])))
        _optional(rng, lines, 'Pitch', ['10', '-5', '0', '89.5'])
    elif r < 0.7:
        lines.append(('LookVector', _vector(rng)))
        _optional(rng, lines, 'UpVector', [_vector(rng)], 0.7)
    _optional(rng, lines, 'ExcludeFromCameraIteration', ['0', '1', '3', 'T'], 0.4)
    if kind != 'procedural':
        _optional(rng, lines, 'UseBlendedKeys', ['0', '1', 'F'], 0.5)
        motions = rng.choice([None, 0, 1, 1, 2, 2, 3, -1])
        if fault in ('MotionToPlay', 'MotionSequence', 'sequence zero'):
            motions = rng.choice([1, 2, 3])
        if motions is not None:
            lines.append(('NumberOfMotions', str(motions)))
        for m in range(1, (motions or 0) + 1):
            if fault == 'MotionToPlay' and m == motions:
                continue
            lines.append(('MotionToPlay%d' % m, rng.choice(['walk', 'Idle01', 'wave', 'a_very_long_motion_name'])))
        if (motions or 0) > 0 and fault != 'MotionSequence':
            tokens = [rng.choice(['1', '2', '3', '0', '-1', '5', '9', '130']) for _ in range(rng.randrange(1, 5))]
            lines.append(('MotionSequence', rng.choice([','.join(tokens)] * 5 + ['""'])))
            if fault == 'sequence zero':
                number = rng.choice([None, '0', '""', '256', 'x'])
            else:
                number = rng.choice(['1', '2', '3', '4', '6', '127', '300'])
            if number is not None:
                lines.append(('NumberInSequence', number))
            _optional(rng, lines, 'AutomaticSequence', ['0', '1'], 0.5)
    if rng.random() < 0.75:
        sound = rng.choice(SOUNDS + ['a' * rng.choice([0xff, 0x103, 0x110])])
        lines.append(('SoundResourceFile', sound))
        for key, values in (('SoundLooping', ['0', '1']), ('SoundOneShot', ['0', '1', 'T']),
                            ('SoundForce2D', ['0', '1']), ('SoundOneShotDistance', ['20', '5.5', '0']),
                            ('SoundRandomTriggerPercent', ['100', '50', '0.5']),
                            ('SoundMaxDistance', ['100', '250.5']), ('SoundMinDistance', ['1', '0.25']),
                            ('SoundAttachToObject', ['Wheel_FL', 'body', '"rear axle"'])):
            _optional(rng, lines, key, values, 0.4)
    rng.shuffle(lines)
    return lines


def _scene(rng, long_slt):
    fault = rng.choice(FAULTS) if rng.random() < 0.45 else None
    count = rng.choice([1, 1, 2, 2, 3, 3, 4, 5])
    animations = []
    if fault == 'count < 1':
        animations.append(('NumberOfAnimations', rng.choice(['0', '-1', 'F', 'N', '-7', 'off'])))
    elif fault != 'count missing':
        animations.append(('NumberOfAnimations', {1: rng.choice(['1', 'T', 'Y']), 2: rng.choice(['2', '0x2']),
                                                   3: rng.choice(['3', '03'])}.get(count, str(count))))
    sets = rng.choice([None, None, 0, -1, 1, 1, 2, 3])
    if fault in ('set section', 'set key', 'set member'):
        sets = rng.choice([1, 2, 3])
    if sets is not None:
        animations.append(('NumberOfRandomSets', str(sets)))
    rng.shuffle(animations)
    sections = {}
    if fault != 'no section':
        sections[rng.choice(['Animations', 'animations', 'ANIMATIONS'])] = animations

    target = rng.randrange(count)
    for k in range(count):
        kind = rng.choice(['keyframed', 'keyframed', 'procedural', 'procedural', 'untyped'])
        entry_fault = fault if k == target and fault in ENTRY_FAULT_KIND else None
        if entry_fault:
            kind = 'procedural' if ENTRY_FAULT_KIND[entry_fault] == 'procedural' else \
                rng.choice(['keyframed', 'untyped'])
        if k > 0 and not entry_fault and rng.random() < 0.05:
            continue                              # no [AnimationN]: the previous lines answer
        name = rng.choice(['Animation%d', 'animation%d']) % (k + 1)
        sections[name] = _entry(rng, kind, entry_fault, long_slt)

    set_target = rng.randrange(max(sets or 1, 1))
    for s in range(max(sets or 0, 0)):
        if fault == 'set section' and s == set_target:
            continue
        lines = []
        members = ['%d.%d' % (rng.randint(1, count), rng.randint(0, 3)) for _ in range(rng.randint(1, 4))]
        if fault == 'set member' and s == set_target:
            members[rng.randrange(len(members))] = rng.choice(['.2', '3', '12'])
        if not (fault == 'set key' and s == set_target):
            lines.append(('RandomSet', ','.join(members)))
        lines.append(('NumberInSequence', rng.choice(['2', '3', '9', 'A', '\x01', '\x02', '\x03', '""', '12',
                                                      '1234567'])))
        sections[rng.choice(['RandomSet%d', 'randomset%d']) % (s + 1)] = lines

    content = ['Content\\Riders\\rider.slt', 'Content\\x.slt', 'c\\' + 'd' * 0x60 + '.slt']
    return dict(seed=rng.getrandbits(32), named=0 if fault == 'unnamed' else 1, fault=fault,
                sections={k: [(a.encode(), b.encode()) for a, b in v] for k, v in sections.items()},
                interval=rng.choice([1, 1, 2, 3, 5, 64, -3, 0x7fffffff]), progress=rng.random() < 0.85,
                aural=rng.random() < 0.8, enabled=rng.getrandbits(8), content=content,
                path=rng.choice(['Scenes\\quarry.scn', 'Tracks\\Baja\\Baja.scn', 'S\\' + 'p' * 0xc0 + '.scn']))


def cases(rng, n):
    for _ in range(n):
        yield _scene(rng, LONG_SLT)


def setup(ctx, c):
    ctx.uc.mem_map(0, 0x1000)               # fs:[0] (the EH frame's link) is page 0
    r = random.Random(c['seed'])
    ctx.data.update(case=c, sections={k.lower().encode(): v for k, v in c['sections'].items()},
                    current=[], saved=0, scratch=ctx.alloc(0x800))

    def _progress(cx, e, a):
        cx.note('progress', a[0])
    progress = ctx.stub('progress', pop=0, nargs=1, ret=_progress, log=False) if c['progress'] else 0

    ctx.data['vt_car'] = ctx.fake_vtable('CarProcedural', 32, pops={27: 0x40}, returns={27: _create, 4: 'void'})
    ctx.data['vt_base'] = ctx.fake_vtable('GameObject', 16, returns={4: 'void'})
    ctx.data['vt_character'] = ctx.fake_vtable('CollisionCharacter', 16)
    ctx.data['vt_node'] = ctx.fake_vtable('SoultreeObject', 16)
    ctx.data['vbtable'] = ctx.alloc(8, struct.pack('<ii', -4, VBOFF))
    # The universal object: what an unset pointer field (new's fill) points to. It works as a car
    # (vtable at +0) and as a character (vbptr at +4).
    universal = ctx.alloc(UNIVERSAL_SIZE)
    ctx.data['universal'] = universal
    ctx.write(universal, struct.pack('<I', universal) * (UNIVERSAL_SIZE // 4))
    ctx.pack(universal, 'II', ctx.data['vt_car'], ctx.data['vbtable'])
    ctx.pack(universal + 4 + VBOFF, 'I', ctx.data['vt_base'])

    def block(size):
        return ctx.alloc(size, bytes(r.getrandbits(8) for _ in range(size)))

    manager = block(0x400)
    ctx.pack(manager + 0x38c, 'i', c['named'])
    this = block(0x900)
    ctx.pack(this + 0x18, 'I', block(0x40))                  # render context
    ctx.pack(this + 0x25, 'B', c['enabled'])
    ctx.pack(this + 0x2c, 'I', manager)
    ctx.pack(this + 0xb4, 'I', 0)
    ctx.pack(this + 0xc0, 'II', block(0x40) if c['aural'] else 0, block(0x40))
    ctx.write(this + 0x7c8, c['path'].encode() + b'\0')
    game = block(0x600)
    ctx.pack(game + 0x574, 'I', block(0x100))                # the scene archive finder
    ctx.pack(TRACK_GAME, 'I', game)
    ctx.pack(RESOURCE_MANAGER, 'I', block(0x40))
    ctx.pack(MEM_TAGS, 'I', block(0x40))
    lights, textures, model_textures = block(0x40), block(0x40), block(0x40)
    return dict(ecx=this, args=[lights, textures, model_textures, progress, c['interval']])
