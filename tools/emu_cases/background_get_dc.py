"""BackgroundImage::GetDc 0x004049d0 (tools/emu_diff.py case).

Hands out a DC for drawing `rect` (gameui.cpp's BeginControlDraw 0x0046ed70 loops on it):
with a clean draw the back buffer's, after setting the region's rectangle; with a dirty draw
and no off-screen copy the back buffer's; with the copy current either the copy and back
buffer in turn while `*frames` is nonzero, or, once the frames are used up, the next dirty
region (set in the target's current frame) that overlaps `rect`, alternating between the
back buffer and the copy, with the overlap returned in `clip` and `more` set. It keeps the
surface whose DC it holds and releases it before getting another surface's DC. The linked
body is src/reconstructed/BackgroundImage.cpp's (docs/BACKGROUND_DC.md).

Offsets from retail: +0x18 render target (+0x0c/+0x10 width/height, +0x14 frame modulus,
+0x18 frame index, +0x1c frame count, +0x48 back buffer), +0x3c off-screen copy, +0x40
copyValid, +0x48 region capacity, +0x50 region table (0x40 bytes a region: frame rectangles
at +0x04, the pending frame +0x34, the last frame count +0x38), +0x60 copyDcNext, +0x64
lastDcRegion, +0x68 lastDcRegionCopied, +0x6c held surface, +0x70 held DC. The region loop
keeps its index and clip rectangle in retail globals 0x005777a0/0x005777a8, compared as
writes.

The BackgroundImage callees (SetRegionRect 0x00404240, ReleaseDc 0x00404c80 and
MarkRegionPending 0x00404cb0) are leaves and run natively. Modelled: the surfaces' COM
GetDC (+0x44, stores a per-surface DC) and ReleaseDC (+0x68), both __stdcall, logged.
New in the 2026-11-29 far-miss triage (docs/FAR_MISS_TRIAGE.md).
"""
RETAIL_VA = 0x004049d0
SYMBOL = '?GetDc@BackgroundImage@@QAEHPAPAXPAUCameraRect@@HHPAH21@Z'
SOURCE = 'src/reconstructed/BackgroundImage.cpp'
PROBES = {0x00404a18: 'copy DC', 0x00404a31: 'frame back buffer', 0x00404b4d: 'region back buffer',
          0x00404b60: 'region copy', 0x00404bb5: 'regions exhausted', 0x00404bc5: 'no copy',
          0x00404bf2: 'clean region rect', 0x00404c25: 'switch held surface', 0x00404c4d: 'first hold',
          0x00404c5a: 'same surface', 0x00404c6e: 'no surface'}


def cases(rng, n):
    for _ in range(n):
        capacity = rng.choice([0, 1, 2, 3, 5, 8])
        yield dict(
            seed=rng.getrandbits(32), capacity=capacity, dirty=rng.random() < 0.75,
            copy_valid=rng.random() < 0.75, frames=rng.choice([0, 0, 1, 2]),
            copy_next=rng.choice([0, 1]), last_region=rng.choice([-1, 0, 1, 2, rng.randrange(-1, 8)]),
            last_copied=rng.choice([0, 1]), held=rng.choice(['none', 'none', 'back', 'copy', 'other']),
            index=rng.choice([-1, -1] + list(range(capacity))), frame_index=rng.randrange(3),
            live=rng.choice([0.3, 0.7, 1.0]), overlap=rng.choice([0.3, 0.7, 1.0]))


def setup(ctx, c):
    r = ctx.rng
    dcs = {}

    def get_dc(cx, ecx, args):
        cx.pack(args[1], 'I', dcs[args[0]])
        return 0
    get, release = ctx.stub('GetDC', pop=8, ret=get_dc), ctx.stub('ReleaseDC', pop=8, ret=0)
    entries = [ctx.stub('IDirectDrawSurface7 slot %d' % k, pop=4) for k in range(0x30)]
    entries[0x44 // 4], entries[0x68 // 4] = get, release
    vt = ctx.vtable(entries)

    def surface(dc):
        s = ctx.alloc(0x10)
        ctx.pack(s, 'I', vt)
        dcs[s] = dc
        return s
    back, copy, other = surface(0x0dc0b000), surface(0x0dc0c000), surface(0x0dc0d000)

    count = r.randrange(1, 1000)
    target = ctx.alloc(0x60, bytes(r.getrandbits(8) for _ in range(0x60)))
    ctx.pack(target + 0x0c, '5i', r.choice([320, 640, 200]), r.choice([240, 480, 150]),
             r.randrange(0, 3), c['frame_index'], count)
    ctx.pack(target + 0x48, 'I', back)

    def rect(lo, hi):
        a, b = sorted((r.randrange(lo, hi), r.randrange(lo, hi)))
        return a, b

    def box():
        (left, right), (top, bottom) = rect(-20, 700), rect(-20, 500)
        return left, top, right, bottom
    table = ctx.alloc(0x40 * max(c['capacity'], 1), bytes(r.getrandbits(8) for _ in range(0x40 * max(c['capacity'], 1))))
    draw = box()
    for i in range(c['capacity']):
        at = table + 0x40 * i
        ctx.pack(at, 'i', r.choice([0, 1, 2, 3]))
        for f in range(3):
            if r.random() < c['overlap']:
                # around `draw`, usually overlapping it
                left, top, right, bottom = draw
                ctx.pack(at + 4 + 16 * f, '4i', left + r.randrange(-40, 40), top + r.randrange(-40, 40),
                         right + r.randrange(-40, 40), bottom + r.randrange(-40, 40))
            else:
                ctx.pack(at + 4 + 16 * f, '4i', *box())
        ctx.pack(at + 0x38, 'i', count if r.random() < c['live'] else count - r.randrange(1, 3))

    this = ctx.alloc(0x80, bytes(r.getrandbits(8) for _ in range(0x80)))
    ctx.pack(this + 0x18, 'I', target)
    ctx.pack(this + 0x3c, '2I', copy, int(c['copy_valid']))
    ctx.pack(this + 0x48, 'i', c['capacity'])
    ctx.pack(this + 0x50, 'I', table)
    ctx.pack(this + 0x60, '3i', c['copy_next'], c['last_region'], c['last_copied'])
    held = {'none': 0, 'back': back, 'copy': copy, 'other': other}[c['held']]
    ctx.pack(this + 0x6c, '2I', held, dcs.get(held, 0))

    out_dc = ctx.alloc(4, fill=0x5d)
    rect_at = ctx.alloc(16)
    ctx.pack(rect_at, '4i', *draw)
    frames = ctx.alloc(4)
    ctx.pack(frames, 'i', c['frames'])
    more = ctx.alloc(4, fill=0x6e)
    clip = ctx.alloc(16, fill=0x7c)
    return dict(ecx=this, args=[out_dc, rect_at, c['index'], int(c['dirty']), frames, more, clip], ret_eax=True)
