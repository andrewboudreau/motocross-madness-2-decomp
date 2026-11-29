"""Overlay::RestoreRect 0x004b6710, copies a rectangle of the backing texture back into the
overlay texture (tools/emu_diff.py case).

The linked body is in src/reconstructed/Overlay.cpp (105/365: the same instructions with other
registers). Offsets from the retail body (tier 1): overlay +0x2c overlay texture (+0x14 width,
+0x20 map format), +0x30 backing texture; LockSurface is texture slot 13 (+0x34: index, pitch
out, flags) and UnlockSurface slot 14 (+0x38). A rectangle as wide as the texture is copied in
one block, any other row by row from (left, top). PixelFormatBytesPerPixel (0x00511970) runs
as retail code. Lock answers seeded texel buffers with packed or padded pitches (the two
differ), or NULL on request; every byte of the destination buffer is compared. Rectangles are
whole-width, narrower, one pixel, empty, and inverted (height < 0) when narrower.
"""

RETAIL_VA = 0x004b6710
SYMBOL = '?RestoreRect@Overlay@@QAEHPBUOverlayRect@@@Z'
SOURCE = 'src/reconstructed/Overlay.cpp'
PROBES = {0x004b673c: 'whole width', 0x004b6762: 'narrower', 0x004b67ca: 'block copy',
          0x004b6825: 'row copy', 0x004b684c: 'unlock', 0x004b6871: 'lock failed'}


def cases(rng, n):
    for _ in range(n):
        width = rng.choice([1, 8, 16, 33, 64, 128])
        rows = rng.choice([1, 8, 16, 40])
        whole = rng.random() < 0.35
        left = 0 if whole else rng.randrange(width)
        right = width if whole else rng.randint(left, width)
        whole = right - left == width
        top = rng.randrange(rows)
        # Inverted rectangles only on the row-by-row path: there the loop does not run, while
        # a whole-width one hands memcpy a negative (near 4 GB) count no caller passes.
        bottom = rng.choice([rng.randint(top, rows), rng.randint(top, rows), top] +
                            ([] if whole else [top - 1, top - 5]))
        yield dict(seed=rng.getrandbits(32), width=width, rows=rows, rect=(left, top, right, bottom),
                   format=rng.choice([8, 0x22b, 0x235, 1555, 4444, 565, 8888]),
                   pads=(rng.choice([0, 0, 4, 12]), rng.choice([0, 0, 8, 2])),
                   fail=rng.choice([None] * 8 + ['source', 'bits']))


def setup(ctx, c):
    import random
    r = random.Random(c['seed'])

    def texture(name, pad):
        tex = ctx.alloc(0x40, fill=0x3c)
        pitch = c['width'] * 4 + pad
        # Retail offsets both buffers by top * the backing pitch, so each spans the larger one.
        size = (c['width'] * 4 + max(c['pads'])) * (c['rows'] + 2)
        buf = ctx.alloc(size, bytes(r.getrandbits(8) for _ in range(size)))

        def lock(cx, ecx, a):
            if c['fail'] == name:
                return 0
            cx.pack(a[1], 'i', pitch)
            return buf
        slots = [ctx.stub('%s slot %d' % (name, k)) for k in range(16)]
        slots[13] = ctx.stub('%s::LockSurface' % name, pop=12, ret=lock)
        slots[14] = ctx.stub('%s::UnlockSurface' % name, pop=4)
        ctx.pack(tex, 'I', ctx.vtable(slots))
        ctx.pack(tex + 0x14, 'II', c['width'], c['rows'])
        ctx.pack(tex + 0x20, 'I', c['format'])
        return tex

    overlay = ctx.alloc(0x60, fill=0x0e)
    ctx.pack(overlay + 0x2c, 'II', texture('bits', c['pads'][0]), texture('source', c['pads'][1]))
    rect = ctx.alloc(0x10)
    ctx.pack(rect, '4i', *c['rect'])
    return dict(ecx=overlay, args=[rect])
