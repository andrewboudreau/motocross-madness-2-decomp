# File stream helpers

Source: `src/reconstructed/FileStream.cpp` (every method, in retail order; the
three near misses are marked `Not exact`) and its bindings. The
class is `FileStream`, declared in `src/reconstructed/FileStream.h`
and included by `TextureMap.h`.

## Evidence

- The code runs from `0x00460d10` to `0x00461d57`.
  - Before it: the FastMath helpers.
  - After it: the shadow fill, `src/reconstructed/ShadowFill.cpp`. The edge
    constructor `0x00461d60` (to `0x00461e58`, `ret 0xc`) has an ebp frame
    and two inline-asm floor-division blocks (`FloorDivMod`, see
    [INLINE_ASM.md](INLINE_ASM.md)); it is strict exact. The rasteriser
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
- Encoded files start with "FAOE". Their bytes go through a running key at
  `+0x01`, seeded from the file name.

## Exact (15), `src/reconstructed/FileStream.cpp`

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

Source forms that mattered:
- **`0x00460d10`:** the constructor names the buffer pointer
  (`char* buffer = field_0x21;`) after the header bytes and before the
  argument store; only then does VC6 load the argument at entry (edx) and
  keep the buffer address in ecx for both pointer stores.
- **`0x00460db0`:** both `fseek` calls take the handle from a `FILE*` local
  (see `0x004618e0`). The first `fclose` argument then lands in eax and the
  second in edx, so VC6 cannot merge the two failure blocks: the first stays
  inline with only its call cross-jumped, and the success path becomes a jump
  target where `fileEncoded = 0` is stored as an immediate. With the member
  passed straight to `fseek` both blocks used one register and merged (27/186).
- **`0x00460e70`:** the NULL test guards the rest, so its message is
  emitted last.
- **`0x00460f50`:** three forms mattered.
  - Each branch (read, write) declares its own message buffer. With one
    buffer for the function, VC6 cross-jumps the write branch's
    header-failure and "filename is NULL!" blocks into their read-branch
    twins; retail keeps them apart.
  - The key loop reads the byte into a `char` first
    (`char c = *p++;`), as in `0x00461b90`.
  - Retail clears only bytes 1..7 of the access string before strncpy
    overwrites it (`memset(access + 1, 0, sizeof(access) - 1)`).
- **`0x004618e0`:** the file handle goes through a `FILE*` local for
  `ftell`, `fseek` and `fwrite` (`file = stream->fileHandle;` before each),
  not for `fclose` or the encoded write. VC6 hands expression temporaries
  eax, ecx and edx in turn, in source order; a value read into a named local
  takes no turn. With the member written straight into those calls every
  later scratch register was one step off retail's (136/152).
- **`0x00461980`:** the decode reads the byte into a `char` temporary and
  the key straight from the field: `c = *p; decoded = key ^ c; key += c;
  *p = decoded;`. That is the one spelling under which VC6 loads the key
  first and copies it, as retail does; naming the key in a temporary makes
  it copy the byte instead.
- **`0x00461aa0`:** two forms mattered.
  - `#pragma inline_depth(0)` keeps the end-of-stream test `0x00430ff0` out
    of line.
  - `count < size - 1` replaces a decremented size.
- **`0x00461cb0`:** returns `_fstat`'s result, not void. `TextureMap.h` and
  `SceneManager.bindings.json` now use the `int` signature.

## Near misses (3), `src/reconstructed/FileStream.cpp`

The notes are in the source header and above each function.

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
- register assignment, or
- instruction scheduling (the 0xfa seed store and the name pointer in
  `0x00461b90`).

The control flow of each one is reconstructed. None is a strict byte match.
Candidate extents above are measured from authentic VC6 SP3 COFF metadata with
`vc6_o2_mt`. They moved from `samples/io/FileStream.cpp` into the unit in retail
order with unchanged scores (every resolved digest identical); the scores are
pinned by the near-miss comments, this table and the stream tests.

## Functional build review

The source build compiles the three reviewed nonexact methods with the
exact ones in `src/reconstructed/FileStream.cpp` (until 2026-11-28 they were
the `reviewed-nonexact` candidate `samples/io/FileStream.cpp`).
`CheckHeader` and `Write` were reviewed with them and are exact now.
It supplies the missing `Read` and `Seek` bodies used throughout texture,
scene, terrain and audio loading, plus the header checks and writes needed by
`Open`. This is source linkage progress, not a successful game startup.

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
loader signature are unchanged. See [the terrain stream proof](TERRAIN_CONNECTIONS.md#terrain-stream-calls)
for complete caller-byte preservation and the remaining nonexact loader scope.

```bash
PYTHONPATH=. python tools/run_calibration.py --compiler vc6 --vc6-root "$VC6_ROOT"
```

## WriteHeader 0x00461b90: forms tried (2026-11-28)

Still 255/282. Retail stores the 0xfa seed between `mov ecx,ebp` and
`and ecx,3` inside the inlined strcat. The seed before `p`/strlen gives
257 strict but a worse structure (pdiff 4); after strlen 255 (pdiff 3);
`-6` or `250` literals 255; declaring `p` first or appending through `p`
225-230.
Also 255: `textMode += (textMode + 3) ^ c` and an uncast `0xfa`. Worse:
the seed just before the strcat (248), and the `headerSize` store (201) or
the `fileEncoded`/`headerSize` pair (192) moved after the seed.
