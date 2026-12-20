# FollowCamera reconstruction

`FollowCamera : PCCamera` introduces slots 33–75; slots 33, 35, 39, 41, 42,
50, 51, 57 and 74 are `_purecall` in its vtable and are declared pure.
VehicleCamera, BikeCamera and KrustyBikeCamera inherit many entries.

The initializer at `0x00463140`, which sits between the constructor and the
destructor, cites `D:\aardvark\VC\krusty2\FollowCam.cpp` through `__FILE__`
when it allocates the +0x27c values. That is literal evidence for the file
name of this region.

Canonical source: `src/krusty2/FollowCamera.h` and `FollowCam.cpp`, built on
`PCCamera`, `Camera` and `GameObject` in the same directory.

| Slot | Retail VA | Bytes | VC6 SP3 status / behavior |
|---:|---|---:|---|
| 63 | `0x00466c90` | 21 | Exact; zeros +0x22c, +0x234, +0x220 |
| 64 | `0x00466cb0` | 31 | Exact preset stores |
| 65 | `0x00466cd0` | 31 | Exact preset stores |
| 66 | `0x00466cf0` | 41 | Exact preset stores |
| 67 | `0x00466d20` | 41 | Exact preset stores |
| 68 | `0x00466d50` | 241 | Exact without `/G6`, all relocations resolved; distance-derived +0x258 clamped to [10, 70] |
| 69 | `0x00466a80` | 65 | Exact without `/G6`; slot 57 result assigned straight into +0x2a8 |
| 70 | `0x00467040` | 101 | Exact mode/state save and restore |
| 71 | `0x00466e50` | 192 | Exact; 171 code bytes, one NOP, 5-entry jump table |
| 72 | `0x00466fb0` | 62 | Exact cyclic advance without `/G6` |
| 34 | `0x00464a40` | 63 | Exact; returns +0x2b4 with y + 3 (`Vector3` by hidden pointer); ignores its `float` frame time |
| 37 | `0x00464a10` | 37 | Exact; returns +0x2b4 (named local copy) |
| 52 | `0x00464e80` | 3 | Exact empty body (`ret 4`) |
| 53, 54, 58–62 | `0x00464e90` | 1 | Exact shared empty body |
| 55, 56 | `0x00464ea0`, `0x00464ec0` | 23 each | Exact; slot 5 of the interface at (`0x0056e26c` object)->+0x14->+0x34 with 0x38 / 0x2a; both return `unsigned char` |
| 75 | `0x00404fc0` | 25 | Exact; `bool`, state +0x244 is 5 or 2 |

| 40 | `0x004639f0` | 60 | Exact; with a non-empty +0x2e4 table, entry 0 takes the target, then slot 38 |
| 43, 44 | `0x00464ee0`, `0x00464f70` | 144 each | Exact; feed a vector into +0x27c..+0x284 / +0x288..+0x290 values (inlined `Set`, rate 0.25 or 0.3 by subject+0xbe8) |
| 48 | `0x00464a80` | 175 | Exact; follow point by state (5: cache or slot 34, 7: raised target, else slot 35 or 37); forwards its `float` frame time to slots 34 and 35 |
| 73 | `0x00463620` | 192 | Exact; eases +0x220 toward a height-dependent target via the +0x298 value, minimum 20 |
| `0x00463450` | `0x00463450` | 201 | Exact; writes entry `index` of the +0x2e4 table of 44-byte records |
| Destructor core | `0x00463350` | 245 | Exact; null-checked `delete[]` of the +0x2e4 table and `delete` of the eight +0x27c..+0x298 values, then `~Camera` |
| Scalar deleting destructor | `0x00463120` | 30 | Exact canonical wrapper |

FollowCamera's members (+0x220 to +0x343) are declared in `FollowCamera.h`
from the constructor's stores. +0x2a8 is assigned from a `Vector3` global, so
the old 12-byte aggregate is typed `Vector3`. The slot 63–67 presets store
floats (for example 0x40490fdb = π, 0x42aa0000 = 85.0) written as float
literals.

Members whose roles repeat directly across matched bodies now use semantic
names: `cameraState` and its saved copy, the target/cache vectors, the owned
point table, and the cyclic state list. `VehicleCamera`, `BikeCamera`, and
`KrustyBikeCamera` likewise name their repeatedly dereferenced vehicle, bike,
and view pointers. These names describe observed use; they do not establish the
original source identifiers or the pointed-to runtime classes. Enum names
remain provisional.

Three bodies are near misses: the constructor, LoadCameraFile and Tick
(slot 45 `0x00463a30` is exact since 2026-12-04). They sit in
`src/krusty2/FollowCam.cpp` (retail FollowCam.cpp) in retail order, each
with a `//! nonmatching` tag that links its entry under
[FollowCamera functions](#followcamera-functions), where the forms tried are
listed. The per-frame Tick's nonexact build review, initializer proof and
native behavioral boundary are documented in
[FOLLOW_CAMERA.md](#functional-build-review-3).

## Field behavior

| Offset (name) | Observed role |
|---|---|
| Camera +0x170 (x, z) | Compared with the +0x2b4 triple in slot 68 |
| +0x220, +0x22c, +0x234 | Preset parameters |
| +0x244, +0x248 | Current/saved state candidates |
| +0x24c | Saved copy of +0x258 |
| +0x258 | Float-like parameter, bounded around 10–70 in slot 68 |
| +0x268 | Low input byte stored as a dword |
| +0x26c | Reset on enabling temporary state |
| +0x2a8 | Cached slot 57 `Vector3` |
| +0x2b4 | 12-byte float triple copied by slot 68 and passed to slot 29 |
| +0x2c4, +0x2c8, +0x2cc | Snapshot of the three preset parameters |
| +0x2f0 | State-specific saved copy of +0x258 |
| +0x30c, +0x310, +0x314 | Cyclic index, count, inline dword table |
| +0x2d8 `lift` | Eased by VehicleCamera slot 35 |
| +0x2dc `pointCapacity` | Capacity of the +0x2e4 point table (0x00463140 `capacity`) |
| +0x2e8 `yawOffset` | Set by 0x00463140; slot 49 derives +0x23c from it (plus or minus pi) |
| +0x304 `blendClock` | Advanced by slot 10, clamped to 1 |
| +0x344 `orientation` | Matrix built by 0x004654e0 from forward and up; slot 47 multiplies by it |

Slot 70 saves the previous state/parameter before entering literal state 5 and
restores them on disable. Slot 72 increments/wraps the index, selects a table
value, stores it at +0x244 and calls slot 71. Reproduce with the
[calibration/profile commands](MATCHING.md).

## Camera, PCCamera and ShadowCamera

RTTI: `PCCamera : Camera : GameObject : BaseObject`; `ShadowCamera : PCCamera`.
Canonical source: `src/krusty2/Camera.{h,cpp}`, `PCCamera.{h,cpp}` and
`ShadowCamera.{h,cpp}`; call bindings in
`src/krusty2/Camera.bindings.json` come from the GameObject/Camera vtables
and decoded direct calls. All twenty-six bodies are strict exact under the
default profile with zero ignored bytes. Camera's members (+0x2c..+0x21f) are
declared in `Camera.h`; the class ends at +0x220, where FollowCamera's fields
begin.

| Class/slot | Retail VA | Bytes | Behavior |
|---|---|---:|---|
| Camera constructor | `0x0042e340` | 402 | `/GX` frame; GameObject constructor; scalar defaults; `IdentityMatrix()` ([matrix helpers](MATRIX_UTIL.md)) into +0x2c; vectors (0,0,1), (0,1,0), (0,0,0) at +0x17c/+0x188/+0x170; +0x214/+0x208 copied from +0x17c/+0x170 |
| Camera 0x42e8e0 | `0x0042e8e0` | 75 | If +0x1c0/+0x1bc differ from the `.rdata` limits: `0x0042e960(limits)` then slot 28; returns 1 |
| Camera 0x42e960 | `0x0042e960` | 79 | +0x1bc = max(argument, 1.0 limit), +0x1c0 = min(argument, 100000.0 limit) |
| Camera 4 | `0x00499ad0` | 5 | Tail jump to GameObject slot 4 (address shared by folding) |
| Camera 8 | `0x0042e500` | 65 | GameObject slot 8; if `0x0042e550` fails, `Release` and return 0; else slot 28, owner notify on +0x25 bit 0, return `this` |
| Camera 14 | `0x00467ae0` | 6 | Returns 1 (shared body) |
| Camera 23 | `0x0042f090` | 71 | If GameObject slot 23 finds nothing: cdecl `0x0043caa0(0xb7, 0, a, 0x80000000)`, then slot 27 and return 1 |
| ShadowCamera constructor | `0x004da520` | 25 | `PCCamera(flags)`, then the ShadowCamera vptr |
| ShadowCamera 10 | `0x004da540` | 8 | Returns 1, skipping Camera's update; GameObject's slot 11 (Step) shares the body. Inline, like 19 and 22 ([REBUILD_GAPS](REBUILD_GAPS.md#linked-data-accuracy)) |
| ShadowCamera 19, 22 | `0x004da550`, `0x004da560` | 5 each | Return 0 |
| PCCamera 27 | `0x004beed0` | 19 | Owner helper `0x004c5d00`, then `0x00468880` on the object at `0x0056e26c`; Camera's slot 27 is `_purecall` |
| Camera destructor core | `0x0042f020` | 37 | Camera vptr; `fclose(+0x1e4)` when set; GameObject destructor `0x00468d60` |
| Camera scalar deleting destructor | `0x0042e4e0` | 30 | Canonical wrapper (slot 0) |
| PCCamera constructor | `0x004bed80` | 25 | `Camera(flags)` (`0x0042e340`), then the PCCamera vptr |
| PCCamera destructor | `0x004624d0` | 5 | Compiler-generated: tail jump to `~Camera`, no PCCamera vptr store |
| PCCamera scalar deleting destructor | `0x004beda0` | 30 | Shared with ShadowCamera slot 0 |
| Camera 5 | `0x0042f050` | 32 | GameObject slot 5, owner helper `0x004e8cf0(this)`, +0x1d0 = owner+0x14 + 1 |
| Camera 13 | `0x0042e630` | 92 | If +0x1cc: rectangle from x/y/width/height at +0x1a0 to owner slot 12; then `0x0042e8e0`; returns 1 |
| Camera 18 | `0x0042f070` | 28 | GameObject slot 18, +0x1d0 = owner+0x14 + 1, returns 1 |
| Camera 30/31/32 | `0x0042edd0`/`0x0042edf0`/`0x0042ee10` | 26/29/26 | Copy a 64-byte block into +0x2c/+0xac/+0x6c, return 1 |
| PCCamera 13 | `0x004bee80` | 65 | Camera 13; if owner+0x08 is this camera, interface method 11 with kinds 2 (+0xac) and 3 (+0x6c) |
| PCCamera 30/31/32 | `0x004bedc0`/`0x004bee00`/`0x004bee40` | 54 each | Camera version, then optional interface method 11 with kind 1/2/3 |

The owner is the object at Camera+0x18, a `RenderTarget`; for PCCamera it is a
`PCRenderTarget` whose +0x50 holds a COM-style device (`this` on the stack; see
[RenderTarget](RENDER_TARGET.md)). Method 11 taking kind 1/2/3 and a 64-byte
block is consistent with `IDirect3DDevice7::SetTransform` for
world/view/projection. The members at +0x2c/+0xac/+0x6c are therefore named
`worldMatrix`/`viewMatrix`/`projectionMatrix`. These semantic names remain
provisional inference from the call shape; identifying the interface from
creation/import evidence would be needed to confirm them.
Further Camera fields named from their recorded uses (tier 3, each keeping
its `// +0xNN`): `roll` (+0x194, the setter's `roll` argument, passed to the
view matrix by slot 28), `focalLength` (+0x198, half the viewport width over
tan(fov / 2)), `displayAspect` (+0x19c), `heightWidthRatio` (+0x1b8), `file`
(+0x1e4, a FILE* the destructor closes), `lastMoveDistance` and
`lastTurnAngle` (+0x200/+0x204, slot 10), and `eyePosition`, `viewDirection`
and `upDirection` (+0x170/+0x17c/+0x188: the setter's position, forward and
up arguments, which slot 28 passes to the view matrix; krusty2's
ProjectedShadow.h names its +0x170 `eyePosition` too). No calibration byte
changed.

Destructor evidence. `analysis/deleting_destructors.json` pairs each wrapper
with its destructor core. Camera's vptr is written in its constructor
(`0x0042e36e`) and destructor (`0x0042f029`); PCCamera's only in its
constructor (`0x004bed8d`). That, the tail-jump body and the wrapper shared
with ShadowCamera fit a compiler-generated PCCamera destructor, so
`PCCamera.h` declares none. `0x00534c3d` is LIBCMT's multithreaded `fclose`
(`tools/build_vc6_crt_atlas.py`: `mt_obj\fclose.obj`, 37/37 compared bytes),
so Camera+0x1e4 is a `FILE*`. GameObject's constructor (`0x00468ca0`) cites
`D:\aardvark\VC\krusty2\gameobj.cpp` via `__FILE__` and uses only the low bit
of its argument; the `int flags` parameter type is provisional.

Constructor evidence. The two `.rdata` floats loaded into +0x1bc/+0x1c0
(`0x00550f6c` = 1.0, `0x00550f70` = 100000.0) sit just before Camera's
vtable and are loaded from memory, not as immediates, so they are declared as
external `const float` objects. The matrix type needs an empty user-declared
default constructor (as D3DMATRIX has under `D3D_OVERLOADS`) for VC6 to copy
the returned identity straight into +0x2c. Retail builds only three vector
temporaries and reuses the registers holding +0x17c's and +0x170's
components for +0x214 and +0x208, which is what member copies compile to;
constructing fresh vectors there adds stack temporaries.


## VehicleCamera and BikeCamera

RTTI: `BikeCamera : VehicleCamera : FollowCamera`. Canonical source:
`src/krusty2/VehicleCamera.{h,cpp}` and `BikeCamera.{h,cpp}` with their
bindings files. Neither translation unit is established. VehicleCamera.cpp
overlaps with Vehicle.cpp by name only; BikeCamera's code sits near BikeAI.cpp
references. All bodies below are strict exact under the default profile.

| Function | Retail VA | Bytes | Behavior |
|---|---|---:|---|
| VehicleCamera constructor | `0x0052b920` | 137 | `FollowCamera(flags)`; +0x390 = true; +0x398/+0x3a4 = the unit's zero vector `0x0068a728` |
| VehicleCamera destructor / wrapper | `0x0052b9d0` / `0x0052b9b0` | 11 / 30 | Explicit empty destructor (vptr store, jump to `~FollowCamera`) |
| VehicleCamera 33 | `0x0052ba30` | 142 | Tracked point: vehicle +0x64 in vehicle mode, else target +0x384 (+0x224) or +0x388 (+0x40), else the zero vector |
| VehicleCamera `0x0052bac0` / `0x0052bc50` | `0x0052bac0`, `0x0052bc50` | 158 / 155 | Vehicle +0x494 / +0x488 in vehicle mode (clearing +0x392 / +0x391); otherwise slot 33 / `0x0052bb60`, latched in +0x398 / +0x3a4 |
| VehicleCamera `0x0052bb60` (`TargetPoint`, provisional name) | `0x0052bb60` | 225 | Part 0 of vehicle +0x3bc; else target +0x384's model (its +0x140 child first), target +0x388's +0x34 translation, +0x38c's translation, or the zero vector |
| VehicleCamera 57 | `0x0052ca10` | 356 | `0x0052bb60` plus slot 33 × min(dt, 0.2) unless state 7, game +0x1c4 or vehicle +0x444 |
| VehicleCamera `$E` | `0x0052ced0..0x0052d00b` | 8 × 5/60 | `.CRT$XCU` 336-339: zero, x, y, z axes at `0x0068a728`, `0x0068a738`, `0x0068a748`, `0x0068a718` |
| VehicleCamera 42 | `0x0052cc00` | 122 | +0x308 = fov/zoom ratio × vehicle +0x43c × 0.3 (0.4 in state 3), 0 otherwise |
| VehicleCamera 35 | `0x0052c510` | 1267 | Chase position: heading turned by +0x308 × 0.7 about y (pitched by −vehicle +0x4c in state 3) through `D3DRMVectorRotate`, scaled by the preset distance; lift eased in +0x2d8 over the first rider (see below) |
| VehicleCamera 36 | `0x0052cc80` | 573 | Settle check with tolerance 10 (vehicle +0x434 > 0.1) or 0.01; records the check in +0x277; `bool result` joins (see below) |
| VehicleCamera 39 | `0x0052cbd0` | 41 | Returns vehicle +0x45c; +0x23c += π when vehicle +0x464 is set |
| VehicleCamera 50 | `0x0052cb80` | 73 | Vehicle part position 0, raised by 5 |
| VehicleCamera 51 | `0x0052cec0` | 10 | Vehicle +0x48 |
| VehicleCamera 67 | `0x0052bfa0` | 76 | Preset: distance 17 (`__real` literal `0x00558d60`) in vehicle mode, else 60 |
| VehicleCamera 68 | `0x0052bcf0` | 684 | Fixed view: base (`0x0052bc50`) + heading (`0x0052bac0`) × y/32.2 × 1.5 − 0.2 × heading + 0.45 × (z, 0, −x), adjusted by subject `0x00507c10`; y at least base y − 1 and position y + 7 (21 outside vehicle mode); +0x258 = (200 − horizontal distance to the target + 3 up) / 180 × 60 + 10, clamped to 10..70; then Camera slot 29 at that target |
| VehicleCamera 72 | `0x0052bff0` | 62 | Hold while vehicle +0x444; else FollowCamera slot 72 or reset to state 0 |
| VehicleCamera 74 | `0x00417490` | 31 | Inline in the header; vehicle mode and vehicle +0x444 |
| VehicleCamera 75 | `0x0052d010` | 58 | FollowCamera slot 75, else not vehicle mode or vehicle +0x444 clear |
| BikeCamera constructor | `0x00416e20` | 35 | `VehicleCamera(flags)`; +0x3b0 = 0 |
| BikeCamera destructor / wrapper | `0x00416e70` / `0x00416e50` | 11 / 30 | Explicit empty destructor |
| BikeCamera 40 | `0x00416ed0` | 211 | Table entries 0 (rider head) and 1 (target) with values 2.5/4 or 5/5, then slot 38 |
| BikeCamera 34 | `0x00417050` | 573 | Rider part position led by bike +0x604 → +0x40 → +0x154 × dt (× 4 − 0.006 × +0x2c0 below height 500) in mode +0x276; else target + the +0x29c direction × a distance from the slot 33 dot product, fov/zoom ratio and vehicle +0x438; y + 3 |
| BikeCamera 37 | `0x00416fb0` | 153 | 38% of the way from the rider's `"Head"` part to the target point |
| BikeCamera 50 | `0x00417290` | 77 | The rider's `"Head"` position |
| BikeCamera 51 | `0x00417340` | 13 | Bike +0x58 × +0x48 |
| BikeCamera 53, 54 | `0x004172e0`, `0x00417310` | 45 each | `0x004444e0` / `0x004fdb50` on the bike part and the rider |
| BikeCamera 75 | `0x004174b0` | 72 | FollowCamera slot 75, mode and bike state tests |

Slots 34, 35 and 48 take the frame time as a `float`: FollowCamera slot 10
(`0x00465c20`) pushes its `dt` as slot 48's last argument, slot 48 forwards it
to slot 34 and (after `a`) to slot 35, and BikeCamera's and KrustyBikeCamera's
slot 34 load it with `fld`/`fmul`. VehicleCamera slot 35 (`0x0052c510`) never
reads it, so slot 35's type rests on the caller only.
The plate-number painter after BikeCamera's code
(`0x00417500..0x00417aff`, see [BIKERACE](BIKERACE.md)) is not BikeCamera's.

Several shapes record source structure:

- **FollowCamera slot 75 is inline.** Its body is inlined into both
  overrides, and its out-of-line copy sits far away at `0x00404fc0`.
- **VehicleCamera slot 75's helper.** It needs a two-return inline helper:
  only that makes VC6 materialise the `sete` result before testing it.
- **BikeCamera's "Head" lookup.** The lookup is its own statement. Nesting it
  inside the position call makes VC6 push the outer call's arguments first.
- **VehicleCamera slot 57's cap.** The capped frame time is a new local
  (`lead = 0.2f < dt ? 0.2f : dt`); assigning back to `dt` drops retail's
  self-move in the else path.

VehicleCamera.cpp's extent: its `.CRT$XCU` set (336-339) is emitted between
slot 51 (`0x0052cec0`) and slot 75 (`0x0052d010`); the zero vector the code
reads is that set's, so the vectors are file statics of the unit. vfwdeco.cpp
starts at `0x0052d050`.

## KrustyBikeCamera

RTTI: `KrustyBikeCamera : BikeCamera`. Canonical source:
`src/krusty2/KrustyBikeCamera.{h,cpp}`. Its unit follows KrustyBike.cpp
but is a separate one (its own vector set, below); the file name is ours.
The camera keeps its state and presets in the object behind the global
pointer `0x0056e26c` (declared in `TrackGame.h`), so they survive between
cameras. All bodies below are strict exact.

| Function | Retail VA | Bytes | Behavior |
|---|---|---:|---|
| `$E` | `0x004986b0..0x004987eb` | 8 × 5/60 | `.CRT$XCU` 159-162: zero, x, y, z axes at `0x0067c3c8`, `0x0067c3d8`, `0x0067c3e8`, `0x0067c3b8` |
| Constructor | `0x00497cb0` | 170 | `/GX` frame; slot 62 (restore state) and slot 71 bound statically; resets and copies |
| Destructor / wrapper | `0x00497d80` / `0x00497d60` | 11 / 30 | Explicit empty destructor |
| 23 | `0x00497df0` | 38 | Returns 0 while global +0x3430 is set, else FollowCamera slot 23 |
| 42 | `0x00498130` | 148 | +0x308 = fov/zoom ratio × bike +0x43c × 0.42 (0.55 in state 3), 0 otherwise |
| 34 | `0x00498340` | 612 | BikeCamera slot 34 plus the raw target while view +0x3f8 is set |
| 48 | `0x004985b0` | 249 | FollowCamera slot 48 plus the raw target while view +0x3f8/+0x3f9 are set |
| 52 | `0x00497fa0` | 217 | Keeps a point 3.5 above the subject's ground probe (easing +0x22c), capped at 400 in global modes 3 and 4 |
| 55 | `0x00498080` | 18 | Global +0x14 virtual slot 2 with (0x0b, 0x3f), returned unconverted |
| 56 | `0x004980a0` | 134 | Input 0x0a test; outside state 7 also bike +0x108, axis < -2 and not +0x735 in vehicle mode |
| 58 | `0x004982c0` | 116 | Unless state 6, shows string 0x13b9 + state for 1.5 s through the global +0x570 object |
| 59, 60 | `0x004981d0`, `0x00498230` | 96 / 69 | Save / restore presets in global +0x2934..+0x2940 |
| 61, 62 | `0x004982a0`, `0x00498280` | 19 / 18 | Save / restore the state in global +0x2930 |

Slot 58's frame holds a 0x8c-byte message object and a `char[260]` text
buffer (MAX_PATH), although it asks for at most 0x80 characters.

The KrustyBikeCamera code runs `0x00497cb0..0x004987ec`; its vector set closes
the unit, and KrustyBike.cpp's own set (`.CRT$XCU` 155-158, `0x00491190`) is a
separate one, so the two are different translation units.

## FollowCam.cpp extent and the second wave

FollowCam.cpp runs from `0x00462ee0` to `0x004670fb`, and every FollowCam.cpp
`__FILE__` xref falls inside it. The code before it is FastMath, the text
stream and Fog/FogOff/FogOn, with its own vector set (`.CRT$XCU` 109-112).
FontTexture.cpp's `$E` follows at `0x00467100`.
`SetupFollowCamera` (`0x00463140`), `LoadCameraFile` (`0x004650e0`) and
`Tick` (`0x00465c20`) pass its `__FILE__`.

The unit's own kVec3 set (`.CRT$XCU` 113-116, `0x00466f10..0x004670fb`) is
interleaved with slots 72 and 70. Its vectors `0x0065b438..0x0065b468` are
read only by FollowCam code, so they are now file statics.

This wave adds 13 calibration cases: the point-table append `0x00463520` (`AppendTableEntry`; the subject
setter `0x00463600` is `SetSubject` and KrustyBikeCamera's flyby setup
`0x00497d90` `SetupFlyby`),
set subject `0x00463600`, slot 38 (point-table steering, with its jump
table), slot 49 (camera position), slot 23 (controls) and the eight `$E`.

Slot 40 takes a float, because slot 38 loads its argument as one. So the
FollowCamera and BikeCamera slot 40 cases now use the `@@UAEXM@Z` names.
The 0x344 matrix belongs to FollowCamera, not VehicleCamera.

`FollowCamera.h` also types slot 41 as returning `Vector3` (slot 10 stores
it at +0x29c) and +0x304 as a float (slot 10's blend clock, clamped to 1).
Slot 57 takes a float (slot 10 passes `dt`; VehicleCamera caps it at 0.2).
Slot 70 takes a byte: slot 23 passes the low byte of the game's +0x1c4
(`paused`).

## FollowCamera functions

The tagged definitions of `FollowCamera.h` and `FollowCam.cpp`, in source
order. Matching positions are against the complete retail extents.

### FollowCameraMin

Slot 73 (`UpdateFollowDistance`) and `FollowCameraEase::Update` need the
minimum written as an inline function: a ternary or a `__min`-style macro
reloads the chosen operand, whereas retail keeps it on the FPU stack.

### FollowCameraAbs

Retail takes these absolute values with an `fcom` against 0 and an `fchs`,
which the test-and-negate helper gives; the `fabs` intrinsic would emit
`fabs`.

### FollowCameraEase

The inline `Set` and `Update` of the 20-byte values at +0x27c..+0x298 are
evidence for helper functions in the original. The initializer `0x00463140`
(`SetupFollowCamera`, 520 bytes) is exact: it allocates the +0x294/+0x298 values (FollowCam.cpp lines 0x78/0x79)
and the point table (line 0x88); Tick allocates the other six. `Set`, inlined
by slots 43 and 44, always changes the value and skips the rate (and the
scale reset) when it is FLT_MAX; `Update` eases toward a target by
min(dt, rate) / rate. The initializer matched once the value constructor
stores `value, rate, maximum, minimum, scale` in that order, which slot 10's
six inlined constructions also show.

### FollowCameraPoint

The 44-byte records of the +0x2e4 point table (count +0x2e0, capacity
+0x2dc), written by `SetTableEntry` (`0x00463450`) and `AppendTableEntry`
(`0x00463520`). `SetupFollowCamera` resets both vectors to the zero vector;
slot 38 compares +0x28 (the z of `screenPoint`). The `Vector3` members give
the record an empty constructor, which leaves the dead loop counter that
retail's `new[]` in `SetupFollowCamera` has.

Slot 38 switches on the code that ProjectPoint (`0x0052f340`) writes when it
returns 0, that is, for a point off screen: 1 and 2 turn the yaw one way and
the other, 4 raises the camera (and tilts it when `pitch` is set) and 8
lowers it. Which screen edge each code stands for is not established.

### FollowCameraJoystickDeviceView

FollowCam.cpp's view of the active joystick (ControlInterface +0x0c). Slot 45
tests only the low byte of its slot 4, `GetPovDirection` (`test al, al` at
`0x00463d1b`, `0x004641dc` and `0x004647a6`), while
`PCJoystickDevice::GetPovDirection` (`0x004c3ba0`) returns a full int
(`mov eax, 1` / `xor eax, eax`), as JoystickDevice.h declares it. No caller
expression on an int result tests `al`, so the unit saw a one-byte
declaration;
[NAMING.md](NAMING.md#remaining-views-and-aliases-rechecked-d-e-and-t1-t6-retired-2026-11-28)
keeps the view for that reason.

### FollowCamera::IsLookBackHeld and IsTargetViewHeld

Slots 55 and 56 return one byte: slot 10 uses the `al` of both calls.
KrustyBikeCamera's slot 55 returns ControlInterface slot 2's `int` (tested as
full eax in KrustyBikeCamera slot 56) and FollowCamera's slot 56 returns
KeyboardDevice slot 5's `int`, both with no conversion code, while a `bool`
return adds `neg`/`sbb`/`neg`. So `bool` is ruled out; any other byte type
gives these bytes, and the exact type name is provisional. Both slots are
typed alike.

### FollowCamera::ShouldFollowSubject

Slot 75 is inline in the class: both overrides inline its body, and its
out-of-line copy sits far from FollowCam.cpp, at `0x00404fc0` (see
[VehicleCamera and BikeCamera](#vehiclecamera-and-bikecamera)). It returns
`bool`: FollowCamera's, VehicleCamera's and BikeCamera's bodies emit
`mov eax, 1` / `xor eax, eax`, which VC6 produces for a returned `bool`
expression (BikeCamera's is one `||` expression; separate `return 1`/`return 0`
statements emit `mov al, 1`). Slot 10 uses its `al`.

### FollowCamera constructor

Nonmatching: 100 of 564 bytes (569 compiled). The canonical body keeps
volatile accesses that model retail's decoded write order before a guarded
destination faults ([FOLLOW_CAMERA.md](#followcamera-construction));
the plain store list reaches 511 of 564 but writes later fields first.

Left in the canonical body (15 of 110 instructions differ in the strict
census; the zero stores at +0x274 and +0x2dc sit where retail has them):

- Retail copies kVec3ZAxis into followHeading as one Vec3 assignment
  (`lea edx, [esi + 0x29c]` +0x77, then integer moves +0x8c..+0xad). The
  candidate writes x and y straight to +0x29c/+0x2a0 (ours +0x85..+0x96)
  and z through the `headingZ` float (`fld`, then `fstp [esi + 0x2a4]`,
  ours +0x9c and +0xae).
- Retail pushes the slot-71 call's argument early (`push ebx` +0x42), the
  candidate just before the call (ours +0x130).

Forms tried with the plain store list (564 bytes): every store value, offset
and the slot-71 call, which binds statically to `0x00466e50` as in any
constructor, are right. Storing the
saved state and parameter before the +0x224 copy (120 orders of the five
post-call copies) gives retail's second +0x16c load for +0x254 (418 ->
511). Left in that form: VC6 schedules two zero stores (+0x274, +0x2dc) into the
load-delay slot of the +0x29c global-vector copy, where retail placed
+0x2e4/+0x276. Moving the pair to any of 28 positions (either order)
fills the slot with whichever two stores precede `mov ecx, esi` (515 at
best, after +0x298, which is not retail's store order); moving the
+0x29c copy (29 positions) is worse. All orders of the six statements
after the copy (720) or of the six before the slot-71 call (720) keep a
non-retail fill (526 at best, with more diffs); 0..33 dead int locals
change nothing. s21: `isSettled` as unsigned char instead of bool in
FollowCamera.h (probe only) changes nothing.

Tried on 2026-12-07, none taken:

- One `followHeading = kVec3ZAxis;` in the canonical body, with
  `points`/`isCrashView` through the volatile view or plain: 355 of 564
  (107 of 110 aligned, from 100 and 101). The copy is retail's (`lea edx,
  [esi + 0x29c]` +0x77), but its z store comes straight after the load,
  ahead of the +0x2e4/+0x276 stores, and the slot-71 push stays at the call:
  the volatile accesses keep VC6 from scheduling anything across them. The
  write order differs from retail's: a receiver that faults at +0x2e4 keeps
  retail's z unwritten and this form's written. Run in a copy of the tree,
  tests/test_follow_camera_constructor.py stops it with exit 36, `Guard
  oracle available2c4 atfe0 a5/00` (the z bytes at +0x2a4), where the plain
  negative control also fails, so it is not taken.
- In the plain store list: `SetCameraState(cameraState)`,
  `SetCameraState(kCameraChase)`, `FollowCamera::SetCameraState(0)`,
  `this->SetCameraState(0)` and `SetCameraState(cameraState = 0)` all give
  511; `targetFieldOfView = fieldOfView;` before `lookAheadDistance = 27.0f;`
  gives retail's load before the 27.0 store but 445 (pointCount and
  `mov ecx, esi` fill the delay slots instead); the chained
  `targetFieldOfView = state4FieldOfView = fieldOfView;` 246-295.
- A dead-store ruler of k = 0..90 stores at the body start (vc6-match skill)
  never gives retail's fill: no k aligns more than k = 0 (105 of 110 with the
  ruler stores dropped), and at k = 81 the +0x274/+0x2dc stores still fill
  the z copy's delay slot.
- tools/decl_shift_scan.py on the plain store list in FollowCam.cpp gives
  511 at every k = 0..63, so that fill is not the symbol-arena tie-break.

2026-12-20: shift-normalised 0.830 against the census 0.913 (no
jumps): the census score's partial credit is above the exact-pair count.
The single Vec3 copy of kVec3ZAxis and the slot-71 push placement are the
forms recorded above; nothing new to try.

### FollowCameraTurn and FollowCameraTilt

Slots 38 and 45 turn the yaw (wrapped to [-pi, pi]) and tilt the pitch
(clamped to +-1.55) through these inline helpers, which keep the sum on the
FPU stack. Retail negates a step before adding it, which a negated argument
to the adding helper reproduces and `-=` does not. Slot 45's reverse keys
subtract instead (`fsubr`), through FollowCameraTurnBack and
FollowCameraTiltBack.

### FollowCamera::ProcessCameraInput

Slot 45 (`0x00463a30`) is strict exact since 2026-12-04 (4058/4058; was
4,046 bytes and 927 positions). Its full retail extent is 4,058 bytes,
including the final `ret 8` at `0x00464a07`; the old 4,055-byte estimate
omitted that return. Its complete behavioral and extraction evidence is in
[FOLLOW_CAMERA.md](#functional-build-review-1).
Confirmed from retail: every exit returns `moved` from bl (`mov al, bl`), the
early exits jump to the shared exit 0x004649fe, and each joystick test reads a
copy (`mov edx, [ecx+0xc]`) and reloads the pointer for the call
(`mov edx, ecx; mov ecx, [edx+0xc]`). Three forms, each inferred from the
bytes and each required:

- The pov `float x, y` are declared inside each joystick block. Declared at
  arm scope, VC6 reuses the tested register; inline free/member wrappers, a
  const reference, `!= 0`, casts, a local or reassigned controls pointer and
  type-punned reads all keep it.
- The arms fall through to one `return moved`, and the nonzero-axis exits
  `goto done` just before it. A `return moved` in the override arm folds to
  `xor al, al` with its own epilogue; per-arm returns fold the final return
  the same way.
- The override arm restates `moved = false` (moving the target is not a
  camera move). Without that second definition `moved` loses ebx to the
  1.55 clamp constant and spills to two frame slots (198-250 strict); it is
  placement-sensitive (after the first key query 236, at the end of the arm
  1345). It is a no-op assignment, kept because the bytes require it.

Also needed, from before: the speed blocks name the view's side axis and the
`x * speed` scale (`float xs`), which gives retail's fstp/fmul (a scale local
declared before the axis, or `(x * speed)` inline, is worse); the clamp/wrap
come from inline helpers (they keep the sum on the FPU stack); and the key
queries are macros (with inline helpers VC6 runs out of inline budget and
calls the Vector3 constructor). `unsigned char` (854) and `int` (350) for
`moved` were worse in the old shape.

### FollowCamera::ComputeCameraPosition

Slot 49 (exact) needs the file's vector operators: scaling in place (`*=`,
an `fmul` into the same vector) and a sum built through the constructor
(`+`). MatrixUtil.h's `Vector3` has neither, so FollowCam.cpp defines them,
as bikerace.cpp and RaceStatus.cpp do.

### FollowCamera::TrySettleOnPoint

Slot 36 (`0x00465000`, 209 bytes) is exact. Its result is one `bool`
variable joined at a single `return`: only then does the disabled path store
the zero from al (`xor al, al; mov [esi+0x277], al`). With
`settleChecked = false; return false;` (or `return settleChecked = false`,
storing `enable`, a named local) VC6 propagates the constant and stores the
immediate.

### FollowCamera::LoadCameraFile

Nonmatching: 483 of 1014 bytes (962 compiled), 219 of 283 instructions
aligned. It keeps the access-order
model: the matrix stores follow retail's interleaved order through a volatile
view. Native evidence corrects first-cross float rounding and progressive
matrix-store faults; see [FOLLOW_CAMERA.md](#followcamera-camera-file-loader),
which also lists every inline spelling tried. The previous candidate was 952
bytes / 519 positions. Retail keeps the cross products' components in memory.
The candidate's first side cross (upHint x direction) goes through
CrossProductCall (`0x00515600`, ours +0x212), which gives retail's float
rounding there. Retail expands that cross inline with the up cross (12 fmul,
+0x1d8..+0x2c9) and calls CrossProductCall only for the last side cross. That
inline boundary is the difference: 19 calls against 18.
In the candidate `Vec3Normalize` (`0x005087b0`) normalises a copy out of line,
and one cross product is written inline; which source shape gives retail's
inline boundary is the open question
([MATCHING.md](MATCHING.md#far-near-miss-triage), row 73).

On 2026-12-07 the up vector became a named local normalised in place,
`Vec3 up = FollowCameraCross(direction, side); up = Vec3Normalize(up);`.
Retail passes the address of that local to `0x005087b0` and copies the result
back into the same slot (at +0x2b7 `lea ecx, [esp + 0x5c]`, at +0x2dd
`mov [esp + 0x64], ecx`), which it then passes as `up` to the last cross
product (at +0x316 `lea edx, [esp + 0x30]`); normalising the cross straight
from the call put the result in a slot of its own. With it the frame is retail's 0x18c (from 0x198)
and the score rises from 429 to 483 (217 to 219 aligned); the emu case passes
at 0x27f and 0x7f. Tried at the same time, none taken:

- The first cross inline (`FollowCameraCross`, a d3dvec.inl-style
  `result[0..2]` body, a named `result.x..z` body, by-value parameters; 16
  pairings for the two crosses): 485-525 bytes, but the components stay on the
  x87 stack, and the emu case differs in 350 of 800 cases at 0x27f (none at
  0x7f), the first-cross rounding the call fixes.
- `side` declared with the other locals or at the call, and `up` declared
  before the assignment: 511-515 bytes, the same x87 first cross.
- The forward copy after the first cross (487 strict, but 217 aligned and
  66 differing instructions against 219 and 64) or after the up cross (500,
  but 213 aligned and 70 differing): more bytes fall in place by offset,
  fewer instructions line up.

2026-12-20: shift-normalised 0.526 against the census 0.594 (12 of 14
jumps on target). The difference is which of the two side crosses VC6
expands (19 calls against 18), the inline budget's choice
([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)). No new form; stays.

### FollowCamera::BuildOrientationBasis

Slot 46 (`0x004654e0`) expands the two cross products of its up vector
inline, with the first products bracketed: that puts each `fsubp` between
the load and the store of the previous component's copy, as retail does
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md) section 3). Its normalisation
calls the out-of-line dot product and scale helpers (Math3D.h's call views
describe the same addresses); retail does not expand them there.

Slot 46 now calls the shared `CrossProductCall(const Vec3&, const Vec3&)`
definition in `src/krusty2/CrossProduct.cpp`. Its existing `Vector3`
inputs cross that reference boundary through explicit casts; both types store
three floats at offsets 0/4/8 and occupy 12 bytes. The returned `Vec3` supplies
the same rotation-row stores. The complete 576-byte caller and 91-byte provider
remain strict exact; this removes one missing link name without adding an alias
body. The type names and original math-header ownership remain provisional.
`tests/test_camera_connections.py` checks the native layouts, real
call relocation and all 38 FollowCamera calibration cases. This slice did not
connect the dot and scale call views in the normalisation path.

### FollowCamera::PlayRecordedFrame

Slot 47 (`0x00465720`, 1267 bytes) is exact. It plays the recorded path:
the record matrix times +0x344 becomes the view, and rows 2, 1 and 3 become
the forward, up and position vectors. The products are written `b * a`
(+0x344 element first). With `a * b`, VC6 loads +0x344's element first in
the (0, 0) sum, where retail hoists a(0, 3) above the second matrix copy.
The rows are copied x, y, z through `m[][]` in forward, up, position order.
That gives retail's interleaved eax/ecx/edx copies; operator() or other
orders serialise them.

### FollowCamera::LookAtTargetPoint

Slot 68 copies the 12-byte float triple at +0x2b4, adds 3.0 to its second
component, takes the absolute differences between +0x170/+0x178 and the
triple's first/third components, and calls `0x00460b50` (a cdecl
`float(float)` that returns 0 for 0 and otherwise approximates a square root
by halving the exponent and looking up a table) on the sum of their squares.
+0x258 becomes `((200 - r) / 180) * 60 + 10`, clamped to [10, 70], and the
triple is passed by value to slot 29. `src/krusty2/FollowCam.bindings.json`
binds each VC6 float literal to a retail constant whose value was checked
against the literal, plus the direct call. Names, the triple's type and the
helper's identity remain provisional. Writing `/ 180.0f * 60.0f` without the
inner parentheses lets VC6 fold the two constants into one multiply, which
retail does not do.

### FollowCamera::Tick

Nonmatching: 3659 of 3672 bytes (`0x00465c20`, the per-frame update).
Slots 75 (bool) and 55 (unsigned char) return one byte, as retail uses
their al. The body matches except 13 bytes: retail computes the second
D3DRMVectorRotate call's `&direction` before pushing `&position`, and in
state 5 reserves the 0x00460b50 argument slot (`push ecx`) after the two
squares, not before. Unchanged by /G3-/G5, /Ob2, separate locals, inline
wrappers (for the call, the sum or the rotation), term order, a distinct
variable for the second rotation, or extern/non-static axis vectors.
Source shapes it needs: one function-scope `position`/`target` pair shared
with the first-frame block, `if/else` (not ?:) for +0x2b4, the state 5
deltas as member arithmetic, Set(targetFieldOfView, FLT_MAX) for every +0x294
write, and the store orders below (found by permutation).
The state 5 `push ecx` is placed in the first x87 stall slot of its block
(after the third `fsub`, before `fld st(0)`); retail's slot (after the
two squares) is where VC6 puts it when the block starts at `fld st(0)`,
as in state 7 after its `je` and at every other retail site of the
pattern. No source form moves it: dx/dy/dz as locals (any order, const,
register, function scope), a Vector3 delta, macro or inline squares,
inline subtractions, every association/parenthesisation, a named sum,
an inline call wrapper, double, a switch, a block; /G6 moves it the
other way (before the subtractions). For the rotation, a scoped or
separate result variable, the call's return value, D3DVECTOR casts and
`position = direction * k + target` are all worse.
0..15 dead initialised int locals at the top of the function change nothing.
The canonical body needs no member-pointer or reference-cast workarounds.
The state-5 distance is `dz*dz + dx*dx + dy`: the y delta is not squared in
retail.

2026-12-20 (R): `tools/register_web.py` finds every register on its own
partner (1006 of 1036 aligned); shift-normalised 0.999, all 91 jumps on
target. The 4 differing instructions are in-block order. Confirmed.

### FollowCamera::RefreshCachedTarget

Slot 69 calls virtual slot 57 with a hidden stack return buffer for a
`Vector3`, copies three dwords into +0x2a8/+0x2ac/+0x2b0, then passes the cache
to slot 43. Retail forms the cache address before the call and copies straight
from the returned buffer, so the candidate assigns the call result directly
(`cachedTarget = GetLeadTargetPoint(0);`, slot 57); a named temporary kept the copy in
extra registers.

### FollowCamera::SetCameraState

Slot 71 stores the input at +0x244, calls slot 58, dispatches states 0–4 to
slots 66/65/64/63/60, then snapshots +0x220/+0x22c/+0x234 into
+0x2c4/+0x2c8/+0x2cc before slot 61. State 3 restores +0x258 from +0x2f0;
state 4 saves it. The code already matched; the function's extent includes one
alignment NOP and the 5-entry jump table. Retail has the same layout: all five
entries (`0x00466e77`–`0x00466eb3`) and the table reference resolve to the
retail addresses when each label is placed at its function offset.

## VehicleCamera, BikeCamera and KrustyBikeCamera functions

The tagged definitions of `VehicleCamera.h`, `VehicleCamera.cpp`,
`BikeCamera.cpp` and `KrustyBikeCamera.cpp`, in source order.

### VehicleCamera::IsSubjectCrashed

Slot 74 is inline in the class: its out-of-line copy (`0x00417490`) is
emitted next to BikeCamera's code. It needs a named `bool` local for
`setne al` to land straight in the return register.

### VehicleCamera::LookAtTargetPoint

Slot 68 (`0x0052bcf0`, 684 bytes, exact) matches with two source facts:
retail divides by 32.2 and multiplies by 1.5 separately (VC6 folds the
constants of a plain `y / a * b`, so the quotient is cast to `float`; the
division reads the reciprocal `__real` at `0x00550790`), and the
0.19 lift reads `(heading * lead).y`, the y of the vector product, not a
fresh `heading.y * lead`.

### VehicleCamera::ComputeFollowHeading

Slot 41 (`0x0052c030`, 1240 bytes, exact) is the followed heading. In
vehicle mode below |speed| 10 it blends the vehicle's +0x88 × max(+0xbc,
0.01) towards slot 33's velocity (negated unless vehicle +0x440) by
|speed| / 10, flattens it, normalises it in place and eases it from +0x29c
with weights 0.82/0.18. Faster, it uses the velocity with y halved and
eased. Outside vehicle mode it takes the first axis from `0x004fc4f0` of the
target's model, or the z axis. Two source facts:
- The lead weight is `/ 10.0f`. VC6 turns it into a multiply by the
  reciprocal constant `0x005511cc`, not the literal 0.1f at `0x005507d0`.
- The normalisations are written out in the body, with the squared length
  from an inline `LengthSquared(const Vector3&)`. Then the slow branch scales
  x as `fld x; fmul st(1)`, as retail does. An inline normalising helper, or
  a squared length written in the body, gives `fld st(0); fmul x`.
The weights `0x00558d64`/`0x00558d68` are literals (`__real` constants
placed after the vtable).

### VehicleCamera::ComputeLookAheadPoint

Slot 35 (`0x0052c510`, 1267 bytes, exact) tests its `a` argument as a byte,
so FollowCamera.h declares it `unsigned char` (slot 48's int argument still
passes without conversion code); +0x2d8 is a float. It matches when `direction` is
scaled through one pointer in both range arms and the short range is
written `scaled->x *= (range *= 0.25f)`. Retail's reach product takes x as
`fld x; fmul st(1)`, which VC6 emits only when nothing stored
`direction.x` directly earlier in the function. The short range takes x as
`fld st(0); fmul x`, the form of an assignment expression's first use
(docs/compiler/PATTERN_CORPUS.md section 6, rules 5 and 6).
The `Length` helper it inlines sums the squares as `(x*x) + y*y + z*z`, as
retail does.

### VehicleCamera::TrySettleOnPoint

Slot 36 (`0x0052cc80`, 573 bytes) is exact. Its tolerances are 10 while
vehicle +0x434 > 0.1, else 0.01, and it returns +0x274 as the bool result
(so +0x274 is `bool`). Like FollowCamera slot 36 it needs `bool result`
joins: one for the low-speed path (`force` gives false, otherwise +0x274)
and one for the disabled path (`force` gives true, otherwise false stored
to +0x277). With constant returns VC6 stores the immediate and cross-jumps
the final `return false` into the stored path's tail, where retail
materialises the 0 in al (`xor al, al; mov [esi+0x277], al`) and keeps a
separate final tail.

### VectorX, BikeCameraDot and KrustyCameraDot

BikeCamera's and KrustyBikeCamera's slot 34 (GetStateFiveFollowPoint) share
an inline dot product summed `z + (x + y)` that matches only with the
returned vector's x read through a by-value accessor (`VectorX(a) * b.x`):
retail loads that x before the member's but the y and z products the other
way round, and no term order, grouping, operand order, `operator[]`,
parameter form or reference local gives that with plain member access. Each
file defines the pair.

### KrustyBikeCamera::Tick

Slot 10 (`0x00497e20`, 352 bytes plus a 6-entry jump table) is a near miss:
337 of 376 bytes with the jump table (2026-12-07). It picks
its view from the global's +0x558..+0x568 objects by +0x2d74 (case order 2, 3,
0, 1/5, 4 in the code). While the view is available it drives FollowCamera
slots 46 and 47 from it; slot 46's up vector is the unit's y axis
(`0x0067c3e8`) and the latch is a file static at `0x0067c3f4` (no
initialisation guard).

Everything up to the second `0x004210f0` call (WriteRelativePositions)
matches. From there to the end VC6 rotates the scratch registers: retail
builds the arguments in ecx/eax/edx exactly like the first call and uses edx,
ecx, eax in the tail; VC6 uses ecx/eax/edx/ecx, and eax, eax, edx in the tail.

The byte counts below are those measured in the former sample (with the
2.0 constant bound); none moved the register rotation.

Declaring the locals at the top, in the block, in either order or as an
array, an else form, a named bool for the +0x18e test, a local for
+0x560 and a named int switch value all leave it unchanged.
Also unchanged: 0..15 dead locals, 0..12 file-scope declarations (prototypes,
structs, statics, inline functions) before the function, a Vector3 pointer for
slot 47, a float local for the height, `2.0f + y`, explicit this-> calls, a
local for cameraState, `== false`, and the tail nested in an else. A view
local for the second call and setting the flag last are worse.
All at 337: `= 1` for the flag, casts on the slot 46/47 vector
arguments, `!= 0` and `== 0` tests, `== false`, an empty-then-else form,
a `starting` bool local, and dead statements (a discarded load, an unused
int, a scoped pointer) ahead of the second call. The rotation also
reaches the restore tail in the other branch.
Also at 337: pointer, reference and up-axis locals for the
vector arguments, event/view/game locals, float and reference locals in
the tail, a comma return, `BikeCamera::` on the three direct calls,
inline wrappers for them and a local for the static flag. Clue: with the
0x004210f0 call made virtual (380 bytes, so not retail's direct call)
every later register matches and only that call and the last Tick's
`mov ecx, [frameTime] ; push ecx ; mov ecx, esi` differ, so retail has
exactly one more live temporary at that direct call.
An argument-order sweep (2026-11, all 337): the event, racer,
position, height and pending-view reads through inline accessors (by
reference and by value), inline wrappers around WriteRelativePositions,
an int-returning view of 0x004210f0 with the result in a dead local or
tested in an empty if, every order of the flag store, the first call and
BuildOrientationBasis, the PlayRecordedFrame result in a bool local,
through this->, as a comma return or tested, and an `int result = 1`
local. Probe only: a virtual view of the FIRST 0x004210f0 call fixes
every later register (14 instruction diffs, sizes shift); virtual at the
second call does not (19).
At 313 of 376 with the table (33 renderings, the same code):
the static flag copied into a bool or int local (declared with the copy
or assigned inside the test) and that known-zero local passed as the
first call's last argument, stored back negated, or selected through a
ternary. The call ahead of the flag store is far worse (150).
At 337: a Vector3-derived local type with its own empty constructor
for either or both vectors, in either declaration order; with a destructor
as well the function gets an EH frame (412 bytes).
2026-11-28 (all 337, the same 23 differing instructions): `&first.x`
style member addresses for slot 46's or the first call's vectors, a
`Vector3 v[2]` array addressed as `&v[i]` or `v + i`, the call on
`raceView` without the BikeRace cast, a `(void*)` event argument, the flag
set as `!flag` or `flag++`, `2.0f + y`, a comma expression after slot 46
and an empty-then-else test.
Also 2026-11-28: the shared tail duplicated into the earlier arm with its
own `return` (both arm orders) is not tail-merged here (380 bytes, 32-33
differing instructions). 2026-11-29: a tail copy ending in `return 1` in the
pending-view arm alone (404 bytes), in the restore arm alone (400) or in both
(428) is not merged either.
2026-12-07: the block-scoped-temporary lever of ProcessCameraInput, as a
`position`/`direction` pair declared in the first-use block and another for
the second call (either declaration order in each): VC6 then keeps four
Vector3 slots (frame 0x30) and the rotation is unchanged (329). A
zero-offset upcast of the event argument in either or both calls stays at
337; a function-local static flag is worse (29 differing instructions).
2026-12-19 (strict of 376, kept 337): the network start view written as
`if (s_networkStartViewActive) goto follow;` with the label before the
shared WriteRelativePositions call, and `raceView` copied into a
`BikeRace* view` local for that call, both 313.
0x004210f0 has no absolute reference in the image, so it is in no vtable;
retail's direct call is not a qualified virtual call.

2026-12-20 (R): `tools/register_web.py` finds web swaps of eax, ecx and
edx (85 of 95 aligned), with `this` in ecx where retail has edx at 5
operands; shift-normalised 0.804. The forms above cover the call setup.
Confirmed.

## FollowCamera construction

`FollowCamera::FollowCamera(int)` is the first function of [FollowCam.cpp](../src/krusty2/FollowCam.cpp) (retail `FollowCam.cpp`),
with a `//! nonmatching` tag ([FOLLOW_CAMERA.md](#followcamera-constructor)).
It preserves the existing class
declaration and fixes an observable partial-write ordering discrepancy.

### Identity, extent and source status

The complete retail function occupies 564 bytes at `0x00462ee0`, ending with
`RET 4` at `0x00463111` through `0x00463113`. Twelve padding NOPs precede the
next function at `0x00463120`; they are not part of this constructor. The two
direct calls are `0x00462f03 -> 0x004bed80` (PCCamera construction) and
`0x0046302e -> 0x00466e50` (FollowCamera slot 71).

Raw COL type names and base descriptors establish the zero-offset,
nonvirtual chain VehicleCamera, FollowCamera, PCCamera, Camera, GameObject,
BaseObject. The FollowCamera primary table is `0x0055282c`; the existing
declaration has size `0x384`. The complete strict 137-byte VehicleCamera
constructor at `0x0052b920` passes its unchanged primary receiver and flags
to this constructor, then installs its own table at `0x00558c30`.
This supports the constructor call boundary independently of a shared address.
Individual semantic field names remain reconstructed names.

The plain store list, kept as the negative control
`tests/fixtures/follow_camera_constructor_plain.cpp`, emits 564 bytes with
511 matching resolved positions. The canonical body emits **569 bytes with
100 matching resolved positions** against the complete 564-byte retail
function. Neither is strict.

The retained negative control compiles that plain constructor and runs the
same current fixture. It must fail with exit 36 at the independent partial-write
oracle for `0x2c4` writable receiver bytes. The original compiler schedule
writes later fields before the retail `points` write at `+0x2e4`, changing both
the first fault and the object prefix left behind. The new source uses a small
set of explicit volatile accesses to model the decoded write order. This is
an observed-behavior reconstruction, **not evidence that the original members
had volatile types**. The stored values are unchanged.

### Actual initialization and unwind closure

The native test compiles actual GameObject, BaseObject, MemTag, MatrixUtil,
GraphicsState, FastMath and VectorCalls source. Camera, PCCamera and FollowCamera
validation units retain the actual constructor, destructor and reached slot
bodies. Their unrelated virtual bodies terminate the test immediately if
reached; these validation-only boundaries are not game implementations.

The 27 complete strict checks comprise:

| Source behavior | Retail extents |
| --- | --- |
| Camera constructor/destructor | 402 / 37 bytes |
| PCCamera constructor/destructor | 25 / 5 bytes |
| GameObject constructor/destructor/AppendClassName | 149 / 97 / 201 bytes |
| BaseObject constructor/destructor | 16 / 7 bytes |
| DebugMalloc/DebugFree/DebugRealloc/DebugMemcpy | 57 / 96 / 256 / 35 bytes |
| IdentityMatrix | 71 bytes |
| VehicleCamera constructor caller | 137 bytes |
| FollowCamera slots 58, 61, 66, 71 | 1 / 1 / 41 / 192 bytes |
| Four initializer wrappers and their four bodies | 5 / 60 bytes each |

Extracted helper comparisons retain complete bytes, relocation destinations
and associated EH data. Compiler-local labels are compared by actual section
contents and offsets, not accepted merely because their names differ.

The reference constructor runs from the hash-pinned retail image in the private
test executable. Its two direct calls and three relevant virtual entries are
redirected to the same verified source helpers used by the candidate. Its EH
handler jump is checked before redirection to the linked VC6 runtime, and its
cleanup jump is checked before redirection to the actual PCCamera destructor.
The test flushes the instruction cache after these reference-only patches.
This is a shared-strict-helper differential test, not an untouched retail
helper graph. Production source performs no retail mapping or dispatch.

The raw retail unwind record has one state. The first `isPlaced` write at
`+0x275` occurs before the state becomes zero. A fault on that write leaves
the allocated name and FollowCamera vptr in place. Later tested write faults
run the actual destructor chain, free the name and end with the BaseObject
vptr. Both outcomes have independent ownership and prefix-state assertions.

### Allocator boundary and known excluded hazard

The complete MemTag object is checked against a validation build under exactly
three CRT import substitutions: `malloc`, `free` and `_msize`. The wrappers call
the actual linked native CRT for successful allocations, frees and size queries;
they record requests and ownership and can return NULL or throw at a selected
allocation boundary. They do not enlarge allocations or replace game allocator
logic. Full game helper bytes and relocations remain unchanged under those
three substitutions.

Normal construction requests 1 byte, then 12 bytes for `GameObject,` and its
terminator, frees the first block and retains the second. Requested-size versus
actual-size accounting is compared as implemented, including negative deltas
where applicable. Test cleanup releases surviving allocations only after the
observable state has been captured.

The finite failure matrix covers first-allocation NULL and exceptions at each
of the two allocation boundaries. A throw at the second boundary leaves the
first allocation alive; that observed leak is preserved and independently
checked. These throws are scripted CRT-boundary behavior, not a claim about
ordinary native `malloc` throwing this exception.

**Second-allocation NULL is excluded from native execution.** The actual
DebugRealloc failure path returns the original allocation. AppendClassName then
needs 12 bytes, whereas the actual CRT extent of the initial 1-byte request can
be only 8 bytes. Running that path would overwrite the CRT heap. This is a
decoded hazard in the existing behavior, not a validated successful allocation
case. No oversized replacement allocator or production repair hides it.

The linked CRT backend is shared by both sides. Complete identity of the retail
CRT allocation, string and exception-runtime internals is not claimed.

### Native validation

The retained test passes **7,392 scenarios** across all twelve combinations of
masked x87 exceptions, 24/53/64-bit precision and nearest/down/up/chop rounding:

| Matrix | Cases | Independent assertions |
| --- | ---: | --- |
| 32 prepared byte patterns and eight flag values | 3,072 | Complete initialized/unwritten object bytes, return value, vptr, name and allocation lifecycle |
| Every writable size from `0x220` through `0x384` | 4,284 | Full guarded page, decoded store prefix, exact first fault address and access kind, completion and unwind ownership |
| First allocation NULL; throws at first and second allocations | 36 | Partial base state, exact failure classification, vptr, allocation requests/events, retained/leaked blocks and accounting |

The guarded-size matrix contains 3,504 access violations. First-allocation NULL
adds twelve access violations; the other allocation cases produce 24 scripted
C++ exceptions. Ordinary successful cases explicitly require completion.

The independent expected object is built from field values and the decoded
store sequence, without executing either constructor. Whole prepared object
storage and the complete 4 KiB guarded page are compared. Pointer observations
that identify native versus retail vtables or separately allocated name blocks
are classified explicitly; this is not raw heap-address identity. Allocation
events also capture the accessible object prefix at each boundary.

The guarded domain guarantees at least `0x220` writable bytes, so the base
camera initialization prefix is available. It does not establish arbitrary
invalid receiver behavior, arbitrary allocator failures, or full object lifetime
outside the reached graph. `_fpreset` and the selected precision/rounding mode
are applied before each run to prevent fault-abandoned x87 temporaries from
affecting the next scenario. Unmasked floating-point exceptions, full fault
register/x87-stack context and exception resumption are not compared. The
constructor's reached arithmetic uses the tested fixed initialization constants;
this is not arbitrary floating-point gameplay coverage.

### Object and storage preservation

The canonical unit's complete object (**120 nondebug sections, 469
relocations**) is pinned and reproduced by the ordinary game compile
command. Its filename normalization covers only `FollowCam.cpp`.

The validation unit (the unit's includes, the four file-scope vector
statics and the constructor) has **31 nondebug sections and 139
relocations**: the FollowCamera table/RTTI and constructor EH artifacts,
60 bytes of writable private BSS and 16 bytes of `.CRT$XCU`. The four
vector objects are at BSS offsets 0, 32, 48 and 16 for zero, X, Y and Z.
All eight initializer functions are strict; their CRT entry targets and
destination offsets are checked. The constructor body is compared with the
canonical unit's. No compiler profile override or matching-only code
arrangement is used.

### Reproduction

With `VC6_ROOT` and `MCM2_EXE` pointing to authentic local inputs:

```powershell
$env:PYTHONPATH='.;tests'
python tests/test_follow_camera_constructor.py
```

The retail SHA-256 is
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.

#### Functional build review

The constructor compiles as part of FollowCam.cpp in the functional
build.

Actual-path constructor, loader, tick, controls and D3DIM connection tests pass.
Evidence covers the complete constructor and finite helper, allocator, guard
and unwind domains above; it does not establish a linked game, integrated camera
startup, menus or racing.

## FollowCamera control handler

`FollowCamera::ProcessCameraInput(bool, float)` (slot 45) is in [FollowCam.cpp](../src/krusty2/FollowCam.cpp) (retail `FollowCam.cpp`),
in retail order. It is strict exact (4,058/4,058) since 2026-12-04; its
`//! codegen` tag links the inferred forms
([FOLLOW_CAMERA.md](#followcameraprocesscamerainput)). The input macros
(`FOLLOWCAMERA_KEY`, `FOLLOWCAMERA_CONTROLS`) and the turn/tilt angle helpers
sit just above it. The slot name remains provisional.

### Complete extent and preserved source

FollowCamera's primary vtable at `0x0055282c` names `0x00463a30` in slot 45.
Complete retail decoding ends at `0x00464a0a`: **4,058 bytes**, including the
final `ret 8` at `0x00464a07`. Six NOPs separate it from the next function at
`0x00464a10`. Every branch reaches an instruction boundary inside the full
body. The older 4,055-byte estimate stopped immediately before that final
return and is not used as the behavioral extent.

The function makes **33 indirect calls**: 30 call sites for ControlInterface
slot 3 and three for the active joystick's slot 4. It has no direct calls,
local EH registration or cleanup funclet. All camera/vector arithmetic is
inside the compiled body and its inlined helpers.

VC6 SP3 emits **4,058 bytes**, strict exact against the full 4,058-byte
retail body (it was 4,046 bytes with 927 matching positions). The historical
truncated 4,055-byte comparison reports 4,055 positions; the regression
records that comparison separately. No function extent is shortened to match
the candidate.

The persistent test compares the validation unit's complete body (the
unit's includes, the vector operators, the input helpers and the handler)
with the canonical unit's, including named relocation sites, types and
addends, and checks every emitted floating-point constant against retail.
The validation unit defines only the handler, has no CRT initializer, and
imports only `LpGame` and the normal CRT floating-point marker.

### Functional build review

Inactive calls clear the settled flag and return false without accessing the
game's controls. Active non-override calls in camera states 3, 6 and 7 set
settled and return false. With override and target movement enabled, keyboard
and joystick input translate the cached target. Otherwise state 5 moves the
camera position, while the remaining states adjust pitch, yaw and follow
distance. Input follows the observed short-circuit order for alternate keys.

The handler retains the 0 and 6.5 target-distance guards, the change in turn
rate below distance 50, the minimum follow distance of 7, pitch clamps at
approximately ±1.55, and the single-step yaw wrap by approximately 2π.
Successful nonzero joystick axes return before the two joystick-button
queries. Override target movement deliberately still returns false; this is
the retail behavior, not a newly inferred success convention.

`tests/test_follow_camera_controls_behavior.py` runs **195,339 native
scenarios** against the hash-pinned complete retail body. The validation unit and the
canonical unit are compiled with authentic VC6 SP3 `/O2`. The separate fixture uses
`/Od` because VC6's optimizer crashes on its callback setup. The production
candidate and mapped retail body are not patched or wrapped with replacement
implementations; virtual input tables are the only scripted dependencies.

The test compares all 0x384 camera bytes, all scripted game/control/joystick
storage, ordered callback arguments and receiver identity, callback-entry and
final state, return values, exception/fault details and final x87 status. Its
bounded storage views do not claim complete runtime objects for the external
input interfaces. Coverage includes:

- Every 10-bit input mask, all four override/moving-target combinations,
  camera states -1 through 8, and absent, failed, zero-axis and nonzero-axis
  joystick cases.
- Exceptions and mutations at every callback in representative complete
  branch traces. Mutations change camera parameters and branch fields,
  switch the global game/control pointer, replace or remove the active
  joystick, and clear the global game pointer.
- Distance and angular thresholds, signed zero, varied finite time steps,
  minimum/maximum subnormals, minimum normals, maximum finite values and
  masked arithmetic overflow, under all four x87 rounding modes. An additional
  16,384 deterministic finite cases vary the input masks and float bit patterns.
- Invalid game/control pointers and invalid control/joystick vtables, comparing
  read-fault addresses `0x14`, zero, `0x0c` and `0x10` respectively.

Independent assertions establish inactive and excluded-state behavior even
with an invalid global game pointer. Separate cases require an upward
state-5 movement to add exactly 300 and return true, while upward override
target movement adds exactly 300 and returns false. These assertions protect
against an inert or identically miswired comparison.

This finite evidence supports explicit **reviewed-nonexact** functional build
admission. No actual DirectInput devices, concurrent input updates, rendering
or complete camera lifecycle are exercised. NaN-payload equivalence for
arbitrary input states is not established.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_follow_camera_controls_behavior.py -v
```

## FollowCamera camera-file loader

`FollowCamera::LoadCameraFile` supplies the flyby camera resource path reached by
`KrustyBikeCamera::SetupFlyby`. It is in [FollowCam.cpp](../src/krusty2/FollowCam.cpp) (retail `FollowCam.cpp`), in retail
order, with a `//! nonmatching` tag
([FOLLOW_CAMERA.md](#followcameraloadcamerafile)): its behavior has finite native
evidence, but it is not byte-exact.

### Identity and complete extent

The complete retail method is **0x004650e0, 1,014 bytes**. Its final `ret 4` spans
0x4654d3..0x4654d5; the following ten NOPs precede the next function at 0x4654e0.
The retained regression decodes all instructions, all 18 direct calls and every
branch destination. No indirect call occurs in this method.

The independently strict 81-byte `KrustyBikeCamera::SetupFlyby` at 0x497d90 calls
`SetupBikeCamera` first. On success it pushes the literal `FlybyCam.vue`, restores
its saved primary receiver to ECX, and calls 0x4650e0. Raw COL/type names and base
PMDs for FollowCamera and KrustyBikeCamera corroborate the zero-offset inherited
receiver. This is stronger than identifying a method from address proximity.
The test compiles the actual headers: FollowCamera size 0x384, frameCount+0x334,
frames+0x338, trailing-values pointer+0x33c, Matrix4 size 64, stream size 0x134,
and four-byte LoadCameraFile member pointer. Semantic field names remain inferred.

The loader counts lines with a case-insensitive six-byte `CAMERA` prefix, allocates
64 bytes per matrix and four bytes per trailing value, seeks to the stream's slice
start, and parses each matching line in a second pass. It constructs a basis from
two input vectors, reads input coordinates in x/z/y order, stores the position and
trailing scalar, then destroys the temporary stream. Successfully replacing old
frame/value pointers does not free those old arrays. The source preserves this
retail behavior rather than introducing an ownership policy.

### Two observed behavior corrections

The old candidate emitted 952 bytes with 519 resolved matching positions
against the full 1,014-byte target. Connecting its local Vector3 math values to the
existing Vec3 normalization/cross providers preserved every old raw instruction
byte and call offset under those two proved math-name changes.

That candidate nevertheless retained extra x87 precision in its first inline cross
product. Retail stores the three first-cross components to float at 0x4652e0,
0x46530d and 0x46532e, then reloads those values for the second cross. The retained
old-math negative control reproduces seed 2's second matrix m[0][0]: retail
`0xbd180a5c`, old candidate `0xbd180a57`. The correction calls the existing strict
`CrossProductCall(upHint, direction)` to materialize the three float components.
The math-only candidate emitted 976 bytes with 439 matching positions.

A progressive output guard exposed another difference: when only the first matrix
float is writable, retail next faults at frame+4, while the math-only candidate
faults at frame+8. The final source explicitly models retail's 16 matrix-store
order through a volatile output view. **This is reconstructed observable access
ordering, not evidence that the original matrix type was volatile.** Both the
fault address and every readable output-page byte are checked independently.
Normal successful matrix values remain unchanged.

The final body is **962 bytes with 483 resolved matching positions**, still compared
against all 1,014 retail bytes (980 and 429 before the up vector was normalised in
place, [FOLLOW_CAMERA.md](#followcameraloadcamerafile)). The score decrease is disclosed and justified by
observed behavior; no extent is shortened and no match-score source contortion,
assembly, machine-code embedding or production retail dispatch is used. The test
retains both negative controls and requires their exact known failures under the
current harness. A failing control stops early; it does not execute every case.

#### Inline first-cross forms ruled out

Retail expands the first cross inline: it stores each component to float in a
temporary, copies the temporary into the side vector, and reads the temporary
for the second cross. It calls 0x515600 only for the final `cross(up, forward)`.
Every inline form tried leaves the first cross on the x87 stack, or drops its
stores as dead, which brings back the extra precision. None of these forms is
retained (952-960 bytes, 489-520 strict positions):

- **Helper bodies:**
  - the constructor-return helper, with or without parenthesised first
    products
  - a named `Vec3 r` filled component by component
  - d3dvec.inl's `result[0..2]` indexed form
  - an out-reference `CrossInto(r, a, b)` helper
- **Call sites:**
  - `side` declared at the call versus assigned later
  - the forward copy placed before versus after the cross
  - crossing with `forward` instead of `direction`
  - `up` as a separate local normalised in place

### Source helpers, CRT and exception boundaries

The native test executes actual source stream construction (77 bytes) and destruction (15 bytes),
Open (957 bytes), FindArchive (57 bytes), IsValidFile (209 bytes), SetBufferSize (39 bytes), Tell (63 bytes), ReadByte (224 bytes)
and ReadLine (229 bytes). Complete extracted bodies equal their full canonical objects,
including relocation destinations, and are strict against retail. ResourceManager
FindItem (133 bytes), IsEncoded (20 bytes) and ReadXorDecoded (115 bytes) are also strict linked closure;
the plain-file/null-resource-manager cases do not exercise their archive/encoding
branches. AddArchive and WriteHeader are explicit fail-fast *unreached* fixture
boundaries; no executed game helper returns a scripted result.

The graph uses the already reviewed nonexact stream CheckHeader (176 versus 186 bytes)
and Seek (695 versus 702 bytes). Their complete source bytes and named relocations equal
the canonical stream source. Both loader runs share these helpers; this is not an
untouched retail stream graph. Vec3Normalize (150 bytes), CrossProductCall (91 bytes),
FastInvSqrt (107 bytes) and its table initializer (74 bytes) execute as strict actual source.
The table is initialized by its real initializer before loading.

Real native VC6 file I/O and `sscanf`/`_strnicmp` execute on a temporary private
file. Full 52-byte sscanf and 257-byte strnicmp bodies are relocation-strict against
retail; their complete linked native bodies and destinations are checked in each
executable. This identifies those bodies, not the entire CRT parser, locale,
allocator or filesystem implementation. Both reference and candidate use the same
actual native CRT. The private reference alone redirects verified direct calls to
these source/CRT helpers and native EH runtime; the candidate remains separately
compiled and unpatched. Constructor/destructor adapters invoke the actual source
members and do not replace their behavior.

Retail has one constructor unwind state, no try blocks. FuncInfo 0x560cf8 points to
the 26-byte action at 0x54aba0, which calls diagnostic delete with the allocated
stream, FollowCam.cpp and line 0x3c7. Handler 0x54abba is 10 bytes and jumps to
`__CxxFrameHandler`. Progressive constructor guards execute this actual cleanup:
partial initialized bytes are preserved, diagnostic delete runs once, allocation
is released, and the camera remains unchanged. Later allocation faults/throws
have no stream-cleanup state and retain the open stream. The fixture snapshots
that state before closing the FILE solely for test isolation.

Debug allocation is the explicit scripted boundary: four deterministic 8,192-byte
blocks, selected NULL/C++ failures, and guard-page destinations. Allocation line
arguments and complete source/retail diagnostic filenames are validated before
normalizing their different path identities. Allocation/delete event snapshots
record ownership fields; final snapshots cover all prepared camera/heap/page and
preexisting-buffer bytes. They are not a transcript at every internal instruction.

### Finite native matrix

The retained test passes **1,551 cases**:

- 1,000 deterministic moderate finite files with zero through four CAMERA records.
- 12 exact unit-basis/position/scalar oracles across three x87 precision settings
  and four rounding modes, plus 384 varied files across those same 12 settings.
- One successful overwrite of preexisting frame/value buffers; three Open failures
  (missing/empty/null path), plus one failed Open preserving preexisting buffers.
- Three NULL allocations and three C++ allocation throws, one at each allocation.
- 97 progressive guards: 78 constructor boundaries, 17 matrix boundaries and two
  trailing-value boundaries. The 94 faulting cases assert write address and full
  readable-page prefix independently; the three full-size cases complete normally.
- 44 well-formed text-shape cases: case-insensitive prefixes, skipped/blank lines,
  CRLF/LF/no final newline, and long ignored suffixes across ReadLine boundaries.
- Three reached allocator mutations that alter frameCount or the matrix destination;
  independent oracles verify the subsequent allocation size, pointer and writes.

Ordinary cases require completion with no exception. Independent oracles check
frame count, exact unit basis, position (1.25, 2.75, -3.5), trailing value 4.5, zero/one matrix
slots, allocation sizes/order, ownership and preservation of old buffers. The
three NULL-allocation cases independently assert AV and ownership, while their
precise fault addresses are compared differentially. Progressive guards provide
the stronger independent access-address and partial-write oracles. The same two
runs compare all prepared storage, exception kind/access/address, final x87 status
and control word without float tolerance.

All floating-point exceptions are masked. Random components are moderate finite
decimals (approximately [-327, +327]); this does not prove arbitrary raw bits,
NaNs/infinities, overflow, unmasked exceptions, full exception register context or
resumption. Each CAMERA record supplies all ten parsed floats. Malformed/truncated
records with unwritten sscanf outputs are excluded. The second pass sees a fixed
file and bounded record count; concurrent file changes are not modeled. Archive,
encoded and write paths are excluded. Prepared raw camera storage does not prove
full camera construction, integrated flyby startup, menus or rendered frames.

### Validation unit and compiler artifacts

The behaviour test links a validation unit named `FollowCam.cpp`: the
unit's includes, the `CrossProductCall` declaration, the loader's vector
helpers and LoadCameraFile, all sliced from the canonical file. It has nine
nondebug sections and 37 relocations, including the normal emitted 48-byte
vector-constructor iterator COMDAT and constructor EH metadata; the iterator
is a compiler artifact, not a recovered retail method. No initializer or
global runtime storage is introduced. The canonical unit's complete object
(120 nondebug sections, 469 relocations) is pinned as well and reproduced by
the game compile command. Only verified `FollowCam.cpp` filename
identities are made portable.

The clipper and visibility regressions pin the complete FollowCam.cpp
object too.

### Functional build review

Native behavior evidence is finite; the function remains nonexact.

Reproduce from repository root with private inputs:

```powershell
$env:VC6_ROOT = "$PWD/work/vc6sp3-disc"
$env:MCM2_EXE = "$PWD/work/game/mcm2.exe"
$env:PYTHONPATH = '.;tests'
python -m unittest discover -s tests -p test_follow_camera_load_file.py -v
```

## FollowCamera per-frame update

`FollowCamera::Tick(float)` (slot 10) is in [FollowCam.cpp](../src/krusty2/FollowCam.cpp) (retail `FollowCam.cpp`), in retail
order, with a `//! nonmatching` tag
([FOLLOW_CAMERA.md](#followcameratick)). The behaviour test links a
validation unit named `FollowCam.cpp` holding the file's vector statics,
the vector operators and Tick, all sliced from the canonical file.

### Retail extent and source preservation

The primary FollowCamera vtable at `0x0055282c` has `0x00465c20` in slot 10.
Full decoding of that function reaches `ret 4` at `0x00466a75`, ending at
`0x00466a78`: **3,672 bytes**. Eight alignment NOPs follow it. Every branch
destination is an instruction boundary inside the full extent. Sixteen direct
calls reach terrain sampling, Direct3DRM rotation, camera frame/FOV setters,
`FastSqrt`, debug allocation and the base camera tick. Other calls use the
decoded camera slots and ControlInterface slot 3. The function has no local
EH registration or allocation cleanup funclet.

Authentic VC6 SP3 emits 3,672 bytes with **3,659 matching positions**. The
remaining 13 bytes are the existing instruction-scheduling differences near
the second rotation argument setup and the state-5 square-root argument setup.
The candidate's arithmetic and control flow were not rewritten to improve the
score. The test checks the full extent and the exact set of differing offsets.

Forms that leave the 13 bytes in place (3659) or are worse: a pointer local for
either argument of the second `D3DRMVectorRotate` (3659), the first rotation's
result passed as the second one's argument (677), scaling through the returned
pointer (3553), a `yaw` local (497), a `float sum` local for the whole
square-root argument (966), and partial-sum locals, regrouped or reordered
terms in that argument (3659). Retail's two differences are both argument
scheduling: `lea ecx, [esp + N]` ahead of `push eax` in the second rotation,
and the square-root argument's `push ecx` after the two squares.

The regression compares the validation unit's complete Tick bytes and named
relocations, including addends, with the canonical unit's. Only the
`__FILE__` literal, identified by its contents, is named portably: its
mangled name encodes the unit's path.

The validation unit's eight axis initializers (wrappers and bodies
`0x00466f10`..`0x004670c0`, 5/60 bytes each pair) are strict. The regression
checks the four ordered CRT entries and every emitted four-byte floating
constant against its retail value.

### Functional build review

The operation places an unplaced camera, obtains heading and followed target,
handles crash-view restoration, and asks the virtual camera controls for the
desired aim and position. It allocates the six missing easing objects, updates
target and position easing, blends transitions, applies camera modes and FOV
limits, and invokes the base camera tick only when this camera was current at
entry. The state-5 distance expression intentionally adds **unsquared `dy`**
to the two squared horizontal deltas, as retail does. Mode restoration,
one-byte virtual results, global input-pointer reloads and the ordering of
allocation/ownership stores remain unchanged.

`tests/test_follow_camera_tick_behavior.py` compiles the validation unit
and actual `FastMath.cpp` with `/O2`. It separately compiles the
private fixture with `/Od` because VC6's optimizer crashes on that fixture's
large callback-table setup. Both `FastSqrt` and `InitFastSqrtTable` are checked
strict before the source implementations execute with the initialized table
on both sides. They are not numerical approximations supplied by the fixture.

**674,335 native scenarios** compare all camera bytes, all easing and allocated
storage, ordered callback arguments, callback-entry and final storage, return
values, access-violation details and final x87 status. Scripted render-target,
subject, game and control storage is compared in full within the declared
fixture bounds; this does not claim complete runtime objects for those views.
Coverage includes:

- State values -1 through 8, current/inactive cameras, all 512 tested flag
  combinations and all 64 virtual-result masks, with initial placement and
  allocation paths.
- Mutations and C++ exceptions at every callback in representative complete
  branch traces, including all six allocations. Mutations switch the global
  game/control pointer and the render target's current camera, exercising the
  observed reloads and the cached entry-time current-camera decision.
- All four x87 rounding modes; zero, negative, near-boundary and large finite
  time steps, easing rates, yaw, blend clock, distance and FOV inputs; and
  8,192 deterministic additional finite floating-point cases. Zero rates and
  resulting masked floating exceptions are retained and compared.
- Failure of each allocation and invalid render-context, FOV-easing,
  target-easing and global game pointers. Allocation failures preserve the
  retail null dereference and already-stored ownership state; no cleanup or
  error recovery is invented.

Independent assertions verify ordered complete traces for current and inactive
cameras, the six allocation pointers' Z/X/Y then X/Y/Z ownership order,
allocation canaries, final return and base-tick count. The private mapper checks
each original direct-call opcode/displacement before redirecting its dependency
call. It executes the complete Tick body; production contains no mapped-retail
dispatch or instrumentation.

Terrain `QueryGround`, Direct3DRM rotation, other camera methods, allocation and
virtual/input callbacks are scripted boundaries. In particular, it does not
validate `Terrain::QueryGround` itself (the camera's subject is the Terrain),
nor the default virtual implementations or rendered
camera behavior. The rotation callback is a deterministic test transformation,
not a replacement Direct3DRM implementation. Finite full-state equivalence under
these boundary scripts supports explicit **reviewed-nonexact** build admission;
it does not establish end-to-end camera operation or whole-game readiness.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_follow_camera_tick_behavior.py -v
```

### Forms tried (2026-11-28)

Still 3659/3672: the differences are push order and `lea` scheduling (the
second D3DRMVectorRotate builds its argument with `lea ecx` before
`push eax` in retail; the FastSqrt `push ecx` moves in state 5). Rewrites
of `targetDistance = FastSqrt(dz*dz + dx*dx + dy)` with `(float)` casts on
the argument, the products or the partial sum, a named `distance` local
and `(float)followYaw` all stay at 3659; assigning the sum before the call
drops to 1022. 2026-12-07, also 3659: `direction` declared at function
scope and assigned in the first-use block, or declared there and assigned
on the next line, each with the second rotation in its own braces; a `yaw`
local for its angle is 497.
