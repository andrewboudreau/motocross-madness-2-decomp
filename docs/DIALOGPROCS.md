# dlgprocs.cpp, InGameProcs.cpp, NetProcs.cpp and OptionProcs.cpp

These files hold dialog procedures. Each one is a slot-29 override of a
UIDialog subclass named by RTTI, plus a few helpers. The sources are
`src/krusty2/InGameProcs.*` and `NetProcs.*`; `DialogProc.h` declares
what both use. That covers the slot-29 event record, the dlgprocs.cpp calls
`0x004526b0`/`0x00452930`/`0x00453090`, and the inline-constructed
ChoiceDlg (vtable `0x00551cb0`, "messbox2.dtm") and SessionDlg
(`0x00555408`, "messbox1.dtm").

Names: the event record's members (`code`, `controlName`, `kind`, `dialog`,
`gui`, `control`, `key`, `handled`) follow how gameui.cpp's senders fill
them; `DialogEventKind.h` names the kinds. The dialogs' helper methods are
named after what their bodies do, as their header comments record
(`FillProfileList`, `OpenPage`, `ListGhosts`, `PaintPlateNumber`, ...).
The members inherited from UIDialog (+0x2c `parentDialog`, +0x30
`guiManager`, +0x34 `guiUser`, +0xc4 `openingMenu`, +0x110
`dialogBackground`, ...) come from UIDialog.h's 0x7f58-byte layout
([GAMEUI.md](GAMEUI.md)); the derived classes declare only their own members
from +0x7f58 (`samples/gameui/UIDialogLayoutProbe.cpp` checks their sizes).
The procedures are `HandleEvent`, overriding UIDialog's virtual slot 29
(so they mangle as `UAE`); the names are provisional.

**InGameProcs.cpp** (`0x004886e0..0x0048963b`). Evidence: the `__FILE__`
literal at `0x0056c5cc` (xref `0x00488928`). It starts where GUIManager.cpp
ends. The `$E` initializers at `0x00489640` open the next unit
(InputDevice). It holds the slot 29 of ExitDlg, ContinueDlg and VCRDlg,
plus VCRDlg's slot 10, its toggles `0x004894c0` and the replay time format
`0x00488bd0`.

**NetProcs.cpp** (`0x004ae460..0x004af672`). Evidence:
- **`__FILE__`:** the literal at `0x0056eb2c`, xrefs from `0x004ae64d` to
  `0x004af306`.
- **`.data`:** starts at `0x0056eadc` with the baud table, after Net.cpp's.
- **`.bss`:** `0x006886b8..0x006886cc`, between Net.cpp's and
  NetThread.cpp's globals.

It holds the slot 29 of HostJoinDlg, SerialPopupDlg, TCPAddressDlg,
SessionDlg, WaitOrCallDlg, ConnectErrorDlg and PlayerRemovedDlg. It also
has the session join `0x004ae460` and the network drop and ensure
functions `0x004aef40`/`0x004aefa0`. The serial helpers at
`0x004ae2f0..0x004ae454` map baud, parity and other settings. Their original TU
ownership remains unproven. The complete strict group now
lives in `src/krusty2/NetComPort.cpp`; see [serial conversion](NETCOMPORT.md).

Exact: all 16 functions (6 and 10). Source forms needed:
- `_stricmp` calls take the literal first.
- ExitDlg's two notification branches are written out in full, and VC6
  merges their tail.
- WaitOrCallDlg sets `event->field_0x20 = 1` in both branches.

Header changes, all layout-preserving:
- GameUi.h's UIControl derives from GameObject, as RTTI
  UIControl does.
- UIDialog.h, TrackGame.h and RaceView.h gained the members these
  procedures use.
- FollowCamera.h befriends VCRDlg, as Camera.h does for its readers.

**OptionProcs.cpp** (`0x004b1ec0..0x004b5a5d`). Evidence:
- **`__FILE__`:** the literal at `0x0056f57c`, referenced from
  `0x004b4734..0x004b5119` with line pushes 979..1123.
- **RTTI:** the vtables of OptGameSettingsDlg, OptGraphicsDlg,
  OptAdvancedGraphicsDlg, OptSoundDlg, OptControlsDlg, OptGarageDlg,
  OptMessagesDlg, OptionsDlg, GlobalSettingsDlg and ConfirmRestoreDlg,
  whose procedures fill the range.
- **Start (strong inference):** a set of kVec3 `$E` at
  `0x004b1ec0..0x004b1ffb` writes bss in this file's run
  (`0x00688778..0x00689110`). ObjectPlacement.cpp's own set ends at
  `0x004b1ebb`.

The option pages edit copies of TrackGame's settings blocks. `0x004b4280`
copies +0xc24, +0xf98, +0xfc4, +0xfe0, +0x1550 and +0x19d4 into the file's
globals with `rep movsd`. OptionProcs.h declares the globals with
TrackGame.h's `TrackGame*Options` types, whose sizes are those `rep movsd`
counts.

The dialogs' constructors are inline in OptionProcs.h: OptionsDlg's
HandleEvent (`0x004b4280`) and OpenPage (`0x004b4ab0`) and
GlobalSettingsDlg's HandleEvent allocate the dialogs and write their
vtables after UIDialog's constructor. OptionsDlg is 0x7f70 bytes
(SelectGamePicProcs.cpp's allocation at `0x004f8047`).

Exact: 36 calibration cases. These are the eight `$E`, ten slot-29
procedures, five slot-31 handlers, OptControlsDlg's slots 22 and 23 and
eleven helpers. Source forms needed:
- Name compares use `_stricmp` and `_strnicmp`.
- An inline drop-down accessor reads control +0x1fc, and an inline lookup
  (`BikeClassOf`) walks the bike-class table `g_BikeClassEngineSizes`
  (`0x0056cb6c`: 125, 250, 400, 500, 600). The same loop appears inline in
  many files (`0x00419bfe`, `0x0044f00c`, ...).
- `0x004b3aa0` nests `__min(__min(...))`.
- OptControlsDlg slot 22 `0x004b5600` ends each branch with its own
  `EndInputWait(); return 1;`; one shared tail swaps `this` and the list
  box between ebx and ebp.
- `0x004b5760` sets `kind = 1` after `code` in each mouse branch; one store
  at the join swaps the code and row + 1 between esi and edi.

Header additions:
- GameUi.h: control slots 55-66, list rows and fields.
- UIDialog.h, TrackGame.h, KrustyUI.h and JoystickDevice.h: new members.
- InputDevice.h befriends OptControlsDlg.

### Inherited option-dialog synchronization

Five option-dialog classes inherit the existing `UIDialog::SyncValues`
implementation at `0x00470050`. Their former declarations incorrectly
introduced separate overrides with no source definitions. Removing those
declarations makes the compiled primary vtables refer to the supplied base
method without adding wrappers or new function bodies.

| RTTI class | Primary vtable | Slot 31 |
|---|---|---|
| OptionsDlg | `0x00551b18` | `0x00470050` |
| GlobalSettingsDlg | `0x00555604` | `0x00470050` |
| ConfirmRestoreDlg | `0x005559a0` | `0x00470050` |
| OptAdvancedGraphicsDlg | `0x00555580` | `0x00470050` |
| OptMessagesDlg | `0x0055570c` | `0x00470050` |

This connection follows decoded RTTI's direct `UIDialog` base at offset zero,
the primary complete-object locator and slot position, and the complete
24-byte base implementation. That body invokes the optional callback at
`+0xd0` with the dialog and synchronization flag. The shared address alone is
not the inheritance evidence; the class relations and matching slot are also
required. The other five option-page synchronization overrides remain intact.

`tests/test_dialog_sync_inheritance.py` reparses the pinned retail RTTI and
slot words, compiles the six affected/provider units with authentic VC6, and
checks their actual vtable relocations to `UIDialog::SyncValues`. A compile
fixture checks the inherited member-pointer ownership and all five object
sizes, including OptionsDlg's first page at `+0x7f58`. All **593 strict
calibration cases** in those units remain exact, including the complete base
provider. The real link removes exactly five missing decorated names, reducing
563 unresolved symbols to 558, with none added. This verifies the source
connection; interactive menu behavior remains a separate runtime gate.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_dialog_sync_inheritance.py -v
```

**dlgprocs.cpp** (`0x0044b0a0..0x00455d9f`, `src/krusty2/DlgProcs.*`).
Evidence:
- **`__FILE__`:** the literal at `0x0056963c`, xrefs `0x0044b317..0x00455151`.
- **Literals and RTTI:** its literals run from "LstProfiles" (`0x00569300`)
  to "GoLink" (`0x0056a094`), followed by its dialogs' type descriptors.
- **Start:** dirlist.cpp ends at `0x0044b09f`. The first functions are
  qsort comparators that only this file pushes.
- **Past the last xref:** DemoDlg, TransDlg and Exit1Dlg have their slots in
  `0x00455a10..0x00455d9f`.
- **End:** `0x00455da0..0x00455ddf` initializes EcoSystem's bss and is left
  to EcoSystem.cpp.

Its four kVec3 `$E` pairs sit mid-file (`0x00453d50..0x00453e8b`), and
earlier code reads them.

Exact: 89 calibration cases. They cover the slot 29 procedures and helpers
of the main, single-player, profile, intro, credits, loading, ghost and
replay, choice, edit-box, demo, transition and exit dialogs; the six
Load*Dlg constructors; the cdecl menu helpers `0x004526b0` and
`0x00453090`; and the eight `$E`. SPBikeRiderDlg slot 22 `0x0044fab0` and
`0x004500d0` are bodies that the MP and pro circuit bike dialogs share.

ChoiceDlg `0x00455700` now has typed parameters, so InGameProcs.bindings.json
carries its new mangled name.

Also exact (8): SPEventDlg slot 29
`0x0044d950`, its helpers `0x0044dfc0` and `0x0044e3e0` and slot 31
`0x0044e6c0`; SPBikeRiderDlg slot 29 `0x0044ef70` and `0x004500e0`; profile
creation `0x00451b80`; race start `0x004536e0`. Source forms needed:
- A per-branch scoped buffer (the 32-byte seed text in slot 29) keeps VC6
  from merging the branch tails.
- The bike-class apply loop is DialogProc.h's macro
  ([DialogProc.h](#dialogproch)).
- The bike view distance is `(x*x + y*y) + z*z`.
- `0x004536e0`'s switch cases are written in the order 3, 5, 0, 4, 1, 2.

Not exact: MainDlg slot 29 `0x0044b200`
([MainDlg::HandleEvent](#maindlghandleevent)). Exact through source shapes
with entries under Functions: SPBikeRiderDlg slot 10 `0x0044fae0` since
2026-11-28 ([SPBikeRiderDlg::Tick](#spbikeriderdlgtick)), and SPRaceInfoDlg
and MPRaceInfoDlg slot 29 `0x004507a0` and `0x004513a0` since 2026-12-07
([SPRaceInfoDlg::HandleEvent](#spraceinfodlghandleevent)).

The shared bike-class engine-size table now has a canonical source definition
in `src/krusty2/BikeClassData.cpp`: five 32-bit integers
`125, 250, 400, 500, 600` at retail `0x0056cb6c`. Its existing declaration and
six consuming translation units are unchanged. `tests/test_graphics_state.py`
checks all 20 retail bytes, writable COFF data storage, the exported symbol
and absence of dynamic initialization. In retail the table lies inside
KrustyBike.cpp's `.data` (strong inference); the file keeps it until that
unit defines the record that follows it
([KRUSTYBIKE.md](KRUSTYBIKE.md#owner)).

## DialogProc.h

The header declares what the dialog procedures share.

- `APPLY_BIKE_CLASS` is a macro because retail's code counts the
  bands with the caller's own loop counter. The bike dialogs of
  dlgprocs.cpp, SelectGamePicProcs.cpp and ProCircuitProcs.cpp each repeat
  the block.
- HandleMenuCancel `0x004526b0`, HandleMenuOk `0x00452930` and
  HandleMenuMiddle `0x00453090` are cdecl functions in dlgprocs.cpp's code,
  near its line references at `0x00452b8e` and `0x004531dc`.
- ChoiceDlg's constructor is inline: ExitDlg's procedure allocates 0x7f58
  bytes for it and writes the vtable after UIDialog's constructor. Its
  HandleEvent is `0x004555b0`, in dlgprocs.cpp.
- SessionDlg's is inline too: HostJoinDlg and WaitOrCallDlg allocate 0x7f58
  bytes for it. Its type descriptor `0x0056eb10` is in NetProcs.cpp's data.

## DlgProcs.h

The header declares dlgprocs.cpp's dialogs with their constructors inline,
as retail has them: KrustyUI::OpenMenu (`0x00499b20`) constructs MainDlg,
UserNameDlg and RemoveProfileDlg in place, and it allocates MainDlg's 0x7f80
bytes and SinglePlayerDlg's 0x7f64. SPBikeRiderDlg::MarkPendingRelease is
`0x004d72a0`, among ProCircuitProcs.cpp's code: the linker folded it with
PCCentralBikeRiderDlg's identical override.

### DemoDlg

DemoDlg's constructor is declared `inline` in DlgProcs.h and defined in
DemoDlg.h, which bikerace.cpp includes ([BIKERACE.md](BIKERACE.md) has the
construction evidence). Any inline body in DlgProcs.h, even an unused one,
changes VC6's code for SelectGamePicProcs.cpp's FillFileList `0x004f17a0`
(that file includes the header); a declaration does not. Its destructor is
the implicit one, folded: the scalar deleting destructor `0x0049bdb0`, which
TransDlg's binding shares.

## InGameProcs.h

The header declares InGameProcs.cpp's dialogs with their constructors
inline, as retail has them: KrustyUI::OpenMenu (`0x00499b20`) constructs
ExitDlg and ContinueDlg in place, and BikeRace's `new VCRDlg` expands
VCRDlg's (RestartRace `0x00420650`, bikerace.cpp line 0x1073; for Create,
line 0x2ff, see [BIKERACE.md](BIKERACE.md)). Besides VCRDlg, FormatTime's
callers are dlgprocs.cpp's GhostFilesDlg::AddGhostFile (`0x00454919`) and
ReplayFilesDlg::AddReplayFile (`0x00455427`).

## NetProcs.h

The header declares NetProcs.cpp's dialogs with their constructors inline,
as retail has them: KrustyUI::OpenMenu (`0x00499b20`) constructs
HostJoinDlg, SerialPopupDlg, TCPAddressDlg, WaitOrCallDlg, ConnectErrorDlg
and PlayerRemovedDlg in place.

HostJoinDlg tests its openingMenu (+0xc4) for kMenuHostJoin85d (0x85d):
then Join stays enabled and asks for a TCP/IP address (kMenuTCPAddress);
otherwise Join is greyed out and a one-second timer refreshes the session
list, where a double click joins. Which connection each id stands for is
not established.

## Loading-progress dialog connection

`KrustyUI::progressDialog` at +0x490 now has type `UIDialog*`. LoadingDlg's
582-byte event handler at 0x00451020 stores its receiver there at 0x0045113f
and clears it at 0x004511f2. Retail RTTI identifies LoadingDlg's UIDialog base
at offset zero. The implicit derived-to-base assignment preserves that address;
the obsolete empty `UnknownGameUiPage` declaration is removed.

EventManager and KrustyUI therefore call the existing full 200-byte
`UIDialog::FindControl` at 0x0046ebf0. Their binding destinations are unchanged.
`tests/test_progress_dialog_connection.py` checks retail RTTI, lifecycle stores,
native member/layout/conversion assertions and actual caller imports. All 506
strict cases across EventManager, KrustyUI, DlgProcs and GameUi remain exact
with relocations resolved. Run it with `VC6_ROOT` and `MCM2_EXE` configured:

```powershell
python -m unittest discover -s tests -p test_progress_dialog_connection.py -v
```

The isolated real build compiled 197/197 units and reduced unresolved symbols
from 540 to 539, removing only the obsolete FindControl name. This connects
the loading-progress receiver; it does not establish working menus or startup.

## Functions

The tagged definitions of dlgprocs.cpp, then InGameProcs.cpp, in retail
order. Scores are matching bytes under `vc6_o2_mt` with relocations
resolved.

### COPY_TEXT

The truncating copy is a macro: retail evaluates `source` twice, once for
the length and again for the copy, which a function would do once.

### MainDlg::HandleEvent

`0x0044b200`, 5232 bytes, tagged `//! nonmatching`: 972/5292, 1371 of 1381
instructions aligned, census score 0.984 (2026-12-07). The profile-delete
branch (event code 0x32) declares the `name` and `path` buffers it alone
uses, where they were at function scope: VC6 then shares one slot between
the two ConnectionInfoType[5] arrays and the frame is retail's 0x6c4, so the
body equals retail's up to +0x24b (`tools/mutation_search.py` found it;
either buffer moved alone gives the same strict count and score). Before:
962/5292 and 0.956, first divergence the `sub esp` (0xc64), 62 instructions
differing as is and 13 with frame slots and registers masked, now 23 and
11. The notes below describe the 0xc64 frame.

The same cases, calls and strings;
retail shares one frame slot between the two ConnectionInfoType[5] arrays
(frame 0x6c4), VC6 gave each array its own slot (frame 0xc64), so
every later frame offset differed. Retail also keeps the constant 1 in edi
through the MenuSingle branch (`mov edi, 1` at +0x24d, then six `push edi`
and the `movieRestartPending` store at +0x268) where VC6 here pushes and
stores the immediate. One array at
function scope is constructed at entry
(worse) and one array in a braced kDialogCommand case is worse. In probes VC6
SP3 shares disjoint slots for POD arrays, constructor-only arrays and scalar
objects with destructors, but never for two arrays whose element has a
destructor (sibling blocks, else-if chains, switch cases, sequential blocks,
try, same name, inline virtual InfoType destructor), so the source shape that
lets retail share them is still unknown. Retail's unwind map (FuncInfo
0x00560770, 16 states) places both arrays at [ebp-0x5ac] (states 1 and 0xc)
and every `new` temporary at [ebp-0x6d0]. Also 0xc64 here: each array block
moved into a static inline helper (both inline, slots still separate), a
wrapper struct holding the array, scalar destructor objects in place of the
arrays, the blocks as switch cases, sequential blocks, nested depths, a loop
body, a try block, the helper returning early or allocating first, and the
flags /Od /Ox /O1 /Og /Oy- /Ob0 /Ob2 /Gy /Oa /Ow /GF /Gf /Zi /Gs. Only /GX-
shares the slot (it drops the unwind states). ButModem returns from inside its
loop once the modem connection is set up: retail destroys that block's array
on two paths (three ??_M calls in all, the found path jumping straight to the
epilogue), which `break` merged into one (tools/reference_diff.py). With
`return` both OpenExitDialog calls and every g_kbGame load stay
apart as in retail; aligned instructions 1293 -> 1342 (regmasked hunks 44 ->
37), strict unchanged because the frame still differs.

Tried on 2026-12-07: each array is already declared in the block that uses
it (the `EnsureNetworkInterface()` block and the ButModem branch), and the
frame stays 0xc64. Retail's unwind actions for states 1 and 0xc are the same
call: `??_M` on `[ebp-0x5ac]` with 0x120-byte elements, a count of 5 and the
element destructor `0x00523c80` (`mov [ecx], 0x551c20; ret`). Also 0xc64:
the MenuMulti array declared at the top of the `if (multiMenuOpen)` block
(742/5288), a different name for that array (962), and the ButModem array
declared before the `userNameDialogOpen = 1` store (998 strict, but 35
differing instructions against 29 and 1359 aligned against 1369). Retail
schedules that store between the constructor's argument pushes, so it
comes before the `??_L` call in the source.

2026-12-20 (census 0.984, shift-normalised 0.960): the constant-1 register
and the `repe cmpsd` operand order have no merged tail. The loop-close scan
(a `jcc` out of a loop then a `jmp` back, PlaceNear's do-while shape) finds
retail's loop bottoms in ours (2 each). It stays.

### SPBikeRiderDlg::Tick

`0x0044fae0`, 1235 bytes, exact since 2026-11-28: a `(float)` cast on each
D3DRMVectorRotate angle (no code; one IL unit per arm) places each LookAt
copy's `mov edi, esp` late as in retail. Without the casts it is scheduled
early (1181/1235). Inferred from the bytes, as for PCCentralBikeRiderDlg's
Tick `0x004d72c0`.

Forms tried before: the same flow and x87 code; only the scheduling of the
by-value Vector3 copies passed to the
camera's slot 29 differs (retail takes `edi = esp` after the camera and vtable
loads and loads z before storing y). A pointer, reference, `this->`, explicit
copy, cast or camera local for the argument leaves it; a user-defined Vector3
copy constructor copies before the camera is evaluated (worse). Also
unchanged: inline helpers taking the camera and the vector (const reference,
by value, pointer), a `Vector3(viewTarget)` temporary, parentheses, and the
declaration count (0..63 prepended typedefs); a `Vector3(x, y, z)` temporary
is much worse. In probes VC6 interleaves the copy like retail only when the
destination pointer lands in a scratch register; with it in a callee-saved
register (edi, `this` live afterwards) it takes the pointer first and copies
x, y, z in order, whatever the struct type. VC6 gives retail's order when the
callee is one load (EventManager slot 10 0x0045f200,
`podiumCamera->LookAt(podiumFocus)`, is exact) or when the camera comes from a
separate tested block, a volatile local or a register source pointer, all of
which add code; with the two-load chain LpGame->ui->garageCamera it takes
edi = esp first. Also 1181: compiler flags (-G3/-G5/-Ox), float[3]/union
arguments, `(camera = ...)->` and a function-scope camera, the target declared
at any scope; `eye[1]` gives retail's `add edi, 0xc` but moves earlier
registers (183). The same copy differs in 0x004f8820 (SelectGamePicProcs) and
0x004d72c0 (ProCircuitProcs). Also 1181 or worse (11 forms): a comma
expression, `1 ? camera : 0`, `&*camera`, `camera + 0`, inline helpers taking
the KrustyUI and the vector (by value or const reference), an inline camera
getter with or without a redundant test, a `*(Vector3*)&` argument and a
qualified `Camera::LookAt` call. Mechanism (2026-10-16): the
difference is VC6's Pentium scheduler, whose region is the whole basic block
(calls are not barriers). A label (or `goto l; l:`) between the SetFrame call
and the slot-29 call in both branches makes all three dialogs' copies exact
(0x0044fae0 1235/1235). No label-free construct split the block ({}, if (1),
do/while (0), switch, empty inline call, (void)x, dead copies), so the
original had some code-free block boundary there; a bare label is a
matching-only form and is not applied. An inline helper wrapping
both calls with `goto look; look:` between them is also exact (1235/1235), the
same label moved into a helper, so not applied. Without the label the helper
(const reference or pointer target, void or int result, one helper per call)
gives 1181, by value 74; so do branches that fold after inlining or
propagation (an `int look = 1` parameter or local, `static const` flag, `if
(look) {}`) and `for (;;) { ...; break; }`, `while (1)` and `if (LookAt(..))
{}` around the slot-29 call; tests on `this`, `&viewTarget` or a target
pointer add code (109-523). Copy forms, all 1181 unless noted: a
`const Vector3&` local passed by value, that reference copied into a named
local first, a named copy assigned after its declaration, and a `pointer ?
viewTarget : viewTarget` argument in the drag branch only (pointer is known
there, so the test is threaded away). The same ternary in both branches, or on
previewDragging or frameTime, keeps a real test (75-295). Repeated `if
(pointer)` or `if (dx == dx)` tests ahead of the slot-29 call are also
threaded away and leave the block unsplit (1181); an `if (!previewDragged)`
test on the member is reloaded (801). The reference, named-copy and
threaded-ternary forms also leave 0x004f8820 (1214) and 0x004d72c0 (1233)
unchanged. 2026-11: the scheduler works on blocks of a bounded tuple count,
and both Tick branches sit exactly at the bound; retail behaves as if each
held one more tuple (one extra store ahead of the slot-29 call gives retail's
order too, and is as matching-only as the label). Looked for that tuple in the
inline maths the branches expand, all 1181 unless noted:
VectorDifference/VectorSum taking pointers, returning const, building `Vector3
r(...)`, through float locals or operator[] (by-value parameters 267-397, a
named result filled member by member 490-514); the `turned *= viewDistance`
scale as an inline helper taking a value or pointer (a `const float&`
parameter 376) or through a `float distance` local. None changes the slot-29
schedule.

### SPRaceInfoDlg::HandleEvent

`0x004507a0`, 1668 bytes with its jump tables. The entry covers
MPRaceInfoDlg::HandleEvent (`0x004513a0`, 2012 bytes) too: the same calls,
strings and list columns. In the race-time loop retail computes `lea
[TrackGame+0x570]` in the loop test and reloads eventManager through that
address at the top of the body (SP) or for the position read after the
outOfRace test (MP); with every buffer at function scope VC6 reuses the
pointer the test loaded (589/1668 and 595/2012), and the loops after it
differ from there on.

Exact since 2026-12-07 (inferred from the bytes): the loop declares its
`time` and `best` buffers in its body, in MP in the block of racers still in
the race. An array declared in a block makes VC6 reload a field read through
a pointer at the block's first read while it keeps the field's address from
the test; the frame does not change. Which arrays the original declared
there is not visible in the bytes; `time` and `best` are the two only this
loop uses, and their declaration order does not matter. MP's arrays in the
loop body rather than the block give 1686/2012 (the outOfRace test then
reloads too). A plain `int` declared there does not do it, and neither do
inline helpers, nested blocks or a `while` loop.

Forms that compiled the same before (589 and 595): `continue` on the +0x24
test, an `EventManager* const&` or `EventManager**` alias (forwarded away), an
entry reference or pointer, a TrackGame local, `(int)` casts, `(results +
i)->`, `(&results[0])[i]`, `(*&eventManager)->`, a reversed or unsigned
comparison and an inline `Events(TrackGame*)` accessor. A TrackGame local
assigned in the loop test is far worse (142 of 1672). Reading the position
through `(EventManager* volatile&)LpGame->eventManager` gave 1659/1668
for SP (2026-10-12): retail's load is an ordinary one, scheduled after `lea
ecx`, which a volatile load does not allow.

### MPRaceInfoDlg::HandleEvent

Exact the same way as [SPRaceInfoDlg::HandleEvent](#spraceinfodlghandleevent),
whose entry covers both: here `time` and `best` are declared in the block of
racers still in the race.

### VCRDlg::OnControlPress

It calls GameObject's OnControlPress directly, skipping the overrides of
UIDialog (`0x0046a780`) and UIControl (`0x00471fd0`). Its body is
`0x00532890`, among Wrecker's code: the linker folded it with Wrecker's
identical override ([WRECKER.md](WRECKER.md)), so its place in
InGameProcs.cpp is unknown
([definition order](UNITS.md#definition-order)).
