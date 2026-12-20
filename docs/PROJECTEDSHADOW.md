# ProjectedShadow.cpp

`src/krusty2/ProjectedShadow.cpp` with `ProjectedShadow.h`: the projected
shadow, which renders its casters into a small texture from the light and lets
its receivers ([D3DIMSoultreeShadow](D3DIMSOULTREESHADOW.md),
[TerrainShadow](TERRAINSHADOW.md)) draw that texture over themselves. The
unit's `__FILE__` evidence, its extent and the slot-23 stub that identical-code
folding shares with Terrain are in
[UNITS.md](UNITS.md#physics-unit-evidence); its vector set is
in [UNITS.md](UNITS.md#dynamic-initializers-e-and-unit-attribution); the shapes of the exact functions are in
[MATCHING.md](MATCHING.md#collisionpoint-and-projectedshadow-source-shapes).
RTTI, vtable and slots: `python3 tools/find_class.py ProjectedShadow`. The
object is 0x134 bytes ([PROJECTEDSHADOW.md](#garage-shadow-provider-connections)).
The semantics in the source comments are tier 3, except where the code shows
them.

The `//!` tags in the source point at the entries below. Scores are strict,
relocations resolved (`tools/match_one.py`, 2026-12-07). Reproduce:

```bash
python tools/run_physics_samples.py --strict --source src/krusty2/ProjectedShadow.cpp \
  --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

## Header

### ShadowVec3

ShadowVec3 is a constructor-free three-float vector. Vec3 (Vec3.h, which
adds no initializers) in its place changes D3DIMSoultreeShadow's
IsShadowVisible (8 bytes) and NeedsShadowRender (92) and Scene::ReadLight
(35), so it stays ([NAMING.md](NAMING.md#vector-folds)). ShadowConstVec3 adds
the constructor that the unit's vector constants and value helpers use
([the vector constants](#the-vector-constants)).

### ShadowReceiver

Every ShadowReceiver method is inline in the header, because retail has them as
COMDAT code with their users: the deleting destructor `0x004477a0` over the
destructor body `0x004477c0` (set the vptr, jump to GameObject's) and the
SetRenderContext override `0x00447780` (GameObject's called directly, then
return this) lie in D3DIMSoultreeShadow.cpp's range, TerrainShadow's range has
a second copy of the destructor body (`0x00508b70`, the out-of-line destructors
of TerrainShadow and D3DIMSoultreeShadow, folded), and slots 14 and 27 to 30
point at one-line stubs shared with other classes (return 1, return 0, `ret`). UpdateTexelSize
returns int: the base stub is `xor eax, eax; ret`, and the D3DIM override
returns 0 in eax. The slot names are in [NAMING.md](NAMING.md).

Retail emits SetRenderContext at the end of D3DIMSoultreeShadow.cpp's code,
before ShadowReceiver's deleting destructor; our build emits it right after
D3DIMSoultreeShadow's constructor. Defined out of line there, it would fold with ArrowManager's and
FogOff's identical overrides, which retail keeps in another copy
(`0x00462e30`, after FogOff's constructor), so it stays inline. Why retail
emits it late is open.

## Functions

Only the tagged definitions have an entry; the others are exact.

### Render3D

An override that only calls GameObject's, as MorphBastardModifier's does
([MORPHBASTARDMODIFIER](MORPHBASTARDMODIFIER.md#render3d)): retail's slot 14
holds the shared stub `0x004de400` (`jmp GameObject::Render3D`). Strong
inference from that vtable word; the fold leaves its place in the file unknown,
and the source defines it last. It was held until W4 U6 (2026-12-14), because
ProjectedShadow.h's declaration moves `BikeRace::CreateRacers`'s
declaration-count window on its own
([UNITS](UNITS.md#header-arrangement)).

### The vector constants

`kVec3Zero`, `kVec3XAxis`, `kVec3YAxis` and `kVec3ZAxis`: the unit's four
`.CRT$XCU` initializers build each vector in a temporary and copy it into the
global, which copy-initialisation (`= ShadowConstVec3(...)`) gives; direct
initialisation stores the floats straight into the global. Only the constructor
reads one of them, the zero vector. In the original they come from a widely
included header, as in the other units with the same set (tier 3);
`ShadowConstVec3` is our type.

### Init

`0x004da7b0` (842 bytes), exact (2026-12-19). Behaviour:
`tools/emu_cases/projected_shadow_init.py`. ProjectedShadow.cpp tags it
`//! codegen`. The shapes:

- The render target is read in place at every use, as
  `((PCRenderTarget*)renderContext)` through the unit's `TARGET()` macro (the
  spelling Fog.cpp and MediaControl.cpp use). Through the inline `Host()`
  accessor every scratch register from the sprintf argument list on was one
  step off retail's (`lea ecx` for the name where retail has `lea edx`):
  an inline accessor's result takes no turn in VC6's eax/ecx/edx rotation
  ([MATCHING.md](MATCHING.md#source-shape-levers)). The cast at the sprintf
  alone gives 808/842, at every use 821. `Host()` stays declared in
  ProjectedShadow.h: removing it changes Scene::ReadLight in SceneManager.cpp
  (a declaration-count tie-break).
- The saved fields are read surface, width, height and restored in the same
  order (retail: the width in ebx, the surface in ebp, the height spilled);
  of the 36 orders of the three saves and three restores only this one gives
  838.
- The blend-caps failure jumps to the final `fail:` release-and-return-0, the
  block the texture and camera failures reach, and the surface-format failure
  keeps its own `Release(); return NULL;`. With a release in the blend-caps arm
  as well, VC6 cross-jumped the two copies into the same place but generated
  the survivor in the other register rotation (`mov eax, [esi]` and
  `mov edx, [esi]` exchanged between the two release blocks, 838/842); a goto
  from the surface-format failure instead is worse (837).
- The clip rectangle stored left, right, top, bottom reproduces retail's
  reload of the texture size, and nesting the texture and camera success path
  above the shared failure gives retail's two failure blocks
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#levers-from-session-14)).

### ShadowNormalize

Math3D's Vec3Normalize (its COMDAT copy is `0x005087b0`) written inline for
SetLight: the components are loaded y, x, z, the squared length is
`z*z + (x*x + y*y)`, a unit vector comes back unchanged, and the
constructor-built result goes through a stack temporary.

### SetLight

`0x004dae50`, exact. One `mode = newMode` store after the if/else chain keeps
newMode in ebx for both stores, as retail does; with a store in each branch
VC6 stores the constants 1 and 3. The callers push the mode first
([MATCHING.md](MATCHING.md#collisionpoint-and-projectedshadow-source-shapes)).

### ComputeBounds

`0x004db0d0` (2020 bytes). Not exact: 227/2020, 556 of 560 instructions
aligned; the build is 1984 bytes and its frame 0xa8 against retail's 0xc0, and
131 of 189 frame accesses are at retail's offsets (24 before the product
array). Behaviour: `tools/emu_cases/projected_shadow_bounds.py`, 0/800 differ.
MATCHING.md#far-near-miss-triage row 6 has the triage. Every exit returns 1: retail's shared
epilogue sets eax to 1.

The shape:
- The extents and the centre are transformed through out-pointer helpers with
  by-value inputs; center, halfExtents, the mode-3 eye and the mode-1 direction
  are built through by-value temporaries; the mode-1 normalisation is written
  out with the out-of-line constructor (`ShadowVec3Call`, the Vec3 constructor
  COMDAT `0x00404e60`, thiscall, ret 0xc), which retail calls instead of
  expanding.
- Mode 1 sets the projection diagonal with one chained assignment: retail
  stores m[1][1] first (`fst`) and m[0][0] second (`fstp`), which two
  statements reverse.
- Retail's frame has one 64-byte slot (0x64): the identity result, the
  projection and the product's result all live there, because VC6 overlays
  temporaries and block-scoped locals whose lifetimes only touch. A
  function-scope `Matrix4 product` is live everywhere and costs 64 bytes
  (frame 0xf4/0x100). With the product's buffer local to an inline helper
  (`ShadowMatrixProduct`), or to a block around the call (the same bytes),
  both modes share the tail. `ShadowMatrixMultiplyInto` is the product
  `0x004a1860` with its hidden result pointer spelt out: ComputeBounds copies
  straight from the returned pointer. The by-value
  `lightMatrix = ShadowMatrixMultiply(...)` copies the result twice (to a
  temporary, then to the member; 2055 bytes); passing `&projection` as the
  result keeps a second 64-byte identity temporary (2021 bytes).
- The nine row products of `ShadowTransformExtents` go into a float[3][3]
  (strong inference from retail's homes): retail spills a[0][1]..a[2][2] to
  0x68..0x84 in computation order, exactly a float[3][3] at 0x64 over the
  block-scoped projection, and never stores a[0][0], which stays on the x87
  stack. Nine named float products are homed one by one and land in shuffled
  slots, two of them in the homes of fov and sq.
- Retail copies the GetSubtreeBounds extents into three float slots before the
  products. A constructor temporary as the by-value argument
  (`ShadowConstVec3(ext.x, ext.y, ext.z)`, or `ShadowScale(ext, 1.0f)`, the
  same code) keeps that copy. VC6 propagates every other spelling: float
  locals or parameters, a const reference, `ShadowVec3 h = ext`, field-wise or
  brace-initialised copies, a float h[3] array, a pointer to ext.

Left, displacements only (`tools/frame_layout.py` and an aligned slot map).
Retail, from esp: temporary T1 at 0 (lo, the scale temporaries), fov 0xc,
temporary T2 at 0x10 (the sum and *1000 temporaries; the Vec3 constructor's
temporary at 0x10), casterCenter 0x1c, boundsMin 0x28, boundsMax 0x34, ext
0x40, the by-value centre copy 0x4c, hi 0x58, projection 0x64 (the products
overlaid), the mode-3 eye 0xa4, sq 0xb0, and a 12-byte region at 0xb4 of
which only the first word is used. The extent copy is split by field over
three regions: x at 0xb4 (+0), y at 0xa8 (eye +4), z at 0x18 (T2 +8). Here
the copy is one contiguous temporary at 0x58, hi shares T2, the eye shares the
centre copy's 0x4c, sq is at 0xa4, boundsMin and boundsMax are swapped and the
Vec3 constructor's temporary is in T1, so the frame is 24 bytes short. The
other differing instruction is the load of `camera` for LookAt, one store
late.

Forms that leave the layout unchanged: lo, hi, casterCenter, ext, fov, unitDir
or projection at function scope (the eye at function scope gets its own slot
at the top but moves the copy, not hi); lo and hi written field by field or
assigned after the declaration; min/max helpers by value or by pointer; the
centre transform through a named copy or a const reference; the eye through a
named *1000 vector; the mode-1 normalisation as an inline returning by value
or in place (those change the instructions); the products written in the loop
body.

2026-12-20: `tools/decl_shift_scan.py` 227 at every k = 0..63;
`tools/shift_score.py` 0.849. The difference is the slot sharing above. Stays.

### RenderShadow

`0x004db8c0` (1074 bytes of code and a jump table, 1136 in all). Not exact:
154/1136, census 0.517 (2026-12-19); the strict census compares 360
instructions against retail's 359 (the code before the table; an earlier
count of 375 read the table as code). Behaviour:
`tools/emu_cases/projected_shadow_render.py`. MATCHING.md#far-near-miss-triage row 89 has
the triage.

Retail rounds with the inline-asm helper of FloatToIntFistp.h (the bare
`fistp dword ptr [eax]` at `0x004dbb5c` and `0x004dbb8b`), which also gives the
function its ebp frame ([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)).
The 16-bit clear goes through FillShortsUnrolled, whose Duff's device is
retail's 15-entry jump table, and the size matches. Left: where the vertex
address is formed. Retail re-evaluates it for the `.y` FloatToIntFistp after
the asm block (+0x29e..+0x2b8), and forms the j loop's vertex after the four
clipRect updates (+0x35e..+0x378, then `fld minDepth; fld z; fcompp`). The
candidate names the vertex pointer once at the top of each loop (ours +0x2a3;
+0x323..+0x33c, spilled, then `fld z; fcomp minDepth`). The rest is register
roles and the loop-entry jmps they give the candidate (ours +0xa8, +0x1ef).
2026-12-19: the clip reset clears `right` before `left` (linked census
0.447 -> 0.517, 197 -> 227 of 375 instructions aligned). Retail stores `right`
(+0x135) before `left` (+0x139); written that way, VC6 creates the zero
register for the reset first and lays the reset out after the clear loop
as retail does (`xor ecx, ecx` +0x12d, then the caster index and the four
fields), where the old order put it inside the clear loop's exit. Every
order with `right` or `bottom` first gives that layout (0.502-0.516 over
the 24 orders, the others 0.441-0.449); `right, left, top, bottom` is the
only one whose reset block is retail's but for the `c = 0` store, which
retail makes before `right` and VC6 after it. Found by
`tools/mutation_search.py` (swap kind, its order check supports it);
the search's other gains (`v1` before `v0` in the triangle loop, +0.003)
are not anchored in retail's bytes and are not taken. Emu case
`projected_shadow_render --compile -n 200`: 400 runs, 0 mismatches.

The s15 reference diff's missing immediates
(0xb980004d ...) are the jump table after the `ret` at `0x004dbcf1` read as
code, a false positive.

2026-12-20: `tools/decl_shift_scan.py` 154 at every k = 0..63 on the
2026-12-19 clip-reset form; `tools/shift_score.py` 0.454. Stays.

### Present

`0x004dbd30` (1218 bytes of code and three 15-entry jump tables, 1400 in all).
Not exact: 282/1432 (the build is 1432 bytes); the strict census compares 405
instructions against retail's 397 (the code before the tables; an earlier
count of 456 read the tables as code). Behaviour:
`tools/emu_cases/projected_shadow_present.py`.
MATCHING.md#far-near-miss-triage row 49 has the triage.

The block structure, the three expansions of the Duff's-device fill (the
jump tables) and the counted inner loops match; retail has one row loop per
format case. Left: the register assignment of the clip fields and of the
format-9 constants (retail computes the nibble masks with byte operations on
shadowPixel's low byte; the forms tried for those constants are in
[MATCHING.md](MATCHING.md#collisionpoint-and-projectedshadow)).
Retail also computes key*4 once before the loops (`lea eax, [edx*4]`, +0xb5),
where the candidate shifts key inside the format-9 pixel loop (ours +0x17e,
+0x182), and widens key and alpha with `and 0xffff` (+0xaf, +0xc2), where
the candidate zero-extends them as it loads them.
The s15 reference diff matches when masked; its missing immediates lie in the
three jump tables after the `ret` at `0x004dc1f1`, read as code, a false
positive.

2026-12-20: `tools/decl_shift_scan.py` 282 at every k = 0..63;
`tools/shift_score.py` 0.359 (14 of 38 jumps kept). A loop-close scan that
counted 9 backward branches in retail against 8 read the jump tables as
code; over the code alone both have 8, closing the same loops. Stays.

### TintCasterVertices

`0x004dc2b0` (352 bytes). Not exact: 350/352, 119 of 121 instructions aligned.
Behaviour: `tools/emu_cases/projected_shadow_tint.py`. MATCHING.md#far-near-miss-triage
row 91 has the triage.

Retail rounds with the inline-asm helper of FloatToIntFistp.h (`0x004dc351`
and `0x004dc36c`), which also gives the function its ebp frame. The two element
loads take base and index in the other order: `fld [edx+eax]` for retail's
`fld [eax+edx]`, the buffer base first in retail. These stay at 350:
`[i + totalVertices]`, `(vertexBuffer + totalVertices)[i]`, a named index, a
float* subscript, `(&element)->x`, a split `totalVertices = 0;` clear, `c` or
`i` at function scope, x and y declared apart or outside the loop (348), count
declared before vertices.

A test the optimiser folds late gives 352/352 at any of several places
(2026-11-29): `int ok = 1; if (!ok) return;` at the top, after the useLighting
`continue`, after GetPart or at the loop top, or `if (totalVertices != 0)
return;` after the clear; so the order is the known-value-test effect. No
wording a programmer would plausibly have written was found: a plain
`int ok = 1;`, `if (casterCount <= 0) return;`, the inside-flag spellings and
`int i = 0; if (i < count) for ...` stay at 350; null tests of casters or
vertexBuffer and a count guard around the loop lose 24 to 114.

Retail's tests are as written: x and y may equal the texture width, one past
the last texel (`cmp; jg`), and the texel, a signed short, is compared with
the zero-extended colorKeyLow (`movsx` against `mov cx`), so with the 0xffff
key no vertex is tinted.

2026-12-20: `tools/decl_shift_scan.py` 350 at every k = 0..63, so the `[base +
index]` order is the folded-test effect above, not the declaration count;
`tools/register_web.py` point swaps at +0x8f and +0xa9; `tools/shift_score.py`
0.980. Stays R.

## Garage shadow provider connections

The garage builder, `KrustyUI::BuildGarageScene` at `0x00498cf0`, now calls
the existing `ProjectedShadow` and `D3DIMSoultreeShadow` implementations.
The source uses their canonical declarations and explicit pointer conversions
at the remaining provisional-view boundaries. There are no new method bodies,
forwarding wrappers, or linker aliases.

| Existing provider | Retail VA | Complete VC6 extent |
| --- | --- | --- |
| `ProjectedShadow::ProjectedShadow(int)` | `0x004da570` | 331 bytes |
| `D3DIMSoultreeShadow::D3DIMSoultreeShadow(int)` | `0x00446840` | 67 bytes |
| `D3DIMSoultreeShadow::Attach` | `0x004468b0` | 58 bytes |
| `ProjectedShadow::AddCaster` | `0x004dab00` | 135 bytes |
| `ProjectedShadow::SetShadowStrength` | `0x004dace0` | 336 bytes |
| `ProjectedShadow::SetShadowGrey` | `0x004dae30` | 31 bytes |
| `ProjectedShadow::SetLight` | `0x004dae50` | 365 bytes |

All seven production providers match their entire retail extents strictly,
including resolved relocations. Their existing shadow source attribution is
documented in the provider files. The semantic method names remain inferred.

### Receiver and argument evidence

The complete 3,114-byte retail garage builder allocates `0x134` bytes for the
projected shadow and `0x48` for its receiver, calls the two constructors above,
and calls `Attach` before appending the returned object to the scene. The
original direct-call sequence contains two `AddCaster` calls and one call each
to `SetLight`, `SetShadowStrength`, and `SetShadowGrey`. The complete compiled
caller remains strict after the connections.

RTTI reached through vtables `0x005575c8` and `0x0055156c` identifies
`ProjectedShadow : GameObject` and
`D3DIMSoultreeShadow : ShadowReceiver : GameObject`. The relevant base PMDs
are `(mdisp=0, pdisp=-1, vdisp=0)`. Native compilation checks both complete
sizes and emits unchanged-pointer conversions to the primary `GameObject`.
This supports the allocation and returned-pointer conversions; it does not
establish equivalence of every provisional scene declaration.

`Attach` receives the same 32-bit render-context address, unchanged caster
pointer, and projected-shadow primary pointer. It sets the render context,
stores the shadow, registers the receiver, then stores the caster and returns
the receiver. Its null-shadow path returns null without changing the receiver.
The canonical host parameter is currently `int`; the explicit cast preserves
all pointer bits on the supported x86 target. `SetLight` takes two pointers
to three consecutive floats and an integer mode. Native layout checks cover
all three `Vector3`/`ShadowVec3` component offsets and their 12-byte sizes.
Its actual integer return is ignored by this caller, as in retail.

The garage builds and initialises a real `ProjectedShadow`: `Init(PCRenderTarget*,
TextureMapManager*)` is provided by src/krusty2/ProjectedShadow.cpp.
The former `UnknownKrustyUIShadow` view and its link alias are retired.
`ProjectedShadow.h` uses relative transitive includes so the garage caller
also compiles without an extra physics include directory.

### Regression evidence

`tests/test_garage_connections.py` checks the retail image hash, RTTI,
allocation constants, direct calls, native layouts, actual imported provider
names and 131 strict caller/provider cases, including `KrustyUI::Create`
(exact in krustyui.cpp).

The native fixture executes eight unchanged production function texts:
the five connected nonconstructor methods plus `AddReceiver`,
`ResizeVertexBuffer`, and `GameObject::SetRenderContext`. Each
production object and extracted test function must strictly match its
complete retail body before execution. Only the extracted file-name literal
binding changes; no function statements are replaced.

The 3,776 cases cover packed color writes, null-shadow attachment, receiver
list allocation/growth/reuse, raw pointer identity, caster growth and vertex
buffer capacity, light-mode return values, and camera callback arguments.
Whole shadow/receiver storage is checked around these state changes.
Allocator, vertex-count, and camera dependencies are scripted. Light inputs
are signed unit axes; the unexercised reciprocal-square-root boundary fails
fast. Constructors are proved by complete strict bodies, allocation/RTTI
evidence, and native layout checks; the fixture uses raw storage and does not
run their unrelated virtual/rendering dependencies.

Private before/after production-build comparison preserved all 207 objects:
10,409 complete nondebug sections and 44,995 relocations, allowing only the
seven named external substitutions. Raw section bytes, relocation addends,
types, and destinations were compared; compiler-local targets were identified
by destination-section symbol and offset. Four affected sample objects also
preserved all 132 nondebug sections and 610 relocations, including their
complete partial bodies. Reports remain under ignored
`work/game-build/shadow-round21/`.

Before the game linked, the isolated real build compiled 207/207 translation
units and reduced unresolved symbols from 471 to 464, removing exactly the seven
garage names and introducing none. `ProjectedShadow::Init` was then a partial
sample and other shadow rendering providers were missing. This does not
establish working garage rendering or complete game startup.

Reproduce the focused test with private `VC6_ROOT` and `MCM2_EXE` configured:

```powershell
python -m unittest discover -s tests -p test_garage_connections.py -v
```
