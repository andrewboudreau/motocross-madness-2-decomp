# MediaControl and MovingPart

Canonical reconstruction: `src/krusty2/MediaControl.*`, and
`src/krusty2/Mechanism.cpp` with `MovingPart.h`. The gap is
`0x004a2350..0x004a2ac0`, between the quaternion helpers' vector set
(`.CRT$XCU` 179-182, `0x004a2210..0x004a2340`) and the allocation accounting
unit (`0x004a2ac0`). No `__FILE__` literal reaches it, so every file name is
ours (tier 3).

## MovingPart (2 exact)

No literal or RTTI names these two either; the class, function and member
names are ours (tier 3).

- `0x004a2350` `GetMatrixRow` (66 bytes, cdecl, hidden result) returns
  `m[row][0..2]`. MorphBastardModifier and Bike call it.
- `0x004a23a0` is the `MovingPart` constructor (`ret 0xc`). It finds a named
  node below a root through `SoultreeObject::FindByName` (`0x004fdae0`),
  copies the node's local matrix to `+0` (`0x004fca60`), and stores the
  node at `+0x40`, its third argument at `+0x44` and zero at `+0x48`.
  MovingPart is the non-polymorphic base of Tire (mdisp `0x17c`) and of the
  Shock family (mdisp 4); see `src/krusty2/Tire.h` and
  `src/krusty2/Suspension.h`.
- The destructor is out of line and empty: the shared `RET` at
  `0x00464e90`, defined after the constructor in Mechanism.cpp
  ([VEHICLE.md](VEHICLE.md#independently-identified-gameplay-defaults)).
- Nothing calls across the boundaries, and the two read no data, so
  nothing ties them to the quaternion helpers' unit before them or to
  MediaControl's after: U4 gave them a unit of their own, `Mechanism.cpp`,
  whose name sorts in that bracket (provisional;
  [UNITS.md](UNITS.md#status)).

### GetMatrixRow

The source form that mattered: `GetMatrixRow` copies the three components
into a local one by one, which gives retail's stack temporary
(Mechanism.cpp tags it `//! codegen`). Returning `*(Vector3*)m->m[row]`
copies straight to the hidden result, and a `Vector3(x, y, z)` temporary
goes through the x87.

## MediaControl (17 of 17 exact)

RTTI `.?AVMediaControl@@` (vtable `0x005551c0`): MediaControl : GameObject :
BaseObject, single non-virtual inheritance at mdisp 0 (tier 1). It is a
GameObject that plays a movie through DirectShow multimedia streams;
UIVideoStatic (gameui.cpp, line 0x264d) creates it with a 0x80-byte `new`.
Its code is `0x004a23d0..0x004a2abf`. The GUIDs it passes are, by value
(tier 1): CLSID_FilterGraph / IID_IGraphBuilder (`0x00558ee0`/`0x00558ef0`,
only to test that DirectShow is installed), CLSID_AMMultiMediaStream /
IID_IAMMultiMediaStream (`0x00558ec0`/`0x00558ed0`), MSPID_PrimaryVideo /
MSPID_PrimaryAudio (`0x00558eb0`/`0x00558ea0`), IID_IDirectDrawMediaStream
(`0x00558e90`), IID_IDirectDraw (`0x00556080`) and IID_IDirectDrawSurface4
(`0x005560f0`). MediaControl.h declares the interfaces by slot, in the
amstream.h / mmstream.h layouts. The COM methods carry their
mmstream.h/amstream.h names (interface identity from the IIDs passed,
method from the slot index). The streaming values MediaControl.cpp passes
(`STREAMTYPE_READ`, `STREAMSTATE_*`, `COMPSTAT_WAIT`, `SSUPDATE_ASYNC`,
`AMMSF_ADDDEFAULTRENDERER`, `DDSFF_PROGRESSIVERENDER`) and vfwmsgs.h's
`VFW_E_NO_AUDIO_HARDWARE` come from `src/sdk/SdkCompat.h`, as macros where
mmstream.h, amstream.h and ddstream.h declare enumerators.

Slots 4..7 (Disable, Enable, OnDisable, OnEnable) are folded with
SoundGroup's identical bodies (`0x00401e20`, `0x00401e40`, `0x00401e60`,
`0x00401e80`): GameObject's version, then SetPaused with 1 to disable and
0 to enable.
Member names are ours: `Open` (`0x004a2560`), `IsDirectShowInstalled`
(`0x004a23d0`), `BlitFrame`
(`0x004a2a90`), and fields such as `multiMediaStream` (+0x50),
`videoStream` (+0x5c), `videoDrawStream` (+0x60), `videoSample` (+0x64),
`pausedTime` (+0x68) and `doneCallback`/`doneOwner` (+0x70/+0x74).

### MediaControl::Restart

`0x004a2900` (50 bytes) matches with a `do { ... break; ... } while (0)`
body. That form places the shared `return 0` before `return 1` (`jl` to
it, then `jge` over it). The `&&`, nested-if, early-return, `goto`,
ternary and result-flag forms all put `return 1` first. MediaControl.cpp
tags it `//! codegen`.

### MediaControl::Open

`0x004a2560` (646 bytes) is strict exact (it was 53/646, 656 bytes
compiled). It follows the DirectShow SDK's multimedia-streaming open
sequence (ShowStrm's OpenMMStream and RenderStreamToSurface, recalled from
memory: external context, see [EVIDENCE](EVIDENCE.md#published-sources)),
and two forms matter (MediaControl.cpp tags it `//! codegen`):
- every result is kept in `hr` (`hr = call; if (FAILED(hr))`, as the
  SDK's `CHECK_ERROR` does). That gives retail's extra callee-saved
  register (zero in `ebx`, `&videoDrawStream` in `ebp`); testing the calls
  directly is the 53-byte form below;
- the frame descriptor's width is stored before its height (642/646 the
  other way round).

Whether the zero tests (`!= S_OK`) also go through `hr` does not matter.
The [functional build review](#functional-build-review)
records the complete-body native COM/output/alias/failure comparison and
the remaining real-device and decoder limits.

## Open `0x004a2560`: forms tried before the match

The notes from before Open matched. None of these kept the HRESULT in a
variable, which is what matched (above).

```text
0x004a2560 (open, 646 bytes; 9% masked): every call, argument, GUID and
branch target matches. Retail keeps a zero in ebx and &videoDrawStream in ebp
after the QueryInterface for the DirectDraw stream and pushes ebx for the
later zero arguments; VC6 here pushes immediates and uses one register
fewer, so the frame offsets differ by one dword. Neither local order nor
moving the `surface = 0` store before the memset changes it. Retail's ebx
holds &videoStream and then videoStream itself (the QueryInterface `this`)
before the zero; VC6 here reloads it into eax.

The zero register itself is reachable: `IDirectDrawSurface7* surface
= 0;` as a declaration initialiser (with the later `surface = 0` kept)
makes VC6 keep the zero in a register and reproduces retail's frame (637
bytes). But retail births the `xor ebx, ebx` inside the inlined memset
after that QueryInterface and keeps &videoDrawStream in ebp and videoStream in
ebx; VC6 hoists the xor to entry and swaps ebx/ebp, so the score stays.
Zeroing `surface` both before the memset and after frameHeight gives 11%
with two stores. The initialiser in a block opened after the
videoDrawStream QueryInterface (later `surface = 0` kept) scores 73 of 646
strict against 53, but VC6 still births the zero at entry (in ebp,
&videoDrawStream in ebx) and adds a store, so it is not adopted. A bare
block (53) or the rest nested under `>= 0` instead of the goto (50; 64
with the initialiser) do not help.
Retail's second memset fills with eax, the zero the DirectDraw
QueryInterface's `jne failed` test leaves there.
```

## Reproduce

```bash
python3 tools/compile.py --compiler vc6 --vc6-root "$VC6_ROOT" src/krusty2/Mechanism.cpp -o work/Mechanism.obj
python3 tools/match.py --exe "$MCM2_EXE" --target-va 0x004a23a0 --target-size 48 --obj work/Mechanism.obj --symbol '??0MovingPart' --bindings src/krusty2/Mechanism.bindings.json
python3 tools/run_calibration.py --exe "$MCM2_EXE" --compiler vc6 --vc6-root "$VC6_ROOT"
```

## Opening a movie stream

`src/krusty2/MediaControl.cpp` contains the complete readable
`MediaControl::Open` candidate, in retail order between the destructor and
`Tick`. It moved there from its sample (`883a92cc` source and bindings) and
is now strict exact (646/646); the native test links it through a validation unit extracted with
`tools/unit_source.py` and checks the bytes equal the whole unit's. `gameui.cpp`
needs this missing provider for video controls. `MediaControl` is an RTTI
class; the method name and original translation-unit ownership remain
provisional.

### Extent and dependency evidence

The full retail body is **646 bytes**, `0x004a2560..0x004a27e6`, including
both `ret 0x10` tails at `0x004a27c2` and `0x004a27e3`. Ten NOPs precede
the next function. Every direct branch targets a decoded instruction in
that complete body. There are two direct game calls and seventeen indirect
calls: two Win32/COM import calls, fourteen stream/surface interface calls,
and the receiver's virtual Release call. Their exact sites and slot operands
are checked by the test. There is no local EH registration or cleanup
funclet.

VC6 SP3 `/O2` emits **646 bytes**, all matching after relocations are
resolved (the earlier form emitted 656 bytes with 53 matching positions).
The complete body is tested without shortening its extent. The standalone object defines
only Open, has no CRT initializer and imports only its two game helpers,
two APIs and seven GUID constants.

The two direct helpers, `GameObject::SetRenderContext` (12 bytes) and
`MediaControl::IsDirectShowInstalled` (51 bytes), are strict in the actual
source-build objects from `build-hbhhwx9h`. Six GUIDs resolve through the
existing VC6 SDK libraries, and IID_IDirectDrawSurface4 through `tests/fixtures/sdk_guids.cpp`, the
`SdkGuids.h` list PCVideoCard.cpp defines. The test links those providers and checks
all seven complete 16-byte values against retail, both in the linked PE and
at execution, including readonly section attributes. It does not define
test-only substitute GUID values.

The unchanged source check compiles the baseline and current source with
current headers. Both complete nondebug sections, including all code and
relocation destinations/types/addends, are identical. Source-text comparison
normalizes only Git's LF versus the working tree's CRLF; there are no source
edits or filename-storage exceptions. Private reproduction/evidence:
`work/game-build/check_media_open_source.py` and
`work/game-build/media-open-source-proof.json`.

### Functional build review

The functional build first admitted the standalone source as
`reviewed-nonexact`; it now compiles from `src/` and is strict exact. Before the
game linked, fresh build `build-kioe61ys` compiled **211/211** source units and
reduced unresolved names from **439 to 438** against `build-hbhhwx9h`: only
`MediaControl::Open` was removed, with no new missing names. This closed the
movie-opening provider without claiming integrated playback. The isolated
comparison is recorded in `work/game-build/media-open-link-delta.json`.

Open assigns the render context, checks DirectShow availability, creates a
multimedia stream, initializes it, adds video and optional audio, converts
the filename and opens it, then obtains the video and DirectDraw stream
interfaces. It reads the video format, creates the sample surface and stream
sample, obtains the surface interface, and creates a frame surface using the
current render surface's description. On success it stores the frame
rectangle and returns itself. Failure dispatches the receiver's virtual
Release and returns null.

The instructions distinguish operations that require HRESULT zero from
those accepting any nonnegative HRESULT. The audio-stream call also accepts
`0x80040256`; neighbouring failure codes take the failure path. The extra
multimedia-stream AddRef is retained. Callback/owner fields and intermediate
interface outputs are stored at the same points as retail; no automatic
cleanup absent from the body is added.

`tests/test_media_control_open_behavior.py` runs **11,125 native scenarios**
against the complete hash-pinned retail function and the actual separately
compiled `/O2` candidate. The independent fixture uses `/Od`. Only the two
audited direct calls in the private reference mapping and the two import
operands in the private executable are redirected. The compiled candidate
object is not rewritten. No retail dispatch or fixture enters the production
build.

All 0x80 receiver bytes, two render targets and displays, twenty distinct
interface objects and both filename stores are compared at every dependency
boundary and after execution. Ordered transcripts retain receiver and output
pointer identities, GUID identity, incoming output values, HRESULT-dependent
state, modeled reference counts, complete 108/124-byte descriptors, the full
initialized 260-character wide path, return values and exception/fault data.

Coverage includes:

- Ten HRESULT values at every result boundary, including zero, positive
  success values, signed extremes, the accepted no-audio value and adjacent
  failures. DirectShow absence and ignored AddRef/conversion return values
  are also checked.
- Five interface alias patterns, distinct output banks, existing versus null
  member outputs, success with null or unwritten outputs, and output writes
  on failure. These distinguish reloads and cached receiver/interface values.
- Varied dimensions including zero and signed extremes, paths from zero to
  259 bytes, and exact descriptor initialization and subsequent field updates.
- Exceptions at every boundary in four representative traces, and mutations
  of render context, display ownership, stream/interface fields, dimensions,
  frame surface and callback fields. Null target, display, DirectDraw and
  render-surface paths compare actual access violations.
- Independent expected outcomes for successful opening, missing DirectShow,
  accepted/rejected audio errors and positive HRESULT handling. Success must
  perform eight output writes and one additional AddRef, retain the supplied
  callback/owner, and pass the expected frame flags, caps and dimensions
  while preserving the other descriptor bytes.

This is a finite scripted boundary test. It does not create real DirectShow
streams, decode media, execute DirectDraw drivers, or prove live movie
playback. The virtual Release boundary records dispatch and models a remaining
reference; downstream destructor/resource teardown is not executed. The
format and surface interfaces supply deterministic complete descriptors.
The character-conversion boundary writes a complete initialized path even
when returning zero, so that case proves only the ignored return value with
written output. Actual conversion failure leaving an uninitialized local
path is outside the compared input contract. COM output failures and C++
exceptions are deliberately scripted; no arbitrary COM implementation or
invalid-pointer equivalence is claimed.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_media_control_open_behavior.py -v
```
