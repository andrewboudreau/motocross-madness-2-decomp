"""UIListBox::ButtonDown 0x00477e90, slot 55 (also UIDDLListBox's), mouse selection of a row
(tools/emu_diff.py case).

The linked body is in src/reconstructed/gameui.cpp (320/342: &rect is formed before the point
loads). Offsets from the retail body (tier 1): list box +0x2c screen rectangle, +0xb8 owner
dialog (+0x34 GUI user, its +0x1d8 the hover control), +0x1f0 first visible row, +0x200
visible row count, +0x214 row table (0x38-byte rows, flags +0x04 bit 0 disabled), +0x224
selectable, +0x228 horizontal drag allowed, +0x22c drag start x.

Stubs: GetRowHeight 0x004769a0 (per-row heights, zero included), SelectRow 0x00476a60,
ReportClick (slot 66; sets *found on request), UIControl::ButtonDown 0x004721b0 and PtInRect
through its import slot 0x005502d4 (evaluated in Python on the rectangle it is handed, which
it notes). Points fall in a row, between rows, above and below the list; buttons 0 and 1
(the drag start) and 2; the hover control is and is not this box.
"""
import struct

RETAIL_VA = 0x00477e90
SYMBOL = '?ButtonDown@UIListBox@@UAEHHH@Z'
SOURCE = 'src/reconstructed/gameui.cpp'
PTINRECT_IAT = 0x005502d4
BINDINGS = {'__imp__PtInRect@12': PTINRECT_IAT}
PROBES = {0x00477ec5: 'left button', 0x00477f0b: 'row loop', 0x00477f40: 'hit row', 0x00477f55: 'next row top',
          0x00477f79: 'select row', 0x00477f99: 'reported', 0x00477fb6: 'drag start', 0x00477fd0: 'base call'}


def cases(rng, n):
    for _ in range(n):
        rows = rng.choice([0, rng.randrange(1, 12), rng.randrange(1, 12), rng.randrange(1, 12)])
        first = rng.randrange(0, rows + 1) if rows else 0
        visible = rng.choice([0, 1, rng.randrange(1, 8), rows - first, rows - first])
        heights = [rng.choice([0, 10, 12, rng.randrange(1, 30)]) for _ in range(rows + 16)]
        left, top = rng.randrange(0, 600), rng.randrange(0, 400)
        width = rng.randrange(20, 200)
        span = sum(heights[first:first + max(visible, 0)])
        py = rng.choice([top + rng.randrange(max(span, 1)), top + rng.randrange(max(span, 1)), top - 1, top + span,
                         top + span + 5, top])
        px = rng.choice([left + rng.randrange(width), left + rng.randrange(width), left - 1, left + width])
        yield dict(seed=rng.getrandbits(32), button=rng.choice([0, 0, 0, 1, 1, 2]), point=rng.random() < 0.95,
                   hover=rng.random() < 0.9, selectable=rng.choice([0, 1, 1, 1]), drag=rng.choice([0, 1]),
                   rect=(left, top, left + width, top + rng.randrange(0, 300)), xy=(px, py),
                   first=first, visible=visible, heights=heights,
                   flags=[rng.choice([0, 0, 0, 1, 2, 3]) for _ in range(rows + 16)],
                   report=rng.random() < 0.7, base=rng.randrange(3))


def setup(ctx, c):
    def pt_in_rect(cx, ecx, a):
        l, t, r, b = cx.unpack(a[0], '4i')
        x, y = struct.unpack('<ii', struct.pack('<II', a[1], a[2]))
        cx.note('PtInRect', l, t, r, b, x, y)
        return int(l <= x < r and t <= y < b)

    def row_height(cx, ecx, a):
        return c['heights'][a[0]] if a[0] < len(c['heights']) else 7

    def report(cx, ecx, a):
        if c['report']:
            cx.pack(a[0], 'i', 1)
        return 0

    ctx.pack(PTINRECT_IAT, 'I', ctx.stub('PtInRect', pop=12, log=False, ret=pt_in_rect))
    ctx.stub_at(0x004769a0, 'UIListBox::GetRowHeight', pop=4, ret=row_height)
    ctx.stub_at(0x00476a60, 'UIListBox::SelectRow', pop=4)
    ctx.stub_at(0x004721b0, 'UIControl::ButtonDown', pop=8, ret=c['base'])

    box = ctx.alloc(0x240, fill=0x5c)
    slots = [ctx.stub('UIListBox slot %d' % k) for k in range(70)]
    slots[66] = ctx.stub('UIListBox::ReportClick', pop=4, ret=report)
    ctx.pack(box, 'I', ctx.vtable(slots))
    ctx.pack(box + 0x2c, '4i', *c['rect'])
    dialog = ctx.alloc(0x100, fill=0x44)
    user = ctx.alloc(0x200, fill=0x55)
    ctx.pack(user + 0x1d8, 'I', box if c['hover'] else box + 8)
    ctx.pack(dialog + 0x34, 'I', user)
    ctx.pack(box + 0xb8, 'I', dialog)
    ctx.pack(box + 0x1f0, 'i', c['first'])
    ctx.pack(box + 0x200, 'i', c['visible'])
    table = ctx.alloc(0x38 * len(c['flags']), fill=0x77)
    for k, f in enumerate(c['flags']):
        ctx.pack(table + 0x38 * k + 4, 'B', f)
    ctx.pack(box + 0x214, 'I', table)
    ctx.pack(box + 0x224, 'iii', c['selectable'], c['drag'], 0x1111)
    point = 0
    if c['point']:
        point = ctx.alloc(8)
        ctx.pack(point, 'ii', *c['xy'])
    return dict(ecx=box, args=[c['button'], point])
