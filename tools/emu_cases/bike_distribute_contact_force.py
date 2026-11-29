"""Bike::DistributeContactForce 0x004060c0, slot 7 (also KrustyBike's) (tools/emu_diff.py case).

The linked body is in src/krusty2/vehicle/Bike.cpp (1677/1678: one SIB operand order in the
second contact loop). Offsets from the retail body (tier 1): Bike +0x570 contactTotal =
+0x1cc touchingPointCount + +0x4a8 wheelsInContact, +0x1d0 pointsTouching (byte), +0x12c/+0x130
collision point list and count, +0x18 centre of mass, +0x430 motionActive (byte), +0x640 steer
axis smoother (+0 value, +4 time constant, +8 blend factor), +0x13c step time, +0x508
controlInput.y, +0x5f0/+0x5f4 front/rear tire (+0xcc world position, +0xfc applied share,
+0x158 blend weight, +0x260 inContact, +0x294 rest load weight). Contact +0x14 position, +0x44
applied share, +0xa0 blend weight, +0xa4 active. The length helper's FastInvSqrt (0x00460c00)
and kVec3Zero (0x005778a8) run as retail's.

Contact lists hold 0..12 points with zero, one and several active (the single-contact early
return), some at the centre of mass (zero distance, and an all-zero total); wheel counts 0, 1
(front or rear in contact) and 2..3; step times on both sides of the time constant.
"""

RETAIL_VA = 0x004060c0
SYMBOL = '?DistributeContactForce@Bike@@UAEXPBUVec3@@@Z'
SOURCE = 'src/krusty2/vehicle/Bike.cpp'
PROBES = {0x0040611f: 'active contact distance', 0x004061a1: 'inactive contact', 0x004061d8: 'single contact',
          0x0040623d: 'weighted share', 0x0040629e: 'motion active', 0x004063ad: 'two wheels',
          0x00406602: 'front wheel only', 0x0040663f: 'rear wheel only', 0x004066a9: 'no wheels'}


def vec(rng, s):
    return [rng.uniform(-s, s) for _ in range(3)]


def cases(rng, n):
    for _ in range(n):
        com = vec(rng, 50)
        count = rng.choice([0, 1, 2, 3, 4, rng.randrange(13)])
        points = []
        for _ in range(count):
            pos = rng.choice([[c + d for c, d in zip(com, vec(rng, 2))], [c + d for c, d in zip(com, vec(rng, 2))],
                              list(com), [c + d for c, d in zip(com, [1.0, 0.0, 0.0])]])
            points.append(dict(active=rng.choice([0, 1, 1, 7]), pos=pos, junk=vec(rng, 9)))
        if count and rng.random() < 0.3:
            for p in points:
                p['active'] = 0
            rng.choice(points)['active'] = 1
        yield dict(
            seed=rng.randrange(1 << 30),
            touching=rng.choice([0, 0, 1, 0x40]), points=points, touch_count=rng.randrange(5),
            wheels=rng.choice([0, 1, 1, 2, 2, 3]), motion=rng.choice([0, 0, 0, 1]),
            com=com, force=vec(rng, rng.choice([1, 100, 5000])),
            step=rng.choice([1 / 60.0, 1 / 120.0, rng.uniform(0.001, 0.2)]),
            smoother=(rng.uniform(0, 1), rng.choice([1 / 60.0, rng.uniform(0.005, 0.3)]), rng.uniform(0, 1)),
            y=rng.choice([0.0, rng.uniform(-1, 1), 1.0, -1.0]),
            front=dict(pos=[c + d for c, d in zip(com, vec(rng, 1.5))], contact=rng.choice([0, 1]),
                       rest=rng.uniform(0, 1)),
            rear=dict(pos=rng.choice([[c + d for c, d in zip(com, vec(rng, 1.5))], list(com)]),
                      contact=rng.choice([0, 1]), rest=rng.uniform(0, 1)),
        )


def build_tire(ctx, r, t):
    p = ctx.alloc(0x300)
    ctx.write(p, bytes(r.randrange(256) for _ in range(0x300)))
    ctx.pack(p + 0xcc, '3f', *t['pos'])
    ctx.pack(p + 0x260, 'i', t['contact'])
    ctx.pack(p + 0x294, 'f', t['rest'])
    return p


def setup(ctx, c):
    import random
    r = random.Random(c['seed'])
    bike = ctx.alloc(0x800)
    ctx.write(bike, bytes(r.randrange(256) for _ in range(0x800)))
    ctx.pack(bike + 0x18, '3f', *c['com'])
    ctx.pack(bike + 0x1cc, 'iB', c['touch_count'], c['touching'])
    ctx.pack(bike + 0x4a8, 'i', c['wheels'])
    ctx.pack(bike + 0x430, 'B', c['motion'])
    ctx.pack(bike + 0x13c, 'f', c['step'])
    ctx.pack(bike + 0x504, 'ff', r.uniform(-1, 1), c['y'])
    smoother = ctx.alloc(0x10)
    ctx.pack(smoother, '3f', *c['smoother'])
    ctx.pack(bike + 0x640, 'I', smoother)
    ctx.pack(bike + 0x5f0, 'II', build_tire(ctx, r, c['front']), build_tire(ctx, r, c['rear']))
    lst = ctx.alloc(4 * max(1, len(c['points'])))
    for i, p in enumerate(c['points']):
        contact = ctx.alloc(0xc0)
        ctx.pack(contact + 0x14, '3f', *p['pos'])
        ctx.pack(contact + 0x44, '3f', *p['junk'])
        ctx.pack(contact + 0xa0, 'fi', r.uniform(-1, 1), p['active'])
        ctx.pack(lst + 4 * i, 'I', contact)
    ctx.pack(bike + 0x12c, 'Ii', lst, len(c['points']))
    force = ctx.alloc(12)
    ctx.pack(force, '3f', *c['force'])
    return dict(ecx=bike, args=[force], ret_eax=False)
