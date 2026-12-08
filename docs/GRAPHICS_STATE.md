# Shared graphics storage

`src/krusty2/GraphicsState.cpp` supplied twelve globals needed by the
camera, display enumeration, texture cache and model detail settings. In
W4 U5 eight moved to the units their storage and readers point to; four
stay, with no owner yet. The table gives each global's home now.

| Global | Retail VA | Size | Initial state and extent evidence | Defined in |
|---|---|---:|---|---|
| Default near plane | `0x00550f6c` | 4 | `.rdata` float 1; Camera constructor and ClampLimits | Camera.cpp |
| Default far plane | `0x00550f70` | 4 | `.rdata` float 100000; same callers | Camera.cpp |
| Blade device GUID | `0x00556040` | 16 | `.rdata` GUID used by PCGame's renderer selection | GraphicsState.cpp |
| Gamma ramp | `0x00570570` | 1536 | Initialized `.data`; three channels of 256 unsigned shorts passed to DirectDraw gamma-control slot 4 | PCVideoCard.cpp |
| Texture memory debug flag | `0x00689964` | 4 | PE zero-fill; PCTextureMap's recount-memory condition, read four times and never written | PCTexMap.cpp |
| Shared mipmapped surfaces | `0x0068a36c` | 40 | PE zero-fill; TextureMapManager clears 40 bytes and releases ten entries | TextureMapManager.cpp |
| Shared single-level surfaces | `0x0068a394` | 40 | Same initialization and release loops | TextureMapManager.cpp |
| Display pointers | `0x0068a754` | 16 | PE zero-fill; both enumeration callbacks cap the count at four | VideoCard.cpp |
| Display count | `0x0068a764` | 4 | PE zero-fill; enumeration increments it after successful initialization | VideoCard.cpp |
| Hardware detail presets | `0x00574428` | 160 | Ten initialized float/int/int/int rows selected by Scene and BikeRace | GraphicsState.cpp |
| Blade detail presets | `0x005744c8` | 160 | Ten rows for the software renderer; the next address begins string data | GraphicsState.cpp |
| Active detail presets | `0x00689f18` | 4 | PE zero-fill; Scene/BikeRace select a table before D3DIMSoultreeObject reads it | GraphicsState.cpp |

The earlier gamma declaration incorrectly described a zero-initialized array.
The retail image contains a nonlinear, channel-specific table, with its first
nonzero byte at `0x005705cf`. The source preserves all 768 values. Its exact
formula is not established; it must not be replaced with a guessed linear
curve or zero array. `PCVideoCard::CreateFlipChain` passes this table at
`0x004c9ffc` when `useGammaRamp` is enabled.

## Owners

The linker lays each object's contribution to a section out whole, in link
order. Within one object, VC6 SP3 emits the plain `.data` and `.rdata`
sections ahead of the string, vtable and constant COMDATs, wherever the
definitions stand in the file: a unit that defines a table after a function
still gets the table's section before the function's string (section 3,
ahead of the first `.text`). So an initialized global right after one
object's COMDATs opens the next object's `.data` or `.rdata`. Zero-filled
`.bss` is ordered by hash within an object, so a `.bss` word only narrows to
its neighbours' objects and those linked between them; the users then pick
one.

- Near and far planes, Camera.cpp (strong inference): they follow
  BoundingBoxTreeBuild.obj's constants (`0x00550f64`, `0x00550f68`) and
  come right before Camera's vtable COMDAT (its locator pointer at
  `0x00550f74`, `??_7Camera@@6B@` at `0x00550f78`), so they are Camera.obj's
  plain `.rdata` or BoxTransform.obj's, which links between. Only Camera's
  code reads them (`0x0042e3a6`..`0x0042e995`).
- Gamma ramp, PCVideoCard.cpp (provisional): it follows PCTexMap.obj's last
  string (`.bmp`, `0x00570568`), so it opens the next object's `.data`; its
  one reader is CreateFlipChain. The DirectDraw error strings after it
  (`0x00570b70`..) are then that object's, and their one reader,
  ReportDirectDrawError (`0x004c86e0`), would head PCVideoCard.cpp's code,
  right before EnumDisplayCallback `0x004c94a0`; the repository keeps it at
  the end of PCTexMap.cpp. That function move is not made here.
- Texture memory flag, PCTexMap.cpp (provisional): it lies between
  PCRenderTarget.obj's `s_screenshotIndex` (`0x0068995c`) and PCTexMap.cpp's
  dump switch (`0x00689968`); only PCTexMap.cpp reads it.
- Shared surfaces, TextureMapManager.cpp (provisional): they follow
  Texmap.obj's statics (`0x0068a330`..`0x0068a36b`) and precede Tire.obj's
  (`0x0068a3c0`); of those two objects and the six linked between them
  (TextService.cpp to Tgafile.cpp), only TextureMapManager.cpp uses them.
  PCTexMap.cpp, the other user, links elsewhere.
- Displays, VideoCard.cpp (provisional): they follow VehicleCamera.obj's
  statics (`0x0068a718`..`0x0068a753`) and precede VisibilityQuadTree.obj's
  objects; of those two objects and the two linked between them
  (vfwdeco.cpp, VideoCard.cpp) only VideoCard.cpp uses them, in
  DeleteDisplays. PCGame.cpp, PCVideoCard.cpp and PickDevice.cpp, the other
  users, link elsewhere.
  The build puts the count ahead of the list, as GraphicsState.obj did:
  VC6 orders an object's `.bss` by an identifier hash, so retail's
  list-first order is a property of the original names
  ([PRECOMPILED_HEADERS.md](PRECOMPILED_HEADERS.md)). Both words keep
  their retail bytes.

The four that stay have no owner on either side:

- The blade device GUID follows PCTexMap.obj's vtable and opens the next
  object's `.rdata`. It heads the DirectX GUIDs in their headers' order
  (`CLSID_DirectDraw` at `0x00556050`, `IID_IDirectDraw` at `0x00556080`,
  then Direct3D's, DirectPlay's and DirectInput's): an object built with the
  GUIDs defined, the `DirectXGuids` bucket's subject (W6 T2). Its one
  reader, PCGame.cpp, links earlier.
- The detail presets follow SoultreeQuadTreeRenderer.obj's strings and
  precede Spheres.obj's `__FILE__` (`0x00574568`), and the active pointer
  lies between SoulTreePhysics.obj's statics and Spheres.obj's. By the rule
  above the tables open the next object's `.data`, Spheres.obj's unless an
  object with no code links between, but Spheres.cpp's one function reads
  none of the three; their readers, bikerace.cpp, SceneManager.cpp and
  D3DIMSoulTree.cpp, link elsewhere.

## Verification

Each unit's bindings record the existing callers' addresses. The data
regression compiles each owner with authentic VC6, checks each global's
complete extent and initial bytes against the pinned PE (including
zero-fill) and writable versus readonly storage; for GraphicsState.cpp it
also rejects unexpected code or dynamic initialization in the object. It
does not assert linked retail layout or successful rendering.

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:PYTHONPATH = '.'
python -m unittest discover -s tests -p test_graphics_state.py -v
```
