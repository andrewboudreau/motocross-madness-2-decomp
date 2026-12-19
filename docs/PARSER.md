# Parser.cpp tag/value reader

`src/krusty2/Parser.h` / `Parser.cpp` reconstruct
`D:\aardvark\VC\krusty2\Parser.cpp`, `0x004b8470..0x004b89f5`. Under
`vc6_o2_mt`, all 14 functions match exactly with every relocation bound
(14 calibration cases).

The TU reads `<Tag>value</Tag>` pairs from a text buffer into a singly linked
list. Lookups by tag are case-insensitive. Blank runs and lines starting
with `;` are skipped.

The class names `ParserNode`, `ParserList` and `Parser` follow the unit
(tier 2, [NAMING.md](NAMING.md); there is no RTTI). The members are named
after their bodies (tier 3):
`MatchesKey`, `Clear`, `Append`, `Find`, `GetNumber`, `GetText`,
`SkipBlanks`, `FindChar`, `Parse`; fields `tagText`/`valueText`/`next`, `head`,
`pairCount`/`pairs`.

| VA | Size | Role |
|---|---:|---|
| `0x004b8470` | 71 | node constructor: clears, then copies tag and value |
| `0x004b84c0` | 5 | node destructor (jumps to the clear helper) |
| `0x004b84d0` | 27 | node tag match (`lstrcmpiA`) |
| `0x004b84f0` | 17 | clears a node |
| `0x004b8510` | 209 | list append (`new` at lines 73 and 86, `/GX` frame) |
| `0x004b85f0` | 48 | list find |
| `0x004b8620` | 71 | list decimal value (`strtoul`, base 10) |
| `0x004b8670` | 103 | list text value, bounded by the caller's size |
| `0x004b86e0` | 53 | list destructor |
| `0x004b8720` | 143 | skips blanks and `;` comment lines (recursive) |
| `0x004b87b0` | 61 | finds a character |
| `0x004b87f0` | 408 | parses the buffer |
| `0x004b8990`, `0x004b89d0` | 49, 37 | parser text and decimal lookups |

## Evidence

- Ownership.
  - Confirmed: `0x004b8510` pushes the `Parser.cpp` literal (`0x0056f864`)
    with lines 73 and 86.
  - Strong inference: the range starts where `Parameterblocks.cpp` ends. It
    ends before `0x004b8a00`, which belongs to a class with vtable
    `0x00555ab8`.
- Layout.
  - Confirmed: a node is `0x404` bytes (operator new at `0x004b8537`): tag
    `+0x000`, value `+0x200`, next `+0x400`.
  - Strong inference: the parser is a pair count at `+0` and the list head
    at `+4`. Callers (`0x0049c35d..0x0049c72f`) build one on the stack and
    destroy the list with `ecx = parser + 4`. Those callers sit near
    `krustyui.cpp` references, but that is proximity only. One key they look
    up is `EventTypeIndex`.
- Calls go through the `lstrcpyA`, `lstrcmpiA`, `lstrlenA`, `lstrcpynA` and
  `lstrcmpA` imports, plus `strtoul` (`0x00537f43`) and the debug allocator
  (`0x004a3010`/`0x004a30c0`). Each is bound to its own address.

## Functions

The source details retail needs.

### ParserList::Append

The append stores `new` into the head or tail link and the result local in
one expression, then returns `node ? S_OK : E_OUTOFMEMORY`.

### Parser::SkipBlanks

The blank skipper advances its `text` parameter and keeps a `start` copy for
the "at line start" test. Advancing a local copy instead swaps the
registers.

### Parser::Parse

`0x004b87f0` needs `while (1)` with `return S_OK` on every failed search
(the source tags it `//! codegen`).
- With `break` to one `return S_OK` after the loop, VC6 pushes `ebx` and
  `ebp` only after the `E_FAIL` early return; retail saves all four
  registers first (docs/compiler/SHRINK_WRAP.md).
- `for (;;)` hoists differently: `lstrcpynA` loads late and `lstrlenA` is
  cached in `ebx`.
- `while (text)` adds an exit test.

## Remaining uncertainty

Names are provisional (tier 3). The `length` argument of `0x004b87f0` is
unused in retail. Its type is inferred from the `ret 8`.

## Reproduce

```bash
python tools/compile.py src/krusty2/Parser.cpp -o work/parser.obj \
  --vc6-root "$VC6_ROOT" --profile vc6_o2_mt
python tools/match.py --exe work/game/mcm2.exe --target-va 0x004b8510 \
  --target-size 209 --obj work/parser.obj \
  --symbol '?Append@ParserList@@QAEJPBD0@Z' \
  --bindings src/krusty2/Parser.bindings.json --json
python tools/run_calibration.py --compiler vc6 --profile vc6_o2_mt \
  --vc6-root "$VC6_ROOT" --exe work/game/mcm2.exe --jobs 8
```

## Startup list constructors

Two ordinary out-of-line constructors already declared by the parser and
drive-list interfaces are defined in their classes' units: `ParserList` in
`Parser.cpp` and `DriveList` in `dirlist.cpp` (both in
`StartupListConstructors.cpp` until W4 U5). Authentic VC6 SP3 `vc6_o2_mt`
reproduces their complete retail bodies:

| Existing source view | Retail address | Complete bytes | Behavior |
| --- | --- | ---: | --- |
| `ParserList` | `0x004aae20` | 9 | Zero the head pointer; return the receiver in EAX |
| `DriveList` | `0x004676a0` | 16 | Zero drives, then count; return the receiver in EAX |

The names remain provisional, and so do the units (each the class's unit:
Parser.cpp holds every other ParserList method, dirlist.cpp every other
DriveList method). Both bodies are identical-code folds outside any unit's
span, so their addresses place no owner and their places in the files are
unknown (each keeps an `//! order` tag and opens its class's methods). Shared
small code addresses do not establish class identity. These definitions belong to the
existing views because their actual callers supply the corresponding storage;
no other class sharing either body is substituted. Neither declaration has a
vtable or inheritance, so RTTI is not evidence for these types.

In Parser.obj and dirlist.obj each constructor is one 16-byte code section with
no relocation; the 9-byte constructor's remaining seven section bytes are
compiler padding. The copy the native test links (both constructors compiled
from their units' text) has one 82-byte directive section and the two code
sections, with no nondebug relocations, undefined symbols, data or CRT
initialization. There are no wrappers, special flags or matching-only
declarations.

### Actual producer boundaries

The complete `ReadLobbyPreset` body at `0x0049c2f0` (763 bytes) calls the parser
list constructor at `0x0049c338`. `WaitForLobbyRank` at `0x0049c600` (355 bytes)
calls it at `0x0049c66a`. Both pass a stack address at current ESP+0x14. After
the intervening `lstrlenA@4` call consumes its one argument, each pushes two
arguments for `Parser::Parse` and computes its receiver at new ESP+0x18.
That is original ESP+0x10: the list receiver is precisely parser+4. The retained
check decodes these instructions, verifies the imported function and Parse's
RET 8, and checks the list destructor receivers on normal cleanup paths. Actual
VC6 layout confirms the four-byte list and eight-byte parser with `pairs` at+4.

The complete `TrackGameMode` constructor at `0x00522060` (960 bytes), emitted by
`uiinfo.cpp`, pushes allocation size8 at `0x00522138`. The intervening string
copies introduce no call or stack-pointer change before the allocator call at
`0x005221bb`. The nonnull result becomes ECX and calls `0x004676a0` at
`0x005221d2`. The returned pointer is stored at mode+0x25dc at `0x005221e1`;
`0x005221e7` calls `Rescan`, not the constructor. The null branch is preserved.
The two existing header comments are corrected to distinguish these calls.
Compiled layout confirms the eight-byte list's pointer/count offsets0/4 and
the owning mode's field at+0x25dc.

Five complete objects are pinned: TrackGame, ZoneReport, Parser,
DirectoryList and UiInfo (Parser and DirectoryList each gained their
constructor's section in U5). Their 324 nondebug sections and 1,281 relocations
retain every payload byte, section flag, raw relocation addend and resolved
destination, with no name mappings or excluded regions. Portable retained pins
normalize only the five explicitly enumerated diagnostic source paths. The
regression also checks 102 complete strict provider/caller bodies. No unrelated
partial fingerprint is weakened.

### Native validation

`tests/test_startup_list_constructors.py` compiles a copy of both constructors
from their units' text and links it with
`tests/fixtures/startup_list_constructors.cpp` using the authentic VC6
toolchain. The fixture invokes the actual constructors through
placement construction, without copied implementation bodies, fake methods or
retail dispatch. Constructor code and ABI are independently fixed by the full
9/16-byte comparisons; placement construction also checks its returned pointer.

The 1,344 native cases comprise 1,024 ordinary cases across 64 initial byte
patterns and eight aligned/unaligned in-page addresses for each class, plus
320 page-boundary cases. A separate expected full-page snapshot permits only
the exact zeroed field bytes. All ordinary cases and readable boundary cases
must complete without exceptions. The 192 intentional write AV cases require
the precise exception kind, write access and protected-page address. In
particular the eight-byte drive list with only its first four bytes accessible
must zero that first field before faulting on the second. Faulting DWORD stores
are aligned; the test makes no claim about partially completed stores crossing
a page boundary. Unexpected exception kinds are not swallowed.

This finite check establishes the constructors' prepared-storage writes,
guard behavior and call boundary. It does not execute lobby/network processing,
drive enumeration, owning mode startup, list destruction or a complete game
lifetime. Readable unaligned placements are specific VC6/x86 observations, not
a portable object-alignment claim.

Run with `VC6_ROOT`, `MCM2_EXE` and `PYTHONPATH=.;tests` set:

```powershell
python -m unittest test_startup_list_constructors -v
```

Actual game build `build-1wo__8o2` compiles all 263 translation units and removes
precisely these two constructor imports: **216 -> 214**, with no new unresolved
names. Every previous production object is unchanged: 262 objects, 10,704
nondebug sections and 45,813 relocations, without name mappings or filename
exclusions. Both constructors match strictly in the actual game-command object;
its complete three-section layout and absence of imports are independently checked.

The authoritative calibration matrix adds two strict cases, reaching 3,019/3,030
rows. Its 2,980/2,990 unique retail address/extent count is unchanged because
other source views already target these shared bodies; their class identities
remain separate. Physics retains 1,086/1,162 strict results, with no lost strict
matches or partial-score decreases in either matrix.

These constructor definitions do not establish successful startup, integrated
menus, drive enumeration, lobby processing or racing.
