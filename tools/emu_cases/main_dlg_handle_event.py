"""MainDlg::HandleEvent 0x0044b200, the main menu (tools/emu_diff.py case, call-record/replay mode).

The linked body is src/reconstructed/DlgProcs.cpp's. The event (DialogProc.h: +0x00 code,
+0x04 control name, +0x08 kind, +0x0c dialog, +0x18 param, +0x20 handled) is an init (kind 5:
the three menu animations, the profile list, the user-name menu or the player-removed dialog,
deleting the pro circuit +0x3444), a command (kind 1) naming one of the 24 controls the body
compares (or another), kind 9 with codes 0x1e/0x32 (add or remove a profile row), 0x1f,
0x63, 0x3d and 0x3c, a close (kind 6) or another kind.

Pointers resolve into a "sink": a 256-aligned block whose every dword is its own address, so
any field, vtable or slot read through it stays readable and its strings are empty (the low
byte is 0). g_TrackGame 0x0056e26c and the dialog are sink-filled blocks with the fields the
body branches on set: game +0x08 network, +0x56c the UI (+0x2c gui, +0x48c profileLoaded,
+0x4b0 userNameDialogOpen), +0x3338 the profile directory (+0x04 count), +0x3444 the pro
circuit; dialog +0x7f58 movie control, +0x7f60..+0x7f68 the menu animations, +0x7f6c..+0x7f74
the open flags. Fake vtables carry the virtual calls' pops: the controls' SetEnabled (+0xc4),
the movie's media object (+0x1ec, slot +0x40), DirectPlay's InitializeConnection (network +0x04,
+0x98) and the profile directory's Scan (+0x04). g_RemoveProfileRow 0x0059adbc is seeded.

Every call is replayed except: operator new 0x004a3010 (a fresh block, noted by size and line;
left out of the log, its __FILE__ pointer differs by build; DebugFree 0x004a2e60 likewise,
noted by line), FindControl 0x0046ebf0 (a fresh
sink-filled control), EnumConnections 0x004add50 (an effect after the synthetic out-writes: it writes 0..5 ConnectionInfoType entries,
0x120 bytes, provider GUID +0x108: IPX, TCP/IP, serial, modem or another) and _stricmp
0x00536070 (compared for real, unlogged). The CRT's strncpy, sprintf and the eh vector
constructor/destructor iterators (ConnectionInfoType 0x004add10) run natively.
New in the 2026-11-29 far-miss triage (docs/FAR_MISS_TRIAGE.md).
"""
import random
import struct

from tools.emu_cases.kb_simulate_frame import install_seh_segment

RETAIL_VA = 0x0044b200
SYMBOL = '?HandleEvent@MainDlg@@UAEXPAUDialogEvent@@@Z'
SOURCE = 'src/reconstructed/DlgProcs.cpp'
TRACK_GAME, REMOVE_ROW = 0x0056e26c, 0x0059adbc
FIND_CONTROL, STRICMP, NEW, ENUM_CONNECTIONS = 0x0046ebf0, 0x00536070, 0x004a3010, 0x004add50
STRNCPY, SPRINTF, VEC_CTOR, VEC_DTOR = 0x00534b10, 0x00534aaf, 0x00536234, 0x00536140
DEBUG_FREE = 0x004a2e60
GUIDS = (0x005567d0, 0x005567e0, 0x005567f0, 0x00556800)       # IPX, TCP/IP, serial, modem
PROBES = {0x0044b23c: 'init', 0x0044b311: 'player removed', 0x0044b37f: 'user name menu',
          0x0044b39e: 'delete pro circuit', 0x0044b424: 'command', 0x0044b66d: 'multi connections',
          0x0044bcf7: 'load profile', 0x0044bf4b: 'IPX address', 0x0044bf89: 'IPX free',
          0x0044c081: 'zone exit', 0x0044c13e: 'modem connections', 0x0044c383: 'help',
          0x0044c3ba: 'exit', 0x0044c45f: 'kind 9', 0x0044c499: 'add profile row',
          0x0044c55b: 'remove profile row', 0x0044c62d: 'TCP connection', 0x0044c640: 'close'}

NAMES = [b'MenuSingle', b'MenuMulti', b'MenuUserProfile', b'ButCancelProfile', b'MenuOptions',
         b'ButStuntQuarry', b'ButBaja', b'ButSupercross', b'ButEnduro', b'ButNationals', b'ButProCircuit',
         b'ButLoadProfile', b'ButNewProfile', b'ButRemoveProfile', b'ButIPX', b'ButTCP', b'ButZone',
         b'ButCable', b'ButModem', b'MenuReplay', b'MenuHighScore', b'MenuCredits', b'MenuHelp',
         b'MenuExit', b'MENUMULTI', b'butmodem', b'Back', b'']


def _cstr(ctx, at):
    s = ctx.read(at, 128)
    return s[:s.index(0)] if 0 in s else s


def _stricmp(ctx, rec):
    a = _cstr(ctx, rec.args[0]).lower()
    b = _cstr(ctx, rec.args[1]).lower()
    return 0 if a == b else (0xffffffff if a < b else 1)


def _new(ctx, rec):
    ctx.note('new', rec.args[0], rec.args[2])
    if ctx.data['new_null']:
        return 0
    return ctx.data['block'](rec.args[0] + 0x40)


def _find(ctx, rec):
    return ctx.data['control']()


def _free(ctx, rec):
    ctx.note('free', rec.args[2])


def _enum_connections(ctx, rec):
    r = rec.rng
    count = r.choice([0, 1, 2, 3, 5])
    for i in range(count):
        at = rec.args[0] + 0x120 * i
        which = r.randrange(5)
        guid = ctx.read(GUIDS[which], 16) if which < 4 else bytes(r.getrandbits(8) for _ in range(16))
        ctx.write(at + 0x108, guid)
        ctx.pack(at + 0x118, 'I', ctx.data['sink'])
    ctx.pack(rec.args[1], 'i', count)


REPLAY = dict(
    returns={FIND_CONTROL: _find, STRICMP: _stricmp, NEW: _new, DEBUG_FREE: 'void'},
    effects={ENUM_CONNECTIONS: _enum_connections, DEBUG_FREE: _free},
    args={STRICMP: 2, NEW: 3, DEBUG_FREE: 3},
    ecx={STRICMP: False, NEW: False, DEBUG_FREE: False},
    pops={STRICMP: 0, NEW: 0, DEBUG_FREE: 0},
    unlogged=(NEW, STRICMP, DEBUG_FREE),
    passthrough=(STRNCPY, SPRINTF, VEC_CTOR, VEC_DTOR),
    out_writes=True,
)


def cases(rng, n):
    for _ in range(n):
        kind = rng.choice([5, 5, 1, 1, 1, 1, 1, 1, 9, 9, 9, 6, 0, 2, 7, 10])
        yield dict(
            seed=rng.getrandbits(32), kind=kind, name=rng.choice(NAMES),
            code=rng.choice([0x1e, 0x32, 0x1f, 0x63, 0x3d, 0x3c, 0, 7]), param=rng.choice([0x63, 0x63, 0, 1]),
            flags=[rng.random() < 0.5 for _ in range(3)], movie=rng.random() < 0.6,
            profiles=rng.choice([0, 1, 3]), loaded=rng.random() < 0.7, circuit=rng.random() < 0.5,
            new_null=rng.random() < 0.1)


def setup(ctx, c):
    install_seh_segment(ctx)             # the body sets up an SEH frame (fs:[0])
    r = random.Random(c['seed'])
    raw = ctx.alloc(0x8100)
    sink = (raw + 0xff) & ~0xff
    ctx.write(sink, struct.pack('<I', sink) * (0x8000 // 4))
    ctx.data['sink'] = sink
    ctx.data['seed'] = c['seed']
    ctx.data['new_null'] = c['new_null']

    def block(size):
        at = ctx.alloc(size)
        ctx.write(at, struct.pack('<I', sink) * (size // 4))
        return at
    ctx.data['block'] = block
    # The virtual calls the body makes, with their callee pops (the sink's own slots all name
    # one non-code address, so a replayed call through it could not pop its arguments).
    control_vt = ctx.fake_vtable('UIControl', 64, pops={0xc4 // 4: 4}, returns={0xc4 // 4: 'void'})
    media_vt = ctx.fake_vtable('MediaControl', 32, pops={0x40 // 4: 4})
    play_vt = ctx.fake_vtable('IDirectPlay4A', 48, pops={0x98 // 4: 12}, returns={0x98 // 4: 'int'})
    directory_vt = ctx.fake_vtable('DirectoryList', 8, returns={1: 'void'})

    def control():
        at = block(0x400)
        ctx.pack(at, 'I', control_vt)
        return at
    ctx.data['control'] = control

    game = block(0x3500)
    ctx.pack(TRACK_GAME, 'I', game)
    ui = block(0x500)
    ctx.pack(ui + 0x48c, 'i', int(c['loaded']))
    ctx.pack(ui + 0x4b0, 'i', r.randrange(2))
    ctx.pack(game + 0x56c, 'I', ui)
    profiles = block(0x40)
    ctx.pack(profiles, 'I', directory_vt)
    ctx.pack(profiles + 4, 'i', c['profiles'])
    ctx.pack(game + 0x3338, 'I', profiles)
    ctx.pack(game + 0x3444, 'I', block(0x100) if c['circuit'] else 0)
    network = block(0x100)
    play = block(0x40)
    ctx.pack(play, 'I', play_vt)
    ctx.pack(network + 4, 'I', play)
    ctx.pack(game + 8, 'I', network)
    ctx.pack(REMOVE_ROW, 'i', r.choice([-1, 0, 1, 2]))

    dlg = block(0x8000)
    movie = 0
    if c['movie']:
        movie, media = control(), block(0x40)
        ctx.pack(media, 'I', media_vt)
        ctx.pack(movie + 0x1ec, 'I', media)
    ctx.pack(dlg + 0x7f58, 'I', movie)
    ctx.pack(dlg + 0x7f60, '3I', control(), control(), control())
    ctx.pack(dlg + 0x7f6c, '3i', *map(int, c['flags']))
    ctx.pack(dlg + 0x7f78, 'if', r.randrange(2), r.uniform(0, 5))

    name = ctx.alloc(32, c['name'] + b'\0')
    event = ctx.alloc(0x24, fill=0x45)
    ctx.pack(event, 'IIiI', c['code'], name, c['kind'], block(0x400))
    ctx.pack(event + 0x18, 'i', c['param'])
    ctx.pack(event + 0x20, 'i', 0)
    return dict(ecx=dlg, args=[event], ret_eax=False)      # void
