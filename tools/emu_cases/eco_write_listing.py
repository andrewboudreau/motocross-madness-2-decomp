"""EcoSystem::WriteListing 0x00458da0, the placed objects as a .txt listing (tools/emu_diff.py case).

The linked body is src/reconstructed/EcoSystem.cpp. The path (the .esb the writer saved) is cut at
0x103 characters and its last '.' becomes ".txt": short paths, a dot only in the directory, a dot
at the start, and paths of 0x100..0x110 characters with the last dot inside the cut near its end
or a later dot beyond the cut. The name buffer ends at the top of the 0x11c-byte frame, so ".txt"
after a dot at 0x100..0x102 runs up to 3 bytes past it, into the gap `and esp, -8` leaves on the
emulated stack (an 8-aligned stack has no gap: the saved ebp is next). fopen 0x00534ceb answers a
handle or NULL and notes the name and mode; FilePrintf 0x00461d40 notes its raw argument words and
formats "%i" and "%f" into a sink (crt_f), and fclose 0x00534c3d notes the whole sink, so the
listing is compared byte for byte. strncpy 0x00534b10, strrchr 0x00534a60 and the definitions'
RadiusForParameter 0x00455ff0 / HeightForParameter 0x00455f90 run natively (retail's copies in
both runs), so the radius and height columns are the real ones.

The EcoSystem holds 0..12 placed objects (placedCount +0x55c, also negative) in its Vegetation
array (+0x38, 0x1c bytes each): 16-bit coordinates (0, 1, 0xffff or random), a definition index
(+0x12) naming one of 1..6 defined definitions (+0x58 table, indices 0 and 255 among them), height
and radius parameter bytes (+0x14/+0x15) either side of 0x80; each definition's height and radius
triples (+0x180/+0x18c) are random floats. g_EcoSystem 0x0059aebc is the same object or another
one, whose unitsPerCoordinate (+0x5a8; zero, negative, fractional or large) scales the coordinates.
An unopened file jumps to the exit and a count of 0 or below to fclose; neither has an instruction
of its own to probe, nor has the clamp a name over 0x103 characters takes. Not driven: a name
without a dot (strcpy to NULL) and an object naming an undefined definition (a null `this` in
RadiusForParameter); both fault in the game.
"""
import math
import random
import struct

RETAIL_VA = 0x00458da0
SYMBOL = '?WriteListing@EcoSystem@@QAEXPBD@Z'
SOURCE = 'src/reconstructed/EcoSystem.cpp'
PROBES = {0x00458dcd: 'name fits', 0x00458e30: 'opened', 0x00458e5b: 'objects listed',
          0x00458f57: 'last object', 0x00458f5b: 'fclose'}

FOPEN, FCLOSE, FILE_PRINTF = 0x00534ceb, 0x00534c3d, 0x00461d40
G_ECOSYSTEM = 0x0059aebc
HANDLE = 0x0bad0f11
VEGETATION_SIZE = 0x1c


def _cstr(ctx, at, limit=0x200):
    s = ctx.read(at, limit)
    return s[:s.index(0)] if 0 in s else s


def crt_f(value: float, precision: int = 6) -> str:
    """printf("%.<precision>f", value), following the MSVC CRT source (not checked by execution).

    _cftof works from the 17 significant digits _fltout2 produces and _fptostr rounds that digit
    string (half up) at the requested decimal; positions past the 17 digits print as zeros. Both
    runs share the model, and FilePrintf's raw argument words are compared as well.
    """
    if math.isnan(value):
        return '-1.#IND00' if math.copysign(1.0, value) < 0 else '1.#QNAN0'
    if math.isinf(value):
        return '-1.#INF00' if value < 0 else '1.#INF00'
    sign = '-' if math.copysign(1.0, value) < 0 else ''
    if value == 0:
        return sign + '0.' + '0' * precision
    mantissa, exponent = ('%.16e' % abs(value)).split('e')
    digits = [int(c) for c in mantissa.replace('.', '')]
    point = int(exponent) + 1                 # digits before the decimal point
    keep = point + precision
    if keep < 0:
        digits, point = [0], 1
    elif keep < len(digits):
        round_up = digits[keep] >= 5
        digits = digits[:keep]
        if round_up:
            k = len(digits) - 1
            while k >= 0 and digits[k] == 9:
                digits[k] = 0
                k -= 1
            if k >= 0:
                digits[k] += 1
            else:
                digits.insert(0, 1)
                point += 1
        if not digits:
            digits = [0]
    text = ''.join(map(str, digits))
    if point <= 0:
        whole, fraction = '0', '0' * (-point) + text
    else:
        text = text.ljust(point, '0')
        whole, fraction = text[:point], text[point:]
    return sign + whole + '.' + fraction.ljust(precision, '0')[:precision]


def format_crt(fmt: bytes, words) -> tuple[bytes, int]:
    """(text, stack words consumed) for the %i/%d/%f conversions the listing uses."""
    out, k, i = b'', 0, 0
    while i < len(fmt):
        c = fmt[i:i + 1]
        if c == b'%' and i + 1 < len(fmt):
            spec = fmt[i + 1:i + 2]
            if spec in (b'i', b'd'):
                v = words[k]
                k += 1
                out += str(v - (1 << 32) if v & 0x80000000 else v).encode()
            elif spec == b'f':
                v = struct.unpack('<d', struct.pack('<II', words[k], words[k + 1]))[0]
                k += 2
                out += crt_f(v).encode()
            elif spec == b'%':
                out += b'%'
            i += 2
        else:
            out += c
            i += 1
    return out, k


def _f32(x: float) -> float:
    return struct.unpack('<f', struct.pack('<f', x))[0]


def _path(rng):
    kind = rng.choice(['short', 'short', 'short', 'dir dot', 'leading dot', 'long', 'long', 'long late'])
    if kind == 'short':
        return rng.choice(['tracks\\quarry\\eco.esb', 'a.esb', 'C:\\MCM2\\Tracks\\Baja\\veg.est', 'x.y.z',
                           'eco.', 'e.esb.esb'])
    if kind == 'dir dot':
        return rng.choice(['tracks.v2\\eco', 'a.b\\c\\d', '.\\eco'])
    if kind == 'leading dot':
        return '.esb'
    # 0x100..0x110 characters with the last dot inside the 0x103-character cut
    length = rng.choice([0x100, 0x102, 0x103, 0x104, 0x105, 0x108, 0x110])
    body = [rng.choice('abcdefgh\\_0123') for _ in range(length)]
    dot = rng.choice([0x0ff, 0x100, 0x101, 0x102, rng.randrange(1, 0xff)]) if kind == 'long' else rng.randrange(1, 0x80)
    dot = min(dot, min(length, 0x103) - 1)
    body[dot] = '.'
    if kind == 'long late' and length > 0x104:
        body[rng.randrange(0x103, length)] = '.'      # beyond the cut: strrchr does not see it
    return ''.join(body)


def _float(rng):
    return rng.choice([0.0, 1.0, -1.0, 0.5, 2.25, rng.uniform(0, 30), rng.uniform(-100, 100), 1e6])


def cases(rng, n):
    for _ in range(n):
        indices = rng.sample(range(256), rng.randrange(1, 7))
        if rng.random() < 0.3:
            indices.append(rng.choice([0, 255]))
        indices = sorted(set(indices))
        definitions = {k: (_float(rng), _float(rng), _float(rng), _float(rng), _float(rng), _float(rng))
                       for k in indices}
        count = rng.choice([0, 1, 1, 2, 3, 4, 5, 8, 12, -1, -7])
        objects = []
        for _ in range(max(count, 0)):
            coord = [rng.choice([0, 1, 0xffff, rng.randrange(0x10000), rng.randrange(0x400)]) for _ in range(3)]
            objects.append((coord, rng.choice(indices),
                            rng.choice([0, 1, 0x7f, 0x80, 0x81, 0xff, rng.randrange(256)]),
                            rng.choice([0, 1, 0x7f, 0x80, 0x81, 0xff, rng.randrange(256)]),
                            rng.getrandbits(8), rng.getrandbits(16)))
        scale = rng.choice([1.0, 0.5, 0.25, 2.0, 1 / 3, 7.8125e-3, 0.0, -1.5, 1000.0, 3.0e33, 1.0e-30])
        other = rng.random() < 0.3
        yield dict(seed=rng.getrandbits(32), path=_path(rng), open=rng.random() < 0.9, count=count,
                   definitions=definitions, objects=objects, scale=scale, other=other,
                   other_scale=rng.choice([1.0, 4.0, -0.75, 0.0]))


def setup(ctx, c):
    r = random.Random(c['seed'])
    ctx.data.update(sink=b'', open=c['open'])

    def fopen(cx, e, a):
        cx.note('fopen', _cstr(cx, a[0]), _cstr(cx, a[1]))
        return HANDLE if cx.data['open'] else 0

    def file_printf(cx, e, a):
        fmt = _cstr(cx, a[1])
        text, used = format_crt(fmt, a[2:])
        cx.data['sink'] += text
        cx.note('FilePrintf', a[0], fmt, a[2:2 + used], text)
        return len(text)

    def fclose(cx, e, a):
        cx.note('fclose', a[0], cx.data['sink'])
        return 0

    ctx.stub_at(FOPEN, 'fopen', nargs=2, ret=fopen, log=False)
    # file, format and up to an int and five doubles
    ctx.stub_at(FILE_PRINTF, 'FilePrintf', nargs=13, ret=file_printf, log=False)
    ctx.stub_at(FCLOSE, 'fclose', nargs=1, ret=fclose, log=False)

    eco = ctx.alloc(0x600, bytes(r.getrandbits(8) for _ in range(0x600)))
    ctx.pack(eco + 0x5a8, 'f', _f32(c['scale']))
    ctx.pack(eco + 0x55c, 'i', c['count'])
    for k in range(256):
        ctx.pack(eco + 0x58 + 4 * k, 'I', 0)
    for k, triples in c['definitions'].items():
        d = ctx.alloc(0x210, bytes(r.getrandbits(8) for _ in range(0x210)))
        ctx.pack(d + 0x180, '6f', *(_f32(x) for x in triples))
        ctx.pack(eco + 0x58 + 4 * k, 'I', d)
    vegetation = ctx.alloc(VEGETATION_SIZE * max(len(c['objects']), 1) + 0x40,
                           bytes(r.getrandbits(8) for _ in range(VEGETATION_SIZE * max(len(c['objects']), 1) + 0x40)))
    for i, (coord, index, height, radius, fade, bits) in enumerate(c['objects']):
        at = vegetation + VEGETATION_SIZE * i
        ctx.pack(at + 0xc, '3HBBBBH', coord[0], coord[1], coord[2], index, fade, height, radius, bits)
    ctx.pack(eco + 0x38, 'I', vegetation)
    if c['other']:
        other = ctx.alloc(0x600, bytes(r.getrandbits(8) for _ in range(0x600)))
        ctx.pack(other + 0x5a8, 'f', _f32(c['other_scale']))
        ctx.pack(G_ECOSYSTEM, 'I', other)
    else:
        ctx.pack(G_ECOSYSTEM, 'I', eco)
    path = c['path'].encode()
    at = ctx.alloc(len(path) + 0x10, path + bytes(0x10))
    return dict(ecx=eco, args=[at])
