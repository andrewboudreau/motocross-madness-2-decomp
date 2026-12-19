# Fog.cpp

`src/krusty2/Fog.cpp` with `Fog.h`: Fog, FogOff and FogOn, the fog objects of
the quarry sky. QuarryStuntEvent.cpp's loader (lines 720, 729 and 750)
creates one of each ([QUARRYSTUNTEVENT.md](QUARRYSTUNTEVENT.md)).

## Unit

Code `0x00462620..0x00462ed5`, after the vector set (`.CRT$XCU` 109-112) and
before FollowCam.cpp (first xref `0x0046315a`). There is no `__FILE__`
literal: the file name is ours (tier 3), as are the member names
([UNITS.md](UNITS.md#unattributed-text-gap-map-and-attribution)).

## Class

RTTI (tier 1): `.?AVFog@@` (vtable `0x005526dc`), `.?AVFogOff@@` (vtable
`0x0055274c`) and `.?AVFogOn@@` (vtable `0x005527bc`), each : GameObject :
BaseObject, single non-virtual at mdisp 0. Fog overrides slots 0 (the
deleting destructor `0x00462650`; the destructor is `0x00462670`), 10
(Tick, `0x004627f0`, folded with BackgroundImage's slot 27), 12, 14 and 22;
FogOff slots 8 (SetRenderContext, `0x00462e30`, one copy the linker keeps for
several classes) and 14; FogOn slot 14. FogOff's and FogOn's slot 0 is the
folded compiler-generated deleting destructor `0x0048bce0`. FogOn's Create is
folded with ToolTip::Create (`0x00486a10`, the same body in GUIManager.cpp).

The constructors are `0x00462620` (Fog), `0x00462e10` (FogOff) and
`0x00462e90` (FogOn), each `ret 4`; Fog's Create is `0x00462680` (`ret 0x1c`)
and passes `target` to slot 8 first. The quarry's debug page prints +0x2c,
+0x38, +0x40 and +0x44.

## Functions

### Fog::Render3D

Both failures leave through one `return 0`: retail shares a single block that
reloads eax, which separate `return 0` statements do not give. Each backdrop
corner stores rhw after its colours, as retail schedules it.
