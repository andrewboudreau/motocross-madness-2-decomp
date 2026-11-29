"""FileStream::Seek 0x00461340 (tools/emu_diff.py case).

Seeks the innermost stream: a set-to-current-position seek only resets the read buffer (and
restarts the key of an encoded file unless the chain asks for a decoded seek); an encoded
seek with the flag set rewinds to the header (or the last key restart) and decodes forward
through ReadXorDecoded (0x0045c7b0, retail code here) in 0x400-byte blocks, or to the end;
anything else is an fseek. The flag survives the chain walk only while `offset` differs from
each outer stream's slice offset (+0x130).

Layout (src/reconstructed/FileStream.h, offsets from the retail body): +0x01 key, +0x03 name
key, +0x08 encoded, +0x0c key start offset, +0x10 header size, +0x14 FILE*, +0x1c inner stream,
+0x124/+0x128 buffer position and end, +0x130 slice offset. Tell (0x00461600) runs as retail
code. ftell (0x005365d6), fseek (0x00534eac), fclose (0x00534c3d) and fread (0x00534f65) are
stubs that log their arguments (not ECX): ftell reports a chosen position, fseek fails on request, fread serves a limited
deterministic byte stream (whole items only) and sets _IOEOF, or _IOERR on request, in the
FILE's _flag (+0x0c) on a short read, which ReadXorDecoded and the end seek test.

Offsets straddle the current position, the key start offset and the 0x400 block size; origins
are SEEK_SET/CUR/END and an out-of-range 3.
"""
import struct

RETAIL_VA = 0x00461340
SYMBOL = '?Seek@FileStream@@QAEHHHH@Z'
SOURCE = 'src/reconstructed/FileStream.cpp'
PROBES = {0x004613b1: 'seek to current', 0x00461408: 'decoded seek', 0x00461473: 'decoded reject',
          0x0046142a: 'rewind fseek', 0x00461448: 'rewind fails', 0x0046149d: 'decode to end',
          0x0046150c: 'decode skip', 0x00461584: 'decode short read', 0x00461594: 'plain seek',
          0x004615ce: 'fseek fails'}


# The emulated stack (tools/emu_diff.py STACK_TOP/STACK_SIZE): the decode buffer's address
# depends on frame layout, not behaviour.
STACK_LO, STACK_HI = 0x2ff00000, 0x30000000


def cases(rng, n):
    for _ in range(n):
        header = rng.choice([0, 4, 4])
        pos = rng.choice([0, rng.randrange(0, 5000), 0x400, 0x800])
        key_start = rng.choice([0, pos, rng.randrange(0, 5000), -1])
        offset = rng.choice([pos, pos, 0, key_start, rng.randrange(-50, 6000), 0x400, 0x401, 0xc00,
                             key_start + rng.choice([0x400, 0x3ff, 1, 0x801]), -1])
        origin = rng.choice([0, 0, 1, 1, 2, 2, 3])
        if origin == 2 and rng.random() < 0.6:
            offset = 0
        yield dict(
            seed=rng.getrandbits(32), wrappers=rng.choice([0, 0, 1, 2]), header=header, pos=pos,
            offset=offset, origin=origin, flag=rng.choice([0, 1, 1, 5]),
            slice=[rng.choice([offset, rng.randrange(-5, 5000)]) for _ in range(2)],
            encoded=rng.choice([0, 1, 1]), key=rng.getrandbits(8), name_key=rng.getrandbits(8),
            key_start=key_start, buffered=rng.randint(0, 0x103),
            fseek_fail=rng.choice([0, 0, 0, -1, 1]), file_bytes=rng.choice([10 ** 6, rng.randint(0, 0x1400)]),
            ioerr=rng.random() < 0.25)


def setup(ctx, c):
    import random
    rng = random.Random(c['seed'])
    state = {'left': c['file_bytes'], 'pos': 0}

    def fread(cx, ecx, a):
        dst, size, n, _file = a
        n_items = min(n, state['left'] // size) if size else 0
        nbytes = n_items * size
        if nbytes:
            cx.write(dst, bytes(((state['pos'] + i) * 131 + 17) & 0xff for i in range(nbytes)))
        state['pos'] += nbytes
        state['left'] -= nbytes
        if n_items < n:
            cx.pack(state['file'] + 0xc, 'I', 0x30 if c['ioerr'] else 0x10)
        return n_items

    def logged(name, result):
        # cdecl CRT calls: log the arguments but not ECX, which is scratch at a cdecl call.
        def ret(cx, ecx, a):
            cx.note(name, *['stack' if STACK_LO <= v < STACK_HI else v for v in a])
            return result(cx, ecx, a) if callable(result) else result
        return ret

    ctx.stub_at(0x00534f65, 'fread', nargs=4, log=False, ret=logged('fread', fread))
    ctx.stub_at(0x005365d6, 'ftell', nargs=1, log=False, ret=logged('ftell', c['pos'] + c['header'] + c['buffered']))
    ctx.stub_at(0x00534eac, 'fseek', nargs=3, log=False, ret=logged('fseek', c['fseek_fail'] & 0xffffffff))
    ctx.stub_at(0x00534c3d, 'fclose', nargs=1, log=False, ret=logged('fclose', 0))

    inner = ctx.alloc(0x140, bytes(rng.getrandbits(8) for _ in range(0x140)))
    ctx.pack(inner + 0x01, 'B', c['key'])
    ctx.pack(inner + 0x03, 'B', c['name_key'])
    ctx.pack(inner + 0x08, 'iii', c['encoded'], c['key_start'], c['header'])
    state['file'] = ctx.alloc(0x20)
    ctx.pack(inner + 0x14, 'I', state['file'])
    ctx.pack(inner + 0x1c, 'I', 0)
    start = 0x21 + rng.randint(0, 0x103 - c['buffered'])
    ctx.pack(inner + 0x124, '2I', inner + start, inner + start + c['buffered'])
    stream = inner
    for k in range(c['wrappers']):
        outer = ctx.alloc(0x140, bytes(rng.getrandbits(8) for _ in range(0x140)))
        ctx.pack(outer + 0x1c, 'I', stream)
        ctx.pack(outer + 0x130, 'i', c['slice'][k])
        stream = outer
    return dict(ecx=stream, args=[c['offset'] & 0xffffffff, c['origin'], c['flag']], ret_float=False, ret_eax=True)
