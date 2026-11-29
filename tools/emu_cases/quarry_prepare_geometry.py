"""BaseQuarryEvent::PrepareGeometry 0x004e14a0 (tools/emu_diff.py case).

The quarry event's "Atmosphere" debug page (slot 12, shared by NationalRace): after the base
GameObject::PrepareGeometry, with the track game's test key and debug overlay it opens its
page, and while that page is shown reads DIK_UP/DIK_DOWN (controlInterface slot 3, debug
modifier); either key steps the selected row (0x00689bbc: visibility, haziness, fog R/G/B,
sun R/G/B, ambient R/G/B) within its range, writes the fog parameters back
(Fog::SetParameters 0x004627a0), the sun and ambient colours (Light::SetColor 0x0049e020)
and tells the ecosystem (0x0045a9a0). It then titles the page with the fog kind and prints
the fog and light figures (DebugOverlay Title 0x00447fa0 / Print 0x00447f40) and highlights
the row (0x00448000). The linked body is src/reconstructed/QuarryStuntEvent.cpp's.

Offsets from retail: this +0x48 ecosystem, +0x80 sun light, +0x84 ambient light, +0x88 fog;
light +0x34..+0x40 r, g, b, a (PackedColor 0x0049dfd0), +0xa8 the packed colour SetColor
compares, +0x9c/+0xa4 its listeners (null here); fog +0x2c colour, +0x38 visibility, +0x40
haziness, +0x44 kind, +0x18 the object SetParameters stores the colour in; game +0x14
controlInterface, +0x38 debug overlay, +0x2d4 bit 2 test key; s_DebugPage 0x00572150.

Native: GameObject::PrepareGeometry (no children: +0x20 bit 12 clear or +0x10 null),
PackedColor, SetColor, SetParameters, Title, Print (vsprintf, _cfltcvt_tab filled as
_cfltcvt_init does) and SetRowHighlight. Modelled: IsDeviceButtonDown (__thiscall, 4 args,
random 0/1) and the ecosystem's LightingChanged (logged). Not covered: a fog of another kind
leaves the atmosphere text unset, so Title reads uninitialised stack in both builds.
New in the 2026-11-29 far-miss triage (docs/FAR_MISS_TRIAGE.md).
"""
import struct

RETAIL_VA = 0x004e14a0
SYMBOL = '?PrepareGeometry@BaseQuarryEvent@@UAEHXZ'
SOURCE = 'src/reconstructed/QuarryStuntEvent.cpp'
TRACK_GAME, DEBUG_PAGE, DEBUG_ROW, CFLTCVT_TAB = 0x0056e26c, 0x00572150, 0x00689bbc, 0x00575e80
BINDINGS = {'_s_DebugPage': DEBUG_PAGE, '_s_DebugRow': DEBUG_ROW}
PROBES = {0x004e14d3: 'new page', 0x004e153a: 'no key', 0x004e1584: 'no fog', 0x004e15d2: 'visibility clamp 1',
          0x004e1606: 'visibility clamp 0', 0x004e1636: 'haziness clamp 0', 0x004e1677: 'fog R', 0x004e1724: 'sun R', 0x004e17e3: 'ambient R',
          0x004e1847: 'ambient B', 0x004e186f: 'row done', 0x004e1886: 'set fog', 0x004e18af: 'ecosystem',
          0x004e18c8: 'table fog', 0x004e18da: 'vertex fog', 0x004e18ec: 'range fog', 0x004e18f7: 'no fog text',
          0x004e1b4a: 'return'}


def cases(rng, n):
    for _ in range(n):
        yield dict(
            seed=rng.getrandbits(32), test_key=rng.random() < 0.9, overlay=rng.random() < 0.9,
            page=rng.choice([-1, -1, 0, 3]), shown=rng.random() < 0.85, row=rng.choice([0, 0, 0, 1, 1, 1] + list(range(11)) + [11, 40]),
            up=rng.random() < 0.45, down=rng.random() < 0.45, fog=rng.random() < 0.8,
            kind=rng.choice([0x100, 0x80, 0x10000]), eco=rng.random() < 0.6,
            edge=rng.random() < 0.5, children=rng.random() < 0.3)


def setup(ctx, c):
    r = ctx.rng
    ctx.write(CFLTCVT_TAB, struct.pack('<6I', 0x0053874d, 0x005383f7, 0x0053845d, 0x0053839d, 0x00538445,
                                       0x0053874d))
    keys = {0xd0: int(c['down']), 0xc8: int(c['up'])}
    button = ctx.stub('IsDeviceButtonDown', pop=16, nargs=4, ret=lambda cx, ecx, args: keys.get(args[0], 0))
    control = ctx.alloc(0x10)
    ctx.pack(control, 'I', ctx.vtable([ctx.stub('ControlInterface slot %d' % k, pop=4) for k in range(3)] + [button]))
    ctx.stub_at(0x0045a9a0, 'EcoSystem::LightingChanged', pop=0)

    def unit():
        if c['edge']:
            return r.choice([0.0, 0.02, 0.97, 1.0, r.random()])
        return r.random()

    def light():
        at = ctx.alloc(0xb0, bytes(r.getrandbits(8) for _ in range(0xb0)))
        ctx.pack(at + 0x34, '4f', unit(), unit(), unit(), unit())
        ctx.pack(at + 0x9c, 'I', 0)
        ctx.pack(at + 0xa4, 'I', 0)
        ctx.pack(at + 0xa8, 'I', r.getrandbits(32))
        return at

    this = ctx.alloc(0x100, bytes(r.getrandbits(8) for _ in range(0x100)))
    flags = r.getrandbits(32)
    ctx.pack(this + 0x20, 'I', flags | 0x1000 if c['children'] else flags & ~0x1000)
    ctx.pack(this + 0x10, 'I', 0)
    ctx.pack(this + 0x48, 'I', ctx.alloc(0x10) if c['eco'] else 0)
    ctx.pack(this + 0x80, '2I', light(), light())
    if c['fog']:
        fog = ctx.alloc(0x60, bytes(r.getrandbits(8) for _ in range(0x60)))
        ctx.pack(fog + 0x18, 'I', ctx.alloc(0x40))
        ctx.pack(fog + 0x2c, 'I', r.choice([0, 0xffffff, 0x00ff00, r.getrandbits(24), r.getrandbits(32)]))
        ctx.pack(fog + 0x38, 'f', unit())
        ctx.pack(fog + 0x40, 'f', unit())
        ctx.pack(fog + 0x44, 'I', c['kind'])
        ctx.pack(fog + 0x3c, 'f', r.uniform(0, 500))
        ctx.pack(fog + 0x50, '3f', r.uniform(0, 1000), r.uniform(0, 100), r.uniform(0, 100))
        ctx.pack(this + 0x88, 'I', fog)
    else:
        ctx.pack(this + 0x88, 'I', 0)

    game = ctx.alloc(0x400, fill=0x47)
    ctx.pack(TRACK_GAME, 'I', game)
    ctx.pack(game + 0x2d4, 'I', 4 if c['test_key'] else 0xfffffffb)
    ctx.pack(game + 0x14, 'I', control)
    if c['overlay']:
        overlay = ctx.alloc(0x2700)
        ctx.pack(overlay + 0x24, 'I', 0x100)                 # +0x25 bit 0: enabled
        page = 2 if c['page'] < 0 else c['page']             # NewPage hands out +0x26c0 (2)
        ctx.pack(overlay + 0x26c0, '3i', 2, page if c['shown'] else page + 1, 64)
        ctx.pack(game + 0x38, 'I', overlay)
    else:
        ctx.pack(game + 0x38, 'I', 0)
    ctx.pack(DEBUG_PAGE, 'i', c['page'])
    ctx.pack(DEBUG_ROW, 'i', c['row'])
    return dict(ecx=this, args=[], ret_eax=True)
