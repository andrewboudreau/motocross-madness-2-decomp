# Lzw.cpp LZW decoder

`src/krusty2/Lzw.h` / `Lzw.cpp`: all of `D:\aardvark\VC\krusty2\Lzw.cpp`
that retail links, `0x004a01d0..0x004a05da`. Every function is exact under
`vc6_o2_mt` with every relocation bound (11 calibration cases).

| VA | Size | Role | Source shape |
|---|---:|---|---|
| `0x004a01d0` | 5 | `$E2` stub | jump to `$E1` |
| `0x004a01e0` | 60 | `$E1`: per-TU (0,0,0) at `0x0067c4f8` | copy-initialised `static const` |
| `0x004a0220` | 5 | `$E5` stub | jump to `$E4` |
| `0x004a0230` | 60 | `$E4`: per-TU (1,0,0) at `0x0067c508` | copy-initialised `static const` |
| `0x004a0270` | 5 | `$E8` stub | jump to `$E7` |
| `0x004a0280` | 60 | `$E7`: per-TU (0,1,0) at `0x0067c518` | copy-initialised `static const` |
| `0x004a02c0` | 5 | `$E11` stub | jump to `$E10` |
| `0x004a02d0` | 60 | `$E10`: per-TU (0,0,1) at `0x0067c4e8` | copy-initialised `static const` |
| `0x004a0310` | 71 | resets the dictionary | unsigned index, banked macro |
| `0x004a0360` | 106 | allocates missing dictionary banks | `DebugCalloc` lines 96, frees line 104 |
| `0x004a03d0` | 522 | decodes a stream into a buffer | local `GR_BitString` under `/GX` |

## Evidence

- Ownership. Confirmed: `0x004a0360` is the only function that references
  the `Lzw.cpp` literal (`0x0056de34`, at `0x004a0371` and `0x004a03ac`).
  Strong inference: `0x004a0310` and `0x004a03d0` are the only other code
  that touches its `.bss` (`0x0067c524`..`0x00685024`). The four `$E` pairs
  write `.bss` immediately before it (`0x0067c4e8`..`0x0067c520`). They have
  the same shape as the initializers that open about 73 other TUs (see
  `src/krusty2/Math3D.h`). `0x004a0190` (a `thiscall`
  `ret 4`) belongs to the previous TU. `0x004a05e0` (an imported call into a
  128-byte buffer, then a string compare) belongs to the next one.
- Behaviour. Confirmed from literal operands: a 35023-entry (`0x88cf`)
  dictionary in 137 banks of 256 twelve-byte entries. Codes 256, 257 and 258
  mean end of stream, one more code bit and dictionary flush. New codes start
  at 259 with 9-bit codes, and the next-bump value is 511. This is the
  variable-width LZW15V layout. The decoder reads `parentCode` (+4) and
  `character` (+8). The reset marks `codeValue` (+0) unused, but no encoder
  is linked: nothing else references these globals.
- The bit reader is `GR_BitString` (RTTI `.?AVGR_BitString@@`, COL
  `0x0055ae08`, vtable `0x00550f50`, base `GR_PixelString`). The decoder
  builds one on the stack with the constructor `0x00423d50(buffer, size * 8,
  0)`. It reads with `0x00423ef0(bits)` and destroys it with `0x00423dd0`,
  which slot 4's deleting destructor `0x00423d30` also calls. The first 32
  bits are read and dropped.
- Callers (8 sites, for example `0x0047dc9f`, `0x004c63d1` and
  `0x004de04a`) pass `(destination, source, size)`. `0x004c63d1` passes
  Tgafile.cpp's bytes per pixel × width × height, so `size` is the
  decoded size.

## Data

### The vector constants

`kVec3Zero`, `kVec3XAxis`, `kVec3YAxis` and `kVec3ZAxis` are the constants
that open about 73 retail files (tier 2; [Evidence](#evidence)). Here four
VC6 dynamic initializers (`0x004a01d0..0x004a030b`) are each a `jmp` thunk
into a body that builds (0,0,0), (1,0,0), (0,1,0) or (0,0,1) in a stack
temporary and copies it into a 12-byte global of this file's own
(`0x0067c4f8`, `0x0067c508`, `0x0067c518`, `0x0067c4e8`). In the original
they come from a widely included math header; the unit declares them as
Vec3s (Vec3.h), and copy-initialisation gives the temporary. Their names are tier 3.

## Functions

### LzwAllocateBanks

The dictionary allocator tests each bank before allocating, so a second
call only fills the gaps. The cleanup loop frees banks `0..i-1` with
`DebugFree(p, __FILE__, 104)` and clears them.

### LzwDecodeString

An `inline` function. Retail expands it at both of its call sites, and
`/Ob1` would not inline an unmarked function.

### ExpandLzw

The decoder copies `output` into a local cursor. VC6 then keeps the cursor
in `ebp` and spills `character` into the dead `output` argument slot, as
retail does. Writing through `output` itself spills the cursor and keeps
`oldCode` in the `size` slot (10% match).

## Remaining uncertainty

Function, variable and field names are provisional (tier 3). The decoded
instruction behavior is tier 1. `GR_BitString` now has canonical constructor,
destructor, shared reader state and table definitions; its original TU filename
remains unknown. The [reader](BITSTRING.md), strict exact as inline
assembly, has native retail comparisons and source-only decoder integration
using the actual allocator. Those finite checks do not establish decoding of every real asset.
The [texture-loader connection](#texture-loader-to-lzw-decoder-connection) preserves both
compressed-image call sites and their complete caller object. The original
header supplying the per-TU vectors is still unidentified; a TU-local stand-in
type reproduces them.

## Reproduce

```bash
python tools/compile.py src/krusty2/Lzw.cpp -o work/lzw.obj \
  --vc6-root "$VC6_ROOT" --profile vc6_o2_mt
python tools/match.py --exe work/game/mcm2.exe --target-va 0x004a03d0 \
  --target-size 522 --obj work/lzw.obj \
  --symbol '?ExpandLzw@@YAXPAEPBXH@Z' \
  --bindings src/krusty2/Lzw.bindings.json --json
python tools/run_calibration.py --compiler vc6 --profile vc6_o2_mt \
  --vc6-root "$VC6_ROOT" --exe work/game/mcm2.exe --jobs 8
```

## Texture loader to LZW decoder connection

The two compressed-image paths in `PCTextureMap::LoadSurface` now call the
existing declaration in `Lzw.h`. The former local `void*/void*` declaration
produced a different C++ symbol from the actual `unsigned char*/const void*`
provider. The output pointer conversion and added input constness preserve
the original x86 arguments; no wrapper, replacement decoder or storage is added.

The complete 2,129-byte loader at `0x004c6080` remains strict under authentic
VC6 SP3 `vc6_o2_mt`. Its mip-level call at `0x004c63d1` and single-image call
at `0x004c6717` each pass decoded byte count, compressed input, and output on
the stack, in that order. The decoded count is bytes per pixel multiplied by
the corresponding dimensions. Both use cdecl and ignore EAX. Their 16-byte
stack cleanup also removes the preceding BytesPerPixel argument.

The complete 522-byte provider at `0x004a03d0` remains strict. Its first read
discards the 32-bit stream prefix, and later reads use the current code width.
The declaration connection alone does not supply the separately missing
`GR_BitString::ReadBits` method.

The test pins the complete canonical PCTexMap.cpp object (**162 nondebug
sections and 512 relocations**, including the near misses that moved into it).
The declaration change's only destination substitution was:

```text
?ExpandLzw@@YAXPAX0H@Z -> ?ExpandLzw@@YAXPAEPBXH@Z
```

Every payload byte, section flag, relocation addend and internal destination
is retained.
The shared header includes the actual `Lzw.h` declaration, preserving its
visibility to other header consumers. The complete transitive menu consumer,
`ProCircuitProcs.cpp`, also retains all 334 sections and 2,083 relocations.
The retained regression checks both complete-object fingerprints, both actual
call relocations, the primary slot-5 destination, all 27 strict canonical
texture cases and all 11 strict LZW cases. Portable fingerprints normalize only
the two exact source filenames; the private same-path proof excludes nothing.

Before the game linked, the isolated real build `build-otes7syr` compiled all
250 translation units and removed only this obsolete decoder symbol: **263 to
262 unresolved names**. This connection does not establish integrated texture
loading, DirectDraw surfaces or game startup. The separately reviewed
[bit reader](BITSTRING.md) supplies native reader and source-only LZW
decoding evidence within its stated input and allocation limits.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_texture_lzw_connection.py -v
```
