# uiinfo.cpp (TrackGameMode)

`src/krusty2/uiinfo.cpp`, with the classes in `TrackGame.h`. Names
are provisional.

Evidence: the `__FILE__` literal at `0x00575780`, xrefs at `0x00522134`
(the constructor, line 71), `0x00522d2d..0x00522d9f` (lines 383-385) and
`0x00523e81` (line 873). Extent: `0x00521f30..0x00524106`. TypeRegistry.cpp
ends at `0x00521f2b`, and VCR's constructor starts at `0x00524110`. The
first function, the racer-slot constructor `0x00521f30`, is placed here by
adjacency (strong inference).

**Layout (confirmed).** TrackGameMode is 0x2dc0 bytes. `0x005231f0` builds
one on its stack, and the methods use offsets up to +0x2dbc. TrackGame
holds it as the member `mode` at +0x578, because its RTTI shows single
inheritance. The fields at TrackGame+0xfc4..+0x3337 now live in
TrackGameMode, named by their offset there (the TrackGame offset minus
0x578). For example, the old `field_0x2d78` is now
`mode.raceSettings.series`. Inside the mode:
- **Three settings blocks** (`RaceSettings`, 0x1ec bytes)
  at +0x27f8, +0x29e4 and +0x2bd0. LoadProfile (`0x005231f0`) reads the
  two copies whole and assigns the first to the current block (`rep movsd`,
  0x7b dwords). The length of `trackName` (0x20 bytes here) is not
  established.
- **A session-list wrapper** at +0xa98 holding five SessionInfoType
  records. Both constructor unwind funclets call its implicit destructor
  `0x00522420`. The constructor builds the records with the eh vector
  constructor iterator, and the destructor inlines `0x00522420`: the shape
  of an implicit destructor of an enclosing class (strong inference).
- **The racer choice and its saved copy** at +0x1974 and +0x1a3c.
- **Eight racer slots** at +0x1be4.
- **The option blocks** (interface 0x374 bytes at +0x6ac, sound 0x2c at
  +0xa20, graphics 0x1c at +0xa4c, controls 0x30 at +0xa68, and three
  0x5c-byte garage blocks at +0xfd8, +0x1034 and +0x1090). LoadProfile
  reads and SaveProfile writes each block whole, which gives their sizes.

The racer-choice struct is strong inference. LoadProfile reads it whole
(0xc8 bytes), and its layout is the first 0xc8 bytes of RacerSlot:
SelectGamePicProcs.cpp passes its three names to `0x00521fb0` and copies
its +0xc4 into a racer slot, and the constructor sets its +0xc0. Adding the
session wrapper alone made VC6 swap a commutative add in TrackGame slot 1
(`0x00520ab0`).
Any further struct definition restored it, so the racer-choice
definition is a real type, but review it with that in mind.

Exact: 34 calibration cases plus `0x00522720`, all of the unit except two near misses:
- The constructor `0x00522060`, the destructor `0x005225f0`, the profile load
  `0x005231f0`, the network race reset `ResetNetworkRace` `0x00522680`, the racer-slot
  constructor and the session list's unwind destructor.
- The SessionInfoType constructor `0x00523b90`, which VC6 emits here for
  the TrackGameMode constructor. Its destructor `0x00523c80` is folded with
  InfoType's, so the name owning that address is provisional.
- 0x00522060 writes its random value as
  `(rand() * (1.0f / 32768.0f)) * 999.0f`.
- The rest are the racer-slot name and clear helpers, the option-block
  defaults, string resources, garage tables, directory lists, display-mode
  pick, control-file load and save, profile save, the CD prompt and search,
  file paths, install type, help file, bonus tracks and series accessors.

Three return types follow retail: `0x00522d00` and `FindFileDirectory`
`0x00523a60` return int, and `OpenHelp` `0x00523d30` returns int and takes
ShellExecuteA's parameters. `CopySeriesDirectory` `0x00523bb0` copies the
current series' directory name.
OpenHelp passes one empty literal both as FindFileDirectory's directory and
to a strcmp against "", so the source names the help directory once, as a
macro.

`0x00522720` clears its last 0x14 bytes (+0x360) with an inline
`memset`. VC6 advances the pointer and takes a fresh zero register, as
retail does. `GarageCurveChoice::ClearCurveChoices` (TrackGame.h) clears the
same five ints and has no caller.

Near misses, tagged `//! nonmatching`:
[ResetDefaults](#trackgamemoderesetdefaults) and
[FindDataFile](#trackgamemodefinddatafile).

## Functional build review

Both bodies are in uiinfo.cpp (retail `uiinfo.cpp`) in retail order, each
tagged `//! nonmatching`; the behaviour test links a validation
unit holding only them. Their game-owned dependencies are the existing
defaults helpers, display-mode chooser, CD search/prompt helpers and
`LpGame`; the remaining imports are CRT string and file functions.

The full decoded reset spans `0x00522440..0x005225ea` inclusive (427 bytes),
ending in its return before five padding bytes. The full file lookup spans
`0x005238f0..0x00523a52` inclusive (**355 bytes**). Its two complete `ret 8`
instructions start at `0x00523a41` and `0x00523a50`; the latter is followed by
13 padding bytes before the next function at `0x00523a60`. The native test
follows every branch and fallthrough and requires that the reached instruction
bytes cover both complete extents.

`ResetDefaults` calls ten helper boundaries, including three garage resets.
The display chooser uses `LpGame->mode` as its receiver while writing the
display index belonging to the mode being reset; those need not be the same
object. It then sets race defaults, copies the complete 0x1ec-byte settings
block to both saved variants, clears only bit zero of the bike-unlock byte,
sets camera defaults and four video-detail entries, clears six bonus flags and
sets difficulty and plate number. Fields not written by these operations retain
their existing contents. The different store/copy scheduling does not introduce
additional dependency calls.

`FindDataFile` clears the output before computing path prefixes. Prefix checks
are case-insensitive and do not require a separator boundary; matching the
installed directory, including an empty prefix, skips its length plus one
character. A nonempty CD prefix receives the same treatment. It tries the
installed path with `fopen(..., "r")`. On failure, install type 2 stops the
search; other types call `FindCdDirectory`, then `WaitForCd` only if the first
helper returns zero. A successful helper permits a second open using the
current CD directory and the previously computed suffix. A found path is copied
to the output and its file closed; a close error does not change the success
result. These details follow decoded retail, including their unusual alias and
empty-prefix behavior; no path normalization or new error handling is added.

`tests/test_uiinfo_behavior.py` compiles that validation unit (the two bodies
after uiinfo.cpp's includes) and the native fixture
`tests/fixtures/uiinfo_compare.cpp` with authentic VC6 SP3 `/O2 /GR /GX /MT`. It compares
both complete bodies with the hash-pinned private retail image. Only decoded
direct dependency calls in those ranges are redirected inside the fixture;
production does not map or dispatch to retail code.

The scripted executable passes **21,332 comparisons**:

- 1,152 defaults cases vary the initial bytes, use local and either global mode
  as the receiver, and switch the global game during helper callbacks. The
  fixture observes helper receiver identities, argument offsets, call order
  and complete mode/global object bytes. Helpers write distinct deterministic
  patterns, exercising the later stores and settings copies. Independent
  assertions check key defaults, both whole-block copies and all six bonus
  flags.
- 20,180 file-search cases cover case variants, empty directories and names,
  matching and non-boundary prefixes, all open-success combinations, install
  types, positive/negative CD-helper results, changed directories during search,
  ignored close failures and output/name/directory aliases. The fixture records
  complete open paths, verifies mode `"r"`, checks the file identity passed to
  close, and observes the output at each callback. Complete object and string
  buffers are compared after each run.

A second executable links the same candidate object against the **actual VC6
CRT `fopen` and `fclose`**. Its 192 cases use real installed, CD and changed-CD
directories containing distinct files, plus a missing file. All files are
created under Python's private temporary directory. These cases compare the
complete result/state against retail, independently assert the expected path
or empty failure output, and require exclusive file access afterward to check
that the lookup left no open file handle. CD discovery and prompting remain
scripted; the fixture does not interact with real optical drives or user dialogs.

The native proof is finite. Defaults helper internals are covered by their
separate canonical byte matches, not reimplemented as production substitutes
by this fixture. String cases stay within the retail 260-byte temporary buffer;
they do not establish safety for overlong paths, arbitrary invalid pointers or
all possible callback side effects. The compiled bodies, 427 and 357 bytes
against retail's 427 and 355, are not strict exact ([Near misses](#near-misses)).

Reproduce in PowerShell with private inputs:

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_uiinfo_behavior.py -v
```

## Near misses

Both are in uiinfo.cpp in retail order, tagged `//! nonmatching`. Scores
re-measured 2026-12-07.

### TrackGameMode::ResetDefaults

`0x00522440`, 427 bytes: 383/427 (aligned 94/96). Calls, constants and
stores all match. Left: retail schedules the +0x2828 store after `mov edx,
2` and places the second 0x1ec-byte rep movsd after the +0x196c store.

Forms tried. The leading +0x27f8 store order 0x30, 0x0c, 0x10, 0x00, 0x14 gives
retail's ecx = 1 / edx = 2 constants and &raceSettings setup, and an
explicit zeroing loop for bonusTrackUnlocked (not memset) gives retail's rep
stosd placement. Exhaustive sweeps (tools/sweep_variants.py) found nothing better:
all 5040 orders of the first seven stores x memcpy/struct-assignment
copies; 120 orders of the five +0x27f8 stores x 15 positions of the
second memcpy x memset/loop zeroing; memcpy vs struct assignment for
both copies at every position (moving the second copy later costs
100+ bytes). Earlier passes also tried a reference or pointer alias of
raceSettings for the stores and the memcpy sources (32 combinations).
An inline settings-reset helper over the 13 stores (720 variants) turns
them into [eax + N] stores (174, 394 bytes).
Another 60 forms (best 383): chained stores for the three 1s
(`gateSeed = treeCollision = riderCollision = 1`, or two of them),
`races = savedDifficulty = difficulty = 2`, the four detail levels chained
in either direction, through a `level` local or a countdown loop, and
`savedDifficulty = difficulty = 2` in either order.
Unchanged (383): `int one = 1` and/or `int two = 2` locals
(declared at the top or before the stores) and a `detail` local; the two
difficulty stores moved first (209), `savedDifficulty = raceSettings.races`
(204) and `raceSettings.races = difficulty = 2` (332) are worse. A
preceding function of any size leaves the code unchanged, so the placement
of the second `rep movsd` is decided inside this function.
2026-11-28: bikeUnlockFlags as an unsigned char, unsigned or int
bitfield (383/381/381), cleared with `&= ~1` (381) or as a char (383).

2026-12-20 (census 0.979, shift-normalised 0.984):
`tools/register_web.py --all-r` puts every register on its own partner (93
of 96 aligned). The second `rep movsd`'s placement above is the gap. R
confirmed.

### TrackGameMode::FindDataFile

`0x005238f0`, 355 bytes: 190/357 against a 357-byte candidate (aligned
125/129). Left: retail keeps fopen's result in eax until the found block
(mov edx, eax there); VC6 here gives `file` edx for its whole life and
copies it right after each fopen.

Forms tried. The found block written once after the CD retry (`if (file) { ...; return
1; } return 0;`) gives retail's block layout and its single `return 0`
tail. Nested/goto/condition forms, a combined
`!file && ... && (FindCdDirectory() || WaitForCd())` retry and an inline
found helper taking the file by value were tried, and so were `!file`/
`file == 0` x three second-fopen forms x five found-block forms (30, best
190; an `int found` flag scores 191 but grows the function to 387 bytes).
The found block written out in both fopen branches is not merged by VC6
(193 of 422).
Another 48 forms (best 190): an inline UseFile(path, buffer, file)
found helper returned from every exit and an inline OpenIn(buffer, dir,
name) sprintf+fopen helper, in the early-return, nested and combined-retry
layouts, with `file` declared at the top or at the first fopen.
Another 192 forms (none above 190/357): the fopen
assigned in the condition, `first`/`second` result locals, inline
OpenText/CloseFile helpers, a `found` copy, `!= NULL`, an early `return 0`
after the second fopen, six spellings of the found block, and 0..8 dead
initialised locals.
2026-12-07 (5 forms, none above 190): one `found` exit variable with
the retry folded into one condition (161/359) or with the fopen assigned
in the condition (159/370), `file == NULL` (190), the second fopen tested
in its own branch with the found block written once after it (189/379),
and `register FILE* file` (no change). Each keeps `file` in edx from the
fopen on.

2026-12-20 (census 0.958, shift-normalised 0.966):
`tools/register_web.py --all-r` finds one web: `file` in edx from the fopen
on, where retail uses eax for 4 of its operands, as recorded. R confirmed.
No new form.
