# Evidence

The known retail build has 252 RTTI descriptors, 249 logical class hierarchies
and 271 vtables, including 22 secondary tables. A type can have several Complete
Object Locators. Always use `object_offset`; virtual-base `pdisp`/`vdisp` values
and adjustor thunks are part of the layout.

| Class | Known base/subobject evidence |
|---|---|
| CollisionObject | QuadTreeObject, GraphicsTest; tables at +0, +12 |
| SoultreeObject | QuadTreeObject, GameObject; tables at +0, +12 |
| Tire | CollisionObject, MovingPart, CollisionPoint; +0, +12, +184 |
| Vehicle | Tables at +0, +540, +1472; virtual-base evidence also present |
| Bike | Tables at +0, +540, +1848; virtual-base evidence also present |

## Generated evidence

`make analyze` or the [native setup commands](BUILDING.md) produce:

| File under `analysis/` | Use |
|---|---|
| `rtti_classes.json`, `vtables.json` | Identities, bases and subobject tables |
| `vtable_overrides.json` | Inherited/overridden/introduced primary slots |
| `class_layout_hints.json` | Observed member offsets and widths |
| `deleting_destructors.json` | 145 recognized wrappers and destructor targets |
| `vtable_thunks.json` | 28 recognized this-adjustments |
| `vtable_write_xrefs.json` | 492 decoded vptr writes; ctor/dtor leads |
| `source_manifest.json`, `source_xrefs.json` | Literal source names and reference candidates |
| `class_dossiers.json`, `analysis/CLASS_DOSSIERS.md` | Joined evidence and source hints |
| `function_manifest.json`, `work_queue.json`, `analysis/WORK_QUEUE.md` | Candidate inventory and priority |

Dossiers/rankings are convenience views. Trace claims back to instructions,
RTTI or strings.

`tools/name_evidence.py` gathers the evidence for a name: every retail
instruction, in every function of `.text` (bound or not), that reads, writes
or takes the address of a global (`0x0059af14[:SIZE]` or a bound symbol) or a
member (`Class::member` from the VC6 layout, or `Class+0xOFF[:SIZE]`), with
the containing function's binding and source line, the strings, `__FILE__`
paths, imports, calls, RTTI and vtables nearby, and the words of `.rdata` and
`.data` that point at a global. A member access is decoded through registers
whose class is known, merged over every path into the instruction: `this` of a
vtable slot and a register a vtable address is stored through are confirmed
(RTTI); `this` of a function our bindings name, a parameter its decorated
name declares `Class*` or `Class&` (read from its stack slot while the depth is
known), a pointer member's layout type (an element of a `Class**` too) and a
declared global's type are inferred. Bitfields are filtered by the bits an
access touches. A write gives the source of its value (an immediate, a typed
member, a global, an argument, a call's result); a value pushed before a call
gives the argument and the callee (`arg 2 of import X`). `--within` limits the
scan to an address range, a unit's functions or a name, which makes
`--any-base` usable for records nothing types. Test:
`tests/test_name_evidence.py` (synthetic PE).

```bash
PYTHONPATH=. python tools/name_evidence.py s_effectCount Game::LpNetworkInterface \
    --layout work/layout/layout.json --linked-data work/linked-data/report.json
``` The legacy queue's clang validation labels do not include the
VC6 matrix; see [matching status](MATCHING.md).

## Reconstruction rules

- Primary override comparisons do not establish secondary-table ownership.
- A vptr write can occur in construction, destruction or a member subobject.
  Pair it with wrapper/core evidence before naming a special member.
- A dword load proves width, not int/pointer/handle/enum identity or signedness.
- Shared tiny addresses can reflect inheritance or linker folding.
- A slot holding a 5-byte `jmp` to the base's function is an override that
  only calls the base, folded with identical ones of other classes.
  `tools/audit_game_vtables.py` follows the jump and reads the slot as the
  base's, so only `tools/linked_data_accuracy.py` shows such an override
  missing ([REBUILD_GAPS.md](REBUILD_GAPS.md#linked-data-accuracy)).
- The 107 observed cpp and four header names are embedded-name evidence, not
  a complete original project. Nearby source references do not prove TU ranges.

BaseObject's matched declaration is under `src/krusty2/`. UIControl,
UIMultiState, physics and camera candidates retain offset-based names in
`samples/` until stronger type/ownership evidence exists. Filename skeletons
are generated under `generated/`, never counted as completed source.

```bash
python3 tools/find_class.py UIControl
python3 tools/discover_easy_targets.py --class UIControl
python3 tools/nearest_source.py 0x4703c0
make class-evidence msvc-artifacts manifest
```

## Type census

`tools/type_census.py` counts the descriptors in
`analysis/rtti_type_descriptors.json` and finds their definitions in `src/`.
It sorts every other class, struct or union by shape and evidence, not by
name; the first rule that applies wins:

| Category | Rule |
|---|---|
| com | at least half of its virtuals are `__stdcall`, or a COM type is a base |
| matrix | sixteen floats (`float[4][4]`, `float[16]` or a union of them) |
| vector | three floats, or an empty type derived from a vector |
| view | evidence ties it to an RTTI class, it or a base has virtuals, or its first field is a vptr |
| plain | anything else |

View evidence names the class: an RTTI base (`rtti_base`), virtuals named
like that class's slots at the same indices (`slot_names`), a member bound at
one of its slot functions (`slot_va`), a key bound at the same address as its
member, or naming the type where the other key names the class (`same_code`),
the same in a `link_aliases` pair (`link_alias`), or a pointer cast from it
(`cast`). Functions of 16 bytes or less and addresses shared by several
classes are skipped as linker folds. A tie is strong inference at best: the
type stands for that class (or a base of it), not member by member.

Current counts: 252 descriptors, 249 with a complete object locator
(GR_PixelString, GroundFogableObject and MovingPart only as bases). 247 are
defined in `src/`, each once, NullManager and SphereManager only in a
`.cpp`. The five CRT classes (`type_info`, `exception`, `bad_cast`,
`bad_typeid`, `__non_rtti_object`) are not. The 496 other names, each
defined once, are 22 views (21 tied to 14 RTTI classes; HitOwner to none:
[NAMING.md](NAMING.md#remaining-views-w6-t4) gives each one's reason), 30 COM (22 under
the DirectX 7 SDK's interface names, the Zone's ZoneScoreInterface, and
the units' own copies GuiDirectDraw, GuiDirectDrawClipper,
TerrainComObject, TerrainDirectDraw, TerrainDevice, ParticleDirect3D and
ParticleComObject: [UNITS.md](UNITS.md#directx-interfaces)),
35 vector, 4 matrix and 405 plain records. Eleven plain records are named or commented
like views: a hint only.

```bash
PYTHONPATH=. python tools/type_census.py [--json work/inventory/types.json]
```

## Allocation categories and source navigation

Categories identify accounting contexts, not exclusive source/class ownership.
Keep a many-to-many relationship. A label does not establish a filename or
justify moving source files.

| Command | Generated output | Purpose |
|---|---|---|
| `make categories` | `analysis/categories/` | Selector anchors and source/RTTI associations |
| `make category-contexts` | `analysis/category_contexts/` | One-hop context, reverse source lookup and category packets |

Both reproduce 52 literal arguments among 55 selector calls across 15 labels.
The allocation analyzer's narrower recognizer reports 45; these have different
scopes. All outputs are generated, hash-bound and ignored by Git.

```bash
python3 tools/build_categories.py --query Terrain
python3 tools/build_categories.py --query QuarryStuntEvent.cpp
python3 tools/build_category_contexts.py --category Terrain
python3 tools/build_category_contexts.py --source EcoSystem.cpp
python3 tools/build_category_contexts.py --address 0x005079f0
```

Use `--exe`, `--out` and the anchor tool's `--provenance` for other paths.
Queries read existing snapshots; absence is not an ownership conclusion.
Live analysis requires GNU objdump.

### Useful anchors

| Candidate | Evidence / interpretation |
|---|---|
| `0x0042f600` | Collision, CarProcedural.cpp and primary virtual use |
| `0x0045aad0` | EcoSystem.cpp and slot 12; [candidate](ECOSYSTEM.md) |
| `0x005079f0` | Terrain source/vptr clues; confirmed [destructor core](#terrain-cleanup-and-category-lifetimes) |
| `0x004857f0`, `0x00485830`, `0x00485870` | UI selections and GUIManager slots |
| `0x004de590` | QuarryStuntEvent.cpp orchestration selecting twelve categories |
| `0x00521050` | trkgame.cpp orchestration selecting Audio, Scene, Startup, UI |

One-hop clues include TextureMapManager.cpp, AuralScape.cpp, PCAudio.cpp and
krustyui.cpp. Shared callees retain every observed context. Do not propagate
labels to callees' callees, whole files, sibling methods or derived classes.

### Unresolved evidence

Arguments at `0x00401771`, `0x004dfa95` and `0x00500fca` remain unresolved.
Recognizers stop at unsupported writes, stack changes, calls, branch entries
and decoding gaps rather than substituting nearby strings.

Candidate bounds are heuristic. One-hop reachability before a local category
boundary does not prove runtime state: unknown callees may change it; exception
and indirect-call effects are unresolved. Primary-slot evidence excludes unchanged
inheritance; secondary tables are not flattened. [Lifetime checks](#terrain-cleanup-and-category-lifetimes)
independently refine selected candidates beyond this navigation map.

## Terrain cleanup and category lifetimes

Reviewed normal-control-flow evidence and C++98 candidates. The tool re-decodes
retail bytes; host models do not establish binary equivalence.

### What is actually established

Input `mcm2.exe` SHA-256:
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.

| Target | Reviewed extent (exclusive end) | Stronger identification |
|---|---|---|
| `0x0045aad0` | `0x0045add3` — 771 bytes / 214 instructions | EcoSystem primary vtable `0x00552508`, slot 12 |
| `0x005079f0` | `0x00507ba9` — 441 bytes / 137 instructions | Terrain destructor core, reached by its scalar deleting-destructor wrapper |

The tool verifies the whole input, each reviewed function range, the select and
restore helper ranges, the RTTI/table chain, the literal category strings, and
relevant call destinations. It re-decodes the input instead of consuming the
old context-map heuristics as authoritative function extents.

### Terrain destructor

The RTTI/wrapper chain identifies `0x005079f0` as the destructor core:

```text
Terrain RTTI -> primary vtable 0x0055825c
             -> slot 0: deleting wrapper 0x005059b0
             -> destructor core 0x005079f0
             -> base cleanup 0x00468d60

GameObject RTTI -> slot-0 wrapper 0x00468d40
               -> the same base cleanup core 0x00468d60
```

Terrain RTTI lists both GameObject and GroundFogableObject as direct bases. This
pass does not invent the second base's destructor or flatten the inheritance.
It identifies the observed GameObject cleanup call.

The normal path selects `Terrain` at `0x00507a29`, saves the previous index,
cleans up the members below, restores at `0x00507b84`, and calls the GameObject
base cleanup at `0x00507b93`. Its sole normal return is `0x00507ba8`.

#### Member responsibilities and order

| Offset | Observed use in cleanup |
|---|---|
| `+0xcb8` / `+0xcbc` | Pointer table / signed count; slot-2 member calls followed by freeing the table |
| `+0xc3c`, `+0x30` | Individually guarded slot-2 calls with receiver in ECX |
| `+0x540`, `+0x544` | Signed count and inline pointer sequence; null-checked slot-2 calls |
| `+0x44` | Prepare with flag 1, then reload/recheck the member and invoke slot 0 with flag 1 |
| `+0x34` | Slot-2 call with receiver on the stack, followed by explicitly zeroing the field |
| `+0xc10` / `+0xc14` | Count / table of raw blocks; individually guarded tracked-delete calls, then table free |
| `+0xc84`, `+0xc88` | Cached pointer: call body at `0x00401020`, then tracked deletion of the same pointer |

The table frees carry a literal `Terrain.cpp` source path and line values
`0x4b3` (1203) and `0x4d0` (1232). These are debug/allocation-call arguments in
the binary, not present-day line numbers in this repository.

Several details must survive reconstruction: the first table loop does not
check each element for null; counts and table pointers are reloaded around
callbacks; preparation can change `+0x44`, so the next call reloads it; only
`+0x34` is explicitly zeroed by this body. The cached standalone pointer is
retained across its destructor-like helper. Unknown capacities and pointee
classes remain unknown.

The stack-receiver slot-2 call is COM/IUnknown-Release-like, unlike the ECX
member calls. The exact interface is not established, so the model keeps these
as separate operations instead of naming it a specific DirectX interface.

### EcoSystem: three different category-lifetime exits

| Return VA | Direct normal-path observation |
|---|---|
| `0x0045aae8` | Global `0x0056a12c` is zero: return 1 before category selection |
| `0x0045ab16` | After selection and the first counter sample, member `+0x34` is zero: return 1 without a local restore call |
| `0x0045add2` | Main body completes, elapsed counter is stored, previous category is locally restored, then return 1 |

The previous index is saved at `0x0045aaf9` and reloaded into EDX at
`0x0045adb1` before the restore at `0x0045adc3`. A manual caller-frame review
places both accesses at entry-SP minus 16 despite their different ESP-relative
offsets. Terrain's corresponding saved value is at entry-SP minus 20. The tool
records those instructions but does not claim automatic stack/alias proof.

Do not silently add a scope guard which restores on all exits. It would change
the observed second path. Conversely, this static finding is not by itself
proof of a gameplay bug, a feasible state in real play, or the active global
category after unknown callees execute.

#### Timer helper

The helper at `0x004bfa80` calls three named imports:

```text
timeBeginPeriod(1)
value = timeGetTime()
timeEndPeriod(1)
return value
```

It is called twice on EcoSystem's full path; the difference is stored at
`0x0059aee8`. The early selected return takes only the first sample. The C++98
candidate in `TimerProbe.cpp` requires no redistributed Windows SDK headers.

With local clang-cl 17 targeting i686 MSVC ABI, it produces 29 bytes, equal in
length to retail, but matches only **23/29 positions (79.3103%)** after applying
all **three DIR32 relocations** to verified local import slots. **No bytes are
ignored. This is not an exact match.** Differences are register-move encoding
and instruction scheduling. This helper still needs authentic VC6 calibration.

### Reconstruction scope

`PilotModels.h` holds the Terrain normal-cleanup model. It excludes vptr setup,
exception machinery and actual base destruction. Member acquisition sites/types
remain unresolved. The full EcoSystem algorithm and its lifetime scenarios are
in [ECOSYSTEM.md](ECOSYSTEM.md); it is not yet an exact VC6 match.

`category_lifetimes.py` retains witness paths for normal select/restore exits.
It does not solve branch feasibility, callee effects, exceptions or stack-alias
proof. Unknown branches and limits remain explicit.

### Reproduce

```bash
make category-pilots           # Requires extracted owned EXE and GNU objdump
make category-pilots-probe     # Also compiles TimerProbe.cpp using clang-cl
make category-pilots-test      # No game, SDK or VC6 required
```

Direct invocation from any working directory:

```bash
python3 /path/to/repo/tools/review_category_pilots.py \
    --exe /private/game/mcm2.exe --compile-probe
```

Outputs are `work/category_pilots/pilots.json` and
`work/category_pilots/REPORT.md`. `work/` is already ignored by Git/Docker.
The JSON includes input/config/tool hashes, reviewed instructions, source
references, RTTI/wrapper checks, exit witnesses and strict timer-probe results.
The config is specific to this one reviewed build.

### Next work

Identify Terrain member types and acquisition sites in constructor/loading code.
Match its real cleanup function and the timer helper under VC6. Keep the normal
model as a behavior regression check, not proof of original-binary equivalence.

## Code and library ownership

Distinguish game reconstruction from external implementations without assigning
ownership from proximity or shared call targets. `tools/build_provenance.py`
reads imports/IAT slots, packaged DLL metadata, source strings, RTTI uses and
bounded decoded candidate ranges. It never loads the game or DLLs.

```bash
make provenance
python3 tools/build_provenance.py --exe /private/game/mcm2.exe
python3 tools/build_provenance.py --address 0x004a30c0
```

Python 3.10+ and GNU objdump are required. Generated `analysis/provenance/`
contains `provenance.json`, `imports.json`, `components.json`, `source_units.json`
and the report `analysis/provenance/REPORT.md`, bound to input/tool hashes. Use
`--game-dir` for separately stored DLLs. Unknown builds fail unless explicitly
allowed for exploration.

### Established boundaries

- Packaged blade.dll identifies itself as Microsoft Blade Software Rasterizer
  and supplies DirectDrawEnumerateA/DirectDrawCreateEx.
- The d3drm.dll import is D3DRMVectorRotate; a helper import does not establish
  use of the Retained Mode renderer.
- DSETUP, EBUEula, lang, SETUPENU and uilang are packaged support DLLs outside
  the EXE's normal import table. Their runtime roles are not established here.
- Common deleting-destructor target `0x004a30c0` performs application-side
  [allocation accounting](MEMTAG.md) and remains reconstruction work.
- Selected lower allocator routines are confirmed VC6 multithread CRT objects.
  The [CRT atlas](compiler/CRT_ATLAS.md) provides address-specific library evidence;
  the provenance generator does not automatically import it.

### Remaining uncertainty

Candidate entries and reachable ranges are heuristic, not a complete function
inventory. Decoded coverage is not decomp completion. Embedded paths may come
from headers/inlined code and do not establish original TU ranges.

Ownership and code role are separate: compiler-generated destructors can belong
to game classes; calling an API does not make the caller Microsoft code. IAT
slots are local pointer storage, not DLL addresses. Preserve shared/overlapping
ranges and unknown providers. Resolve COM interfaces, dynamic loads and switch
boundaries before claiming complete ownership or external call graphs.

Format reference: [Microsoft PE/COFF](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format).

## Published sources

Retail functions whose code follows code published between 1990 and 2000.
Each entry gives the evidence at the [AGENTS.md](../AGENTS.md) levels.

A published listing is external context:
- Names taken from it are provisional (tier 3).
- Its shape is a source form to try. Only retail's bytes confirm it.
- Where an entry says *from memory*, the listing was recalled from memory,
  not checked against a copy. Treat every claim about the published text
  there as unverified. What the bytes show is confirmed either way.

Writing a body in the published shape can decide register allocation. The
crash reporter went from 146/998 masked to 1290/1290 strict this way.
GetDXVersion went from 170/1011 to exact once its last block used the
sample's form.

### Identified derivations

| Retail VA | Function | Status | Published source | Evidence |
|---|---|---|---|---|
| `0x0045ff80..0x00460acb` | crash reporter (8 functions) | 8 of 8 exact | Bruce Dawson, ExceptionHandler.cpp (Game Developer, 1999) | Confirmed: literals `"errorlog.txt"`, `"Error creating exception report"`, the `"a Control-C"`..`"a Microsoft C++ Exception"` table, `" - file date is "`. See [EXCEPTIONHANDLER](EXCEPTIONHANDLER.md). |
| `0x00448560` | `GetDXVersion` | exact (was 170/1011) | DirectX SDK sample GetDXVer.cpp: the DirectX 6 body with the DirectX 7 SDK's DirectDraw7 test (from memory) | Confirmed: strings `DINPUT.DLL`, `DirectInputCreateA`, `DDRAW.DLL`, `DirectDrawCreate`, `DirectDrawCreateEx` (`0x00568d44..0x00568d98`). The test order and the 0x100..0x700 version codes are the sample's. The sample's last block matched. See below and [DEVICESETUP](DEVICESETUP.md). |
| `0x004a13e0..0x004a18e0` | `ZeroMatrix`, `IdentityMatrix`, `ProjectionMatrix`, `ViewMatrix`, `RotateZMatrix`, `MatrixMult`, `MatrixInverse` | exact | DirectX 5 SDK d3dutils.cpp; `MatrixInverse` has the shape of d3dmath.cpp's `D3DMath_MatrixInvert` (from memory) | Strong inference: the function order and bodies, with the differences listed in [MATRIX_UTIL](MATRIX_UTIL.md). No strings. |
| `0x004a2560` | `MediaControl::Open` | exact (was 53/646) | DirectShow SDK multimedia-streaming samples (ShowStrm: `OpenMMStream`, `RenderStreamToSurface`), whose `CHECK_ERROR` macro keeps each result in `hr` (from memory) | Confirmed: the call sequence through the `IAMMultiMediaStream`, `IDirectDrawMediaStream` and `IDirectDrawStreamSample` interfaces (CLSID/IID operands), and that keeping each result in `hr` matches. Provisional: that the code came from the samples. There are no strings, and the sequence is the documented API order. See below and [MEDIACONTROL](MEDIACONTROL.md). |
| `0x004af8e0` | `ReceiveMessages` | exact (was 274/338) | DirectX SDK DirectPlay samples' `ReceiveMessages` (Duel, DPChat): nested do/while around `IDirectPlay::Receive` (from memory) | Confirmed: NetThread.cpp `__FILE__` `0x0056ec6c` at lines 221/223, `DPERR_BUFFERTOOSMALL` (0x8877001e) and `DPERR_OUTOFMEMORY` (0x8007000e) compared and stored, `DPRECEIVE_ALL`; Strong inference: the loop shape is the sample's, because it alone reproduces retail's jump threading |
| `0x00460ae0`, `0x00460b50` | square-root mantissa table and its lookup | exact | Paul Lalonde and Robert Dawson, "A High Speed, Low Precision Square Root", Graphics Gems I (1990) (from memory) | Provisional: a 256-entry table over the top mantissa bits and the exponent's low bit, then a halved exponent. No strings. See `src/krusty2/FastMath.cpp`. |

### GetDXVersion `0x00448560`

Retail has the sample's declarations, test order and failure blocks.

Changes from the sample, each confirmed from retail's bytes:
- A third pointer reports whether `"Blade.dll"` loads. Blade.dll is loaded
  on NT 5, and on Windows 9x in place of DDRAW.DLL when present.
- NT 5 reports 0x700 without probing DirectDraw.
- A failed DDRAW.DLL load returns without FreeLibrary.
- Failed Surface3 and Surface4 queries also release the surface.
- 0x501 for builds above 1353 is tested after the Surface3 query.
- There are no OutputDebugString strings in retail's data.
- There is no DirectMusic test.

Kept from the sample, also confirmed from the bytes:
- NT below 4 clears the platform output, not the version.
- DINPUT.DLL is freed before `DirectInputCreateA` is tested.

My recollection is that the DX6 sample reports 0x501 on NT 5 and does not
release the surface after a failed Surface3 query. Neither point is checked
against a copy.

Load-bearing forms, each measured as strict bytes:

| Form | Score |
|---|---:|
| DirectDraw7 test as the sample's two early-return blocks | 1011/1011 |
| the same test as `if (create != NULL && SUCCEEDED(...))`, nested ifs or an `hr` temporary | 165-170/1011 (1006-1015 bytes) |
| `LOWORD(dwBuildNumber) > 1353` instead of `& 0xffff` | 835/1011 |
| no `pSurf->Release()` on the Surface3 failure | 808/1011 |
| without the sample's `= 0` initialisers | 1011/1011 (does not matter) |

The DirectDraw7 block is the function's last. Its form still moves the zero
constant between `edi` and `ebp` for the whole function.

Source: `src/krusty2/DetectDirectX.cpp`. The file name is ours.
Calibration case `DetectDirectX.cpp 0x448560 GetDXVersion`.
`tests/test_device_setup_behavior.py` compares 720 scenarios with retail.

### MediaControl::Open `0x004a2560`

The DirectShow SDK samples check each call through
`CHECK_ERROR(x)`, which is `if (FAILED(hr = (x))) goto Exit;` (from memory).
Retail's Open keeps the signed tests and the zero tests that the bytes show,
and its single failure label calls `Release`. Keeping every result in a
local `hr` gives retail's registers. The tests themselves are unchanged.

| Form | Score |
|---|---:|
| results tested directly (`if (call < 0)`) | 53/646 (656 bytes) |
| results kept in `hr`, height stored before width | 642/646 |
| results kept in `hr`, width stored before height | 646/646 |
| the zero tests also through `hr` | 646/646 (does not matter) |

`tests/test_media_control_open_behavior.py` compares 11,125 scenarios with
retail. Calibration case `MediaControl open`.

### ReceiveMessages `0x004af8e0`

The DirectPlay samples drain the receive queue with two loops (from
memory): an inner `do { ... } while (hr == DPERR_BUFFERTOOSMALL)` that frees
and reallocates the buffer and sets `DPERR_OUTOFMEMORY` when the allocation
fails, and an outer `do { ... } while (!FAILED(hr))` that dispatches each
message. VC6 threads the constant results through both loop tests. That
gives retail's single buffer load at the loop head and its jump targets,
which no single-loop form reached.

Changes from the sample, each confirmed from retail's bytes:
- The buffer and its size are file statics (`0x006886d8`/`0x006886dc`), and
  the size static is cleared before the allocation and set after it.
- The buffer is freed only when non-NULL, through `DebugFree`/`DebugMalloc`
  with NetThread.cpp lines 221 and 223.
- Every message of 4 or more bytes goes to one dispatcher,
  `HandleReceivedMessage` `0x004afa90`; there is no system/player split here.
- The whole loop runs under the network critical section, with two
  invalid-interface returns before it.

| Form | Score |
|---|---:|
| one `for (;;)` loop with a reassigned buffer local (the earlier form) | 274/338 (339 bytes) |
| about 1800 single-loop, goto and label-only renderings | at most 274 |
| the sample's nested do/while, the statics used directly | 338/338 |
| the same with a buffer local reloaded at the top of the outer loop | 338/338 |
| a `goto` past both loops on a failed allocation, `while (1)` with `if (hr < 0) break;` | 338/338 |

Source: `src/krusty2/NetThread.cpp`. Calibration case
`NetThread.cpp NetThread.cpp 0x4af8e0 DirectPlay receive loop`.
`tools/emu_diff.py` ran 4000 cases against retail with 0 mismatches.

### Surveyed, nothing found

Searched in retail's code, strings, tables and imports:
- **CRC32, Adler-32, MD5, zlib and IJG JPEG.** No polynomial tables,
  constants or version strings.
- **PNG and RIFF/WAVE readers.** The WINMM imports are only the aux, mci and
  time functions, so there is no `mmio` wave reader such as the SDK's
  wavread.cpp.
- **The ANSI C `rand` constants.** They are present only in the CRT
  (`0x00534c25`).

The TGA, BMP and LZW code has its own `__FILE__` units and is already exact
([TGAFILE](TGAFILE.md), [FONTTEXTURE](FONTTEXTURE.md), [LZW](LZW.md)).
Nothing ties it to a published listing.

Compared with the DirectX SDK samples (from memory) on 2026-11-29:
- **DirectDraw/Direct3D enumeration.** `PCVideoCard`'s display, device and
  mode callbacks, the texture- and Z-buffer-format callbacks of
  `PCRenderTarget` and `EnumerateDisplays` `0x004c9600` (the SDK pattern
  of `DirectDrawEnumerateExA` from `"ddraw.dll"` with a fallback) are
  already exact. Nothing is left to convert.
- **DirectInput.** The joystick, mouse and keyboard enumeration callbacks
  and device setup are exact. The joystick's buffered and immediate reads
  are not exact, but they are game code with no sample counterpart.
- **DirectPlay.** The Net.cpp session, player and service-provider
  enumeration callbacks are exact. `ReceiveMessages` is converted above.
  `NetworkInterface::DispatchMessages` `0x004aced0` (361/370) is the game's
  own ring dispatcher: six forms of its system-message block gave 82-232.
- **DirectSound.** `PCSoundInterface::SetPrimaryFormat` `0x004be910`
  stays at 108/158. The SDK documentation's `PCMWAVEFORMAT` block (zeroed with `memset(&format, 0, 16)`,
  then tag, channels, rate, bits, block align, bytes per second; from
  memory) in all 48 orders of the field stores gave at most 108.
- **ddutil, dsutil, d3dtextr.** Not present. Retail imports no
  `CreateCompatibleDC`, `StretchBlt`, `BitBlt`, `GetDIBits`,
  `FindResource`/`LoadResource`, `mmio*` or `LoadBitmap`. Its one
  `LoadImageA` call loads the window icon (`Main.cpp`). So `DDLoadBitmap`,
  `DDCopyBitmap`, dsutil's resource wave loader and d3dtextr's
  bitmap-to-surface copy cannot be linked in.
- **`PickDevice`** (`0x004ccbd0..0x004cde20`) is exact. Its list-box
  windows are the game's own.

### Reproduce

```bash
python tools/match_one.py src/krusty2/DetectDirectX.cpp 0x00448560 1011 '?GetDXVersion@@YAXPAK00@Z' -q
python tools/match_one.py src/krusty2/MediaControl.cpp 0x004a2560 646 '?Open@MediaControl@@QAEPAV1@PAXPBDP6AXPAVUIDialog@@@Z2@Z' -q
python tools/match_one.py src/krusty2/NetThread.cpp 0x004af8e0 338 '?ReceiveMessages@@YAJI@Z' -q
python -m unittest discover -s tests -p test_device_setup_behavior.py
python -m unittest discover -s tests -p test_media_control_open_behavior.py
```

## External references

These resources may be useful, but they are **not ground truth** for the MCM2 code decomp unless independently validated against the retail files/binary.

### Motocross Madness file formats

- Repository: https://github.com/AlexKimov/motocross-madness-file-formats
- Scope: community reverse engineering of Motocross Madness series data formats.
- Potential MCM2 value: `DAT2.bt` plus `DecodeRES.1sc` / `unpackDAT2.1sc` for resource data.
- Policy: keep this as a light-touch asset/data-format reference; do not import its assumptions into C++ class/layout/function reconstruction without binary evidence.

### MSVC under Wine patterns

These are implementation references for the **general** “copy an installed MSVC tree to Linux and invoke it via Wine” workflow, not MCM2-specific evidence:

- https://github.com/fekir/wine-cl
- https://github.com/mstorsjo/msvc-wine

The bootstrap keeps its own minimal wrapper because VC6 is much older than the toolchains those projects primarily target.

### VC6 SP3 file-version reference

- Archived Microsoft KB Q230733: https://helparchive.huntertur.net/document/104797

Use it to check the SP3 compiler component versions, then rely on MCM2 byte matching as the final toolchain test.
