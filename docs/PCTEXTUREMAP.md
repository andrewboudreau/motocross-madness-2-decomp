# PCTextureMap

RTTI: `PCTextureMap : TextureMap : BaseObject` (vtable `0x00555fec`).
`TextureMap`'s vtable (`0x00558354`) leaves slots 4–20 pure (`_purecall`);
PCTextureMap overrides 18 slots. Its code sits among `PCTexMap.cpp`'s
literals; TextureMap's sits among `Texmap.cpp`'s. Canonical source:
`src/krusty2/PCTextureMap.h` / `PCTexMap.cpp`. Names are
provisional.

The texture wraps two DirectDraw 7 surfaces (`IDirectDrawSurface7`,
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
[PCTEXTUREMAP.md](#source-form-and-access-order).
Compiled behind 0..63 prepended
typedefs, the three have the same code at every count, so their differences
are not a declaration-count effect (docs/compiler/OPERAND_ORDER.md section 2).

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
[functional build review](#functional-build-review-2)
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
Not taken (2026-12-19, tools/mutation_search.py `tail` kind and a sweep
of `return 0` against `goto failed`): `return 0` in the 4444 case alone
gives 505 of 2056 strict (census 0.952 -> 0.970), in the 555 case alone
509. Neither is retail's code: the case gets its own epilogue
(`jne; pop ...; ret`), which retail has in no case, and the gain is a
cross-jump removed, not the right one made. All 2048 combinations over
the six non-mip `goto failed`s, the palette one and the four after the
chains peak at 1797 of 2033 (1555 and 565 returning): the 1555 and 8
cases are then retail's, but 4444 stays whole and 565 has an epilogue
where retail has `je failed`. A 200-variant search over every kind
combined with the tail adds nothing. The non-mip chain written as nested
negated ifs with a list per case is 504 at 2080 bytes.
Earlier forms (shared array): if/else, nested negated ifs, switch,
goto-to-label, return/goto mixes, aggregate initializers and an inline
helper all kept VC6's order.
Found but not applied (2026-12-19, [CROSS_JUMP](compiler/CROSS_JUMP.md#the-rule)):
ending the non-mip chain with `goto created;` and putting `created:` on the
`if (shared)` test that follows gives 2033 of 2033. VC6 then treats the
chain as meeting an explicit jump and keeps the last (565) case's copy, as
retail does. It is the only one of fifteen measured forms that does
(`goto created` after every case or only in the device arm: 455; success as
`if (call) goto created;`: 639; `return 0`: 569; the chain in an inline
helper: 339). But the jump goes to the next statement and the label exists
only for it, the no-op form the [match contract](MATCHING.md#match-contract)
rules out unless a person plausibly wrote it, so CreateSurface stays a
near miss.

`tools/reference_diff.py` reads the DDSCAPS values 0x401008 and 0x401808
(the mipmapped caps) as `.text` addresses; they are flags, not pointers.

2026-12-20: the [CROSS_JUMP](compiler/CROSS_JUMP.md) form (the non-mip chain
ending in `goto created;`) stays recorded, not applied.
`tools/decl_shift_scan.py` gives 455 at every k = 0..63, so the mirrored
merges are no declaration-count effect; `tools/shift_score.py` 0.924.

### Clone

Slot 6, `0x004c71c0`, near miss: 333 of 600 bytes strict, 590 compiled.
PCTexMap.cpp tags it `//! nonmatching`. The
[functional build review](#functional-build-review) covers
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

2026-12-20: `tools/decl_shift_scan.py` 333 at every k = 0..63;
`tools/register_web.py --all-r` finds web swaps on every scratch register
(`this` in ecx where retail has edx), the spill allocation the reason quotes;
`tools/shift_score.py` 0.737. Stays R.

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

## PCTextureMap texture cloning

`PCTextureMap::Clone` is in [PCTexMap.cpp](../src/krusty2/PCTexMap.cpp) (retail `PCTexMap.cpp`) after
`CreateSurface`, in retail order, tagged `//! nonmatching`. The
behaviour test links a validation unit named `PCTexMap.cpp` holding only this
definition, and checks its body, cleanup/handler code and FuncInfo/unwind map
against the canonical unit's.

### Retail identity and complete extent

The pinned retail image has primary PCTextureMap vtable `0x00555fec`, object
offset zero, with slot 6 pointing to `0x004c71c0`. The complete body is **600
bytes**, through its only `RET` at `0x004c7417`. Eight following NOPs precede
`RestoreTextureSurface` at `0x004c7420`. All internal branch targets resolve
to decoded instructions within the complete extent.

The two allocation EH states use FuncInfo `0x005629b0` and unwind map
`0x005629d0`. Their separate cleanup functions are `0x0054cd00/26` and
`0x0054cd1a/26`, carrying allocation lines 976 and 986 respectively. The
complete handler is `0x0054cd34/10`. The native test validates these records,
six main direct call sites, two cleanup calls and the handler's CRT tail
jump, plus all six indirect call sites. The latter are surface Lock and
Unlock, texture CreateSurface, two ApplyColorKey sites and deleting slot 0.

Authentic VC6 SP3 emits **590 bytes**, with **333 matching positions** against
the full 600-byte retail body. Neither the extent nor the matching score is
changed to hide the nonmatch. The unchanged source retains the original
candidate's register-allocation differences.

### Dependency and ownership evidence

The current source build already supplies all six direct game dependencies.
The private `work/texture-clone26/provider-proof.json` verifies complete bytes
and resolved relocations in actual `build-ure841up` objects:

| Provider | Retail VA | Full bytes |
| --- | --- | ---: |
| Debug allocation operator new | `0x004a3010` | 70 |
| Debug placement delete | `0x004a3060` | 96 |
| PCTextureMap constructor | `0x004c5f00` | 46 |
| ManagedTexture constructor | `0x00510500` | 123 |
| ManagedTextureGroup::AddTexture | `0x0050c6c0` | 145 |
| PixelFormatBytesPerPixel | `0x00511970` | 78 |

Failure deletion also has existing complete strict providers. The primary
tables point to PCTextureMap's scalar deleting wrapper `0x004c5f30/30` and
ManagedTexture's `0x00510580/30`. Their direct destructor calls resolve to
`0x004c5f50/227` and `0x005105a0/110`, and plain delete to `0x004a30c0/96`.
The focused test recompiles both canonical class files, checks the complete
constructors/destructors/wrappers, and checks the vtable relocations through
VC6's generated vector-deleting weak external to the scalar fallback.
These are ordinary compiler-generated references, without source aliases.

ApplyColorKey is an existing strict `0x004c81d0/457` provider. CreateSurface
has the separately [reviewed nonexact provider](#creating-texture-surfaces).
The native Clone fixture scripts these virtual boundaries and deletion; it
does not execute the real constructor, container registration, allocator or
destructor chains. Provider byte proof and scripted behavior proof are
separate evidence. The existing `LpGame` storage and standard CRT EH
support complete the candidate's imports.

### Functional build review

The source build first admitted this standalone candidate as
`reviewed-nonexact`. Before the game linked, real build `build-hcm18cpo`
compiled 215/215 translation units and reduced unresolved names from 387 to 386
against `build-jkbvgguc`: only Clone was removed, with no new missing names.

`tests/test_texture_clone_behavior.py` compiles the actual standalone candidate
at `/O2` and the private fixture at `/Od`. The fixture compares it against the
complete hash-pinned retail body and both retail allocation cleanup functions.
Only independently decoded direct dependency sites are redirected; virtual
calls use scripted receiver tables. Retail mapping and redirection exist only
in this private validation executable.

The test passes **135,464 scenarios**. It compares returned identity, completion
or exception, access-violation address and operation, all modeled object and
buffer bytes, allocation/registration/deletion state, and ordered callback
arguments with a complete state snapshot at each boundary. Descriptor storage
is checked as 124 initialized bytes. Diagnostic filenames are checked against
the expected retail/source basenames before normalization; allocation line
numbers remain observable.

Coverage includes:

- Cached and ordinary allocation, distinct manager/group identities, absent
  source surfaces, null allocation and constructor exceptions through both EH
  cleanup states.
- Lock/CreateSurface/Unlock status combinations, ignored ApplyColorKey return
  values, null dependencies, and exceptions at every reached callback. A
  CreateSurface exception preserves the observed outstanding allocation and
  locked surface; the fixture does not invent failure cleanup.
- All 65,536 packed keys for each of 555 and 565, all 256 palette keys,
  caps-derived flags, valid and unknown formats, signed pitches including
  integer extremes, and width/height/minimum arguments including zero,
  negative and extreme values passed to the scripted creation boundary.
- Callback changes to the global game, manager/group, surface, dimensions,
  format, palette/key flags and destination vtable. Distinct receiver and
  payload identities expose cached arguments versus subsequent reloads.
  Deliberate allocator/source alias cases are bounded fault probes, not a
  claim that ordinary allocation returns an existing live object.

Independent assertions check allocation size and diagnostic line, selected
manager and group registration, every CreateSurface argument, source payload,
success return identity, failed-copy deletion and constructor-unwind behavior.
An arithmetic color-key oracle checks the full packed-key sweep and palette
RGB ordering. PixelFormatBytesPerPixel executes a validation-only renamed
extraction of the complete current canonical C++ body; its full 78 emitted
bytes and relocations must remain strict before execution.

The finite script does not establish DirectDraw driver behavior, actual
allocator/container/refcount lifecycle integration, pixel conversion or a
working source-built capture path. Negative dimensions are forwarded to a
scripted callee; this does not validate those inputs through real surface
creation. Palette indices stay within their 256-entry storage. Other than
the strict pixel-size helper, dependencies remain scripted boundaries.

### Reproduction

```powershell
$env:PYTHONPATH = '.'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_texture_clone_behavior.py -v
```

Before admission, `build-ure841up` reported Clone unresolved from CacheTexture,
ManagedTexture and PCTextureMap: one unique missing name in three translation
units. The final link delta and exact input hashes are recorded in
`work/game-build/round26-link-evidence.json`.

## Texture rectangle copying

`PCTextureMap::CopyRectTo` is in [PCTexMap.cpp](../src/krusty2/PCTexMap.cpp) (retail `PCTexMap.cpp`) after
`BlitTo` `0x004c7b00`, in retail order, tagged `//! nonmatching`.

### Extent, ABI and dependencies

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

### Preserved pixel and failure behavior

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

### Source form and access order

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

2026-12-20 (census 0.861): retail's 8-bit column loop reads the source byte at
`line + (left - to) + pixel` (`line` spilled to [esp + 0x18], edi = `left -
to`), both formed after the guard. `from[column - left]` with no `line` local,
which leaves that invariant to the loop's preheader, gives 262/187 against
402/199 (738 bytes). `tools/decl_shift_scan.py` 402 at every k;
`tools/shift_score.py` 0.879 (+0.018, 19 of 20 jumps), the largest shift gain
in this group, still far from exact.

### Functional build review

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

## Creating texture surfaces

`PCTextureMap::CreateSurface` is in [PCTexMap.cpp](../src/krusty2/PCTexMap.cpp) (retail `PCTexMap.cpp`) after
`CreateSystemSurface` `0x004c68e0`, in retail order, tagged
`//! nonmatching`, with its source-level render-state append helper. The
behaviour test links a validation unit holding the two. The provider is required
by PCTextureMap, ManagedTexture and CacheTexture vtables and by the menu screen
capture path. The test independently verifies primary vtable `0x00555fec`,
object offset zero and slot 4's target `0x004c69c0`. The semantic method name
and original translation-unit ownership remain provisional.

### Complete extent and source preservation

The retail body is **2,033 bytes**, `0x004c69c0..0x004c71b1`. Its four
`ret 0x44` instructions are at `0x004c6d47`, `0x004c7093`, `0x004c70ed` and
`0x004c71ae`. Fifteen NOP bytes precede Clone at `0x004c71c0`. The old
2,031-byte extent stopped inside the last return instruction; it was not a
complete function. The test decodes every instruction and validates all direct
branch destinations before comparing the complete extent.

VC6 SP3 `/O2` emits **2,036 bytes**, with **455 matching positions** against
that complete retail body (2,028 and 518 before each fallback case got its own
format list on 2026-12-07; see [PCTEXTUREMAP.md](#createsurface)
for why the positional count fell while the instruction alignment rose). The
validation unit and the canonical unit emit identical full bodies and
relocation roles. No source algorithm has changed,
and no function extent has been shortened. There is no local EH registration,
cleanup funclet, CRT initializer or additional public function in this object.

### Functional build review

The functional build first admitted this standalone source as
`reviewed-nonexact`. Before the game linked, fresh build `build-8xuilhwf`
compiled **214/214** source units and reduced unresolved names from **405 to
404** against `build-_oyof5cf`: only `PCTextureMap::CreateSurface` was removed,
with no new missing names. The paired data provider supplies the debug flag this
body references. The isolated comparison is recorded in
`work/game-build/texture-create-link-delta.json`.

The function records dimensions, palettes and requested format, applies an
optional format choice, and prepares either a single surface or mip chain.
It can reuse shared 555/565 surfaces, attach a palette, convert input pixels,
compute average colour, generate mip levels and append alpha/render states.
The non-mip path tries the evidenced format fallbacks or calls DirectDraw
for other formats; the mip path has no general DirectDraw fallback. Invalid
formats can therefore reach a null surface rather than an invented fallback.

Existing surfaces skip creation and palette setup. Shared reuse takes one
reference for the texture and another when the shared entry is assigned.
Conversion and average-colour return values have their observed distinct uses;
conversion's return is ignored, average colour is stored. DumpLevel and
ApplyColorKey return values are ignored. Creation, palette, caps, lock,
unlock and mip-generation failure rules are retained. No local release or
unlock cleanup is added on failure or exception. For example, an exception
from conversion leaves the scripted surface locked.

`tests/test_texture_surface_create_behavior.py` passes **12,226 native
scenarios**, executing the complete hash-pinned retail body and the actual
separately compiled candidate. The fixture uses `/Od`, while the candidate
and three source-format helpers use `/O2`. It checks all **20 direct call
sites** and **12 indirect dispatch sites**. Only audited direct calls in the
private reference mapping are redirected; source-built production contains
neither retail code nor fixture dispatch.

Three complete format-helper bodies are generated at test time directly from
current canonical `Tgafile.cpp`, with only their test names changed. Their
full emitted extents must match retail strictly: bytes per pixel **78 bytes**,
pixel-format descriptor **266 bytes**, and alpha-format predicate **30 bytes**.
This is validation-only source extraction, not a second production definition
or an original-TU claim. Their actual results are used by both executions.

The comparison records return/exception/fault results, complete tracked object
and buffer bytes, shared-array contents, reference and lock counts, ordered
arguments and state at every scripted boundary. Independent assertions cover:

- Complete 124-byte descriptors, pixel-format contents, capability flags,
  ordered format fallbacks, mip counts, shared assignments and AddRef counts.
- Conversion source payload and all arguments, including signed destination
  pitch division, dimensions, source stride, formats, palette, alpha threshold
  and colour key. The resulting scripted payload and average-colour store are
  checked independently.
- Alpha fallback to colour key and exact appended render-state pairs, including
  address-mode values. Bounded initial pair counts also expose overlapping
  field writes in the fixture's extended backing storage.
- Positive/zero/negative helper results, output writes on failure, null or
  unwritten output pointers, surface aliases, and ignored return values.
- Replacement game/display/manager/surface pointers and shared entries at
  callback boundaries; exceptions at every boundary in representative paths;
  actual null-pointer and integer-division faults.

Mip scenarios use **positive minimum sizes** and dimensions chosen to finish
within the existing ten-entry shared arrays (tested widths/heights through
128). A nonpositive minimum can make the retail loop run indefinitely and is
outside this finite contract. COM surfaces, scratch growth, system-surface
creation, conversion, average colour, mip building, colour-key application
and dumping are scripted. The conversion payload checks call arguments and
state effects, **not pixel-conversion correctness**. This test does not create
DirectDraw surfaces, exercise drivers, prove arbitrary malformed-input safety,
or establish integrated texture rendering or menu capture.

All game helper functions already have canonical providers. The actual objects from
`build-_oyof5cf` are strict for the eight direct helpers: the three format
helpers above, GrowSecondScratchBuffer **88 bytes**, CreateSystemSurface
**212**, DumpLevel **101**, ConvertPixels **1,964**, and AverageColor **987**.
The two virtual game dependencies are also strict: BuildMipLevels **402** and
ApplyColorKey **457**. The TrackGame pointer and both shared-surface arrays
have existing storage providers. These are separate whole-body byte checks;
the larger helpers are not executed by this scripted fixture.
See `work/game-build/texture-create-provider-proof.json`.

`src/krusty2/PCTexMap.cpp` defines `g_DebugDumpTextureLevels`, an ordinary
mutable `int`, ahead of its code. Its four retail bytes at `0x00689968` lie
beyond raw data in the writable `.data` section's virtual tail and are zeroed
by the PE loader. The sole encoded address occurrence across file-backed
sections is operand `0x004c7097` of the full-DWORD load at `0x004c7096`. No
other direct address reference was located; this does not exclude possible
indirect writes. The definition preserves the nonzero dump branch and does
not replace it with constant false.

The unit is provisional. The word lies after PCRenderTarget.obj's `.bss`
(`s_screenshotIndex`, `0x0068995c`) and before AxisSettle.obj's
(`0x00689970`..). Of the units linked between those two (PCTexMap.cpp,
PCVideoCard.cpp, PeakHold.cpp), only PCTexMap.cpp uses it, and it alone
reads the word before it, `g_DebugCountTextureMemory` (`0x00689964`), which
the unit defines too. Until W4 U5 the switch was defined in a file of its own,
`TextureSurfaceState.cpp`, and the word in GraphicsState.cpp. In the unit's
object the two are the only `.bss` (eight bytes); no code section changed
when they moved in.
`tests/test_graphics_state.py` verifies the full value, extent, section flags,
loader-zero range and DWORD reference.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_texture_surface_create_behavior.py -v
```
