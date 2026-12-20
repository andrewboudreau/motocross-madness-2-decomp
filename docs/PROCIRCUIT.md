# ProCircuit.cpp and ProCircuitProcs.cpp

These are the pro circuit career and its dialogs: `src/krusty2/ProCircuit.*`
and `ProCircuitProcs.*`. Helper names follow their bodies (`FreeSchedule`,
`LoadSaved`, `Save`, `AdvanceAfterRace`, `PickComputerRacers`, `OpenPage`,
...); the rest are provisional.

**ProCircuit.cpp** (`0x004d3480..0x004d4b1f`). Evidence: the `__FILE__`
literal at `0x005718ac` (xrefs `0x004d34a1..0x004d45c2`); the unit closes
with its kVec3 `$E` set `0x004d49e0..0x004d4b1b` (vectors
`0x00689ab8..0x00689af7`, which no ProCircuit code reads). The object is the career at TrackGame+0x3444
(0x12e5 bytes; ProCircuitProcs allocates that size). It is named `ProCircuit` after the unit (its constructor pushes that
`__FILE__` literal), and TrackGame.h includes
ProCircuit.h. Its fields sit at odd offsets, so it is byte-packed. The
first 0x1225 bytes are what the load and save functions read and write.
Before it:
- `0x004d28b0..0x004d2936`: Point2D's out-of-line methods
  (`src/krusty2/Point2D.cpp`, TU name unattested).
- `0x004d2940..0x004d347f`: the engine gearbox/RPM unit
  (`src/krusty2/Powertrain.cpp`, TU name unattested): strings "Gear
  Ratios invalid in %s", "Rpm Limits (%d,%d) invalid in %s" and "Unable to
  find optimum shift range for GEAR=%d", constructed by Vehicle.cpp
  (`0x005260df`). Its code `0x004d321a` reads `0x00689a88`, the zero vector
  of the `$E` set `0x004d3340..0x004d347b` that closes it.

Exact (17): the constructor (PCTables.pb, PCNames.txt, PCSched.pb), the
destructor, schedule free and read, new career, load, save, advance,
racer pick and the eight `$E`.

**ProCircuitProcs.cpp** (`0x004d4b20..0x004da51f`). Evidence: the
`__FILE__` literal at `0x005719e0` (xrefs up to `0x004da35c`); the unit
closes with its own `$E` set `0x004da3e0..0x004da51b`, whose vectors
`0x00689b08` and `0x00689b28` are read at `0x004d6aba` and `0x004d73df`. The slot-29 procedures belong to the
RTTI PC*Dlg vtables. The type descriptors of PCStartupDlg, PCCentralDlg and
PCLastRaceDlg sit in other files' data, the others in this file's.

Exact (36):
- The eight `$E`.
- Three qsort comparators.
- The state-dialog opener `0x004d4ba0`.
- The slot 29 of PCStartupDlg, PCNewDlg, PCCentralDlg, PCCentralNextDlg,
  PCCentralStandingsDlg, PCLastRaceDlg, PCFailedDlg, PCFinishedDlg,
  PCBonusTrackDlg, PCNewEventDlg and PCCompleteDlg. PCBonusTrackDlg's
  (`0x004d9cd0`) declares its text buffer in each case that uses it
  ([PCBonusTrackDlg::HandleEvent](#pcbonustrackdlghandleevent)).
  PCNewEventDlg's (`0x004d9fd0`) /GX prologue loads `mov edx,[esp+4]` between the fs:[0] load and `push -1`;
  `mcm2tool/resolved_match.py` recognises that shape so its handler
  `0x0054d257` binds.
- Their helpers.
- PCCentralBikeRiderDlg's slots 13, 26 and 31, its plate painter and rider
  store. Slots 13 and 26 (`0x004d77d0`, `0x004d72a0`) share their bodies
  with MPBikeRiderDlg's vtable, 26 also with SPBikeRiderDlg's
  (identical-code folding; the kept copies sit among this file's code).
- The race payout `0x004d8c40` (since 2026-12-07).

Source forms needed:
- Clamped copies use a `sizeof`-based macro.
- Inline helpers keep the CircuitNNN.pc search loop unrotated.
- The race payout (`0x004d8c40`) names the race's winnings, stunt, repairs
  and medical in locals after `paid += winnings` and computes the net from
  them (inferred from the bytes). Retail keeps stunt in ecx and repairs in
  edx across the net, subtracts medical first and reloads it for its total.
  With the members read in place (427/883) VC6 subtracts repairs first and
  keeps medical instead; with the locals declared in another order, or
  without the `winnings`, `stunt` or `repairs` local, it starts the net
  from the winnings or keeps medical (427 to 862 of 883). The `medical` local makes no
  difference to the code; it is kept with the other three. The order of the
  five terms does not matter (all 120 orders with the members in place, four
  with the locals).

Near misses, tagged `//! nonmatching`: the slot 29 of PCBailoutDlg
`0x004d8fc0` and PCBunnyDlg `0x004d9860`, whose prologue scheduling differs
([PCBailoutDlg::HandleEvent](#pcbailoutdlghandleevent),
[PCBunnyDlg::HandleEvent](#pcbunnydlghandleevent)).

Exact in the unit but not registered: `0x004d59a0` (its reload order flips
with unrelated declarations) and `0x004d6fc0`.

Also exact: PCCentralBikeRiderDlg slot 29 `0x004d6770` and `0x004d7900`,
and slot 10 `0x004d72c0`
([PCCentralBikeRiderDlg::Tick](#pccentralbikeriderdlgtick)).

**`$E` attribution.** A shared-header vector set is emitted after its
unit's functions (see CUBE.md). `.CRT$XCU` lists `0x004d3340`, `0x004d49e0`,
`0x004da3e0` and then `0x004dc4d0` in a row, and their vectors sit in
ascending `.bss` in that order. Each set's vectors are read only by the code
before it: `0x004d321a` (gearbox), none (ProCircuit), `0x004d6aba` and
`0x004d73df`/`0x004d7546` (ProCircuitProcs), and `0x004da591` (ProjectedShadow.cpp,
which owns the `0x004dc4d0` set; see [UNITS](UNITS.md#dynamic-initializers-e-and-unit-attribution)).

## ProCircuit.cpp functions

ProCircuit.cpp's tagged functions, in retail order.

### AdvanceAfterRace

`0x004d41a0`, exact. When the player ends the Supercross series in the top
three, it sets bit 0 of TrackGame's `mode.bikeUnlockFlags` (TrackGame+0x1ee8).
Retail ORs only the low byte of the flags, so the source sets the bit
through a byte pointer; ProCircuit.cpp tags it `//! codegen`.

## ProCircuitProcs.h

The header declares the dialogs with their constructors inline. KrustyUI::OpenMenu
(`0x00499b20`) constructs PCLastRaceDlg in place and calls OpenCareerDialog
(at `0x0049a105`). PCStartupDlg is 0x8074 bytes (PCCentralDlg's allocation
at `0x004d6125`); `samples/gameui/UIDialogLayoutProbe.cpp` checks the other
dialogs' sizes.

## ProCircuitProcs.cpp functions

Entries for ProCircuitProcs.cpp's tagged definitions, in retail order; the
order tags of the two folded OnControl handlers point to
[UNITS.md](UNITS.md#definition-order). Scores are
matching bytes under `vc6_o2_mt` with relocations resolved.

### PCCentralBikeRiderDlg::Tick

`0x004d72c0`, 1291 bytes, exact: both D3DRMVectorRotate angles carry a
`(float)` cast, `(float)(dx * 0.015707964f)` and
`(float)(frameTime * 0.39269909f)`, the idiom Camera::UpdateMatrices uses on
its field-of-view products (inferred from the bytes). The casts emit nothing;
without them (1237/1291) the `mov edi, esp` of each by-value LookAt copy is
scheduled right after the `sub esp, 0xc` instead of after the vtable and
source loads. One dead probe store in the block has the same effect, so the
gap was one IL unit per arm. The same two casts make SPBikeRiderDlg slot 10
(dlgprocs.cpp `0x0044fae0`, 1181 -> 1235/1235,
[DIALOGPROCS.md](DIALOGPROCS.md#spbikeriderdlgtick)) and MPBikeRiderDlg
slot 10 (SelectGamePicProcs.cpp `0x004f8820`, 1214 -> 1268/1268) exact.

Before the casts, as in SPBikeRiderDlg's Tick, only the scheduling of the
by-value Vector3 copies for the camera call differed. kVec3YAxis is this
unit's own copy at `0x00689b28` (ProCircuitProcs.cpp's `$E` vector, as in
the canonical bindings); the sample had bound ProCircuit.cpp's `0x00689ae8`
(1125). Code-free separators between the copies (`if (0) {}`, `if (0)`
around a statement, a zero-trip for, `while (0)`, `switch (0)`, a switch on
a member) all stayed 1237. 2026-11-28, also 1237: `Vector3(viewTarget)`,
`(Vector3)viewTarget`, a target local, a const focus reference, pointer or
NULL casts on the SetFrame arguments, a PCCamera cast of the camera, a named
VectorSum result, a void or `v.x = v.x * s` operator*=, `(float)distance`.
One rotation angle cast alone fixes one arm (1264).

### PCBailoutDlg::HandleEvent

`0x004d8fc0`, 882 bytes, tagged `//! nonmatching`: 836/882 (aligned
222/234; re-measured 2026-12-07). The entry covers
[PCBunnyDlg::HandleEvent](#pcbunnydlghandleevent) too, which shares the
prologue and the init-store differences.

The init case reads the fee and the cash into locals and stores the fee
member last; that gives retail's ecx/edx choices from the first FindControl
call on (750 and 225 with the fee member stored first, as retail does: its
fee goes to ecx with `mov edx, ecx; mov ecx, esi; sub edx, eax`, and every
fee-first form restores the old registers; all fee/cash store orders,
chained and embedded assignments were swept). What remains: retail loads
the message kind into ecx after moving `this` to esi and before loading
TrackGame+0x3444 (the reverse here), and picks ecx/edx the other way for the
TrackGame/module temporaries. Local order, scopes and a `kind` copy do not
move it, nor do per-case circuit locals, a `TrackGame* game` local, a
const/register circuit, an inline circuit getter or a circuit macro (exact
PCNewEventDlg slot 29 has the same source shape and retail's order).
LpGame->proCircuit read in every case, a leading `kind` local and
`self = this` are worse or the same, and no typedef count (0..63) ahead of
the TU makes 0x004d8fc0 or 0x004d9860 exact, so it is not a symbol-arena
tie-break.

Also 836: 0..7 dead initialised locals and seven more init-store forms
(fee-first member forms 750, the others 101). Inline setters for the fee,
cash and shortfall stores (one three-store helper given the loads or the
locals, per-field setters, a cash-and-shortfall setter) are all worse than
the locals form in the same standalone unit (485 or less against its 586).

The prologue, unchanged at 836 (2026-11; 0x004d9860 shares it): the circuit
as `ProCircuit*&`, `ProCircuit* const&`, a `ProCircuit**` slot or `*&`,
assigned after its declaration, a TrackGame local or `TrackGame*&`, the
event kind through an inline accessor or `(*event).kind`, and a comma
`kind = (circuit = ..., event->kind)`. Worse: the fee stored first, and
game/kind/circuit declaration orders with an int, unsigned or const kind
(836, or 91/883 with the kind in eax and TrackGame reloaded).

2026-11, second pass. Retail scan: of the dialogs' HandleEvent methods only
0x004d8fc0, 0x004d9860 and exact PCCompleteDlg 0x004da1b0 load the kind
into ecx, and in 0x004da1b0 that is because the LpGame temporary (eax)
is still live when the kind is loaded (its init case calls
LpGame->proCircuit->Save first); exact PCNewEventDlg 0x004d9fd0 has the
kind in eax as the candidates here do. So retail keeps a LpGame-derived
value live across the kind load in these two as well, and the fee/cash
rotation (series eax, fee ecx stored first, cash eax, shortfall in edx)
follows from it. No source form found that does it, all 836 unless noted:
the cases in command-first order, a default arm, if/else chains for the
switch (72-86), `switch (event->kind - 1)` (68), an unsigned or cast kind;
the circuit through `CircuitOf(game)`, a `TrackGame*&` or a parameterless
inline getter, the kind through an inline accessor, each against six
init-store forms (72 combinations: 836, 750 for the member-first stores
`entryFee = ...; playerCash = ...; cashShortfall = entryFee - playerCash;`,
99-101 for the others); LpGame->proCircuit written out at any one of
the three init reads (836; 750 or 86 with member-first stores); a `game`
local kept live into the init case (89: TrackGame in ecx, kind in eax); the
kind read before the circuit (91/883). A throwaway extra store or test in
the first block never moved the kind to ecx either.

2026-11-28: probe stores (k = 1..6 to an extern int array) at the function
start, after the circuit read and at the head of the init case leave 17
differing instructions (19 for one), so the kind load is not a
block-distance effect; the fee-first orders give 750 or 101 again.

2026-12-07: a `kind` local read before the circuit (four placements, one
through a `TrackGame* game` local) crossed with five init-store forms
(locals with the fee stored last, member-first, fee-first with locals, both
locals then the stores, chained `int fee = entryFee = ...`): best 836,
kind-first 91/883. Read first, the kind takes eax and TrackGame ecx;
retail's register picks need the TrackGame temporary in eax across the kind
load with the circuit read from it afterwards (`mov eax, [LpGame]; ...
mov ecx, [ebx + 8]; mov edi, [eax + 0x3444]`), and the command case never
reads that eax again.
2026-12-19: the SetResourceText inline written out as
`label = FindControl(id); label->SetTextFromResource(...)` at every site
or at any single site stays at 836.

2026-12-20: a declaration-count scan (k = 0..63, scored with
`sweep_variants.score_target`) gives 586/201 at every k;
`tools/register_web.py --all-r` web swaps on eax and ecx (`this` in ecx where
retail has eax at 4 operands); `tools/shift_score.py` 0.917. Stays R.

### PCBunnyDlg::HandleEvent

`0x004d9860`, 1122 bytes, tagged `//! nonmatching`: 1068/1122 (aligned
296/309; re-measured 2026-12-07). It has the prologue and init-store
differences of [PCBailoutDlg::HandleEvent](#pcbailoutdlghandleevent), whose
entry covers both. Forms tried here, base 1068: a
`switch (circuit = ..., kind)` comma form, an event pointer copy,
`event[0].kind`, `char text` ahead of the circuit, a const circuit with
`switch (int kind = ...)` and a series local are 1068. A leading `kind`
local, also with a TrackGame local, keeps kind in eax and moves TrackGame to
ecx (108). The fee stored first, before or after the cash load, gives
retail's first store but not its registers (135-141);
`int fee = entryFee = ...` chains and member-only arithmetic give 225.
Loading debt after fee or cash gives 1048-1054. The loan accepted as two
statements (`money += loanAmount; money -= debts;`) is unchanged (1068;
that case already matches).

2026-12-20: a declaration-count scan (k = 0..63, scored with
`sweep_variants.score_target`) gives 733/269 at every k;
`tools/register_web.py --all-r` web swaps on eax and ecx (`this` in ecx where
retail has eax at 4 operands); `tools/shift_score.py` 0.930. Stays R.

### PCBonusTrackDlg::HandleEvent

`0x004d9cd0`, exact: the text buffer is declared in each case that uses
it. Declared at the top of the function, VC6 gives it another slot and
picks other registers (48 of 755 bytes).
