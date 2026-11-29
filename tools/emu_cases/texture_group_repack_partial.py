"""ManagedTextureGroup::RepackWithPartialBlits 0x0050dad0 (tools/emu_diff.py case).

The texture-cache repack with partial blits: plans each used texture's level from its
largest use, lowers the least needy (Unhappiness 0x005109b0) until the planned texels fit
the pages, releasing every unused texture's place first when they do not; releases resident
textures whose planned level changed; turns the level counts, topped up from the unused
textures and the previous plan (+0x18), into the page plan, trimming spare and unused slots
while it exceeds the pages; sets aside the pages that hold one whole-page texture, reserves
the rest, empties pages past the plan, collects the resident textures to blit again, places
the others largest first (level 8 from the last page back, OnOutOfPageSpace 0x00464e90 when
the pages run out), spreads the blits over up to two skip-level passes within blitBudget
(+0x74), copies them (CopyMipLevels) and prints the overlay figures. The linked body is
src/reconstructed/ManagedTextureGroup.cpp's (docs/TEXTUREMAPMANAGER.md).

State, native callees and models as in texture_group_repack_whole.py (shared build());
OnOutOfPageSpace is an empty retail body and runs natively. Not covered: its call
(0x0050e775) is not reached by these inputs, even with large kept plans, because the trimmed
plan always fits the pages. New in the 2026-11-29 far-miss triage (docs/FAR_MISS_TRIAGE.md).
"""
from tools.emu_cases.texture_group_repack_whole import build, texture_cases

RETAIL_VA = 0x0050dad0
SYMBOL = '?RepackWithPartialBlits@ManagedTextureGroup@@QAEXXZ'
SOURCE = 'src/reconstructed/ManagedTextureGroup.cpp'
PROBES = {0x0050de61: 'dropped: release unused', 0x0050df0d: 'lower a level', 0x0050df21: 'unhappy release',
          0x0050e120: 'replanned release', 0x0050e402: 'trim unused', 0x0050e4e9: 'whole page aside',
          0x0050e546: 'reserve whole page', 0x0050e585: 'empty rest', 0x0050e5e1: 'resident blit',
          0x0050e71f: 'level-8 place', 0x0050e85b: 'skip a level',
          0x0050e8ac: 'drop from blits', 0x0050e9a3: 'copy mips', 0x0050eb0e: 'overlay'}


def cases(rng, n):
    yield from texture_cases(rng, n, partial=True)


def setup(ctx, c):
    group = build(ctx, c)
    return dict(ecx=group, args=[], ret_eax=False)
