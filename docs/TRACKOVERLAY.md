# TrackOverlay

The literal `__FILE__` `D:\aardvark\VC\krusty2\TrackOverlay.cpp`
(`0x00575290`) is referenced from `0x0051b550`..`0x0051d850` and from the
unwind funclets at `0x0054ecbe`..`0x0054ed5d`. The reconstructed source is
`src/krusty2/TrackOverlay.h`, `TrackOverlay.cpp` and
`TrackOverlay.bindings.json`. TextQueueOverlay and TextQueueMessage are
declared in `RaceView.h`, and the Overlay base is in `Overlay.h` and
`OverlayRect.h`. Class names come from RTTI. Every member and function name
is provisional. The source's `//!` tags link the entries under
[Functions](#functions).

## Extent

The TU covers `0x00518720..0x0051ee90`. TrackRecord.cpp starts at
`0x0051ee90` (see [TrackRecord](TRACKRECORD.md)).

- **Confirmed.** No `__FILE__` reference falls after `0x0051d850`.
- **Strong inference.** The four per-TU `$E` initializers of the Math3D.h
  axis vectors sit mid-TU at `0x0051dba0..0x0051dcdc`. They build (0,0,0)
  at `0x0068a410`, (1,0,0) at `0x0068a420`, (0,1,0) at `0x0068a430` and
  (0,0,1) at `0x0068a400`. ChatOverlay methods appear on both sides of them.
- **Strong inference.** Only TrackOverlay code reads `0x0068a410`, and the
  file statics `0x0068a444` and `0x0068a448` follow it in .bss. Together
  these place `0x0051dce0..0x0051ee90` (ChatOverlay and ChatInput) in
  this TU.

## Classes

| Class (RTTI) | Base | Vtable | Size |
|---|---|---|---|
| InstrumentOverlay | Overlay | `0x00558590` | 0x188 |
| NameOverlay | Overlay | `0x0055860c` | 0x174 |
| StatsOverlay | Overlay | `0x00558680` | 0x9b8 |
| DropTextOverlay | GameObject | `0x005586f0` | 0xc8 |
| TextQueueOverlay | GameObject | `0x00558760` | 0x58 |
| RadarOverlay | Overlay | `0x005587d0` | not recovered |
| ChatOverlay | Overlay | `0x00558854` | 0x3e0 (the allocation at `0x004e08e4`) |

ChatInput (0x1c4 bytes, no vtable) lives at ChatOverlay+0x13c. It
holds the line being typed and four history entries.
ChatOverlay+0x140 is the chat rectangle (centred, 256 x 68), +0x150 the cue
rectangle the loader is given, and +0x1c8/+0x1cc two plain Overlay side
panels created only when the screen is wider than 512 pixels (allocations
at lines 2284 and 2294). Its +0x2d8 holds the racers' name tags.

StatsOverlay::OnControlPress is the shared "return 0" body `0x004dc4c0`
(folded with ProjectedShadow's slot 23 and Terrain's slot 22), and
SetCueIndex is a shared empty `ret 4` body that QuarryStuntEvent.cpp
(`0x004de4a3`) passes the visual cue index; both are defined here, with
`//! order` tags ([TRACKOVERLAY.md](#statsoverlay-cue-default-method)). QuarryStuntEvent.cpp calls
StatsOverlay::LoadPanel (`0x004e0a9c`), ChatOverlay::Setup (`0x004e0965`)
and ChatOverlay::CollectRacers (`0x004e02c7`); bikerace.cpp calls
HandleChatKey (`0x0041f5b1`). The chat message (type 0x85) is sent as 0x4e
bytes; HandleChatKey sets its first field only through SendRaw.

BikeRace now uses this same `ChatOverlay` declaration for its borrowed pointer
at `+0x19c`, replacing the provisional `UnknownBikeRaceOverlay19c` view.
Retail directly calls `HandleChatKey` at `0x0041f5b1`, `HandleChatInput` at
`0x0041f675`, `HideInputLine` at `0x0041e135`, `ShowInputLine` at `0x0041f731`
and `AddMessage` at `0x00420440`. The event's `0x3e0` allocation at
`0x004e08e4` calls the ChatOverlay constructor at `0x004e090a`; the constructor
installs the primary vtable above. Both caller and provider use the typing
flag at `+0x3dc`. The existing integer text argument of `AddMessage` is retained
with an explicit pointer cast; its provider interprets those bits as a string.
This connection changes no ownership or lifetime behavior. All 136 strict
BikeRace and TrackOverlay calibration cases remain exact. The native VC6
regression in `tests/test_race_connections.py` checks the retail calls,
compiled layouts and imports against the real provider object.

## Status

98 functions are exact under `vc6_o2_mt`, with every relocation bound:

- InstrumentOverlay: `0x00518720`..`0x00518cc0`, 7 functions.
- The overlay rectangle constructors `0x00518d50` and `0x00518d60`.
- NameOverlay: `0x00518d80`..`0x005190e0`, 8 functions, among them the
  visibility test `0x00519000`.
- StatsOverlay: `0x00519370`..`0x00519980`, 7 functions, the score
  comparator `0x005199f0`, the view-mode redraw `0x005198a0`, the panels
  `0x00519e10`, `0x00519ef0`, `0x0051a480`, `0x0051a560` and `0x0051aa40`,
  and the loader `0x005194b0` (see [LoadPanel](#statsoverlayloadpanel)).
- DropTextOverlay: `0x0051ae80`..`0x0051b1f0`, 5 functions.
- TextQueueMessage and TextQueueOverlay: `0x0051b200`..`0x0051b670`, 11
  functions.
- RadarOverlay: `0x0051b690`..`0x0051c460`, 12 functions, among them the
  zoom keys (slot 23, `0x0051bb60`; see
  [OnControlPress](#radaroverlayoncontrolpress)).
- The `$E` initializers and their stubs: `0x0051dba0`..`0x0051dcdc`, 8
  functions.
- RadarOverlay's gate drawing `0x0051cb20` (the current and next gate as
  a line between their posts).
- ChatOverlay: `0x0051cda0`..`0x0051e800`, 17 functions, among them the
  typed-key handler `0x0051da30`, the input/history redraw `0x0051de10`
  and the loader `0x0051cf80`. The loader's side panels write the source
  bottom as `source.top + (largeLayout ? 68 : 34)`. With the literal
  `largeLayout ? 137 : 103` VC6 loaded largeLayout into ecx and formed the
  right panel's width in eax, where retail has eax and ecx. No statement
  order, ternary spelling or width local changed that.
- ChatOverlay's `CollectRacers` `0x0051d730` and `DrawNameTag` `0x0051e3f0`,
  which moved in from their samples (see the near misses below).
- RadarOverlay's line/circle intersection `0x0051c4f0`: one scratch float
  holds the normal's scale, then the discriminant, then its root (see
  [IntersectLineCircle](#radaroverlayintersectlinecircle)).
- ChatInput: `0x0051ea50`..`0x0051eb40`, 7 functions.

Their calibration cases are those of `config/calibration_cases.json` whose
source is `src/krusty2/TrackOverlay.cpp`.

`0x0051e910` (redraws one name tag or all) is exact now that
`Overlay::TintRows` (0x004b6880) takes an `unsigned short` colour. Retail
builds the 4444 grey in 16-bit registers and pushes it without
zero-extension.

### Near misses

Two bodies are still near misses, tagged `//! nonmatching` in
[TrackOverlay.cpp](../src/krusty2/TrackOverlay.cpp) (retail
`TrackOverlay.cpp`) in retail order: DrawStandings `0x00519a20` and
DrawRacers `0x0051bed0`. Four former samples moved in with them and are
exact calibration cases now: DrawTrackOutline `0x0051c720` (strict exact
since 2026-12-07), IntersectLineCircle `0x0051c4f0`, CollectRacers
`0x0051d730` and DrawNameTag `0x0051e3f0`. Their entries under
[Functions](#functions) hold the status and the source forms tried.

All of them agree with retail under `tools/emu_diff.py` (`radar_draw_racers`,
`stats_draw_standings`, `radar_line_circle`, `radar_draw_track_outline`;
400 runs each), as does `chat_overlay_collect_racers`.

### Not reconstructed

- **Inline-asm float-to-int.** `0x00518f30`, `0x0051af00` and `0x0051b070`
  round with retail's inline-asm `fistp` helper `FloatToIntFistp` ([INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)).
  `0x00518f30` (NameOverlay slot 10, the name-tag fade) is strict exact in
  `src/krusty2/TrackOverlay.cpp` and a calibration target.
  `0x0051b070` (`DropTextOverlay::Tick`) is strict exact in the unit
  (calibration target). `0x0051af00` (`DropTextOverlay::Setup`) is strict exact in
  the unit (calibration target). It clears the LOGFONT in StatsOverlay::LoadPanel's
  field order and copies the face name in each branch. Both
  sit in retail order between `~DropTextOverlay` `0x0051aee0` and
  `RenderPost3D` `0x0051b0f0`.
- `0x00518c20` is not a function start (inside the InstrumentOverlay
  destructor `0x00518c00`).
- `0x0051eae0` is a 3-byte `mov eax, ecx; ret`: ChatInput's line
  accessor `GetLine` (exact). Its only callers are `0x0051da30`'s two calls
  (`0x0051dae5`, `0x0051db09`), and no vtable lists it.
- Every RadarOverlay function is exact or a documented near miss.

## Codegen notes

- Every GetDC/ReleaseDC redraw returns 0 through one block: retail matches
  `if (GetDC(...) != 0) goto fail; ... if (ReleaseDC(dc) != 0) { fail: return 0; }`.
  Early `return 0` statements emit a separate epilogue. The same `goto fail`
  shape gives 0x005198a0's shared `xor eax, eax`.
- The row comparisons of the StatsOverlay panels are `for (...) if
  (strcmp(...) != 0) goto draw; return 1; draw: ...`.
- Read TrackGame fields through `LpGame` each time. A cached
  game or mode local changes branch threading (0x0051a560) and register
  choice (0x0051aa40).
- Block scope changes the frame: 0x0051aa40 needs `iterator` and `own`
  declared inside the `if` that uses them. 0x0051e3f0 gets
  retail's frame only with one SIZE at function scope and one in the other
  branch.
- 0x00519e10 needs the limit in a float local:
  `float limit = ...timeLimitMinutes * 60.0f; f(limit - (a * 60.0f + b));`.
- `x / 180.0f` compiles to a multiply by the reciprocal constant
  (0x0055076c).
- Zeroing an array with a for-loop gives the retail `rep stosd` with
  `lea edi` first. `memset` moves the `lea` after `mov ecx` and `xor eax`.
- The clamp `int length = n > 0x103 ? 0x103 : n;` matches; an if-assign does
  not.
- Compute a call's result into a float local before initialising a result
  flag. Otherwise the flag lands in a callee-saved register.
- `x / 180.0f / zoom` with a known `x` folds to a constant.

## Functions

### StatsOverlay::LoadPanel

`0x005194b0`, exact. The loader's LOGFONT sits below the two rectangles
(retail's frame) once the face-name copy is written in each branch: the
second `lfFaceName` address use raises its uses per byte above the
rectangles' (docs/compiler/FRAME_LAYOUT.md fact 2). Retail stores lfItalic and
lfHeight after the other fields and the source rectangle's top/bottom
before left/right; the source writes them in that order.

### StatsOverlay::DrawStandings

Tagged `//! nonmatching`: `0x00519a20` (standings, 1002 bytes; candidate
1004, 605 match). Retail keeps `this` in edi and the view in ebp, here
swapped, with the row comparison index in edx and `this` in its spill slot.
VC6 here does that only when the index is read after the loop, which adds
a redundant compare. See [TRACKOVERLAY.md](#statsoverlay-standings-drawing).

Forms tried: written like the exact 0x0051aa40, the candidate is 1004
bytes. Retail keeps the row-comparison index in edx and `this` in its spill
slot; VC6 here does so only when the index is read after the loop (the
`row < i` test), which leaves a redundant compare on the mismatch path and
swaps edi and ebp for `this` and the view. A goto out of the loop, a flag,
drawing inside the loop and separate loop variables spill the index
instead. `i > row`, a `&&` while/for condition and a repeated
test are unchanged (605). Returning 1 from inside the loop or a goto out of
it gives retail's `return 1` after the loop and edi/ebp (23 differing
instructions) but spills the index and keeps `this` in edi (540, 1012
bytes), whichever of the three loops own the variable. `i == row + 1`
gives a 1002-byte body with 98 differing instructions.
2026-12-07: the current form is retail's code with `this` and the view
swapped between edi and ebp, plus the compare: `this` goes to edi, is
spilled, and edi then carries the row pointer of the strcmp loop; the view,
the local racer and `row` share ebp. The compare is one more use of `row`,
which ranks that chain above `this` here (inference). Every compare-free
form (goto, a `changed` flag set at the break, `diff = strcmp(...)` tested
after the loop) compiles to the same 540/1012 body: the draw path then
follows the loop without a join, `this` stays in edi through the loop and
the index is spilled. Retail's break goes straight to the draw path and
reloads `this` there (`0x00519c9a`), so its after-loop test probably
existed during register allocation and was folded later (inference). Also
tried: the view declared first, the local racer read into a local before
its loop (594), `i >= row + 1` (314/992) and a `same` flag in the loop
condition (516/1005).
Tried on 2026-12-07, none taken:

- The test inside the loop, `for (i = 0; ; i++) { if (i > row) return 1;
  if (strcmp(...) != 0) break; }`: 540/1012, 23 differing instructions
  and 320 of 342 aligned. VC6 rotates it into retail's pre-test and bottom
  test, the break lands on the draw and the top of the function matches
  (`this` in edi, the view in ebp). The loop index, though, lives in a
  frame slot (`[esp + 0x14]`, read, incremented and stored back each
  pass), `this` moves to `[esp + 0x18]` and stays in edi through the loop
  where retail keeps the index in edx and the row pointer in edi.
  tools/decl_shift_scan.py gives 540 at every k = 0..63, so the spilled
  index is not the symbol-arena tie-break.
- The same with `row < i`: 365/1004.
- A `while (1)` loop with that test at the top and `i++` at the bottom:
  320/1002.
- A `same` flag cleared at the break: 540/1012, the same body as the
  `changed` flag.
- `if (strcmp(...))` without `!= 0`, with `i > row` after the loop: 605
  (unchanged).
- `if (i == row) return 1;` after the strcmp inside the loop: 321/1002.
  It would also draw for a negative `row`, where retail returns 1.

2026-12-20 (census 0.889, shift-normalised 0.867): the redundant `row < i`
test is not a merged tail, so
[CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule) names no form. The
loop-close scan (a `jcc` out of a loop then a `jmp` back, PlaceNear's
do-while shape) finds retail's loop bottoms in ours (6 backward branches
each), and the compare loop's `while`/`for`/`&&` forms are recorded above.
It stays.

### StatsOverlay::DrawViewModePanel

`0x00519ef0`, exact. The lap count is read as `(unsigned short)lapCount + 1`:
retail zero-extends it.

### StatsOverlay::DrawRacePanel

`0x0051a560`, exact. The lap count is read as `(unsigned short)lapCount + 1`,
as in DrawViewModePanel: retail zero-extends it.

### DropTextOverlay::Setup

`0x0051af00` (ret 0x18), exact (361/361). It calls GameObject slot 8
(SetRenderContext, `0x004692f0`) on `value`, keeps dropSeconds (+0x38),
places the text given on a 640x480 screen (textX +0x3c, textYOffset +0x40,
textY +0x44; `* width/640` and `height/480`, `- 0.5`), copies the text
(+0x48) and creates the 28-high font with CreateFontIndirectA. `textures`
is not read. It returns this, or 0 after slot 2 (Release) when the font
fails. NationalRace.cpp is the caller.

Checked against the retail disassembly: the call, every field offset, both
scale constants (1/640 at `0x005550c4`, 1/480 at `0x00555a94`) and the
product order (target size * scale * x), the LOGFONT bytes, the face and
weight choice (700 or 500 from gui+0x3d4, italic from gui+0x3d8, "" at
`0x00577738` without a gui) and the failure path. Retail rounds both
coordinates with its inline-asm fistp helper (`0x0051af3e`, `0x0051af64`;
[INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)): floor of the value apart
from exact ties, under the current rounding mode. The helper also gives the
function its ebp frame. Differentially tested with
`tools/emu_cases/drop_text_setup.py`.

The parentheses around `targetWidth * (1.0f / 640.0f)` (and the height's)
are redundant in C but stop VC6 from reassociating the product as
size * x * scale, which rounds differently under 24-bit precision
(`tools/emu_cases/drop_text_setup.py`).

Shape: reading LpGame->ui->gui at each use follows retail, which
reloads it for the italic flag, and so does reading renderContext at each
conversion (retail reloads it after the first asm block). Inferred from the
bytes, both as in StatsOverlay::LoadPanel and the chat overlay fonts: the
LOGFONT fields are cleared in their order there (width .. pitch, then
italic and height last), which gives retail's dl for the two byte 1s and
their stores inside the caption copy; and the face name is copied in each
branch, which forms the lfFaceName address in both arms before VC6 merges
the two copies (one copy after the if/else forms it once: 256/361 with the
field order alone, 335/361 with the two copies alone).

### DropTextOverlay::Tick

`0x0051b070` (slot 10, ret 4), exact (123/123). It runs the base update
with the game's frame time (TrackGame +0x2f0, not the argument). Retail
rounds the drop with its inline-asm fistp helper applied to (value - 0.5)
(`0x0051b0c3`; [INLINE_ASM](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)):
floor(value) except that exact integers round to the even neighbour, under
the current rounding mode. dropSeconds near zero can push the drop outside
int (or to an infinity or NaN at zero), where the 32-bit store gives
0x80000000. The helper also gives Tick its ebp frame. Differentially tested
with `tools/emu_cases/drop_text_tick.py`.

### RadarOverlay::OnControlPress

The zoom keys (slot 23, `0x0051bb60`), exact. Control 0x21 (F) toggles the
frame rate, 0x34 and 0x33 (full stop, comma) zoom. Retail quirk: it tests
`largeMap` (+0x178) before each scale update although both arms compute the
same value; the identical if/else keeps that test. The dead test stays only
with the scale written `(mapRadius / 180.0f) / zoom`: the parenthesised
first quotient schedules the fld/fmul/fidiv before it, as retail does
(docs/compiler/OPERAND_ORDER.md section 3).

### RadarOverlay::DrawRacers

Tagged `//! nonmatching`: `0x0051bed0` (the map update, 1160 bytes; 1129
match). It places every racer's name tag through the view's ChatOverlay
(+0x19c) and draws the map dots, then calls `0x0051c720` (modes 2, 3) or
`0x0051cb20` (modes 1, 5). Calls, loops and stores match; retail allocates
the int-to-float slot of the clip result `outside` right above `x` and
computes the distance products before the name and the pushes of the
`0x0051d9c0` call.

Retail quirks the source keeps: it converts `outside` with fild and
compares it with 0.0f, and for the anchor's y it tests the sum of the
dword at +0x1fc (mapRect.top) and `outside` (`mov edx,[ebp+0x1fc]; add
edx,esi; je`) before subtracting 6.4 and truncating.

Forms tried: every call, loop and store matches with the racer read
through `racers[i]` each time, the own position through a reference,
the rim point as a Vector3 (its third slot is unused) and the chosen
screen point as ternaries. Left: retail allocates the
int-to-float slot of `outside` right above `x` (here it is the last
scalar slot, so y and the loop temporaries shift by one), and schedules
the distance products before the name address and the pushes of the
0x0051d9c0 call. Declaration order and scope, an int copy, a float copy
and a distance local do not move either; nor do the distance written
inline in the call, a name or overlay local, or the sum written x first.
Bracketing one product (`dz * dz + (dx * dx)`) moves the products ahead
of the name address and the pushes (1143, one hunk) but computes dx*dx
first where retail does dz*dz first, and aligns one instruction fewer;
not kept. Square helpers, casts and other bracket placements do not move.
A 256-form sweep of the sum (term order, brackets on each product,
each factor and the whole sum) has no exact form; 1143 comes only from
`(dx * dx) + dz * dz` (factor brackets make no difference) and from
`distance = dx * dx; distance += dz * dz;`. The products move ahead of
the pushes only when the first-declared difference is squared first:
with dz declared before dx the loads swap too (1121-1135). Retail loads
x first and squares z first. Double casts are far worse (393).
Also 1129: the sum in an inline helper taking the two positions (by
reference or pointer, as an argument or through a distance local) or
the two differences; named squares `zz`/`xx` in either order; in-place
`dz *= dz; dx *= dx;`. A named `xx = dx * dx` used in the sum gives 1143
like the bracketed form; the helper called with the two differences
written in the call gives 1139 with 5 differing instructions.
Also tried (all 1129 unless noted): an extra unused dy difference, the
differences as one Vector3 (all three or only x/z set), `Vector3 d =
position; d.x -= ...; d.z -= ...;` (393). Probe reads of `outside` (one to
three extra uses) move its int-to-float slot to 0x24 or 0x20, never to
retail's 0x18; extra reads of `x` change nothing. frame_layout reports
retail as if `x` had one more use, but no natural use was found.

2026-12-20 (census 0.951, shift-normalised 0.924):
`tools/register_web.py --all-r` puts every register on its own partner (314
of 326 aligned). The difference is order and frame slots, as recorded. R
confirmed.

### RadarOverlay::IntersectLineCircle

RadarOverlay::IntersectLineCircle (0x0051c4f0, 560 bytes) is strict exact
since 2026-11-29. One scratch float `s` holds the normal's scale
`1 / (nx * nx + ny * ny)`, then the discriminant, then `FastSqrt` of it,
and the projection is `ey * dy + ex * dx`: retail keeps all three in one
frame slot and adds proj + root with fld/faddp. Both are needed: the
projection order alone gives 356 (558 bytes); with it, reusing the variable
for the discriminant gives 386, and for its root as well 560/560. The full
reuse with the old projection order gives 269 (562 bytes). Separate
`scale`, `disc` and `halfChord` variables get separate frame slots here
although their live ranges do not overlap; only the one variable gives
retail's shared slot and its `fld [s] ; faddp st(2)` for `proj + root`.
`k2 = (root + proj) * inverse`, `inverse * (...)` and `/ lengthSquared`
do not help (386, 386, 358). Emu case
`radar_line_circle`: 800 of 800 runs agree at fpcw 0x27f and 0x7f.

Retail reads the two-hit reference from the fourth argument (`0x0051c656`,
`mov eax, [esp+0x30]` with FastSqrt's argument still pushed) and writes
through the fifth; DrawTrackOutline passes the unclamped map position there
and an uninitialised local here.

### RadarOverlay::DrawTrackOutline

RadarOverlay::DrawTrackOutline (0x0051c720, 1016 bytes; strict exact
since 2026-12-07, calibration case `TrackOverlay.cpp RadarOverlay track
outline 0x51c720`): walks the track graph (`Track.h`: TrackNode,
TrackSegment, TrackListItem; the view's +0x48 is the Track) through a
TrackListItem work list and draws each node's segment edge (mode 1 the
+0x18 edge, mode 2 the +0x0c edge) clipped to the map circle. The node is
read as `current->node` through a pointer to the list entry taken at the
top of the pass (`TrackListItem* current = list`; inferred from the bytes):
VC6 keeps the entry's node address in edi and reloads the node at the top
of each child-link pass, as retail does. The visited/unvisited branches are
an if/else and the segment walk is `if (segment) do ... while (segment)`.
The clip points are `float[3]` like the circle, which gives retail's 0x8c
frame.

2026-11-29 (254 to 927): `rim`, `from`, `to` and `hit` are `float[3]`
like `circle` (x, y and a third float). With 2-float arrays the frame is
0x74; each clip array is 12 bytes in retail's 0x8c frame, and the two clip
branches do not share slots. The entering clip (`else if (wasOutside)`)
stores `lineStart.sx`, `lineStart.sy`, then `lineEnd.sx`, `lineEnd.sy`, in
that order.

2026-12-07 (927 to 1016/1016): the child-link loop. Retail reloads the
node (`mov ecx, [edi]`) at the top of each pass and uses ecx/edx/eax, then
ecx/edx after DebugCalloc. With a reference to the member (`TrackNode*&
node = list->node`) VC6 emits the same code everywhere else but reuses eax
from the loop test there and rotates one register later; reading
`current->node` through the entry pointer gives the reload. The rest of the
function is unchanged by the switch. Unchanged at 927 with the reference:
`(flags & 4) == 0`, a `continue` form, a block-local item pointer, `i` at
function scope or `int i = 0; for (; ...)`, a `TrackNode* link =
node->links[i]` local, and `(*&node)->links[i]`. Storing `item->next`
before `item->node` scores 931 but reverses retail's store order
(rejected). A BikeRace-style `item = list; item->node->...` walk with a
`next` local gives 120, and so does the entry pointer in the free arm
(`list = current->next; DebugFree(current, ...)`); retail frees through
`item`.

### RadarOverlay::DrawGates

`0x0051cb20`, exact. The gate posts are `CrossProduct(dir, Vector3(0, 1,
0))` and `CrossProduct(Vector3(0, 1, 0), dir)`, the cross product written
as `((a.y * b.z) - (a.z * b.y))` in the inline RadarCross helper: the
doubled parentheses make VC6 load the non-folded operand first
(`fld; fsubr st(1)`) and keep the folded zero on the x87 stack, as retail
does. The result is copied into a local, scaled in x and z only (the zero
y is not multiplied) and offset with `+=`. The rim point of `0x0051c360`
is a `Vector3` (its z slot is unused, which gives the frame size), and the
colour is an if/else with direct stores.

### ChatOverlay::CollectRacers

ChatOverlay::CollectRacers (0x0051d730, 586 bytes): strict exact. Both
Create calls read `renderContext` in the argument list. Through the
inline Target() accessor VC6 loaded it ahead of the other arguments, which
swapped ebx/ebp for the zero and the count and made the body 587 bytes
(261 matching). Its iterator call casts to `BikeRace` like the other
callers ([BIKERACE.md](BIKERACE.md#race-iterator-connections)).

### ChatOverlay::DrawNameTag

`0x0051e3f0` (draws one name tag, 974 bytes), exact. Two source shapes
carry the scratch-register naming (each alone leaves 964-966):
- the growing arm of the width test ends with its own
  `SelectObject(dc, font); return;` and the clamp store follows the `if`.
  VC6 tail-merges the duplicate epilogue, so the branch bytes are the same
  as with if/else, but the growing arm is no longer the last block before
  the "%.3f"/positions branch and the scratch rotation enters that branch
  one register later (racer eax, buffer ecx, game edx);
- the positions block reads `racers[index]->finishPosition` twice instead
  of through a block-local racer pointer.

Forms that did not move it while the if/else was in place (966):
`rect.left = rect.left + ...`, a per-branch length, a racer local in the
"%.3f" branch, a (double) cast, `!= 0`, dead int locals in the cue or the
else branch, the scale through an inline accessor, a float or double
local, `(*racers[index]).`, `this->racers`, a `char*` alias of `text`,
`&text[0]`, the format in a local, a TrackGame local in the positions
block, a tag or width local in the width test and reordered operands of
the sourceRect.right sum; dropping the inner `size` shadow is worse (933),
swapping the arms of the s_UnknownGlobal68a444 test changes the block
layout (503). See [TRACKOVERLAY.md](#chatoverlay-name-tag-drawing) for the
shared flag at `0x68a444`, the actual CRT and finite native evidence.

## Reproduce

```bash
PYTHONPATH=. python tools/run_calibration.py --compiler vc6 --profile vc6_o2_mt \
  --vc6-root "$VC6_ROOT" --exe work/game/mcm2.exe --jobs 8
PYTHONPATH=. python tools/disasm_fn.py --exe work/game/mcm2.exe 0x51e240
```

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x00518c60` `PlaceNeedle`
- `0x00518cc0` `PlaceNeedleTip`
- `0x00519000` `IsPointVisible`
- `0x005198a0` `Redraw`
- `0x00519e10` `DrawTimeLeft`
- `0x00519ef0` `DrawViewModePanel`
- `0x0051a480` `DrawLapTime`
- `0x0051a560` `DrawRacePanel`
- `0x0051aa40` `DrawTagStandings`
- `0x0051bc60` `DrawForViewMode`
- `0x0051bdc0` `DrawFrameRate`
- `0x0051bed0` `DrawRacers`
- `0x0051c360` `WorldToMap`
- `0x0051c460` `LineThrough`
- `0x0051cb20` `DrawGates`
- `0x0051de10` `RedrawChat`
- `0x0051e3f0` `DrawNameTag`
- `0x0051e800` `RedrawNameLine`
- `0x0051ea80` `AppendChar`
- `0x0051eab0` `Backspace`
- `0x0051ead0` `ClearLine`
- `0x0051eae0` `GetLine`
- `0x0051eaf0` `GetLineTail`
- `0x0051eb10` `GetHistory`
- `0x0051eb40` `AddHistory`
- `0x00519a20` `DrawStandings` ([reviewed nonexact source provider](#statsoverlay-standings-drawing),
  complete 1,002-byte retail extent; 1,004-byte candidate)
- `0x0051baf0` `TakeRacers` and `0x0051d730` `CollectRacers`
- `0x0051da30` `ChatOverlay::HandleChatKey`
- `0x0051dd10` `ChatOverlay::ShowInputLine` and `0x0051dd40`
  `ChatOverlay::HideInputLine`

## Field names

Named from what the loaders create and the draw functions use (tier 3):
StatsOverlay `largeFont` (+0x11c, `lfHeight` 16, rows 0-1) and `smallFont`
(+0x120, height 12, the other rows); ChatOverlay `pen` (+0x11c, `CreatePen(0, 3, 0xc0c0c0)`), `chatFont`
(+0x120, height 9, RedrawChat), `nameTagFont` (+0x124, height 10,
DrawNameTag), `racerCount` (+0x198, the `racers` fill count) and
`leftPanel`/`rightPanel` (+0x1c8/+0x1cc, the overlays attached left and
right of `chatRect` when the screen is wider than 512); NameOverlay
`drawWidth` (+0x124, the width of its screen rectangle).
RadarOverlay (from DrawRacers, `0x0051bed0`, and WorldToMap): `mapOrigin`
(+0x17c, the followed racer's position), `mapAngle` (+0x188, its negated
heading), `heldMapAngle` (+0x18c, the angle kept while the racer's +0x444 is
set), `mapAngleCos`/`mapAngleSin` (+0x190/+0x194), `lineStart`/`lineEnd`
(+0x1b8/+0x1d8, the two-vertex line strip DrawGates and DrawTrackOutline
submit) and `followedIndex` (+0x170, the followed racer's index, which
QuarryStuntEvent.cpp reads).

## Near misses: forms tried

The notes from when these bodies were compiled apart from TrackOverlay.cpp.
The forms tried for each function are in its entry under
[Functions](#functions).

k-scan: compiled behind 0..63 prepended typedefs, 0x00519a20,
0x0051bed0, 0x0051c4f0, 0x0051c720, 0x0051d730, 0x0051e3f0 have the same
code at every count, so their differences are not a declaration-count
effect (docs/compiler/OPERAND_ORDER.md section 2).

## StatsOverlay standings drawing

`StatsOverlay::DrawStandings`, the race standings overlay row drawing, is in
[TrackOverlay.cpp](../src/krusty2/TrackOverlay.cpp) (retail `TrackOverlay.cpp`), in retail order after the score comparator `0x005199f0`,
tagged `//! nonmatching`: authentic VC6 SP3 emits 1,004 bytes
against the complete 1,002-byte retail function at `0x00519a20`, with 605
relocation-resolved matching positions. The semantic member names remain
provisional.

### Identity and complete extent

The retained test decodes every byte through `0x00519e09`. It checks all
three returns (`0x00519c99`, `0x00519dd9`, `0x00519e09`), all branch targets,
ten direct calls and ten indirect calls. Six alignment NOPs follow the final
return; they are outside the function. No extent is shortened to fit the
candidate, and this body has no SEH registration or cleanup funclet.

Raw RTTI identifies the primary StatsOverlay table at `0x00558680`, its
COL at `0x0055f6e8`, and its zero-offset base relations. The constructor at
`0x00519370` installs that table. `CreateOverlays` allocates `0x9b8` bytes
at `0x004e0a39` and calls the constructor at `0x004e0a5d`; the existing
`Redraw` calls DrawStandings at `0x005198b7`. The fixture separately pins
the actual VC6 class size, method-pointer ABI and accessed field offsets.
These facts establish the receiver and invocation; they do not make every
provisional field name an original source name.

The two iterator calls now use the existing `BikeRace::NextBike` provider
at `0x004204e0`, through an explicit receiver and return-view cast. The
primary BikeRace identity, `localRacer` at `+0x38`, and the actual iterator
body support this narrow connection. The returned racer remains a local
view. In particular, the enabled flag is reached through its virtual-base
pointer, rather than treating the flag as a primary-object field. Raw
KrustyBike constructor stores, the `0x005546ec` virtual-base table
`(-4, 0x1608)`, and the GameObject COL at offset `0x160c` are checked.
The prepared native racer windows reproduce that layout. This is not a
claim of complete equivalence between all racer view declarations.

### Validation unit and object preservation

The behaviour test links a validation unit sliced from the canonical file
(`tests/track_overlay_unit.py`): the unit includes, its GDI import
declarations and `DrawStandings`. Both iterator calls (body offsets 172 and
220) go to the existing `BikeRace::NextBike`; CollectRacers, in the same
unit, casts to `BikeRace` at its call too.

The validation object has five nondebug sections and 27 relocations:
40 bytes of compiler directives, a 1,008-byte code section containing the
1,004-byte body plus padding, two writable string sections of 14 and three
bytes, and a four-byte read-only `60.0f` constant. It introduces no BSS,
CRT initializer or duplicate runtime state, and its function has the same
bytes and named relocations as the canonical unit. The canonical unit
complete object (231 nondebug sections, 1031 relocations) is pinned in the
`stats_standings` group of `tests/pins.json` and reproduced by the game
compile command.

### Executed helper graph

The fixture executes the validation unit body and these source
helpers. Each extracted helper is compared against both its complete
retail extent and its canonical source object, including named relocation
targets and addends.

| Helper | Retail address | Bytes |
|---|---:|---:|
| BikeRace::NextBike | `0x004204e0` | 162 |
| FormatMinutesSeconds | `0x00518640` | 67 |
| CompareScoresDescending | `0x005199f0` | 43 |
| TrackGame::LoadResourceString | `0x00521970` | 189 |
| PCTextureMap::LockSurface | `0x004c79e0` | 99 |
| PCTextureMap::UnlockSurface | `0x004c7a50` | 25 |
| PCTextureMap::Upload | `0x004c7640` | 385 |
| PixelFormatBytesPerPixel | `0x00511970` | 78 |
| Overlay::TintRows | `0x004b6880` | 484 |

The previously reviewed nonexact
[RestoreRect](OVERLAY.md#overlay-rectangle-restoration) also executes unchanged. Its
365-byte source body is checked at 77 matching positions. Test-only
qualified-call adapters dispatch the three PCTextureMap virtual methods
to their actual source bodies; they prevent accidental recursive virtual
dispatch and do not substitute rendering algorithms.

Only the validation copy of DrawStandings has its direct calls redirected
to this shared source/helper graph and native CRT. The candidate is not
patched. This compares whole-method behavior with common verified helpers;
it does not execute an untouched retail rendering graph.

The actual linked VC6 CRT executes sorting, formatting, conversion and
memory/string operations in the C locale. Full `qsort` (340 bytes),
`shortsort` (78), `swap` (44), `sprintf` (82) and `_ftol` (39) are checked
against retail. Native checks verify qsort's internal destinations and the
sprintf wrapper's `_output`/`_flsbuf` destinations. The formatter's entire
internal graph is not claimed retail-identical. The two runs share the
same linked native CRT. The test reports **30 strict comparisons**:
18 dual helper comparisons, seven constructor/loader/caller comparisons,
and five CRT comparisons.

### Native behavior and limits

`tests/fixtures/stats_standings_compare.cpp` compares complete prepared
state, pixels, guard windows, global selection, callback transcripts,
return/completion state, access-violation address and kind, and floating
point control/status. State is captured at callback boundaries as well as
on return or exception. Ordinary cases explicitly require completion
without exceptions; intentional faults have independent classification
and partial-state assertions.

There are **3,228 scenarios**, including **78 access violations** and
**26 scripted exceptions**:

| Matrix | Cases |
|---|---:|
| 1–11 racers, every local position, score order, disabled nonlocal racer, cached/changed rows | 2,024 |
| Seven race modes, resource/GDI return statuses and cached rows | 56 |
| Three pixel formats, three pitches, whole/strided copy and 0–4 rows | 90 |
| DC/release statuses, upload failure returns, color key and extra mip level | 72 |
| Lock/unlock failure masks | 256 |
| Two prepared backing-buffer aliases and copy shapes | 4 |
| Ties, finite fractional scores, three precisions and four rounding modes | 168 |
| Callback-discovery baseline | 1 |
| Fifteen mutations at each of 26 reached boundaries | 390 |
| Scripted exception at each boundary | 26 |
| Invalid receiver/global/owner/virtual-base/texture pointers | 6 |
| Progressive source/destination copy faults | 16 |
| Progressive sprintf destination faults | 11 |
| Nine finite time values across precision/rounding controls | 108 |

Independent row oracles build expected decimal strings without using
qsort or sprintf, verify ordering, the six-row cap, local-racer inclusion
and cached early returns. Independent pixel oracles model copy, scripted
text marks, actual tint conversion and upload. Additional assertions check
rectangles, fonts, DC arguments, resource fallback, partial DWORD copy
prefixes, formatting prefixes and locks retained when execution faults.
Global-pointer mutation switches to safely different race-mode/time fields;
an independent expected row/count assertion exposes subsequent reloads.

The platform boundary is scripted. GetDC always writes its prepared output,
including when returning nonzero or `0x80004005`. LoadString and text
measurement always write prepared text/SIZE even when returning failure.
SelectObject has a successful prepared font lifecycle. DrawText records
arguments and writes a deterministic white pixel; it does not rasterize
real fonts. DirectDraw surfaces implement finite lock, DC, blit, color-key
and attached-surface contracts. Actual source upload and tint code run
against those surfaces. These tests do not establish real GDI, device,
resource loading or a complete rendered game frame.

Inputs have at most eleven returned racers, at least one enabled local
racer, bounded initialized strings and finite scores/times. The complete
StatsOverlay, TrackGame and texture windows and the relevant racer storage
are prepared directly; constructors and lifetime are not exercised by the
native fixture. Floating-point exceptions are masked, with three precision
and four rounding settings. Missing-local, empty, oversized, NaN, infinite,
unmasked-FP and unbounded copy/string cases are not validated. The two
overlap cases describe finite emitted VC6 behavior, not portable overlapping
memcpy semantics. Fault comparisons cover observed partial memory, lock,
font and DC state, not arbitrary register context or resumption.

### Functional build review

DrawStandings compiles as part of TrackOverlay.cpp in the functional
build; it agrees with retail under `tools/emu_diff.py stats_draw_standings`
(400 runs). No playable-race claim follows.

Reproduce on Windows with the private toolchain and retail image:

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH = '.;tests'
python -m unittest test_stats_standings_draw -v
```

## ChatOverlay name-tag drawing

`ChatOverlay::DrawNameTag(void*, int)` is in [TrackOverlay.cpp](../src/krusty2/TrackOverlay.cpp) (retail `TrackOverlay.cpp`), in retail
order after `0x0051e390`, and is a calibration case. It draws the
cue/racer text and updates the corresponding
`NameOverlay` width and source rectangle. The source emits **974 bytes**,
all **974 matching retail** with relocations resolved.

### Complete extent and receiver

Retail begins at `0x51e3f0`, ends with `RET 8` at `0x51e7bb`, and includes its
last two return-immediate bytes through `0x51e7bd`. All decoded branches land
inside this full extent. Two padding bytes precede the independent strict
50-byte `CycleNameTagShade` at `0x51e7c0`. The method has no local exception
registration or cleanup funclet. The eight byte differences are register
choices around the racer-value and position formatting branches; no source
rewrite was made to improve that score.

This nonvirtual method is identified through its actual calls, not a shared
vtable address. Complete strict `RedrawNameTags` (`0x51e910`, 308 bytes) calls it
at `0x51e9d2` and `0x51e9ec`, passing the same primary `ChatOverlay` receiver.
That caller obtains and releases the surface DC. `DrawNameTag` itself only
selects/restores its font; it does not acquire or release a DC.

The raw `ChatOverlay` table is `0x558854`, with COL `0x55f838`, object offset
zero and literal name `.?AVChatOverlay@@`. Its strict 282-byte constructor
writes that table at `0x51cdfc`. The allocation sequence in `CreateOverlays`
pushes `0x3e0` at `0x4e08e4`, calls the allocator at `0x4e08eb`, and calls the
constructor on the returned primary pointer at `0x4e090a`.

`NameOverlay` has primary table `0x55860c` and COL `0x55f690`. Its 117-byte
constructor and 242-byte `Create` method are strict. The decoded
`CollectRacers` producer allocates `0x174`, calls those methods, and stores the
returned primary pointer into `nameTags`, starting at `ChatOverlay+0x2d8`.
The extra cue-tag chain stores the same kind of pointer at the count index.
`CollectRacers` (586 bytes) is exact in TrackOverlay.cpp too; these
instruction/producer facts are checked independently of it.
Field names and the partial racer view remain provisional; the regression
pins the actual used layouts independently.

### One shared mutable flag

The DWORD at retail `0x68a444` is in the zero-filled virtual tail of writable
`.data`, with no file-backed bytes. `DrawNameTag` reads it to select the numeric
value branch; canonical `ChatOverlay::RenderPre3D` also reads it. The existing
canonical definition now has ordinary C++ external linkage at its original
position:

```cpp
int s_UnknownGlobal68a444;
```

Its original `.bss+0x40` offset remains unchanged in the 72-byte section with
flags `0xc0400080`. Only the visibility and decorated name change, from local
`_s_UnknownGlobal68a444` to external `?s_UnknownGlobal68a444@@3HA`. It remains
writable storage, not a constant false branch or a new duplicate flag.

The behaviour test links a validation unit sliced from the canonical file
(`tests/track_overlay_unit.py`): the unit's includes, its GDI import
declarations, this flag definition and `DrawNameTag`. The unit therefore
carries the flag as four private zeroed `.bss` bytes; there are no
include-context macros or linker aliases.

The validation unit's `DrawNameTag` has the same complete bytes and named
relocations as the canonical unit's. The canonical unit's complete object
(**231 nondebug sections, 1031 relocations**, with `TrackOverlay.cpp`
literals named by path) is pinned and reproduced by the game compile
command.

### Actual CRT and platform boundaries

The three direct calls, `0x51e439`, `0x51e568` and `0x51e5a1`, call `sprintf`
at `0x534aaf`. Copies, concatenations and length scans elsewhere are emitted
inside the complete candidate body. There are no other direct game helpers.
The six indirect calls use exactly three PE imports: GDI32 `SelectObject` and
`GetTextExtentPoint32A`, and USER32 `DrawTextA`.

The native fixture runs the real linked VC6 `sprintf`. The `LIBCMT.LIB` member
`build/intel/mt_obj/sprintf.obj` is independently checked over its complete
82-byte wrapper, with its named `__output` and `__flsbuf` relocations resolving
to retail `0x539359` and `0x539241`. At runtime, all 82 wrapper bytes are checked
apart from those two relocation operands, whose actual native destinations
are checked against the linked `_output` and `_flsbuf` symbols. The reference
redirects only its three verified `sprintf` calls to this same native routine.
This establishes the wrapper and a shared actual CRT formatting boundary;
it does not claim byte identity of the entire internal CRT formatting graph.
The finite tests set the C locale explicitly.

Both sides use the same scripted GDI callbacks. The fixture verifies original
retail call/IAT targets before installing them. `GetTextExtentPoint32A` always
writes both `SIZE` fields, including scripted failure returns. `DrawTextA`
records text, flags and rectangle values and can mutate the rectangle.
`SelectObject` tracks the selected font and supports scripted null/error
returns. These explicit initialized-output contracts do not establish arbitrary
unwritten Win32 failure outputs, real glyph measurement or real GDI handles.

### Native validation

`tests/test_chat_name_tag_draw.py` protects **97 strict game cases**, the
additional strict CRT wrapper, the canonical object and **5,864 native scenarios**.
The matrix includes 64 access-violation outcomes and eight scripted exceptions:

| Cases | Contract |
| --- | --- |
| 1,008 | Cue/racer branches, counts 0/1/3/10/11, name/position options, seven signed positions and four finite string lengths |
| 2,250 | Signed source/measured/prior widths, equality thresholds, odd margins, signed extrema and rectangle origins |
| 18 | Two branches, three font-selection outcomes and three measurement/draw statuses |
| 201 | Numeric branch, exact quarter values from -25 to 25, independent decimal-string oracle |
| 2 | DrawText rectangle mutation: cue local rectangle versus racer stored rectangle |
| 144 | Twelve finite raw float patterns, three x87 precisions and four rounding controls, exceptions masked |
| 6 | Prepared writable overlaps between tag fields and overlay rectangles |
| 120 | Fifteen mutations at each of four reached callbacks in both branches |
| 8 | An exception at each reached callback in both branches |
| 55 | Null/invalid receivers, game/racer/tag pointers and progressive guarded field/string availability; two valid guard endpoints complete |
| 4 | Progressive source-rectangle writes reaching a guard page after 0/4/8/12 bytes |
| 2,048 | Deterministic varied finite positions, widths and strings, with independent output oracles |

The independent string oracle builds integers and exact quarter decimals using
integer arithmetic rather than `sprintf`. It checks the cue/racer DrawText
flags `0x8124`/`0x8125`, text, lengths, width clamping, strict `width+4 < sourceWidth`
threshold and signed half-margin behavior. Unsigned arithmetic models the
observed x86 wrap for the bounded extreme-width checks. This does not assert
portable C++ behavior for every possible overflowing signed input.

The cue branch draws before measuring and uses a local rectangle. The racer
branch measures first and passes its stored rectangle to DrawText. Separate
mutation oracles protect that distinction and the resulting stored source
rectangle. Font oracles check restoration of the initially returned font even
when the member or selected-font state changes during a later callback.

Every requested callback mutation must be reached. Invalid replacement tag or
racer pointers have explicit fault-versus-completion, access-kind/address and
font-state oracles. Ordinary prepared cases must complete without an exception.
Guard comparisons include all accessible memory and the exact AV address/kind.
The progressive-write oracle independently checks the entire 4KB accessible
page, including the valid rectangle prefix and untouched bytes. Exceptions do
not invent font restoration or the outer caller's DC release.

The fixture snapshots full declared `ChatOverlay` and `NameOverlay` storage,
the full prepared `TrackGame` buffers, the declared partial racer views, both
guard pages, global game pointer/flag, and selected-font state at callbacks and
completion. The actual used sizes/offsets are separately compiled against the
real headers. Raw prepared storage does not establish constructors, lifetimes
or full class equivalence for provisional views. The validation unit's copy
of the canonical flag definition is checked as zeroed writable 4-byte BSS.
Actual game storage ownership is covered by the canonical-object pin above.

All local strings stay within the two 128-byte method buffers; the longer cue
member does not justify unbounded formatting. Access-fault cases stop at guarded
reads rather than claiming arbitrary overflowing buffers. FP status/control are
compared without tolerances, with exceptions masked; NaNs, infinities, unmasked
FP exceptions and exception resumption are not established. Scripted GDI and
prepared state do not demonstrate integrated HUD rendering, startup or racing.

### Functional build review

DrawNameTag is exact and compiles as part of TrackOverlay.cpp in the
functional build. Its game dependencies are the canonical flag and
`LpGame`; the other imports are the actual CRT and OS functions listed
above. This is not integrated HUD or racing validation.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_chat_name_tag_draw -v
```

No private objects, retail bytes, compiler libraries or native executables are
part of the source distribution.

## StatsOverlay cue default method

`StatsOverlay::SetCueIndex(int)` supplies the missing default method
called by `BaseQuarryEvent::Tick`. Its ordinary empty C++ emits retail's complete
three-byte `RET 4` at `0x00464e80`, followed by thirteen alignment NOPs. The
neighboring one-byte collision return at `0x00464e90` has a different calling
convention. Neither method is identified solely by sharing an empty address.

TrackOverlay.cpp defines it, after SetStatsSource (`StatsOverlayDefaults.cpp`
until W4 U5). The unit is provisional, the class's unit: `0x00464e80` is an
identical-code fold inside FollowCam.cpp's span, so it places no owner and the
method's place in the file is unknown (an `//! order` tag). TrackOverlay.cpp
holds every other out-of-line StatsOverlay method, including the folded
OnControlPress, and its constructor writes the primary table.

The complete strict 1,049-byte `BaseQuarryEvent::CreateOverlays` allocates
`0x9b8` bytes, passes the primary pointer to the StatsOverlay constructor, and
stores its result at event `+0x5c`. The complete strict 133-byte constructor
writes primary vtable `0x00558680` and returns the same pointer. Raw RTTI at
COL `0x0055f6e8` has object offset zero; StatsOverlay, Overlay, GameObject and
BaseObject have nonvirtual primary base offsets zero.

The strict 976-byte `StatsOverlay::LoadPanel` returns the original primary
receiver on success, or null on failure. CreateOverlays stores that result
back into event `+0x5c`. The complete strict 358-byte quarry tick checks the
cue index against minus one, pushes it as the sole argument, loads the same
primary receiver into ECX, and calls `0x00464e80` at `0x004de4a3`. It consumes
no return value and performs no caller stack cleanup. The method name and its
precise semantic purpose remain provisional.

In TrackOverlay.obj the method is one 16-byte executable COMDAT containing the
full return and padding, with no relocation. (While it had a file of its own,
that object held only the compiler directives and this COMDAT.)

`tests/test_stats_overlay_default.py` retains five complete strict comparisons,
the raw RTTI and allocation/return/caller chain, the method's complete section
including flags and payload, and compiled size/member-offset checks. The
calibration runner includes the full three-byte method. These checks establish
the narrow provider and call ABI; they do not execute a complete quarry event
or rendering lifetime.

```powershell
$env:PYTHONPATH = '.;tests'
python tests/test_stats_overlay_default.py -v
```

Set `VC6_ROOT` and `MCM2_EXE` to the verified private inputs. Before the game
linked, the isolated real build `build-0s5uw7qd` compiled 261/261 translation
units and removed only this method, reducing unresolved symbols from 223 to 222.
All 260 preceding game objects retained 10,693 nondebug sections and 45,776
relocations, without filename exclusions. This does not establish startup, menus
or racing.
