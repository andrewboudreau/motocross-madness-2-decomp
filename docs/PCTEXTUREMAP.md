# PCTextureMap

RTTI: `PCTextureMap : TextureMap : BaseObject` (vtable `0x00555fec`).
`TextureMap`'s vtable (`0x00558354`) leaves slots 4–20 pure (`_purecall`);
PCTextureMap overrides 18 slots. Its code sits among `PCTexMap.cpp`'s
literals; TextureMap's sits among `Texmap.cpp`'s. Canonical source:
`src/krusty2/PCTextureMap.h` / `PCTexMap.cpp`. Names are
provisional.

The texture wraps two DirectDraw 7-style surfaces (`DirectDrawSurface`,
see `RenderInterfaces.h`): `systemSurface` at +0x70 and `textureSurface`
at +0x74, with `texturePalette` at +0x78. These are provisional role names;
their offsets and declaration order are preserved. `videoDecoder` at +0x7c,
a VfwDecompressor, is destroyed through vfwdeco.cpp's `0x0052d050`.

## Status

Exact (25 calibration cases):
- the constructor `0x004c5f00` (TextureMap's `0x0050a4e0`, then clears
  +0x70..+0x7c);
- the scalar deleting destructor `0x004c5f30` and the destructor
  `0x004c5f50`. The destructor frees +0x7c and takes the +0x70 surface's
  size off the "in DirectX" memory count (`MemTagStack` `0x004a2e00`). The
  size is Tgafile.cpp's bytes per pixel (`0x00511970`) × height × width,
  times 4/3 with mip levels. It then releases both surfaces and, when
  `0x00689964` is set, notifies the manager (`0x00511580`);
- slots 7 (has a texture), 10 (releases it), 11 (sets it as texture
  stage 0 on the global render target's device), 12 (restores a lost
  texture), 13/14 (lock/unlock +0x70), 16/17 (lock/unlock a mip level from
  `0x004c83a0`, flags 0x801) and 19 (binds, then applies the render-state
  pairs at +0x48 through RenderTarget slot 8);
- slot 8, which creates the texture surface. It copies +0x70's
  description, adjusts flags and caps (0x2000 for `b`, AGP for `c`) and
  calls the display's DirectDraw CreateSurface. It shares +0x70 instead
  when that is in video memory and `c` is clear, or when Game+0x2d0 is set.
  It attaches the 8-bit palette and asks slot 9 to upload when `a` is set.
  Retail's shared `return 0` / `return 1` exits come from `goto failed` /
  `goto done`, with `done:` first in the source: VC6 lays labelled return
  blocks out in reverse order;
- slot 5, [LoadSurface](#loadsurface) (2129 bytes), which loads a texture
  from a stream;
- `0x004c7420`, which recreates a lost texture through slot 8;
- `0x004c7b00`, which blits +0x70 into another surface unless told to
  skip. The `if (!skip)` form puts the blit first, as retail does;
- `0x004c83a0`, [FindMipLevel](#findmiplevel), which finds the mip level of
  a given width;
- slot 15, which builds the mip chain by downsampling each level from its
  parent through Pixtrans.cpp's `0x004d1b90` (error line 1421). One
  `stride` variable carries the parent's stride; the lock and unlock
  failures share one `return 0` through `goto failed`;
- slot 18, which colour-keys the 555, 565, 24-bit and 1555 formats on
  every level (`0x004c7ef0`, error line 1811), re-uploads, sets the surfaces'
  colour key and records render states 0x29 = 1 and 0x1b = 0 through an
  inline find-or-append helper. Retail compares the format with `0x22b8`
  in the re-upload test (sic);
- slot 20, which dumps every mip level (error line 2084). Loading +0x70
  into a local before the caps memset reproduces retail's store order;
- `0x004c7e30`, the colour key: a 24-bit colour packed as 555 or 565, or
  looked up in the palette's 555 table (+0x2c, +0x710). The
  `Pack555`/`Pack565` helpers (now in `Pixtrans.h`) cast the whole `|` to `unsigned short` and
  list blue first; without the cast VC6 factors the common `>> 3` out of
  the expression, and red-first order swaps two terms in `0x004c7ef0`;
- `0x004c7ef0`, which locks a level (flags 0x801) and replaces magenta
  with the key colour through Pixtrans.cpp's replacers (`0x004d1970`
  32-bit RGBA, `0x004d1a20` 24-bit RGB, both taking pixel structs by
  value; `0x004d1ac0` 16-bit; `0x004d1b40` 8-bit, from the palette's
  magenta entry +0x710[0x7c1f]), storing the converted key. Magenta itself
  only sets the key (`0x004c7e30`) except in format 0x22b8. Lock and
  unlock failures share one `return 0` through `goto failed`;
- `0x004c84e0`, which locks a level (flags 0x811), writes it to a file
  through `0x004c8550` and unlocks it. Slot 20 calls it on every level with
  no name, so slot 20 dumps the mip chain;
- `0x004c8550`, [WriteLevel](#writelevel), the level dump;
- slot 9, [Upload](#upload) (385 bytes), the upload.

Not exact, in PCTexMap.cpp in retail order and tagged `//! nonmatching`:
[CreateSurface](#createsurface) (slot 4), [Clone](#clone) (slot 6) and
CopyRectTo (`0x004c7b40`, 402 of 750 bytes strict, 746 compiled), whose
forms tried and what is left are in
[TEXTURE_RECT_COPY.md](TEXTURE_RECT_COPY.md#source-form-and-access-order).
Compiled behind 0..63 prepended
typedefs, the three have the same code at every count, so their differences
are not a declaration-count effect (docs/VC6_OPERAND_ORDER.md section 2).

Also exact:
- `0x004c68e0` (212 bytes), slot 4's format fallback: tries the
  0-terminated `formats` until the display creates +0x70 in one the render
  target accepts (flag 4 skips that check), then adds the surface to the
  "in DirectX" count (`0x004a2de0`, 4/3 with mip levels);
- `0x004c86e0`, [ReportDirectDrawError](#reportdirectdrawerror) (3508 bytes
  including its jump tables), the DirectDraw error reporter. Its code ends at
  `0x004c9494`; PCVideoCard.cpp starts at `0x004c94a0`.

## TextureMap

`src/krusty2/TextureMap.h` / `Texmap.cpp` (Texmap.cpp's
literals). Exact (13 calibration cases): the eight kVec3 `$E`
(`0x0050a3a0..0x0050a4db`, statics at `0x0068a330`) and
- the constructor `0x0050a4e0` (manager at +0x10, registered through
  `0x005112f0` when the second argument is set; clears the size, format,
  mip count, +0x28, +0x30, +0x40, pair count and +0x68/+0x6c);
- the scalar deleting destructor `0x0050a570` and the destructor
  `0x0050ab40`: releases the +0x28 object, unregisters from the manager
  (`0x00511300`) and removes the resource manager's (`0x00572b44`) entry
  for the texture (`0x004e93f0`, `0x004e9010`);
- `0x0050abd0`, which rewrites the 0x13/0x14 (SRCBLEND/DESTBLEND) render
  states of an alpha texture;
- `0x0050a590` (1442 bytes, cdecl), which looks a texture up through the
  resource manager (`0x004e9360`), returns its existing map or reads a
  header from the entry's stream and creates a PCTextureMap or
  ManagedTexture through slots 4/5.

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x004c68e0` `CreateSystemSurface`
- `0x004c7420` `RestoreTextureSurface`
- `0x004c7b00` `BlitTo`
- `0x004c7b40` `CopyRectTo`
- `0x004c7e30` `SetColorKey`
- `0x004c7ef0` `ColorKeyLevel`
- `0x004c83a0` `FindMipLevel`
- `0x004c84e0` `DumpLevel`
- `0x004c8550` `WriteLevel`

## Functions

### LoadSurface

Slot 5, exact (2129 bytes); it loads a texture from a stream (`0x00461600`
position, `0x00461640` read). Tgafile.cpp's file-format helpers give the
decoded format (`0x005118a0`), whether mip levels are stored
(`0x00511850`), whether data is compressed (`0x00511800`) and the stored
bytes per pixel (`0x00511740`). Two manager scratch buffers
(`0x00511310`, `0x00511370`) hold the read and decoded bits; Lzw.cpp's
`0x004a03d0` expands file formats 6–12 / 0x15–0x1b. Mipmapped files hold
an offset table (each entry relative to where it was read) and the levels
from 1x1 up; levels at least `minimumSize` wide are converted into the
surfaces slot 4 creates (GetAttachedSurface, then Pixtrans `0x004d1d20`)
and the levels the format choice's +0x14 drops are read past. Other files
are halved (Pixtrans `0x004d1b90`) up to +0x14 times while wider than 32
and handed to slot 4. Indexing the offset table (`offsets[level]`) rather
than walking a pointer is what reproduces retail's registers: VC6
strength-reduces the index itself. The pixel-size maximum is evaluated
max-macro style (the larger size is recomputed), and the raw-level reads
go through an inline helper, which makes VC6 compute the row size before
pushing the row count.
PCTexMap.cpp tags the inline `LargerPixelSize` `//! codegen`.

### CreateSurface

Slot 4, near miss: 455 of 2033 bytes strict, 2036 compiled; 557 of 579
instructions aligned. PCTexMap.cpp tags it `//! nonmatching`. The
[functional build review](TEXTURE_SURFACE_CREATE.md#functional-build-review)
covers the full return extent, the source-format helpers and native
surface and failure boundary tests.

The setup: it picks the format (through the optional +0x0c/+0x10 choice
when the format has alpha), counts mip levels by halving both sides down
to `minimumSize`, reuses a shared surface (`0x0068a394` plain,
`0x0068a36c` mipmapped, indexed by level count) or creates one through
`0x004c68e0`'s format fallbacks, converts the bits (Pixtrans.cpp
`0x004d1d20`), measures alpha (`0x004d24d0`), builds the mips through
slot 15 and appends render states 0x29/0x1b (+0x13/0x14 address modes
when the format has alpha) through an inline append helper.

Everything but the non-mip format fallback chain lines up. Retail's
chains show that each case had its own list: where a case cross-jumps
into another's call, it keeps its own `lea` of the list and joins at
the push (the mip chain's 555 case: `lea eax` at `0x004c6efb`, then
`jmp 0x004c6e51`, the 4444 case's `push eax`), and the shared
tail is scheduled `lea; push; lea; push; push`. One function-scope
`formats` array gives a join one instruction earlier and `lea; lea;
push; push; push`. With a list per case (`int formats[] = {mapFormat,
1555, 555, 565, 0};`; stores or an aggregate initializer compile alike)
the mip chain is retail's instruction for instruction; the score moved
from 518 to 455 of 2033 strict bytes only because the non-mip chain is
now 3 bytes longer than retail's and shifts everything after it (2036
compiled, was 2028; aligned instructions 555 -> 557 of 579). The
behaviour is unchanged (emu case `texture_create_surface`, 1600 runs at
fpcw 0x27f and 0x7f, 0 mismatches).

What is left: in the non-mip chain VC6 keeps the 4444 case whole and
jumps the 555 case (full tail) and the 565 case (from `mov ecx, ebp`)
into it; retail keeps the 565 case whole, jumps 1555 (full) and 4444
(from `mov ecx, ebp`) into it, and leaves 8 and 555 whole: the mirror
image, as if VC6 walked the cases in reverse order. Cross-jumping runs
before scheduling: a case that jumps into another keeps only its stores
and its `lea`, and the stores sink past the pushes only in cases left
whole. Forms tried with a list per case (2026-12-07), all keeping VC6's
choice unless noted: aggregate initializers; the first entry as the
literal or `mapFormat`; `== 0` tests; the device call in an `else {}`
block; explicit nested `else { if ... }` braces in one or both chains;
`goto created` after each case instead of `else if`; the `failed:`
label inside the 565 case's failure block; `switch` in either case order
(a compare tree, 478-510); and dummy functions with 0-12 branches placed
before CreateSurface (flat, so not a unit-context effect). `return 0` in
the non-mip cases does make VC6 keep the 565 case and join 4444 and
1555 exactly as retail, but it also joins 8 and 555 and gives each case
its own epilogue (`jne`, no `xor eax, eax`) where retail jumps to the
shared `failed` block: 569 strict bytes, 2004 compiled, not retail's
code. The same in the device arm, or in the mip chain, is worse (481,
490).
Earlier forms (shared array): if/else, nested negated ifs, switch,
goto-to-label, return/goto mixes, aggregate initializers and an inline
helper all kept VC6's order.

`tools/reference_diff.py` reads the DDSCAPS values 0x401008 and 0x401808
(the mipmapped caps) as `.text` addresses; they are flags, not pointers.

### Clone

Slot 6, `0x004c71c0`, near miss: 333 of 600 bytes strict, 590 compiled.
PCTexMap.cpp tags it `//! nonmatching`. The
[functional build review](TEXTURE_CLONE.md#functional-build-review) covers
both allocation cleanup states, the deleting-destructor providers and
native copy, colour-key and failure boundary tests.

The copy: it makes a `ManagedTexture` (RTTI `ManagedTexture :
PCTextureMap`, 0xbc bytes, registered with the source's +0x90
ManagedTextureGroup) when TextureMap+0x68 bit 0 is set, else a
PCTextureMap. It fills the copy through slot 4 and copies the colour key
through slot 18.

Everything lines up except that VC6 here keeps the constant 1 in ebp and
the copy in ebx (retail: ebx and ebp), which also moves the 8-bit key
expansion's scratch registers. The shape that gets this close: the
cached flag normalised to 0/1 (`(mapFlags & 1) != 0`, stored in the
slot the `new` temporary reuses), the manager in a local before each
`new`, the copy assigned directly (a separate ManagedTexture local
assigns ebp before the registration call; retail after), the two
caps-derived flags as separate `if`s, and the ManagedTexture `new`
first (its EH state is 0). `int cached = mapFlags & 1` keeps the
store but not the constant register; `if (mapFlags & 1)` keeps the
register but tests the byte in place.
A bool/char `cached` gets retail's ebx/ebp split (the byte `and al, bl`
needs a byte register) but takes its own byte slot and grows the frame;
unsigned/long/ternary/!! forms, separate copy locals, a single return,
1..33 dead locals and moving Clone within the TU leave it unchanged.

The 8-bit colour key (2026-11, all 333/600 strict): the key in an
unsigned int, int, unsigned long or const local (initialised or
assigned), built in two or three statements, through template inline
helpers returning unsigned or int (one expression, two steps, a named
result), a by-value three-byte helper, and the index in a local. VC6
canonicalises all of them; retail's `mov eax, edx` before the push and
the late vtable load do not appear.

### Upload

Slot 9, exact (385 bytes): BltFast down the mip chain, halving the
rectangle per level (the caller's rectangle only when the display's
PartialTextureBlt probe passed, Display+0x5bc > 0, else the whole
texture), then the colour key. Mode 0 or below -1 with a passed probe has
the device Load it instead; every caller passes 1 or -1. The null
test is on the two surface fields before the locals are taken, and the
level loop is `while (1)` with the two size tests as separate `break`s:
a `while (a && b)` condition is rotated to the bottom, retail re-runs it
at the top of every pass. The next-level surfaces live in the dead
parameter slots. PCTexMap.cpp tags it `//! codegen`.

### FindMipLevel

`0x004c83a0`, exact. It finds the mip level of a given width through
GetAttachedSurface (method 12), reporting errors other than `0x887600ff`
(line 2034). Retail keeps the attached surface in the dead `width`
parameter's stack slot: a separate `next` local reproduces that, since
VC6 packs it into the slot. PCTexMap.cpp tags it `//! codegen`.

### WriteLevel

`0x004c8550`, exact; the level dump: the first free `C:\temp\<name><nnn>.bmp`
(8-bit, through bmpfile.cpp's `0x004245f0` and `0x00424380`) or `.tga`
(converted to 32-bit by Pixtrans `0x004d1d20` into a `DebugMalloc`
buffer, lines 2149/2154, and written by Tgafile.cpp's `0x005127f0`).
`name` defaults to "tex". The 8-bit branch reads the description
through a `const` reference: that alone makes VC6 load the height
before the width in the `.tga` branch's buffer size, as retail does
(no operand order, cast or bracketing of the product itself does).
PCTexMap.cpp tags it `//! codegen`.

### ReportDirectDrawError

`0x004c86e0` (3508 bytes including its jump tables), exact; the DirectDraw
error reporter: a switch over 110 results that `sprintf`s the `DDERR_*`
name (or "Unknown Error") into a 256-byte local nothing reads; `file`
and `line` are unused. The cases are written in retail's body order,
which is also the reverse order of the strings at
`0x00570b70..0x005714f3`. The output was presumably compiled out;
PCTexMap.cpp tags it `//! retail-quirk`.

Each case is written as the name its string spells, and all 110 values
agree with the Windows 10 SDK's ddraw.h. VC98's DirectX 5 DDRAW.H has
107 of them, with the same values; it lacks DDERR_OVERLAPPINGRECTS,
DDERR_INVALIDSTREAM and DDERR_EXPIRED, which `src/sdk/SdkCompat.h` marks
DirectX 6 (inference: the DirectX 7 documentation does not list them
among the codes new in DirectX 7.0). The switch has every name of VC98's
header and none of the nine others the Windows 10 header defines. The
unit does not include DDRAW.H: the names come from SdkCompat.h's ddraw.h
group, and DDERR_NOTFOUND, DDERR_OUTOFVIDEOMEMORY and
DDERR_WASSTILLDRAWING from `D3DConstants.h`.
