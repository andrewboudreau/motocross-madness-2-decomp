# Texture rectangle copying

`PCTextureMap::CopyRectTo` is in [PCTexMap.cpp](../src/krusty2/PCTexMap.cpp) (retail `PCTexMap.cpp`) after
`BlitTo` `0x004c7b00`, in retail order, tagged `//! nonmatching`.

## Extent, ABI and dependencies

The complete retail body occupies **0x004c7b40 through 0x004c7e2d**, inclusive:
**750 bytes**. Its returns at 0x004c7b9f and 0x004c7e2b both pop 24 argument
bytes; two alignment NOPs follow the final return. All decoded branches stay
inside the body. There is no EH setup and no direct helper call. The five COM
call sites are:

| Site | Surface slot | Operation |
| --- | --- | --- |
| 0x004c7b87 | 7, +0x1c | Destination `BltFast` |
| 0x004c7bd5 | 25, +0x64 | Source `Lock` |
| 0x004c7c07 | 25, +0x64 | Destination `Lock` |
| 0x004c7dfb | 32, +0x80 | Destination `Unlock` |
| 0x004c7e13 | 32, +0x80 | Source `Unlock` |

The surface descriptions are 124 bytes. Both begin zeroed with their size set,
and the lock arguments are `(null, description, 0x811, null)`. The retained
test checks native description/texture offsets and all five decoded sites.
The candidate has no undefined COFF symbols, code relocations, initializers,
EH data, storage definitions or other emitted functions.

`BackgroundImage::DrawImageRect` is the current production caller. Its complete
719-byte body at 0x00404700 remains strict, including six calls at 0x0040474d,
0x0040476e, 0x004048a9, 0x004048c7, 0x00404918 and 0x00404974. The test checks
those original call destinations independently. The known `GameCursor` call
passes a null table, taking the ordinary `BltFast` path. Address 0x005777c8 is
a source rectangle, not evidence of a palette lookup table.

## Preserved pixel and failure behavior

A null table forwards coordinates, surface, rectangle and flags to `BltFast`.
Any nonzero HRESULT yields zero; zero yields one. With a table, the method
locks both surfaces, reads the rectangle after both callbacks, and processes
pixels only when unsigned x/y are below the destination dimensions. Clipping
uses the observed inclusive bounds and subtracts **two**, not one, at the
right/bottom edge. There is no additional clipping to source storage.

For an 8-bit destination, each byte becomes
`table[sourceByte * 256 + destinationByte]`. Aliased surfaces, pixel buffers
and lookup storage retain their sequential read/write effects. The format
test is exactly `bitCount == 8`; every other value takes the WORD path.

In that path, retail zero-extends the destination WORD into ESI and then reads
a byte through that numeric address:

```text
004c7d8f  xor esi,esi
004c7d93  mov si,word ptr [eax]
004c7d96  mov dx,word ptr [edi+eax]
004c7d9f  mov bl,byte ptr [esi]
```

This is an access to **0x00000000..0x0000ffff**, not an omitted base address.
The source retains it. If that read were accessible, the source WORD would
select a 256-entry table block, and the resulting byte would be zero-extended
into the destination WORD. Successful execution of that low-memory-dependent
pixel operation is not claimed by the current native proof.

The initial source row uses signed `pitch * top / 2`, truncating toward zero:
retail emits `cdq; sub eax,edx; sar eax,1`. The initial destination row uses
unsigned y and a logical shift for division by two. Subsequent row increments
divide both signed pitches by two with truncation toward zero. Odd and
negative pitches are included in the native comparisons.

Failure handling is deliberately unchanged. Destination-lock failure leaves
the successful source lock held. Destination-unlock failure skips source
unlock. Pixel access violations and callback exceptions leave acquired locks
held; there is no invented cleanup or recovery. The final source unlock reads
the texture's current `systemSurface` again, so callback pointer mutations
remain observable. No AddRef or Release is introduced.

## Source form and access order

Retail reads the destination WORD before the source WORD (`mov si, [eax]` at
0x004c7d93, then `mov dx, [edi + eax]` at 0x004c7d96), so a destination fault
comes first. With the source indexed by column (`from[column - left]`) VC6
loads the source first (755 bytes, 257 positions): a native case with source
address 1 and destination address 2 faulted at 1 where retail faults at 2.
Until 2026-12-07 the source kept retail's order with two volatile WORD reads
(775 bytes, 364 positions).

The 16-bit loop now walks its own source pointer beside `pixel`
(`sourcePixel`). That is retail's loop: VC6 rewrites the source pointer as
`pixel + (from - to)` (`sub edi, esi` at 0x004c7d8c, then `[edi + eax]`),
counts the unused column down (`dec ecx`) and loads the destination first with
ordinary reads. The 8-bit loop keeps its column: retail compares
`pixel + (left - to)` with `right` on every pass (0x004c7d06) and computes
`from - left` once per row (`mov edx, esi; sub edx, ebp` at 0x004c7cd2), a row
pointer indexed by the absolute column. The source names that pointer
(`line = from - left`, then `line[column]`). Every one-expression spelling
(`from[column - left]`, `*(from + column - left)`, `*(from - left + column)`,
`(from - left)[column]`) compiles to `from + (column - left)`, which reads
`left` inside the loop; VC6 then also gives `left` edi instead of retail's
ebp. Both forms are inferred from the bytes (strong inference), not from a
source listing. Together they give 746 bytes and 402 of 750 positions (199 of
232 instructions aligned, 33 differing); the walking pointer alone gave 262
(738 bytes, 187 aligned).

What is left: retail keeps `top` in ebx and `bottom` in edi, VC6 the reverse.
In the 8-bit inner loop retail keeps `left - to` in edi and spills the row
pointer (entering the loop past its reload); VC6 keeps the row pointer in edi,
spills `left - to` and adds the two in the other order. VC6 also forms the row
pointer (`line = from - left`, ours +0x18c) above the inner loop's guard
(`cmp ebp, edx; jg`, ours +0x190). Retail forms both after the guard
(+0x192..+0x198) and enters the loop with a `jmp` past the row pointer's
reload (+0x19e).

Forms tried on 2026-12-07 (strict positions of 750 / aligned instructions of
232). Volatile `int` locals or `& 0xffff`: 364/139 (775 bytes). A volatile
destination read only: 274/156. A volatile byte read only: 357/153. Every
non-volatile indexed spelling (the inline expression, operands swapped,
`unsigned short` or `int` locals, the byte read first, four inline helper
signatures): 257/150, source first. With the walking source pointer:
post-increments in the store or a plain destination local, the same code; a
volatile destination read 399/153; both reads volatile 377/171; a count-down
column 242/175; the rect read in RECT order 250/185; the declarations as
`top, bottom, left, right`, no change. In the 8-bit loop: a walking pointer
too 298/135 (the loop becomes a count-down, retail's is not); the column from
0 with `from[column]` 283/125; the destination indexed as `to[column - left]`
383/193 (an indexed loop where retail walks `pixel`); `from` and `to`
declared in the other order 250/177; `from` without `+ left`, indexed
`from[column]`, 264/138; `pixel = to - left` indexed too 250/120. `line`
declared before `pixel` or at block or function scope, `*(line + column)`,
the operands swapped, and `row`/`column` at function scope do not change
402/199.

Behaviour: the emu case `texture_copy_rect_to` (1600 runs at fpcw 0x27f and
0x7f) has 0 mismatches and 0 retail faults, and the native validation below
(72,899 scenarios, all 65,536 destination WORD faults included) matches.

## Functional build review

The isolated authentic source build `work/game-build/build-oxgukjco/report.json`
compiles 220/220 translation units and removes only this unresolved symbol:
**367 → 366**. All prior production objects remain unchanged under the three
separately reviewed KrustyBike provider substitutions for this composition.

It is linked from PCTexMap.cpp as **nonexact source**. The native test
compiles a validation unit holding only this definition with authentic VC6 SP3
`/O2`, checks its full emitted extent and imports, and requires the canonical
unit to emit identical bytes. The private validation executable
maps the hash-pinned retail image inside its own reserved storage; **no retail
instructions are patched**. Both implementations call the same scripted COM
surface vtables. Production never maps or executes retail code.

**72,899 scenarios** compare complete initialized buffers, lookup storage,
texture state, lock counts, ordered callbacks and their arguments, return
values, C++ exceptions and access-violation type/address. Independent expected
outcomes check ordinary pixel results, untouched bytes, overlapping buffers,
lookup-storage aliasing, one-pixel and empty clipping at the destination edge,
HRESULT failures and held locks. The test also covers null-table forwarding,
small/reversed/negative rectangle coordinates, unsigned x/y extremes, zero/
odd/negative pitches, repeated surface identities, callback changes to the
rectangle, descriptions and source pointer, and exceptions at each scripted
boundary on representative paths.

Before low-address cases, the executable verifies a minimum application address
of at least 0x10000 and checks that every page below it is uncommitted. All
**65,536 destination WORD values** are tested individually for the actual
non-8-bit read fault, with both locks retained. Additional non-8 formats,
signed/odd pitches and invalid source/destination buffers are compared. These
are real native faults; no low-memory read emulation or successful 16-bit pixel
claim is substituted for them.

The proof is bounded to finite supplied pixel buffers and scripted COM
contracts. It does not establish arbitrary overflowing loops or corrupt
descriptors safe, actual DirectDraw behavior, live device rendering, successful
non-8-bit table processing on historical low-memory mappings, or end-to-end
cursor/menu rendering. The useful null-table and 8-bit paths are exercised,
but link/startup/gameplay remain separate completion gates.

With native `VC6_ROOT` and the private `MCM2_EXE` configured:

```powershell
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_texture_rect_copy_behavior.py -v
```
