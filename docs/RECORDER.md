# recorder.cpp

`src/krusty2/Recorder.h` / `recorder.cpp`. Evidence: the `__FILE__`
literal `D:\aardvark\VC\krusty2\recorder.cpp` (`0x00572b04`; lines 442,
477, 535), RTTI `VCRInterface : GameObject` (vtable `0x0055778c`,
overriding slots 0 and 10) and `KrustyVCR : VCRInterface` (`0x00550e9c`),
and the Win32 imports the code calls. The TU starts at `0x004e6f80`. The
kVec3 initializers just before it belong to RaceStatus.cpp (bss and
`.CRT$XCU` order; see [RACESTATUS](RACESTATUS.md)); the shared
`Rectangle2D`/`RenderTarget` code from `0x004e8ad0` follows. Names other
than the RTTI classes are provisional.

VCRInterface records and plays back replays on a worker thread
(`0x004e6f80`, started with `_beginthreadex`): `0x004e7a90` creates the
VCR ring (VCR.h), eleven auto-reset events and a critical section,
then starts mode 0, 1 or 2; the game queues and takes records
(`0x004e8720`, `0x004e8810`), seeks, rewinds and flushes by signalling the
events, and `0x004e7a00` waits for the worker's acknowledgement. The event
and helper names (Recorder.h) follow the worker case each event selects.

Exact: 12 calibration cases (the constructor and destructors and every
method above). The two near misses moved in from their samples and sit in
the unit in retail order, tagged `//! nonmatching`: the worker thread,
first in the unit, and Tick. Their entries below give the scores, what
differs and the forms tried.

## Functions

### RecorderWorkerThread

`0x004e6f80`, an 11-way `WaitForMultipleObjects` switch over the VCR file.
Near miss: strict 2100 of 2148 bytes (code and its 11-entry jump table),
612 of 639 instructions aligned (re-measured 2026-12-07; the 639 read the
jump table as code). The strict census measures it R (`spill`): it has
retail's blocks, and with registers and frame offsets masked 4 of its 618
instructions differ, the two reloads and the `lea` below. `name` and
`headerSize` trade edi and their frame slots. Retail loads `name` into edi
for each Open (+0x195, +0x1ea), keeps it there for the strcpy at `opened`
and reloads headerSize for case 2's Seek (+0x21b). The candidate keeps
headerSize in edi from case 2's Read to its Seek (ours +0x1ff..+0x21d) and
reloads `name` at `opened` (ours +0x226). It also forms the strcpy's
destination (`lea edx, [esp + 0x74]`) before the `repne scasb` (ours
+0x22f), where retail forms it after `sub edi, ecx` (+0x235). Its
[functional build review](#functional-build-review-1)
records the full code/table extent, the nonexact code shape and finite native
boundary evidence.

Forms tried, from the notes of the aggregate sample the body moved in from
(the scores are aligned instructions or bytes of their time):

```text
0x004e6f80 (2148 bytes with its jump table, the worker thread): the stack
frame, the prologue, the eleven-way switch, every case body and the error
exits match. Retail case 1 ends in a `jmp` to case 2's strcpy(message,
name); `goto opened` there reproduces it (516 -> 652 of 2180; the real
extent is 2148 bytes, the rest is padding and the next function). With
its own copy of the tail VC6 hoists the first `lea edx, message` of the
strcpy above the header-write test (both successors start with it) and
merges the tail suffixes of cases 1 and 2 into case 4; a shared
`headerWriteError` label for cases 1 and 9 removes the hoist but not the
merge, and `strcpy; goto` (label after case 2's strcpy) keeps the hoist.
Left: case 2's "workerAcknowledged = 1; LeaveCriticalSection" suffix still
cross-jumps into case 4 (retail keeps it, after scheduling `push esi`
above the stores), and with one `name` use fewer `name` and `headerSize`
trade stack slots (0x08/0x10; declaration order does not move them).
break/continue mixes, braces, a comma store and store orders did not
change the case 2 merge.

Retail keeps `name` in edi from case 2's Open to the shared
strcpy and reloads headerSize into eax for the Seek; VC6 here gives edi
to headerSize and reloads `name` at the join. Unchanged (652): the
opened critical section as an inline helper, a lock pointer local, the
two stores as a comma or chained assignment, `register` on name, an
unsigned headerSize, name declared first or at its assignment.

With case 1 given its own copy of the tail (516), case 2 is
retail's instruction for instruction (name in edi from its Open to the
strcpy, headerSize reloaded for the Seek), so the goto is what costs case
2 its registers. Case 1's copy then starts its block with `lea edx,
message`, which VC6 hoists above the header-write `je` (retail's case 1
strcpy is scheduled like case 2's, `lea edx` after `sub edi, ecx`, and
cross-jumps into it at `or ecx, -1`). The success path inline before the
error path and a block-local copy of name give the same 516.

Lead: case 2's two stores written workerAcknowledged-first stop the
cross-jump into case 4 (VC6 then schedules `push esi` above them, as
retail does) and give 2096 strict, but the stores come out in that
order (retail: isStopped first) and case 1's Open/Write block moves
after case 2's; aligned 586 -> 590, 13 hunks either way, so not kept.
`continue` for case 2's or case 4's break changes nothing (652).
```

2026-12-20 (census 0.968, shift-normalised 0.970):
`tools/register_web.py --all-r` finds point swaps only (eax, ecx, edi and
edx at +0x195..+0x21d), the spill homes of case 2's cross-jump recorded
above. R confirmed.

### VCRInterface::Tick

`0x004e7d60`, slot 10, which KrustyVCR does not override; it sits between
`0x004e7a90` and `0x004e86d0` and hands records to the callback at
VCRInterface+0x80. Near miss: strict 276 of 2448 compiled bytes (retail's
extent is 2412), 710 of 808 instructions aligned (re-measured 2026-12-07).
Its control flow and callback switch order are reconstructed, but retail
keeps 0 and 1 in registers through the loops and assigns other stack slots.
Its [functional build review](#functional-build-review)
records the complete extent, native differential evidence and remaining
limits, and [RECORDER.md](#forms-tried) the forms
tried on 2026-11-29.

Forms tried in the same sample:

```text
0x004e7d60 (2412 bytes with its jump table, VCRInterface slot 10; KrustyVCR
shares it): control flow, call arguments and the callback switch order
(5, 3, 11, 12, 2, 1, 7) are reconstructed, but many blocks differ: retail
keeps the constant 0 in eax from the readingReverse test on (cmp ecx, eax;
push eax for the flag; recordPending = eax) and 1 in ebp in the loops, assigns
the stack slots value 0x18, queued 0x1c, size 0x20 and the readsReset
flag/loop count 0x24, keeps loop counts in ebp/edx, and cross-jumps fewer
`Rewind(); return 1;` exits.
Setting `queued = 1` before the AppendPosition call gives retail's store
among that call's argument pushes (63 -> 56 hunks). Assigning `record`
before the AppendPosition(recordPosition) call keeps the count in ebp as
retail does, but rotates the scratch registers of the switch cases
(aligned 706 -> 530). `int queued = 0`, `queued = 0` before the
readingReverse test and `while (1)` for the reverse loop do not give
retail's `xor eax, eax ; cmp ecx, eax` zero there.
```

2026-12-20 (census 0.857, shift-normalised 0.812): the loop-close scan finds
two `je`/`jmp` loop bottoms and 7 backward branches in both builds, so the
loop forms are retail's and PlaceNear's lever does not apply. Ours
cross-jumps into the later copy of the shared [esi + 0xd4] tail (+0x902;
retail +0x8d9). The [branch-target row](compiler/CROSS_JUMP.md#the-rule) has
VC6 keep the copy written last. Retail keeping the earlier one points at
another arm order, but that order was not found on this date. The zero and
one registers stay as recorded.

## Replay playback tick

The complete `VCRInterface::Tick(float)` candidate sits in
`src/krusty2/recorder.cpp` (retail `recorder.cpp`) between `0x004e7a90`
and `0x004e86d0`; it moved in unchanged from its sample. The class identity
comes from RTTI; the replay field and helper names remain provisional.
`tests/test_recorder_tick_behavior.py` compiles a validation unit holding only
its definition (`tools/unit_source.py`).

### Retail extent and source preservation

VCRInterface's primary table at `0x0055778c`, object offset zero, has slot 10
at `0x004e7d60`. The complete body has **2,364 code bytes**, ending with
`ret 4` at `0x004e8699`, followed by a **48-byte table of 12 destinations**.
Every table entry and direct branch targets a decoded instruction within the
body. The complete **2,412-byte** extent ends at `0x004e86cc`; four NOPs
precede the next function at `0x004e86d0`.

The persistent test checks all direct calls and all 28 indirect call sites.
Indirect calls use Enter/LeaveCriticalSection at IAT addresses `0x0055025c`
and `0x00550284`, either directly or through registers with verified loads,
and the cdecl record callback at receiver offset `0x80`. The body has no
local EH registration or cleanup funclet. Its seven game helper dependencies
already have canonical definitions in `recorder.cpp` and `VCR.cpp`.

Authentic VC6 SP3 `/O2` emits **2,448 bytes**, with **276 matching positions**
against the full retail extent. This is explicitly nonexact. The validation unit
and the unit have identical complete function bytes and
relocations, with generated labels resolved to their actual local offsets.
The standalone defines only Tick, has no CRT initializer, and introduces no
new missing dependency. Its sole floating constant, 1000, is checked against
the retail readonly value at `0x00550f44`.

Before the move, a private extraction check against `8d7abb93` preserved all **13 emitted
aggregate functions** and all **45 nondebug sections**, including EH, CRT,
constants, jump tables and storage. Generated labels are compared by their
section/offset destinations; no filename storage needed normalization in
this aggregate. The ignored reproduction script and report are
`work/game-build/check_recorder_tick_extraction.py` and
`work/game-build/recorder-tick-extraction-proof.json`.

### Functional build review

Tick waits for the ready flag under the recorder lock and operates only in
playback mode. It handles forward records, pending records deferred by the
callback, reverse restart and reverse traversal. Callback answers select
continued playback, deferral, rewinding, reverse reading or seeking. Frame
records supply seconds and a record count; the body converts seconds to
milliseconds through the VC6 CRT floating-to-integer helper. It appends
retained record positions and end markers in the observed order. The supplied
frame-time argument is unused; all normal exits return one.

`tests/test_recorder_tick_behavior.py` runs **147,749 native scenarios**
against the hash-pinned complete retail body. The validation unit and the unit compile with `/O2`; the independent fixture uses `/Od`.
Only external dependency calls and import operands are redirected in the
private executable. The candidate object is not rewritten. The actual linked
VC6 CRT `__ftol` runs for both paths; its arithmetic is not modeled by a test
substitute. No retail execution or fallback enters the production build.

The fixture compares all 0xd8 recorder bytes, two distinct 0x400-byte record
buffers and two distinct 0x101c-byte ring views at each dependency boundary
and after execution. It also compares callback arguments, buffer/ring
identity, record-request flags and output-pointer roles, ordered operations,
held-lock state, return values, exception/fault details and x87 status.
Coverage includes:

- Forward, deferred and reverse states, ready/mode gates, record statuses
  zero through four, callback answers -1 through 12, and negative, zero and
  positive record counts.
- Exceptions at every observed boundary in representative complete traces,
  and mutations to replay state, the active buffer/ring, frame data and the
  callback pointer. Null callback and buffer cases compare actual faults.
- Signed zero, subnormal and normal values, conversion thresholds, very large
  finite values, all four x87 rounding modes and 8,192 deterministic varied
  cases. Floating conversion results and status are compared bit for bit.
- Independent expected outcomes for not-ready playback, reverse restart,
  callback deferral and rewind, and a successful two-record frame. The last
  case requires three record takes, three callbacks and four position writes,
  including the final -1 marker and the expected 1234-millisecond value.

Normal returns must leave no held lock. Exceptions preserve the lock count
observed at the throwing boundary; the body does not invent cleanup. Invalid
buffer/callback faults occur outside the lock. Record scripts supply at most
five successful takes and then report status four, so malformed negative
counts still terminate. These are finite dependency contracts, not a proof
for arbitrary callback programs.

This evidence supports **reviewed-nonexact** admission. Lock APIs and the seven
game helpers are scripted, even though their canonical providers exist. The
test therefore does not exercise actual thread scheduling, worker events,
ring allocation, replay-file I/O, or end-to-end recording/playback. NaN
payload behavior is not established. The [worker operation](#functional-build-review-1) has separate
finite behavioral evidence; integrated worker/playback operation and other
link gaps remain unverified.

Before the game linked, the isolated real build `build-jfyngil3` compiled
**205/205 translation units**. Compared with `build-pclfp8jr`, unresolved names
decreased from **484 to 483**: only `VCRInterface::Tick(float)` disappeared,
with no new missing names. This does not establish startup or live replay
playback.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_recorder_tick_behavior.py -v
```

### Forms tried

2026-11-29 (276/2448 strict, 710/808 aligned): the blocks, calls, branch
order and jump table match retail; the differences are register and slot
assignment. Retail keeps the record count in ebp (its home shares the
reverse block's `flag` slot), `queued` always in its frame slot, and a 0
in eax from the `readingReverse` test (`xor eax, eax ; cmp ecx, eax`) that
it reuses for the `queued = 0` and `recordPending = 0` stores. VC6 here
spills the count to its own slot, keeps `queued` in ebp in the first
case 2 record loop and tests with `test eax, eax`. Unchanged (276): `count` declared
first, before `queued = 0`, or in a block around the forward code (to share
the `flag` slot), `queued`/`count` declared at first use, `result` declared
first. `queued = 0` before the `readingReverse` test gives 280 but
stores it on the reverse path too; not kept.

## Replay recorder worker

The complete readable worker is the first function of
`src/krusty2/recorder.cpp` (retail `recorder.cpp`, which starts at
`0x004e6f80`); it moved in unchanged from its sample. Its semantic name
remains provisional. `tests/test_recorder_worker_behavior.py` compiles a
validation unit holding only its definition (`tools/unit_source.py`).

### Entry, extent and dependency evidence

The canonical `VCRInterface::Start` at `0x004e7a90` passes `0x004e6f80`
directly to `_beginthreadex`: the pointer push is at `0x004e7c55`, followed
by the CRT call at `0x004e7c5e`. The function receives the recorder's
parameter block at offset `0x90`. Start selects the create, reopen or
playback event after starting the worker.

The complete retail extent is **2,148 bytes**: **2,101 code bytes** through
`ret 4` at `0x004e77b2`, three alignment bytes, and an **11-entry, 44-byte
jump table** at `0x004e77b8`. Twelve NOP bytes separate its end at
`0x004e77e4` from the next function. The test decodes from the true entry,
checks every direct branch and table destination, and checks all **48 direct
calls** and **57 indirect calls**. The indirect calls use only the five
synchronization imports; six ResetEvent calls use EDI after checked loads
from its IAT slot. There is no local EH registration or cleanup funclet.

All **20 game helper dependencies** already have canonical definitions in
`VCR.cpp` and `VCRfile.cpp`. The focused test compiles those providers and
checks their complete strict bytes, plus the complete 716-byte Start caller.
This proves provider closure separately from the scripted behavioral tests.

VC6 SP3 `/O2` emits **2,148 bytes**, with **2,100 matching positions** after
resolving every relocation. It remains nonexact. The unit and the validation unit emit identical bytes and relocations. The
former aggregate sample, which included `recorder.cpp` before the worker, gave
**2,124 bytes / 652 matching positions**: the declaration context changes
register/stack allocation and shared-tail scheduling. The body is not trimmed.
The validation object defines only the worker, has no CRT
initializer, and imports only the twenty existing helpers, five Win32 APIs
and `_endthreadex`. Its thirteen string literals retain their complete
retail bytes including terminators, and writable data storage in both COFF
and PE; no readonly-storage claim is made for these VC6 literals.

Before the move, an independent extraction check against `67edacf0` preserved all **13 emitted
aggregate functions** and all **45 nondebug sections**, including bytes,
relocation types/destinations/addends, jump tables, EH data and storage.
Only compiler-generated local symbol names are represented by their actual
section/offset destinations; no filename bytes required normalization.
The ignored reproduction script/report are
`work/game-build/check_recorder_worker_extraction.py` and
`work/game-build/recorder-worker-extraction-proof.json`. The persistent test
now requires the unit's worker to equal the validation unit's.

### Functional build review

The worker waits on eleven events to record buffered data, create/reopen a
file, read forward or backward, seek, rewind, stop reading, close the file,
or terminate. It caches the file receiver, header pointer/size, filename and
eleven wait handles at entry, while reloading the recorder's ring pointer
and event fields where the instructions do. It transfers record payloads,
records positions and end markers, and updates acknowledgement/state flags
in the observed lock order. Failed waits and fatal file operations take the
same shutdown path. Shutdown clears `isStopped`, closes only a nonnegative
handle, and calls `_endthreadex(0)`; no invented unwind cleanup is added.

`tests/test_recorder_worker_behavior.py` runs **24,595 native scenarios**
against the hash-pinned complete retail body and the actual separately
compiled `/O2` candidate. The independent fixture is compiled `/Od`.
The test executable redirects only audited external call/import operands;
the compiled candidate object is not rewritten. No reference execution,
retail dispatch or test fixture enters the production build.

The fixture compares every byte of the 0xd8 recorder, two distinct
0x101c-byte ring views, two 0x248-byte file views, four 0x400-byte buffers,
two 128-byte headers and two 512-byte filename stores. It snapshots that
storage at every dependency boundary and after execution, along with
ordered calls, receiver and pointer roles, actual written payload bytes,
wait handles/results, counts/positions, lock ownership, return values and
exception/access-violation details.

Coverage includes:

- Every event, repeated open/create events, WAIT_FAILED, abandoned and
  unexpected wait results; recording, forward/reverse reads, seek/rewind,
  stop-reading, close and normal kill sequences.
- All combinations of open, write, size-read, data-read, header-read and
  read-slot failure bits, EOF/busy gates and available/full ring responses.
  Record sizes include 0, 1, 1023, 1024, 1025 and UINT_MAX. Handles include
  signed extremes, -2, -1, zero and positive values.
- Exceptions at every boundary in representative complete traces and four
  mutation families changing state flags, ring/file receivers, thread
  parameters and event fields. Cached and reloaded values are distinguished.
- Null parameter, owner, filename and ring faults, plus null-buffer faults
  after scripted slot failure. Ordinary exception/fault paths preserve held
  locks rather than inventing cleanup. Thread termination is observed both
  through a private nonreturning control exception and through its otherwise
  unreachable return tail.
- Independent expected outcomes for successful recording/playback, create
  and header-write failures, forward EOF, reverse sentinel insertion,
  WAIT_FAILED and normal kill. These assertions check concrete writes,
  markers, close counts, acknowledgements, payload and termination state.

These are finite, scripted dependency contracts. File reads of zero bytes
return zero, consistent with the canonical file helper; tests do not grant
a failed slot claim an initialized output index. Payloads fit the provided
storage, filenames are at most 511 bytes, and the event script eventually
signals termination. Twenty ring/file methods, five synchronization APIs
and thread exit are scripted. The evidence does **not** exercise real
thread scheduling, event signalling, disk I/O, ring allocation or complete
record/playback integration. Test exceptions do not claim a faithful CRT
thread teardown. These limits remain separate from the strict provider
proofs and from functional source-build admission.

The reviewed candidate was first admitted as **reviewed-nonexact** in
`config/game_build.json`. Before the game linked, the isolated real build
`build-pl4kpvmo` compiled **209/209 translation units**. Relative to
`build-l99te5t5`, unresolved names decreased **462 to 461**: only
`RecorderWorkerThread` disappeared and no new missing name appeared. This does
not establish startup, live menus, racing or integrated replay behavior.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_recorder_worker_behavior.py -v
```
