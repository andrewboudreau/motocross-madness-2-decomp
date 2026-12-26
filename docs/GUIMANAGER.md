# GUIManager.cpp

`src/krusty2/GUIManager.h` / `GUIManager.cpp`. Evidence: the
`__FILE__` literal `D:\aardvark\VC\krusty2\GUIManager.cpp` (lines 672,
1140/1144, 1639, 1890/1898), containerlist.h lines 59/71, and RTTI for
GUICursor : GameCursor, GUIManager, UIDlgContainer, ToolTip,
GUIInputDevice, GUIUser and HiResMeter. The TU runs from `0x00484dd0` to
`0x004886df` (strong inference: its `.CRT$XCU` initializer entries
`0x0056623c..0x0056624c`, the four vector constants' and the HiResMeter
global's (`0x00488340`), its `.data` from "GroundFog" `0x0056c338` to the
HiResMeter strings (`0x0056c540`), and InGameProcs.cpp starting at
`0x004886e0`). Methods
whose bodies are unambiguous are named for them (`OpenDialogResource`,
`GrabBackground`, `CreateFilledTexture`, `CreateCursor`, `AcceptDevice`,
`ToolTip::ShowText`, ...). Methods that other files call through
KrustyUI.h's alias keep their provisional names, and so do the remaining
members.
Named members: `setupPalette` (+0x38) and `setupCallback` (+0xd4) hold
`SetUp`'s palette and last argument; `paletteChanged` (+0x1f0) is set by
`0x00486150` with the palette, cleared by slot 10 and makes `0x00485bd0` wait
three frames. GUIUser: `pointerX`/`pointerY` (+0x34/+0x38, copied from the
pointer device by `0x00487620`), `controlDown` (+0x3c, 32 flags that UIDialog
slots 23 and 22 set and clear by control index), `pendingHoverControl` and
`pendingFocusControl` (+0x1cc/+0x1d0, stored by `0x00487730`/`0x00487790`
and applied by `UpdateFocus` through `SetHoverControl`/`MoveFocus`) and
`hoverControl` (+0x1d8, what those two methods last set).

GUIManager owns the dialogs, the background image and screen grab, the
tool-tip font, the cursors and up to four GUIUsers; each GUIUser routes
input devices (a `ContainerList<GUIInputDevice*>` at +0x1e0), focus,
hover/capture, IME state, a ToolTip and a GUICursor. HiResMeter is the
"MS Timers" overlay at `0x0067b468` (Game.h's `g_HiResMeter`
points to it); its timer fields are named after the overlay's column header
(`callsThisTick`, `msThisTick`, `peakMs`, ...). KrustyUI's former
`KrustyUIGuiManager` / `KrustyUIGuiUser` declarations now alias
GUIManager / GUIUser. Their unchanged canonical class declarations live in
`GUIManagerCore.h`; Windows drawing types remain in `GUIManager.h`.
KrustyUI.h only forward-declares the shared classes, so unrelated TrackGame
consumers do not acquire additional GUI definitions. The unit's first
function, GroundFogableObject's FogVertices `0x00484f10`, finds the fog
object under the game's object root (Game+0x34) by its class name
"GroundFog": FindByClassName matches the class list GameObject keeps at
+0x28. GroundFog has no RTTI, so GUIManager.h declares only the members
FogVertices reads.

Exact: 100 calibration cases, among them `OpenDialogResource` `0x00485c80`
(its `new` allocates the 0x7f58-byte UIDialog that UIDialog.h declares),
[SetUp](#guimanagersetup), the focus move `0x00487870`, whose IME switch is
written as
`if (a && !strcmp(a, "0123456789")) EnableImeInput(0); else EnableImeInput(1);`
(retail has one call site per value), and the tool tip's
[ShowControlToolTip](#tooltipshowcontroltooltip) and
[ShowText](#tooltipshowtext).
The dialog is a plain `UIDialog*` everywhere; `FindSectionObject` returns the
dialog's `Sound*`. Near misses, in retail order in GUIManager.cpp and tagged
`//! nonmatching`: the screen grab
[CopyScreenToTexture](#guimanagercopyscreentotexture) and
[SetPointerDevice](#guiusersetpointerdevice). HiResMeter slot 8
`0x00488440` uses `rdtsc` in retail. The unit reads the counter with inline
assembly ([GAME.md](GAME.md#game-tick-and-profiling-calibration)), and the body, before ClearTickTimes
`0x00488510`, is strict exact; GUIManager.cpp tags it `//! asm`.

## Functions

### GUIManager::SetUp

`0x004853b0`, exact. Its font-size parameter is a `short`. VC6 copies a
sub-int parameter at entry, so its argument slot is the second dead slot
handed out (after `target`'s), and the ControlInterface pointer is homed
there, as in retail; with an `int` parameter the slot frees only at the
font-size store and the pointer takes `target`'s slot
([FRAME_LAYOUT.md](compiler/FRAME_LAYOUT.md)). GUIManager.cpp tags it
`//! codegen`.

### GUIManager::CopyScreenToTexture

`0x00486170`, near miss: strict 284 of 896 bytes, 219 of 286 instructions
aligned, 888 bytes compiled (re-measured 2026-12-07), tagged
`//! nonmatching`. Retail keeps three more stack locals and returns the new
texture from edi. The extent, the behaviour review and the forms tried are
in [GUIMANAGER.md](#forms-tried-1).

2026-12-20: shift-normalised 0.622 against the census 0.702 (19 of 28
jumps on target). The ebx zero register and the 0xb0 frame are the open
items listed under [Forms tried](#forms-tried-1); neither is a merged-tail
choice, so CROSS_JUMP.md names no form. Stays.

### ToolTip::ShowControlToolTip

`0x00486b10`, exact. The pointer branch copies the device's `POINT` and
then moves it down (`position.y += 16`). VC6 expands the copy into two
loads and folds the `+= 16` into the second, and the copy takes no turn in
its scratch-register rotation: the control's bottom then loads into eax
after the x store, and the call gets the text in eax and `&position` in
edx, as in retail. Component assignments (ternaries or if/else) hoist the
bottom load into edx and swap the two (89/106;
[GUIMANAGER.md](#retail-and-source-evidence)).
GUIManager.cpp tags it `//! codegen`.

### ToolTip::ShowText

`0x00486b80`, exact. The padded width and height are written back into the
`SIZE` (`size.cx = width; size.cy += 2;`), two dead stores retail keeps;
GUIManager.cpp tags it `//! retail-quirk`. The width limit is a named local
(`int limit = target->targetWidth - 2;`, retail's `sub eax, 2`; the
repeated expression is CSE'd as `add eax, -2`).

### GUIUser::SetPointerDevice

`0x00488120`, near miss: strict 46 of 52 bytes, 16 of 18 instructions
aligned, equal size (re-measured 2026-12-07), tagged `//! nonmatching`.
Retail materialises `device ? owner : 0` before the zero test; VC6 threads
the ternary's null arm into it. The forms tried are in
[GUIMANAGER.md](#forms-tried).

2026-12-20: by [CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule) this is
not a merged tail: neither build duplicates a tail, and the difference is
VC6 threading the ternary's null arm into the zero test. Shift-normalised
0.846 (2 of 4 jumps on target). The forms below cover every arrangement of
the two tests; stays.

## Shared caller connections

KrustyUI, BikeRace, EventManager, TrackGame and dialog consumers now use the
canonical manager declarations. Eight distinct production imports resolve
to existing GUIManager.cpp providers: OpenDialogResource, CloseDialogResource,
FindInputDialog, GetUser, CreateCursors, ShowCursors, ReleaseBackground and
EnableWindowClipper. The separate ShowDialog alias joins the existing canonical
name; the independently validated ShowDialog body is now supplied as described below.
Thus this slice removes nine unresolved identities while supplying eight
previously disconnected implementations.

Retail constructor/allocation evidence fixes GUIManager at `0x3e0` and GUIUser
at `0x1f4`. Consumers preserve userCursor `+0x30`, userToolTip `+0xc0`, the
manager's keyboard device `+0x30c` and four users `+0x330`. Dialog pointers use
UIDialog at the method boundary; still-provisional dialog subclass views use
explicit casts rather than asserting their complete inheritance. TrackGame's
slot-26 dispatch is named by the shared base declaration, MarkPendingRelease.

KrustyUI::Create (`0x004988a0`, canonical and exact in krustyui.cpp) expresses SetUp's actual ten arguments (`ret 0x28` at
`0x004857ea`) and AppendSibling's separate second argument, -1. Retail calls
SetUp at `0x00498a6b`, then pushes its returned object and calls AppendSibling
at `0x00498a73`; the -1 was pushed before SetUp's argument list. The font-size
argument is a short, and GUIUser::AcceptDevice receives GUIInputDevice* and
returns int. The float font-size adjustment uses the existing four-byte
storage through an explicit float view; the canonical member layout is
unchanged.

`tests/test_ui_connections.py` compiles the real callers and providers,
checks these layouts and retail setup calls, and distinguishes production
connections from sample-only startup calls. Full calibration preserves every
previous strict retail function. No additional dialog bodies or startup
implementation are admitted by this declaration consolidation.

## ShowDialog implementation and validation

`GUIManager::ShowDialog` at `0x00485a70` is implemented in the canonical
`src/krusty2/GUIManager.cpp`, immediately before AttachDialog. Differential
validation found and corrected a concrete argument error: after a successful
virtual slot-27 call, retail passes the sixth ShowDialog parameter (`c`) to
AttachDialog. The former sample passed the second parameter (`a`). At
`0x00485b79`, the retail load from `[esp+0x38]` with a 32-byte fixed frame
selects `c`; slot 27 still receives `a`.

All 341 compiler-reported function bytes match retail with all eight
relocations resolved. Independent retail control-flow analysis reaches exactly
132 instructions covering `[0x00485a70, 0x00485bc5)`. Both exits are `ret 0x20`,
at `0x00485b96` and `0x00485bc2`; there is no tail or indirect jump. Eleven NOPs
separate the completed body from the separately called AttachDialog entry at
`0x00485bd0`. The old 345-byte sample range ended inside that padding. The
regression asserts the full reachable extent, both returns and the entire gap;
its extent is not chosen by trimming compiler output to a requested size.

`tests/test_gui_show_dialog_behavior.py` compiles the real production translation
unit and a temporary extraction of the same source function with VC6 SP3. It
requires each independently emitted body to match all 341 retail bytes with
relocations resolved and a compiler-reported extent. The extraction is linked
to the finite test fixture so its six dependencies can be scripted without
conflicting with their production definitions. No duplicate sample body remains.
The test verifies the retail hash and control flow, extracts the reference only
into a temporary file, and redirects its eight direct calls to the same scripted
dependencies. The real virtual slot-27 dispatch remains intact. Reference code
and dependency substitutes are used only by the test executable.

The native comparison passes 34,560 scenarios: all low-six-bit flag values,
null/distinct/self parent identities, five current-dialog lookup scripts
(including a different second result), null/self/distinct slot-27 returns,
zero/positive/negative waits, zero/nonzero palette flags and callbacks with or
without state mutations. It compares return identity, ordered calls with all
arguments and copied rectangle/string inputs, and all bytes of the manager,
three dialogs and render target. Distinct `a` and `c` values retain regression
coverage for the discovered bug. The fixture covers both signs of font size,
null/non-null caller rectangles and multiple screen dimensions.

This is finite behavioral evidence with scripted dependencies. It does not
exercise actual rendering, dialog resources or message-loop interaction.
The complete CopyScreenToTexture candidate has a separate
[capture and pixel-buffer comparison](#functional-build-review-1).
Its surface and texture dependencies remain scripted, so these tests do not
establish working modal menus or startup.

## GUI pointer helpers

`ToolTip::ShowControlToolTip` is exact in `src/krusty2/GUIManager.cpp`;
`GUIUser::SetPointerDevice` `0x00488120` sits in the same unit between
`0x00488110` and `0x00488160`, tagged `//! nonmatching`
([GUIMANAGER.md](#guiusersetpointerdevice)). The test
links a validation unit holding only these two definitions.

### Retail and source evidence

The pinned executable SHA-256 is
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.
The complete decoded tooltip body is `0x486b10..0x486b79` (106 bytes), ending in
`ret 4` followed by six alignment NOPs before `ShowText` at `0x486b80`.
Its only call is that existing canonical provider. The pointer ownership body
is `0x488120..0x488153` (52 bytes), with returns at `0x48813c` and `0x488151`,
followed by twelve NOPs before the next function at `0x488160`. Every branch
target is inside these complete extents; neither body has an EH frame.

Authentic VC6 SP3 `/O2 /GR /GX /MT /Z7` emits 106 and 52 bytes, with 106 and 46
relocation-resolved matching positions respectively. The tooltip is exact with
the pointer branch written as a `POINT` copy followed by `position.y += 16`;
component-wise stores scheduled the bottom load early and swapped the call
registers (89). Ownership differences reorder the owner-null and owner-this
checks; that method remains nonexact.
The object the test compiles (the candidate plus the canonical tooltip body)
defines only those two public methods and imports
only canonical `ToolTip::ShowText` plus CRT `__fltused`. No new game dependency
is introduced. Existing `GUIManager.h` declarations preserve the field offsets;
these direct methods do not require a new vtable or class-layout claim.

The tooltip uses the device position plus 16 in y when present. Otherwise it
uses signed integer division toward zero to center the control horizontally,
with its bottom as y. It passes the original text pointer and duration 1.0.
The ownership method rejects another user, returns success without any write
for a device already owned by this user, and assigns a free device. Clearing
this user's pointer does not clear the former device's owner. The candidate
preserves these behaviors, including inconsistent preexisting ownership state.

### Functional build review

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_gui_pointer_helpers.py -v
```

The test compiles the actual candidate (with the canonical tooltip body) and fixture as separate objects and
compares 19,606 native scenarios against the hash-pinned retail functions.
It compares complete user, device, tooltip, control and dialog storage, return
values, text-pointer identity, callback arguments, state at the call boundary,
callback side effects and exceptions. Ownership cases vary old and new devices,
null/free/same/other owners, seeded surrounding state, and an invalid device.
Tooltip cases cover signed odd/even/inverted rectangle widths, integer extremes,
8,192 deterministic varied coordinates, pointer/no-pointer placement, null and
non-null text, mutation and C++ exception callbacks, and four null/invalid
pointer-chain faults including access kind and address.

Only the tooltip's direct `ShowText` call is redirected to a scripted boundary;
that renderer's behavior and real input devices are outside this fixture.
All retail execution and patching remain private validation code. A separate
check compiles the aggregate and compares both complete emitted bodies and
all relocation sites/types/names against the standalone object. The original
aggregate before extraction was also checked locally: both bodies and their
one total relocation were byte-identical after extraction. This is finite
behavioral evidence, not arbitrary invalid-object guarantees or a running game.

### Forms tried

0x00488120 (52 bytes, 46/52): retail keeps the `device ? owner : 0` branch
  (jmp + xor) and tests the owner for zero before comparing it with
  `this`. VC6 threads the xor arm into the next test whenever that test is
  the zero test (inline helper, if/else assignment, early-return layouts,
  `owner == 0` first, a result variable, a switch, an assignment in the
  condition, an int-cast ternary, `owner && owner != this`, an `owned`
  flag, nested if/else, goto, a `const` or `void*` owner, a `self` local,
  `!device ? 0 : owner`, `this == owner`); comparing with `this` first
  (below) keeps the branch, so only the order of the two tests differs.
  Also threaded (15/52): an inline owner helper (early returns or a
  ternary) with nested `if (owner) { if (owner == this) ... }`, `!= this`
  or `return owner == this;`, a `(GUIUser*)0` or `device != 0` ternary,
  a parenthesised ternary and an extra `hasOwner` local. Also threaded
  (6-18/52): `owner = 0; if (device) owner = ...` with nested tests, a
  `result` or `same` local, `return owner == this;` after a zero test, a
  nested ternary and a `while (owner)` wrapper.
  Session 14, all threaded (6-17/52): `if (owner) { if (owner != this)
  return 0; return 1; }` before the store block, `if (!owner) {...} else
  if (owner != this) return 0;`, a `result` local over if/else, and
  `owner && owner != this` followed by a second `if (!owner)` store block
  (the duplicated test that matches 0x004705d0 does not help here).
  Session 21, all threaded (6-25/52): a `__forceinline` or early-return
  static OwnerOf helper, the ternary repeated in both tests, the ternary
  as the `if` condition with `device->ownerUser != this` inside, an
  `int busy` flag, a `(int)owner` test, `owner != 0 ? owner != this : 0`,
  a goto to a shared `return 1`, dead `previous`/`old` locals, a copied
  owner local and `return owner == this ? 1 : 0` after the store block;
  /G6 and /ML keep 46, /O1 gives 36. Retail evidence: the unthreaded
  `jmp +2 ; xor r, r ; test r, r` occurs 31 times in .text; at the 13
  other sites inspected the merge also holds a memory store (the value
  stored to a member, as CollisionPoint's `inContact = cond ? 1 : 0`, or
  an inlined `new`'s EH state), where this function merges into a bare
  test, so no matched idiom carries over.
  Session 24, threaded (13-18/52) or unchanged: inline OwnerOf helpers with
  a by-reference or by-pointer out parameter, `(unsigned)owner > 0`,
  `owner != 0 && owner != this` followed by `== this`, a bool HasOwner
  helper, a `bool owned` local, `!owner || owner == this` nesting,
  `device ? owner : (GUIUser*)device`, `owner = (GUIUser*)device; if
  (device) ...`, `owner && owner == this`, `return owner == this` and the
  store block first.
  2026-11-14, threaded or worse (17-35/52), 46 unchanged: inline helpers
  that take the ternary's result as a parameter (an OwnedByOther test, a
  Claim helper holding both blocks, a three-way State helper under a
  switch), a `volatile` owner local, plain nested if/else, a bool result,
  the zero test written twice and the owner slot through a reference.
  Tried on 2026-12-07, threaded or worse (6-19/52), 46 unchanged: the
  file's own AcceptDevice shape (`if (owner) { if (owner != this) return
  0; } else { pointerDevice = device; ... } return 1;`), the same with
  the two stores swapped, `if (owner) { if (owner == this) return 1;
  return 0; }` before the store block, a `result` local over the nesting,
  the ternary as the condition with `device->ownerUser` read again, and
  an if/else whose arms both return. A scan of .text for the exact
  `jmp +2 ; xor r, r ; test r, r` triple finds 23 sites: at the 22
  others an EH-state or member store sits between the test and its
  branch, so this function is the only unthreaded merge into a bare test.
0x00488120 SetPointerDevice (46/52 bytes, 16 vs retail's 18 instructions): retail materialises
the ternary (`xor edx, edx` arm, then `test edx, edx`); VC6 threads the null arm straight to the
assign path in every spelling tried: owner-first and this-first nesting, `owner != this` early
return, `owner != 0 && owner != this`, if/else instead of `?:`, `owner = 0; if (device) ...`, and a
static inline OwnerOf(device) helper (48-49 bytes, all 16 instructions).
2026-12-25: 168 more forms, none aligning more than 16 instructions: the owner read by a null-tolerant member,
an inline with a pointer or reference out parameter, or a small holder class with or without a
destructor; carried as `void*`, `int` or `unsigned int`; and tested by a flag, a `switch`, a
`while`, a `goto` or an inline comparison.

## Capturing the menu background

`GUIManager::CopyScreenToTexture` `0x00486170`, demanded by GameUi's background
grab path, is in [GUIManager.cpp](../src/krusty2/GUIManager.cpp) between
`SetGuiPalette` `0x00486150` and `0x004864f0`, tagged `//! nonmatching`
([GUIMANAGER.md](#guimanagercopyscreentotexture)). The class is identified by RTTI; the semantic method name remains
provisional. The behaviour test links a validation unit named `GUIManager.cpp`
holding only this definition, so the fixture checks retail's file name.

### Extent and preservation

The complete retail body is **896 bytes**, `0x00486170..0x004864f0`.
Its final `ret 8` is at `0x004864ed`; the next function starts immediately
at `0x004864f0`. All direct branch destinations are decoded instruction
boundaries in the body. Its single-state unwind map at `0x00561898` points
to the complete 26-byte allocation cleanup at `0x0054b870`; the 10-byte
handler at `0x0054b88a` uses FuncInfo `0x00561878`.

VC6 SP3 `/O2` emits **888 bytes**, with **284 matching positions** after
relocation resolution. No extent is shortened. The regression checks the
validation unit's complete emitted body and relocation roles against the
canonical unit's.

### Functional build review

The function releases a held background DC, hides the cursor and tooltip,
renders/presents a frame, advances its index, then shows those objects again.
It locks the render surface, falling back to the primary surface when absent.
On lock success it copies the selected rectangle row by row into a raw buffer,
unlocks the same surface, optionally dims pixels, creates a PCTextureMap,
passes the buffer to its virtual CreateSurface operation, frees the raw buffer
and returns the texture. A nonzero lock result returns null without allocating
or unlocking. CreateSurface's return value is ignored.

The 8-bit dim path zeros alternating pixels on alternating rows. The 16-bit
path uses the format-specific 555/565 mask; the 24- and 32-bit paths halve
three channels and retain the fourth byte for 32-bit pixels. Row copying
preserves the distinction between surface pitch and packed destination width,
including negative surface pitch in the tested valid-memory cases.

Allocation and exception behavior is retained exactly. If the texture
constructor throws, placement delete frees that allocation but the earlier
raw capture buffer remains live. An exception from CreateSurface retains both
allocations. Null texture allocation faults while loading its vptr before the
EH state is cleared, so unwind invokes placement delete with null. No cleanup
absent from the retail body is added.

`tests/test_gui_screen_texture_behavior.py` passes **8,237 native scenarios**
against the hash-pinned complete retail body and the separately compiled
candidate. The fixture is compiled with `/Od`; the candidate retains `/O2`.
Only thirteen audited direct call/jump sites in the private reference mapping
are redirected, including the allocation cleanup and CRT exception handler.
All five indirect dispatch sites retain the retail ABI and execute scripted
render, surface and texture boundaries.

The comparison checks return identity, all tracked object/storage bytes,
ordered arguments, allocation lifetime, exception/fault details, and state at
every callback boundary. Coverage includes:

- Pixel widths 0 through selected 15-pixel edges, heights through 6, byte widths
  0 through 5, both 16-bit masks, optional cropping, negative/positive pitches,
  primary/render surfaces, and dimming. An independent per-pixel oracle checks
  every format/crop/pitch grid case, including unchanged guard bytes and alpha.
- Zero, positive and negative lock/callback results, ignored returns, null
  raw/texture allocations, and independent successful/failure/unwind outcomes.
- Mutations at every boundary in four representative pixel paths, including
  replacement global game, target/display/child pointers, rectangle/format,
  manager, surface selection and pixel data. Distinct objects expose cached
  values versus later reloads.
- Exceptions at each boundary, actual null-pointer faults, and signed-dimension
  extremes observed through allocation arguments before a scripted exception.
  Additional finite nonpositive-height cases reach later operations.

All ten direct game-owned dependencies already have strict canonical source
providers in `build-kioe61ys`: class-name enable/disable (308 bytes each),
ReleaseDc (41), AdvanceFrame (40), PCTextureMap constructor (46), bytes-per-pixel
lookup (78), DebugMalloc (57), DebugFree (96), debug new (70) and its placement
delete (96). Complete object comparisons are recorded in
`work/game-build/gui-screen-provider-proof.json`. The global TrackGame pointer
and VC6 CRT exception support are existing providers. PCTextureMap::CreateSurface
has a separate [reviewed candidate](PCTEXTUREMAP.md#functional-build-review-2);
this capture fixture continues to script that virtual boundary.

The fixture's minimal class declarations are private ABI boundary views, not
replacement production types. Rendering, format lookup, COM surfaces, allocator
accounting and texture creation are scripted. It does not test actual DirectDraw,
real screen capture, modal-menu rendering, full texture ownership or arbitrary
overlapping buffers. The private allocator raises on requests above 8 KiB;
extreme/overflowing dimensions are tested only through that bounded dependency
or a scripted allocation exception, not by executing unbounded memory loops.
These are finite behavioral checks, not universal equivalence for invalid inputs.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_gui_screen_texture_behavior.py -v
```

### Forms tried

0x00486170 (896 bytes): same logic; retail keeps three more stack locals
  (frame 0xb0 against 0xa4) and allocates registers differently around
  the row copy and the 8-bit dim loop. Retail has two return tails
  (`mov eax, edi` for the new texture, `mov eax, ebx` with ebx cleared
  at the top for the Lock failure) and never uses that zero for the
  null tests or `push 0`; VC6 here caches 0 in ebx for both. A
  `return texture` in the success branch gives the two tails (304, 73
  instruction diffs) but folds the failure return to `xor eax, eax`;
  the texture's zero assigned at its declaration, after the format
  read or just before the Lock test does not change that; an early
  `return texture` or `return 0` on a Lock failure gives 294. The row
  copy written without the row pointer (`memcpy(bits + y * width *
  bytesPerPixel, ...)`) reproduces retail's copy loop instruction for
  instruction (38 instruction diffs against 70) but scores 249/901;
  the 8-bit dim loop as `for (x = line & 1; x < width; x += 2)
  bits[line * width + x] = 0;` gives 68.
  Session 14: `texture = 0` after the bytes-per-pixel read puts the
  `xor` after that call as retail does (strict 300, same hunks), but the
  zero still serves the null tests. Retail returns the new texture from
  edi, which it zeroes before the new-result test and shares with the EH
  state store; here ebx holds the texture and the null arm is
  `xor ebx, ebx` after the branch.
  2026-11-29 (far14): retail's 0xb0 frame holds a 16-byte rectangle at
  L+0x24 of which only `top` (L+0x28) is ever stored; the other fields
  stay in registers. That is how VC6 treats a struct local whose fields
  it enregisters: the whole struct keeps its frame slot. A `CameraRect
  area` local gives retail's exact 0xb0 frame, but scores 282 strict
  with the row pointer, 253 (aligned 252/286) without it and 297 with
  `texture = 0` after the bytes-per-pixel read; copying `*rect` field by
  field in five orders gives 296-300. None beats the scalar form with
  the late `texture = 0` (300), so the scalars stay. Retail's other
  slots: bits L+0, height +4, bytes per pixel +8, row +0xc, surface
  +0x10, format +0x14, width / `new` temporary +0x18, this +0x1c and
  `left * bytesPerPixel` +0x20. Still open: the ebx zero serving the
  null tests, `area.left` spilled where retail keeps it in edi, and the
  height in a register where retail reads it from memory.

Left in the canonical body (110 of 286 instructions differ in the strict
census, 61 with registers and frame offsets masked):

- VC6 caches 0 in ebx from ours +0x2c for the three null tests
  (`cmp ecx, ebx`, ours +0x41, +0xe0, +0x118), the Lock call's two
  `push ebx` and a zero store. Retail tests with `test ecx, ecx`, pushes 0
  and keeps its zero in edi (+0x139).
- Retail's frame is 0xb0 against 0xa4: it takes the row-stride products
  from memory and spills them (+0x182..+0x18c).
- In the dim loop retail recomputes each row's end (+0x20c..+0x21a), where
  ours steps it (ours +0x233).

## Independently evidenced empty lifecycle bodies

Two missing providers now have their complete readable definitions:
GUIManager.cpp defines `GUIManager::OnPaletteChanged()` with the class's other
methods, before its caller Tick (`GUIManagerHooks.cpp` until W4 U5;
provisional, the class's unit), and SceneManager.cpp defines
`SceneArchiveFinder::~SceneArchiveFinder()` after the finder's constructor,
with its other methods (`SceneArchiveFinderLifetime.cpp` until W4 U5;
provisional, the class's unit: the body is a fold that places no owner).
Both bodies are empty because that is the complete observed retail behavior.
They are separate C++ definitions, not aliases, wrappers or fallback dispatch.
The GUI hook's original method name, the finder's original class name and their
defining translation-unit ownership remain unproven. GUIManager itself is
identified by RTTI; its hook has a provisional tier-3 name from its call sites.

### Complete body and independent roles

The pinned executable SHA-256 is
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.
At `0x464e90` the entire reachable body is one `RET` (`c3`), with no calls,
branches, memory accesses, EH frame or callee stack-pop operands. Fifteen NOPs
follow before a distinct function starts at `0x464ea0`. No extent was shortened
to make a candidate fit. Other retail methods share this tiny body; that alone
establishes neither their identity nor their class relationship.

The two selected roles have independent direct-call and lifecycle evidence:

- `GUIManager::Tick`, `0x485870` / 83 bytes, clears `paletteChanged` at +0x1f0,
  sets ECX to the same GUIManager receiver and calls `0x464e90` at `0x4858a8`.
  `UIDialog::~UIDialog`, `0x46a070` / 649 bytes, also calls it at `0x46a0dc`
  using the GUI manager pointer from dialog+0x30, after the 8-bit pixel-format
  and `0x4864f0` checks. No stack argument or result is used. A zero-manager
  branch reaches this latter call too; the empty body must not dereference ECX.
  The palette context supports the descriptive role, not a recovered name.
- `TrackGame::Shutdown`, `0x521a70` / 103 bytes, loads the scene finder from
  +0x574 into EDI, tests it, moves it to ECX, and calls `0x464e90` at `0x521a80`.
  It then separately passes that same pointer to `operator delete` at `0x4a30c0`
  and clears +0x574. The existing constructor is `0x4e99d0`; the declared finder
  has no base classes or nontrivial value members. This sequence identifies the
  empty destructor independently of the GUI call. It does not release
  `sceneArchive`; no resource cleanup has been invented.

Both definitions remain out of line. Making them inline would erase calls
and change already verified caller bytes. An out-of-line body in a caller's
unit does not: with the hook defined before GUIManager::Tick, GUIManager.obj
gains only the one-byte function and Tick keeps its call (objproof, U5). So
does SceneManager.obj with the finder's destructor; its caller,
TrackGame::Shutdown, is in trkgame.cpp.

### Verification

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_empty_lifecycle_providers.py -v
```

Authentic VC6 SP3 emits each provider as a distinct public function with a
one-byte COFF function extent and no relocation, exactly matching the complete
retail body; the test checks each in its unit's object.
The focused test decodes full caller bodies from their true entries before
checking the receiver setup, direct call sites and separate deallocation.
Actual caller objects must retain calls to the role-specific provider symbols.

Compile-only fixture functions independently check that a supplied pointer is
passed unchanged in ECX to each distinct provider. They execute no unconstructed
objects and do not infer lifecycle semantics from arbitrary receiver storage.
The test preserves **530 complete strict checks**, including both providers,
all GUIManager, GameUi, TrackGame and SceneManager calibration entries, and the
existing scene-finder constructor. No identity of other functions sharing the
same `RET` address is claimed.

Before the game linked, the fresh source build compiled **200/200**
translation units and reduced unresolved names **524 to 522**, exactly these two
names with none added. This does not establish startup, menus or racing.
