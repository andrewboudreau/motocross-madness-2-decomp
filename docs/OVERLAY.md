# overlay.cpp, and the end of Camera.cpp

## overlay.cpp

`src/krusty2/overlay.cpp` and `OverlayIconService.h`, with the class in
`Overlay.h`. Evidence: the overlay.cpp `__FILE__` xref at `0x004b60a2` (line
107) and the Overlay vtable at `0x00555a28`. Two header literals also fall
inside the range: OverlayIconService.h at `0x004b605d` (line 90, an inline
allocation) and ContainerList.h at `0x004b6ab0` (line 59, its inlined Init).

Extent: `0x004b5e20..0x004b6b20`; Palette8.cpp follows at `0x004b6b30`.
OptionProcs.cpp runs to `0x004b5a5d`: the ConfirmRestoreDlg and
OptControlsDlg vtables point there. `0x004b5a60` and `0x004b5d00` are math
helpers with about 20 callers each and no strings, and they are not
attributed. Overlay's COL follows their constant at `0x00555a20`, so
overlay.cpp cannot be ruled out for them.

Exact: 10 calibration cases. These are the Overlay constructor, the
destructor and its deleting wrapper, the setup `0x004b5f50`, slot 14
(draw), the quad layout and clip `0x004b6380`, the colour-key texel copy
`0x004b6880`, and OverlayIconService's constructor and destructors. Retail
calls the OverlayIconService constructor out of line from this unit (the
destructor `0x004b6b10` and its deleting wrapper `0x004b6af0` follow
overlay.cpp's code too); whether it belongs to overlay.cpp or to a file of its
own is not established, nor is the element type of its list (4 bytes).

Source forms needed:
- The constructor clears +0xf8 with `memset`.
- The destructor tests `int count = Release(); if (count == 0)`.
- The setup reads the render target directly ([Attach](#attach)).
- The texel copy walks the rows with `s++`/`d++` pointers.

Overlay.h changes:
- `0x004b6710` returns int, so TrackOverlay.bindings.json now uses its new
  mangled name.
- +0x34 is a TextureMap and +0x3c an OverlayIconService.
- `0x004b6880` takes its colour as `unsigned short`: ChatOverlay `0x0051e910`
  builds the 4444 grey in 16-bit registers and pushes it unextended.

### Tick

Slot 10. It only calls GameObject's Tick, but retail gives Overlay an
override of its own. Retail's copy of this body was folded (/OPT:ICF) into
the identical 13-byte `0x00499ae0` in krustyui.cpp's code, so its place in
overlay.cpp is not known. overlay.cpp defines it after the destructor, as
the class declares it, and tags it `//! retail-quirk`.

### Attach

The setup `0x004b5f50`, exact. It reads the pixel format through
`((RenderTarget*)renderContext)->surfacePixelFormat` directly; through the
`Target()` accessor VC6 allocates the registers differently. overlay.cpp
tags it `//! codegen`.

### RestoreRect

`0x004b6710`, near miss: strict 105 of 365 bytes, 86 of 133 instructions
aligned, equal size (re-measured 2026-12-07), in retail order in
overlay.cpp and tagged `//! nonmatching`. Its instructions are the same, but
the registers are allocated differently. The rectangle is read through a
volatile view for retail's access order; the diagnosis and the forms tried
are in [OVERLAY.md](#complete-target-and-access-order-repair).
Not taken (2026-12-07): the mutation sweep's four edits (census score
0.475 -> 0.607, strict 105 -> 63; with frame slots and registers masked 36
instructions differ either way). Retail compares `cmp edi, [eax+0x14]`
(`width == overlayTexture->textureWidth`), stores `whole = 0` after the
byte count's call and steps the source before the destination, all as
the source has them; an `int right` local gives retail's 0x18 frame only
by spilling the width, where retail spills the byte count (`[esp+0x10]`
+0x4c, reloaded +0x111).

2026-12-20 (census 0.475, shift-normalised 0.392): the slot and register
difference (byte count in a slot, rows counted in eax) has no merged tail.
The loop-close scan (a `jcc` out of a loop then a `jmp` back, PlaceNear's
do-while shape) finds retail's loop bottoms in ours (1 each), and the
countdown loops are recorded above (105/26). It stays.

## Function names

Names given from each function's behaviour (string literals, D3D/DirectDraw
method slots and arguments, callers); the address-derived names they
replace are in Git history. Tier 3 unless the entry says otherwise.

- `0x004b6380` `LayOutQuad`

## Overlay rectangle restoration

`Overlay::RestoreRect` copies a rectangle from the texture at receiver `+0x30`
into the texture at `+0x2c`. Stats and chat HUD drawing use it before redrawing
content. It sits in [overlay.cpp](../src/krusty2/overlay.cpp) (retail
`overlay.cpp`) between `0x004b6380` and `0x004b6880`, not exact; its tests link
a validation unit holding only this definition. Semantic field names are not
established by this implementation.

### Complete target and access-order repair

The complete retail body begins at `0x004b6710` and ends at `0x004b687c`,
**365 bytes**, including both `RET 4` instructions at `0x004b686e` and
`0x004b687a`. Three following NOPs precede the next entry at `0x004b6880`.
The prior 361-byte note omitted the complete final return. The retained test
checks every decoded instruction, internal branch destination, both returns,
three direct calls and four indirect calls. This body has no SEH registration
or unwind cleanup.

The old candidate emitted **350 bytes with 63 matching resolved positions**
against the complete 365-byte target. Its initial rectangle reads were top,
left, bottom, right. Retail reads left, top, right, bottom. This is observable:
a rectangle pointer of 1 faults reading address 1 in retail and address 5 in
the old candidate. With only left and top readable, the private old control
faults four bytes beyond the retail fault address.

The candidate reads the rectangle through one volatile view: left, top,
right (forming the width), then bottom (forming the height), matching the
retail arithmetic order, and the later top and left rereads after the lock
callbacks go through the same view. The qualification is an **explicit
reconstructed access-order model**, not proof that the original rectangle type
was volatile. An ordinary-local control with the same statements but no
volatile qualifier emits a 350-byte body with 58 matching positions that reads
right first (pointer 1 faults at address 9).

The candidate emits **365 bytes with 105 matching resolved positions**. The
earlier form (all four reads into locals before computing height and width,
later rereads through the plain pointer) emitted 365 bytes with 77. Remaining
differences are register allocation: retail does not keep the rectangle
pointer in a register (it rereads the argument slot), holds the destination
bits in `ebp` and spills the copy size, using a `0x18` frame against the
candidate's `0x14`. Ruled out without gain: plain-pointer reads in either
order (58), width/height directly from `rect` (58), countdown `for`/`while
(height-- > 0)` loops (105/26), separate `from`/`to` loop pointers (14),
`whole = width == textureWidth` (aligned 95/133 instructions but 348 bytes),
and assigning `whole = 0` before the size (97).
2026-11-29 (far14): the 4-byte frame difference is the rectangle
argument's slot. Retail reads the four fields through a scratch register
before the saves, then rereads the pointer from its argument slot
(`[esp+0x2c]`, `[esp+0x30]`) for top and left, so it has six locals:
bytes 0x10, sourcePitch 0x14, whole 0x18 (later the row offset), pitch
0x1c, this 0x20 and height 0x24. Here `view` lives in edi and the dead
argument slot homes sourcePitch. The later top and left rereads through
the plain `rect` give 53 (the copy is propagated into edi either way);
only the top reread through `rect` gives 106, a one-byte change of no
substance.
Equal extent does not make it byte-exact. Its complete function bytes and
relocations are tested; no extent trimming, helper replacement, special
compiler options or assembly is used. The standalone object has only two
nondebug sections: `.drectve` 40 bytes and `.text` 368 bytes, the latter including
alignment padding. It has one public function, three relocations to the
existing `PixelFormatBytesPerPixel`, and no data or CRT initializer. There is
no other aggregate body to duplicate or alter.

### Identity, callers and real helper boundary

Raw COL/type-descriptor names and primary table offsets are checked for
`Overlay` (`0x555a28`), `StatsOverlay` (`0x558680`), `ChatOverlay` (`0x558854`)
and `PCTextureMap` (`0x555fec`). The parsed base relations place Overlay at
primary offset zero in the two HUD classes, and TextureMap at primary offset
zero in PCTextureMap. This supports the receiver boundary; it does not prove
all provisional field names or that every TextureMap instance has this backend.

Four complete strict bodies supply independent producer evidence:

| Body | Retail VA | Bytes |
| --- | --- | ---: |
| PCTextureMap constructor | `0x4c5f00` | 46 |
| Overlay constructor | `0x4b5e20` | 120 |
| Overlay::Attach | `0x4b5f50` | 583 |
| StatsOverlay::LoadPanel | `0x5194b0` | 976 |

The constructors write their respective primary vptrs. Overlay initializes
its two texture fields; Attach stores its supplied TextureMap pointer at
`+0x2c`. LoadPanel stores the `TerrainLoadTexture` result at `+0x30`, invokes
that texture's slot 6, then stores the returned clone at `+0x2c`. The test
checks the actual call/store instructions as well as the complete bodies.
These methods are compiled and compared, not executed by the native fixture.

Seven complete strict TrackOverlay functions contain eight direct calls to
`0x4b6710`: StatsOverlay DrawViewModePanel (`0x51a302`), DrawRacePanel
(`0x51a8dc`), DrawTagStandings (`0x51ad4e`), and ChatOverlay RenderPre3D
(`0x51e2a0`), RedrawChat (`0x51de23`), RedrawNameLine (`0x51e84a`) and
RedrawNameTags (`0x51e949`, `0x51e971`). Both the complete caller comparisons
and their COFF relocation destinations are checked. The fixture does not
execute those complete HUD callers.

The native fixture executes unchanged readable source for:

| Helper | Retail VA | Bytes |
| --- | --- | ---: |
| PCTextureMap::LockSurface | `0x4c79e0` | 99 |
| PCTextureMap::UnlockSurface | `0x4c7a50` | 25 |
| PixelFormatBytesPerPixel | `0x511970` | 78 |

Each extracted helper is independently strict against retail and identical to
its canonical source object in complete bytes and relocations. Raw
PCTextureMap slots 13 and 14 identify the two texture helpers. Native layout
checks use actual headers: Overlay `0x11c`, PCTextureMap `0x80`, rectangle 16,
surface descriptor 124, the observed texture fields and four-byte Overlay
member-function pointer representation.

For differential execution, both paths invoke the same actual source texture
helpers through typed validation-only method wrappers. Only the reference's
three verified direct PixelFormat calls are redirected to the same source
helper. Each patch checks the original E8 opcode and target first. This is a
shared strict-helper comparison, not an untouched retail helper graph. The
surface Lock/Unlock backend is scripted; the copies are the actual VC6-emitted
`memcpy` sequences, without a replacement copier.

### Finite native validation

`tests/test_overlay_restore_rect.py` compiles the production sample with
ordinary VC6 `/O2` and **no extra project include directories**, then compares
its complete object to the actual game build command. The fixture uses `/Od`;
all candidate/helper code retains the normal production profile. Retail is
private, hash-pinned and mapped only in the validation executable.

The test requires **17 strict comparisons and 12,970 native scenarios**:

| Cases | Coverage |
| ---: | --- |
| 12,800 | Eight formats (8, 555, 565, 888, 1555, 4444, 8888, unsupported 0), texture widths 1–8, both copy branches, each pitch in -33/-17/0/17/33, heights 0–3; left/top vary -1–1 |
| 32 | Both branches, every source/destination failed-HRESULT and successful-null-output mask |
| 2 | Shared source/destination buffer base, including row-offset overlap from different pitches |
| 72 | Source-read or destination-write guard fault after 0–17 accessible bytes, both branches |
| 44 | Eleven mutations at each of four reached COM boundaries |
| 4 | Scripted exception at each reached COM boundary |
| 12 | Row branch heights -3 through 0 with unlock status 0, 1 or failing HRESULT `0x80004005` |
| 1 | Rectangle pointer 1, requiring the exact read fault and no callbacks |
| 3 | Only the first 4, 8 or 12 rectangle bytes accessible |

Ordinary cases require normal completion independently of the differential
comparison. A bytewise oracle checks every destination byte and unchanged
source bytes for separate buffers. It preserves the observed row-branch
initial offset based on **source pitch for both buffers**; the whole-width
branch instead applies each buffer's own pitch to top and copies one
contiguous block. No corrective graphics interpretation is substituted.

Both texture locks happen even if the first fails. Independent failure oracles
require return zero, no unlocks, and the expected held-lock counters, including
the successfully acquired other surface. Incoming descriptors must contain
size 124 and otherwise zero bytes, matching the actual helper. Scripted
Lock writes its outputs even when returning the failing HRESULT, but the
actual helper ignores those outputs on failure. Successful-null-output cases
are intentional finite backend contracts, not claims about a real driver.

Mutation cases alter rectangle coordinates, texture pointers, surface owners,
format, returned pitch/pointer or a returned null pointer. Every requested
boundary must be reached. Some writes at unlock have no later observable
consumer; they are not claimed to alter the result. Independent ownership
oracles verify that field reloads can reroute both unlocks to one surface.
Those deliberately inconsistent backend states can produce negative held
counters; they model observation of the supplied script, not valid DirectDraw
resource management. Exceptions and copy faults must retain the observed
partial state and held resources; this body performs no unwinding unlock.

Comparisons include the entire prepared receiver and texture storage, both
pixel/guard buffers, rectangle, surface counters, ordered callback arguments,
all 124 incoming/output descriptor bytes, snapshots before/after callbacks,
return/completion and access-fault kind/address. Guard cases independently
check the exact page fault and no unlock. Their independent copy-prefix oracle
checks the accessible prefix only: completed DWORDs and unchanged remaining
accessible bytes. Differential snapshots compare the complete prepared
destination storage as well.

The current harness also runs the ordinary-local negative-control object. It
must pass the preceding 12,966 cases and then exit at the explicit pointer-1
oracle with retail read AV1 versus candidate read AV9. It does not reach the
last three partial-rectangle cases. The earlier private smaller harness's
partial-rectangle failure is separate evidence, not a claim that it exercised
the expanded matrix.

Objects and surfaces are prepared raw storage; constructors, texture lifetime,
real COM interfaces, graphics memory, asynchronous callbacks and complete HUD
rendering are outside this test. The two overlap cases establish finite
VC6-emitted behavior, not portable overlapping-`memcpy` semantics. Finite
negative-height row cases do not establish arbitrary negative widths, enormous
unsigned copy counts, whole-width negative heights or unrestricted addresses.
No floating-point arithmetic occurs in this method.

#### Functional build review

The candidate remains explicitly reviewed nonexact source. Before the game
linked, the isolated build `work/game-build/build-jd7lf5es` compiled **254/254**
translation units and changed **244 to 243** unresolved names, removing only
`?RestoreRect@Overlay@@QAEHPBUOverlayRect@@@Z`, with no new names. The
independent recompilation confirmed that the actual candidate object's two
sections and three relocations matched the retained compile. This supplied the
missing method; it is not a working-menu or runtime claim.

Reproduce the retained test with private inputs:

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH='.;tests'
python -m unittest test_overlay_restore_rect -v
```

Private initial controls and decoded reports remain in
`work/connections48/overlay/`; the retained test supplies the current source,
full extent, helper, caller, producer, negative-control and native evidence.
