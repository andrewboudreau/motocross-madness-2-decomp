"""UIEditBox::OnChar 0x00474150, slot 20, the edit box's WM_CHAR handler (tools/emu_diff.py case).

The linked body is in src/reconstructed/gameui.cpp (1018/1044: Backspace and Enter use another
scratch register). Offsets from the retail body (tier 1): edit box +0x74 event code, +0xb8 owner
dialog (+0x18 render context, its +0x48 the DirectDraw surface; +0x34 GUI user, its +0x1d4 the
focus control; +0xd8 dialog font), +0xbc owner GUI (+0x34c sound volume), +0xc0 text, +0xd0
text length, +0xe0 text extent, +0x128 font, +0x1bc redraw frames, +0x1ec cursor, +0x1f0
capacity, +0x1fc cursor x, +0x204/+0x208 click and full sounds, +0x228 lead byte pending,
+0x22c drop trail byte.

Stubs: UIControl::OnChar 0x00472320 (handled or not), Sound::SetVolume 0x004bcbe0 and
PlayWithOptions 0x004bc6b0, FilterCharacter 0x00473fc0 (rejects some characters), the
dialog's HandleEvent (slot 29, logs the event's code/name/kind/dialog/gui/control and
handles the Enter event on request), RequestRedraw (slot 50), the surface's GetDC (slot 17,
fails on request) and ReleaseDC (slot 26), and the IAT entries CharPrevA (one byte back, or
NULL on request), IsDBCSLeadByte (0x81..0x9f and 0xe0..0xfc lead), SelectObject and
GetTextExtentPoint32A (7 pixels a character). memmove (0x00536d00) and GetName
(0x00470df0) run as retail code. Character arguments are logged by their low byte, the
only part a BYTE/char parameter reads (retail pushes the raw dword or a byte load's eax).

Characters: Backspace, Tab, Escape, Enter, printable, DBCS lead and trail bytes, with the
text empty, full (capacity - 1 and - 2) or in between, the cursor anywhere in it.
"""
import struct

RETAIL_VA = 0x00474150
SYMBOL = '?OnChar@UIEditBox@@UAEHH@Z'
SOURCE = 'src/reconstructed/gameui.cpp'
CHARPREV, ISLEAD, SELECTOBJ, EXTENT = 0x005502f0, 0x005501bc, 0x00550078, 0x00550084
BINDINGS = {'__imp__CharPrevA@8': CHARPREV, '__imp__IsDBCSLeadByte@4': ISLEAD,
            '__imp__SelectObject@8': SELECTOBJ, '__imp__GetTextExtentPoint32A@16': EXTENT}
PROBES = {0x004741cf: 'backspace', 0x0047421f: 'backspace lead', 0x0047425b: 'backspace single',
          0x00474290: 'enter', 0x004742d8: 'enter handled', 0x004742e6: 'default',
          0x0047431a: 'filtered', 0x00474332: 'lead byte room', 0x00474374: 'drop trail',
          0x00474388: 'full sound', 0x004744f2: 'insert', 0x004743dc: 'measure text'}


def is_lead(b):
    return 0x81 <= b <= 0x9f or 0xe0 <= b <= 0xfc


def cases(rng, n):
    for _ in range(n):
        capacity = rng.choice([4, 8, 16, 32, 64])
        length = rng.choice([0, 1, capacity - 1, capacity - 2, capacity - 3, rng.randrange(capacity)])
        length = max(0, min(length, capacity - 1))
        ch = rng.choice([8, 8, 8, 9, 0x1b, 0xd, 0xd, 0xa, 0x1a, 0x20, rng.randrange(0x20, 0x7f),
                         rng.randrange(0x20, 0x7f), rng.choice([0x81, 0x9f, 0xe0, 0x8a]), rng.randrange(0xa0, 0x100),
                         rng.randrange(0x100)])
        yield dict(
            seed=rng.getrandbits(32), ch=ch | rng.choice([0, 0, 0, 0x100, 0xffffff00 if ch & 0x80 else 0]),
            capacity=capacity, length=length, cursor=rng.randrange(length + 1),
            text=[rng.choice([rng.randrange(0x20, 0x7f), rng.randrange(0x20, 0x7f), rng.choice([0x81, 0xe5])])
                  for _ in range(length)],
            base_handled=rng.random() < 0.1, focused=rng.random() < 0.9,
            click=rng.random() < 0.7, full=rng.random() < 0.7,
            lead_pending=rng.choice([0, 0, 1]), drop_trail=rng.choice([0, 0, 1]),
            charprev_null=rng.random() < 0.05, reject=rng.random() < 0.2,
            enter_handled=rng.random() < 0.5, getdc_fail=rng.random() < 0.1,
            font=rng.choice([0, 0x1234]), redraw=rng.randrange(5), event_code=rng.randrange(1000))


def setup(ctx, c):
    import random
    r = random.Random(c['seed'])

    def base_on_char(cx, ecx, a):
        cx.note('UIControl::OnChar', ecx, a[0] & 0xff)
        return 1 if c['base_handled'] else 0

    def filter_char(cx, ecx, a):
        cx.note('FilterCharacter', ecx, a[0] & 0xff)
        return 0 if c['reject'] else a[0] & 0xff

    def char_prev(cx, ecx, a):
        cx.note('CharPrevA', a[0], a[1])
        return 0 if c['charprev_null'] else max(a[0], a[1] - 1)

    def is_dbcs_lead(cx, ecx, a):
        cx.note('IsDBCSLeadByte', a[0] & 0xff)
        return 1 if is_lead(a[0] & 0xff) else 0

    def extent(cx, ecx, a):
        count = a[2] - (1 << 32) if a[2] & 0x80000000 else a[2]
        cx.note('GetTextExtentPoint32A', a[0], cx.read(a[1], count).hex() if 0 <= count < 0x100 else a[1], count)
        cx.pack(a[3], 'ii', 7 * count, 12)
        return 1

    def handle_event(cx, ecx, a):
        code, name, kind, dialog, gui, control = cx.unpack(a[0], '6I')
        cx.note('HandleEvent', ecx, code, name, kind, dialog, gui, control)
        if kind == 10 and c['enter_handled']:
            cx.pack(a[0] + 0x20, 'i', 1)
        return 0

    def get_dc(cx, ecx, a):
        if c['getdc_fail']:
            return 0x88760000
        cx.pack(a[1], 'I', 0xdc000001)
        return 0

    ctx.stub_at(0x00472320, 'UIControl::OnChar', pop=4, log=False, ret=base_on_char)
    ctx.stub_at(0x004bcbe0, 'Sound::SetVolume', pop=8)
    ctx.stub_at(0x004bc6b0, 'Sound::PlayWithOptions', pop=12)
    ctx.stub_at(0x00473fc0, 'UIEditBox::FilterCharacter', pop=4, log=False, ret=filter_char)
    ctx.pack(CHARPREV, 'I', ctx.stub('CharPrevA', pop=8, log=False, ret=char_prev))
    ctx.pack(ISLEAD, 'I', ctx.stub('IsDBCSLeadByte', pop=4, log=False, ret=is_dbcs_lead))
    ctx.pack(SELECTOBJ, 'I', ctx.stub('SelectObject', pop=8, ret=lambda cx, e, a: 0x0b000000 + (a[1] & 0xffff)))
    ctx.pack(EXTENT, 'I', ctx.stub('GetTextExtentPoint32A', pop=16, log=False, ret=extent))

    surface_slots = [ctx.stub('surface slot %d' % k, pop=4) for k in range(27)]
    surface_slots[17] = ctx.stub('Surface::GetDC', pop=8, ret=get_dc)
    surface_slots[26] = ctx.stub('Surface::ReleaseDC', pop=8)
    surface = ctx.alloc(0x10)
    ctx.pack(surface, 'I', ctx.vtable(surface_slots))
    render = ctx.alloc(0x60, fill=0x33)
    ctx.pack(render + 0x48, 'I', surface)

    box = ctx.alloc(0x240, bytes(r.getrandbits(8) for _ in range(0x240)))
    dialog_slots = [ctx.stub('dialog slot %d' % k) for k in range(40)]
    dialog_slots[29] = ctx.stub('UIDialog::HandleEvent', pop=4, log=False, ret=handle_event)
    dialog = ctx.alloc(0x100, fill=0x44)
    ctx.pack(dialog, 'I', ctx.vtable(dialog_slots))
    ctx.pack(dialog + 0x18, 'I', render)
    user = ctx.alloc(0x200, fill=0x55)
    ctx.pack(user + 0x1d4, 'I', box if c['focused'] else box + 4)
    ctx.pack(dialog + 0x34, 'I', user)
    ctx.pack(dialog + 0xd8, 'I', 0xf0f0)
    gui = ctx.alloc(0x400, fill=0x66)
    ctx.pack(gui + 0x34c, 'i', r.randrange(-10000, 1))

    box_slots = [ctx.stub('UIEditBox slot %d' % k) for k in range(60)]
    box_slots[50] = ctx.stub('UIEditBox::RequestRedraw')
    ctx.pack(box, 'I', ctx.vtable(box_slots))
    ctx.pack(box + 0x74, 'i', c['event_code'])
    ctx.pack(box + 0xb8, 'II', dialog, gui)
    text = ctx.alloc(c['capacity'] + 8, fill=0x7a)
    ctx.write(text, bytes(c['text']) + b'\0')
    ctx.pack(box + 0xc0, 'I', text)
    ctx.pack(box + 0xd0, 'i', c['length'])
    ctx.pack(box + 0x128, 'I', c['font'])
    ctx.pack(box + 0x1bc, 'i', c['redraw'])
    ctx.pack(box + 0x1ec, 'ii', c['cursor'], c['capacity'])
    ctx.pack(box + 0x204, 'II', ctx.alloc(0x40) if c['click'] else 0, ctx.alloc(0x40) if c['full'] else 0)
    ctx.pack(box + 0x228, 'ii', c['lead_pending'], c['drop_trail'])
    return dict(ecx=box, args=[c['ch']])
