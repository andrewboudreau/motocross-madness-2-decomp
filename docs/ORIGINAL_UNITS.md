# Original units

The goal is one source file per retail object, named as retail names it
(`racesnd.cpp`, `dirlist.cpp`, `FollowCam.cpp`, ...), with its functions in
retail order. Functions that are not exact live in their unit too, each with a
`//! nonmatching` tag and an entry in its unit doc ([SOURCE_STYLE.md](SOURCE_STYLE.md)),
instead of in `samples/` or `src/bringup/Group*` files.

## Placement

Retail compiled every unit from one folder, `D:\aardvark\VC\krusty2\`, and the
source tree follows it:

- `src/krusty2/` holds every unit of the game build with its headers and
  bindings, and the physics target manifest `targets.json`. A unit takes its
  retail file name only with strong ownership evidence; the unit manifest
  (`config/units.json`) lists the names that are not confirmed as provisional.
- `src/krusty2/core/` keeps one header beside the canonical ones,
  `MemTag.h`, which only includes `../MemTag.h`. Removing it moves two
  sentinels ([Header arrangement](#header-arrangement)).
- `src/sdk/` stands in for SDK headers: DirectX 7, DirectInput, EAX 1.0,
  DirectPlay, DirectShow streaming and Win32. It is not original source, and
  each header's first line says so; the build searches it after
  `src/krusty2/`. See [SDK names](#sdk-names).
- Runtime aids that only the game build compiles go in `src/bringup/*.cpp`
  (none now; the last left with W3).
- Uncertain candidates stay in `samples/` until their unit is established.

## SDK names

The units spell DirectX, Win32 and multimedia values with the SDK's names,
taken from `src/sdk/` where VC98's headers cannot supply them.
`D3DConstants.h`, `DIKeyCodes.h`, `DirectPlayMessages.h`, `EAXProperties.h`,
`Guid.h` and `MemoryStatus.h` stand in for parts of particular SDK headers.
MemoryStatus.h holds winbase.h's MEMORYSTATUS record, as `MemoryStatus`, for
Game.cpp and trkgame.cpp: they declare their Win32 imports themselves,
`GlobalMemoryStatus` among them, and include it beside that import. Its
record does not clash with `<windows.h>`; the import would, which is why it
stays in the units. `SdkCompat.h` holds
the other names: those newer than VC98's DirectX 5 headers, and those a unit
needs without including the SDK header (PCGame.cpp declares its Win32 imports
itself). Each keeps the SDK's spelling and value, grouped by the SDK header
that defines it and in that header's order. A few units still define SDK
names themselves:
- bikerace.cpp, the thirteen `DIK_*` codes it tests: including
  `DIKeyCodes.h` changes its object ([BIKERACE.md](BIKERACE.md#key-codes));
- DeviceSetup.cpp, the `DIK_*` codes of its key table, as an enum;
- Terrain.cpp and GraphicsTest.cpp, d3dtypes.h's `RGBA_*` colour macros.

`SdkCompat.h` holds macros only. A declaration that a header adds changes
the code of every unit that includes it (the declaration count is a compiler
input, [VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#23-practical-consequences)),
so a name the SDK declares as an enumerator is a macro there, and a name a
game header declares (an enum such as `PCInputDevice.h`'s `DIPROP_*`) stays a
declaration where it is. Its Win32 groups stand aside when `<windows.h>` has
defined them, so a unit includes it after `<windows.h>`. A macro can still
move other units' RTTI COMDATs: `PCInputDevice.h` keeps `DIERR_INPUTLOST`,
`DIERR_NOTACQUIRED` and `GET_DIDEVICE_SUBTYPE`, because taking them out of
that header reorders KrustyUI.obj's and BikeRace.obj's
([INPUT_DEVICES.md](INPUT_DEVICES.md#get_didevice_subtype)). Macros can move
code too: `DIKeyCodes.h`'s, in bikerace.cpp, swap two instructions of
CreateRacers. So objproof decides every move.

Where a unit passes an SDK value to an API, or compares an API's result with
one, it writes the SDK's name when the API fixes which name it is
(`DIENUM_STOP` for an enumeration callback's 0, `WAIT_OBJECT_0 + 1` for
WaitForMultipleObjects' 1); other numbers stay numbers.

## DirectX interfaces

The game calls the DirectX 7 interfaces; its developers built with the
DirectX 7 SDK's headers ahead of VC98's DirectX 3 and 5 ones, which declare
none of them. The units declare each interface they call themselves:
`__stdcall` virtuals in the SDK's slot order under the SDK's method names,
IUnknown's three first, with parameters only where a unit passes some.
`RenderInterfaces.h` holds the DirectDraw and Direct3D ones under the
SDK's interface names (IDirectDraw7, IDirectDrawSurface7,
IDirectDrawClipper, IDirectDrawPalette, IDirectDrawGammaControl,
IDirect3D7, IDirect3DDevice7), each cut after the last slot a unit calls.
VC98's DDRAW.H declares IDirectDrawClipper and IDirectDrawPalette too, so a
unit that includes it (DetectDirectX.cpp, the `device_setup_compare`
fixture) does not include `RenderInterfaces.h`.

They stay there, and short, because the declaration count of every unit
that includes that header must not move
([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#23-practical-consequences)).
With k typedefs added ahead of them, TextureCache.cpp's DrawSelection
(`0x0050ef70`) keeps its bytes only at k = 0, 28..36, 40..50 and 55..63
(mod 64), and the `edit_box_draw_compare` fixture's Setup only at 0..7 and
13; both include `RenderInterfaces.h`, so a change there holds only if it
adds a multiple of 64. A `src/sdk` header of their own is one more
included file (k = 1: DrawSelection 1025 of 1834 bytes). The complete
interfaces (every slot, IDirect3DVertexBuffer7 beside IDirect3D7) in two
`src/sdk` headers add 60: DrawSelection holds, the Setup of
`edit_box_draw_compare` and `multi_state_draw_compare` change (measured
2026-12-08, W6 T2, as are the shifts below).

These copies stay where the units had them, each with a `codegen` tag:

- `GUIManager.h`'s `GuiDirectDraw` (IDirectDraw7 to CreateClipper) and
  `GuiDirectDrawClipper` (IDirectDrawClipper, with the SetClipList
  arguments RenderInterfaces.h's lacks). Without them every unit that
  includes GUIManager.h declares 19 and 24 typedefs' worth less. Its
  29-slot surface copy went first (-41, which puts those units at k = 23).
  From there -19 puts ProCircuitProcs.cpp's AddCircuitRow (`0x004d59a0`,
  exact at 0, 8, 10, 12..40, 42..46, 48..57 and 59..62) at k = 4, -24 at
  63, and both together put SelectGamePicProcs.cpp's FillFileList
  (`0x004f17a0`, exact at 0..32 and 47..63) at 44.
- `Terrain.h`'s `TerrainComObject` (the palette Load creates, called
  through IUnknown's slots) and `TerrainDirectDraw` (IDirectDraw7 to
  CreatePalette). RenderInterfaces.h's IDirectDrawPalette and IDirectDraw7,
  forward-declared, in their place take 16 and 26 typedefs' worth from
  every unit that includes Terrain.h. Taking 16, or 42 for both, changes
  the `grid_corner_compare` fixture's `_main` (two loads swap); 26 alone
  puts bikerace.cpp at k = 58, where BikeRace::CreateRacers (`0x00419970`,
  its 13400 of 13428 bytes at 0, 4, 5, 9..11, 14, 17, 20, 23..28, 30,
  32..36, 40, 43..46, 49..54, 57 and 60) has 13394.
- Terrain.cpp's `TerrainDevice` (IDirect3DDevice7 to ValidateDevice):
  Render3D calls SetTexture and ValidateDevice with their arguments, and
  RenderInterfaces.h's ValidateDevice has none; its parameter there is
  k = 1 for TextureCache.cpp.
- `ParticleManager.h`'s `ParticleDirect3D` (IDirect3D7 to
  CreateVertexBuffer): Create passes CreateVertexBuffer three arguments; in
  RenderInterfaces.h's IDirect3D7 they are k = 3 for TextureCache.cpp.
  ParticleManager.h also declares the vertex buffer the particles draw
  from (IDirect3DVertexBuffer7: Lock, Unlock, ProcessVertices), on an
  IUnknown view of its own, `ParticleComObject`.

The game's other DirectX 7 and DirectShow interfaces are declared once
each, under the SDK's names, in the headers of the units that call them:
`SoundInterface.h` (IDirectSound, IDirectSoundBuffer,
IDirectSound3DListener), `PCAudio.h` (IDirectSound3DBuffer,
IDirectSoundNotify, IKsPropertySet), `MediaControl.h`
(IAMMultiMediaStream, IDirectDrawMediaStream, IDirectDrawStreamSample),
`PCInputDevice.h` (IDirectInput7A, IDirectInputDevice7A),
`PCJoystickDevice.h` (IDirectInputEffect), `Net.h` (IDirectPlay4A,
IDirectPlayLobby3A) and `ParticleManager.h` (IDirect3DVertexBuffer7).
bikerace.cpp includes all of these headers but ParticleManager.h and
stands at k = 20 (the GUI surface copy's -41 and the three aliases' -3),
so a `src/sdk` header for any of them is one more included file there,
k = 21. Measured with SoundInterface.h's three in one: BikeRace::CreateRacers
changes (6 bytes from +0x21a), and the 21 other units that include
SoundInterface.h stay identical. Net.h is also included by
TextureCache.cpp, where one more file is k = 1.

## Evidence

- **Confirmed:** retail `__FILE__` strings (`D:\aardvark\VC\krusty2\<unit>.cpp`)
  and the code that loads them (`analysis/source_xrefs.json`). A function that
  loads a `.cpp` path was compiled in that unit; `.h` paths come from inline
  functions and prove nothing about the unit. Those few `.h` strings are the
  only retail header names; every other header name is ours (tier 3).
- **Strong inference:** LINK lays each object's code out contiguously, so a
  function between two anchors of the same unit belongs to it. Pick-any COMDATs
  (`??_G`/`??_E` destructors, templates, inline methods) are kept by whichever
  object the linker saw first and are never used as anchors. Nor is an
  identical-code fold, a body several functions share (vtables hold it at
  more than one slot index, or more than one class holds it as its own): LINK
  kept one of the identical copies, so the address places none of the other
  functions ([MOVING_UNITS.md](MOVING_UNITS.md#the-unit-manifest)).
- **Provisional (`class`):** a method in the gap between two different
  units goes to the neighbour that already holds methods of its class (when
  exactly one does). Classes split across files are common, so check.
- **Provisional (`run`):** a run of functions that the same repo object defines next
  to an attributed function (`run` evidence). Repo objects are not original
  units, so check these before moving code.

Retail order is consistent with alphabetical linking of the original names,
which is also how `tools/build_game.py` orders units.

## Tools

```bash
# Source build, then per-function accuracy (work/ is ignored).
python tools/build_game.py -j 8
python tools/linked_accuracy.py --build work/game-build/build-XXXX --out work/la-after

# Which original unit each function belongs to, and what is defined elsewhere.
python tools/tu_ownership.py --report work/la-after/report.json --out work/tu/report.md --json work/tu/ev.json

# A move must leave every score unchanged: exit status 1 on any loss.
python tools/accuracy_diff.py work/la-before/report.json work/la-after/report.json

# Move or rename a whole unit and every reference to it (dry run; --apply).
PYTHONPATH=. python tools/move_unit.py src/krusty2/Old.cpp src/krusty2/New.cpp
# The unit manifest config/units.json: retail names, evidence, plans, order baselines.
PYTHONPATH=. python tools/unit_manifest.py
```

[MOVING_UNITS.md](MOVING_UNITS.md) describes both tools and the U1–U3 batches.

[UNIT_LAYOUT.md](UNIT_LAYOUT.md) checks a whole unit's byte layout against
its retail range. `tools/unit_source.py` extracts definitions from a unit into a private
validation source (the unit's includes plus the named definitions). Native
behaviour tests use it to link one function of a unit against retail.

## Moving a function into its unit

1. Capture a `linked_accuracy` report of the current tree.
2. Move the definition to its retail position in the unit; merge its bindings.
   Tag a nonexact body `//! nonmatching -> DOC.md#anchor` and give the
   matching positions and what differs in that doc entry
   ([SOURCE_STYLE.md](SOURCE_STYLE.md#which-kind)).
3. Repoint calibration cases, emulator cases (`SOURCE`), tests, fixtures and
   `config/game_build.json` (remove the `candidate_sources` entry). Search for
   the bare stem too (`'RaceSound'`): many tests build paths from names.
   Rekey `__FILE__:<unit>` bindings, and repin object-hash fixtures whose
   only change is the `??_C@` name of the `__FILE__` string (section and
   relocation counts must stay the same).
4. Check that every calibration case of the unit stays exact: moving code can
   change VC6 codegen in unrelated functions of the same unit.
5. Rebuild, rerun `linked_accuracy` and require `accuracy_diff.py` to report
   0 regressions; run the affected tests.

Allocation line numbers are instruction operands (`push 0x7a`), so sources
pass them as literals (`new(__FILE__, 0x7a)`) and a move leaves them
unchanged. The `__FILE__` string is reached only through a relocation: the
masked (diagnostic) comparison ignores it, and strict mode compares it
through the reviewed `__FILE__:<unit>` binding.

A sample that the game build compiles with unit flags (`extra_flags`, i.e.
`/QIfist`) stays in `samples/`: `tools/build_game.py` accepts those flags only
on `samples/` candidates and bring-up units (`bringup_flags`), and the canonical unit's
exact functions are calibrated without them, so a move would change the
near miss's float-to-int rounding in the game. No sample needs the flag now:
the bodies that did round with the inline-asm `FloatToIntFistp` helper instead,
so they can move without it.

## Status

| Unit | File | Notes |
|---|---|---|
| `gameui.cpp` | `src/krusty2/gameui.cpp` | `D:\aardvark\VC\krusty2\gameui.cpp` (`0x0056b738`). The whole file follows retail order (ascending VA; [GAMEUI.md](GAMEUI.md) lists the compiler-generated and folded sections that still differ). UIButton::ContainsPoint `0x004734c0`, UIEditBox::Draw `0x004738a0`, UIEditBox::OnChar `0x00474150`, UIListBox::ButtonDown `0x00477e90`, UIMultiState::Draw `0x00478570`, UIMultiState::ContainsPoint `0x00478e10` and TextureHasColor `0x0047b490` are at their retail positions; all but UIMultiState::Draw, which is exact, are near misses tagged `//! nonmatching` ([GAMEUI.md](GAMEUI.md#near-misses) gives their scores). None loads `__FILE__` itself; each lies inside the run between gameui.cpp `__FILE__` loads (strong inference). 335 cases exact. `UIControlDefaults.cpp` merged in (U5, 2026-12-07; provisional, the classes' unit): the seven UIControl, UIStaticText and UIDropDownList defaults are identical-code folds (`0x00464e80`, `0x00467ae0`, `0x00478fe0`, `0x00479220`), and the unit holds every other out-of-line method of the three classes and emits their primary tables ([GAMEUI.md](GAMEUI.md#ui-control-default-methods)). `UIEditBoxEvents.cpp` merged in (U5, 2026-12-07; provisional, the class's unit): UIEditBox::ButtonUp and UpdateNeedsRedraw are identical-code folds with UIScrollCtl::ButtonUp (`0x00474b10`) and UIStaticText::UpdateNeedsRedraw (`0x00479100`), and the unit holds every other out-of-line UIEditBox method and emits its primary table ([GAMEUI.md](GAMEUI.md#edit-box-release-and-redraw-methods)). |
| `Motnctrl.cpp` | `src/krusty2/Motnctrl.cpp` | `D:\aardvark\VC\krusty2\Motnctrl.cpp` (`0x0056e034`). LoadVue `0x004a5e40` (505/1090), Character slot 7 `0x004a70c0` (307/3333 strict, 3333 compiled against 3327) and RotatePose `0x004a7dc0` (476/523) are in retail order, with their helpers (PoseRotation and the pose blends are exact); not exact. The phase samplers ApplyMotionAtPhase `0x004a8bf0` (exact), ApplyMotionBlendAtPhase `0x004a8c50` (112/1011) and ApplyFourMotionBlendAtPhase `0x004a9050` (146/2138) follow BlendToMotion. The two blends expand one retail inline (no out-of-line copy); each keeps its own approximation (`BlendFirst`, `BlendFirst4`), because either one alone changes the other caller's bytes. 45 cases exact. `CharacterDefaults.cpp` merged in (U5, 2026-12-07; provisional, the class's unit): Character's five default hooks are identical-code folds (`0x00464e80`/`0x00464e90`, FollowCam.cpp's span), and the unit holds every other out-of-line Character method, the constructor `0x004a6780` that stores the primary table and the table itself ([MOTNCTRL.md](MOTNCTRL.md#character-primary-virtual-defaults)). |
| unnamed (`0x00460d10..0x00461d57`) | `src/krusty2/FileStream.cpp` | No `__FILE__` anchor; the file is named for its contents (provisional). Every method of the contiguous `FileStream` run is in the unit: Seek `0x00461340` (644/702), Read `0x00461640` (545/663) and WriteHeader `0x00461b90` (255/282) are in retail order; not exact. 14 cases exact. |
| unnamed (`0x00461d60..0x004624c4`) | `src/krusty2/FillTriangle.cpp` | No `__FILE__` anchor and no RTTI. The edge constructor `0x00461d60` and the fill `0x00461e60` with its three jump tables follow FileStream's code (confirmed, bytes; [FILLTRIANGLE.md](FILLTRIANGLE.md)). Retail links this stretch between EventManager.cpp and FollowCam.cpp; nothing in the bytes ties the two to FileStream's methods, so a unit of its own is provisional, as is the name, chosen for the triangle fill so that it sorts after FileStream.cpp and before Fog.cpp (renamed from `ShadowFill.cpp`, which sorted under S, on 2026-12-07). |
| `QuarryStuntEvent.cpp` | `src/krusty2/QuarryStuntEvent.cpp` | `D:\aardvark\VC\krusty2\QuarryStuntEvent.cpp` (`0x00572154`). Slot 12 `0x004e14a0` and the loader `0x004de590` moved in from their sample and bring-up in retail order; slot 12 is now exact, the loader is not. 27 cases exact. |
| `Pixtrans.cpp` | `src/krusty2/Pixtrans.cpp` | `D:\aardvark\VC\krusty2\Pixtrans.cpp` (`0x00571688`). Now in retail order; the halvers `0x004cdf10`, `0x004ce420`, `0x004cee30` and the ditherer `0x004cf2a0` moved in from their sample; not exact. The inline-assembly halvers `Halve555` `0x004ce5f0` and `Halve565` `0x004cea10` and `Convert555To8Fast` `0x004d0d40` moved in from the `Group0_Pixtrans.cpp` bring-up in retail order and carry retail's `__asm` loops; `Convert555To8Fast` is exact, the halvers are not (emu cases `halve555`, `halve565`, `convert555_to8`). 48 cases exact. |
| `Grid1.cpp` | `src/krusty2/Grid1.cpp` | `D:\aardvark\VC\krusty2\Grid1.cpp` (`0x0056c0a0`). Slot 3 `SelectTexture` `0x0047caa0` and the two texture fills `0x0047d470`/`0x0047d780` moved in from their sample in retail order; the node fill `0x0047d470` is now exact, the other two are not. The texture use tables (`0x0065b65c`, `0x0066047c`, `0x0068a2ec`) are defined here, taken from the `Group1_Globals.cpp` bring-up. 11 cases exact. |
| `BikeAI.cpp` | `src/krusty2/BikeAI.cpp` | `D:\aardvark\VC\krusty2\BikeAI.cpp` (`0x005678d4`). The steering direction `0x0040e510` and the `Vec3::operator-=` COMDAT `0x00413160` moved in exact; the look-ahead `0x0040eca0`, KrustyBike `0x00413200`/`0x00414370` and the obstacle query `0x00415640` moved in from their sample and the Group 3 bring-up in retail order, with the bring-up's behaviour fixes; not exact. 26 cases exact (docs/BIKEAI.md). The obstacle query's five hit flags moved in from `BikeRaceDebugState.cpp` (U5, 2026-12-08; strong inference): retail lays them among this object's own `.bss` statics (its `kVec3` set lies between them), and the obstacle query clears and sets them. The six debug lines among them are this object's on the same evidence but stay in that file: this unit declares five of them as `Vec3[2]` views of the `Vector3` arrays, so defining them here needs a declaration change ([BIKERACEDEBUGSTATE.md](BIKERACEDEBUGSTATE.md#owners)). |
| `bikerace.cpp` | `src/krusty2/bikerace.cpp` | `D:ardvark\VC\krusty2ikerace.cpp` (`0x00567c74`). The LOD debug page's selected row `g_LodDebugSelectedRow` `0x00567a88` moved in from `BikeRaceDebugState.cpp` (U5, 2026-12-08; strong inference): VC6 emits an object's plain `.data` ahead of its COMDATs, and the word (initial 2) comes right before GraphicsTest's type descriptor `0x00567a90`, which this object emits for BikeRace's base, after the object's copies of the grid row tables, which open its `.data` and which this source does not define; only Tick and OnControlPress use it ([BIKERACEDEBUGSTATE.md](BIKERACEDEBUGSTATE.md#owners)). |
| `KrustyBike.cpp` | `src/krusty2/KrustyBike.cpp` | `D:\aardvark\VC\krusty2\KrustyBike.cpp` (`0x0056d3ac`). Now in retail order with its file data in `.data` order; UpdateRiderPose `0x0048eea0`, IsSpeedGainBelowLimit `0x004919a0`, FindPlacement `0x00491d10`, SendStateDelta `0x00492ad0` and InterpolateNetworkState `0x00493660` moved in from their sample and the Group 3 bring-up; not exact. `s_kbTrickFrame` keeps 32 entries for retail's chained-trick overread. PickTrick `0x0048d780` and slot 89 SelectRiderPose `0x0048e3e0` (strict 2715/2744) moved in from their samples in retail order, rounding with `FloatToIntFistp`; PickTrick is exact, SelectRiderPose not. Vehicle slots 78 and 79 (`0x00492220`, `0x00492270`, exact) moved in from `VehicleMethods.cpp` between FindPlacement and IsThrottleRequested (U3). They lie between the unit's `__FILE__` loads, and the Vehicle, Bike and KrustyBike vtables all hold them: an inline copy would sit in Bike.cpp's code, which links first, so they are this unit's definitions (strong inference). 80 cases exact. `KrustyBikeState.cpp` merged in (U5, 2026-12-08; strong inference): `g_kbUseLatencyThreshold` `0x0067c3a0` and `g_kbPadActive` `0x0067c3ac` lie inside the unit's `.bss`, between its vector constants and its TimeTo60 stopwatch; the twelve network and stall settings `0x0056cb3c..0x0056cb6b` lie inside its `.data`, which in retail opens at `0x0056cab0` with the unit's copies of the grid row tables (the only copy between Krusty3DObjects.obj's strings and `s_KrustyTricks` `0x0056cb88`). They open the file data. The engine-size table `g_BikeClassEngineSizes` `0x0056cb6c` is the unit's by the same evidence, but `BikeClassData.cpp` keeps it until the unit defines the record that follows it ([KRUSTYBIKE.md](KRUSTYBIKE.md#owner)). |
| `SceneManager.cpp` | `src/krusty2/SceneManager.cpp` | `D:\aardvark\VC\krusty2\SceneManager.cpp` (`0x00572ccc`). ReadStaticModels `0x004ecd60` (exact, now a calibration case) and the near miss ReadAnimations `0x004edfe0` moved in from their sample in retail order, with the views they use. Slot 10 Tick `0x004eab00` follows slot 7 in retail order, rounding with `FloatToIntFistp`; exact (958 bytes, from 904 with one loop counter for both loops and the swapped-in entry in its own variable). It includes `Motion.h`, not `Motnctrl.h`, whose `Math3D.h` constants would add four `_$E` initializers retail does not have ([SCENEMANAGER.md](SCENEMANAGER.md#scenetick)). The whole file follows retail order. 60 cases exact. `SceneCallbacks.cpp` merged in (U5, 2026-12-08; provisional, the class's unit): Scene's six logging calls are identical-code folds at `0x004de580` and `0x00464e80`, in QuarryStuntEvent.cpp's code and FollowCam.cpp's span, which place no owner; this unit defines Scene's constructor and the eleven readers that call them ([SCENEMANAGER.md](SCENEMANAGER.md#owner)). `SceneArchiveFinderLifetime.cpp` merged in the same day (provisional, the class's unit): the finder's empty destructor is a fold at `0x00464e90`, inside FollowCam.cpp's span, and this unit defines the finder's constructor and its other methods ([EMPTY_LIFECYCLE_PROVIDERS.md](EMPTY_LIFECYCLE_PROVIDERS.md)). |
| unnamed (`0x00424690..0x0042ad2f`) | `src/krusty2/BoundingBoxTree.cpp` | No `__FILE__` anchor; the code between bmpfile.cpp's and BoundingBoxTreeBuild.cpp's (both confirmed by their `__FILE__` strings), named for the box tree it queries, which sorts in that bracket (provisional; U4 renamed `BoundingBoxTreeQuery.cpp`, which sorted after BoundingBoxTreeBuild.cpp). `BoxCapsuleOverlap` `0x00425900`, `BoxTriangleQuery` `0x00426be0`, `SegmentTriangleQuery` `0x00427c10`, `TreeTreeQueryNodes` `0x004280e0` and `SegmentSegmentDistance` `0x0042a640` moved in from their sample, in retail order; not exact ([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#boundingboxtreecpp)). 43 targets exact. U4 moved MoveBox `0x00428db0` in from CollisionTransforms.cpp (now BoxTransform.cpp), between TreeBoxOverlap and GrowBoxByTransformedBox: the unit's two initializer sets share one `.CRT$XCU` run in the opposite order to their code (entries 36-39, the vector set at `0x00429400`, before 40-44, the empty pairs at `0x00424690`), which only one object's sections can do, and MoveBox lies between them (strong inference; [COLLISION_TRANSFORMS.md](COLLISION_TRANSFORMS.md)). |
| `dlgprocs.cpp` | `src/krusty2/dlgprocs.cpp` | `D:\aardvark\VC\krusty2\dlgprocs.cpp` (`0x0056963c`). MainDlg slot 29 `0x0044b200`, SPBikeRiderDlg::Tick `0x0044fae0` and the SP/MP race-info handlers `0x004507a0`/`0x004513a0` moved in from their sample and four bring-ups in retail order; MainDlg is not exact, the other three are. 95 cases exact. |
| `D3DIMSoulTree.CPP` | `src/krusty2/D3DIMSoulTree.cpp` | `D:\aardvark\VC\krusty2\D3DIMSoulTree.CPP` (`0x00568994`). DrawCurrentLod `0x00440f30` (751/7851) and slot 12 `0x00443aa0` (802/832) moved in from their sample and bring-up copy in retail order; not exact. The atexit stubs of DrawCurrentLod's statics (`_$E2`..`_$E4`) are exact; the kVec3 `$E` are now `_$E5`..`_$E15`. 56 cases exact. |
| `racesnd.cpp` | `src/krusty2/racesnd.cpp` | All 16 retail functions; `RefillStream` not exact. KrustyBike calls `0x004e57d0` and the empty `0x004de580` on the race's RaceSound (BikeRace+0x44). `0x004de580` is an identical-COMDAT fold that lies in QuarryStuntEvent.cpp's span, so its owner is unproven; this unit defines it as `RaceSound::NotifyContactImpulse`, after OnActivate (`GameplayDefaults.cpp` until U5, 2026-12-08; provisional, the class's unit). |
| `cursor.cpp` | `src/krusty2/cursor.cpp` | Renamed from `GameCursor.cpp`; 8 calibration cases exact. |
| `dirlist.cpp` | `src/krusty2/dirlist.cpp` | Renamed from `DirectoryList.cpp`. `GetCount` (folded into `0x004673b0`, place unknown) moved in from the `Group5_DirectoryList.cpp` bring-up; exact. 28 cases exact. DriveList's constructor moved in from `StartupListConstructors.cpp` (U5, 2026-12-07; provisional, the class's unit): an identical-code fold at `0x004676a0`, outside any unit's span ([STARTUP_LIST_CONSTRUCTORS.md](STARTUP_LIST_CONSTRUCTORS.md)). |
| `Parser.cpp` | `src/krusty2/Parser.cpp` | `D:\aardvark\VC\krusty2\Parser.cpp` (`0x0056f864`). ParserList's constructor moved in from `StartupListConstructors.cpp` (U5, 2026-12-07; provisional, the class's unit, which holds every other ParserList method): an identical-code fold at `0x004aae20`, outside any unit's span, shared with the GroundFogableObject and NetPendingList constructors ([STARTUP_LIST_CONSTRUCTORS.md](STARTUP_LIST_CONSTRUCTORS.md)). |
| `MSZoneInterface.cpp` | `src/krusty2/MSZoneInterface.cpp` | `__FILE__` `0x0056e1b4`. MSZoneInterfaceBase's constructor moved in from `ZoneInterfaceLifetime.cpp` (U5, 2026-12-07; provisional, the class's unit): an identical-code fold at `0x004676a0`, outside any unit's span, shared with the DriveList, AuralScapeListener, FontTextureManager and TypeRegistry constructors. The base has no other method; the unit defines MSZoneInterface's, among them SetDirectPlay, which sets the two pointers the constructor clears. The caller is TrackGame::CreateGameObjects in trkgame.cpp ([STARTUP_DEFAULT_METHODS.md](STARTUP_DEFAULT_METHODS.md)). |
| `gameobj.cpp` | `src/krusty2/gameobj.cpp` | Renamed from `GameObject.cpp` (the class header stays `GameObject.h`); 43 cases exact. |
| `Texmap.cpp` | `src/krusty2/Texmap.cpp` | Renamed from `TextureMap.cpp`; 13 cases exact. |
| `Track.cpp` | `src/krusty2/Track.cpp` | `D:\aardvark\VC\krusty2\Track.cpp` (`0x0057508c`). PlaceNear `0x00517340` moved in from its sample, in retail order; not exact. |
| `trkgame.cpp` | `src/krusty2/trkgame.cpp` | Renamed from `TrackGame.cpp`; 19 cases exact. |
| `uiinfo.cpp` | `src/krusty2/uiinfo.cpp` | `D:\aardvark\VC\krusty2\uiinfo.cpp` (`0x00575780`). ResetDefaults `0x00522440` and FindDataFile `0x005238f0` moved in from their sample, in retail order; not exact. 35 cases exact. The file keeps its class-era spelling until the rename pass. |
| `wrecker.cpp` | `src/krusty2/wrecker.cpp` | All 30 retail functions in order (renamed from `Wrecker.cpp`); `SprayContactParticles` is exact, `PushProbesOutOfBox` is not. Both agree with retail under `tools/emu_diff.py` (400 runs each). |
| `ConstraintMethodCollisionModel.cpp` | `src/krusty2/ConstraintMethodCollisionModel.cpp` | Retail order from the contact callback `0x0043b800`; 19 targets exact. `ApplyContactImpulse` moved in from its sample and is not exact (2515/2619); its forms tried are in [PHYSICS_VALIDATION.md](PHYSICS_VALIDATION.md#applycontactimpulse-0x0043bdb0-forms-tried). `CollisionCallbacks.cpp` merged in (U5, 2026-12-08; provisional, its only user): the empty hit-by callback is the fold at `0x00464e90`, inside FollowCam.cpp's span, which places no owner; SetRenderContext, the one function that names it, installs it ([CONSTRAINTMETHODCOLLISIONMODEL.md](CONSTRAINTMETHODCOLLISIONMODEL.md#collision-hit-by-default-callback)). |
| `RaceStatus.cpp` | `src/krusty2/RaceStatus.cpp` | `BuildStatusList` (it loads this unit's `__FILE__`) moved in from its sample and a bring-up copy; now exact. 22 cases exact. |
| unnamed (`0x00497cb0..0x004987ec`) | `src/krusty2/KrustyBikeCamera.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). `Tick` moved in from its sample and a bring-up copy and now passes the unit's own y axis; not exact. 24 cases exact. |
| `SelectGamePicProcs.cpp` | `src/krusty2/SelectGamePicProcs.cpp` | `SendStartMessage`, `FillBikeRiderLists` and MPBikeRiderDlg `Tick` moved in from their sample and two bring-up copies, in retail order; not exact. MPBikeRiderDlg `ApplyChosenRider` joins the folded bodies at the end. 55 cases exact. |
| `CarProcedural.cpp` | `src/krusty2/CarProcedural.cpp` | Slot 10 `Tick` and `PositionAtTime` moved in from their sample and a bring-up copy, in retail order; not exact. `Tick` calls the exact `OrientationAxesFromAngles` (OrientationAxes.cpp) instead of the bring-up's private copy. 16 cases exact. |
| `MorphBastardModifier.cpp` | `src/krusty2/MorphBastardModifier.cpp` | `LoadParameterFile`, `ControllerAngles` and slot 27 `ModifyMesh` moved in from their sample and two bring-up copies, in retail order; not exact. KrustyBike.cpp's `KbMorphMod` view links to the loader through a link alias. 15 cases exact. |
| `EcoSystem.cpp` | `src/krusty2/EcoSystem.cpp` | `D:\aardvark\VC\krusty2\EcoSystem.cpp`. Six near misses (`TestDistance`, `ReadEst`, `BuildCollisionObjects`, `WriteListing`, `GenerateObjects`, `Render3D`) are in retail order; not exact. Render3D reads the unit's own draw toggle and counters. 46 cases exact. `Vegetation::GetCollisionObject` `0x004570a0` lies between the unit's `__FILE__` loads at `0x456aa8` and `0x4573a8`; not exact (103/386). |
| `TextureCache.cpp` | `src/krusty2/TextureCache.cpp` | `D:\aardvark\VC\krusty2\TextureCache.cpp` (xref `0x0050c4e2`); CacheTexture's and ManagedTexture's code, which follows, are units of their own, TextureCachePage.cpp and TextureManaged.cpp: U4 found nothing but pick-any copies to tie them here. `RepackWholePages` and `RepackWithPartialBlits` moved in from their sample and a bring-up copy, in retail order; not exact. The bring-up's `UnknownTimer` pair duplicated PeakHold's exact `Peak`/`Record` and is now linked to them by alias. 15 cases exact. TextureCachePage.cpp gained `CopyMipLevels` `0x005102d0` from its sample, at the end in retail order; not exact. |
| `Tgafile.cpp` | `src/krusty2/Tgafile.cpp` | `D:\aardvark\VC\krusty2\Tgafile.cpp`. `WriteTga` `0x00512990` moved in from its sample, in retail order; not exact. 22 cases exact. |
| unnamed (`0x004a10e0..0x004a1d10`) | `src/krusty2/MatrixUtil.cpp` | No `__FILE__` anchor; the file is named for its contents (provisional). `ProjectPoints` `0x004a1a50` moved in from its sample, in retail order; not exact. `TransformPoints` `0x004a1b00` moved in after it from the `Group0_Math.cpp` bring-up; strict exact as inline assembly, as in retail ([INLINE_ASM.md](INLINE_ASM.md); emu case `transform_points`). The shadow passes call both by name. 18 cases exact. |
| `BackgroundImage.cpp` | `src/krusty2/BackgroundImage.cpp` | `D:\aardvark\VC\krusty2\BackgroundImage.cpp`. `GetDc` `0x004049d0` (between `0x00404700` and `0x00404c80`) and its two scratch globals moved in from their sample; not exact. 21 cases exact. DrawBackground (slot 27) moved in from `BackgroundImageHooks.cpp` (U5, 2026-12-07; provisional, the class's unit): an identical-code fold at `0x004627f0`, inside Fog.cpp's span (Fog::Tick); it precedes its caller RenderPre3D ([BACKGROUNDIMAGE.md](BACKGROUNDIMAGE.md#drawbackground)). |
| `PCInputDeviceType.cpp` | `src/krusty2/PCInputDeviceType.cpp` | `D:\aardvark\VC\krusty2\PCInputDeviceType.cpp` (`0x005703ac`, the DirectInput error reports). The joystick (`0x004c3166`, `0x004c39ac`, `0x004c3a8b`), keyboard (`0x004c4647`..`0x004c46f1`) and mouse (`0x004c4d50`) readers load it; the three classes run joystick `0x004c2770..0x004c43ba`, keyboard `0x004c43c0..0x004c48b1`, mouse `0x004c48c0..0x004c4ed8`. Renamed from `PCJoystickDevice.cpp`; `PCKeyboardDevice.cpp` and `PCMouseDevice.cpp` merged in after `PauseForceFeedback`, in that order (U3). Every section of the three old objects is unchanged but for the `__FILE__` literal; the class headers keep their names. `ReadBufferedState` `0x004c3100` and `ReadImmediateState` `0x004c3790` moved in from their samples after `ApplyAxisDeadZone`, in retail order; not exact. 45 cases exact. |
| unnamed (`0x004238c0..0x00423f6d`) | `src/krusty2/BitString.cpp` | No `__FILE__` anchor; bracketed by bikerace.cpp and BlockAllocator.cpp. The range holds GR_BitString's methods and nothing else, with no data of either neighbour, so it is a unit of its own (strong inference) whose name sorts in bikerace\|BlockAllocator: the file is named for its RTTI class without the `GR_` prefix (provisional; U4 renamed `GR_BitString.cpp`, which sorted under G). The sub-word shifts `0x004239c0` and `0x00423b70` moved in from their samples, in retail order; not exact. `ReadBits` `0x00423ef0` is strict exact as inline assembly ([INLINE_ASM.md](INLINE_ASM.md)). Every function of the range is here (11 written, plus the deleting destructor VC6 generates); 9 cases exact. |
| unnamed (GraphicsTest, `0x0047bc70..0x0047c87c`) | `src/krusty2/GraphicsTest.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). `DrawCircle` `0x0047bd10` moved in from its sample, between the destructor `0x0047bd00` and `0x0047c0b0` in retail order; not exact (885/917, [GRAPHICSTEST](GRAPHICSTEST.md)). 18 cases exact. |
| unnamed (GridNode, `0x004838a0..0x00484dd0`) | `src/krusty2/GridNode.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). Slot 1 `IntersectSegment` `0x00483d40` moved in from its sample, between `0x00483910` and `0x00484d70` in retail order; not exact (inline-asm fistp rounding). 4 cases exact. |
| unnamed (MediaControl) | `src/krusty2/MediaControl.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). `Open` `0x004a2560` moved in from its sample, after the destructor `0x004a2490` in retail order; strict exact since 2026-11-29 ([PUBLISHED_SOURCES](PUBLISHED_SOURCES.md)). 17 cases exact. |
| unnamed (Camera) | `src/krusty2/Camera.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). Slot 28 `UpdateMatrices` `0x0042ee30` moved in from its sample, between `0x0042eb10` and `0x0042f090`; exact (the radian field of view carries a `(float)` cast). 33 cases exact. The whole file now follows retail order. The default near and far planes moved in from `GraphicsState.cpp` (U5, 2026-12-08; strong inference): VC6 emits an object's plain `.rdata` ahead of its COMDATs, and the two floats (`0x00550f6c`, `0x00550f70`) come right before Camera's vtable COMDAT (its locator pointer at `0x00550f74`), after BoundingBoxTreeBuild.obj's constants; of this object and BoxTransform.obj, which links between, only this unit's code reads them ([GRAPHICS_STATE.md](GRAPHICS_STATE.md#owners)). |
| `overlay.cpp` | `src/krusty2/overlay.cpp` | `D:\aardvark\VC\krusty2\overlay.cpp`. `RestoreRect` `0x004b6710` moved in from its sample, in retail order; not exact (105/365). `Overlay::Tick` (slot 10, folded into `0x00499ae0`, place unknown) moved in from the `Group0_Overlay.cpp` bring-up; exact. 11 cases exact. The file keeps its class spelling for now. |
| `FollowCam.cpp` | `src/krusty2/FollowCam.cpp` | `D:\aardvark\VC\krusty2\FollowCam.cpp` (`0x0056b220`; every xref inside `0x00462ee0..0x004670fb`). The constructor `0x00462ee0`, ProcessCameraInput `0x00463a30`, LoadCameraFile `0x004650e0` and Tick `0x00465c20` moved in from their samples in retail order; not exact. 38 cases, the rest exact. File name keeps the class spelling for now. |
| `Krusty3DObjects.cpp` | `src/krusty2/Krusty3DObjects.cpp` | `D:\aardvark\VC\krusty2\Krusty3DObjects.cpp` (`0x0056c98c`). VisualCue::Tick `0x0048b100` and BonusObjectManager::ShowValue `0x0048d1e0` moved in from their samples in retail order; ShowValue is exact, VisualCue not (268 of 2796 bytes, register allocation only). 38 cases exact. |
| `TextService.cpp` | `src/krusty2/TextService.cpp` | `D:\aardvark\VC\krusty2\TextService.cpp` (`0x00574b30`). DrawTextInto, DrawText4444, DrawText1555 and LayoutText (`0x0050b080..0x0050bd30`) are in retail order; not exact. 7 cases exact. |
| `EventManager.cpp` | `src/krusty2/EventManager.cpp` | `D:\aardvark\VC\krusty2\EventManager.cpp` (`0x0056a940`). Functions in retail order; CreatePodiumScene `0x0045d480` is exact since 2026-12-07. 42 cases exact. |
| `DebugOverlay.cpp` | `src/krusty2/DebugOverlay.cpp` | `D:\aardvark\VC\krusty2\DebugOverlay.cpp` (`0x00568d04`). LoadFont `0x00447a00` moved in from its sample in retail order and is exact. 14 cases exact; the unit layout sweep reports it identical. |
| `BoundingBoxTreeBuild.cpp` | `src/krusty2/BoundingBoxTreeBuild.cpp` | `D:\aardvark\VC\krusty2\BoundingBoxTreeBuild.cpp` (`0x005682bc`). GatherModelTriangles `0x0042c260` moved in from its sample, between `0x0042bf90` and `0x0042c8c0` in retail order; not exact (1626/1627). It replaced the bring-up copy `Group0_GatherModelTriangles.cpp`. 28 cases exact. |
| `Griddraw.cpp` | `src/krusty2/Griddraw.cpp` | `D:\aardvark\VC\krusty2\Griddraw.cpp` (`0x0056c288`). GetVertex `0x0047de90`, RebuildBlockBuffers `0x0047f210`, ComputeViewerDetail `0x004815e0` and WalkVisibilityQuadrants `0x00481de0` moved in from their sample in retail order; not exact. The block tests `0x00481a20`..`0x00481db0`, written after `0x004835c0` before, moved to their retail place. `OnMaskCleared` (folded into `0x00464e90`, place unknown) moved in from the `Group3_GridNodeStubs.cpp` bring-up; exact. The box-test counter `g_gridBoxTests` `0x0068a084` is defined here, taken from the `Group1_Globals.cpp` bring-up. 60 cases exact. |
| `TrackOverlay.cpp` | `src/krusty2/TrackOverlay.cpp` | `D:\aardvark\VC\krusty2\TrackOverlay.cpp` (`0x00575290`). DrawStandings `0x00519a20`, DrawRacers `0x0051bed0`, IntersectLineCircle `0x0051c4f0` and DrawTrackOutline `0x0051c720` moved in from their samples and a bring-up copy, in retail order; DrawStandings and DrawRacers are not exact. IntersectLineCircle, DrawTrackOutline, CollectRacers `0x0051d730`, DrawNameTag `0x0051e3f0` and DropTextOverlay::Setup `0x0051af00` are exact. 102 cases exact. `StatsOverlayDefaults.cpp` merged in (U5, 2026-12-07; provisional, the class's unit): StatsOverlay::SetCueIndex is an identical-code fold at `0x00464e80` (FollowCam.cpp's span), and the unit holds every other out-of-line StatsOverlay method ([TRACKOVERLAY.md](TRACKOVERLAY.md#statsoverlay-cue-default-method)). |
| `PCGame.cpp` | `src/krusty2/PCGame.cpp` | `D:\aardvark\VC\krusty2\PCGame.cpp`. ProfileDisplays `0x004c0d10` moved in from its sample, after `0x004c0c60` in retail order; not exact. 36 cases exact. |
| `ProCircuitProcs.cpp` | `src/krusty2/ProCircuitProcs.cpp` | `D:\aardvark\VC\krusty2\ProCircuitProcs.cpp` (`0x005719e0`). In retail order; PCCentralBikeRiderDlg::Tick `0x004d72c0` and PayOutRace `0x004d8c40` (exact) and the PCBailoutDlg/PCBunnyDlg HandleEvent `0x004d8fc0`/`0x004d9860` (not exact) moved in from their sample. They replaced four bring-up copies. The two folded SPBikeRiderDlg bodies (`0x0044fa00`, `0x0044fab0`) stay after `0x004d72a0`. 39 cases exact. |
| `PCTexMap.cpp` | `src/krusty2/PCTexMap.cpp` | `D:\aardvark\VC\krusty2\PCTexMap.cpp` (source xref). CreateSurface `0x004c69c0`, Clone `0x004c71c0` and CopyRectTo `0x004c7b40` moved in from their samples in retail order; not exact. 27 cases, the rest exact. File name keeps the class spelling for now. `TextureSurfaceState.cpp` merged in (U5, 2026-12-07; provisional): `g_DebugDumpTextureLevels` `0x00689968` lies between PCRenderTarget.obj's `.bss` (`0x0068995c`) and AxisSettle.obj's (`0x00689970`); of the units linked between them only this one uses it (CreateSurface's load at `0x004c7096`), so adjacency and the user are the evidence ([PCTEXTUREMAP.md](PCTEXTUREMAP.md#creating-texture-surfaces)). `g_DebugCountTextureMemory` `0x00689964`, the word before it, moved in from `GraphicsState.cpp` on the same evidence (U5, 2026-12-08; provisional): this unit alone reads it. |
| `PCVideoCard.cpp` | `src/krusty2/PCVideoCard.cpp` | `D:\aardvark\VC\krusty2\PCVideoCard.cpp`. CreateModeSurfaces `0x004ca520`, ProbeNonLocalTextureMemory `0x004ca5a0`, ProbePartialTextureUploads `0x004cab00` and MeanTextureChannelDifference `0x004cb330` moved in from their samples, in retail order; not exact. 23 cases exact. The gamma ramp `0x00570570` moved in from `GraphicsState.cpp` (U5, 2026-12-08; provisional): VC6 emits an object's plain `.data` ahead of its COMDATs, and the ramp follows PCTexMap.obj's last string (`.bmp`, `0x00570568`), so it opens the next object's `.data`; its one reader is CreateFlipChain. The DirectDraw error strings after it then belong to this object too, which puts ReportDirectDrawError (`0x004c86e0`, in PCTexMap.cpp) at the head of this unit's code; that move is not made ([GRAPHICS_STATE.md](GRAPHICS_STATE.md#owners)). |
| `TextureMapManager.cpp` | `src/krusty2/TextureMapManager.cpp` | The shared texture surfaces `0x0068a36c` and `0x0068a394` moved in from `GraphicsState.cpp` (U5, 2026-12-08; provisional): they lie right after Texmap.obj's `.bss` and before Tire.obj's, and of those objects and the six linked between them, only this one uses them (its constructor clears them, its destructor releases them) ([GRAPHICS_STATE.md](GRAPHICS_STATE.md#owners)). |
| `VideoCard.cpp` | `src/krusty2/VideoCard.cpp` | The display list `g_Displays` `0x0068a754` and `g_DisplayCount` `0x0068a764` moved in from `GraphicsState.cpp` (U5, 2026-12-08; provisional): they lie right after VehicleCamera.obj's `.bss` and before VisibilityQuadTree.obj's, and of those objects and the two linked between them (vfwdeco.cpp, this one) only this one uses them, in DeleteDisplays ([GRAPHICS_STATE.md](GRAPHICS_STATE.md#owners)). |
| `Net.cpp` | `src/krusty2/Net.cpp` | `D:\aardvark\VC\krusty2\Net.cpp`. DispatchMessages `0x004aced0` moved in from its sample, in retail order, with its `MessageAt` helper; not exact. 86 cases exact. |
| `NetThread.cpp` | `src/krusty2/NetThread.cpp` | `D:\aardvark\VC\krusty2\NetThread.cpp`. ReceiveMessages `0x004af8e0` moved in from its sample, in retail order; the buffer-size static `0x006886dc` is `s_ReceiveBufferSize`. All five functions exact. |
| `PCAudio.cpp` | `src/krusty2/PCAudio.cpp` | `D:\aardvark\VC\krusty2\PCAudio.cpp`. The loader thread `0x004bdc00` and `SetPrimaryFormat` `0x004be910` moved in from their samples, in retail order; not exact. Every function of `0x004bb630..0x004bed40` is here; 76 cases exact. |
| `GUIManager.cpp` | `src/krusty2/GUIManager.cpp` | `D:\aardvark\VC\krusty2\GUIManager.cpp`. CopyScreenToTexture `0x00486170` and SetPointerDevice `0x00488120` moved in from their samples, in retail order; not exact. HiResMeter::SetRenderContext `0x00488440` is strict exact. 103 cases exact. GroundFogableObject's constructor moved in from `GroundFogableObject.cpp` (U5, 2026-12-07; provisional, the class's unit): an identical-code fold at `0x004aae20`, outside any unit's span, shared with the ParserList and NetPendingList constructors; the unit holds the class's only other method, FogVertices `0x00484f10`, which the constructor now precedes ([TERRAIN.md](TERRAIN.md#terrain-cell-conversion)). GUIManager::OnPaletteChanged moved in from `GUIManagerHooks.cpp` (U5, 2026-12-07; provisional, the class's unit): an identical-code fold at `0x00464e90`, inside FollowCam.cpp's span; it precedes its caller Tick, which keeps its call; UIDialog's destructor in gameui.cpp calls it too ([EMPTY_LIFECYCLE_PROVIDERS.md](EMPTY_LIFECYCLE_PROVIDERS.md)). |
| `ResourceManager.cpp` | `src/krusty2/ResourceManager.cpp` | `D:\aardvark\VC\krusty2\ResourceManager.cpp` (`__FILE__` `0x00572b64`). AddArchive `0x004e9030` moved in from its sample, in retail order; not exact. |
| `recorder.cpp` | `src/krusty2/recorder.cpp` | `D:\aardvark\VC\krusty2\recorder.cpp`. The worker thread `0x004e6f80` (first in the unit) and slot 10 `Tick` `0x004e7d60` moved in from their samples, in retail order; not exact. 12 cases exact. The file keeps its old spelling for now. |
| `BlockAllocator.cpp` | `src/krusty2/BlockAllocator.cpp` | `D:\aardvark\VC\krusty2\BlockAllocator.cpp` (`0x00568264`, loaded by AllocateBlock `0x00424079` and Clear `0x004240d8`; confirmed). The range `0x00423f70..0x0042413b`, between BitString.cpp and bmpfile.cpp's ReadBitmap `0x00424140`, is strong inference. All seven functions are exact in the linked game and in retail order (the destructor `0x00423fb0` moved up after the constructor). |
| `Particles.cpp` | `src/krusty2/Particles.cpp` | `D:\aardvark\VC\krusty2\Particles.cpp` (`0x0056fa00`, loaded twice by Create `0x004ba4d0`; confirmed). ParticleManager `0x004ba390..0x004bb61f`; `Create` moved ahead of `AddParticle` and `Tick`, so the file is in retail order. `Render3D` `0x004bac60` follows `CompareParticleDepth`; not exact. It rounds with the inline-asm fistp helper at `0x004bb26b` and `0x004bb2a5` ([INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md)). Its function static's atexit stub keeps the name `_$E2` (the unit has no other initialiser), and the `qsort` prototype is the unit's. The three `.bss` symbols now share one object, so their offsets in it differ from both builds before (retail: guard `0x00689154`, `g_particleCellUVs` `0x00689158`, `s_particleWorld` `0x006898f8`); no function byte changed. 7 cases exact. |
| unnamed (BaseObject, `0x00405120..0x0040518f`) | `src/krusty2/BaseObject.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). A separate unit by strong inference: the code sits between BackgroundImage.cpp's pick-any COMDATs (`0x00404e60..0x0040511f`) and Bike.cpp's first function `0x00405190`, and the vtable `0x005507c0` (COL `0x0055aa38`) lies between BackgroundImage's and Bike's (`0x0055085c`) in `.rdata`. AddRef and Release fill slots of earlier objects' vtables, so they are not pick-any copies. Already in retail order; `GetRefCount` folds to `0x00401940`. |
| unnamed (particle emitters, `0x004b8a00..0x004b9f3f`) | `src/krusty2/ParticleEmitter.cpp` | No `__FILE__` anchor (UNATTRIBUTED.md's `ParticleEmitter.cpp` is provisional). One unit by strong inference: a single kVec3 `_$E` set `0x004b9e00..0x004b9f3f` closes all four classes, which are not in alphabetical order, between Parser.cpp and Particles.cpp. The four classes and the vector constants are one file (name provisional), Dust, DirtChunk, DirtSpray, Spark and then the vector constants, in retail order (Dust and Spark `Tick` ahead of `SetPosition`/`SetColor`); the shared `Create` fold `0x004ba040` lies in SteamParticleEmitter's span. 23 cases exact. SteamParticleEmitter (`0x004b9f40..0x004ba382`, 10 cases exact, now in retail order with `Tick` after `Create`) directly precedes ParticleManager with no unit marker; whether it heads Particles.cpp is provisional, so it is a unit of its own, `src/krusty2/ParticleEmitterSteam.cpp` (U4). |
| `soultree.cpp` | `src/krusty2/soultree.cpp` | SetMatrixIn `0x004fb8c0` (1075/1096) and SetAxesIn `0x004fc050` (exact), with the transpose COMDAT `0x004fefb0`, and Scale `0x004fd340` (618/630) are defined here. SetPositionVec3(Vec3), the by-value spelling of SetPosition `0x004fc630`, moved in from `SoultreePositionValue.cpp` (U5, 2026-12-07; provisional, the class's unit): its callers are in D3DIMSoultreeMotnctrl.cpp and the Tire range, and the address is an identical-code fold with SetPosition ([SOULTREE.md](SOULTREE.md#by-value-soultree-position-providers)). |
| `D3DIMSoultreeShadow.cpp` | `src/krusty2/D3DIMSoultreeShadow.cpp` | Slots 29 `0x00446c30` (739/771) and 30 `0x00446f40` (exact 1524/1524) follow UpdateTexelSize, with slot 30's scratch statics. Slot 29's matrix product brackets `_22`/`_23` in retail's sum order, which breaks slot 27's exact match, so it is a separate inline `D3DIMCameraMatrixProduct` (named for the render target's camera matrix it multiplies by). The object's `.bss` offsets are reordered (VC6 placement); no function byte changed. |
| `ProjectedShadow.cpp` | `src/krusty2/ProjectedShadow.cpp` | Init `0x004da7b0`, ComputeBounds `0x004db0d0`, RenderShadow `0x004db8c0`, Present `0x004dbd30` and TintCasterVertices `0x004dc2b0` are in retail order; not exact. |
| `SoulTreePhysics.cpp` | `src/krusty2/SoulTreePhysics.cpp` | ContactSolveImpulse `0x005004a0` (940/1062) follows ResolveContactImpulse `0x00500220`; ContactVec3 and its helpers are defined in the unit. `SoultreeState.cpp` merged in (U5, 2026-12-07; provisional): `g_SoultreeInstanceCounter` `0x00689f14` directly follows the unit's `.bss` block (`0x00689ed8`..`0x00689f13`) and precedes Spheres.obj's (`0x00689f1c`..; SoultreeQuadTreeRenderer.cpp, linked between them, has no `.bss`), and its only user is the unit's InitializePhysics `0x00500c50`; one unbound word (`0x00689f18`) separates it from Spheres.obj, so adjacency and the user are the evidence ([SOULTREEPHYSICS.md](SOULTREEPHYSICS.md#soultree-instance-counter-storage)). |
| `Terrain.cpp` | `src/krusty2/Terrain.cpp` | PrepareGeometry `0x00507610` (masked 450/587) follows CastSegment's ClipRayToPlane copies, with its four file statics. Render3D is 3173/3173. `TerrainSupport.cpp` merged in (U3, 2026-12-14): its eleven file statics (the camera and ten peak holds, initializers `0x00505480..0x005055ff`) and AcquireOwnedObject `0x00505600` open the file, GetHeightRange `0x00508970` follows OnControlPress; every named section of the two old objects is unchanged in the merged one and the initializers are identical by content (Terrain's own eight renumbered `_$E36`..`_$E46`). `TerrainDrawState.cpp` merged in (U3, 2026-12-07): its twelve counters lie in the unit's data (`g_terrainDebugPage` before `g_terrainToggle718`, the other eleven inside its `.bss` span), so `g_terrainDebugPage` opens the file data and the others are defined where the file declared them; every named section of the object is unchanged ([TERRAIN.md](TERRAIN.md#data)). |
| `Game.cpp` | `src/krusty2/Game.cpp` | Game::Tick `0x004685d0` precedes ResetClock `0x00468880` in retail order; strict exact ([GAME.md](GAME.md#game-tick-and-profiling-calibration)). 41 cases exact. |
| `VisibilityQuadTree.cpp` | `src/krusty2/VisibilityQuadTree.cpp` | VisibilityClipper::TestBox `0x0052f570` and its file static `s_boxCorners` (`0x0068abc8`) lie between CullQuad `0x0052f4d0` and CullPolygon `0x0052fac0`; not exact (strict 1000/1358). `VisibilityControlState.cpp` merged in (U5, 2026-12-07): the query time `0x0068ab88` and the two debug toggles `0x0068ab9c`/`0x0068aba0` lie inside the unit's `.bss` block, between its own frozen camera, query timer and `g_collisionQuadTree` (strong inference), and the unit defines them where it declared them, before their first user; no code section changed ([VISIBILITYQUADTREE.md](VISIBILITYQUADTREE.md#visibility-control-storage)). |
| `LightEmitter.cpp` | `src/krusty2/LightEmitter.cpp` | `D:\aardvark\VC\krusty2\LightEmitter.cpp` (`0x0056ddf0`). LightManager::LightVertices `0x0049e4a0` loads it (free and malloc lines 0x13c/0x143), so it is confirmed here; it is strict exact (513/513, now a calibration case). Its private workers LightAny `0x0049e6b0`, LightOne `0x0049f1c0` and LightAmbientPlusOne `0x0049f8d0` lie between it and FindLightOfType `0x004a0190`, around the unit's operator- `0x0049f180` (strong inference); not exact. All four follow MarkChanged `0x0049e490` in retail order, with `LightingColorByte`, an out-of-line helper (no retail body: retail expands the cast in the workers). |
| unnamed (TerrainShadow, `0x00508ae0..0x0050a58f`) | `src/krusty2/TerrainShadow.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). Slots 27 `0x00508bc0` (2749/3087), 28 `0x005097d0` (exact, a calibration case) and 30 `0x00509aa0` (296/1788) lie between the unit's exact Attach `0x00508b80`, slot 29 `0x005099c0` and Render3D `0x0050a1a0` (strong inference). The file is in retail order. |
| unnamed (RenderTarget, `0x004e8c50..0x004e8d20`) | `src/krusty2/RenderTarget.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). Its own unit by strong inference: the constructor, the destructors and three methods lie after Rectangle2D, between recorder.cpp and ResourceManager.cpp, where `RenderTarget.cpp` sorts. Slots 18 `0x004806f0` and 19 `0x0044d710` are identical-code folds that DrawableGridNode's and other tables share, so they place no owner. The manifest planned to merge the unit into `Griddraw.cpp` on slot 18 alone; U3 did not, and since its second round the manifest counts no fold, so it lists the unit as unnamed at `0x004e8c50` with no merge plan ([MOVING_UNITS.md](MOVING_UNITS.md)). 8 cases exact ([RENDER_TARGET.md](RENDER_TARGET.md)). |
| unnamed (`0x0043a1e0..0x0043a327`) | `src/krusty2/CollisionOverlap.cpp` | No `__FILE__` anchor; bracketed by CollisionObject.cpp and CollisionPoint.cpp. The two sphere tests read no data of either neighbour (only the pooled `0.0f`), so nothing ties them to either ([Physics unit evidence](#physics-unit-evidence)); a unit of its own, whose name sorts in CollisionObject\|CollisionPoint (provisional; U4 renamed `CollisionQueries.cpp`, which sorted after CollisionPoint.cpp). Both exact. |
| unnamed (`0x0043b320..0x0043b7f9`) | `src/krusty2/ColorBlend.cpp` | No `__FILE__` anchor; bracketed by CollisionPoint.cpp and ConstraintMethodCollisionModel.cpp. TextService.cpp's font drawing calls the four helpers; they read only their own constants (`kInv15` `0x005511e0` and pooled floats) and call only `__ftol`, so nothing ties them to either neighbour ([Physics unit evidence](#physics-unit-evidence)). A unit of its own, named for its colour blends in CollisionPoint\|ConstraintMethodCollisionModel (provisional; U4 renamed `PixelBlend.cpp`, which sorted after PickDevice.cpp). All four exact. |
| unnamed (`0x00448560..0x00448953`) | `src/krusty2/DetectDirectX.cpp` | No `__FILE__` anchor; between DebugOverlay.cpp's code and the DeviceSetup unit's ([DEVICESETUP.md](DEVICESETUP.md)). GetDXVersion, the DirectX SDK sample with a Blade.dll check, reads only its own strings (`0x00568d44..0x00568da3`, just ahead of DeviceSetup's, an order two objects give as well as one) and the DirectX GUIDs, so no static, string or initializer set ties it to DeviceSetup's code: not merged. Named in DebugOverlay\|DeviceSetup (provisional; U4 renamed `DirectXVersion.cpp`, which sorted after DeviceSetup.cpp). |
| unnamed (`0x0048a2d0..0x0048a5a7`) | `src/krusty2/KeyboardMouse.cpp` | No `__FILE__` anchor; MouseDevice's methods, right after KeyboardDevice's code (`0x00489e30..`) and before Krusty3DObjects.cpp. They read only MouseDevice's table, a pooled float and ContainerList.h's pooled `__FILE__` string, and neither class has data or an initializer set of its own (their tables and RTTI are pick-any copies), so nothing shows one object; PCInputDeviceType.cpp holding the PC keyboard, mouse and joystick in one file is an analogy only. Named in KeyboardDevice\|Krusty3DObjects (provisional; U4 renamed `MouseDevice.cpp`, which sorted after Motnctrl.cpp). |
| unnamed (`0x0049c2f0..0x0049dd2a`) | `src/krusty2/KrustyZone.cpp` | No `__FILE__` anchor; MSZoneInterface's report methods between KrustyVCR's code and LightEmitter.cpp ([KRUSTYZONE.md](KRUSTYZONE.md)). Not KrustyVCR's tail: its plain `.data` (the header step tables `0x0056da74` and `kBikeTypeCounts` `0x0056db00`) follows the two strings only KrustyVCR's OpenRecording uses (`0x0056da64`, `0x0056da6c`), and VC6 puts an object's plain `.data` ahead of its pooled strings, so the two are separate objects (strong inference). Named in KrustyVCR\|LightEmitter (provisional; U4 renamed `ZoneReport.cpp`, which sorted after ZoneInterfaceLifetime.cpp). |
| unnamed (`0x004a9aa0..0x004aa001`) | `src/krusty2/MPFollow.cpp` | No `__FILE__` anchor; the tag ball and followed-racer helpers between Motnctrl.cpp and MSZoneInterface.cpp ([FOLLOWRACER.md](FOLLOWRACER.md)). They read only `LpGame` and pooled floats, so nothing ties them to either neighbour. Named in Motnctrl\|MSZoneInterface for the multiplayer follow (provisional; U4 renamed `FollowRacer.cpp`, which sorted after FollowCam.cpp). The picker `0x004a9d20` joined from its sample before U4. |
| unnamed (`0x004ae2f0..0x004ae455`) | `src/krusty2/NetComPort.cpp` | No `__FILE__` anchor; the serial settings for DirectPlay's COM port address, between Net.cpp's EnumPlayersCallback and NetProcs.cpp. The five functions read no data and call only each other, so nothing makes them Net.cpp's tail. Named in Net\|NetProcs (provisional; U4 renamed `SerialAddress.cpp`, which sorted after SelectiveGravityModel.cpp). |
| unnamed (`0x004b9f40..0x004ba382`) | `src/krusty2/ParticleEmitterSteam.cpp` | No `__FILE__` anchor; SteamParticleEmitter between ParticleEmitter's `_$E` set and Particles.cpp's ParticleManager. Its methods read only their table, `LpGame` and pooled floats, and the shared `Create` fold `0x004ba040` places no owner, so nothing makes it ParticleEmitter's tail or Particles.cpp's head: a unit of its own, named in ParticleEmitter\|Particles (provisional; U4 renamed `SteamParticleEmitter.cpp`, which sorted after StatsOverlayDefaults.cpp). 10 cases exact. |
| unnamed (`0x004cb6e0..0x004cbc4f`) | `src/krusty2/Physics.cpp` | No `__FILE__` anchor; AddAccelerationWithoutReversal and its vector `_$E` set between PeakHold's code and PhysicsBody's. PhysicsBody has a set of its own (`0x004cbf20`), so this is a different object (strong inference); nothing ties it to PeakHold's code, which has no data or set. Named in PeakHold\|PhysicsBody (provisional; U4 renamed `AxisSettle.cpp`, which sorted after AuralScape.cpp). |
| unnamed (`0x004d2940..0x004d347f`) | `src/krusty2/Powertrain.cpp` | No `__FILE__` anchor; EngineGearbox (its constructor, UpdateThrottle, AutoShift and DriveForce, with three strings of its own) and its vector `_$E` set between Point2D's code and ProCircuit.cpp. ProCircuit.cpp has a set of its own (`0x004d49e0`), so this is a different object (strong inference); nothing ties it to Point2D's code, which has no data or set. Named in Point2D\|ProCircuit (provisional; U4 renamed `GearRatios.cpp`, which sorted after GameUiHelpers.cpp). The gearbox's empty destructor moved in from `GameplayDefaults.cpp` (U5, 2026-12-08; provisional, the class's unit): its body is the fold at `0x00464e90`, inside FollowCam.cpp's span, which places no owner ([GAMEPLAY_DEFAULTS.md](GAMEPLAY_DEFAULTS.md)). |
| unnamed (`0x004da520..0x004da565`) | `src/krusty2/ProjectedCamera.cpp` | No `__FILE__` anchor; ShadowCamera's constructor, then its three inline overrides (`ShadowCamera.h`) in slot order, between ProCircuitProcs.cpp's `_$E` set and ProjectedShadow.cpp's constructor. The overrides are pick-any copies (`0x004da540` is GameObject::Step's too), which place no owner, and the constructor reads only ShadowCamera's table, so nothing makes it ProjectedShadow.cpp's head. Named in ProCircuitProcs\|ProjectedShadow (provisional; U4 renamed `ShadowCamera.cpp`, which sorted after SelectiveGravityModel.cpp). |
| unnamed (`0x005053b0..0x0050547b`) | `src/krusty2/TaskSwitch.cpp` | No `__FILE__` anchor; the task-switch keyboard hook between SurfaceMap's code and the Terrain unit's `_$E` set (`0x00505480`). Its two globals sit right ahead of Terrain's data (`g_taskSwitchAllowed` `0x00574684` before the header step tables at `0x00574688`, `g_taskSwitchHook` `0x00689fdc` before Terrain's vector set at `0x00689fe8`), as a separate object's do; in one object they would have to be defined above Terrain's includes. Nothing ties the hook to SurfaceMap's code. Named in SurfaceMap\|Terrain (provisional; U4 renamed `KeyboardHook.cpp`, which sorted after KeyboardDevice.cpp). |
| unnamed (`0x0052ff00..0x0052ff8f`) | `src/krusty2/WinIme.cpp` | No `__FILE__` anchor; SaveImeStatus and RestoreImeStatus with their two globals, between VisibilityQuadTree.cpp and wrecker.cpp. Nothing ties them to either neighbour. Named in VisibilityQuadTree\|wrecker (provisional; U4 renamed `ImeUiState.cpp`, which sorted after HiResMeterStorage.cpp). |
| unnamed (`0x0050f6a0..0x005102c5`) | `src/krusty2/TextureCachePage.cpp` | No `__FILE__` anchor; CacheTexture's methods (a page of the texture cache and its regions) between TextureCache.cpp's code and ManagedTexture's. They read only CacheTexture's table and ContainerList.h's pooled `__FILE__` string, with no static, string or initializer set of their own, so nothing makes them TextureCache.cpp's tail: not merged. Named in TextureCache\|TextureMapManager, ahead of ManagedTexture's unit (provisional; U4 renamed `CacheTexture.cpp`, which sorted after BoundingBoxTreeQuery.cpp). |
| unnamed (`0x00510500..0x005109bd`) | `src/krusty2/TextureManaged.cpp` | No `__FILE__` anchor; ManagedTexture's methods between CacheTexture's code and TextureMapManager.cpp. They read only ManagedTexture's table and `LpGame`, so nothing ties them to either neighbour. Named in TextureCachePage\|TextureMapManager (provisional; U4 renamed `ManagedTexture.cpp`, which sorted after Main.cpp). |
| unnamed (`0x004a2350..0x004a23d0`) | `src/krusty2/Mechanism.cpp` | No `__FILE__` anchor; GetMatrixRow and MovingPart's constructor between the quaternion helpers' vector `_$E` set (`0x004a2210..`) and MediaControl.cpp. They read no data and call only SoultreeObject's GetLocalMatrix and FindByName, so nothing ties them to either neighbour. Named in MatrixUtil\|MediaControl, after the quaternion helpers' unit (provisional; U4 renamed `MovingPart.cpp`, which sorted after Motnctrl.cpp). MovingPart's empty destructor moved in from `GameplayDefaults.cpp` (U5, 2026-12-08; provisional, the class's unit): the fold at `0x00464e90` places no owner. |
| unnamed (`0x004a1d10..0x004a234f`) | `src/krusty2/Mechanics.cpp` | No `__FILE__` anchor; the quaternion helpers QuatNormalize, QuatToMatrix and QuatFromMatrix and the vector `_$E` set (`0x004a2210..0x004a234f`, `.CRT$XCU` 179-182) between MatrixUtil.cpp's code and Mechanism.cpp's. MatrixUtil.cpp's own set of the same four constants (XCU 175-178, `0x004a1bd0..0x004a1d0f`) lies before them, and one file cannot define the same statics twice, so they are another object (strong inference). Math3D.cpp's IntegrateAdamsBashforth2 `0x004a1d10` and QuatDerivative `0x004a1f90` lie among these functions, before the one set: one object (strong inference), so U4 merged Math3D.cpp in, in retail order. Named in MatrixUtil\|Mechanism (provisional; U4 renamed `QuatUtil.cpp`, which sorted after QuatState.cpp). `QuatState.cpp` merged in (U5, 2026-12-08; provisional): `g_QuatIdentity` `0x006850b0` directly follows the unit's `.bss` block (`0x00685070..0x006850ab`) and precedes MemTag.obj's (`0x006850c0`); Mechanism.cpp and MediaControl.cpp, linked between them, have no `.bss`, and of the three only this unit reads it (QuatNormalize), so adjacency and the user are the evidence ([QUATUTIL.md](QUATUTIL.md#owner)). |
| unnamed (`0x0042e2b0..0x0042e33f`) | `src/krusty2/BoxTransform.cpp` | No `__FILE__` anchor; InvertRigidTransform, the out-of-line rigid-transform inverse CollisionObject calls, between BoundingBoxTreeBuild.cpp's code and Camera.cpp's. It reads no data. BoundingBoxTreeBuild's BuildModelBoxTree `0x0042dc90` inlines the same body, and retail has no initializer set between BoundingBoxTreeBuild's (`.CRT$XCU` 45-48) and Camera's (49-52), where this file's object has one (Math3D.h's): the copy may be BoundingBoxTreeBuild.cpp's tail or its pick-any copy of a header inline. Neither is proven, so it is not merged ([COLLISION_TRANSFORMS.md](COLLISION_TRANSFORMS.md)). Named in BoundingBoxTreeBuild\|Camera (provisional; U4 moved MoveBox to the query unit and renamed `CollisionTransforms.cpp`, which sorted after CollisionPoint.cpp). |

## Files without an owning unit

W4 U5 (2026-12-08) left these reconstruction files in place: retail gives
their definitions no unit, or the owning unit needs more than a move of
definitions. A pick-any COMDAT (a header inline's out-of-line copy, which
every object that calls it emits) lands wherever the linker keeps its first
copy, so its address names no owner; such bodies belong to their header
(U6).

| File | Why it stays |
|---|---|
| `VectorAddAssign.cpp` | `Vec3::operator+=` `0x00428060` is a pick-any copy inside BoundingBoxTree.cpp's code; BoundingBoxTree.obj, CollisionObject.obj and Vehicle.obj emit it. |
| `VectorScaleAssign.cpp` | `Vec3::operator*=` `0x0040ae00` is a pick-any copy inside Bike.cpp's code; Terrain.obj emits it too. |
| `VectorScaleLeft.cpp` | `operator*(float, const Vec3&)` `0x00428090` is a pick-any copy inside BoundingBoxTree.cpp's code; BikeAI.obj emits it too. |
| `VectorValueArithmetic.cpp` | `operator+` `0x00421cb0` and `operator-` `0x00421d00` are pick-any copies inside bikerace.cpp's code; Bike, BikeAI, BoundingBoxTree, CollisionObject, Motnctrl and Terrain emit them. |
| `CrossProduct.cpp` | `CrossProduct` `0x00515600` is a pick-any copy inside Tire.cpp's code; BikeAI, BoundingBoxTree and Motnctrl emit it. |
| `CollisionVectorConstructor.cpp` | `Vec3::Vec3(float, float, float)` `0x00404e60` is the first of the pick-any copies after BackgroundImage.cpp's code, and seven units emit it; `CollisionVec3` is a call view with no class unit. |
| `SoultreePhysicsMethods.cpp` | SoultreePhysicsBaseObject's small virtuals are inline members whose copies lie in the Bike, FollowCam, Motnctrl-to-MSZoneInterface and Terrain ranges. ResetBodyOrientation `0x004aa210` reads MSZoneInterface.obj's own `kVec3YAxis` (`0x00685190`), so retail compiled that copy in MSZoneInterface.cpp. Defined in SoulTreePhysics.cpp (the class's other methods and vtable) it would read that unit's vector instead; defined in MSZoneInterface.cpp it would be a matching-only form. The class header owns them (U6; [SOULTREE_PHYSICS_METHODS.md](SOULTREE_PHYSICS_METHODS.md)). |
| `VehicleWheelAttachment.cpp` | `VehicleWheel::UpdateAttachment` is Tire.cpp's `Tire::UpdateAttachment` `0x00515660` under the wheel type Bike.cpp calls it through. Tire.cpp owns it, but lacks the `VehicleWheel` view, so the merge waits for the two types to meet (W6). |
| `DeviceSetupState.cpp` | The PC-98 scan-code map `0x00568df8`, the keyboard subtype `0x005691f8` and the NT flag `0x0059ada8` are read only by the keyboard helpers at the end of DeviceSetup.cpp (`0x00449d40..0x00449e53`, TranslatePc98ScanCode to ValueUnlessPc98). The two tables are plain `.data` right after DeviceSetup.obj's strings (`0x00568da4..0x00568df5`) and before dirlist.obj's (`0x005691fc`), so they open the next object: the helpers and their data are likely an object of their own, linked between DeviceSetup.obj and dirlist.obj (provisional). Splitting DeviceSetup.cpp is not a move of definitions. |
| `Rectangle2DState.cpp` | The four rectangle indices FontTexture::Load reads have adjacency only. |
| `BikeClassData.cpp` | KrustyBike.cpp's by its `.data` (strong inference); it waits for the record that follows it ([KRUSTYBIKE.md](KRUSTYBIKE.md#owner)). |
| `GraphicsState.cpp` | The blade device GUID heads the DirectX GUIDs (W6 T2); no reader lies near the detail presets and the active pointer ([GRAPHICS_STATE.md](GRAPHICS_STATE.md#owners)). |
| `BikeRaceDebugState.cpp` | The six debug lines are BikeAI.cpp's, which declares five of them as `Vec3[2]` views ([BIKERACEDEBUGSTATE.md](BIKERACEDEBUGSTATE.md#owners)). |

## Header arrangement

W4 U6 (2026-12-14). VC6 breaks some scheduling ties by how many declarations
come before a function ([VC6_OPERAND_ORDER](VC6_OPERAND_ORDER.md#23-practical-consequences)),
so a header edit moves every unit that includes the header by a fixed number
of typedef-equivalents, modulo 64. A typedef, forward declaration,
parameterless prototype or included file counts one; a one-parameter
prototype or an inline body such as `{ return 1; }` counts two. Shifts add
up across edits. The seven sentinels (`config/sentinels.json`) are the
functions near an edge of their window, and each changes only at certain
shifts. From the tree after U6:

| Sentinel | Changes at (typedef-equivalents added) |
|---|---|
| Terrain::Render3D | 5, 27..29, 31, 32, -28, -23, -16, -1 |
| FillFileList | 12..25 |
| PCStartupDlg::AddCircuitRow | 19, 25, -28, -23, -21..-15, -13, -11 |
| BikeRace::CreateRacers | 1, 2, 4..6, 8..10, 13..15, 19, 20, 22, 23, 25, 26, 28, 29, -28, -26, -20..-18, -16, -15, -10, -9, -2, -1 |
| Scene::ReadLight | -12, -11, -4, -3 |
| ManagedTextureGroup::DrawSelection | 1..27, -27..-25, -13..-10 |

QuerySegmentObstacles, the seventh, was measured before U6 only: it changed
at 2 alone. `tools/decl_windows.py map` measures the table for a tree,
`shift` reads how far a variant tree moved each sentinel, and `solve` lists
the sets of variants whose summed shifts keep every sentinel; objproof over
every unit then decides, since a sentinel covers one function.

What U6 did, each step measured that way and the set proved together (every
other object IDENTICAL or COMDAT-ORDER):

- The narrow class headers GhostModCore.h, MorphBastardModifierCore.h,
  D3DIMSoultreeModifierCore.h and BikeNumberPainterCore.h are merged into
  GhostMod.h, MorphBastardModifier.h, D3DIMSoultreeModifier.h and
  BikeNumberPainter.h (D3DIMSoultreeModifier.h's alone moves CreateRacers
  by -1).
- `core/GameObject.h` (-1 in every unit that reached GameObject.h through it)
  and `core/DebugAlloc.h` (-22 where a unit included both allocator headers)
  are gone; their includers name the canonical headers.
- So RaceSound's Disable and Enable (+2 for CreateRacers) and
  ProjectedShadow's Render3D (+1 for CreateRacers and ReadLight), held since
  2026-12-08, are written ([RACESOUND](RACESOUND.md#disable-and-enable),
  [PROJECTEDSHADOW](PROJECTEDSHADOW.md#render3d)). CreateRacers ends at -21
  from where it was, inside its window.

What stays:

- `core/MemTag.h`: with it gone too, Terrain::Render3D and CreateRacers
  change.
- KrustyBikeCore.h, BikeCore.h, VehicleCore.h, SoultreePhysicsBaseObjectCore.h
  and SoultreePhysicsCharacterCore.h: in their full headers' units the merged
  class meets a second `kVec3Zero` of another type (the vector views W6 T6
  measured as blocked, [CLASS_MODEL](CLASS_MODEL.md)). BikeRaceCore.h
  meets BikeAI.cpp's own `g_ObstacleDebugUpperLine`, and GUIManager.h brings
  windows.h into TrackOverlay.cpp and trkgame.cpp, which declare CreateFontA
  and LoadLibraryA themselves with other return types.
- The bodies the held branches still carry: TextureMapManager::Render3D
  (`w3f-held-overrides`; +1 for every sentinel but QuerySegmentObstacles,
  and its unit is DrawSelection's), the inline BaseObject::GetRefCount and
  GameObject::Step (+2 each, `icf-held-inline`), RenderTarget's two alpha
  hooks (+4) and Game's OpenResources and CreateGameObjects (+4,
  `game-held-inline`). Together they add 13 to every sentinel and change
  FillFileList, CreateRacers and DrawSelection. Another change that moved
  every sentinel by 17, 20..22, 27, 29, -27, -21..-18 or -13 as well would
  let them all in; none of the merges above does, and no header in
  DrawSelection's closure declares anything unused.
- The pick-any vector helpers and SoultreePhysicsMethods
  ([Files without an owning unit](#files-without-an-owning-unit)): not tried:
  written inline in their headers, every caller may expand them where retail
  calls them, and their types are the blocked vector views.

## Physics unit evidence

The attribution evidence of the physics units. Strings and
xrefs come from `analysis/source_xrefs.json`. A bracket runs from the
predecessor's last game xref to the successor's first; the EH funclets at
`0x0054xxxx` are left out. [INITIALIZERS.md](INITIALIZERS.md) has the vector
sets and [UNATTRIBUTED.md](UNATTRIBUTED.md) the gap rows.

- **Bike.cpp, CollisionObject.cpp, SoulTreePhysics.cpp, Vehicle.cpp**
  (confirmed). Bike.cpp: string `0x00566e4c`, xrefs
  `0x00407c3a..0x0040943f`, bracket BackgroundImage.cpp `0x00404150` ..
  BikeAI.cpp `0x00414847`. CollisionObject.cpp: `0x00568614`,
  `0x00431dd8..0x0043a124`, bracket CollisionCharacter.cpp `0x00431a12` ..
  CollisionPoint.cpp `0x0043a347`. SoulTreePhysics.cpp: `0x00574320`,
  `0x00500d6c..0x00503f88`, bracket SoultreeMaterial.cpp `0x004ff835` ..
  SoultreeQuadTreeRenderer.cpp `0x00504710`. Vehicle.cpp: `0x00575918`,
  `0x00525e98..0x00526261`, bracket VCRfile.cpp `0x005252ed` .. vfwdeco.cpp
  `0x0052d07e`. Each file holds the methods of its class that lie
  contiguously in its bracket (strong inference); Bike.cpp also holds ten of
  Vehicle's that lie among its methods ([BIKE.md](BIKE.md#vehicles-methods)).
  Vehicle::ApplyCrashedControl and UpdateForceFeedback moved into Vehicle.cpp
  from `VehicleDefaults.cpp` (U5, 2026-12-07; provisional, the class's unit):
  identical-code folds at `0x00464e90`, inside FollowCam.cpp's span
  ([VEHICLE.md](VEHICLE.md#vehicle-default-and-pure-virtual-entries)).
  Bike's methods start at `0x00405190`, ahead of the constructor
  `0x00407700`, which holds the first xref. CollisionObject.cpp's first function, the hull cleanup `0x00431da0`,
  holds its first xref; the shape setters pass lines `0xd8..0x18a`.
  CollisionObject::Tick moved in from `CollisionObjectTick.cpp` (U5,
  2026-12-07; provisional, the class's unit): an identical-code fold with
  Overlay::Tick at `0x00499ae0`, inside krustyui.cpp's span
  ([COLLISIONOBJECT.md](COLLISIONOBJECT.md#collision-tick-forwarding)).
- **CollisionCharacter.cpp** (confirmed): string `0x00568554`, one xref
  `0x00431a12`, the debug `new(0xb8, __FILE__, 27)` of the CollisionObject in
  Load `0x004319c0`. The unit runs from the constructor `0x004318d0`, after
  CDAudio.cpp and ClipRectangle.cpp, to `0x00431da0`, CollisionObject.cpp's
  first function. RTTI: `CollisionCharacter : D3DIMSoultreeCharacter`, with
  GameObject a virtual base at `0x268` behind a vtordisp; primary table
  `0x0055110c`, GameObject table `0x0055109c`, vbptr table `0x0055113c`. Its
  functions: the constructor, the destructor core `0x00431980`,
  Load, slot 10 `0x00431b30`, slot 14 `0x00431cf0`, the vbase deleting
  destructor `0x00431d20` and the vtordisp thunks `0x00431d10` and
  `0x00431d60`..`0x00431d90`.
- **CollisionPoint.cpp** (confirmed): string `0x00568730`, one xref
  `0x0043a347`, the debug `new(0xc4, __FILE__, 27)` in AddCollisionPoint
  `0x0043a330`. RTTI `CollisionPoint` (no bases), table `0x005511d8`: slot 0
  the deleting destructor `0x0043b300`, slot 1 `0x0043b240`. Unit
  extent `0x0043a1e0..0x0043b320`: CollisionObject.cpp's last function
  `0x0043a050` precedes it and the pixel blend helpers at `0x0043b320` follow.
  Nothing ties the two sphere tests `0x0043a1e0`/`0x0043a270` to either
  neighbour, so whether they open this unit or close CollisionObject.cpp is
  open (tier 3); they are exact in `src/krusty2/CollisionOverlap.cpp`.
- **ConstraintMethodCollisionModel.cpp** (confirmed): string `0x00568818`,
  one xref `0x0043c7f9`, AddProbePoint's DebugRealloc at line 331. RTTI
  `ConstraintMethodCollisionModel : CollisionObject`; primary table
  `0x00551260`, GameObject-side table `0x005511f0` at offset 12. Its size is
  `0x10c` (`new(0x10c, "wrecker.cpp", 0x68)` at `0x005302e8`). Unit
  extent `0x0043b800..0x0043caa0`, followed by ControlInterface.cpp. It starts
  with the contact callback `0x0043b800`, which only slot 8 installs. Nothing
  ties the four pixel blend helpers before it (`0x0043b320..0x0043b7f9`, exact
  in `src/krusty2/ColorBlend.cpp`) to this unit. Slot 2 is the bare
  `ret` `0x0044d710` that six tables share, outside the extent. The
  out-of-line vector operators `0x0043c890` (`v / s`, between slot 14 and the
  vector set) and `0x0043ca20` (the 3x3 row-vector rotation after the set,
  ending `0x0043ca93`) are emitted with this unit, and ApplyContactImpulse
  calls them. Retail expands their constructor inside them but calls it out
  of line from ApplyContactImpulse (VC6's inline budget), which would need the
  original header's inline structure; the unit therefore declares them out of
  line. It defines both at its end (exact) under the pointer-form names the
  collision code calls, CollisionDivide and CollisionRotateVector
  ([CONSTRAINTMETHODCOLLISIONMODEL.md](CONSTRAINTMETHODCOLLISIONMODEL.md#out-of-line-operators)).
- **D3DIMSoultreeMotnctrl.cpp** (confirmed): string `0x00568b70`, 12 xrefs
  `0x004456e7..0x00445feb` (lines `0x64`..`0x12d`). Bracket
  D3DIMSoultreeModifier.cpp `0x0044544a` .. D3DIMSoultreeShadow.cpp
  `0x00447024`; the D3DIMSoultreeCharacter run `0x00445460..0x004466d8` fills
  it. RTTI: `D3DIMSoultreeCharacter : Character` and
  `Character : virtual GameObject`; primary table `0x00551530` (12 slots),
  GameObject table `0x005514c0` at offset `0x214`, vtordisp at `0x210`. The
  destructor core receives the GameObject pointer.
- **D3DIMSoultreeShadow.cpp** (confirmed): string `0x00568cac`, pushed by
  slot 30 `0x00446f40` at `0x00447023` and `0x00447043`; the other methods are
  contiguous members of the same class (strong inference). RTTI:
  `D3DIMSoultreeShadow : ShadowReceiver : GameObject`, tables `0x0055156c`
  and `0x005515ec` (ShadowReceiver), both at offset zero. The deleting
  destructor `0x00446890` is an identical-code fold that TerrainShadow
  shares. The setter `0x00447910` is placed with DebugOverlay.cpp
  ([DEBUGOVERLAY.md](DEBUGOVERLAY.md)).
- **KrustyBike.cpp** (confirmed): string `0x0056d3ac`; its xrefs and vector
  set are in [UNATTRIBUTED.md](UNATTRIBUTED.md). RTTI names the class through three
  tables, `0x00554548` (offset 0), `0x00554514` (540) and `0x005544a4`
  (5644). The unit runs from PickTrick `0x0048d780`, after Krusty3DObjects.cpp
  ends at `0x0048d77c`, to the vtordisp thunks `0x00497c30`/`0x00497ca0`
  before KrustyBikeCamera `0x00497cb0`.
- **Motnctrl.cpp** (confirmed): xrefs from `0x004a5659` (the MotionManager
  initializer, line 9) to `0x004a9a87` (FreeMotion, line `0x5a7`), the line
  numbers rising with the address; bracket MorphBastardModifier.cpp
  `0x004a5447` .. MSZoneInterface.cpp `0x004aa36c`. The functions that use
  `__FILE__` push the string; the others lie between them
  ([MOTNCTRL.md](MOTNCTRL.md)).
- **NormalDistribution.cpp, Nulls.cpp** (confirmed). NormalDistribution.cpp:
  string `0x0056ece4`, xrefs `0x004affcb` (the constructor's DebugMalloc,
  line `0x11`) and `0x004b0059` (the destructor's debug free, line `0x1e`);
  bracket NetThread.cpp `0x004afdea` .. Nulls.cpp `0x004b0109`. The unit is
  `0x004aff90..0x004b00d4`: the initializer, its atexit wrapper, the
  constructor, the destructor and `Lookup` `0x004b0070`, which lies in the
  Nulls.cpp bracket but directly follows the destructor and is a method of
  the same class. Nulls.cpp: string `0x0056ed14`, one xref `0x004b0109`, the
  `new(__FILE__, 5)` in the initializer `0x004b00f0` (its thunk is
  `0x004b00e0`). NullManager's methods `0x004b0160..0x004b01bb` follow, and
  ObjectPicker.cpp starts at `0x004b01c0`.
- **PhysicsBody.cpp, PhysicsRigidBody.cpp** (strong inference; the names are
  ours): RTTI PhysicsBody and PhysicsRigidBody, one Math3D vector set each.
  PhysicsBody.cpp is `0x004cbc50..0x004cc05c`, closed by the set
  `0x004cbf20..0x004cc05c` that its constructor reads. PhysicsRigidBody.cpp is
  `0x004cc060..0x004ccbcc`, closed by the set `0x004cca90..0x004ccbcc`. The
  PhysicsBody setters `0x004cc060..0x004cc110` (slots 27 and 31-35) between
  the two sets could also end a third, unknown unit; they stay at the head of
  PhysicsRigidBody.cpp to keep link order.
- **ProjectedShadow.cpp** (confirmed): string `0x00571fd8`, xrefs
  `0x004da745..0x004dacbc` (the destructor's frees at lines `0x5e`..`0x60`,
  Init's allocations at `0xaa`/`0xcd`, the array growth at `0xfe`/`0x102` and
  `0x115`/`0x119`, the vertex buffer at `0x131`/`0x134`). It spans
  `0x004da570..0x004dc610`: ShadowCamera's methods `0x004da520..0x004da560`
  precede it, and the `or ax, 0xffff` stub `0x004dc610`, slot 0 of seven
  other tables, follows. RTTI: `ProjectedShadow : GameObject`, vptr at +0,
  table `0x005575c8`, overriding slots 10, 12, 13 and 23. Slot 23 is the
  `xor eax, eax; ret 8` stub `0x004dc4c0` between slot 13 and the vector set,
  an identical-code fold shared with Terrain (slot 22) and StatsOverlay
  (slot 23) and registered with Terrain.cpp. The vector set
  `0x004dc4d0..0x004dc60b` closes the file.
- **Quadtree.cpp** (confirmed): string `0x00572040`, xrefs
  `0x004dc729..0x004ddce6`; bracket ProjectedShadow.cpp `0x004dacbc` ..
  Quantize.cpp `0x004dde47`. All QuadTree and QuadTreeNode targets
  (`0x004dc620..0x004ddd90`) lie inside it.
- **Shock.cpp** (strong inference; the name is ours): RTTI Shock (vptr +0,
  non-polymorphic MovingPart base +4), with InlineShock and RotatingShock
  derived from it. Unit extent `0x004f9a60..0x004fb1d7`, directly after
  SelectiveGravityModel.cpp's code (`0x004f9760..0x004f9a59`) and before
  soultree.cpp's first xref `0x004fdb7d`; it pushes no `__FILE__` string.
  It is a unit of its own because every unit that includes
  `src/krusty2/Math3D.h` builds its own four vectors and the two ranges
  build two sets: SelectiveGravityModel's
  `0x00689e08..0x00689e40` (initializers `0x004f9910..0x004f9a4b`) and this
  family's zero `0x00689e58`, X `0x00689e68`, Y `0x00689e78` and Z
  `0x00689e48` (XCU 275-278: the `jmp` thunks `0x004fafd0`, `0x004fb020`,
  `0x004fb070`, `0x004fb0c0` and the bodies `0x004fafe0`, `0x004fb030`,
  `0x004fb080`, `0x004fb0d0`).
- **Spheres.cpp, SteeringControl.cpp** (confirmed), linked back to back in
  `0x00504940..0x005051ec`. Spheres.cpp: string `0x00574568`, one xref
  `0x00504969`, the `new(__FILE__, 4)` in the initializer `0x00504950`. It
  owns `0x00504940..0x00504b5c`: the `g_pSphereManager` initializer, the
  constructor `0x005049c0`, the deleting destructor `0x005049f0`, the
  destructor body `0x00504a10` and the four vector initializers. RTTI
  `SphereManager` (COL `0x0055f290`), base GameObject, table `0x005581d8`,
  size `0x418`. SteeringControl.cpp: string `0x005745ac`, one xref
  `0x00504bd2`, the `new(__FILE__, 0x17)` in the constructor. It owns
  `0x00504b60..0x005051ec`: the constructor, the destructor `0x00504c50`,
  SetAxisFromDirection, SetAngle, AddAngle, SetAxisFromPoints and two sets of
  the four vectors (XCU 292-299; the unit declares the second as
  `kSecondVec3*`). SteeringControl has no RTTI.
- **Terrain.cpp** (confirmed): string `0x00574720`, xrefs
  `0x0050567c..0x00507b38`, the last two the debug deletes at lines `0x4b3`
  and `0x4d0`; bracket SteeringControl.cpp `0x00504bd2` .. Texmap.cpp
  `0x0050a6bc`. The vector set `0x005089a0..0x00508adc` closes the unit.
  RTTI: GameObject at offset zero and GroundFogableObject, which has no vfptr,
  at `0x2c`; both bases are kept.
- **Tire.cpp** (strong inference; the name is ours): RTTI Tire, unit
  extent `0x00512e30..0x00515dc0`; the unit's vector set (XCU 319-322) is read
  by the Tire code.
- **VisibilityQuadTree.cpp** (confirmed): string `0x00575a3c`, one xref
  `0x0052d4c9`, the node factory's `new(__FILE__, 0x4f)`. Bracket
  VideoCard.cpp `0x0052d22a` .. wrecker.cpp `0x005300f8`: VideoCard's
  `0x0052d240` and `0x0052d250` open it and Wrecker's constructor
  `0x0052ff90` closes it. RTTI: `VisibilityQuadTree : QuadTree` at offset zero
  (table `0x00558dfc`) and GameObject at `0x874` (table `0x00558d8c`);
  `VisibilityQuadTreeNode : QuadTreeNode`, table `0x00558e08`. The
  VisibilityClipper helpers `0x0052f0a0..0x0052fdbf` lie between the unit's
  second empty static `0x0052f080` and its vector initializers `0x0052fdc0`,
  which `.CRT$XCU` lists inside the unit's run (entries 340-347), so they are
  this unit's code (strong inference).

## Definition order

Besides the rows above, these units now define their bound functions in
ascending retail address order: `CollisionObject.cpp`, `Vehicle.cpp`,
`SoulTreePhysics.cpp`, `Tire.cpp`, `Bike.cpp`, `Quadtree.cpp`, `Shock.cpp`,
`CollisionCharacter.cpp`, `D3DIMSoultreeMotnctrl.cpp` (krusty2) and
`OptionProcs.cpp`, `krustyui.cpp`, `TextureMapManager.cpp`, `Fog.cpp`,
`FastMath.cpp`, `bikerace.cpp`, `ObjectPicker.cpp`, `VehicleCamera.cpp`,
`SurfaceMap.cpp`, `ConstraintMethodCollisionModel.cpp`, `Camera.cpp`,
`FollowCam.cpp` (reconstructed). The order covers every external
function whose COMDAT has a retail address, including definitions
without an address comment. Helpers without a binding (static and
inline functions, types, prototypes, file data) sit before their first
user. `#include` and `#pragma` lines stay ahead of everything that
followed them; the mid-file includes in `D3DIMSoultreeMotnctrl.cpp`
moved up for that reason. Each reorder left every function's bytes and
relocations unchanged in the object (`percmp`: 0 differences). A few
definitions stay before a caller that needs their declaration; each one
has a comment or an `//! order` tag saying so (`CollisionVec3Min`/`Max`, `VehVec3Equal`,
`InitFastSqrtTable`, `GuiProgressCallback`). Identical-code folds
(`ConstraintMethodCollisionModel` slot 2, `Terrain::OnControlRelease`,
`dirlist` `GetCount`, `Griddraw` `OnMaskCleared`, `Overlay::Tick`, three
`SelectGamePicProcs` handlers) resolve to another unit's address and keep
their place. The order counts only functions bound inside the unit's
main address range. Compiler-placed sections (`_$E` initializers,
statics after their first user, pick-any COMDATs) are not source order.
`Terrain.cpp` now follows retail order too, with every function's bytes
unchanged; its file data moved up before `Load` (its first user) and is
defined in retail `.data` order (`g_terrainToggle718` `0x00574718` before
`g_terrainQualityValue` `0x0057471c`), which swaps their two offsets in the
object (`percmp`: those 2 differences only). The earlier blocker
(declaration-order sensitivity of `Load` and `Render3D`) did not reproduce.
`g_terrainDebugPage` `0x00574714`, the word before them in retail `.data`,
is defined before them. Character's five default hooks (in Motnctrl.cpp,
`CharacterDefaults.cpp` until U5) have no order: all five are identical-code
folds at `0x00464e80`/`0x00464e90` inside FollowCam.cpp's span, which
carries no ownership evidence. The seven UI control defaults and UIEditBox's
two folds in gameui.cpp (`UIControlDefaults.cpp` and `UIEditBoxEvents.cpp`
until U5) StatsOverlay::SetCueIndex in TrackOverlay.cpp
(`StatsOverlayDefaults.cpp`) and CollisionObject::Tick in
CollisionObject.cpp (`CollisionObjectTick.cpp`) and the ParserList and
DriveList constructors in Parser.cpp and dirlist.cpp
(`StartupListConstructors.cpp`) and GroundFogableObject's constructor in
GUIManager.cpp (`GroundFogableObject.cpp`) and its palette hook
(`GUIManagerHooks.cpp`) and BackgroundImage::DrawBackground in
BackgroundImage.cpp (`BackgroundImageHooks.cpp`) and MSZoneInterfaceBase's
constructor in MSZoneInterface.cpp (`ZoneInterfaceLifetime.cpp`) and
Vehicle's two defaults in
Vehicle.cpp (`VehicleDefaults.cpp`) and SoultreeObject::SetPositionVec3 in
soultree.cpp (`SoultreePositionValue.cpp`, after the SetPosition it shares
`0x004fc630` with) and Scene's six logging calls and the scene finder's
destructor in SceneManager.cpp (`SceneCallbacks.cpp`,
`SceneArchiveFinderLifetime.cpp`) and the moving part's, the gearbox's and
the race sound's defaults in Mechanism.cpp, Powertrain.cpp and racesnd.cpp
(`GameplayDefaults.cpp`) and the empty hit-by callback in
ConstraintMethodCollisionModel.cpp (`CollisionCallbacks.cpp`) have no order
either; UIStaticText's
predicate, at the address it shares with UIStatic's (`0x00478fe0`), heads
UIStaticText's section, where the line order stays ascending.
