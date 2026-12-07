# SoultreeQuadTreeRenderer.cpp

`src/krusty2/SoultreeQuadTreeRenderer.h` / `SoultreeQuadTreeRenderer.cpp`
(`D:\aardvark\VC\krusty2\SoultreeQuadTreeRenderer.cpp`): the renderer that
draws the scene's models through the collision quadtree. Every function is
exact; the physics runner checks them
([PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#wave-8-promoted-slice)).

## Unit

- `__FILE__` at `0x005743f4`, referenced by InsertNodesInQuadtree
  (`0x005046e0`) and RemoveNodesFromQuadtree (`0x005047f0`): the debug
  allocator's `new(__FILE__, 0x63)` and `new(__FILE__, 0x7f)` of the
  0x94-byte GameObjectIterator, at `0x00504719` and `0x00504829`.
- Extent `0x00504490..0x005048cf`, between SoulTreePhysics.cpp and the next
  unit. Every function in it either refers to the string or is a method of
  the same class laid out with them.

## Class

`SoultreeQuadTreeRenderer : GraphicsTest` (tier 1 unless noted):

- RTTI and vtable `0x00558168` (27 slots). It differs from GraphicsTest's
  table in slots 0 (scalar deleting destructor `0x00504500`, core
  `0x00504520`), 8 (`0x004452e0`, [SetRenderContext](#setrendercontext)),
  10 (Tick `0x00504690`), 12 (PrepareGeometry `0x00504620`), 14 (Render3D
  `0x00504570`) and 23 (OnControlPress `0x005048d0`);
  `analysis/vtable_overrides.json` lists exactly those.
- The constructor `0x00504490` (thiscall, `ret 4`) calls GraphicsTest's
  (`0x0047bc70`), writes the vptr, then sets +0x34 = 0, +0x38 = -1,
  +0x40 = 0 and +0x44 to the type id of "SoultreeObject" (FindTypeId
  `0x00521ea0` on the registry at `0x00575744`). GraphicsTest ends at 0x34;
  the renderer's model count starts at +0x34, followed by statsId at +0x38
  (tier 2).
- The field names are tier 3. They come from the labels Render3D prints on
  the debug overlay ("Total Objects in scene", "Objects Visible", "Objects
  in list").
- Render3D reads `Game::debugOverlay` (+0x38). OnControlPress tests
  `Game::testKey` (+0x2d4 bit 2) and DIK 0x2d, the X key. Tick walks the node
  array `g_soultreeNodes` (`0x00689ec4`), which RegisterNode (`0x004fedb0`)
  fills.

## Header

The views of `SoultreeObject` and `D3DIMSoultreeObject` are local to the
.cpp. RTTI `.?AVSoultreeObject@@` has the direct bases QuadTreeObject (+0)
and GameObject (+12); the flat physics `SoultreeObject.h` lists the same
offsets (tier 1). The views are polymorphic and carry the RTTI names, so
`dynamic_cast` compiles to retail's `__RTDynamicCast` call and references the
type descriptors `.?AVSoultreeObject@@` (`0x00568950`) and
`.?AVD3DIMSoultreeObject@@` (`0x00568970`). `D3DIMSoultreeObject` derives
from `SoultreeObject` with plain inheritance. The local view and the flat
physics layout are two declarations of one retail class, so the .cpp stops
with `#error` when SoultreeObject.h has been included. The views stay in the
.cpp so that SoultreeQuadTreeRenderer.h can share a unit with the canonical
D3DIMSoulTree.h and GameObjectIterator.h (QuarryStuntEvent.cpp includes it).

The members the views name: `hidden` (+0x14c), `subtreeDirty` (+0x18c,
SoultreeObject.h's name), `drawsItself` (tier 3), `inQuadtree` and
`quadtreeCell` (SoultreeObject.h's names); `lodTable` (+0x28c, D3DIMSoulTree.h's
SoultreeLod*, tier 2) and `visible` (+0x2d4, D3DIMSoulTree.h's name, tier 2).
`UpdateQuadtreeCell` and `RemoveFromQuadtree` are thiscall with a plain `ret`;
`TransformVertexGroups` is `0x00440d40` (`ret 4`) and `SelectLod` `0x00443de0`
(`ret 8`), both D3DIMSoulTree.cpp's.

## Functions

### SetRenderContext

`0x004452e0`, the body that LightManager's and D3DIMSoultreeModifier's slot 8
share and that lies in D3DIMSoultreeModifier.cpp's range. It only passes the
context on to GameObject, but the renderer's slot points to it rather than to
GameObject's own function. SoultreeQuadTreeRenderer.cpp tags it
`//! retail-quirk`.
