# File stream helpers

Source: `src/krusty2/FileStream.cpp` (every method, in retail order; the
three near misses are tagged `//! nonmatching`) and its bindings. The
class is `FileStream`, declared in `src/krusty2/FileStream.h`
and included by `TextureMap.h`.

## Evidence

- The code runs from `0x00460d10` to `0x00461d57`.
  - Before it: the FastMath helpers.
  - After it: the shadow fill, `src/krusty2/FillTriangle.cpp`. The edge
    constructor `0x00461d60` (to `0x00461e58`, `ret 0xc`) has an ebp frame
    and two inline-asm floor-division blocks (`FloorDivMod`, see
    [INLINE_ASM.md](compiler/INLINE_ASM.md)); it is strict exact. The rasteriser
    `0x00461e60` is compiled C (esp frame, `test` zero checks, switch jump
    tables) and a near miss.
- There is no `__FILE__` literal and no RTTI. The file name and every
  member name are ours (tier 3).
- Callers include Track, SceneManager, Motnctrl, CarProcedural,
  ResourceManager and TGAFile.
- A stream reads either:
  - a file directly, or
  - a slice of an inner stream at `+0x1c`. The slice starts at `+0x130` and
    its length is at `+0x04`.
- Every method first follows `+0x1c` to the innermost stream. Retail's walks
  are what VC6 makes of tail recursion: GetFileTimes is written recursively
  and compiles to the loop, while a tail-recursive Seek is not turned into one
  (see [Seek](#seek)).
- Encoded files start with "FAOE". Their bytes go through a running key at
  `+0x01`, seeded from the file name.

## Exact (15), `src/krusty2/FileStream.cpp`

| VA | Size (bytes) |
|---|---|
| `0x00460d10` | 77 |
| `0x00460d60` | 15 |
| `0x00460d70` | 57 |
| `0x00460db0` | 186 |
| `0x00460e70` | 209 |
| `0x00460f50` | 957 |
| `0x00461310` | 39 |
| `0x00461600` | 63 |
| `0x004618e0` | 152 |
| `0x00461980` | 224 |
| `0x00461a60` | 56 |
| `0x00461aa0` | 229 |
| `0x00461cb0` | 107 |
| `0x00461d20` | 30 |
| `0x00461d40` | 24 |

The source forms that mattered are under [Functions](#functions).

## Near misses (3), `src/krusty2/FileStream.cpp`

Status, score and forms tried are under each function in
[Functions](#functions).

| VA | Retail bytes | Candidate bytes | Masked match | Function |
|---|---|---|---|---|
| `0x00461340` | 702 | 702 | strict 644 | seek |
| `0x00461640` | 663 | 663 | strict 545 | read |
| `0x00461b90` | 282 | 282 | strict 255 | write the header |

Seek and Read read the file handle through an inline accessor (`FileOf`,
provisional) at the decoded reads of Seek and the four `fread` calls of Read:
that gave Seek retail's frame and callee-saved registers but for `origin` and
`offset` swapped, and Read retail's instructions with one cross-jump the
other way round.

Each miss comes down to one of:
- register assignment,
- instruction scheduling (the 0xfa seed store and the name pointer in
  `0x00461b90`), or
- block layout: which copy of a shared block a jump enters (Seek's
  failed-read `return -1`), or which way VC6 cross-jumps two identical
  tails (Read's decoded reads).

The control flow of each one is reconstructed. None is a strict byte match.
Candidate extents above are measured from authentic VC6 SP3 COFF metadata with
`vc6_o2_mt`. They are in the unit in retail order, tagged `//! nonmatching`;
the scores are in this table and the function entries, re-measured on
2026-12-07.

## Functions

### Constructor

`0x00460d10`, exact. The constructor names the buffer pointer
(`char* buffer = readBuffer;`) after the header bytes and before the argument
store; only then does VC6 load the argument at entry (edx) and keep the buffer
address in ecx for both pointer stores, as retail does. FileStream.cpp tags it
`//! codegen`.

### CheckHeader

`0x00460db0`, exact. Both `fseek` calls take the handle from a `FILE*` local,
as [Write](#write) does: a named local takes no turn in VC6's eax/ecx/edx
rotation of expression temporaries. The first `fclose` argument then lands in
eax and the second in edx, so VC6 cannot merge the two failure blocks: the
first stays inline with only its call cross-jumped, and the success path
becomes a jump target where `fileEncoded = 0` is stored as an immediate. With
the member passed straight to `fseek` both blocks used one register and merged
(27/186).

The header test is the inline `HeaderMatches`: written as an inline helper,
the failure path of its four tests falls through, as in retail. FileStream.cpp
tags both `//! codegen`.

### IsValidFile

`0x00460e70`, exact. The NULL test guards the rest, so its message is emitted
last. FileStream.cpp tags it `//! codegen`. Its messages, like Open's, go to a
local buffer.

### Open

`0x00460f50`, exact. The error messages are formatted into a local buffer
that nothing shows, and `_splitpath` reuses the read branch's buffer for the
name; FileStream.cpp tags it `//! retail-quirk`. Three source forms mattered:

- Each branch (read, write) declares its own message buffer. With one buffer
  for the function, VC6 cross-jumps the write branch's header-failure block
  and the two "filename is NULL!" blocks into their read-branch twins; retail
  keeps them apart.
- The key loop reads the byte into a `char` first (`char ch = *cursor++;`), as
  [WriteHeader](#writeheader) does.
- Retail never stores `access[0]`, which strncpy overwrites: only bytes 1..7
  of the access string are cleared (`memset(access + 1, 0, sizeof(access) - 1)`).

### FileOf

The file handle through an inline accessor; the name is ours, and retail has
no out-of-line copy. Its result is a named value, so it takes no turn in VC6's
eax/ecx/edx rotation of expression temporaries and can reuse the stream's own
register when the stream is dead after it (`mov ebx, [ebx + 0x14]` in
[Read](#read)). Seek reads the handle through it at its three decoded reads
and Read at its four `fread` calls. FileStream.cpp tags it `//! codegen`.

### Seek

`0x00461340`, near miss: 644 of 702 bytes strict, 702 compiled (re-measured
2026-12-07). FileStream.cpp tags it `//! nonmatching`. Left: `origin` and
`offset` are in each other's registers (ebx/ebp), and the scratch registers of
the fseek, fclose and decoded-read arguments are rotated. One jump also
enters the other copy of a block: the loop's failed-read test (`je` at
+0x21f) jumps to the `return -1` epilogue at +0x1a4 in ours and to its
identical copy at +0x244 in retail.

What the current form keeps:

- The plain branch's key reset tests only `fileEncoded`, as retail does. That
  branch is the else of `fileEncoded && flag`, so the dropped `&& !flag` was
  always true there (342 of 702, 699 bytes with it; 343, 695 bytes without).
  The head matches through the SEEK_CUR test.
- ResetTextMode is an in-class inline (FileStream.h), so calling it on the
  stream itself gives retail's one inlined level and the out-of-line
  `0x00461d20` call; the old RestartKey helper, which called it on the inner
  stream, inlined a second level (730 bytes, 132).
- The SEEK_END tail written `if (feof(..)) return 0; return 1;` (also as
  if/else-if/else) gives retail's `not al; movsx eax, al; and 0x10; shr 4`;
  `!feof`, `feof == 0`, `?:`, `!= _IOEOF`, char casts of the flag or of feof,
  and a `flags` local do not.
- The three decoded reads take the handle through [FileOf](#fileof) (343 ->
  644 of 702, 702 bytes): the fseek result then lives in edi and the position
  in the register `offset` had, with `offset` reloaded from its home, as in
  retail. A FILE* local at the two skip reads does the same (638); either skip
  read without it falls back to 341/332.
- The 0x418-byte buffer reproduces retail's 0x41c-byte frame; `result = 0`
  inside the loop reproduces retail's store (the source was likely tail
  recursion). Reading the decoded position (`keyStartOffset`) inside the
  condition, with SEEK_CUR and a position not below `offset` sharing one
  clear, gives retail's single load and its SEEK_CUR branch threaded into the
  clear (705 -> 702 bytes, 41 -> 32 hunks).

Forms tried:

- With FileOf: FileOf at any subset of the two fseek, two fclose, ferror and
  feof calls stays at 644 or drops to 342; a FILE* local or a `start` local at
  either fseek drops to 313-332; the declaration order of
  stream/buffer/result, `offset -= position`, the tail/blocks order,
  `while (blocks--)` and counted loops, a function-scope position, swapped
  `==` operands, `!origin` and a for-loop chain walk keep the swap (638 on the
  local form) or are worse; a key accessor alone is 343.
- Before the accessor, retail gave the fseek result edi and the position ebx
  (offset reloaded from its home), VC6 the reverse. The declaration order of
  stream/buffer/result, `if ((result = fseek(..)) != 0)`, `offset -= position`
  or `position = offset - position` for the skip, a function-scope position, a
  tail-recursive Seek (not turned into a loop: 732 bytes), the split
  `return 1` tests and four other position forms did not move it; nor did
  those skip forms or two position forms (an if/else and a `position = 0`
  default) once the redundant test was gone.
- Before the inline ResetTextMode (300 of 652 masked; same 702 bytes): the
  inner loop matched, but retail keeps the next pointer and the zero in other
  registers and swaps the origin/offset registers (ebp/ebx), so most
  instructions differed by register. Retail puts the position in ebx, which
  held `offset`, and reloads `offset`; VC6 used edi. The nested-if form (286),
  the ternary (201), an if/else on the position, a `decoded` local (194), a
  `next` pointer for the chain walk (194), if/else-if origin checks (196 to
  208) and a goto past the decoded read (206) are worse.
- 2026-12-19, the misdirected `je`: the skip and SEEK_END blocks written as
  `if (origin != SEEK_SET && origin != SEEK_CUR) { if (origin == SEEK_END)
  {...} } else {...}` keep retail's tests and layout, and the loop's failed
  read then jumps into the tail read's `return -1` copy (+0x244), as in
  retail: 645 of 702 strict, shape reg-only (69 instructions differ, all
  by register). So in retail's IL the SEEK_END block likely came before the
  skip block. Not taken: the negated form reads worse, and the origin and
  offset registers (ebx/ebp) stay swapped from +0x54 on; a 150-variant
  mutation search over it (every kind) moves nothing.
- 2026-12-19, by the cross-jump rule
  ([compiler/CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule)): a loop
  exit joins the identical return block written last, so retail's jump to
  the skip block's own `return -1` suggests that its source had the
  SEEK_END block first (inferred). `if (origin != SEEK_SET && origin !=
  SEEK_CUR) { if (origin == SEEK_END) {...} } else {...}` gives retail's
  jump target and keeps the layout (645 of 702). It is recorded and not
  applied, because the swap remains and the form is harder to read than
  the current one. With SEEK_END first as an else-if the layout changes
  (207 of 700). A switch with SEEK_END first gives 315 of 706. A switch
  with the skip cases first fails to compile without braces around the
  case (C2360) and was not measured.

2026-12-20: `tools/shift_score.py` gives 0.728 against the census 0.771
(22 of 37 jumps on retail's targets), so no code shift hides a gain. The
2026-12-19 cross-jump form above already gives retail's jump target; what
is left is the origin/offset ebx/ebp swap. Backward branches, 5 in retail
and 6 in ours: the loops close alike (+0x49, +0x198, +0x222); the extra one
is that failed-read `je` (+0x21f) back to the earlier `return -1` copy,
the diagnosed cross-jump, not a loop form. No new form; stays.

### Read

`0x00461640`, near miss: 545 of 663 bytes strict, 663 compiled (re-measured
2026-12-07); every instruction is retail's, but the decoded-read cross-jump
runs the other way. FileStream.cpp tags it `//! nonmatching`.

The four fread calls take the handle through [FileOf](#fileof), which gives
retail's eax/ebx for it (edx before, 467) and keeps the two
`(done + read) / size` failure returns apart; the two decoded reads read the
member. Both decoded reads are `if (!...) return count - 1; return count;`, so
VC6 cross-jumps them as retail does, but here the buffered read jumps forward
into the empty-buffer one and retail's empty-buffer read jumps back. Its two
buffer decodes go through the inline `DecodeBytes`, which spells the decode
as [ReadByte](#readbyte) does (tagged `//! codegen`).

Forms tried:

- All 36 pairs of six spellings of the two returns (if/return either way
  round, `?:` either way round, if/else, an `ok` local), an inline
  encoded-read helper, a key accessor, an `items` local, the encoded read
  sharing the final `return count`, an if/else of the two arms and the
  empty-buffer arm first in the source do not turn the jump round; FileOf at
  either decoded read stops the merge. All 127 subsets of FileOf over the
  seven handle reads were compiled.
- Before FileOf: a separate `out` pointer for the advanced buffer (202 when
  `buffer` itself is advanced) gives retail's ecx copy homed in the dead
  `buffer` slot. The empty-buffer encoded read then returned a `?:` (389 as
  `if (!...) return count - 1; return count;`): the buffered encoded read
  kept its own `return count` after its failure return, like retail, instead
  of jumping to the later one. Left then: retail loads the file pointer
  (`+0x14`) into eax or ebx where VC6 used edx, cross-jumps the empty-buffer
  encoded call into the buffered one (VC6 kept both ReadXorDecoded calls) and
  keeps the two `(done + read) / size` failure returns apart (VC6 merged them;
  unsigned `read`, `(read + done)`, `done += read` first and a `goto failed`
  for the block loop did not change that). A key pointer local (24) and
  `left` computed before the encoded test (372) are worse.
- 2026-12-19, by the cross-jump rule
  ([compiler/CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule)): VC6 keeps
  the copy of the two identical decoded-read return blocks that is
  written last, and retail keeps the buffered one, which comes first.
  Three forms were measured. The buffered block with its plain read first
  and the decoded read last gives 520. The empty-buffer decoded read
  written as `if (Read...) return count; return count - 1;` gives 395, 673
  bytes compiled. The buffered decoded and plain reads as an if/else
  around one `return count` gives 545 (VC6 still keeps the later copy).
  The empty-buffer branch before the buffered one changes the layout (50
  of 678).

2026-12-20: shift-normalised 0.947 against the census 0.931, every jump
(24 of 24) on retail's target: the gap is the one decoded-read tail that
survives. By CROSS_JUMP.md's branch-target row VC6 keeps the copy written
last; retail keeps the first, and the three arrangements measured on
2026-12-19 cover the orders that keep the code readable. Stays.

### Write

`0x004618e0`, exact. The file handle goes through a `FILE*` local for
`ftell`, `fseek` and `fwrite` (`file = stream->fileHandle;` before each), not
for `fclose` or the encoded write. VC6 hands expression temporaries eax, ecx
and edx in turn, in source order; a value read into a named local takes no
turn. With the member written straight into those calls every later scratch
register was one step off retail's (the fclose argument in edx for eax, and so
on to the end; 136/152). FileStream.cpp tags it `//! codegen`.

### ReadByte

`0x00461980`, exact. The decode reads the byte into a `char` temporary and
the key straight from the field: `c = *p; decoded = key ^ c; key += c;
*p = decoded;`. That is the one spelling under which VC6 loads the key first
and copies it, as retail does; naming the key in a temporary makes it copy the
byte instead. `#pragma inline_depth(0)` keeps the `AtEnd` call (`0x00430ff0`)
out of line, as retail has it. FileStream.cpp tags it `//! codegen`.

### ReadLine

`0x00461aa0`, exact. Two forms mattered:

- `#pragma inline_depth(0)` keeps the end-of-stream test `AtEnd`
  (`0x00430ff0`) out of line, as in [ReadByte](#readbyte).
- `count < size - 1` replaces a decremented size.

FileStream.cpp tags it `//! codegen`.

### WriteHeader

`0x00461b90`, near miss: 255 of 282 bytes strict, 282 compiled (re-measured
2026-12-07); one instruction is out of place. Retail stores the 0xfa seed
inside the inlined strcat, between `mov ecx,ebp` and `and ecx,3`, where VC6
stores it before the loop. FileStream.cpp tags it `//! nonmatching`.

The four header bytes go through the inline `PutHeader`: written as an inline
helper, its failure path falls through, as in retail (tagged `//! codegen`).
The loop body matches with the name byte in a temporary. Seeding the key
after `p = name` sets up the name pointer right after strlen as retail does
(seeding before strlen hoists the pointer into the strlen).

Forms tried:

- Seeding before strcat or before _splitpath moves the store to the start of
  the strcat or ahead of the call; `name[i]`, a count-down loop and `length`
  in the for-init are no closer.
- The seed between strcat and strlen lands before the strlen's `repne scasb`
  (257, two instructions out of place); before strcat it lands before the
  strcat's first scan (248).
- Also no closer (60 forms): `p` declared before strcat or taken from
  strcat's result, `strlen(strcat(..))`, `strcpy(name + strlen(name), ..)`,
  comma forms joining the seed and the strcat, a `char* key` local, the loop
  indexed, with `p++` in the for-increment, as `while` or `do/while`, the xor
  reading `*p++` directly, and an inline SeedKey(stream, name) helper with the
  seed in three positions (with or without the strcat or the nameKey store
  inside it). A scan over 0..63 leading typedefs is flat at 255.
- Also no closer: the seed through a `char key` local (257), the length taken
  in the for-init or as the loop bound `i < (int)strlen(name)` (257, 217), an
  unsigned length and counter (208), and loops counting the length down (257).
- 2026-11-28: the seed before `p`/strlen gives 257 strict but a worse
  structure (pdiff 4); after strlen 255 (pdiff 3); `-6` or `250` literals
  255; declaring `p` first or appending through `p` 225-230. Also 255:
  `textMode += (textMode + 3) ^ c` and an uncast `0xfa`. Worse: the seed just
  before the strcat (248), and the `headerSize` store (201) or the
  `fileEncoded`/`headerSize` pair (192) moved after the seed.

2026-12-20 (R): `tools/register_web.py` finds every register on its own
partner (102 of 103 aligned), and the shift-normalised score is 0.986:
the two differing instructions are one block's order. Confirmed; nothing
new to try.

### GetFileTimes

`0x00461cb0`, exact. It returns `_fstat`'s result, not void; `FileStream.h`
and `SceneManager.bindings.json` use the `int` signature. Writing the `_fstat`
call inline keeps the recursion a call; through the inline `FileTimes` VC6
turns it into the loop retail has. FileStream.cpp tags `FileTimes`
`//! codegen`.

## Header

### The inline accessors

`FileStream.h` defines five recursive accessors in the class. Retail inlines
their outer steps at the call sites and has an out-of-line copy of each:

| Accessor | Out-of-line copy | Where it sits |
|---|---|---|
| ResetTextMode | `0x00461d20` | among FileStream.cpp's code |
| GetTextMode | `0x0043e9e0` | in cubedraw.cpp's range, not claimed as its code ([CUBE.md](CUBE.md)) |
| SetTextMode | `0x0043e9b0` | in cubedraw.cpp's range, not claimed as its code ([CUBE.md](CUBE.md)) |
| IsEncoded | `0x004e9960` | right after ResourceManager.cpp's code |
| AtEnd | `0x00430ff0` | after CarProcedural.cpp's code ([CARPROCEDURAL.md](CARPROCEDURAL.md)) |

ResetTextMode is the one that is a shape (tagged `//! codegen`): as an
in-class inline, Seek's call on the stream itself gives retail's one inlined
level and the call to the copy (see [Seek](#seek)), and SelectSection
inlines its outer steps and emits the 30-byte copy in Parameterblocks.cpp
([Constructor connection](#constructor-connection)).

## Functional build review

The source build compiles the three nonexact methods (Seek, Read and the
header write) with the exact ones in `src/krusty2/FileStream.cpp`; the review
covered `CheckHeader` and `Write` as well. `Read` and `Seek` are used throughout texture,
scene, terrain and audio loading, and `Open` needs the header checks and
writes. The review does not establish a successful game startup.

Review compared the complete decoded retail extents with the source, including
branch predicates, signed arithmetic, field widths, dependency calls, return
values and buffer/key mutations:

| Method | Confirmed behavior retained |
| --- | --- |
| `CheckHeader` | Seek to zero, disable decoding while checking signed header bytes in FAOE order, restore the encoded flag on mismatch/success, and close/null the file on either seek failure. |
| `Seek` | Follow archive links while combining the reset flag with each slice offset; honor the same-position fast path; reject nonzero END and negative CUR requests when decoding; restart or preserve the running key and decode forward in 1024-byte blocks; preserve early-return buffer state and file-close behavior. |
| `Read` | Follow the inner stream; consume and decode its buffer in place; preserve the unsigned remainder/division in the partial-buffer path; use 1024-byte plain reads; retain the retail short-read return values, including `count - read` and `count - 1` on their respective branches. |
| `Write` | Follow the inner stream; resynchronize encoded output through `ftell`/`fseek`; close/null on seek failure and still pass that resulting file pointer to the encoding helper, as retail does; preserve helper and plain-write returns. |
| `WriteHeader` | Write four signed header bytes with early failure exits, set encoded/header-size fields, split the filename, append its extension and derive the wrapping byte key from seed `0xfa`. |

The sample's `WriteXorEncoded` declaration now uses the canonical
`const unsigned char*` input and `unsigned char*` key types from
`EcoSystem.cpp`. Explicit casts at the stream boundary preserve its call
arguments. The subsequent shared inline ResetTextMode consolidation can
change Seek's emitted instructions; the three remaining methods are reviewed nonexact
candidates and are checked behaviorally rather than claimed byte-identical.

The native VC6 differential test runs **12,390 scenarios** against the
hash-pinned private executable. It compares returns, every byte of all three
stream records, output bytes, written payloads, FILE flags, file position/close
effects, and ordered dependency calls. Cases include direct and nested archive
views with distinct file identities and keys, buffered and unbuffered reads,
zero-size/count requests, exact 1024/2048-byte requests and partial blocks,
encoded/plain paths, all seek origins, same-position seeks, successive
dependency failures, header-byte mismatches and filename variations.

Both sides use the same deterministic file/encoding boundary mocks. Only the
five reference bodies are executed from private PE pages; decoded direct calls
to the twelve known dependencies are redirected to the fixture. ResetTextMode
uses its independently strict-verified shared accessor, including recursion;
the other dependencies use mocks. The source
test object substitutes only external CRT dependency names at compile time.
This fixture is validation-only and is never linked into the source game.
It does not exercise real disk errors or prove all possible inputs; malformed
stream graphs and negative-length decoding loops are outside the test domain.
The decoded source review and partial byte reports remain separate evidence.

No new stream hierarchy is asserted. This nonvirtual `0x134`-byte view has no
RTTI. Other named stream views remain separate reconstruction work.

## Constructor connection

The shared declaration in `FileStream.h` (included by `TextureMap.h` and
`EcoSystem.h`) takes
`ResourceManager*`. This is a type inference supported by the constructor
storing its argument at `+0x12c`, `FindArchive` calling `FindItem` through that
field, and callers supplying `g_ResourceManager` or the resource manager's
`this` pointer. It connects EcoSystem's existing constructor calls to the
supplied body at `0x00460d10`; no overload or forwarding stub is introduced.

Callers no longer cast resource-manager pointers to `int`. The two TGA entry
points retain their separately provisional integer parameter and cast it at
the stream-construction boundary. The stream's layout and constructor stores
are unchanged; its exact comparison includes the complete emitted extent and
resolved relocations. The original class name remains unknown. The resource
manager consumers now share its [canonical declaration](RESOURCEMANAGER.md#existing-provider-connections).

The collision `.col` loaders use the same stream with `g_ResourceManager`
(`0x00572b44`). CollisionObject's loader `0x00432800` opens it in "rb" mode, and
the hull reader `0x00439ed0` reads its trees through BoundingBoxTreeBuild's
ReadTriangleMesh `0x0042e0f0` and ReadPointNode `0x0042e190`. SoulTreePhysics'
slot 40 loaders `0x00503970` and `0x00503de0` construct the stream, ask the
scene finder at TrackGame `+0x574` (`SceneArchiveFinder::OpenArchiveFile`
`0x004e9cd0`) for the `.col` path, delete the stream, then load that path or
fall back to the node's hull or model. When the file opens outside an archive,
the finder deletes the stream it was given and allocates a replacement that
nothing keeps; the source keeps that decoded behaviour. `tests/test_collision_link.py` compiles these callers
and checks that each import names the real provider.

The parameter-reader stream view is an alias of this shared declaration.
`ResetTextMode` is now a recursive inline accessor alongside GetTextMode and
SetTextMode. SelectSection preserves its strict 573-byte body and naturally
emits the accessor's complete, strict 30-byte copy in Parameterblocks.cpp;
the calibration check follows that emitted copy. This does not assign original
TU ownership. Parameterblocks now uses the shared ResourceManager declarations,
with the same archive and offset fields. FindItem and AddLooseFile resolve to
canonical providers; AddArchive is supplied by the reviewed nonexact
[archive loader candidate](RESOURCEMANAGER.md#functional-build-review).
The native stream differential test
still passes all 12,390 scenarios with the shared accessor; the fixture no
longer supplies its own duplicate reset body or records that internal accessor
as an external side effect. All stream-state bytes still participate in the
differential comparison.

```powershell
$env:VC6_ROOT = 'C:\path\to\vc6sp3'
$env:MCM2_EXE = 'C:\path\to\mcm2.exe'
python -m unittest discover -s tests -p test_filestream_behavior.py -v
```

## Reproduce

Terrain's provisional stream view now connects its Read, Seek and Tell calls
to these providers through explicit casts at the call boundary. Its layout and
loader signature are unchanged. See [the terrain stream proof](TERRAIN.md#terrain-stream-calls)
for complete caller-byte preservation and the remaining nonexact loader scope.

```bash
PYTHONPATH=. python tools/run_calibration.py --compiler vc6 --vc6-root "$VC6_ROOT"
```

## FilePrintf declaration connection

The existing `FileStream.cpp` provider at **0x00461d40**, complete extent
**24 bytes**, returns an `int`. Its readable body starts a `va_list` and returns
`vfprintf`'s result. Two consumer declarations incorrectly specified `void`,
leaving one unresolved decorated name even though the implementation was
already present.

`FilePrintf.h` now provides the shared declaration:

```cpp
int FilePrintf(FILE* file, const char* format, ...);
```

The provider includes it, and TextureCache.cpp and EcoSystem.h include
it at their previous declaration boundaries. The only external-name join is
`?FilePrintf@@YAXPAU_iobuf@@PBDZZ` to
`?FilePrintf@@YAHPAU_iobuf@@PBDZZ`. No implementation, wrapper, linker alias,
storage, class layout or caller expression is added or changed. FileStream's
original translation-unit ownership remains provisional.

### Complete call boundaries

The decoded provider reads the FILE pointer, format and first variable argument
at stack offsets 4, 8 and 12. It passes those to the existing CRT target binding
at `0x00536b23`, removes its three pushed arguments, and returns without changing
EAX. This is an ordinary free cdecl function, with no object receiver or hidden
return object. `0x00536b23` is code, not a PE import thunk; the native regression
uses the linked VC6 CRT and does not assert complete retail CRT byte identity.

ManagedTextureGroup's complete strict **224-byte** `WriteDebugReport` at
`0x0050c7e0` contains five calls, at `0x0050c808`, `0x0050c81f`, `0x0050c85a`,
`0x0050c88f` and `0x0050c89d`. EcoSystem's unadmitted **461-byte** `WriteListing`
at `0x00458da0` contains two more, at `0x00458e3d` and `0x00458f35`.
Both FILE pointers originate in the callers' `fopen` results. The calls use the
same stack arguments and caller cleanup, including promoted doubles; they
ignore the integer result. The listing calls immediately replace EAX and clean
12 and 52 argument bytes, respectively.

The shared declaration therefore describes the existing provider without
changing either call's behavior. WriteListing remains nonexact, **457 matching
positions out of 461**, and is not admitted by this connection.

### Preservation and retained regression

The same-path before/after trial preserves all **300 nondebug sections and
1,464 relocations** across FileStream, ManagedTextureGroup, EcoSystem and
EcoSystemNearMisses (since folded into EcoSystem.cpp, whose pin now covers
`WriteListing`), under exactly the one external-name substitution. It
retains complete payloads, section flags, relocation types/addends, public
offsets and defined section/offset destinations. No filename exception is
needed for that private comparison. The retained whole-object pins make only
the enumerated complete source filenames portable across checkout roots.

These are all direct source/header consumers of the changed declarations.
The separate full game-object audit also preserves all **253 existing objects,
10,669 nondebug sections and 45,717 relocations**, under that same single name.
No strict function or partial score is relaxed.

The older clipper-global regression's two EcoSystem pins were first checked
against the original objects. Canonical EcoSystem's pin is unchanged; only the
near-miss aggregate's two FilePrintf relocation names change its pin. Its
complete before/after contents agree under the same one-name join. This is
recorded in the fixture's baseline note rather than silently replacing a hash.

`tests/test_file_printf_connection.py` checks **74 strict comparisons**, all
four complete object pins, the seven actual source/retail call sites, both
fopen result transfers, and the unchanged WriteListing partial extent/score.
The complete 24-byte provider is extracted unchanged for private native
linkage; its bytes and relocation record must equal its actual full source-TU
emission and match retail strictly. Its sole dependency is `_vfprintf`; the
extracted object adds no data, initializer or other exported function.

The fixture runs **227 native cases** with real VC6 CRT streams:

- The seven observed caller format families, each with 32 signed and finite
  binary-fraction argument sets, compared to `fprintf` for complete output,
  integer return, position and stream error state.
- Empty output and a combined string, embedded NUL, `%n`, dynamic width and
  precision case, including the independently expected `%n` count.
- A real read-only FILE failure, requiring a negative return, error flag and
  unchanged file contents.

No FILE layout, formatter, allocator, retail instruction or OS boundary is
mocked. This is a finite source-wrapper/CRT integration test, not execution of
the two complete callers, every format or error, a texture-debug session, or
EcoSystem asset export. It neither promotes WriteListing nor establishes
integrated game behavior.

Before the game linked, the isolated real source build compiled **253/253**
translation units and reduced unresolved names **245 -> 244**, removing only the
obsolete void-return spelling and adding none.

```powershell
$env:PYTHONPATH='.;tests'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_file_printf_connection test_collision_connections -v
```
