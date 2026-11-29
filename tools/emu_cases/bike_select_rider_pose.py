"""Bike::SelectRiderPose 0x00406ae0, slot 89, the rider pose selection (tools/emu_diff.py case).

The linked body is in src/krusty2/vehicle/Bike.cpp; KrustyBike's override has its own case
(kb_select_rider_pose), whose layout this one shares. Offsets from the retail body (tier 1):
bike +0x108 airborne (byte), +0x504/+0x508 controlInput.x/y, +0x510 prevControlInput.x, +0x520
steerPoseState (0..6, so the default arms of both switches run), +0x5f0/+0x5f4 front/rear
wheel (+0x150 penetration, +0x260 inContact, +0x27c slipSpeed), +0x640 steer axis (+0
smoothedValue), +0x644 pose smoother (+0 value, +4 time, +8 ratio, +0xc maxRise, +0x10
maxFall), +0x648/+0x64c leanPoseMin/Max, +0x650 poseIndex, +0x654 poseBlend, +0x658
poseState, +0x65c poseParam, +0x660 poseLeanBlend, +0x6fc crossoverPose, +0x704 smooth time
(FLT_MAX in some runs). The vtable slots IsRiderPoseLocked (+0x108) and EndMotion (+0xa4) are
stubs.

Retail rounds each pose position through an inline-asm fistp (round-to-nearest under the
control word, docs/REBUILD_GAPS.md); the source's BikeFloatToInt repairs that in plain C++
for finite in-range values. The steer value therefore sits on the pose boundaries
(0.75 - (k + 0.5) / 3.99, +-1 ulp) and in the realistic -1..1 range, plus a few values a
little outside it. Far out-of-int values (where fistp stores 0x80000000 and __ftol-based
rounding steps from it) are left out by design: the pose index would address past the
18-entry pose handle tables in either body.
"""
import struct

RETAIL_VA = 0x00406ae0
SYMBOL = '?SelectRiderPose@Bike@@UAEXM@Z'
SOURCE = 'src/krusty2/vehicle/Bike.cpp'
PROBES = {0x00406b6c: 'crossover pose', 0x00406c14: 'EndMotion arm', 0x00406c3c: 'wheelie pose',
          0x00406c70: 'Turn2D lean pose', 0x00406cb8: 'slip test',
          0x00406d01: 'slip pose fistp', 0x00406da8: 'ride pose fistp', 0x00407410: 'locked / exit'}


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def ulp(x, k):
    i = struct.unpack('<i', struct.pack('<f', x))[0]
    return struct.unpack('<f', struct.pack('<i', i + k))[0]


def cases(rng, n):
    for _ in range(n):
        k = rng.randrange(-1, 4)
        steer = rng.choice([ulp(f32(0.75 - (k + 0.5) / 3.99), rng.choice([-1, 0, 0, 1])), rng.uniform(-1.0, 1.0),
                            rng.uniform(-1.0, 1.0), rng.choice([-1.0, 1.0, 0.0, 0.75, -0.25])])
        x = rng.choice([rng.uniform(-1.2, 1.2), rng.uniform(-1.2, 1.2), 0.0, -0.032, 0.032, 0.9, -0.9,
                        rng.choice([-1.0, 1.0]) * rng.uniform(0.85, 1.0)])
        yield dict(seed=rng.randrange(1 << 30), locked=rng.random() < 0.05,
                   airborne=rng.choice([0, 1, 1]), steer=steer, x=x, y=rng.uniform(-1, 1),
                   prev=rng.choice([x, rng.uniform(-1.2, 1.2)]),
                   state=rng.choice([0, 1, 1, 2, 3, 4, 5, 5, 6]), crossover=rng.choice([0, 0, 1]),
                   front=rng.choice([rng.uniform(-6, 1), -2.5, -3.0, -1.0, -1.5, -0.9]),
                   rear=rng.choice([rng.uniform(-6, 1), -2.5, -1.0, -3.0]), contact=rng.choice([0, 1]),
                   lean=rng.choice([(0.8, 1.8), (0.8, 1.8), (rng.uniform(0, 1), rng.uniform(1, 3))]),
                   slip=rng.choice([rng.uniform(0, 40), 14.0, 32.0, rng.uniform(10, 18), rng.uniform(30, 34)]),
                   smooth=rng.choice([3.4028234663852886e38, rng.uniform(0.05, 1)]),
                   t=rng.choice([0.0, 0.016, rng.uniform(0, 0.5)]))


def setup(ctx, c):
    import random
    r = random.Random(c['seed'])
    bike = ctx.alloc(0x800)
    ctx.write(bike, struct.pack('<512f', *[r.uniform(-2, 2) for _ in range(512)]))
    vt = ctx.alloc(0x200)
    ctx.pack(bike, 'I', vt)
    ctx.pack(vt + 0x108, 'I', ctx.stub('IsRiderPoseLocked', ret=int(c['locked'])))
    ctx.pack(vt + 0xa4, 'I', ctx.stub('EndMotion'))
    ctx.pack(bike + 0x108, 'B', c['airborne'])
    ctx.pack(bike + 0x504, 'ff', c['x'], c['y'])
    ctx.pack(bike + 0x510, 'f', c['prev'])
    ctx.pack(bike + 0x520, 'i', c['state'])
    front = ctx.alloc(0x280)
    rear = ctx.alloc(0x280)
    ctx.pack(front + 0x150, 'f', c['front'])
    ctx.pack(rear + 0x150, 'f', c['rear'])
    ctx.pack(rear + 0x260, 'i', c['contact'])
    ctx.pack(rear + 0x27c, 'f', c['slip'])
    ctx.pack(bike + 0x5f0, 'II', front, rear)
    axis = ctx.alloc(0x10)
    ctx.pack(axis, 'f', c['steer'])
    smoother = ctx.alloc(0x14)
    ctx.pack(smoother, '5f', r.uniform(-1, 1), r.uniform(0.05, 1), r.uniform(0, 1), r.uniform(0.1, 2), -r.uniform(0.1, 2))
    ctx.pack(bike + 0x640, 'II', axis, smoother)
    ctx.pack(bike + 0x648, 'ff', *c['lean'])
    ctx.pack(bike + 0x6fc, 'i', c['crossover'])
    ctx.pack(bike + 0x704, 'f', c['smooth'])
    return dict(ecx=bike, args=[float(c['t'])], ret_eax=False)
