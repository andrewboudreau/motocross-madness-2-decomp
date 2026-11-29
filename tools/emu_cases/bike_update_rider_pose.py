"""Bike::UpdateRiderPose 0x00407440, slot 102 (tools/emu_diff.py case).

The linked body is in src/krusty2/vehicle/Bike.cpp (KrustyBike's override has its own case,
kb_update_rider_pose). Offsets from the retail body (tier 1): Bike +0x444 crash state, +0x47c
steer state (+4 angle, +8 max angle), +0x65c pose parameter, +0x430 motion active (byte),
+0x6fc crossover pose, +0x650/+0x654/+0x658 pose index, blend and state, +0x588 smoothed
vertical acceleration, +0x660 lean blend, +0x66c/+0x6b4 rider and bike pose handles, +0x5c4
rider character (+0x1a0 its model node), +0x604 wrecker (+0x44 wreck state), +0x3bc model node,
+0x21c the bike's own character subobject.

Every callee is a stub that logs its arguments: Character::ApplyMotionAtPhase 0x004a8bf0,
Character::ApplyMotionBlendAtPhase 0x004a8c50, SoultreeObject::GetMatrixIn 0x004fca80 (writes
a matrix) and SetMatrixIn 0x004fb8c0 (logs the matrix it is handed). Steer ratios straddle
both clamps (0.25 and 0.75), vertical accelerations straddle +-32.2, pose indices cover the
crossover clamp at 13, the idx <= 2 arm, the wheelie (10) and the state-10/Turn2D skip.
"""

RETAIL_VA = 0x00407440
SYMBOL = '?UpdateRiderPose@Bike@@UAEXM@Z'
SOURCE = 'src/krusty2/vehicle/Bike.cpp'
PROBES = {0x00407481: 'crash steer pose in range', 0x00407496: 'steer clamp 0.75', 0x004074c6: 'steer clamp 0.25',
          0x0040761e: 'motion active / wreck skip', 0x00407501: 'crossover clamp',
          0x00407547: 'accel clamp -32.2', 0x00407573: 'accel clamp 32.2', 0x0040756f: 'wheelie',
          0x0040757b: 'low pose', 0x00407512: 'state 10', 0x004075f4: 'matrix copy'}


def cases(rng, n):
    for _ in range(n):
        crash = rng.random() < 0.3
        maxangle = rng.choice([1.0, 0.5, rng.uniform(0.1, 2)])
        yield dict(
            dt=rng.choice([1 / 60.0, rng.uniform(0, 0.1)]),
            crash=rng.choice([1, 2, -1]) if crash else 0,
            steer=(rng.choice([rng.uniform(-1.2, 1.2), 1.0, -1.0, 0.0]) * maxangle, maxangle),
            active=0 if rng.random() < 0.85 else rng.choice([1, 0x80]),
            crossover=rng.choice([0, 0, 0, 1, 5]),
            pose_index=rng.choice(list(range(14)) + [5, 10, 10, 12, 13, 2, 3]),
            pose_state=rng.choice([10, 10, rng.randrange(14)]),
            pose_blend=rng.uniform(0, 1), pose_param=rng.uniform(0, 1), lean=rng.uniform(0, 1),
            accel=rng.choice([rng.uniform(-40, 40), rng.uniform(-5, 5), 32.2, -32.2, 0.0]),
            wreck=rng.choice([0, 1, 2, 3]),
        )


def setup(ctx, c):
    def note_matrix(cx, ecx, a):
        cx.note('SetMatrixIn', cx.read(a[1], 64).hex())

    def get_matrix(cx, ecx, a):
        cx.pack(a[1], '16f', *[float(k) + 0.25 for k in range(16)])

    ctx.stub_at(0x004a8bf0, 'Character::ApplyMotionAtPhase', pop=8)
    ctx.stub_at(0x004a8c50, 'Character::ApplyMotionBlendAtPhase', pop=16)
    ctx.stub_at(0x004fca80, 'SoultreeObject::GetMatrixIn', pop=8, ret=get_matrix)
    ctx.stub_at(0x004fb8c0, 'SoultreeObject::SetMatrixIn', pop=8, ret=note_matrix)

    bike = ctx.alloc(0x800, fill=0x5a)
    ctx.pack(bike + 0x444, 'i', c['crash'])
    steer = ctx.alloc(16)
    ctx.pack(steer + 4, 'ff', *c['steer'])
    ctx.pack(bike + 0x47c, 'I', steer)
    ctx.pack(bike + 0x430, 'B', c['active'])
    ctx.pack(bike + 0x3bc, 'I', ctx.alloc(0x40))
    ctx.pack(bike + 0x588, 'f', c['accel'])
    rider = ctx.alloc(0x200, fill=0x11)
    ctx.pack(rider + 0x1a0, 'I', ctx.alloc(0x40))
    ctx.pack(bike + 0x5c4, 'I', rider)
    wrecker = ctx.alloc(0x80)
    ctx.pack(wrecker + 0x44, 'i', c['wreck'])
    ctx.pack(bike + 0x604, 'I', wrecker)
    ctx.pack(bike + 0x650, 'ifi', c['pose_index'], c['pose_blend'], c['pose_state'])
    ctx.pack(bike + 0x65c, 'ff', c['pose_param'], c['lean'])
    ctx.pack(bike + 0x66c, '18i', *[0x1000 + k for k in range(18)])
    ctx.pack(bike + 0x6b4, '18i', *[0x2000 + k for k in range(18)])
    ctx.pack(bike + 0x6fc, 'i', c['crossover'])
    return dict(ecx=bike, args=[float(c['dt'])])
