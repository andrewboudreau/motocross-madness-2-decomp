# KrustyUI

RTTI: `KrustyUI : GameObject : BaseObject` (vtable `0x0055488c`; 0x1364
bytes, the size TrackGame slot 4 allocates). Its `DebugFree` calls
pass `D:\aardvark\VC\krusty2\krustyui.cpp` as `__FILE__` (`0x0056d67c`),
which confirms the original translation unit's name. Canonical source:
`src/krusty2/KrustyUI.h` / `krustyui.cpp`. A few methods are named
after their bodies (`ShowScene`, `HideScene`, `OpenExitDialog`, `Shutdown`,
`LoadGarageTables`); the rest are provisional.
TrackGame keeps it at +0x56c (`ui`).

## Extent

`0x004987f0..0x0049bf0b`. The first function is the constructor; the unit
ends with the shared dialog deleting destructor and its vector set:

- `0x0049bdb0` is `Exit1Dlg`'s scalar deleting destructor (strong
  inference): krustyui.cpp instantiates `Exit1Dlg` (`0x0049a4a0`), the
  compiled body matches, and the linker kept this copy for 70 dialog vtables.
  It calls the folded implicit destructor `0x00450fc0` (`jmp 0x0046a070`).
- `0x0049bdd0..0x0049bf0b` initialize the per-file vectors (0,0,0)
  `0x0067c418`, (1,0,0) `0x0067c428`, (0,1,0) `0x0067c458` and (0,0,1)
  `0x0067c3f8`. `0x00498cf0` reads the zero vector (`0x00498eac`), its own
  function-local statics sit between them in `.bss` (`0x0067c408`,
  `0x0067c438`, `0x0067c448`), and `.CRT$XCU` entries 163-166 follow
  the set at 159-162 (`0x004986b0..0x004987a0`, just before the
  constructor).

## Field names

| Offset | Name | Evidence |
|---|---|---|
| +0x2c | `gui` | the GUIManager built by constructor `0x00485190`; every dialog is shown through it |
| +0x30 | `returnMenu` | dlgprocs.cpp saves `currentMenu` here for events 0x104/0x105 and later reopens it |
| +0x34 | `previousMenu` | `OpenMenu` copies `currentMenu` here before opening menu 0xd0 |
| +0x3c | `currentMenu` | `OpenMenu` stores its argument here |
| +0x40 | `replayAvailable` | BikeRace `0x00420b00` sets it after closing a replay VCR; the results dialog then shows "ButViewReplay" |
| +0x44 | `demoEnded` | BikeRace sets it at race end while +0x4a8 is set; `DemoDlg` slot 10 consumes it and ends the dialog |
| +0x48/+0x4c | `manufacturers`/`manufacturerCount` | `LoadBikesAndRiders` appends one entry per `Manufacturer_%02d` section of bikes.pb |
| +0x50/+0x54 | `bikes`/`bikeCount` | one entry per bike of those manufacturers |
| +0x58/+0x5c | `riders`/`riderCount` | one entry per `Rider_%02d` section of riders.pb |
| +0x60 | `entries` | the track list counted by +0x64 (`entryCount`); `0x0049ba70` appends rows whose `scene` (+0x04), `series` (+0x08) and `fileName` (+0x14, the .env name) come from SelectGamePicProcs.cpp |
| +0x468 | `garageCamera` | made current while the garage scene (+0x464) is shown |
| +0x46c/+0x470 | `riderPreview`/`garageCharacter` | dlgprocs.cpp SPBikeRiderDlg slots 13 and 10 |
| +0x474 | `garageFocus` | the garage scene's look target (the dialog procs aim the camera at it) |
| +0x490 | `progressDialog` | dlgprocs.cpp stores the dialog that owns "ProgressBar" and clears it on close |
| +0x494 | `savedInputContext` | `ImmAssociateContext`'s result (dlgprocs.cpp), restored by EventManager `0x0045e710` |

## Menu ids

`OpenMenu` stores its argument at +0x3c, constructs one dialog per id and
passes the id on to ShowDialog; dlgprocs.cpp's button handlers
(`0x004526b0`, `0x00452930`, `0x00453090`) switch on it too.
`src/krusty2/MenuId.h` names each id after that dialog's RTTI class
(`kMenuMain` 100 = `MainDlg`, `kMenuExit` 0x191 = `ExitDlg`, ...; tier 2).
Ids that share a dialog (0x85c/0x85d, 0x866-0x868, 0x910/0x911,
0xbb9-0xbbb) keep their number as a suffix, as does 0x88e, which opens one
of four dialogs; what tells the shared ids apart is not established. Ids
OpenMenu has no dialog for (0xc9-0xcd, 0xd0, 0x104, 0x105, 0x10e, 0x12c)
stay numeric.
krustyui.cpp, dlgprocs.cpp, EventManager.cpp, ProCircuitProcs.cpp,
NetProcs.cpp, InGameProcs.cpp, TrackRecord.cpp and trkgame.cpp use the
names (trkgame.cpp's calibration is byte-identical with the header).
Including the header in SelectGamePicProcs.cpp, at any position and even
with no use, changes VC6's code for `FillFileList` `0x004f17a0`, so that
file keeps the numbers.

## Header shapes

`KrustyUIGuiManager` and `KrustyUIGuiUser` (KrustyUI.h) are typedefs of
GUIManager and GUIUser, kept for the bytes (W6 T2, 2026-12-08). The
`edit_box_draw_compare` fixture includes KrustyUI.h, and two typedefs
fewer change its Setup (3 bytes from +0x133; it holds only at k = 0..7
and 13, [ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#directx-interfaces)).
bikerace.cpp sees them too: two fewer there put BikeRace::CreateRacers at
k = 18, where it has 13394 of 13428 bytes; with CarProcedural.h's alias
gone as well (k = 17) it holds, and the fixture is the only object that
changes.

## Status

Exact (43 functions, including the open-menu routine `OpenMenu` `0x00499b20`):
- the constructor `0x004987f0`. Eight 8-byte `{int, char}` records at
  +0x634 have an inline constructor, so VC6 emits the clearing loop before
  the vtable store; the body then clears the other fields in retail order;
- the scalar deleting destructor `0x00498880` and the destructor
  `0x0049b470`. The destructor runs `0x004999b0`, then frees the
  DebugMalloc'd buffers at +0x48, +0x50, +0x58 and +0x60 (retail lines
  1306–1309);
- `0x004999b0`: the shutdown step. It calls the cdecl `SetTaskSwitchAllowed(0)` (`0x005053b0`,
  TaskSwitch.cpp),
  calls the GUI's `0x00485d50` unless Game+0x2d5 bit 1 (shutdown) is set,
  and releases +0x464;
- `0x0049b530`: tells the "ProgressBar" control of the +0x490 page 1;
- `0x0049bb80`: frees +0x60 (line 1453) and clears it and +0x64;
- the cdecl GUI progress callback `0x0049bda0`, which tail-calls the mode
  object's `0x00523580`. It is the unit's last function before the shared
  dialog destructor; the source defines it before Create, which needs its
  declaration;
- the overrides of slots 4 and 5 (base tail calls), 10, 18 (returns 1),
  23 (clears +0x4a4), 24 (message 0x101 sets the network object's +0x10)
  and 25 (also forwards the value to the +0x464 scene);
- `0x004999f0` and `0x00499a20`, which show and hide the +0x464 scene and
  set the owner render target's camera (+0x468, or none);
- `0x00499b00` and `0x00499b10`, which call the GUI's `ShowCursors`
  `0x00486630` with 1 and 0;
- `0x0049a4a0`, which disables the "MediaControl" objects, hides the
  cursors and opens `Exit1Dlg` ("Exit1.dtm", line 836);
- `0x0049ba70`, which appends a 0x54-byte entry (five ints and a 64-char
  name) to the +0x60 list through gameui.cpp's resize helper `0x0047b570`.
  It returns `++count - 1`;
- `0x0049b020`, which fills an array with distinct random short strings from
  `0x0068a498`, probing a DebugCalloc'd used-table (lines 1120/1157);
- `0x0049a540`: reads `presets.pb` (`Category_%d` limits, `HPSum`,
  `MinRange`, `Weight`, `RPM%05d` bands and three presets per class) into
  the garage tables, or sets the defaults;
- `0x0049b560` / `0x0049b7f0`: copy a bike or rider name and return 1 when
  it is an archive entry or a file (prefixed `Res\` without a directory);
  otherwise they pick a random available bike (+0x50) or rider (+0x58);
- `0x0049bbb0` / `0x0049bc50`: record the race in the high-score tables at
  TrackGame+0x3400 (table 0, then 1 and 2 by laps 5/10 or, in modes 0 and 4,
  by the +0x140 setting 5.0/10.0);
- the garage scene `0x00498cf0` and its six empty exit handlers
  `0x00499920`–`0x00499970` ([BuildGarageScene](#krustyuibuildgaragescene));
- `0x0049bdb0` and the eight `$E` thunks/bodies `0x0049bdd0..0x0049bed0`.

The garage's `LightEmitter` and `LightManager` calls join the existing
canonical implementations directly: constructors `0x0049deb0` (227 bytes)
and `0x0049e390` (78), `LightEmitter::Create` `0x0049e230` (348), and
`LightManager::AddLight` `0x0049e470` (23). The allocations are respectively
0xac and 0x11c bytes; retail RTTI gives each a nonvirtual `GameObject` base
at offset zero. `Create` retains its eleven arguments and pointer return;
`AddLight` stores the emitter in the manager's array and sets its owner at
+0xa4. No adapter bodies or duplicate light objects are introduced.
`tests/test_garage_light_connections.py` compiles the real caller and
providers, verifies all five complete bodies against retail with resolved
relocations, and checks native sizes, registration fields and base-pointer
conversions against the retail inheritance records. All 72 KrustyUI and
LightEmitter calibration cases remain strict. These four connected symbols
do not complete the garage's remaining character and shadow dependencies.

The bike and rider loader `0x0049a8b0` and the AI racer picker `0x0049b0d0`
are exact too ([LoadBikesAndRiders](#krustyuiloadbikesandriders),
[PickRandomRacers](#krustyuipickrandomracers)). The implicit `Exit1Dlg`
destructor `0x00450fc0` (`jmp 0x0046a070`) is registered from the same file.

`0x004988a0` (`Create`, TrackGame slot 4's initialiser, 1104 bytes) is exact
in `krustyui.cpp`. It loads 36 short strings (resources 5000–5035) into
`0x0068a498`, the GUI scale (0xfed) and font (0xff2, else "Arial"), creates the
GUI (line 121), loads `ui`, `ui\wait.tga` and `ui\uires.res`, restores
"MRUProfile" and "JoystickFilter", and offline opens `Intro1Dlg` (line 201).
SetUp takes ten arguments and -1 goes to AppendSibling separately (see
[GUI connections](GUIMANAGER.md)). The register-choice levers, ruled-out forms
and its native startup comparison are in [GUI startup](#gui-startup-operation).

The GUI page and control classes are declared in
`src/krusty2/GameUi.h`, not `KrustyUI.h`. Declaring them in a header
that trkgame.cpp includes disturbs TrackGame slot 1 (see
[TrackGame](TRACKGAME.md)). For the same reason the +0x48/+0x50/+0x58 list
entries, `KrustyUIModelRecord` and `KrustyUIBikeRecord`, are defined in
SelectGamePicProcs.h; KrustyUI.h only declares them.

`0x00499b20` (2432 bytes, exact): opens menu `id` through a sparse switch
that allocates 18 dialog classes (MainDlg, LoadingDlg, NetProcs/InGameProcs/
ProCircuitProcs dialogs, ...). Their headers gained inline constructors
(`UIDialog(1, "<name>.dtm")`); UIDialog.h declares the 0x7f58-byte layout
they are allocated with.

## Functions

### RandomUnit

`RandomUnit()` returns `(float)(rand() * (1.0f / 32768))`. The explicit cast
is what keeps VC6 from folding the scale into a following constant (`* 36`)
or reordering it after a variable factor (`* (count - 1)`).

### KrustyUI::BuildGarageScene

`0x00498cf0` (3114 bytes, exact) builds the garage scene at +0x464
(`garageScene`) on the first call with 1 or -1 (camera, light manager and
three lights, the "UIgarage.mcf" and "UIRider.mcf" characters, a
ProjectedShadow and its D3DIMSoultreeShadow) and with 2 or -1 later loads
every bike model ("Animations\UIbike\%s", "WaitB") with its plate number
once. The characters and the shadow are their own classes; the lights use
`LightEmitter.h`.

Retail quirk: the shadow's SetLight takes the key light's vectors
(`keyLightPosition`, `keyLightDirection`), not `shadowLightPosition` and
`shadowLightDirection`, which are set just before it for nothing else. The
mirrored pair (`mirroredLightPosition`, `mirroredLightDirection`) is the key
light's position moved 24 units along x and its direction to the focus; no
light takes it.

The six statics were named by retail offset (`s408`..`s488`) until W6 T7;
the names follow their uses. The rename reorders them within the unit's
`.bss` (same size); the data comparer still finds every bound symbol equal.

Its six static vectors have an empty destructor (`UnknownKrustyUIVector`, a
`Vector3` subclass), which gives the six empty exit handlers
`0x00499920`–`0x00499970` (also exact, `_$E14`..`_$E19`). The wrapper keeps
a placeholder name: no string or symbol names it.

Source shapes: one function-scope 260-byte buffer; the render target read
through a cast each time (a local adds a register copy); and an inline
helper, `KrustyUIAddLight`, for "add the light when there is one". Written
out at its three sites, VC6 forms the bike loop's addresses as
[offset + list] instead of [list + offset].

### KrustyUI::LoadBikesAndRiders

`0x0049a8b0` (1897 bytes, exact) loads `bikes.pb` and `riders.pb` into the
+0x48/+0x50/+0x58 lists: only manufacturers 3 and 7, their bike 2, and riders
42 and 44 are read. Each file's entry count is a local of its own `if` block;
the two share one frame slot, which is what puts the manufacturer index at
`[esp+0x1c]` below the bike count at `[esp+0x20]` as in retail (a single
function-scope count swaps them; docs/VC6_FRAME_LAYOUT.md).

### KrustyUI::PickRandomRacers

`0x0049b0d0` (916 bytes, exact; calibration case `KrustyUI random AI bikes
and riders 0x49b0d0`) picks distinct random bikes and riders for the AI. The
class 1/2 test is one `||` of two `&&` pairs; if/else, goto and ternary forms
of it lay the second arm out before the probe loop, retail after it.

## GUI startup operation

`KrustyUI::Create(RenderTarget*, int)` is canonical in
`src/krusty2/krustyui.cpp` and matches retail strictly. It connects the
render target to the GUI, loads UI strings and settings, restores the profile
and joystick preference, loads the bike/rider tables, and optionally opens the
intro dialog. The retail diagnostic path is
`D:\aardvark\VC\krusty2\krustyui.cpp`.

### Complete body and generated support

The full retail body begins at `0x004988a0` and ends with `ret 8` at
`0x00498ced`: **1,104 bytes**. The next function starts immediately at
`0x00498cf0`. Every direct branch is checked against decoded instruction
boundaries. Its three indirect calls are Release through slot 2 and the
registry string/flag callbacks through slots 23 and 22.

The retail exception handler at `0x0054be71` uses the two-state FuncInfo at
`0x00561d60`. The two complete cleanup funclets at `0x0054be40` and
`0x0054be57` are 23 and 26 bytes and call placement delete with allocation
lines 121 and 201. The source's two corresponding unwind states and cleanup
destinations are independently checked. All 36 direct dependency-call/jump
sites across the body, cleanup funclets and handler are verified before the
private reference calls are redirected.

Authentic VC6 SP3 `/O2` emits the full **1,104 bytes strictly exact**, both
in `krustyui.cpp` (calibration case `KrustyUI create 0x4988a0`) and in the
standalone unit the behavior test builds from the same text. Two source
shapes decide the register choice from the scale store on:

- The tooltip store holds `gui->GetUser(0)->userToolTip` in a named `view`
  local before clearing `enabled` (872 to 1,087 matching positions).
- The tool-tip bold, font-size offset and sound-volume stores go through
  small inline setters taking `(GUIManager*, value)`. VC6 then evaluates the
  value before loading `gui`, as retail does; plain member stores load `gui`
  first (1,087 to 1,104).

The setters are file-local with provisional names. As `GUIManager` members in
`GUIManagerCore.h` they also match, but the added declarations shift the
declaration-count-sensitive `PCStartupDlg::AddCircuitRow` (`0x004d59a0`,
756 to 747). Inert or worse forms: a `float` field type for `+0x3d0`,
`if (scale)` or `0.0f != scale` tests, bit-copy or const-reference setters
(1,105 bytes), every one of the 720 local declaration orders, a volume local or
if/else volume, and manager, keyboard, user or mode locals.

The inline `Intro1Dlg` construction emits its primary vtable and two methods.
All 32 table destinations are checked against retail table `0x005548fc` at
object offset zero. Slot zero selects the deleting wrapper at `0x0049bdb0`,
whose direct destructor call reaches `0x00450fc0`. The full **30-byte deleting
wrapper and five-byte destructor match strictly**, including relocations.
That caller/table evidence supplies the class identity; the shared five-byte
address alone does not. The standalone object has no CRT initializer.

### Functional build review

`tests/test_krusty_ui_create_behavior.py` runs **13,540 native scenarios**
against the pinned complete retail operation. The test copies `Create` and
its three setters unchanged from `krustyui.cpp` into a unit named
`krustyui.cpp` with the declarations they need, so the scripted fixture can
supply every other boundary. That object is linked whole, including its
inline-constructor support, and is checked strictly exact first. It uses VC6
`/O2`; the independent fixture uses `/Od`. The actual linked VC6 CRT
string and numeric conversions and C++ exception dispatcher execute for both
paths. Production has no retail dispatch or fallback.

The fixture compares every byte of the UI, two distinct game views, two GUI
objects, intro storage, users, tooltips, displays, controls, networks,
joysticks and resource managers, plus the full 36-by-16 resource-name array.
It records these states at every dependency boundary and at completion,
together with ordered arguments, receiver identity, allocation ownership,
return value, exception/fault information and x87 status. The external object
storage is a bounded fixture view, not proof of every runtime object's layout.

Two narrowly checked representations are normalized: the diagnostic filenames
of the retail and source allocator calls, and the intro object's validated
source/retail vptr addresses in comparison snapshots. The executing objects
retain their actual vptrs. Test-only C++ GUI/UIDialog constructors exercise
the genuine compiler constructor/unwind ABI; unused virtual slots fail
immediately if called. They do not claim to implement the real GUI lifecycle.

Coverage includes:

- **12,288 settings combinations**, varying all eight option bits, resource
  lengths through the full 128-byte response buffer, missing/present font
  and scale strings, empty/NONE/mixed-case/127-character fonts, tooltip bold,
  joystick presence, UI animation/sound/tooltips, intro requests and lobby
  state. Every resource-name slot is compared, including truncation at 15.
- Exceptions and four mutation modes at every observed dependency boundary
  in representative complete traces. Mutations switch the global game and
  resource manager, change UI settings, substitute the active GUI, and remove
  network/joystick pointers. This checks the caller's cached values and reloads.
- Both allocation failures, both constructor exceptions and their placement
  deletes, signed volume/filter extremes, and all four x87 rounding modes.
  Independent outcomes require the expected successful state, the explicit
  release on AppendSibling failure, and the correct allocation remaining
  alive after each constructor exception.

Null GUI allocation reaches the scripted SetUp boundary, whose context store
at `+0x18` produces the observed write fault. Removing the joystick during
the registry callback exposes the subsequent null receiver and the scripted
setter's byte write at `+0x5d5`. These dependency effects are modeled from the
existing source; the comparison does not execute the complete real SetUp or
device implementation. Failed intro allocation reaches ShowDialog with null,
whose return is scripted. No unobserved success semantics are inferred from
those cases.

GUI rendering, resource archives, profile files, registry APIs, input
devices, actual helper lifecycles and live menu navigation remain outside the
scripted dependency boundary. The function's finite behavioral evidence does
not establish a working source-built game.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_krusty_ui_create_behavior.py -v
```

## Garage preview construction and plate painting

KrustyUI's garage builder now constructs the existing D3DIMSoultreeCharacter
class and calls Character::AdvanceMotion. Its plate painter and the single-player,
pro-circuit and multiplayer plate dialogs share the existing painter declaration
and call its model-typed PaintNumber method. The BikeRace setup sample uses that
same declaration and model boundary.

| Existing provider | Retail address | Complete strict bytes |
|---|---:|---:|
| D3DIMSoultreeCharacter constructor | `0x004455b0` | 195 |
| Character::AdvanceMotion | `0x004a6bb0` | 1293 |
| BikeNumberPainter constructor | `0x00417500` | 97 |
| BikeNumberPainter destructor | `0x00417570` | 7 |
| BikeNumberPainter::PaintNumber | `0x00417670` | 1157 |

No provider body changes. Six unresolved call-view names are replaced by these
existing definitions; the void-pointer PaintNumber name was shared by three
dialog translation units.

### Character boundary

The complete retail garage builder (`0x00498cf0`, 3114 bytes) allocates three
0x240-byte characters and calls the constructor at `0x004455b0`. The canonical
class has that same native size and its model pointer at `+0x1a0`. Retail RTTI
identifies Character as a nonvirtual base at offset zero, while GameObject is
a separate virtual base. The allocation's primary result is explicitly cast
back to KrustyUI's existing field/virtual-call view. No virtual slot or field
declaration is changed.

Each of the three AdvanceMotion calls retains `0.03f, 0, 0` and the primary
receiver. The provider's complete 1293-byte body remains strict exact. This
connection does not validate the rest of the garage's model loaders, shadows
or scene ownership; those retain separate incomplete declarations/providers.

### Painter declaration and lifetime

`BikeNumberPainter.h` declares the complete 0x2c-byte painter class, after
CameraRect.h and PCTextureMap.h. Its sheet is at zero and its ten digit
widths begin at four. SelectGamePicProcs.h includes the same header (until W4 U6
it included a `BikeNumberPainterCore.h` with only the class), not a reduced duplicate; KrustyUI's obsolete local painter class is
removed. Constructor and destructor signatures are unchanged.

The painter is nonpolymorphic and has no recovered RTTI or original class name.
Its name and file grouping remain provisional. The constructor's actual resource
load and width stores, complete caller stack layouts, and unchanged cleanup
destinations establish this connection independently of a shared short address.

PaintNumber takes a primary D3DIMSoultreeObject pointer, not a texture pointer.
The old opaque values come from preview characters' `+0x1a0` model field or
race models. Explicit boundary casts retain those addresses. The strict provider
walks model materials and LOD surfaces, paints procedural textures, and updates
plate UVs. The caller comparisons preserve those input pointers and plate numbers.

### Validation

`tests/test_garage_preview_connections.py` passes **320 strict comparisons**
(including KrustyUI::Create, now exact in krustyui.cpp, and InterpolatePose,
now exact in Motnctrl.cpp) and preserves **five complete partial-function
fingerprints** of BikeRace sample methods. All five providers
are checked in their actual production objects with complete COFF extents and
resolved relocations. Retail constructor/allocation counts, native layouts and
absence of the six retired imports are also checked.

The native fixture links the complete actual BikeNumberPainter production object
and runs **192 lifetime cases**. It checks every constructor field and resource
argument, texture Release receiver, call order, ordinary cleanup, cleanup during
a C++ exception, and absence of cleanup when resource loading throws before the
constructor completes. Resource loading and Release are scripted test boundaries;
an unexercised graphics helper fails immediately if called. This does not execute
DirectDraw painting or validate the full garage scene.

Private before/after comparison in
`work/game-build/garage-round20/object-preservation.json` preserves all **1792
non-debug sections and 11879 relocations** across ten source/sample objects.
External names are normalized only for the six connections; reordered defined
records and local targets are compared by symbol identity and offset. Full
section contents, relocation sites, types and raw addends remain unchanged.

Before the game linked, the isolated real build `build-zp7xjvwm` compiled
**205/205 translation units** and removed exactly six unresolved names: **483 to
477**, with none added. This does not establish startup, rendered menus or
racing.

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python tests/test_garage_preview_connections.py -v
```
