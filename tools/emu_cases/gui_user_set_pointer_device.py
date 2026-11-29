"""GUIUser::SetPointerDevice 0x00488120, binds a pointer device to a GUI user (tools/emu_diff.py case).

The linked body is in src/reconstructed/GUIManager.cpp (46/52: retail materialises
`device ? owner : 0` before the zero test). Offsets from the retail body (tier 1): user +0x2c
pointer device, device +0xc0 owner user. The device is null, unowned, owned by this user or
owned by another; the user's current device is anything.
"""

RETAIL_VA = 0x00488120
SYMBOL = '?SetPointerDevice@GUIUser@@QAEHPAVGUIInputDevice@@@Z'
SOURCE = 'src/reconstructed/GUIManager.cpp'
PROBES = {0x00488130: 'no device', 0x0048813a: 'owned by another', 0x0048813f: 'bind', 0x0048814c: 'bound'}


def cases(rng, n):
    for _ in range(n):
        yield dict(device=rng.choice(['null', 'free', 'free', 'mine', 'other']), current=rng.choice([0, 1, 2]))


def setup(ctx, c):
    user = ctx.alloc(0x40, fill=0x21)
    other = ctx.alloc(0x40, fill=0x22)
    device = 0
    if c['device'] != 'null':
        device = ctx.alloc(0x100, fill=0x23)
        ctx.pack(device + 0xc0, 'I', {'free': 0, 'mine': user, 'other': other}[c['device']])
    ctx.pack(user + 0x2c, 'I', [0, device, other][c['current']])
    return dict(ecx=user, args=[device])
