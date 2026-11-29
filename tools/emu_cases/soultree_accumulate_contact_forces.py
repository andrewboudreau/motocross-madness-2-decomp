"""SoultreePhysicsBaseObject::AccumulateContactForces 0x00501e90, slot 13 (tools/emu_diff.py case).

KrustyBike's slot 13 is this body (vtable 0x00554548). Offsets from the retail body (tier 1):
object +0x1cc touching-point count, +0x130 contact count, +0x12c contact list, +0x08 scene
node; contact +0xb4 state, +0xa0 load share, +0x2c normal, +0x38 lever arm, +0x68 normal
force, +0x74 its magnitude, +0x78 friction force, virtual slot 1 the friction computation.
The scene node (rigid world matrix, valid or stale with a parent) runs WorldToLocalDirection
as retail code in both bodies, as does Vec3 * float (0x005015b0). Slot 1 is a stub that
writes a seeded friction force. Shares on both sides of the normal (the magnitude test),
states 0/1/2 (2 scales the torque and clears the state) and a zero touching count.
"""
from tools.emu_cases.resolve_contact_impulse import build_node, node_case, normal, vec

RETAIL_VA = 0x00501e90
SYMBOL = '?AccumulateContactForces@SoultreePhysicsBaseObject@@UAEXPAUVec3@@0M@Z'
SOURCE = 'src/krusty2/soultree/SoulTreePhysics.cpp'
PROBES = {0x00501f1d: 'pushing (magnitude >= 0)', 0x00501f55: 'pulling', 0x0050202c: 'state 2'}


def contact(rng):
    return dict(state=rng.choice([0, 1, 1, 2]), share=rng.choice([0.0, 1.0, rng.uniform(0, 1)]),
                n=normal(rng), arm=vec(rng, 2), friction=vec(rng, 50), junk=vec(rng, 9))


def cases(rng, n):
    for _ in range(n):
        yield dict(node=node_case(rng), contacts=[contact(rng) for _ in range(rng.choice([0, 1, 2, 2, 4]))],
                   touching=rng.choice([0, 1, 1, 2]), force=vec(rng, 100), torque=vec(rng, 20),
                   scale=rng.choice([0.0, 1.0, rng.uniform(0, 2)]))


def setup(ctx, c):
    def friction(ctx_, ecx, args):
        ctx_.pack(ecx + 0x78, '3f', *[ctx_.rng.uniform(-50, 50) for _ in range(3)])
    slot1 = ctx.stub('contact.ComputeFrictionForce', pop=0, ret=friction)
    other = ctx.stub('contact.otherSlot', pop=0)
    cvt = ctx.vtable([other, slot1, other, other])
    obj = ctx.alloc(0x200)
    ctx.pack(obj + 0x08, 'I', build_node(ctx, c['node']))
    ptrs = []
    for k in c['contacts']:
        p = ctx.alloc(0xc0)
        ctx.pack(p, 'I', cvt)
        ctx.pack(p + 0xb4, 'i', k['state'])
        ctx.pack(p + 0xa0, 'f', k['share'])
        ctx.pack(p + 0x2c, '3f', *k['n'])
        ctx.pack(p + 0x38, '3f', *k['arm'])
        ctx.pack(p + 0x68, '3f', *k['junk'])
        ctx.pack(p + 0x78, '3f', *k['friction'])
        ptrs.append(p)
    lst = ctx.alloc(4 * max(len(ptrs), 1))
    for i, p in enumerate(ptrs):
        ctx.pack(lst + 4 * i, 'I', p)
    ctx.pack(obj + 0x12c, 'I', lst)
    ctx.pack(obj + 0x130, 'i', len(ptrs))
    ctx.pack(obj + 0x1cc, 'i', c['touching'])
    force, torque = ctx.alloc(12), ctx.alloc(12)
    ctx.pack(force, '3f', *c['force'])
    ctx.pack(torque, '3f', *c['torque'])
    return dict(ecx=obj, args=[force, torque, c['scale']], ret_eax=False)
