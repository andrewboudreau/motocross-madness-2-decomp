"""RecordExceptionInfo 0x0045ff80, the crash filter (tools/emu_diff.py case).

The linked body is canonical src/reconstructed/ExceptionHandler.cpp. FS points at a block
whose +0 is the SEH chain (-1, restored on return) and whose +4 is the stack top that the
body's `mov eax, fs:[4]` (retail 0x004602ef) reads. The one-shot guard is retail 0x0059af58.
CONTEXT offsets: +0x8c..+0xc8 the segment and integer registers (+0xb8 Eip, +0xc4 Esp).

Stubbed through the retail IAT: GetModuleFileNameA 0x005501e4 (a scripted executable or
module path, or failure), lstrcpyA 0x005501e8, CreateFileA 0x005501ec (a handle or
INVALID_HANDLE_VALUE), OutputDebugStringA 0x005501f4, SetFilePointer 0x005501f8,
VirtualQuery 0x005501fc (an allocation base or failure), CloseHandle 0x00550200 and
wsprintfA 0x005502dc, which formats into the caller's buffer so the stack dump's buffer
arithmetic runs. Stubbed helpers: hprintf 0x00460490 (notes the formatted text: the log as
written), RecordModuleList 0x004604e0, RecordSystemInformation 0x004607a0,
GetExceptionDescription 0x004608c0 and strrchr 0x00534a60; GetFilePart 0x00460ab0 runs
retail. The code bytes and the stack words are mapped, so neither SEH region faults here;
the faulting paths are covered natively by tests/test_exception_report_behavior.py.
"""
import re
import struct

from tools.emu_cases.kb_simulate_frame import install_seh_segment

RETAIL_VA = 0x0045ff80
SYMBOL = '?RecordExceptionInfo@@YAHPAU_EXCEPTION_POINTERS@@PBD@Z'
SOURCE = 'src/reconstructed/ExceptionHandler.cpp'
FPCWS = (0x027f,)
GUARD = 0x0059af58
# The guard is a function-local static: TU-local, so the case binds it to retail by hand.
BINDINGS = {'_?BeenHere@?1??RecordExceptionInfo@@YAHPAU_EXCEPTION_POINTERS@@PBD@Z@4HA': GUARD}
PROBES = {0x00460071: 'open failed', 0x0046015a: 'access violation', 0x00460309: 'clamped',
          0x00460383: 'row address', 0x0046040b: 'flush'}

PATHS = ['C:\\Games\\mcm2.demo.exe', 'mcm2.exe', 'C:\\Games\\no-extension', None]
WORDS = [-1, 0, 1, 7, 8, 9, 31, 100, 107, 108, 300, 2048, 2049]


def cases(rng, n):
    for i in range(n):
        yield dict(started=1 if i % 29 == 7 else 0, opened=i % 23 != 5,
                   path=rng.randrange(len(PATHS)), query=rng.random() < 0.8,
                   module=rng.random() < 0.8, access=rng.random() < 0.6,
                   parameters=rng.choice([0, 1, 2, 2, 3]), write=rng.choice([0, 1, 2]),
                   words=WORDS[i % len(WORDS)] if i < 3 * len(WORDS) else rng.choice(WORDS[:9]),
                   seed=rng.randrange(1 << 30))


def cstr(ctx, at, limit=4096):
    return ctx.read(at, limit).split(b'\0')[0]


def wsprintf(ctx, fmt, args):
    """The subset of wsprintf's conversions the reporter uses (%s, %d, %x with widths)."""
    out, k = [], 0
    for token in re.split(rb'(%[0-9]*[sdx%])', fmt):
        if not token.startswith(b'%') or len(token) < 2:
            out.append(token)
            continue
        kind = token[-1:]
        if kind == b'%':
            out.append(b'%')
            continue
        value = args[k]
        k += 1
        if kind == b's':
            out.append(cstr(ctx, value))
            continue
        width = token[1:-1]
        pad = int(width) if width else 0
        text = b'%x' % value if kind == b'x' else b'%d' % struct.unpack('<i', struct.pack('<I', value))[0]
        out.append(text.rjust(pad, b'0' if width.startswith(b'0') else b' '))
    return b''.join(out)


def setup(ctx, c):
    import random
    r = random.Random(c['seed'])
    tib = install_seh_segment(ctx)
    ctx.pack(GUARD, 'I', c['started'])

    code = ctx.alloc(64)
    ctx.write(code, bytes(r.randrange(256) for _ in range(64)))
    stack = ctx.alloc(4 * 2100)
    ctx.write(stack, bytes(r.randrange(256) for _ in range(4 * 2100)))
    esp = stack + 4 * r.randrange(8)
    ctx.pack(tib + 4, 'I', (esp + 4 * c['words']) & 0xffffffff)

    record = ctx.alloc(0x50)
    ctx.pack(record, 'IIIII', 0xc0000005 if c['access'] else 0xc0000094, 0, 0, 0x12345678,
             c['parameters'])
    ctx.pack(record + 0x14, 'II', c['write'], r.randrange(1 << 32))
    context = ctx.alloc(0x2cc)
    ctx.write(context, bytes(r.randrange(256) for _ in range(0x2cc)))
    ctx.pack(context + 0xb8, 'I', code)
    ctx.pack(context + 0xc4, 'I', esp)
    pointers = ctx.alloc(8)
    ctx.pack(pointers, 'II', record, context)
    message = ctx.alloc(32, b'emulated thread\0')

    def module_name(cx, e, a):
        name = 'C:\\Modules\\fault.module.dll' if a[0] else PATHS[c['path']]
        if name is None or (a[0] and not c['module']):
            return 0
        cx.write(a[1], name.encode() + b'\0')
        return len(name)

    def lstrcpy(cx, e, a):
        text = cstr(cx, a[1])
        cx.note('lstrcpyA', text)
        cx.write(a[0], text + b'\0')
        return a[0]

    def strrchr(cx, e, a):
        text = cstr(cx, a[0])
        at = text.rfind(bytes([a[1] & 0xff]))
        return a[0] + at if at >= 0 else 0

    def create(cx, e, a):
        cx.note('CreateFileA', cstr(cx, a[0]), *a[1:])
        return 0x1234 if c['opened'] else 0xffffffff

    def query(cx, e, a):
        if not c['query']:
            return 0
        cx.write(a[1], bytes(28))
        cx.pack(a[1] + 4, 'I', 0x13570000)
        return 28

    def printf(cx, e, a):
        text = wsprintf(cx, cstr(cx, a[1]), list(a[2:]))
        cx.note('log', a[0], text)

    def sprintf(cx, e, a):
        text = wsprintf(cx, cstr(cx, a[1]), list(a[2:]))
        cx.write(a[0], text + b'\0')
        return len(text)

    ctx.pack(0x005501e4, 'I', ctx.stub('GetModuleFileNameA', pop=12, ret=module_name))
    ctx.pack(0x005501e8, 'I', ctx.stub('lstrcpyA', pop=8, ret=lstrcpy, log=False))
    ctx.pack(0x005501ec, 'I', ctx.stub('CreateFileA', pop=28, ret=create, log=False))
    ctx.pack(0x005501f4, 'I', ctx.stub('OutputDebugStringA', pop=4,
                                      ret=lambda cx, e, a: cx.note('debug', cstr(cx, a[0])), log=False))
    ctx.pack(0x005501f8, 'I', ctx.stub('SetFilePointer', pop=16))
    ctx.pack(0x005501fc, 'I', ctx.stub('VirtualQuery', pop=12, ret=query))
    ctx.pack(0x00550200, 'I', ctx.stub('CloseHandle', pop=4))
    ctx.pack(0x005502dc, 'I', ctx.stub('wsprintfA', nargs=4, ret=sprintf, log=False))
    ctx.stub_at(0x00460490, 'hprintf', nargs=8, ret=printf, log=False)
    ctx.stub_at(0x004604e0, 'RecordModuleList', nargs=1)
    ctx.stub_at(0x004607a0, 'RecordSystemInformation', nargs=1)
    description = ctx.alloc(32, b'a scripted exception\0')
    ctx.stub_at(0x004608c0, 'GetExceptionDescription', nargs=1, ret=description)
    ctx.stub_at(0x00534a60, 'strrchr', nargs=2, ret=strrchr, log=False)
    return dict(args=[pointers, message])
