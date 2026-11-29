"""MPRaceInfoDlg::HandleEvent 0x004513a0, the multiplayer race results dialog
(tools/emu_diff.py case, call-record/replay mode).

The linked body is src/reconstructed/DlgProcs.cpp (595/2004: retail reloads TrackGame and the
event manager inside the per-racer loops). Only the init event (kind 5) does anything: it sets
the championship title ("%s (%d/%d)", and the final-race text once races run passes the race
count, clearing +0x1664 and setting the UI's current menu +0x3c), then fills the stats lists by
event type (g_TrackGame +0x2d74: 0..5 and out of range; 0 is the stunt event; the tag event, 4, splits on the stunt
mode +0x2eb8). g_TrackGame 0x0056e26c is a block of seeded bytes with the fields the body
branches on set: +0x2d70 race mode (2 is a championship), +0x2d7c races, +0x56c the UI,
+0x570 the event manager (src/reconstructed/EventManager.h: +0x48 races run, a byte; +0x4c
result count; 0x50-byte RacerResults from +0x50 with position +0x04, lap and tag times
+0x08/+0x14/+0x18/+0x1c, finished +0x20, out of race +0x24, points +0x28, score +0x2c and
name +0x40). Scores are realistic floats (whole, fractional and negative); __ftol
(0x00534a88) runs natively, so their conversion is compared.

Every other call is replayed, with the text producers of sp_race_info_handle_event:
LoadResourceString 0x00521970 ("res <id>"), FormatLapTime 0x00518690 ("lap <bits>") and
sprintf 0x00534aaf (noted with its output). _chkstk runs inline.
"""
import random
import struct

from tools.emu_cases import sp_race_info_handle_event as sp

RETAIL_VA = 0x004513a0
SYMBOL = '?HandleEvent@MPRaceInfoDlg@@UAEXPAUDialogEvent@@@Z'
SOURCE = 'src/reconstructed/DlgProcs.cpp'
TRACK_GAME = 0x0056e26c
SPRINTF, LOAD_STRING, FORMAT_LAP, FTOL = 0x00534aaf, 0x00521970, 0x00518690, 0x00534a88
PROBES = {0x004513d3: 'championship title', 0x00451459: 'final race', 0x004514cd: 'race events',
          0x0045170d: 'stunt event', 0x0045175a: 'stunt score', 0x0045180c: 'tag event',
          0x00451869: 'tag stunt score', 0x00451962: 'tag race', 0x00451a0b: 'tag race texts'}

REPLAY = dict(
    returns={SPRINTF: sp._sprintf, LOAD_STRING: sp._load_string, FORMAT_LAP: sp._format_lap},
    args={SPRINTF: 7, LOAD_STRING: 3, FORMAT_LAP: 2},
    ecx={SPRINTF: False},
    pops={SPRINTF: 0, FORMAT_LAP: 0},
    unlogged=(SPRINTF,),
    passthrough=(FTOL,),
    inline=(0x00535ed0,),                       # _chkstk (it returns with ESP lowered)
)


def cases(rng, n):
    for _ in range(n):
        yield dict(
            seed=rng.getrandbits(32), kind=rng.choice([5, 5, 5, 5, 1, 0]),
            race_mode=rng.choice([2, 2, 0, 1]), event_type=rng.choice([0, 0, 0, 1, 2, 3, 4, 4, 4, 5, 6, 0xffffffff]),
            stunt_mode=rng.choice([0, 1]), races=rng.randrange(0, 6), run=rng.randrange(0, 8),
            results=rng.choice([0, rng.randrange(1, 12), rng.randrange(1, 12)]),
            rows=[dict(out=rng.random() < 0.2, finished=rng.choice([0, 1]), position=rng.randrange(1, 12),
                       points=rng.randrange(0, 60),
                       score=rng.choice([0.0, float(rng.randrange(50000)), rng.uniform(0, 50000),
                                         rng.uniform(-500, 0), 0.5, 2.5, -1.5]),
                       times=[rng.uniform(20, 600) for _ in range(4)]) for _ in range(11)])


def setup(ctx, c):
    r = random.Random(c['seed'])
    ctx.data['seed'] = c['seed']

    def block(size):
        return ctx.alloc(size, bytes(r.getrandbits(8) for _ in range(size)))

    game = block(0x3000)
    ctx.pack(TRACK_GAME, 'I', game)
    ui = block(0x100)
    ctx.pack(game + 0x56c, 'I', ui)
    manager = block(0x50 + 0x50 * 11)
    for k, row in enumerate(c['rows']):
        at = manager + 0x50 + 0x50 * k
        ctx.pack(at + 0x04, 'i', row['position'])
        ctx.pack(at + 0x08, 'f', row['times'][0])
        ctx.pack(at + 0x14, '3f', *row['times'][1:])
        ctx.pack(at + 0x20, 'iiif', row['finished'], int(row['out']), row['points'], row['score'])
        ctx.write(at + 0x40, b'Rider %d\0' % k)
    ctx.pack(game + 0x570, 'I', manager)
    ctx.pack(manager + 0x48, 'B', c['run'])
    ctx.pack(manager + 0x4c, 'i', c['results'])
    ctx.pack(game + 0x2d70, 'iIi', c['race_mode'], c['event_type'], 0)
    ctx.pack(game + 0x2d7c, 'i', c['races'])
    ctx.pack(game + 0x2eb8, 'i', c['stunt_mode'])
    dlg = block(0x200)
    event = block(0x24)
    ctx.pack(event + 8, 'i', c['kind'])
    return dict(ecx=dlg, args=[event], ret_eax=False)
