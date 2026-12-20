# Tgafile.cpp format helpers

`src/krusty2/Tgafile.h` / `Tgafile.cpp`: the cdecl format helpers
before Tgafile.cpp's literals (`0x00511b54`) and the TGA readers and writers
after them (`0x00511d00`–`0x00512dd0`). PCTextureMap, TextureMap and PCGame
call them. Names are provisional. File formats are the texture loader's
codes 1..34; pixel formats are the engine's 8 (palettised), 0x22b (555),
0x235 (565), 0x378 (24-bit), 0x613 (1555), 0x115c (4444) and 0x22b8 (8888).

Exact (21 calibration cases):

| VA | Size | Role | Source shape |
|---|---:|---|---|
| `0x00511740` | 180 | bytes per stored pixel of a file format | grouped switch |
| `0x00511800` | 79 | whether a file format is compressed | all of 0..34 listed |
| `0x00511850` | 79 | whether a file format stores mip levels | all of 0..34 listed |
| `0x005118a0` | 200 | the pixel format a file format decodes to | grouped switch |
| `0x00511970` | 78 | bytes per pixel of a pixel format | one case per format |
| `0x005119c0` | 266 | fills a DirectDraw pixel format | switch with fallthroughs |
| `0x00511ad0` | 30 | whether a pixel format is 4444 or 8888 | inverted first test |
| `0x00511af0` | 75 | the pixel format of a DirectDraw pixel format | uninitialised local |
| `0x00511b40` | 446 | reads a header into a new or given file | chained reads |
| `0x00511d00` | 207 | opens a path in a new stream and reads the header | `new` under /GX |
| `0x00511e80` | 640 | reads 24-bit pixels (raw or run-length) | reference swap helper |
| `0x00512100` | 623 | reads 32-bit pixels | literal pixels one by one |
| `0x00512370` | 588 | reads 16-bit pixels | raw rows, no swap |
| `0x00511dd0` | 174 | reads a header and the pixels for its depth | per-depth `goto failed` |
| `0x00512720` | 113 | writes 24-bit pixels to a TGA file | header on the stack |
| `0x005127a0` | 67 | fills a 24-bit TGA header | field stores |
| `0x005127f0` | 113 | writes 32-bit pixels to a TGA file | header on the stack |
| `0x00512870` | 67 | fills a 32-bit TGA header | field stores |
| `0x005128c0` | 119 | writes 16-bit pixels to a TGA file | header on the stack |
| `0x00512940` | 67 | fills a 16-bit TGA header | field stores |
| `0x00512dd0` | 85 | frees a loaded file | debug deletes |

Retail details the source keeps are in the [function entries](#functions).

The writers build an `TgaFile` on the stack (the TGA header fields
unpacked, the pixels at +0x14 and the name at +0x1c), copy the path in and
return the result of `0x00512990`. The value PCTextureMap's level dump
passes as 32 is the header's descriptor byte (top-left origin).

Near miss: the writer [WriteTga](#writetga) (`0x00512990`), in the unit
before `0x00512dd0` and tagged `//! nonmatching`; it moved in from its
sample.

The stream is FileStream.h's `FileStream` (0x134 bytes; the
constructor `0x00460d10`, destructor `0x00460d60` and `0x00460f50`, which
opens a path, sit with its read helpers). src/krusty2's collision code
calls the same `0x00460f50` as `FileStream::Open`.

The header reader allocates the file (line 354) when given none, seeks to
the stream's +0x130 start (when it wraps an inner stream at +0x1c) or past
a positive offset, and accepts 16, 24 and 32-bit files of image type 2
(raw) or 10 (run-length). On failure it frees the file (lines 421/422),
even one the caller passed in.

The 24-bit reader grows `bits` (lines 40/49), reads raw rows in one call
or decodes run-length packets (high bit: one colour repeated, else literal
pixels), swapping red and blue, and flips bottom-up images through the
+0x120 scratch row (lines 101/106) before setting descriptor bit 0x20.
Retail's swap order needs the inline [SwapBytes](#swapbytes), and the run
colour must be declared outside the packet loop or VC6 hoists its loads out
of the copy loop.

The 32-bit reader reads literal run-length pixels one call each and swaps
them with a plain temporary (its other swaps use `SwapBytes`); bits are
lines 142/151 and the scratch row 203/208. The 16-bit reader does not swap,
reads raw images row by row and computes its end as `pixel + count`
(lines 252/261, 311/316).

Also exact: [LoadFile](#loadfile) (`0x005125c0`, 348 bytes), which loads a
whole file from a path.

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x00511740` `BytesPerPixel`
- `0x00511800` `IsCompressedFormat`
- `0x00511850` `HasMipLevels`
- `0x005118a0` `DecodedFormat`
- `0x00511af0` `FormatFromPixelFormat`
- `0x00511b40` `ReadTgaHeader`
- `0x00511e80` `ReadTgaPixels24`
- `0x00512100` `ReadTgaPixels32`
- `0x00512370` `ReadTgaPixels16`
- `0x00512720` `WriteTga24`
- `0x005127a0` `FillTgaHeader24`
- `0x005127f0` `WriteTga32`
- `0x00512870` `FillTgaHeader32`
- `0x00512990` `WriteTga` (not exact)
- `0x005119c0` `FillPixelFormat`; the other pixel-format and whole-file
  helpers keep address names because UI, TextureMap and SoultreeMaterial
  code reaches them through this header
- `0x005128c0` `WriteTga16`
- `0x00512940` `FillTgaHeader16`

## Functions

### IsCompressedFormat

`0x00511800`, exact. It and HasMipLevels (`0x00511850`) index a byte table
that starts at format 0. VC6 drops cases that only reach the default, so
every format 0..34 is listed; the 0 group then merges with the default
return. Tgafile.cpp tags IsCompressedFormat `//! codegen`.

### PixelFormatBytesPerPixel

`0x00511970`, exact. Its 16-bit formats return separately: VC6 merges the
four identical blocks into the one retail places first; a grouped label
puts it last. Tgafile.cpp tags it `//! codegen`.

### FillPixelFormat

`0x005119c0`, exact. It reports 8888 with a 24-bit count (it falls into
the 24-bit case after setting the alpha mask) and 1555 through the 555
masks. Tgafile.cpp tags it `//! retail-quirk`.

### FormatFromPixelFormat

`0x00511af0`, exact. It returns its argument's stack slot for 16-bit masks
other than 555 and 565: `format` is left unset there, and VC6 keeps it in
the dead parameter slot as retail does. Formats other than 16, 24 and 32
bits become 8. Tgafile.cpp tags it `//! retail-quirk`.

### SwapBytes

The inline swap of the 24-bit and 32-bit readers (`0x00511e80`,
`0x00512100`). Retail's swap order needs it to take its two bytes as
`unsigned char&` references. Tgafile.cpp tags it `//! codegen`.

### LoadFile

`0x005125c0` (348 bytes), exact; it loads a whole file from a path
(stream line 567, frees at 608/609). Retail's register choice (stream in
ebx, file in ebp) needs each failure to delete the stream on its own path:
an early return after a failed open, another after a failed header read,
and a `failed:` block that frees the file and then the stream. A single
`delete stream` after nested ifs swaps the two registers. Tgafile.cpp
tags it `//! codegen`.

### WriteTga

`0x00512990` (1074 bytes), near miss: 581 strict, 1073 compiled.
Tgafile.cpp tags it `//! nonmatching`. It opens the file "wb", writes the
header field by field and the pixels: 24-bit one by one with red and blue
swapped, 32-bit swapped in place then in blocks, 16-bit rows as they are
for 555 (green mask 0x3e0) or pixel by pixel converted from 565. The
16-bit failures return without closing the file.

The three depths are one `if / else if / else` followed by a single
`fclose(stream); return 1;`: retail's empty-image guards (24-bit rows, the
32-bit block loop, 555 and 565 rows) all jump to the copy after the 565 loop
(`0x00512d9d`), and VC6 duplicates that block after the 24-bit, 32-bit and
555 loops. With a close and return in each branch (the earlier form) every
guard jumped to its own copy (1083 bytes, 418 strict); the shared tail gives
568 at 1073 bytes. The stride argument is reused as the row pitch in pixels
(`stride = (stride ? stride : file->width * 3) / 3;`): retail keeps the
32-bit pitch in the stride slot (`[esp + 0x1c]`), as this form does, where a
separate `pitch` local went to `[esp + 0x10]` (570).

The descriptor argument is an `unsigned char`, the type of the header field
it fills (581, from 570 with `int`; same instructions). VC6 copies a sub-int
argument at entry, so its slot is free from the start
([FRAME_LAYOUT](compiler/FRAME_LAYOUT.md) fact 9): the 24-bit pixel, the
32-bit swap pixel and the 555 row offset then take the descriptor slot
`[esp + 0x24]` and the row counter the green-mask slot `[esp + 0x20]`, as
in retail. With `int` the row took the descriptor slot and the pixels the
stride or green-mask slot. `char` gives the same 581. The three wrappers
stay exact with either type, because they push the whole dword.

Left (581 of 1074, 1073 compiled): VC6 gives the 24-bit and 565 column
counters ebx and reloads `file` from its argument slot. Retail keeps `file`
in ebx and the counters in memory, which frees the file slot for the 24-bit
row offset and the 565 pixel. VC6 also forms every row pointer as
`offset + bits`, with the 24-bit and 565 offsets in esi, the register that
then holds the pointer. Retail loads `file->bits` first and adds the offset,
which it keeps in memory except in the 32-bit loop (esi), and clears the
24-bit row and offset from a zero register (`xor eax, eax; cmp [esi], ax`).

The linked census, which aligns instructions rather than counting bytes in
place, scores the shared tail lower: 0.778 strict (0.907 masked) against
0.803 for the earlier form (2026-12-07, `tools/linked_accuracy.py`). The form
is kept for the retail evidence above: one tail block, and a compiled size of
1073 bytes against retail's 1074 instead of 1083.

Tried 2026-12-07 with the shared tail, without moving that allocation:
declaration order and one-line declarations of `row`/`column`, `column`
(or both) declared in each `for` (548 with `row` too: the 16-bit
`row = 0` is no longer hoisted above the green-mask test, as retail does),
`goto done` from the 24-bit or 32-bit branch only (489/457, which flip one
region), the 24-bit and 32-bit failures written as `{ fclose(stream);
return 0; }` (562/564: the 565 loop then keeps `file` in ebx as retail, the
24-bit loop still does not), `source[column]`, `++source`, `source += 1` or
`source++` in the body, `SwapBytes(pixel.red, pixel.blue)`, the pixel
declared per branch (all 564..570), `*source++` (383: the increment moves
before the fwrite, but the 24-bit loop keeps `file` in ebx), a `pixel`
declared at the top (30), `if (!stride) stride = ...; stride /= 3;` (382),
a `switch` on the depth (357) and twelve header `if`s each closing the file
(18). A declaration-count scan of the 570 form gives 570 at every count.

Tried 2026-12-07 (round 7) on the byte descriptor, none above 581:
- `imageType` stored before `descriptor` (575; 564 with `int`), or both
  stored before the open (333 at 1087 bytes; 331 with `int`);
- the 24-bit and/or 32-bit failure written as `{ fclose(stream); return 0; }`
  (574 at 1080 bytes, 331 aligned instructions instead of 320). The 565 loop
  then keeps `file` in ebx and its pixel in the file slot as retail does;
  the 24-bit loop does not;
- `row` and/or `column` declared in each loop's `for` (128 combinations,
  569..581);
- the row pointer as `p = bits; p += row * stride;` or through a named
  `int offset = row * stride;` (no change);
- `int row = 0` and/or `int column = 0` at the top (no change);
- the header as one `&&` chain around the body (no change);
- the 16-bit test as `greenMask != 0x3e0` with the 565 branch first
  (556..563).

Tried 2026-11-28 (each branch with its own return): `row` and `column`
declared in their `for` as the sibling readers do (423 strict but 1087
bytes and one aligned instruction fewer; not kept), only `row` there
(422/1087), only `column` (418), and an explicit `int offset = 0;` row
offset stepped in the 24-bit loop's increment (418, the same code).

2026-12-20 (census 0.820, shift-normalised 0.778): the zero-register sides
and the `lea; movsx` reads have no merged tail, so
[CROSS_JUMP.md](compiler/CROSS_JUMP.md#the-rule) does not apply. The
loop-close scan (a `jcc` out of a loop then a `jmp` back, PlaceNear's
do-while shape) finds retail's loop bottoms in ours (8 each). It stays.
