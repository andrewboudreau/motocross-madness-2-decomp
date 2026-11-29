"""Bike::ComputeSlideAngle 0x0040c000, slot 61 (also KrustyBike's), the rear-slide angle (tools/emu_diff.py case).

Offsets from the retail body (tier 1): Bike +0x5a8 all wheels in contact, +0x5a4 any wheel in
contact, +0x5f0/+0x5f4 front/rear tire, +0x1ac scratch vector, +0x13c step time, +0x1e4 fixed
step time, +0x4ec wheel base, +0xe8 inverse inertia y, +0x4ac lean angle, +0x628/+0x62c/+0x630
drive-slide angle, step and steps left. Tire +0x148 tangent speed, +0x288 tangent sine,
+0x108 friction direction, +0x230 roll direction, +0x280 drive magnitude, +0x2b8 drive share,
+0x2bc its complement. asin (0x00534db0) and _finite (0x00534d07) run as retail CRT code.

The roll and friction directions are near-parallel unit vectors (small cross product) so the
asin arm is reached; lean angles straddle the 0.005 dead band, drive shares the 0.9 limit, and
a running slide decays from both signs with zero, one and several steps left.

24-bit (0x7f, the game's control word) is clean once the drive-slide products are written in
retail's evaluation order; before, VC6 /O2 factored hw + hw*c into hw*(c + 1) and reordered the
products (106 of 2000 runs, 1 ulp in driveSlideAngle/Step; tests/test_emu_diff.py PRE_FIX_SHAPES).
At 53-bit (0x27f) about 7% of runs still differ: retail's asm-containing ebp-frame body reloads
driveSlideAngle from memory for the step and returns its result rounded through memory, where
the no-asm candidate keeps both in registers (1 ulp in the step, low bits of st0). The clean
registration therefore runs 0x7f only.
"""
import math

RETAIL_VA = 0x0040c000
SYMBOL = '?ComputeSlideAngle@Bike@@UAEMM@Z'
SOURCE = 'src/krusty2/vehicle/Bike.cpp'
PROBES = {0x0040c111: 'slip axis not unit', 0x0040c127: 'asin', 0x0040c1ae: 'below threshold',
          0x0040c250: 'drive slide set', 0x0040c2f5: 'lean dead band', 0x0040c313: 'decay (all wheels)',
          0x0040c375: 'decay (some wheels)', 0x0040c3de: 'slide returned'}


def unit(rng):
    v = [rng.gauss(0, 1) for _ in range(3)]
    l = math.sqrt(sum(x * x for x in v)) or 1.0
    return [x / l for x in v]


def near(rng, v, spread):
    w = [x + rng.gauss(0, spread) for x in v]
    l = math.sqrt(sum(x * x for x in w)) or 1.0
    return [x / l for x in w]


def tire(rng):
    roll = unit(rng)
    return dict(speed=rng.choice([0.0, 6.9, 7.0, rng.uniform(0, 30), rng.uniform(7, 40)]),
                sin=rng.choice([0.0, 0.0001, rng.uniform(0, 0.6), rng.uniform(0, 0.0003)]),
                roll=roll, friction=near(rng, roll, rng.choice([0.0, 0.01, 0.1, 0.3, 1.0])),
                drive=rng.choice([0.0, -1.0, rng.uniform(0, 50), rng.uniform(0, 50)]),
                share=rng.choice([0.9, 1.0, rng.uniform(0, 1), rng.uniform(0, 0.9)]), complement=rng.uniform(0, 1))


def cases(rng, n):
    for _ in range(n):
        yield dict(all=rng.choice([0, 1, 1, 1]), any=rng.choice([0, 1, 1]), front=tire(rng), rear=tire(rng),
                   step=rng.choice([1 / 60, 1 / 120, rng.uniform(0.001, 0.05)]),
                   fixed=rng.choice([1 / 60, 1 / 100, 1 / 120, 0.0075, rng.uniform(0.001, 0.05)]),
                   base=rng.uniform(0.5, 2), inertia=rng.uniform(0, 5),
                   lean=rng.choice([0.0, 0.005, -0.005, rng.uniform(-0.01, 0.01), rng.uniform(-1, 1), rng.uniform(-1, 1)]),
                   slide=rng.choice([0.0, 0.0, rng.uniform(-0.2, 0.2)]), slide_step=rng.uniform(-0.05, 0.05),
                   left=rng.choice([0, 1, 2, rng.randrange(-2, 60)]),
                   threshold=rng.choice([0.0, rng.uniform(0, 0.02), 1.0]), junk=[rng.uniform(-9, 9) for _ in range(3)])


def build_tire(ctx, t):
    p = ctx.alloc(0x300)
    ctx.pack(p + 0x148, 'f', t['speed'])
    ctx.pack(p + 0x288, 'f', t['sin'])
    ctx.pack(p + 0x108, '3f', *t['friction'])
    ctx.pack(p + 0x230, '3f', *t['roll'])
    ctx.pack(p + 0x280, 'f', t['drive'])
    ctx.pack(p + 0x2b8, 'ff', t['share'], t['complement'])
    return p


def setup(ctx, c):
    bike = ctx.alloc(0x700)
    ctx.pack(bike + 0x5a8, 'i', c['all'])
    ctx.pack(bike + 0x5a4, 'i', c['any'])
    ctx.pack(bike + 0x5f0, 'I', build_tire(ctx, c['front']))
    ctx.pack(bike + 0x5f4, 'I', build_tire(ctx, c['rear']))
    ctx.pack(bike + 0x1ac, '3f', *c['junk'])
    ctx.pack(bike + 0x13c, 'f', c['step'])
    ctx.pack(bike + 0x1e4, 'f', c['fixed'])
    ctx.pack(bike + 0x4ec, 'f', c['base'])
    ctx.pack(bike + 0xe8, 'f', c['inertia'])
    ctx.pack(bike + 0x4ac, 'f', c['lean'])
    ctx.pack(bike + 0x628, 'ffi', c['slide'], c['slide_step'], c['left'])
    return dict(ecx=bike, args=[c['threshold']], ret_float=True, ret_eax=False)
