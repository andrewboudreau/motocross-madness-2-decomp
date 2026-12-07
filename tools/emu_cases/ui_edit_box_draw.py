"""UIEditBox::Draw 0x004738a0, UIEditBox slot 40 (tools/emu_diff.py case, call-record/replay mode).

Draws the edit box's image (through the dialog background's DrawImage 0x00404480, or the
render context's Blit, slot 3, when the dialog has no background), then loops over
BeginControlDraw 0x0046ed70 / EndControlDraw 0x0046eeb0 while it reports more to draw:
places the text by the alignment flags, draws it (DrawAlignedText 0x0046f550), and for the
focused control frames the caret (FrameRect, GetStockObject) and, when the game's freeze-frame
index is set, moves the IME composition window (ImmGetContext, ImmGetOpenStatus,
ImmSetCompositionWindow, ImmReleaseContext through their thunks 0x00533064..0x00533076).
Last it restores the redraw count and either requests a redraw (slot 50) or sets needsRedraw.
The linked body is src/reconstructed/gameui.cpp's.

Offsets from retail: owner dialog +0xb8 (background +0x110, GUI user +0x34 whose focus
control is +0x1d4, screen-area left +0x160, font height +0xdc), render context +0x18,
screen area +0x2c, visible area +0x4c, control text +0xc0 (its length +0xd0), text align
+0xd8, margins +0xe8/+0xec, font height +0x160, region +0x1b8, redraw count +0x1bc,
needsRedraw +0x1c0, texture +0x1cc (colour key +0x30), text width +0x1fc, scroll +0x200,
brush +0x20c, caret rectangle +0x214. GetWidth is slot 61. g_TrackGame 0x0056e26c: display
+0xc (freeze-frame index +0x6c), window +0x31c.

Callees are replayed. Modelled: GetWidth (case-chosen widths), DrawImage (writes the
redraw count through its pointer argument), BeginControlDraw (case-chosen result, a fake
DC and `more` set for the first passes only, so the loop ends). New in the 2026-11-29 far-miss
triage (docs/FAR_MISS_TRIAGE.md).
"""
RETAIL_VA = 0x004738a0
SYMBOL = '?Draw@UIEditBox@@UAEHXZ'
SOURCE = 'src/reconstructed/gameui.cpp'
TRACK_GAME = 0x0056e26c
DRAW_IMAGE, BEGIN_DRAW = 0x00404480, 0x0046ed70
PROBES = {0x00473940: 'blit', 0x004739a7: 'centre, too wide', 0x00473b2a: 'caret',
          0x00473bc9: 'ime', 0x00473c5a: 'unfocused'}


def _st(ctx):
    return ctx.data['case']


def _draw_image(ctx, rec):
    ctx.pack(rec.args[6], 'i', rec.rng.choice([-1, 0, 1, 3, rec.rng.randrange(-5, 50)]))


def _begin_result(ctx, rec):
    c = _st(ctx)
    return 0 if rec.occurrence in c['begin_fail'] else 1


def _begin_effect(ctx, rec):
    c = _st(ctx)
    ctx.pack(rec.args[0], 'I', 0x0dc00000 + rec.occurrence)
    ctx.pack(rec.args[2], 'i', 1 if rec.occurrence < c['passes'] - 1 else 0)


# Win32 and IME imports: (import slot, retail thunk or None, stdcall argument count).
IMPORTS = {'FrameRect': (0x005502ec, None, 3), 'GetStockObject': (0x0055005c, None, 1),
           'ImmGetContext': (0x005500ac, 0x00533076, 1), 'ImmGetOpenStatus': (0x00550090, 0x00533070, 1),
           'ImmSetCompositionWindow': (0x005500b0, 0x0053306a, 2),
           'ImmReleaseContext': (0x00550094, 0x00533064, 2)}
_returns, _pops, _args, _ecx = {BEGIN_DRAW: _begin_result}, {}, {}, {}
for _slot, _thunk, _n in IMPORTS.values():
    for _k in [('iat', _slot)] + ([_thunk] if _thunk else []):
        _returns[_k] = 'int'
        _pops[_k] = 4 * _n
        _args[_k] = _n
        _ecx[_k] = False
REPLAY = dict(returns=_returns, pops=_pops, args=_args, ecx=_ecx,
              effects={DRAW_IMAGE: _draw_image, BEGIN_DRAW: _begin_effect})


def cases(rng, n):
    for _ in range(n):
        width = rng.choice([0, 1, 40, 199, rng.randrange(0, 600)])
        yield dict(
            seed=rng.getrandbits(32),
            widths=[width, rng.choice([width, width + 1, rng.randrange(0, 600)])],
            text=rng.random() < 0.85, texture=rng.random() < 0.8, colour_key=rng.choice([0, 1, 0x100]),
            background=rng.random() < 0.6, align=rng.choice([0, 1, 2, 4, 8, 0x10, 0x20, 0x12, 0x24,
                                                              rng.randrange(0x40)]),
            text_width=rng.choice([0, 30, 200, rng.randrange(0, 700)]),
            font_height=rng.choice([0, 12, 16]), dialog_font=rng.choice([10, 14]),
            length=rng.choice([0, 5]), focused=rng.random() < 0.6, brush=rng.choice([0, 0x0b0b0000]),
            freeze=rng.choice([0, 1]), passes=rng.choice([1, 1, 2, 3]),
            begin_fail=set(rng.sample(range(3), rng.choice([0, 0, 0, 1]))),
            redraw=rng.choice([-1, 0, 2, 7]))


def setup(ctx, c):
    r = ctx.rng
    ctx.data['case'] = c
    widths = list(c['widths'])

    def get_width(cx, rec):
        return widths[min(rec.occurrence, len(widths) - 1)] & 0xffffffff
    vt = ctx.fake_vtable('UIEditBox', 64, returns={61: get_width})
    render = ctx.alloc(0x20)
    ctx.pack(render, 'I', ctx.fake_vtable('RenderTarget', 8, pops={3: 16}))

    game = ctx.alloc(0x400, fill=0x47)
    display = ctx.alloc(0x100, fill=0x44)
    ctx.pack(game + 0xc, 'I', display)
    ctx.pack(display + 0x6c, 'i', c['freeze'])
    ctx.pack(game + 0x31c, 'I', 0x00a0b0c0)
    ctx.pack(TRACK_GAME, 'I', game)

    this = ctx.alloc(0x240, bytes(r.getrandbits(8) for _ in range(0x240)))
    dialog = ctx.alloc(0x200, fill=0x64)
    user = ctx.alloc(0x200, fill=0x75)
    ctx.pack(dialog + 0x34, 'I', user)
    ctx.pack(user + 0x1d4, 'I', this if c['focused'] else this + 0x40)
    ctx.pack(dialog + 0x110, 'I', ctx.alloc(0x40, fill=0x62) if c['background'] else 0)
    ctx.pack(dialog + 0x160, 'i', r.randrange(0, 300))
    ctx.pack(dialog + 0xdc, 'i', c['dialog_font'])

    ctx.pack(this, 'I', vt)
    ctx.pack(this + 0x18, 'I', render)
    left, top = r.randrange(0, 400), r.randrange(0, 300)
    ctx.pack(this + 0x2c, '4i', left, top, left + r.randrange(1, 300), top + r.randrange(1, 60))
    ctx.pack(this + 0xb8, 'I', dialog)
    ctx.pack(this + 0xc0, 'I', ctx.alloc(16, b'hello\0') if c['text'] else 0)
    ctx.pack(this + 0xd0, 'i', c['length'])
    ctx.pack(this + 0xd8, 'I', c['align'])
    ctx.pack(this + 0xe8, '2i', r.randrange(-3, 8), r.randrange(-3, 8))
    ctx.pack(this + 0x160, 'i', c['font_height'])
    ctx.pack(this + 0x1bc, 'i', c['redraw'])
    if c['texture']:
        texture = ctx.alloc(0x40, fill=0x74)
        ctx.pack(texture + 0x30, 'I', c['colour_key'])
        ctx.pack(this + 0x1cc, 'I', texture)
    else:
        ctx.pack(this + 0x1cc, 'I', 0)
    ctx.pack(this + 0x1fc, 'i', c['text_width'])
    ctx.pack(this + 0x20c, 'I', c['brush'])
    return dict(ecx=this, args=[], ret_eax=True)
