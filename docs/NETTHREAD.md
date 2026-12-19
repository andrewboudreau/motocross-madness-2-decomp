# NetThread.cpp

`src/krusty2/NetThread.h` / `NetThread.cpp`. Evidence: the
`__FILE__` literal for NetThread.cpp at `0x0056ec6c`. Its xrefs fall in
`0x004af6a0`, `0x004af8e0` and `0x004afa90`, and the unwind funclets
`0x0054c626`/`0x0054c63d` belong to `0x004afa90`. The file statics
`0x006886d0..0x006886e4` are used only inside this range (tier 2), and the
buffer size `0x006886dc` only by ReceiveMessages. Every function name is
provisional (tier 3); the calling conventions and argument order are decoded
from retail's call sites.

Extent: `0x004af680..0x004aff73`. The dialog procs `0x004af470` and
`0x004af590` call FindControl and are left to NetProcs.cpp. `0x004aff80`
starts NormalDistribution.cpp, which is already matched in
`src/krusty2/NormalDistribution.cpp`. `0x004af680` is placed here
by adjacency only: its sole caller is `0x004af6a0`.

The receive thread `0x004af6a0` is the `_beginthreadex` target in Net.cpp
`0x004ab6b0`. It runs the receive loop `0x004af8e0` and the message
dispatcher `0x004afa90`, and it drops duplicate messages through
`0x004afa40`. The duplicate filter's switch `0x006886e4` is never written, so
the filter never drops a message (the `retail-quirk` tag on the global).

Exact: 5 calibration cases (`0x004af680`, `0x004af6a0`, `0x004af8e0`,
`0x004afa40`, `0x004afa90`). The `//!` tags in NetThread.cpp point at the
entries under [Functions](#functions).

The keep-alive pass calls `NetworkInterface::ResendPending(float elapsed)`
directly. `0x004af6a0` pushes a float (`fstp [esp]` at `0x004af806`), and
Game::Tick pushes its clamped frame time (the dword it stores to
Game+0x2f0) to `NetworkInterface::Update` `0x004acde0`, which hands it on
through DispatchMessages to ResendPending, so the chain Update,
DispatchMessages, ResendPending, FlushHeldMessages, NetFile::Update and
NetPendingList::ResendExpired takes `float elapsed` (none of them computes
with it). The load of the argument into ebp before ResendPending's loop is
VC6's register for the uninitialised `lostPlayer`, not an `int` copy: with
`int lostPlayer;` the float body is still 73/73. An extra float overload
beside the int one (an earlier attempt) swapped `availPhys + availPageFile`
in TrackGame slot 1 (`0x00520ab0`); retyping in place adds no declaration
and keeps it 584/584.

## Functions

### ReceiveThreadProc

In `0x004af6a0` the second 0.001 factor must be written `/ 1000.0f`. VC6
then multiplies by the reciprocal, which is retail's separate constant at
`0x005507d4`. The loop compares WaitForMultipleObjects' result with
`WAIT_OBJECT_0` + 0, 1 and 2 (the receive, keep-alive and quit events). The
unit's DirectPlay names (`DPERR_*`, `DPRECEIVE_ALL`) come from
`src/sdk/SdkCompat.h`.

### ReceiveMessages

The receive loop `0x004af8e0` (338 bytes) is exact in the shape of the
DirectX SDK DirectPlay samples' `ReceiveMessages` (Duel, DPChat; recalled
from memory, not checked against a listing): an inner do/while retries
`Receive` while the result is `DPERR_BUFFERTOOSMALL`, a failed allocation
sets `DPERR_OUTOFMEMORY` (0x8007000e), and an outer do/while runs while the
result succeeds. VC6 threads the constant results through the two loop tests,
which gives retail's single buffer load at the loop head and its jumps
(docs/EVIDENCE.md#published-sources). Retail differs from the sample in keeping the
buffer and its size in file statics, in its NULL checks and in handing every
message of 4 or more bytes to one dispatcher.

Forms tried. The earlier `for (;;)` form with a buffer local the
reallocation assigned reached 274 of 339 bytes. VC6 kept one buffer load
before the loop and one after the dispatch where retail has one at the loop
head. About 1800 renderings of single-loop, goto and label-only forms stayed
at or below 274. The sample's nested do/while reaches 338/338. So do two
equivalent variants: a buffer local reloaded at the top of the outer loop,
and a `goto` out of both loops on a failed allocation with
`if (hr < 0) break;` in a `while (1)`.

### HandleReceivedMessage

The dispatcher `0x004afa90` is exact with these shapes: `to = target`
written in both arms of the guaranteed test, the if/else that sets
`deliver`, the `routed` copy of data after StripMessageTrailer `0x004abd40`,
and typed locals for the 0xcd and 0xcf payloads. Two locals set VC6's
eax/ecx/edx rotation of expression temporaries. The acknowledgement reads
the local player into `sender` before the SendRaw call: written in the
argument list it takes a turn, and data lands in eax with the sequence in
dx/ax instead of edx and ax/dx. The keep-alive holds data in `message`
across EnterCriticalSection (esi). With only the second, every later block
was one register off.

Forms tried first: a data-pointer or short-pointer local in the
acknowledgement (no change), inline acknowledgement helpers taking data, the
interface or the sequence (668 to 697), a sequence local (767) and an
interface local (no change).
