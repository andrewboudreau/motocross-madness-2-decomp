# Menu texture color scan

## Identity and complete extent

`TextureHasColor(TextureMap*,int)` is the missing cdecl provider at
`0x0047b490`. The strict file-loading UIFrame constructor calls it at
`0x00472ac9`; the strict stream-loading UIFrame method calls it at
`0x00472cb9`. Both pass the newly created PCTextureMap and `0x00ff00ff`, then
conditionally invoke ApplyColorKey. This is a menu image-loading dependency.
The semantic name and original translation-unit ownership remain reconstructed.

The complete retail body is **220 bytes**, `0x0047b490..0x0047b56b` inclusive.
Its two returns are at `0x0047b564` and `0x0047b56b`. All direct branches stay
within that extent; four NOPs precede the next function at `0x0047b570`.
There are exactly two calls, both virtual: texture slot 13 at `0x0047b4a8`
and slot 14 at `0x0047b558`. There is no EH registration, direct helper call,
global access, allocation or switch table. The historical 120/220 sample
headline uses the correct full retail extent in this case.

## Functional build review

`src/reconstructed/gameui.cpp` contains the unchanged complete readable
candidate, at its retail position and marked `Not exact` (until 2026-11-28 in `samples/ui/`, included by the aggregate `samples/ui/GameUiNearMisses.cpp`; the move kept every score and resolved digest). Authentic VC6 SP3 `/O2 /GR /GX /MT` emits **220 bytes with 119 matching
positions** against the full retail body (120 before the 2026-12-07 row
loop; 75 of 84 instructions aligned, was 49). It remains nonexact: the key's
OR order and the Unlock result differ ([forms tried](#forms-tried)). Its gameui.cpp
ownership is strong inference (the contiguous run between gameui.cpp `__FILE__`
loads); bounded native behavior evidence does not establish byte identity.

When it was a sample, `GameUiNearMisses.cpp` included the same body at its
original position. The
saved same-path aggregate from baseline `9e92f134` and the extracted aggregate
have identical **733 nondebug sections and 3,912 relocations**, including
complete function bytes, data, initialization, EH and filename storage. There
are no filename exceptions. Defined relocation destinations are compared by
section identity plus offset, and undefined destinations by name. The ignored
proof is retained in `work/texture-color34/check_extraction.py` and
`same-path-preservation.json`, with `aggregate-before.obj` / `aggregate-after.obj`.
The standalone and aggregate versions of this function also have identical
complete bytes and relocations. The standalone has no external imports and no
initialization or EH sections.

The actual PCTextureMap primary RTTI table at `0x00555fec`, object offset zero,
selects the existing canonical lock and unlock providers. The retained test
checks those retail entries and their emitted source-vtable relocations, and
reproves the complete providers and both callers strict:

| Provider or caller | Retail VA | Complete bytes |
| --- | --- | ---: |
| PCTextureMap::LockSurface | `0x004c79e0` | 99 |
| PCTextureMap::UnlockSurface | `0x004c7a50` | 25 |
| UIFrame file constructor | `0x00472960` | 566 |
| UIFrame::LoadFromStream | `0x00472bc0` | 315 |

The native fixture executes source-derived copies of the two actual helpers,
with private nonvirtual names solely to isolate their bodies. Each copy must
independently pass the same full strict comparison before it is linked. The
candidate and mapped retail receive the same source helper addresses in their
texture vtables. Their lower-level DirectDraw COM calls are scripted; there
are no replacement production providers or retail execution in the game build.

## Preserved behavior

LockSurface is called with null rectangle, null pitch output and flags `0x11`,
before checking format or dimensions. A null returned pixel pointer returns
zero without Unlock. The real helper zeroes its entire 124-byte descriptor,
sets its size, and calls COM Lock. Any nonzero COM status produces a null
result. A successful COM lock that supplies null pixels also follows the
no-Unlock path; the fixture preserves that held-lock outcome.

After Lock, the function loads the current texture format. Format 565 packs
RGB to 5/6/5; format 555 packs to 5/5/5. Other formats skip pixel reads. A packed
key of zero also skips every pixel read, including when the image contains
black. Positive dimensions are scanned as tightly packed WORD rows: the
function intentionally supplies no pitch output. Each row stops at its first
matching pixel, but finding a match **does not stop later rows**. Nonpositive
height or width produces no pixel reads. The original signed dimension and
pointer arithmetic are retained without added bounds checks.

UnlockSurface is called after a nonnull Lock result even when no scan occurs.
It converts the COM result to logical success; a false helper result forces
TextureHasColor to return zero even after a match. The actual helper reloads
the system-surface pointer, so replacement during Lock can change the Unlock
receiver. There is no synthesized cleanup after a pixel fault or thrown COM
callback. The source does not change these behaviors to satisfy the fixture.

## Native evidence and limits

`tests/test_texture_has_color_behavior.py` compiles the actual standalone
candidate as a separate VC6 object and compares it against hash-pinned retail
in **131,899 native scenarios**. It also checks the complete CFG, both call
sites, primary slot identity, caller direct-call targets, relevant layouts,
provider strictness, import closure and the unchanged aggregate function.
The mapped retail function's code is not patched; its two virtual boundaries
execute the verified source lock/unlock helpers.

The fixture observes the COM calls, including receiver, arguments, complete
initialized input descriptor, returned descriptor and HRESULT. Whole texture,
pixel-buffer, surface/lock-count and accessible guard-page storage is compared
at each boundary and at completion, together with callback order, result,
exception kind and fault address. Lock and Unlock failures, positive and
negative statuses, null dependencies, null/invalid pixels, format and dimension
changes, pixel mutation, surface replacement and exceptions are exercised.

Independent oracles cover every possible 16-bit pixel value against an
independently expanded representative RGB key for each of 555 and 565, plus
signed/high-bit and channel-truncation keys. Bounded dimension grids cover
negative/zero sizes and first/middle/last/absent matches. A distinct descriptor
pitch proves that the scan uses tightly packed rows. Controlled aliasing with
texture storage is included. Guarded cases distinguish an early inner-loop
match from continued outer-loop traversal: a first-row match followed by an
inaccessible later row still faults with the lock held and no Unlock. Invalid
pixels are not dereferenced for unsupported formats, packed-zero keys or
nonpositive sizes. Independent assertions also check suppressed matches on
Unlock failure and lock state after each scripted thrown callback.

These tests use finite buffers, bounded dimensions and scripted COM surfaces.
They do not establish actual DirectDraw behavior, concurrent texture mutation,
complete resource loading or working menus. Exhausting 16-bit pixel values is
not an exhaustive test of every 24-bit RGB key or arbitrary pointer/dimension
combination. Private retail mapping is validation-only.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_texture_has_color_behavior.py -v
```

Before the game linked, the isolated real link `work/game-build/build-cx_80xxq`
compiled 229 translation units and removed exactly `TextureHasColor`: **321 to
320 unresolved symbols**, with no new missing names. Source, header and
configuration hashes bind this result to the reviewed composition.

## Forms tried

The row loop indexes each row from `y` (`row = bits + y * width`) and keeps
`found = 1; break;` in the inner loop (2026-12-07). That is retail's loop
instruction for instruction: the row count runs down in the key's argument
slot, edi is saved inside the row loop after the rows test, and the row step
is `lea eax, [edx + edx]; add edi, eax`. The walking-pointer forms (a `rows`
count-down with `bits += width`, a row pointer initialised in the `for`, a
`char*` step, `&row[width]`) save edi in the prologue and step with
`lea edi, [edi + edx*2]`. Strict positions went from 120 to 119
of 220, because the key's OR chain is two bytes shorter than retail's and
shifts the loop; aligned instructions went from 49 to 75 of 84. The emu case
`texture_has_color` (1600 runs at fpcw 0x27f and 0x7f) and the native
131,899 scenarios agree.

What is left:
- The key. Retail ORs red and green, then blue, and tests the result with a
  separate `test esi, esi`; VC6 ORs green and blue first and branches on the
  last `or`. Keeping the key in the red term's variable (`pixel |= green |
  blue`) keeps it in a register and spills the row count into the key's
  slot as retail does. No term order, parenthesisation or split statement
  changes the chain; a `red` variable ORed after the arms (36-50 of 84
  aligned), blue computed in each arm (59-64) and the complete key in each
  arm (227 bytes, 44-69) are worse.
- The Unlock result. Retail branches to a `return 0` block it shares with
  the Lock failure and has a separate `return found` block.
  `if (!Unlock) return 0; return found;` becomes `neg/sbb/and`;
  `if (Unlock) return found; return 0;` and a `goto` to a final `return 0`
  give branches in the other block order (116 strict, 76 aligned); an `else`
  arm or an `== 0` test changes nothing. Earlier: early returns for a failed
  Lock duplicate the epilogue, and a result variable does not give it.

Other row loops tried on 2026-12-07 (strict / aligned of 84):
`found = 1; break;` with the `rows` count-down 54/67 (the same with the
width in a local 54/66); breaking out of the row loop too 108/49; a row
pointer initialised in the `for` 54/70 (the former closest form, 14
differing instructions); a separate row pointer stepped after the inner loop
54/67.
