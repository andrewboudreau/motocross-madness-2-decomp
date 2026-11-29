"""ManagedTextureGroup::RepackWholePages 0x0050c960 (tools/emu_diff.py case).

The texture-cache repack without partial blits: plans each used texture's level from its
largest recorded use (at least 5, at most its own size), fits the planned texels to the
pages (FitTexturesToBudget 0x0050d800), splits the textures into unplaced and growing ones,
sums each page's wanted texels, empties the least wanted pages until the unplaced textures
fit (at most maxEmptiedPages once they do), moves growing textures into the spare texels,
reserves and places the unplaced textures largest first on the emptied pages and uploads
them, and with the debug overlay prints the figures. The linked body is
src/reconstructed/ManagedTextureGroup.cpp's (docs/TEXTUREMAPMANAGER.md).

The state is real retail state: setup builds it with retail's own code through ctx.call
(the TextureMapManager's BlockAllocator 0x00423f70, the group constructor 0x0050bed0, the
CacheTexture 0x0050f6a0 and ManagedTexture 0x00510500 constructors, AddTexture 0x0050c6c0,
TextureMapList::Append 0x00510af0, and ReserveRegions 0x0050f9b0 / PlaceTextures 0x0050fdb0
for the textures already placed). In the run every texture-cache callee runs natively: the
TextureMapList and ContainerList methods, SizeLevel, Unhappiness, ReleasePage, ListTextures,
FitTexturesToBudget, ReserveRegions, PlaceTextures, EmptyPage, the qsort comparators,
PeakHold, and DebugOverlay::Title/Print with the CRT's vsprintf (the float conversions'
_cfltcvt_tab 0x00575e80 is filled as _cfltcvt_init does), so the overlay rows are
compared as text. Modelled: operator new 0x004a3010 and DebugMalloc 0x004a2e20 (an x86
bump allocator, so it also serves the setup calls), operator delete 0x004a30c0 (returns),
ReadClock 0x004bfa80 (a logged counter), CacheTexture::CopyMipLevels 0x005102d0 (logged;
adds the copied levels' texels to the group's texelsBlitted, as retail's +0x1d0 update
does) and the page's Upload (slot 9, logged; the pages get a copy of retail's CacheTexture
vtable 0x005583d8 with that slot stubbed). Loops are bounded by the case's small texture
and page counts. New in the 2026-11-29 far-miss triage (docs/FAR_MISS_TRIAGE.md).
"""
import struct

RETAIL_VA = 0x0050c960
SYMBOL = '?RepackWholePages@ManagedTextureGroup@@QAEXXZ'
SOURCE = 'src/reconstructed/ManagedTextureGroup.cpp'
TRACK_GAME = 0x0056e26c
NEW, DEBUG_MALLOC, DELETE, READ_CLOCK, COPY_MIPS = 0x004a3010, 0x004a2e20, 0x004a30c0, 0x004bfa80, 0x005102d0
ALLOCATOR_CTOR, GROUP_CTOR, PAGE_CTOR, TEXTURE_CTOR = 0x00423f70, 0x0050bed0, 0x0050f6a0, 0x00510500
ADD_TEXTURE, LIST_APPEND, RESERVE, PLACE = 0x0050c6c0, 0x00510af0, 0x0050f9b0, 0x0050fdb0
PAGE_VTABLE, CFLTCVT_TAB = 0x005583d8, 0x00575e80
FORMATS = [0x22b, 0x235, 0x613, 0x115c, 0x22b8, 0x378]
PROBES = {0x0050ca35: 'unused texture', 0x0050ca49: 'unused placed', 0x0050cb17: 'allocated above plan',
          0x0050cbda: 'unplaced', 0x0050cc68: 'growing', 0x0050cf06: 'empty page', 0x0050cfa3: 'evicted to unplaced',
          0x0050d0b2: 'release evicted', 0x0050d166: 'grow into spare', 0x0050d308: 'fill emptied page',
          0x0050d31f: 'upload', 0x0050d353: 'overlay', 0x0050d428: 'new debug page'}


def level_area(level):
    if level == 0:
        return 1
    if level < 0:
        return 0
    return (2 << (level - 1)) ** 2


def install_bump_allocator(ctx, size=0x200000):
    """Real x86 for new/DebugMalloc (cdecl, size first) and delete, usable from ctx.call."""
    pool = ctx.alloc(size, align=16)
    cursor = ctx.alloc(4)
    ctx.pack(cursor, 'I', pool)
    code = ctx.alloc(0x40)
    ctx.write(code, b'\xa1' + struct.pack('<I', cursor) +             # mov eax, [cursor]
              b'\x8b\x4c\x24\x04' +                                    # mov ecx, [esp+4]
              b'\x8d\x4c\x08\x0f' +                                    # lea ecx, [eax+ecx+15]
              b'\x83\xe1\xf0' +                                        # and ecx, -16
              b'\x89\x0d' + struct.pack('<I', cursor) +                # mov [cursor], ecx
              b'\xc3')                                                 # ret
    for va in (NEW, DEBUG_MALLOC):
        ctx.write(va, b'\xe9' + struct.pack('<i', code - (va + 5)))
    ctx.write(DELETE, b'\xc3')


def texture_cases(rng, n, partial=False):
    for _ in range(n):
        pages = rng.choice([1, 2, 3, 4, 6])
        textures = rng.choice([0, 1, 3, 6, 10, 16, 24]) if partial else rng.choice([1, 3, 6, 10, 16])
        yield dict(
            seed=rng.getrandbits(32), pages=pages, format=rng.choice(FORMATS),
            sizes=[rng.choice([8, 16, 32, 64, 128, 256, 256]) for _ in range(textures)],
            heights=[rng.choice([0, 0, 0, 1]) for _ in range(textures)],
            used=[rng.random() < rng.choice([0.4, 0.8, 1.0]) for _ in range(textures)],
            uses=[rng.choice([0.0, 2.5, 5.0, 5.9, 6.5, 7.2, 8.0, 9.0, rng.uniform(0, 9)]) for _ in range(textures)],
            placed=[rng.random() < 0.6 for _ in range(textures)],
            levels=[rng.choice([5, 5, 6, 7, 8]) for _ in range(textures)],
            copied=[rng.choice([0, 0, 1, 2]) for _ in range(textures)],
            overlay=rng.random() < 0.7, shown=rng.random() < 0.85, debug_page=rng.choice([-1, -1, 2]),
            max_emptied=rng.choice([None, None, 1, 2]), budget=rng.choice([None, 0x400, 0x4000, 0x20000]),
            kept=[rng.choice([0, 0, 1, 2, 4]) for _ in range(9)])


def cases(rng, n):
    yield from texture_cases(rng, n)


def build(ctx, c):
    """Builds the manager, the group, its pages and textures with retail code; returns the group."""
    r = ctx.rng
    ctx.uc.mem_map(0, 0x1000)                # the SEH frame link at fs:[0] (page 0)
    install_bump_allocator(ctx)
    ctx.write(CFLTCVT_TAB, struct.pack('<6I', 0x0053874d, 0x005383f7, 0x0053845d, 0x0053839d, 0x00538445,
                                       0x0053874d))
    clock = [r.randrange(1000, 100000)]

    def read_clock(cx, ecx, args):
        clock[0] += 37
        return clock[0]
    ctx.stub_at(READ_CLOCK, 'ReadClock', ret=read_clock)

    def copy_mips(cx, ecx, args):
        region, level = args
        group = cx.unpack(ecx + 0x80, 'I')[0]
        size_level = cx.unpack(region + 0x18, 'i')[0]
        blitted = cx.unpack(group + 0x1d0, 'i')[0]
        cx.pack(group + 0x1d0, 'i', blitted + level_area(size_level - level))
        return 1
    ctx.stub_at(COPY_MIPS, 'CopyMipLevels', pop=8, ret=copy_mips)
    upload = ctx.stub('CacheTexture Upload', pop=8, ret=1)
    entries = list(ctx.unpack(PAGE_VTABLE, '21I'))
    entries[9] = upload
    page_vt = ctx.vtable(entries)

    manager = ctx.alloc(0x80)
    allocator = ctx.alloc(0x30)
    ctx.call(ALLOCATOR_CTOR, [0x30, 0x1800], ecx=allocator)
    ctx.pack(manager + 0x70, 'I', allocator)
    frame = r.randrange(1, 5000)
    ctx.pack(manager + 0x74, 'i', frame)

    group = ctx.alloc(0x260)
    ctx.call(GROUP_CTOR, [manager, c['format'], 5, 6], ecx=group)
    if c['max_emptied'] is not None:
        ctx.pack(group + 0x78, 'i', c['max_emptied'])
    if c['budget'] is not None:
        ctx.pack(group + 0x74, 'i', c['budget'])
    ctx.pack(group + 0x18, '9i', *c['kept'])
    ctx.pack(group + 0x254, 'i', c['debug_page'])

    pages = []
    for _ in range(c['pages']):
        page = ctx.alloc(0x190)
        ctx.call(PAGE_CTOR, [manager, group, 8], ecx=page)
        ctx.pack(page, 'I', page_vt)
        ctx.pack(page + 0x14, '2i', 256, 256)
        ctx.pack(page + 0x184, 'i', 0x10000)
        ctx.call(LIST_APPEND, [page], ecx=group + 0x54)
        pages.append(page)
    ctx.pack(group + 0x3c, 'i', 0x10000 * len(pages))

    textures = []
    for k, size in enumerate(c['sizes']):
        texture = ctx.alloc(0xc0)
        ctx.call(TEXTURE_CTOR, [manager], ecx=texture)
        height = size if not c['heights'][k] else max(size // 2, 1)
        ctx.pack(texture + 0x14, '2i', size, height)
        ctx.pack(texture + 0x20, 'i', c['format'])
        ctx.call(ADD_TEXTURE, [texture], ecx=group)
        ctx.pack(texture + 0xa8, '3i', -1, -1, -1)
        ctx.pack(texture + 0xb8, 'i', frame - r.randrange(0, 50))
        textures.append(texture)

    # Place some textures, largest first, with retail's ReserveRegions/PlaceTextures.
    def own_level(size):
        return max(size.bit_length() - 1, 0)
    placing = [(min(c['levels'][k], own_level(size)), textures[k]) for k, size in enumerate(c['sizes'])
               if c['placed'][k] and own_level(size) >= 5]
    placing.sort(key=lambda p: (-p[0], p[1]))
    for level, texture in placing:
        ctx.pack(texture + 0xac, 'i', level)
    pending = list(placing)
    scratch = ctx.alloc(0x14)
    for page in pages:
        if not pending:
            break
        counts = [0] * 9
        for level, _ in pending:
            counts[level] += 1
        levels = ctx.alloc(36, struct.pack('<9i', *counts))
        ctx.call(RESERVE, [levels, 8], ecx=page)
        data = ctx.alloc(4 * max(len(pending), 1) + 0x40, struct.pack('<%dI' % len(pending), *(t for _, t in pending)))
        source = ctx.alloc(0x14)
        ctx.pack(source, '4iB', len(pending), data, 16, len(pending) + 16, 1)
        ctx.pack(scratch, '4iB', 0, ctx.alloc(4 * 64), 16, 64, 1)
        ctx.call(PLACE, [source, scratch], ecx=page)
        count, data = ctx.unpack(source, '2I')
        left = set(ctx.unpack(data, '%dI' % count)) if count else set()
        pending = [p for p in pending if p[1] in left]

    for k, texture in enumerate(textures):
        use = c['uses'][k] if c['used'][k] else 0.0
        ctx.pack(texture + 0xa0, 'if', r.randrange(1, 20) if c['used'][k] else 0, use)
        ctx.pack(texture + 0xac, '2i', r.choice([-1, 5, 6]), r.choice([-1, 5, 7]))
        ctx.pack(texture + 0x98, 'i', c['copied'][k])

    game = ctx.alloc(0x400, fill=0x47)
    ctx.pack(TRACK_GAME, 'I', game)
    if c['overlay']:
        overlay = ctx.alloc(0x2700)
        ctx.pack(overlay + 0x24, 'I', 0x100)                 # +0x25 bit 0: enabled
        shown = 2 if c['debug_page'] == 2 else 7
        ctx.pack(overlay + 0x26c0, '3i', 7, shown if c['shown'] else shown + 1, 64)
        ctx.pack(game + 0x38, 'I', overlay)
    else:
        ctx.pack(game + 0x38, 'I', 0)
    return group


def setup(ctx, c):
    group = build(ctx, c)
    return dict(ecx=group, args=[], ret_eax=False)
