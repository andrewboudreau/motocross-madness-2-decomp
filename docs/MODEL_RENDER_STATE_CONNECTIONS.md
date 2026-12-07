# Model LOD, lighting and screen-cache connections

Five D3DIMSoultreeObject methods set a model's lighting, level of detail and
screen cache. Their callers reach them through the class's own declarations:

| Provider | Retail entry | Complete bytes | Callers |
| --- | --- | ---: | --- |
| SetUseLighting(int) | `0x4444c0` | 23 | Bike.cpp, bikerace.cpp, EventManager.cpp, krustyui.cpp, SceneManager.cpp, SoulTreePhysics.cpp |
| ClearScreenRects() | `0x4444e0` | 55 | Bike.cpp, BikeCamera.cpp, Krusty3DObjects.cpp, Vehicle.cpp |
| SetLod(int) | `0x444d00` | 56 | KrustyBike.cpp |
| SetLowestLod(int) | `0x444d40` | 32 | KrustyBike.cpp |
| ApplyLodSettings(int) | `0x4451e0` | 81 | bikerace.cpp, SceneManager.cpp |

All five match retail strictly with resolved relocations. They depend on
SoultreeObject::SetFlag14c (`0x4fdb40`, 11 bytes),
D3DIMSoultreeObject::SetLodThreshold (`0x444d60`, 19 bytes) and the shared
LOD settings pointer and tables.

## Caller and receiver evidence

The calls include Bike's rider lighting and screen-cache cleanup, Vehicle's
model cleanup, KrustyBike's bike and rider LOD selection, the race's and the
scene's detail settings, the KrustyUI garage models, and both physics model
loaders. KrustyBike's two source branches share one emitted SetLod call.

These are primary model pointers. D3DIMSoultreeObject RTTI places SoultreeObject
at zero and GameObject at `+0xc`; none of these calls requires the secondary
GameObject adjustment. Character stores its model at `+0x1a0`, reached at
`+0x3bc` within Vehicle, and Bike's rider pointer is at `+0x5c4`. Scene's
character and procedural-object paths read their model pointers at `+0x1a0`
and `+0x34`, respectively.

The physics object constructor stores its own D3DIMSoultreeObject base, at
object offset `+0x21c`, into sceneNode; the character loader copies its
loaded modelNode there instead. The methods are nonvirtual, so neither path
changes that base relationship. Explicit casts keep the observed pointer
values.

SetUseLighting stores any integer value at `+0x1a4` and sets the dirty flag
at `+0x18c`. ClearScreenRects zeroes both rectangles at `+0x298/+0x2a8`, then
sets the node flag at `+0x14c`. SetLod and SetLowestLod clamp in retail's
order, zero and negative LOD counts included, and SetLod marks dirty only
when the selected level changes. ApplyLodSettings reads the active 16-byte
settings row, stores the reciprocal threshold at `+0x284`, copies the
perspective, shading and lighting values, and marks dirty.

## Native checks

`tests/test_model_render_state_connections.py` checks 511 complete strict
cases, 28 complete candidate fingerprints, primary/secondary retail RTTI,
the actual pointer-field layouts, and compiled base conversions. Seven
unchanged helper bodies are extracted for native execution; both their
production objects and extracted objects must match their complete retail
extents before linking the fixture. Its 29,040 cases compare all model bytes
and surrounding guards across LOD clamp/change paths, integer lighting values,
screen clearing, and both selected settings-table pointers. No model is
constructed and no rendering dependency is mocked inside a tested helper.
This is a provider and call-boundary test, not integrated rendering or racing.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python tests/test_model_render_state_connections.py
python tools/build_game.py -j6
```
