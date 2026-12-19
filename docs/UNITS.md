# Units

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
input, [OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#23-practical-consequences)),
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
([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#23-practical-consequences)).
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
  functions ([UNITS.md](#the-unit-manifest)).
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

[UNITS.md](#moving-units) describes both tools and the U1–U3 batches.

[UNITS.md](#unit-layout) checks a whole unit's byte layout against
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
| `SceneManager.cpp` | `src/krusty2/SceneManager.cpp` | `D:\aardvark\VC\krusty2\SceneManager.cpp` (`0x00572ccc`). ReadStaticModels `0x004ecd60` (exact, now a calibration case) and the near miss ReadAnimations `0x004edfe0` moved in from their sample in retail order, with the views they use. Slot 10 Tick `0x004eab00` follows slot 7 in retail order, rounding with `FloatToIntFistp`; exact (958 bytes, from 904 with one loop counter for both loops and the swapped-in entry in its own variable). It includes `Motion.h`, not `Motnctrl.h`, whose `Math3D.h` constants would add four `_$E` initializers retail does not have ([SCENEMANAGER.md](SCENEMANAGER.md#scenetick)). The whole file follows retail order. 60 cases exact. `SceneCallbacks.cpp` merged in (U5, 2026-12-08; provisional, the class's unit): Scene's six logging calls are identical-code folds at `0x004de580` and `0x00464e80`, in QuarryStuntEvent.cpp's code and FollowCam.cpp's span, which place no owner; this unit defines Scene's constructor and the eleven readers that call them ([SCENEMANAGER.md](SCENEMANAGER.md#owner)). `SceneArchiveFinderLifetime.cpp` merged in the same day (provisional, the class's unit): the finder's empty destructor is a fold at `0x00464e90`, inside FollowCam.cpp's span, and this unit defines the finder's constructor and its other methods ([GUIMANAGER.md](GUIMANAGER.md#independently-evidenced-empty-lifecycle-bodies)). |
| unnamed (`0x00424690..0x0042ad2f`) | `src/krusty2/BoundingBoxTree.cpp` | No `__FILE__` anchor; the code between bmpfile.cpp's and BoundingBoxTreeBuild.cpp's (both confirmed by their `__FILE__` strings), named for the box tree it queries, which sorts in that bracket (provisional; U4 renamed `BoundingBoxTreeQuery.cpp`, which sorted after BoundingBoxTreeBuild.cpp). `BoxCapsuleOverlap` `0x00425900`, `BoxTriangleQuery` `0x00426be0`, `SegmentTriangleQuery` `0x00427c10`, `TreeTreeQueryNodes` `0x004280e0` and `SegmentSegmentDistance` `0x0042a640` moved in from their sample, in retail order; not exact ([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#boundingboxtreecpp)). 43 targets exact. U4 moved MoveBox `0x00428db0` in from CollisionTransforms.cpp (now BoxTransform.cpp), between TreeBoxOverlap and GrowBoxByTransformedBox: the unit's two initializer sets share one `.CRT$XCU` run in the opposite order to their code (entries 36-39, the vector set at `0x00429400`, before 40-44, the empty pairs at `0x00424690`), which only one object's sections can do, and MoveBox lies between them (strong inference; [BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#collision-transform-providers)). |
| `dlgprocs.cpp` | `src/krusty2/dlgprocs.cpp` | `D:\aardvark\VC\krusty2\dlgprocs.cpp` (`0x0056963c`). MainDlg slot 29 `0x0044b200`, SPBikeRiderDlg::Tick `0x0044fae0` and the SP/MP race-info handlers `0x004507a0`/`0x004513a0` moved in from their sample and four bring-ups in retail order; MainDlg is not exact, the other three are. 95 cases exact. |
| `D3DIMSoulTree.CPP` | `src/krusty2/D3DIMSoulTree.cpp` | `D:\aardvark\VC\krusty2\D3DIMSoulTree.CPP` (`0x00568994`). DrawCurrentLod `0x00440f30` (751/7851) and slot 12 `0x00443aa0` (802/832) moved in from their sample and bring-up copy in retail order; not exact. The atexit stubs of DrawCurrentLod's statics (`_$E2`..`_$E4`) are exact; the kVec3 `$E` are now `_$E5`..`_$E15`. 56 cases exact. |
| `racesnd.cpp` | `src/krusty2/racesnd.cpp` | All 16 retail functions; `RefillStream` not exact. KrustyBike calls `0x004e57d0` and the empty `0x004de580` on the race's RaceSound (BikeRace+0x44). `0x004de580` is an identical-COMDAT fold that lies in QuarryStuntEvent.cpp's span, so its owner is unproven; this unit defines it as `RaceSound::NotifyContactImpulse`, after OnActivate (`GameplayDefaults.cpp` until U5, 2026-12-08; provisional, the class's unit). |
| `cursor.cpp` | `src/krusty2/cursor.cpp` | Renamed from `GameCursor.cpp`; 8 calibration cases exact. |
| `dirlist.cpp` | `src/krusty2/dirlist.cpp` | Renamed from `DirectoryList.cpp`. `GetCount` (folded into `0x004673b0`, place unknown) moved in from the `Group5_DirectoryList.cpp` bring-up; exact. 28 cases exact. DriveList's constructor moved in from `StartupListConstructors.cpp` (U5, 2026-12-07; provisional, the class's unit): an identical-code fold at `0x004676a0`, outside any unit's span ([PARSER.md](PARSER.md#startup-list-constructors)). |
| `Parser.cpp` | `src/krusty2/Parser.cpp` | `D:\aardvark\VC\krusty2\Parser.cpp` (`0x0056f864`). ParserList's constructor moved in from `StartupListConstructors.cpp` (U5, 2026-12-07; provisional, the class's unit, which holds every other ParserList method): an identical-code fold at `0x004aae20`, outside any unit's span, shared with the GroundFogableObject and NetPendingList constructors ([PARSER.md](PARSER.md#startup-list-constructors)). |
| `MSZoneInterface.cpp` | `src/krusty2/MSZoneInterface.cpp` | `__FILE__` `0x0056e1b4`. MSZoneInterfaceBase's constructor moved in from `ZoneInterfaceLifetime.cpp` (U5, 2026-12-07; provisional, the class's unit): an identical-code fold at `0x004676a0`, outside any unit's span, shared with the DriveList, AuralScapeListener, FontTextureManager and TypeRegistry constructors. The base has no other method; the unit defines MSZoneInterface's, among them SetDirectPlay, which sets the two pointers the constructor clears. The caller is TrackGame::CreateGameObjects in trkgame.cpp ([MSZONEINTERFACE.md](MSZONEINTERFACE.md#startup-and-background-default-methods)). |
| `gameobj.cpp` | `src/krusty2/gameobj.cpp` | Renamed from `GameObject.cpp` (the class header stays `GameObject.h`); 43 cases exact. |
| `Texmap.cpp` | `src/krusty2/Texmap.cpp` | Renamed from `TextureMap.cpp`; 13 cases exact. |
| `Track.cpp` | `src/krusty2/Track.cpp` | `D:\aardvark\VC\krusty2\Track.cpp` (`0x0057508c`). PlaceNear `0x00517340` moved in from its sample, in retail order; not exact. |
| `trkgame.cpp` | `src/krusty2/trkgame.cpp` | Renamed from `TrackGame.cpp`; 19 cases exact. |
| `uiinfo.cpp` | `src/krusty2/uiinfo.cpp` | `D:\aardvark\VC\krusty2\uiinfo.cpp` (`0x00575780`). ResetDefaults `0x00522440` and FindDataFile `0x005238f0` moved in from their sample, in retail order; not exact. 35 cases exact. The file keeps its class-era spelling until the rename pass. |
| `wrecker.cpp` | `src/krusty2/wrecker.cpp` | All 30 retail functions in order (renamed from `Wrecker.cpp`); `SprayContactParticles` is exact, `PushProbesOutOfBox` is not. Both agree with retail under `tools/emu_diff.py` (400 runs each). |
| `ConstraintMethodCollisionModel.cpp` | `src/krusty2/ConstraintMethodCollisionModel.cpp` | Retail order from the contact callback `0x0043b800`; 19 targets exact. `ApplyContactImpulse` moved in from its sample and is not exact (2515/2619); its forms tried are in [MATCHING.md](MATCHING.md#applycontactimpulse-0x0043bdb0-forms-tried). `CollisionCallbacks.cpp` merged in (U5, 2026-12-08; provisional, its only user): the empty hit-by callback is the fold at `0x00464e90`, inside FollowCam.cpp's span, which places no owner; SetRenderContext, the one function that names it, installs it ([CONSTRAINTMETHODCOLLISIONMODEL.md](CONSTRAINTMETHODCOLLISIONMODEL.md#collision-hit-by-default-callback)). |
| `RaceStatus.cpp` | `src/krusty2/RaceStatus.cpp` | `BuildStatusList` (it loads this unit's `__FILE__`) moved in from its sample and a bring-up copy; now exact. 22 cases exact. |
| unnamed (`0x00497cb0..0x004987ec`) | `src/krusty2/KrustyBikeCamera.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). `Tick` moved in from its sample and a bring-up copy and now passes the unit's own y axis; not exact. 24 cases exact. |
| `SelectGamePicProcs.cpp` | `src/krusty2/SelectGamePicProcs.cpp` | `SendStartMessage`, `FillBikeRiderLists` and MPBikeRiderDlg `Tick` moved in from their sample and two bring-up copies, in retail order; not exact. MPBikeRiderDlg `ApplyChosenRider` joins the folded bodies at the end. 55 cases exact. |
| `CarProcedural.cpp` | `src/krusty2/CarProcedural.cpp` | Slot 10 `Tick` and `PositionAtTime` moved in from their sample and a bring-up copy, in retail order; not exact. `Tick` calls the exact `OrientationAxesFromAngles` (OrientationAxes.cpp) instead of the bring-up's private copy. 16 cases exact. |
| `MorphBastardModifier.cpp` | `src/krusty2/MorphBastardModifier.cpp` | `LoadParameterFile`, `ControllerAngles` and slot 27 `ModifyMesh` moved in from their sample and two bring-up copies, in retail order; not exact. KrustyBike.cpp's `KbMorphMod` view links to the loader through a link alias. 15 cases exact. |
| `EcoSystem.cpp` | `src/krusty2/EcoSystem.cpp` | `D:\aardvark\VC\krusty2\EcoSystem.cpp`. Six near misses (`TestDistance`, `ReadEst`, `BuildCollisionObjects`, `WriteListing`, `GenerateObjects`, `Render3D`) are in retail order; not exact. Render3D reads the unit's own draw toggle and counters. 46 cases exact. `Vegetation::GetCollisionObject` `0x004570a0` lies between the unit's `__FILE__` loads at `0x456aa8` and `0x4573a8`; not exact (103/386). |
| `TextureCache.cpp` | `src/krusty2/TextureCache.cpp` | `D:\aardvark\VC\krusty2\TextureCache.cpp` (xref `0x0050c4e2`); CacheTexture's and ManagedTexture's code, which follows, are units of their own, TextureCachePage.cpp and TextureManaged.cpp: U4 found nothing but pick-any copies to tie them here. `RepackWholePages` and `RepackWithPartialBlits` moved in from their sample and a bring-up copy, in retail order; not exact. The bring-up's `UnknownTimer` pair duplicated PeakHold's exact `Peak`/`Record` and is now linked to them by alias. 15 cases exact. TextureCachePage.cpp gained `CopyMipLevels` `0x005102d0` from its sample, at the end in retail order; not exact. |
| `Tgafile.cpp` | `src/krusty2/Tgafile.cpp` | `D:\aardvark\VC\krusty2\Tgafile.cpp`. `WriteTga` `0x00512990` moved in from its sample, in retail order; not exact. 22 cases exact. |
| unnamed (`0x004a10e0..0x004a1d10`) | `src/krusty2/MatrixUtil.cpp` | No `__FILE__` anchor; the file is named for its contents (provisional). `ProjectPoints` `0x004a1a50` moved in from its sample, in retail order; not exact. `TransformPoints` `0x004a1b00` moved in after it from the `Group0_Math.cpp` bring-up; strict exact as inline assembly, as in retail ([INLINE_ASM.md](compiler/INLINE_ASM.md); emu case `transform_points`). The shadow passes call both by name. 18 cases exact. |
| `BackgroundImage.cpp` | `src/krusty2/BackgroundImage.cpp` | `D:\aardvark\VC\krusty2\BackgroundImage.cpp`. `GetDc` `0x004049d0` (between `0x00404700` and `0x00404c80`) and its two scratch globals moved in from their sample; not exact. 21 cases exact. DrawBackground (slot 27) moved in from `BackgroundImageHooks.cpp` (U5, 2026-12-07; provisional, the class's unit): an identical-code fold at `0x004627f0`, inside Fog.cpp's span (Fog::Tick); it precedes its caller RenderPre3D ([BACKGROUNDIMAGE.md](BACKGROUNDIMAGE.md#drawbackground)). |
| `PCInputDeviceType.cpp` | `src/krusty2/PCInputDeviceType.cpp` | `D:\aardvark\VC\krusty2\PCInputDeviceType.cpp` (`0x005703ac`, the DirectInput error reports). The joystick (`0x004c3166`, `0x004c39ac`, `0x004c3a8b`), keyboard (`0x004c4647`..`0x004c46f1`) and mouse (`0x004c4d50`) readers load it; the three classes run joystick `0x004c2770..0x004c43ba`, keyboard `0x004c43c0..0x004c48b1`, mouse `0x004c48c0..0x004c4ed8`. Renamed from `PCJoystickDevice.cpp`; `PCKeyboardDevice.cpp` and `PCMouseDevice.cpp` merged in after `PauseForceFeedback`, in that order (U3). Every section of the three old objects is unchanged but for the `__FILE__` literal; the class headers keep their names. `ReadBufferedState` `0x004c3100` and `ReadImmediateState` `0x004c3790` moved in from their samples after `ApplyAxisDeadZone`, in retail order; not exact. 45 cases exact. |
| unnamed (`0x004238c0..0x00423f6d`) | `src/krusty2/BitString.cpp` | No `__FILE__` anchor; bracketed by bikerace.cpp and BlockAllocator.cpp. The range holds GR_BitString's methods and nothing else, with no data of either neighbour, so it is a unit of its own (strong inference) whose name sorts in bikerace\|BlockAllocator: the file is named for its RTTI class without the `GR_` prefix (provisional; U4 renamed `GR_BitString.cpp`, which sorted under G). The sub-word shifts `0x004239c0` and `0x00423b70` moved in from their samples, in retail order; not exact. `ReadBits` `0x00423ef0` is strict exact as inline assembly ([INLINE_ASM.md](compiler/INLINE_ASM.md)). Every function of the range is here (11 written, plus the deleting destructor VC6 generates); 9 cases exact. |
| unnamed (GraphicsTest, `0x0047bc70..0x0047c87c`) | `src/krusty2/GraphicsTest.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). `DrawCircle` `0x0047bd10` moved in from its sample, between the destructor `0x0047bd00` and `0x0047c0b0` in retail order; not exact (885/917, [GRAPHICSTEST](GRAPHICSTEST.md)). 18 cases exact. |
| unnamed (GridNode, `0x004838a0..0x00484dd0`) | `src/krusty2/GridNode.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). Slot 1 `IntersectSegment` `0x00483d40` moved in from its sample, between `0x00483910` and `0x00484d70` in retail order; not exact (inline-asm fistp rounding). 4 cases exact. |
| unnamed (MediaControl) | `src/krusty2/MediaControl.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). `Open` `0x004a2560` moved in from its sample, after the destructor `0x004a2490` in retail order; strict exact since 2026-11-29 ([EVIDENCE](EVIDENCE.md#published-sources)). 17 cases exact. |
| unnamed (Camera) | `src/krusty2/Camera.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). Slot 28 `UpdateMatrices` `0x0042ee30` moved in from its sample, between `0x0042eb10` and `0x0042f090`; exact (the radian field of view carries a `(float)` cast). 33 cases exact. The whole file now follows retail order. The default near and far planes moved in from `GraphicsState.cpp` (U5, 2026-12-08; strong inference): VC6 emits an object's plain `.rdata` ahead of its COMDATs, and the two floats (`0x00550f6c`, `0x00550f70`) come right before Camera's vtable COMDAT (its locator pointer at `0x00550f74`), after BoundingBoxTreeBuild.obj's constants; of this object and BoxTransform.obj, which links between, only this unit's code reads them ([GRAPHICSSTATE.md](GRAPHICSSTATE.md#owners)). |
| `overlay.cpp` | `src/krusty2/overlay.cpp` | `D:\aardvark\VC\krusty2\overlay.cpp`. `RestoreRect` `0x004b6710` moved in from its sample, in retail order; not exact (105/365). `Overlay::Tick` (slot 10, folded into `0x00499ae0`, place unknown) moved in from the `Group0_Overlay.cpp` bring-up; exact. 11 cases exact. The file keeps its class spelling for now. |
| `FollowCam.cpp` | `src/krusty2/FollowCam.cpp` | `D:\aardvark\VC\krusty2\FollowCam.cpp` (`0x0056b220`; every xref inside `0x00462ee0..0x004670fb`). The constructor `0x00462ee0`, ProcessCameraInput `0x00463a30`, LoadCameraFile `0x004650e0` and Tick `0x00465c20` moved in from their samples in retail order; not exact. 38 cases, the rest exact. File name keeps the class spelling for now. |
| `Krusty3DObjects.cpp` | `src/krusty2/Krusty3DObjects.cpp` | `D:\aardvark\VC\krusty2\Krusty3DObjects.cpp` (`0x0056c98c`). VisualCue::Tick `0x0048b100` and BonusObjectManager::ShowValue `0x0048d1e0` moved in from their samples in retail order; ShowValue is exact, VisualCue not (268 of 2796 bytes, register allocation only). 38 cases exact. |
| `TextService.cpp` | `src/krusty2/TextService.cpp` | `D:\aardvark\VC\krusty2\TextService.cpp` (`0x00574b30`). DrawTextInto, DrawText4444, DrawText1555 and LayoutText (`0x0050b080..0x0050bd30`) are in retail order; not exact. 7 cases exact. |
| `EventManager.cpp` | `src/krusty2/EventManager.cpp` | `D:\aardvark\VC\krusty2\EventManager.cpp` (`0x0056a940`). Functions in retail order; CreatePodiumScene `0x0045d480` is exact since 2026-12-07. 42 cases exact. |
| `DebugOverlay.cpp` | `src/krusty2/DebugOverlay.cpp` | `D:\aardvark\VC\krusty2\DebugOverlay.cpp` (`0x00568d04`). LoadFont `0x00447a00` moved in from its sample in retail order and is exact. 14 cases exact; the unit layout sweep reports it identical. |
| `BoundingBoxTreeBuild.cpp` | `src/krusty2/BoundingBoxTreeBuild.cpp` | `D:\aardvark\VC\krusty2\BoundingBoxTreeBuild.cpp` (`0x005682bc`). GatherModelTriangles `0x0042c260` moved in from its sample, between `0x0042bf90` and `0x0042c8c0` in retail order; not exact (1626/1627). It replaced the bring-up copy `Group0_GatherModelTriangles.cpp`. 28 cases exact. |
| `Griddraw.cpp` | `src/krusty2/Griddraw.cpp` | `D:\aardvark\VC\krusty2\Griddraw.cpp` (`0x0056c288`). GetVertex `0x0047de90`, RebuildBlockBuffers `0x0047f210`, ComputeViewerDetail `0x004815e0` and WalkVisibilityQuadrants `0x00481de0` moved in from their sample in retail order; not exact. The block tests `0x00481a20`..`0x00481db0`, written after `0x004835c0` before, moved to their retail place. `OnMaskCleared` (folded into `0x00464e90`, place unknown) moved in from the `Group3_GridNodeStubs.cpp` bring-up; exact. The box-test counter `g_gridBoxTests` `0x0068a084` is defined here, taken from the `Group1_Globals.cpp` bring-up. 60 cases exact. |
| `TrackOverlay.cpp` | `src/krusty2/TrackOverlay.cpp` | `D:\aardvark\VC\krusty2\TrackOverlay.cpp` (`0x00575290`). DrawStandings `0x00519a20`, DrawRacers `0x0051bed0`, IntersectLineCircle `0x0051c4f0` and DrawTrackOutline `0x0051c720` moved in from their samples and a bring-up copy, in retail order; DrawStandings and DrawRacers are not exact. IntersectLineCircle, DrawTrackOutline, CollectRacers `0x0051d730`, DrawNameTag `0x0051e3f0` and DropTextOverlay::Setup `0x0051af00` are exact. 102 cases exact. `StatsOverlayDefaults.cpp` merged in (U5, 2026-12-07; provisional, the class's unit): StatsOverlay::SetCueIndex is an identical-code fold at `0x00464e80` (FollowCam.cpp's span), and the unit holds every other out-of-line StatsOverlay method ([TRACKOVERLAY.md](TRACKOVERLAY.md#statsoverlay-cue-default-method)). |
| `PCGame.cpp` | `src/krusty2/PCGame.cpp` | `D:\aardvark\VC\krusty2\PCGame.cpp`. ProfileDisplays `0x004c0d10` moved in from its sample, after `0x004c0c60` in retail order; exact. 36 cases exact. |
| `ProCircuitProcs.cpp` | `src/krusty2/ProCircuitProcs.cpp` | `D:\aardvark\VC\krusty2\ProCircuitProcs.cpp` (`0x005719e0`). In retail order; PCCentralBikeRiderDlg::Tick `0x004d72c0` and PayOutRace `0x004d8c40` (exact) and the PCBailoutDlg/PCBunnyDlg HandleEvent `0x004d8fc0`/`0x004d9860` (not exact) moved in from their sample. They replaced four bring-up copies. The two folded SPBikeRiderDlg bodies (`0x0044fa00`, `0x0044fab0`) stay after `0x004d72a0`. 39 cases exact. |
| `PCTexMap.cpp` | `src/krusty2/PCTexMap.cpp` | `D:\aardvark\VC\krusty2\PCTexMap.cpp` (source xref). CreateSurface `0x004c69c0`, Clone `0x004c71c0` and CopyRectTo `0x004c7b40` moved in from their samples in retail order; not exact. 27 cases, the rest exact. File name keeps the class spelling for now. `TextureSurfaceState.cpp` merged in (U5, 2026-12-07; provisional): `g_DebugDumpTextureLevels` `0x00689968` lies between PCRenderTarget.obj's `.bss` (`0x0068995c`) and AxisSettle.obj's (`0x00689970`); of the units linked between them only this one uses it (CreateSurface's load at `0x004c7096`), so adjacency and the user are the evidence ([PCTEXTUREMAP.md](PCTEXTUREMAP.md#creating-texture-surfaces)). `g_DebugCountTextureMemory` `0x00689964`, the word before it, moved in from `GraphicsState.cpp` on the same evidence (U5, 2026-12-08; provisional): this unit alone reads it. |
| `PCVideoCard.cpp` | `src/krusty2/PCVideoCard.cpp` | `D:\aardvark\VC\krusty2\PCVideoCard.cpp`. CreateModeSurfaces `0x004ca520`, ProbeNonLocalTextureMemory `0x004ca5a0`, ProbePartialTextureUploads `0x004cab00` and MeanTextureChannelDifference `0x004cb330` moved in from their samples, in retail order; not exact but ProbeNonLocalTextureMemory (exact 2026-12-19). 23 cases exact. The gamma ramp `0x00570570` moved in from `GraphicsState.cpp` (U5, 2026-12-08; provisional): VC6 emits an object's plain `.data` ahead of its COMDATs, and the ramp follows PCTexMap.obj's last string (`.bmp`, `0x00570568`), so it opens the next object's `.data`; its one reader is CreateFlipChain. The DirectDraw error strings after it then belong to this object too, which puts ReportDirectDrawError (`0x004c86e0`, in PCTexMap.cpp) at the head of this unit's code; that move is not made ([GRAPHICSSTATE.md](GRAPHICSSTATE.md#owners)). |
| `TextureMapManager.cpp` | `src/krusty2/TextureMapManager.cpp` | The shared texture surfaces `0x0068a36c` and `0x0068a394` moved in from `GraphicsState.cpp` (U5, 2026-12-08; provisional): they lie right after Texmap.obj's `.bss` and before Tire.obj's, and of those objects and the six linked between them, only this one uses them (its constructor clears them, its destructor releases them) ([GRAPHICSSTATE.md](GRAPHICSSTATE.md#owners)). |
| `VideoCard.cpp` | `src/krusty2/VideoCard.cpp` | The display list `g_Displays` `0x0068a754` and `g_DisplayCount` `0x0068a764` moved in from `GraphicsState.cpp` (U5, 2026-12-08; provisional): they lie right after VehicleCamera.obj's `.bss` and before VisibilityQuadTree.obj's, and of those objects and the two linked between them (vfwdeco.cpp, this one) only this one uses them, in DeleteDisplays ([GRAPHICSSTATE.md](GRAPHICSSTATE.md#owners)). |
| `Net.cpp` | `src/krusty2/Net.cpp` | `D:\aardvark\VC\krusty2\Net.cpp`. DispatchMessages `0x004aced0` moved in from its sample, in retail order, with its `MessageAt` helper; not exact. 86 cases exact. |
| `NetThread.cpp` | `src/krusty2/NetThread.cpp` | `D:\aardvark\VC\krusty2\NetThread.cpp`. ReceiveMessages `0x004af8e0` moved in from its sample, in retail order; the buffer-size static `0x006886dc` is `s_ReceiveBufferSize`. All five functions exact. |
| `PCAudio.cpp` | `src/krusty2/PCAudio.cpp` | `D:\aardvark\VC\krusty2\PCAudio.cpp`. The loader thread `0x004bdc00` and `SetPrimaryFormat` `0x004be910` moved in from their samples, in retail order; not exact. Every function of `0x004bb630..0x004bed40` is here; 76 cases exact. |
| `GUIManager.cpp` | `src/krusty2/GUIManager.cpp` | `D:\aardvark\VC\krusty2\GUIManager.cpp`. CopyScreenToTexture `0x00486170` and SetPointerDevice `0x00488120` moved in from their samples, in retail order; not exact. HiResMeter::SetRenderContext `0x00488440` is strict exact. 103 cases exact. GroundFogableObject's constructor moved in from `GroundFogableObject.cpp` (U5, 2026-12-07; provisional, the class's unit): an identical-code fold at `0x004aae20`, outside any unit's span, shared with the ParserList and NetPendingList constructors; the unit holds the class's only other method, FogVertices `0x00484f10`, which the constructor now precedes ([TERRAIN.md](TERRAIN.md#terrain-cell-conversion)). GUIManager::OnPaletteChanged moved in from `GUIManagerHooks.cpp` (U5, 2026-12-07; provisional, the class's unit): an identical-code fold at `0x00464e90`, inside FollowCam.cpp's span; it precedes its caller Tick, which keeps its call; UIDialog's destructor in gameui.cpp calls it too ([GUIMANAGER.md](GUIMANAGER.md#independently-evidenced-empty-lifecycle-bodies)). |
| `ResourceManager.cpp` | `src/krusty2/ResourceManager.cpp` | `D:\aardvark\VC\krusty2\ResourceManager.cpp` (`__FILE__` `0x00572b64`). AddArchive `0x004e9030` moved in from its sample, in retail order; not exact. |
| `recorder.cpp` | `src/krusty2/recorder.cpp` | `D:\aardvark\VC\krusty2\recorder.cpp`. The worker thread `0x004e6f80` (first in the unit) and slot 10 `Tick` `0x004e7d60` moved in from their samples, in retail order; not exact. 12 cases exact. The file keeps its old spelling for now. |
| `BlockAllocator.cpp` | `src/krusty2/BlockAllocator.cpp` | `D:\aardvark\VC\krusty2\BlockAllocator.cpp` (`0x00568264`, loaded by AllocateBlock `0x00424079` and Clear `0x004240d8`; confirmed). The range `0x00423f70..0x0042413b`, between BitString.cpp and bmpfile.cpp's ReadBitmap `0x00424140`, is strong inference. All seven functions are exact in the linked game and in retail order (the destructor `0x00423fb0` moved up after the constructor). |
| `Particles.cpp` | `src/krusty2/Particles.cpp` | `D:\aardvark\VC\krusty2\Particles.cpp` (`0x0056fa00`, loaded twice by Create `0x004ba4d0`; confirmed). ParticleManager `0x004ba390..0x004bb61f`; `Create` moved ahead of `AddParticle` and `Tick`, so the file is in retail order. `Render3D` `0x004bac60` follows `CompareParticleDepth`; not exact. It rounds with the inline-asm fistp helper at `0x004bb26b` and `0x004bb2a5` ([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)). Its function static's atexit stub keeps the name `_$E2` (the unit has no other initialiser), and the `qsort` prototype is the unit's. The three `.bss` symbols now share one object, so their offsets in it differ from both builds before (retail: guard `0x00689154`, `g_particleCellUVs` `0x00689158`, `s_particleWorld` `0x006898f8`); no function byte changed. 7 cases exact. |
| unnamed (BaseObject, `0x00405120..0x0040518f`) | `src/krusty2/BaseObject.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). A separate unit by strong inference: the code sits between BackgroundImage.cpp's pick-any COMDATs (`0x00404e60..0x0040511f`) and Bike.cpp's first function `0x00405190`, and the vtable `0x005507c0` (COL `0x0055aa38`) lies between BackgroundImage's and Bike's (`0x0055085c`) in `.rdata`. AddRef and Release fill slots of earlier objects' vtables, so they are not pick-any copies. Already in retail order; `GetRefCount` folds to `0x00401940`. |
| unnamed (particle emitters, `0x004b8a00..0x004b9f3f`) | `src/krusty2/ParticleEmitter.cpp` | No `__FILE__` anchor (UNITS.md#unattributed-text-gap-map-and-attribution's `ParticleEmitter.cpp` is provisional). One unit by strong inference: a single kVec3 `_$E` set `0x004b9e00..0x004b9f3f` closes all four classes, which are not in alphabetical order, between Parser.cpp and Particles.cpp. The four classes and the vector constants are one file (name provisional), Dust, DirtChunk, DirtSpray, Spark and then the vector constants, in retail order (Dust and Spark `Tick` ahead of `SetPosition`/`SetColor`); the shared `Create` fold `0x004ba040` lies in SteamParticleEmitter's span. 23 cases exact. SteamParticleEmitter (`0x004b9f40..0x004ba382`, 10 cases exact, now in retail order with `Tick` after `Create`) directly precedes ParticleManager with no unit marker; whether it heads Particles.cpp is provisional, so it is a unit of its own, `src/krusty2/ParticleEmitterSteam.cpp` (U4). |
| `soultree.cpp` | `src/krusty2/soultree.cpp` | SetMatrixIn `0x004fb8c0` (1075/1096) and SetAxesIn `0x004fc050` (exact), with the transpose COMDAT `0x004fefb0`, and Scale `0x004fd340` (618/630) are defined here. SetPositionVec3(Vec3), the by-value spelling of SetPosition `0x004fc630`, moved in from `SoultreePositionValue.cpp` (U5, 2026-12-07; provisional, the class's unit): its callers are in D3DIMSoultreeMotnctrl.cpp and the Tire range, and the address is an identical-code fold with SetPosition ([SOULTREE.md](SOULTREE.md#by-value-soultree-position-providers)). |
| `D3DIMSoultreeShadow.cpp` | `src/krusty2/D3DIMSoultreeShadow.cpp` | Slots 29 `0x00446c30` (739/771) and 30 `0x00446f40` (exact 1524/1524) follow UpdateTexelSize, with slot 30's scratch statics. Slot 29's matrix product brackets `_22`/`_23` in retail's sum order, which breaks slot 27's exact match, so it is a separate inline `D3DIMCameraMatrixProduct` (named for the render target's camera matrix it multiplies by). The object's `.bss` offsets are reordered (VC6 placement); no function byte changed. |
| `ProjectedShadow.cpp` | `src/krusty2/ProjectedShadow.cpp` | Init `0x004da7b0` (exact), ComputeBounds `0x004db0d0`, RenderShadow `0x004db8c0`, Present `0x004dbd30` and TintCasterVertices `0x004dc2b0` are in retail order; the last four are not exact. |
| `SoulTreePhysics.cpp` | `src/krusty2/SoulTreePhysics.cpp` | ContactSolveImpulse `0x005004a0` (940/1062) follows ResolveContactImpulse `0x00500220`; ContactVec3 and its helpers are defined in the unit. `SoultreeState.cpp` merged in (U5, 2026-12-07; provisional): `g_SoultreeInstanceCounter` `0x00689f14` directly follows the unit's `.bss` block (`0x00689ed8`..`0x00689f13`) and precedes Spheres.obj's (`0x00689f1c`..; SoultreeQuadTreeRenderer.cpp, linked between them, has no `.bss`), and its only user is the unit's InitializePhysics `0x00500c50`; one unbound word (`0x00689f18`) separates it from Spheres.obj, so adjacency and the user are the evidence ([SOULTREEPHYSICS.md](SOULTREEPHYSICS.md#soultree-instance-counter-storage)). |
| `Terrain.cpp` | `src/krusty2/Terrain.cpp` | PrepareGeometry `0x00507610` (masked 450/587) follows CastSegment's ClipRayToPlane copies, with its four file statics. Render3D is 3173/3173. `TerrainSupport.cpp` merged in (U3, 2026-12-14): its eleven file statics (the camera and ten peak holds, initializers `0x00505480..0x005055ff`) and AcquireOwnedObject `0x00505600` open the file, GetHeightRange `0x00508970` follows OnControlPress; every named section of the two old objects is unchanged in the merged one and the initializers are identical by content (Terrain's own eight renumbered `_$E36`..`_$E46`). `TerrainDrawState.cpp` merged in (U3, 2026-12-07): its twelve counters lie in the unit's data (`g_terrainDebugPage` before `g_terrainToggle718`, the other eleven inside its `.bss` span), so `g_terrainDebugPage` opens the file data and the others are defined where the file declared them; every named section of the object is unchanged ([TERRAIN.md](TERRAIN.md#data)). |
| `Game.cpp` | `src/krusty2/Game.cpp` | Game::Tick `0x004685d0` precedes ResetClock `0x00468880` in retail order; strict exact ([GAME.md](GAME.md#game-tick-and-profiling-calibration)). 41 cases exact. |
| `VisibilityQuadTree.cpp` | `src/krusty2/VisibilityQuadTree.cpp` | VisibilityClipper::TestBox `0x0052f570` and its file static `s_boxCorners` (`0x0068abc8`) lie between CullQuad `0x0052f4d0` and CullPolygon `0x0052fac0`; not exact (strict 1000/1358). `VisibilityControlState.cpp` merged in (U5, 2026-12-07): the query time `0x0068ab88` and the two debug toggles `0x0068ab9c`/`0x0068aba0` lie inside the unit's `.bss` block, between its own frozen camera, query timer and `g_collisionQuadTree` (strong inference), and the unit defines them where it declared them, before their first user; no code section changed ([VISIBILITYQUADTREE.md](VISIBILITYQUADTREE.md#visibility-control-storage)). |
| `LightEmitter.cpp` | `src/krusty2/LightEmitter.cpp` | `D:\aardvark\VC\krusty2\LightEmitter.cpp` (`0x0056ddf0`). LightManager::LightVertices `0x0049e4a0` loads it (free and malloc lines 0x13c/0x143), so it is confirmed here; it is strict exact (513/513, now a calibration case). Its private workers LightAny `0x0049e6b0`, LightOne `0x0049f1c0` and LightAmbientPlusOne `0x0049f8d0` lie between it and FindLightOfType `0x004a0190`, around the unit's operator- `0x0049f180` (strong inference); not exact. All four follow MarkChanged `0x0049e490` in retail order, with `LightingColorByte`, an out-of-line helper (no retail body: retail expands the cast in the workers). |
| unnamed (TerrainShadow, `0x00508ae0..0x0050a58f`) | `src/krusty2/TerrainShadow.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). Slots 27 `0x00508bc0` (2749/3087), 28 `0x005097d0` (exact, a calibration case) and 30 `0x00509aa0` (296/1788) lie between the unit's exact Attach `0x00508b80`, slot 29 `0x005099c0` and Render3D `0x0050a1a0` (strong inference). The file is in retail order. |
| unnamed (RenderTarget, `0x004e8c50..0x004e8d20`) | `src/krusty2/RenderTarget.cpp` | No `__FILE__` anchor; the file is named for its class (provisional). Its own unit by strong inference: the constructor, the destructors and three methods lie after Rectangle2D, between recorder.cpp and ResourceManager.cpp, where `RenderTarget.cpp` sorts. Slots 18 `0x004806f0` and 19 `0x0044d710` are identical-code folds that DrawableGridNode's and other tables share, so they place no owner. The manifest planned to merge the unit into `Griddraw.cpp` on slot 18 alone; U3 did not, and since its second round the manifest counts no fold, so it lists the unit as unnamed at `0x004e8c50` with no merge plan ([UNITS.md](#moving-units)). 8 cases exact ([RENDER_TARGET.md](RENDER_TARGET.md)). |
| unnamed (`0x0043a1e0..0x0043a327`) | `src/krusty2/CollisionOverlap.cpp` | No `__FILE__` anchor; bracketed by CollisionObject.cpp and CollisionPoint.cpp. The two sphere tests read no data of either neighbour (only the pooled `0.0f`), so nothing ties them to either ([Physics unit evidence](#physics-unit-evidence)); a unit of its own, whose name sorts in CollisionObject\|CollisionPoint (provisional; U4 renamed `CollisionQueries.cpp`, which sorted after CollisionPoint.cpp). Both exact. |
| unnamed (`0x0043b320..0x0043b7f9`) | `src/krusty2/ColorBlend.cpp` | No `__FILE__` anchor; bracketed by CollisionPoint.cpp and ConstraintMethodCollisionModel.cpp. TextService.cpp's font drawing calls the four helpers; they read only their own constants (`kInv15` `0x005511e0` and pooled floats) and call only `__ftol`, so nothing ties them to either neighbour ([Physics unit evidence](#physics-unit-evidence)). A unit of its own, named for its colour blends in CollisionPoint\|ConstraintMethodCollisionModel (provisional; U4 renamed `PixelBlend.cpp`, which sorted after PickDevice.cpp). All four exact. |
| unnamed (`0x00448560..0x00448953`) | `src/krusty2/DetectDirectX.cpp` | No `__FILE__` anchor; between DebugOverlay.cpp's code and the DeviceSetup unit's ([DEVICESETUP.md](DEVICESETUP.md)). GetDXVersion, the DirectX SDK sample with a Blade.dll check, reads only its own strings (`0x00568d44..0x00568da3`, just ahead of DeviceSetup's, an order two objects give as well as one) and the DirectX GUIDs, so no static, string or initializer set ties it to DeviceSetup's code: not merged. Named in DebugOverlay\|DeviceSetup (provisional; U4 renamed `DirectXVersion.cpp`, which sorted after DeviceSetup.cpp). |
| unnamed (`0x0048a2d0..0x0048a5a7`) | `src/krusty2/KeyboardMouse.cpp` | No `__FILE__` anchor; MouseDevice's methods, right after KeyboardDevice's code (`0x00489e30..`) and before Krusty3DObjects.cpp. They read only MouseDevice's table, a pooled float and ContainerList.h's pooled `__FILE__` string, and neither class has data or an initializer set of its own (their tables and RTTI are pick-any copies), so nothing shows one object; PCInputDeviceType.cpp holding the PC keyboard, mouse and joystick in one file is an analogy only. Named in KeyboardDevice\|Krusty3DObjects (provisional; U4 renamed `MouseDevice.cpp`, which sorted after Motnctrl.cpp). |
| unnamed (`0x0049c2f0..0x0049dd2a`) | `src/krusty2/KrustyZone.cpp` | No `__FILE__` anchor; MSZoneInterface's report methods between KrustyVCR's code and LightEmitter.cpp ([KRUSTYZONE.md](KRUSTYZONE.md)). Not KrustyVCR's tail: its plain `.data` (the header step tables `0x0056da74` and `kBikeTypeCounts` `0x0056db00`) follows the two strings only KrustyVCR's OpenRecording uses (`0x0056da64`, `0x0056da6c`), and VC6 puts an object's plain `.data` ahead of its pooled strings, so the two are separate objects (strong inference). Named in KrustyVCR\|LightEmitter (provisional; U4 renamed `ZoneReport.cpp`, which sorted after ZoneInterfaceLifetime.cpp). |
| unnamed (`0x004a9aa0..0x004aa001`) | `src/krusty2/MPFollow.cpp` | No `__FILE__` anchor; the tag ball and followed-racer helpers between Motnctrl.cpp and MSZoneInterface.cpp ([FOLLOWRACER.md](FOLLOWRACER.md)). They read only `LpGame` and pooled floats, so nothing ties them to either neighbour. Named in Motnctrl\|MSZoneInterface for the multiplayer follow (provisional; U4 renamed `FollowRacer.cpp`, which sorted after FollowCam.cpp). The picker `0x004a9d20` joined from its sample before U4. |
| unnamed (`0x004ae2f0..0x004ae455`) | `src/krusty2/NetComPort.cpp` | No `__FILE__` anchor; the serial settings for DirectPlay's COM port address, between Net.cpp's EnumPlayersCallback and NetProcs.cpp. The five functions read no data and call only each other, so nothing makes them Net.cpp's tail. Named in Net\|NetProcs (provisional; U4 renamed `SerialAddress.cpp`, which sorted after SelectiveGravityModel.cpp). |
| unnamed (`0x004b9f40..0x004ba382`) | `src/krusty2/ParticleEmitterSteam.cpp` | No `__FILE__` anchor; SteamParticleEmitter between ParticleEmitter's `_$E` set and Particles.cpp's ParticleManager. Its methods read only their table, `LpGame` and pooled floats, and the shared `Create` fold `0x004ba040` places no owner, so nothing makes it ParticleEmitter's tail or Particles.cpp's head: a unit of its own, named in ParticleEmitter\|Particles (provisional; U4 renamed `SteamParticleEmitter.cpp`, which sorted after StatsOverlayDefaults.cpp). 10 cases exact. |
| unnamed (`0x004cb6e0..0x004cbc4f`) | `src/krusty2/Physics.cpp` | No `__FILE__` anchor; AddAccelerationWithoutReversal and its vector `_$E` set between PeakHold's code and PhysicsBody's. PhysicsBody has a set of its own (`0x004cbf20`), so this is a different object (strong inference); nothing ties it to PeakHold's code, which has no data or set. Named in PeakHold\|PhysicsBody (provisional; U4 renamed `AxisSettle.cpp`, which sorted after AuralScape.cpp). |
| unnamed (`0x004d2940..0x004d347f`) | `src/krusty2/Powertrain.cpp` | No `__FILE__` anchor; EngineGearbox (its constructor, UpdateThrottle, AutoShift and DriveForce, with three strings of its own) and its vector `_$E` set between Point2D's code and ProCircuit.cpp. ProCircuit.cpp has a set of its own (`0x004d49e0`), so this is a different object (strong inference); nothing ties it to Point2D's code, which has no data or set. Named in Point2D\|ProCircuit (provisional; U4 renamed `GearRatios.cpp`, which sorted after GameUiHelpers.cpp). The gearbox's empty destructor moved in from `GameplayDefaults.cpp` (U5, 2026-12-08; provisional, the class's unit): its body is the fold at `0x00464e90`, inside FollowCam.cpp's span, which places no owner ([VEHICLE.md](VEHICLE.md#independently-identified-gameplay-defaults)). |
| unnamed (`0x004da520..0x004da565`) | `src/krusty2/ProjectedCamera.cpp` | No `__FILE__` anchor; ShadowCamera's constructor, then its three inline overrides (`ShadowCamera.h`) in slot order, between ProCircuitProcs.cpp's `_$E` set and ProjectedShadow.cpp's constructor. The overrides are pick-any copies (`0x004da540` is GameObject::Step's too), which place no owner, and the constructor reads only ShadowCamera's table, so nothing makes it ProjectedShadow.cpp's head. Named in ProCircuitProcs\|ProjectedShadow (provisional; U4 renamed `ShadowCamera.cpp`, which sorted after SelectiveGravityModel.cpp). |
| unnamed (`0x005053b0..0x0050547b`) | `src/krusty2/TaskSwitch.cpp` | No `__FILE__` anchor; the task-switch keyboard hook between SurfaceMap's code and the Terrain unit's `_$E` set (`0x00505480`). Its two globals sit right ahead of Terrain's data (`g_taskSwitchAllowed` `0x00574684` before the header step tables at `0x00574688`, `g_taskSwitchHook` `0x00689fdc` before Terrain's vector set at `0x00689fe8`), as a separate object's do; in one object they would have to be defined above Terrain's includes. Nothing ties the hook to SurfaceMap's code. Named in SurfaceMap\|Terrain (provisional; U4 renamed `KeyboardHook.cpp`, which sorted after KeyboardDevice.cpp). |
| unnamed (`0x0052ff00..0x0052ff8f`) | `src/krusty2/WinIme.cpp` | No `__FILE__` anchor; SaveImeStatus and RestoreImeStatus with their two globals, between VisibilityQuadTree.cpp and wrecker.cpp. Nothing ties them to either neighbour. Named in VisibilityQuadTree\|wrecker (provisional; U4 renamed `ImeUiState.cpp`, which sorted after HiResMeterStorage.cpp). |
| unnamed (`0x0050f6a0..0x005102c5`) | `src/krusty2/TextureCachePage.cpp` | No `__FILE__` anchor; CacheTexture's methods (a page of the texture cache and its regions) between TextureCache.cpp's code and ManagedTexture's. They read only CacheTexture's table and ContainerList.h's pooled `__FILE__` string, with no static, string or initializer set of their own, so nothing makes them TextureCache.cpp's tail: not merged. Named in TextureCache\|TextureMapManager, ahead of ManagedTexture's unit (provisional; U4 renamed `CacheTexture.cpp`, which sorted after BoundingBoxTreeQuery.cpp). |
| unnamed (`0x00510500..0x005109bd`) | `src/krusty2/TextureManaged.cpp` | No `__FILE__` anchor; ManagedTexture's methods between CacheTexture's code and TextureMapManager.cpp. They read only ManagedTexture's table and `LpGame`, so nothing ties them to either neighbour. Named in TextureCachePage\|TextureMapManager (provisional; U4 renamed `ManagedTexture.cpp`, which sorted after Main.cpp). |
| unnamed (`0x004a2350..0x004a23d0`) | `src/krusty2/Mechanism.cpp` | No `__FILE__` anchor; GetMatrixRow and MovingPart's constructor between the quaternion helpers' vector `_$E` set (`0x004a2210..`) and MediaControl.cpp. They read no data and call only SoultreeObject's GetLocalMatrix and FindByName, so nothing ties them to either neighbour. Named in MatrixUtil\|MediaControl, after the quaternion helpers' unit (provisional; U4 renamed `MovingPart.cpp`, which sorted after Motnctrl.cpp). MovingPart's empty destructor moved in from `GameplayDefaults.cpp` (U5, 2026-12-08; provisional, the class's unit): the fold at `0x00464e90` places no owner. |
| unnamed (`0x004a1d10..0x004a234f`) | `src/krusty2/Mechanics.cpp` | No `__FILE__` anchor; the quaternion helpers QuatNormalize, QuatToMatrix and QuatFromMatrix and the vector `_$E` set (`0x004a2210..0x004a234f`, `.CRT$XCU` 179-182) between MatrixUtil.cpp's code and Mechanism.cpp's. MatrixUtil.cpp's own set of the same four constants (XCU 175-178, `0x004a1bd0..0x004a1d0f`) lies before them, and one file cannot define the same statics twice, so they are another object (strong inference). Math3D.cpp's IntegrateAdamsBashforth2 `0x004a1d10` and QuatDerivative `0x004a1f90` lie among these functions, before the one set: one object (strong inference), so U4 merged Math3D.cpp in, in retail order. Named in MatrixUtil\|Mechanism (provisional; U4 renamed `QuatUtil.cpp`, which sorted after QuatState.cpp). `QuatState.cpp` merged in (U5, 2026-12-08; provisional): `g_QuatIdentity` `0x006850b0` directly follows the unit's `.bss` block (`0x00685070..0x006850ab`) and precedes MemTag.obj's (`0x006850c0`); Mechanism.cpp and MediaControl.cpp, linked between them, have no `.bss`, and of the three only this unit reads it (QuatNormalize), so adjacency and the user are the evidence ([QUATUTIL.md](QUATUTIL.md#owner)). |
| unnamed (`0x0042e2b0..0x0042e33f`) | `src/krusty2/BoxTransform.cpp` | No `__FILE__` anchor; InvertRigidTransform, the out-of-line rigid-transform inverse CollisionObject calls, between BoundingBoxTreeBuild.cpp's code and Camera.cpp's. It reads no data. BoundingBoxTreeBuild's BuildModelBoxTree `0x0042dc90` inlines the same body, and retail has no initializer set between BoundingBoxTreeBuild's (`.CRT$XCU` 45-48) and Camera's (49-52), where this file's object had one (Math3D.h's) until it took InvertRigid from `BoundingBoxTreeBuild.h` ([count](#count-against-retail)): the copy may be BoundingBoxTreeBuild.cpp's tail or its pick-any copy of a header inline. Neither is proven, so it is not merged ([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#collision-transform-providers)). Named in BoundingBoxTreeBuild\|Camera (provisional; U4 moved MoveBox to the query unit and renamed `CollisionTransforms.cpp`, which sorted after CollisionPoint.cpp). |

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
| `GraphicsState.cpp` | The blade device GUID heads the DirectX GUIDs (W6 T2); no reader lies near the detail presets and the active pointer ([GRAPHICSSTATE.md](GRAPHICSSTATE.md#owners)). |
| `BikeRaceDebugState.cpp` | The six debug lines are BikeAI.cpp's, which declares five of them as `Vec3[2]` views ([BIKERACEDEBUGSTATE.md](BIKERACEDEBUGSTATE.md#owners)). |

## Header arrangement

W4 U6 (2026-12-14). VC6 breaks some scheduling ties by how many declarations
come before a function ([OPERAND_ORDER](compiler/OPERAND_ORDER.md#23-practical-consequences)),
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
  measured as blocked, [EVIDENCE](EVIDENCE.md)). BikeRaceCore.h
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
`0x0054xxxx` are left out. [UNITS.md](#dynamic-initializers-e-and-unit-attribution) has the vector
sets and [UNITS.md](#unattributed-text-gap-map-and-attribution) the gap rows.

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
  `0x00431d60`..`0x00431d90`. It has no vector set: `.CRT$XCU` goes from
  ClipRectangle.cpp's 57 to CollisionObject.cpp's 58, so the unit does not
  include `Math3D.h` ([count](#count-against-retail)).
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
  set are in [UNITS.md](#unattributed-text-gap-map-and-attribution). RTTI names the class through three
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

## Unit layout

Can one `src/` file, compiled like `tools/build_game.py` (profile `vc6_o2_mt`),
be laid out the way LINK placed its retail object, with every byte of the
range equal? `tools/unit_layout.py` answers that for one object. It places the
object's sections in LINK's order, resolves relocations against retail
addresses, and compares the result with the retail range, fill bytes included.

```bash
export VC6_ROOT=... MCM2_EXE=work/game/mcm2.exe PYTHONPATH=.
python tools/unit_layout.py --source src/krusty2/ArcadeObject.cpp \
    --start auto --text-x-start auto --xdata-start auto
python -m unittest discover -s tests -p test_unit_layout.py
```

`--obj` reuses an object, for example from `build_game.py --compile-only`.
Addresses come from the file's `*.bindings.json`, the calibration cases and
`targets.json`. A case or target symbol matches like the matchers do: the
exact name, else a unique substring (`'??_GBaseObject'`). A
`<Stem>.targets.json` entry without `source` registers `<Stem>.cpp` next to
it, the pairing `run_samples.py` compiles. Names that every bindings file agrees on, such as
`___CxxFrameHandler`, fill in the rest. The `auto` anchors work like this:
`.text` starts at the first bound function that is not pick-any. `.text$x`
starts from a `<fn>$ehhandler` binding. `.xdata$x` starts from the `$T`
address that retail's handler stub loads. Every function gets a verdict: its
laid-out VA either agrees with its bound VA or it does not.

### Rules

Confirmed by strict byte comparison of the units below:

- `/O2` puts every function in its own `.text` COMDAT section (`/Gy`), aligned
  to 16. The compiler pads each section with `0x90` inside the section. LINK
  fills the gaps between sections with `0xCC` (checked in `.text$x`).
- Within one object the sections follow the object's section-table order.
  For extern functions and methods this is source order.
- VC6 emits a `static` function after the first function that references it.
  Retail `AgeManager.cpp` has its qsort comparator at `0x00401180`, before
  `EvictStale` (`0x004011b0`), so in retail it was not `static`, or it was
  emitted differently. With `static` our object puts it after `EvictStale`.
  Without `static` the whole unit is byte-identical. Moving the `static`
  definition does not help. `TaskSwitch.cpp` with the hook procedure and
  both static helpers defined first still emits `SetTaskSwitchAllowed`,
  `InstallTaskSwitchHook`, hook procedure, `RemoveTaskSwitchHook`. Retail has
  the hook procedure at `0x005053d0`, before `InstallTaskSwitchHook`
  (`0x00505420`). It lays out exactly only as an extern function defined in
  that place.
- A dynamic initializer `_$E<n>` is emitted where its object is defined.
  `CollisionPoint.cpp`'s four vector constants (`0x0043b050..0x0043b18b`) sit
  between `UpdateCollisionPointWorldPositions` and `CollisionRejectFrom`.
- Bodies that `/OPT:ICF` folds within one unit are bound to the same VA. The
  tool keeps the first section and reports the later ones as `folded` (for
  example Character's default hooks in Motnctrl.cpp and the UI controls'
  defaults in gameui.cpp).
- Pick-any COMDATs are deleting destructors (`??_G`) and inline methods. Such a
  COMDAT keeps its section-table position in the first object that keeps it.
  `ArcadeObject`'s `??_G` sits right after its constructor in both builds.
  `SoultreeMaterial.cpp` also defines `GetTextMode`/`SetTextMode`, but retail
  keeps them at `0x0043e9b0`/`0x0043e9e0`, so an earlier object kept them. The
  tool reports such sections as `elsewhere` and skips them.
- `.text$x` holds the unwind funclets and the `$ehhandler` stub
  (`mov eax, $T; jmp ___CxxFrameHandler`). It sorts after all of `.text`,
  starting at `0x005495d0`. It follows object order: `ArcadeObject`'s range
  `0x005495d0..0x0054964e` is followed directly by `Arrow`'s at `0x00549650`.
  Each object's `.text$x` sections follow the order of their parent functions.
- `.xdata$x` (the FuncInfo tables, aligned to 8) is merged into `.rdata`. It
  is also contiguous in object order: `ArcadeObject` at `0x0055fd08`, then
  `Arrow` at `0x0055fd68`.
- `/OPT:ICF` moves folded functions out of their unit. For example,
  `ArrowManager::SetRenderContext` (vtable `0x00550490`, slot 8) resolves to
  `0x00462e30`, which lies outside `Arrow.cpp`. `Arrow.bindings.json` binds it
  there, the tool skips the section as `elsewhere`, and `Arrow.cpp` is
  byte-identical.
- `??_H@YGXPAXIHP6EX0@Z@Z` (the vector constructor iterator) is a pick-any
  COMDAT in 31 of the laid-out objects. A static array of a type with a trivial
  constructor leaves it behind (for example `AuralScape`'s
  `s_UnknownListenerPositions5776f8[2]`, whose `_$E13` is a bare `ret` in
  both builds). Nothing outside `.debug` references it, and its bytes occur
  nowhere in retail `.text`. Unbound pick-any sections like that are skipped
  as `removed`. That `/OPT:REF` removed them is strong inference: no retail
  copy exists, and LINK drops unreferenced COMDATs.

Inference, not yet proven:

- Retail `ArcadeObject.cpp` ends with `8b 41 04 c3` at `0x00401940`
  (`BaseObject::GetRefCount`, slot 3). It is the inline copy: its
  out-of-line twin `0x004673b0` is called directly, and LINK folds only
  within one COMDAT selection
  ([REBUILD_GAPS](REBUILD_GAPS.md#linked-data-accuracy)). Inline in
  `BaseObject.h`, `GetRefCount` is emitted right after the constructor, not
  at the end of the unit, and it moves a declaration window (branch
  `icf-held-inline`). Why LINK keeps the copy it places there is open.
- ICF survivors do not simply come first in link order. `0x00462e30` lies
  between the units around `EventManager` and `FollowCam`.
- MemTag.cpp's three free bodies (`0x004a2e60`, `0x004a3060`, `0x004a30c0`)
  are identical, external and out of line, yet retail keeps all three where
  our link folds them. LINK folds only COMDATs, so the unit may have been
  compiled without `/Gy`: `/Ox` gives `/O2`'s code without `/Gy` and `/Gf`,
  and its functions still start on 16-byte boundaries with nop padding (an
  experiment). The build compiles it with `/O2`; this is open.

### Units that lay out exactly

Each of these was laid out strictly, with all relocations resolved:

| Unit | `.text` | `.text$x` | `.xdata$x` |
|---|---|---|---|
| `AgeManager.cpp` | `0x00401000..0x00401260` | none | none |
| `ArcadeObject.cpp` | `0x00401260..0x00401940` (plus the open `0x00401940`) | `0x005495d0..0x0054964e` | `0x0055fd08..0x0055fd68` |
| `Arrow.cpp` | `0x00401950..0x00401a30` (ICF section bound elsewhere) | from `0x00549650` | from `0x0055fd68` |
| `SoultreeMaterial.cpp` | `0x004fefe0..0x00500220` | `0x0054e280..0x0054e2f8` | from `0x00563930` |
| `cursor.cpp` (`cursor.cpp`) | `0x0043ea00..0x0043f160` (the whole doc extent) | from `0x00549ff0` | from `0x00560478` |

`tests/test_unit_layout.py` checks `AgeManager` and `ArcadeObject` when
`VC6_ROOT` and `MCM2_EXE` are set.

The 2026-11-11 sweep below found 130 identical units, these five among them. A strict object proves its own span. It
does not prove that the object covers its whole retail unit: compare the
span with the unit's
extent in [REBUILD_GAPS.md](REBUILD_GAPS.md#translation-units-and-link-order)
first. `ArcadeObject` is an example of an object that is strict but does not
cover its whole unit.

### Sweep of the strict units

`tools/unit_layout_sweep.py` lays out every `src/` unit whose registered
functions (calibration cases and `targets.json` entries) are all strict exact.
It writes `work/unit-layout-sweep/report.json` and
`work/unit-layout-sweep/report.md` (ignored). Each laid-out unit gets a
verdict. Every `.text` section that keeps a unit from being identical gets a
finding with its cause.
The module docstring lists the finding kinds.

```bash
export VC6_ROOT=... MCM2_EXE=work/game/mcm2.exe PYTHONPATH=.
python tools/unit_layout_sweep.py --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
python tools/unit_layout_sweep.py --source src/krusty2/TaskSwitch.cpp
python -m unittest discover -s tests -p "test_unit_layout*.py"
```

The 2026-12-07 audit ([ROADMAP.md](ROADMAP.md)) found 118 of 174 units
identical to retail layout, and 13 more that differ only in near-miss bytes.
3220 of 3244 functions are in retail order.

The counts below are from the sweep of 2026-11-11. It found 226 units
(the bring-up units excluded). 42 were not laid out: 35 had no registered function,
and 7 `src/krusty2` units had registered functions that were not strict.

| Verdict (2026-11-11) | Units |
|---|---|
| identical (every group strict, every bound function at its VA) | 130 |
| identical, with functions that have no retail address | 0 |
| differs | 54 |

OrientationAxes.cpp, promoted from samples/, is identical on its own. 28 units moved to identical through registration and the `/OPT:REF` rule,
without source changes. Every newly bound function compares strict exact
(relocations resolved) at its VA. The evidence for each VA is a vtable slot,
or a call from a function that is already bound:

- Registration fixes. Calibration symbols now match by unique substring, and
  `<Stem>.targets.json` pairs with `<Stem>.cpp`. This moved `BaseObject` and
  `PCCamera`, and bound `BikeAI`'s last function.
- Shared dialog bodies. The deleting destructor of every dialog class in
  `KrustyUI`, `ProCircuitProcs` and `SelectGamePicProcs` is vtable slot 0, at
  `0x0049bdb0`. Its `call` at `0x0049bdb3` binds each `??1<Dlg>` to
  `0x00450fc0` (`jmp 0x0046a070`, `??1UIDialog`). One retail copy serves all of
  them.
- Single folds and pick-any copies, each bound from a vtable slot:
  - `ShadowReceiver` slots 14 and 27-30: `0x00468c90`, `0x004aa190` and
    `0x0044d710`.
  - `ProjectedShadow::OnControlPress`: `0x004dc4c0`.
  - `QuadTreeObject::ComputeQuadTreeCode` (`soultree.cpp`): `0x00434ce0`.
  - `SoultreeQuadTreeRenderer::SetRenderContext`: `0x004452e0`.
  - `ArrowManager::SetRenderContext`: `0x00462e30`.
  - `VehicleCamera::IsSubjectCrashed`: `0x00417490`. This is
    `BikeCamera.cpp`'s copy; `KrustyBikeCamera` binds it as kept elsewhere.
  - `PCCentralBikeRiderDlg` and `MPBikeRiderDlg` control handlers.
  - `InfoType`, at `0x0044d710` and `0x0044d720`.
  - `MPOptionsDlg::SyncValues`: `0x00464e80`.
  - `??_GD3DIMSoultreeCharacter`: `0x00446680`, the target of the vtordisp
    thunk at `0x00446670`.
- `/OPT:REF`. Skipping the unreferenced `??_H` is part of the move for 16
  units: `ObjectPlacement`, `GraphicsTest`, `PhysicsRigidBody`,
  `D3DIMSoultreeShadow`, `AuralScape`, `CarProcedural`, `DirectoryList`,
  `EventManager`, `FollowRacer`, `GameUiHelpers`, `KrustyUI`, `KrustyVCR`,
  `ObjectPicker`, `RaceStatus`, `MorphBastardModifier` and `TrackRecord`.
  `D3DIMSoultreeShadow` and `KrustyUI` also needed the bindings above.

For several of these units, the identical span is only part of the retail
unit. Most of their functions are bound outside it (`icf_elsewhere`):

- `AuralScape` anchors on `_$E2` at `0x00403c10` and keeps 57 functions
  elsewhere.
- `D3DIMSoultreeMotnctrl` anchors on `_$E2` at `0x004466e0`; its constructor
  is elsewhere.
- `KrustyUI`'s shared `??_G` (`0x0049bdb0`) lies before its anchor
  (`0x0049bdd0`).

Compare the span with the unit extent before counting such a unit as
covered.

`ExceptionHandler` now covers its whole retail unit,
`0x0045ff80..0x00460ad0`: `RecordExceptionInfo`, which opens it, moved in
from samples once it matched with its FS:[4] load as inline assembly
([EXCEPTIONHANDLER.md](EXCEPTIONHANDLER.md)).

One fragment file has no retail counterpart for its unbound function:
`VehicleWheelAttachment.cpp` (in the `Track.cpp` range). It includes
`Math3D.h`, so it emits its own eight file-static vector initializers
(`_$E1`..`_$E11`). Retail has other functions at the laid-out positions.
Those initializers belong to the full retail object that the fragment was
split from. The fragment stays `differs`. (The other two,
`VehicleDefaults.cpp` and `SoultreePositionValue.cpp`, merged into
Vehicle.cpp and soultree.cpp in W4 U5, and their initializers left the
build.)

Eight units became identical through source order alone, without changing
any function bytes. `BackgroundImage`, `CacheTexture`, `ControlInterface`,
`ExceptionHandler`, `PCRenderTarget`, `TrackGame` and `VideoCard` now define
their functions in retail address order. `KeyboardHook`'s hook procedure is
extern. `CollisionPoint` is in retail order too, initializers included. Only
its deleting destructor is still misplaced (see below).

In that sweep, the 54 units that differed carried these finding kinds. A unit can carry several.
Folds, pick-any COMDATs kept elsewhere and `/OPT:REF` removals are not
counted:

| Kind | Units | Only kind |
|---|---|---|
| `unregistered` (a function without a retail address) | 32 | 2 |
| `gap_missing` (retail has code our object lacks) | 30 | 6 |
| `order` | 30 | 4 |
| `bytes` (at its VA, bytes differ) | 20 | 0 |
| `gap_extra` (more bytes than retail between two bound functions) | 17 | 0 |
| `static_deferred` | 2 | 0 |
| `icf_duplicate` | 2 | 0 |

The two units with only `unregistered` were the fragments
`SoultreePositionValue` (merged into soultree.cpp in W4 U5) and
`VehicleWheelAttachment`. Four units have only `order`:

- `CollisionPoint`: its `??_G`, see below.
- `BlockAllocator`: retail has `??1BlockAllocator` at `0x00423fb0`, before
  `Alloc`.
- `Particles`: retail has `ParticleManager::Create` at `0x004ba4d0`, before
  `AddParticle`.
- `CubeDraw`.

Most `order` findings are in units that hold functions from several retail
units, or only part of one, such as `FastMath`, `DebugOverlay`, `Bike` and
`GameUi`. Fixing them takes moves between files. Those moves have not been
made.

Units whose retail range holds functions defined in other `src/` files.
None of them was moved; the reasons are below.

- `bikerace.cpp`: the gap `0x004210f0..0x00421d50` holds
  `WriteRelativePositions` (`0x004210f0`, a near miss now in the unit) and
  the vector helpers at
  `0x00421cb0..0x00421d50`. The helpers are registered in `VectorCalls.cpp`
  and `VectorValueArithmetic.cpp`; the latter is identical on its own. They have
  callers in earlier units and fold across several vector types. That fits
  header-inline operators that are kept out of line here and folded by ICF
  (strong inference). `bikerace.cpp` already declares `static inline`
  `operator+`/`operator-`. Moving the helpers in as out-of-line definitions
  would not make the unit identical: `WriteRelativePositions` and the unit's
  `bytes` findings stay.
- `MSZoneInterface.cpp`: the gap `0x004aa150..0x004aa350` holds seven
  `SoultreePhysicsBaseObject` methods (vtable `0x00557d90`), registered in
  `SoultreePhysicsMethods.cpp`.
  - Confirmed: they were compiled in `MSZoneInterface.obj`. They lie between
    `_$E10` (ends `0x004aa14b`) and `SetDirectPlay` (`0x004aa350`). Slot 36
    (`ResetBodyOrientation`) reads `kVec3YAxis` at `0x00685190`, which is this
    unit's file-static `Math3D.h` constant.
  - Strong inference: they are inline members that this object kept as
    pick-any COMDATs, not `MSZoneInterface.cpp` definitions. The other five
    methods of the same vtable sit in the `Bike`, `FollowCam` and `Terrain`
    ranges, as described in
    [SOULTREE_PHYSICS_METHODS.md](SOULTREE_PHYSICS_METHODS.md).
  - Moving them into `MSZoneInterface.cpp` as out-of-line definitions would
    be a matching-only form, so it was not done. The unit stays `differs`
    until the inline headers are in place.

`gap_missing` findings name owners in `samples/` too, for example the vector
helpers of `BikeRace` in `samples/physics/helpers/VectorOps.cpp`.

Four units differ only through `gap_missing`. None can move to identical by
moving a strict body, because every gap holds a function that is not strict
exact (2026-11-12 sweep):

| Unit | Missing retail range | What is there |
|---|---|---|
| `BoundingBoxTreeBuild.cpp` | `0x0042c260..0x0042c8c0` | `GatherModelTriangles`, near miss (in the unit, retail order) |
| `D3DIMSoulTree.cpp` | `0x00440f30..0x00442e00`, `0x00442f40..0x00442f70` | `DrawCurrentLod`, not exact, and the atexit `ret` stubs of its three function-local statics (strict exact); all in the unit in retail order |
| `MSZoneInterface.cpp` | `0x004aa150..0x004aa350` | the seven `SoultreePhysicsBaseObject` methods, left for the reason above |
| `ResourceManager.cpp` | `0x004e9030..0x004e9360` | `AddArchive`, not exact, in the unit |

`FileStream.cpp` left this list on 2026-11-13: `CheckHeader` (`0x00460db0`) is
now strict exact in `src/krusty2/FileStream.cpp`. `DebugOverlay.cpp` left it
on 2026-11-28: `LoadFont` (`0x00447a00`) is strict exact and the sweep lays
the unit out identical.

In the other 24 units with `gap_missing`, the only strict-exact owners in a
gap were the `BikeRace` vector helpers and `Vehicle` slots 78 and 79 (at
`0x00492220`/`0x00492270` inside `KrustyBike.cpp`). The two slots moved into
`src/krusty2/KrustyBike.cpp` with U3 ([BIKE.md](BIKE.md#vehicle-primary-vtable-methods));
`KrustyBike.cpp` also has near-miss gaps, `order` and `unregistered`
findings, so it is still not identical.

Deleting-destructor placement. These points are confirmed with VC6 SP3 `/O2`
probes using the `config/game_build.json` profile:

- `??_G<Class>` is emitted directly after the first function in the object
  whose body stores `<Class>`'s vtable. This is the out-of-line constructor,
  the destructor if it is defined first, or any function that expands an
  inline constructor (`new C(v)` with an in-class constructor).
- In-class inline virtual functions are emitted between that function and
  `??_G`.
- The following do not move `??_G`:
  - a function before it that uses `delete`, `delete[]`, `new[]`, an explicit
    destructor call, `dynamic_cast` or `typeid`;
  - a local or global object;
  - an inline constructor or inline virtual defined after the first user;
  - an implicit constructor;
  - `/YX` or `/Zi`.

Minimal reproduction:

```cpp
class A { public: A(int v); virtual ~A(); int x; };
void First(int* p) { *p = 1; }
A::~A() { x = 0; }       // stores the vtable first
A::A(int v) : x(v) {}
// order: First, ??1A, ??_GA, ??0A   (swap the two definitions: ??0A, ??_GA, ??1A)
```

What this means for retail:

- `FontTexture.cpp` has `??_GFontTexture` (`0x00467160`) before the
  constructor. `Quantize.cpp` has `??_GColorMapper` (`0x004ddea0`) right after
  `LoadShared`. By the rule, a function that stores the vtable came just
  before each of them, but no such function is in the image. One possibility
  is an unused function, such as a second constructor, that `/OPT:REF`
  dropped. This is provisional. Adding one would invent code, so it was not
  done.
- `CollisionPoint.cpp` has `??_GCollisionPoint` (`0x0043b300`) last. That
  contradicts the rule: retail `AddCollisionPoint` stores the vtable at
  `0x0043a368`, and our object puts `??_G` after it. This is open.

Two blockers cut across these groups:

- **Pick-any helpers:** inline helpers have to be defined in headers that the
  right earlier units include, so that the first object that keeps each helper
  is the retail one.
- **ICF survivors:** we cannot yet predict where a folded function survives.
  For now, bind the folded function to its survivor when there is evidence,
  such as a vtable slot that points outside the unit. The tool then skips it
  as `elsewhere`.

The tool does not lay out `.data`, `.rdata` strings or `.bss`. Those need the
same treatment once the code layout is settled.

## Moving units

Two tools carry the W4 unit work ([ROADMAP.md](ROADMAP.md)):
`tools/move_unit.py` moves or renames a unit and rewrites every reference to
it, and `tools/unit_manifest.py` keeps `config/units.json`, the list of every
unit with its retail name, evidence, plan and order baselines.
[UNITS.md](UNITS.md) defines the evidence tiers.

### Moving or renaming a unit

```bash
# Dry run (the default): every edit grouped by kind, then what it cannot classify.
PYTHONPATH=. python tools/move_unit.py src/krusty2/Old.cpp src/krusty2/New.cpp
PYTHONPATH=. python tools/move_unit.py SRC DST --list          # every edit, not the first 40 per kind
PYTHONPATH=. python tools/move_unit.py SRC DST --json          # the plan as JSON
PYTHONPATH=. python tools/move_unit.py --batch moves.json      # [[old, new], ...] planned together
# Perform it: git mv plus byte-exact rewrites (each file keeps its line endings).
PYTHONPATH=. python tools/move_unit.py SRC DST --apply
# A unit whose code has joined an existing sibling (below).
PYTHONPATH=. python tools/move_unit.py SRC DST --merge [--apply]
```

A unit takes `X.bindings.json` and `X.targets.json` along under the new stem.
Its header `X.h` follows a folder change and keeps its name (`--header
rename` renames it too, `--header keep` leaves it); `--also OLD NEW` moves any
other file, such as the unit's doc. Only tracked files are moved, scanned or
rewritten.

Rewritten references, by kind:

| Kind | What |
|---|---|
| `manifest` | `source`/`bindings` values in `*targets.json`, relative to the manifest |
| `include` | `#include` lines in src/, samples/ and tests/ C++ files and in Python strings that resolve to a moved file, or that a moved file needs respelled; resolution follows CL.EXE (includer's folder, then the `/I` folders of config/game_build.json). Also Python literals such as `'sub/Old.h'` relative to an `/I` folder |
| `doc-link` | Markdown link targets |
| `repo-path` | repository paths anywhere: calibration cases, emulator cases (`SOURCE`), tests, fixture keys, config, docs, comments |
| `repo-stem` | the same path without `.cpp`, closed by a quote (tests that append the suffix) |
| `dir-prefix` | a folder named on its own, only when every file in it moves to one new folder |
| `file-key` | `__FILE__:<name>` binding keys: the tools key the literal by the lower-cased basename |
| `basename` | the file name in prose, comments and strings |
| `stem` | a Python literal equal to the old stem (paths built from names), when the folder stays and no C++ identifier has that name |
| `path-suffix` | a tail such as `/Old.cpp` or `reconstructed/Old.cpp` that ends exactly one tracked path, a moved one; respelled from the same folder (from `src/krusty2/`, `sub/Old.cpp` names the `Old.cpp` of its `sub` folder, and so does its new spelling) |

Reported, never rewritten (`--apply` refuses while any remain, unless
`--allow-unclassified`):

| Finding | Usual answer |
|---|---|
| `stem` that is also a class name (`'FollowCamera'`) | rewrite where the literal builds a path or names an object; keep class names (`classes['BikeRace']`, `fake_vtable('PCTextureMap', ...)`); `--stem-literals all` rewrites them all. The report names the lines that build a unit path from a name (`f'src/krusty2/{owner}.cpp'`): where one literal is both the class and the path, map the class to its unit there (`UNIT = {'PCKeyboardDevice': 'PCInputDeviceType'}`) |
| `stem`/`basename` literal whose folder changes | fix the code that builds the path (`'src/krusty2/sub/' + name + '.cpp'`) |
| `basename` on a line about renaming | history: keep it |
| `basename` that several files share | decide which file the text means |
| `path-tail` | a tail that no tracked path ends with (`A.h/A.cpp`), that ends several, or whose folder the new path leaves |
| `loose-case` | a different-case spelling: a path Windows resolves, or the lower-cased `__FILE__` text a test checks |
| `path-literal` | a `??_C@` binding key for a string holding a build path of this repo; rekey it |
| `include` | an include that resolves only through an includer's folder, or would change target |
| `merge` | `--merge` only: the rewrite would list the merged unit twice or inside itself; drop the entry (and fix positional uses), reword the prose, or merge the two pin entries |

Refusals: a missing or untracked source, a destination that exists (a
case-only rename of the same file is fine), two moves to one destination, a
suffix change, and a unit whose new basename collides case-insensitively with
another unit (link order and `__FILE__` keys go by basename).

After `--apply`:

1. Resolve or accept each reported line; rerun the dry run of the next move.
2. `PYTHONPATH=. python tools/tests_for.py <new paths> --why` and run those
   tests. Object-hash pins the plan lists hash a portable view that names the
   source path: rerun them, and repin only a change of the `__FILE__` name
   (`??_C@` symbol). Never repin the SceneManager pin from a worktree
   ([HANDOFF.md](HANDOFF.md)).
3. `PYTHONPATH=. python tools/unit_manifest.py --ratchet`: the move rewrote
   the unit's `path`; this re-derives its `plan` (the check and
   `tests/test_unit_manifest.py` fail while a plan is out of date) and lowers
   any count that fell. A unit that changes link position needs a source build,
   `linked_accuracy` and `accuracy_diff` with 0 regressions
   ([UNITS.md](UNITS.md)).

### Merging a unit into a sibling

```bash
# First move the definitions to their retail places in the target and leave the old file without code.
PYTHONPATH=. python tools/move_unit.py src/krusty2/Old.cpp src/krusty2/Target.cpp --merge --list
PYTHONPATH=. python tools/move_unit.py --batch merges.json --merge      # several units into one
PYTHONPATH=. python tools/move_unit.py src/krusty2/Old.cpp src/krusty2/Target.cpp --merge --apply
```

`--merge` plans the references of a rename from the old unit (and its
`X.bindings.json`) to the existing target, and reports a rewrite as `merge`
where it would list the merged unit twice or make it name itself: the line
names the target already, the Python tuple, list, set or dict holding the
literal does, another merged file becomes the target on that line or in that
collection, the reference is inside the target, or a JSON key would exist
twice (a pin's key). Positional uses of a source list (`SOURCES[3]`) shift
when one entry goes; the report says to check them. `config/units.json` and
`config/style_baseline.json` are left to `unit_manifest.py --write` and
`style_lint.py --update` (a note says so). The old header stays.

`--apply` refuses while the old unit holds code (anything but comments and
preprocessor lines), then rewrites, appends the old bindings that the
target lacks after the target's own lines (a key bound to two addresses is
refused, so rekey renumbered `_$E` initializers first; the old `__FILE__`
key goes when the target has one) and removes the old files with `git rm`.
Then run the proofs of the merge recipe (U3 below).

A body kept out of line keeps its calls when it joins its callers' unit:
/O2 implies /Ob1, which expands only functions declared inline or defined in
their class. So a caller is no reason to keep a fold or a helper in a file of
its own (U5, 2026-12-07).

### The unit manifest

```bash
PYTHONPATH=. python tools/unit_manifest.py                 # counts against the baselines; exit 1 on a rise
PYTHONPATH=. python tools/unit_manifest.py --unit Camera   # one entry and its definition order
PYTHONPATH=. python tools/unit_manifest.py --write         # regenerate from analysis/ (make analyze) and a game build
PYTHONPATH=. python tools/unit_manifest.py --ratchet       # after a move: refresh plans, lower baselines
```

`--write` keeps every baseline at the lower of the old and new count and
exits 1 when one rose; `--write --accept-rises` records a rise on purpose
(a merge that brings code out of retail order, say).

`config/units.json` holds the retail unit table (each `.cpp` `__FILE__`
string exactly as retail spells it, its address, first load and link
index) and one line per unit of the game build: retail name and tier, the
counts behind it (`anchor` loads inside its registered functions, functions
`between` two loads, `class`/`run` neighbours, `file_key`), other
units its code reaches (`also`), the retail span of its registered functions,
its position in retail layout (`retail_order`), the planned path (one flat
`src/krusty2`, retail spelling, `.cpp`) and the plan: `keep`, `move`,
`rename`, `merge` (with `merge_into`), `check` or `unnamed`.

An identical-code fold is no evidence of any kind. A body that
`analysis/vtables.json` holds at more than one slot index, or that more than
one class holds as its own (`analysis/vtable_overrides.json`: an override, an
introduced or a root slot), is the code of several functions; LINK kept one
copy where one object put it, so its address places no owner. The manifest
treats such a body like an address several units register: it counts for no
unit's evidence, span or function count. A derived class's table that
inherits its base's body does not make the body a fold. The rule finds 43
bodies: 15 by slot index, 28 more by owner, such as the handlers that
SPBikeRiderDlg, MPBikeRiderDlg and PCCentralBikeRiderDlg each override at one
slot. Counting every class whose table holds a body would also take 362
base methods that derived tables inherit, 20 of them functions that load
their unit's `__FILE__` (two of SoulTreePhysics.cpp's three).

Nor is a pick-any copy. A body that the object of another unit than the
registering one emits in a COMDAT of selection "any" (the out-of-line copy of
a header inline, a template or a compiler-generated function) is a copy that
LINK took from whichever object it saw first, so its address names no owner
either; the manifest treats it like a fold. `--write` finds those COMDATs in
the objects of a game build (the newest under `work/game-build`, or
`--build`), through each unit's bindings. The rule takes 25 registered bodies,
such as Vec3ScaleCall `0x005015b0`, which BikeAI.obj and four other objects
emit as Vec3Ops.h's inline `operator*`. A unit's own pick-any copy, which no
other object emits, still counts.

On 2026-12-08: 202 units, 108 named (105 confirmed, 3 strong), 94 unnamed
(25 without registered code of their own). All 107 retail names have a unit;
plans are 107 keep, 1 merge, 94 unnamed. Retail's names sorted
case-insensitively are in string and first-load order (0 deviations). Link
order: 5 units cannot sit where their name sorts today (PlacementQueries,
SoultreeDrag, SoultreePhysicsMethods, TerrainSupport, VehicleReset), 4 with
the planned names. Line order: 3 definitions out of retail order in three
units, each a documented declare-before-use exception.
`tests/test_unit_manifest.py` fails on a rise of any count, a unit missing
from or extra in the manifest, or a name that is not a retail spelling.

### The batches

- **U1, 13 renames in place**: the `rename` lines of the manifest except
  the PCJoystickDevice unit (a U3 merge). Ten change case only (`BikeRace`,
  `Cube`, `CubeDraw`, `DlgProcs`, `GameUi`, `KrustyUI`, `Overlay`,
  `Recorder`, `UiInfo`, `VfwDeco`); `FollowCamera` becomes `FollowCam`,
  `PCTextureMap` `PCTexMap` and `ManagedTextureGroup` `TextureCache`. As one
  `--batch` the dry run moves 27 files and plans 2114 edits in 221 files
  (repo-path 1704, basename 351, stem 34, path-suffix 14, doc-link 8,
  manifest 2, file-key 1) and reports 74 lines: 68 stems that are also class
  names, 3 history lines and 2 prose path tails in NAMING.md, and the
  lower-cased `__FILE__` check of the FollowCamera tick test. Only the
  TextureCache unit changes link position, into retail order (today's link
  count falls from 35 to 34); 19 pins to rerun; `--ratchet` then turns 13
  plans from rename to move. Headers keep their names until U6.
- **U2, flatten into `src/krusty2`** (done 2026-12-07). A folder's own name
  is rewritten (`dir-prefix`) only when every file in it moves, so the 17
  folders and src/reconstructed moved in one batch: 683 files, 14566 edits,
  4 lines reported (class names and a synthetic include). Two moves to one
  destination are refused, so the folder manifests were merged into
  `src/krusty2/targets.json` first. One reference went unseen: a test held
  `#include "../math/FloatToIntFistp.h"` as a Python string, relative to the
  unit it reads, which resolves through no folder the tool knows. Only the
  whole suite with the private inputs found it.
- **U3, merges**: per merge, in one commit, move each definition to its
  retail position in the target (`tools/unit_source.py` finds definitions)
  and leave the old file without code; `move_unit.py OLD TARGET --merge
  --apply` then points the cases, targets, tests and docs of the old file at
  the target, appends its bindings and removes its files (above); then
  `accuracy_diff` with 0 regressions and `unit_manifest.py --write`. The
  merges up to VehicleMethods into Bike ran before `--merge` existed, by
  hand. Their hand edits are the two gaps it closes: sibling units merged
  (references to a deleted file, which rewritten can leave a source tuple
  naming the target twice or a pin key twice), and tests that build
  `src/krusty2/{owner}.cpp` from a class name, whose literals the report
  now ties to the line that builds the path.
  - PCInputDeviceType (done 2026-12-07): `PCJoystickDevice.cpp` renamed with
    `move_unit.py` (its 29 cases and 2 score pins followed), then
    `PCKeyboardDevice.cpp` and `PCMouseDevice.cpp` appended after
    `PauseForceFeedback` in retail order, with their 16 cases and bindings
    (60 keys to 78). The three old objects' 99 sections are all in the merged
    one, 98 identical; only the `__FILE__` literal changed (three became one,
    one byte longer). The census is unchanged and `accuracy_diff` lists 41
    functions that changed object (47 with the small ones), 0 regressions.
    Two kinds of reference needed hand edits: test code that builds
    `src/krusty2/{owner}.cpp` from a class name (the joystick tests' owner
    stems, the provider table of `test_device_button_query_behavior.py`),
    and the keyboard and mouse cases, which the rename of the joystick file
    does not reach. `PCInputDevice.cpp` (`0x004c25f0..0x004c276a`, no
    `__FILE__` load) sits just before the unit and may belong to it
    ([UNITS.md](#unattributed-text-gap-map-and-attribution)); the manifest lists it as unnamed.
  - VehicleMethods into KrustyBike (part, done 2026-12-07): only Vehicle
    slots 78 and 79 moved, to their retail place between FindPlacement and
    IsThrottleRequested ([BIKE.md](BIKE.md#vehicle-primary-vtable-methods)). The
    plan's whole-file merge rested on those two of the file's twelve
    counted functions. Ten lie among Bike.cpp's functions after its last
    `__FILE__` load (`0x0040c4c0..0x0040cb9b`) and wait for Bike.cpp; slot
    92 is an identical-code fold in Motnctrl.cpp's range. KrustyBike.cpp
    gains `DIKeyCodes.h` (macros only) and VehicleMethods.cpp loses it and
    `InputModifier.h`; the two objects' sections are unchanged. Six whole-object
    pins of KrustyBike.cpp and two of VehicleMethods.cpp were repinned (two
    sections more or fewer, relocations unchanged). VehicleMethods.cpp is now
    unnamed, and its code sorting as `V` in Bike.cpp's range raises the
    planned link-order count from 30 to 31 (`--write --accept-rises`).
  - RenderTarget into Griddraw: not done. The plan's only evidence
    (`between` 1) is slot 18 SetAlphaTest `0x004806f0`, a `ret 4` that
    DrawableGridNode slots 3, 4, 5 and 7 share: an identical-code fold,
    which places no owner (slot 19 DisableAlphaTest `0x0044d710` is another,
    in six tables). RenderTarget's other code, `0x004e8c50..0x004e8d20`,
    lies after Rectangle2D between recorder.cpp and ResourceManager.cpp,
    where its name sorts ([RENDER_TARGET.md](RENDER_TARGET.md)), so it
    stays its own unit; its 8 cases are strict exact. The manifest counted
    a function at a fold address that only one unit registers as `between`
    evidence; since 2026-12-07 folds count for nothing (above), so
    the merge plan is gone: the unit is unnamed at `0x004e8c50`, today's
    link-order count fell from 34 to 33, and no other plan changed (the
    evidence counts of nine other units fell, and Game.cpp's and
    ShadowCamera.cpp's spans no longer end or start at a fold).
  - TerrainSupport into Terrain (done 2026-12-14): TerrainSupport.cpp was a
    slice of retail Terrain.cpp: AcquireOwnedObject `0x00505600` loads the
    unit's `__FILE__`. The file statics (a PCCamera and ten PeakHolds,
    initializers `0x00505480..0x005055ff`) and AcquireOwnedObject open
    Terrain.cpp, before RetireOwnedObject; GetHeightRange `0x00508970`
    follows OnControlPress ([TERRAIN.md](TERRAIN.md#data)). The ten `extern`
    peak holds before Render3D went. The bindings hold the old unit's keys
    (`__FILE__:terrainsupport.cpp` dropped: the unit's own key binds the same
    literal). The 26 targets point at Terrain.cpp; the vector set's eight
    initializer targets and bindings are renamed, since the statics now take
    `_$E1`..`_$E34` (`_$E1` became `_$E36` and so on). Three tests listed the
    old file by position in a source tuple. Every named section of the two
    objects is unchanged in the merged one and the initializers are
    identical by content. `.CRT$XCU` order differs from retail's
    ([TERRAIN.md](TERRAIN.md#data)). AcquireOwnedObject's three
    `reinterpret_cast` lines (the TerrainSurfaceBase and surface registry
    views, which Load writes too) raise Terrain.cpp's count in the style
    baseline from 38 to 41; the total does not change.
  - VectorCalls into SoulTreePhysics: not done. The plan's only evidence
    (`between` 1) is Vec3ScaleCall `0x005015b0`, the out-of-line
    `Vec3 * float`. 128 retail call sites in 18 units reach it, the first
    in Bike.cpp (`0x0040a7d2`); SoulTreePhysics.cpp has one
    (`0x00501f69`). Our build emits it as Vec3Ops.h's inline
    `operator*`, a pick-any COMDAT that LINK keeps from BikeAI.obj. A
    header inline's out-of-line copy survives in whichever object LINK
    keeps ([INLINE_BUDGET.md](compiler/INLINE_BUDGET.md)), so its place
    names no owner. The file's other three bodies are copies of the same
    kind in bikerace.cpp's range (`0x00421cb0`, `0x00421d00`, 66 and 54
    call sites) and Bike.cpp's (`0x0040ae30`, 144)
    ([UNITS.md](#unit-layout)). VectorCalls.cpp stays. Since U4 the
    manifest counts another object's pick-any copy for nothing (above), so
    the file is unnamed and the merge plan is gone.
  - VehicleMethods into Bike (the rest, done 2026-12-07): the ten bodies
    among Bike.cpp's methods moved to their retail places after
    ClassifyGroundContact, ApplyLaunchImpulse and SimulateFrame
    ([BIKE.md](BIKE.md#vehicles-methods)). None has a direct caller, and
    copies of inline methods would follow Bike's constructor (measured), so
    they are Bike.cpp's definitions. Bike.cpp needs no new include; its
    object gains the ten sections unchanged and the old ones are unchanged.
    VehicleMethods.cpp keeps slot 92's fold alone, now with VehicleCore.h
    only, which drops its private copies of the Math3D vector set.
  - TerrainDrawState into Terrain (done 2026-12-07, the first with
    `--merge`): its twelve counters lie in Terrain.cpp's data, the debug
    page before `g_terrainToggle718` in `.data`, the other eleven inside
    the unit's `.bss` span among its statics ([TERRAIN.md](TERRAIN.md#data)).
    The debug page opens the file data and the eleven are defined where the
    file declared them `extern`. Every named section of the two objects is
    unchanged; the bindings already held all twelve keys. The tool rewrote
    the test and doc references; the test and the prose were then rewritten
    by hand (a `(name, path)` pair inside a tuple of pairs is one level
    deeper than the duplicate check looks).
  - TerrainQualityState into Terrain: not done. The quality tables follow
    Terrain.cpp's literals and a second copy of the grid header's row
    tables, which opens another object; that object has no code, so the
    tables are a data-only unit's, linked between Terrain.cpp and the
    TerrainShadow unit, where `TerrainQualityState.cpp` already links
    ([TERRAINQUALITYSTATE.md](TERRAINQUALITYSTATE.md#placement)).
  - CollisionVectorHelpers into ConstraintMethodCollisionModel (done
    2026-12-07): the divide and the rotation lie after the unit's last
    method, on either side of its vector initialisers, and the earlier
    units that call the divide did not supply the copy LINK kept
    ([CONSTRAINTMETHODCOLLISIONMODEL.md](CONSTRAINTMETHODCOLLISIONMODEL.md#out-of-line-operators)).
    Both are defined last, under their names; every named section is
    unchanged, and the old unit's private copy of the Math3D vector set
    goes. The consumer test, which links the divide into a test program,
    now extracts it from the unit as it does CollisionLength. The tool
    rewrote a "moved from" line in MATCHING.md#physics-reconstruction-and-verification, history it cannot
    tell from a reference (fixed by hand).
  - UIDialogTick into gameui (done 2026-12-07): a body kept in a file of
    its own that gameui.cpp included at the retail place, between
    EndControlDraw and UpdatePointerHover. gameui.cpp now holds the text and
    its object is unchanged; the native test takes the tick from it.
    `--merge` rewrites an included file's `included_sources` entry into one
    that names the owner twice, and history in NAMING.md (both restored by
    hand).
  - InlineShockAxis into Shock (done 2026-12-14): Shock.cpp included the
    file where UpdateAxis `0x004f9f90` lies, between the InlineShock
    destructor and ClampAndStep ([SHOCK.md](SHOCK.md)).
    Shock.cpp now holds the text, with the three scene headers it needs at
    the top, and its object is IDENTICAL. Shock.bindings.json already held
    the old file's two keys; `included_sources` is empty. The two
    `reinterpret_cast` lines (the ShockNode and ShockVec3 views) raise
    Shock.cpp's count in the style baseline from 0 to 2.

## Unattributed .text: gap map and attribution

`.text` is `0x00401000..0x0054f1c6` (1,368,518 bytes). The established
translation-unit extents (the `docs/*.md` units and the registered
calibration spans) leave 46 gaps. This page splits those
gaps at unit boundaries and records, for each range, the function starts,
the attribution signals and a proposed unit with its evidence tier
(1 confirmed literal/RTTI, 2 strong inference, 3 provisional). Alignment
slivers under 16 bytes are omitted. The machine-readable form (every
function start with size, registration state, vtable/`__FILE__`/`.CRT$XCU`
tags, string literals, callers and callees) is `gaps.json` in the analysis
scratch output of `gapmap.py`/`gapdoc.py` (not tracked).

Function starts are the `allfn.txt` candidates that are registered, or
16-byte aligned after `ret`/`int3`/`nop` padding, or called from two or more
sites, plus every vtable entry and `.CRT$XCU` entry; jump-table targets and
starts inside registered extents are dropped. "unreg." counts the starts
with no `config/calibration_cases.json` case and no `targets.json` entry (exact
or partial).

Totals on the game side (`0x00401000..0x0053303c`): 252,322 gap bytes,
of which 131,653 bytes in 224 unregistered function starts (the keyboard
hook, the NormalDistribution thunk, the four readerless kVec3 sets, Camera
`0x0042e690`/`0x0042e930`/`0x0042e9b0`, the TextureMap.h copy `0x00430ff0`
the CollisionPoint and ConstraintMethodCollisionModel kVec3 sets, Terrain.cpp's XCU 304 thunk, the two IME-UI helpers `0x0052ff00`/`0x0052ff20`, the vtordisp thunks `0x005042e0`/`0x0052b690` and RecordExceptionInfo `0x0045ff80` were
registered after the scan; their rows below are adjusted by hand). After the game
code: 29 import thunks, 5,421 bytes of DirectInput data-format tables,
the VC6 LIBCMT span (`0x00534426..0x00548b50`, 443 atlas functions), a
2.7 KB of x87 span loops of non-VC6 shape, and 394 `$ehhandler` stubs with
their unwind funclets (`0x005495d0..0x0054f1c6`).

Signals used: `analysis/source_xrefs.json` (`__FILE__` literals),
`analysis/vtables.json` and `rtti_classes.json` (vtable slot ownership),
string literals reached by 32-bit immediates, direct-call callers/callees
mapped to known extents, the `.CRT$XCU` table (`0x00566004..0x00566580`,
link order, see [UNITS.md](#dynamic-initializers-e-and-unit-attribution)) with a linear scan for
readers of each `$E` set's `.bss` vectors, and the alphabetical link order
of the retail `.cpp` objects (a unit lies between its alphabetical
neighbours' `__FILE__` xrefs).

### Gap table

| Range | Bytes | Starts (unregistered, bytes) | Proposed unit | Evidence | Tier |
|---|---:|---|---|---|---:|
| `0x00404df0..0x00404e80` | 144 | 2 (0 unreg., 0 B) | BackgroundImage.cpp tail or BaseObject.cpp head (unknown) | 0x404df0 (110 B, TrackGameViewOwner entry picker called from BikeRace/RaceStatus) sits after BackgroundImage.cpp's last method 0x404de0 and before its Vec3 constructor copy 0x404e60; strict exact at the tail of src/krusty2/BackgroundImage.cpp (ownership by position only); no literal, no RTTI | 3 |
| `0x00404e80..0x00405120` | 672 | 17 (0 unreg., 0 B) | two Math3D vector sets, units between AuralScape.cpp and Bike.cpp (.CRT$XCU 6-13) | two four-pair kVec3 sets (0x577818.., 0x577858..); no reader anywhere in .text; link order puts their units after AuralScape.cpp and before Bike.cpp (BackgroundImage.cpp and BaseObject.cpp are the known units in that span); both sets strict exact as standalone units in samples/initializers/Vec3SetXcu6.cpp and Vec3SetXcu10.cpp (ownership still open) | 3 |
| `0x00405120..0x00405190` | 112 | 5 (1 unreg., 8 B) | BaseObject.cpp (registered, name ours) | src/krusty2/BaseObject.cpp; 0x405160 is the shared slot-1 stub of every BaseObject vtable | 2 |
| `0x0042e2a4..0x0042f390` | 4332 | 31 (3 unreg., 1393 B) | Camera.cpp (registered, name ours) | RTTI Camera vtable slots 10/28/29 and the Camera $E set XCU 49-52; bracket BoundingBoxTreeBuild.cpp 0x42e257 .. CarProcedural.cpp 0x42f657; slot 10 0x42e690, slot 29 0x42eb10 and the helpers 0x42e930/0x42e9b0 strict exact, as is 0x42e550; left: the x87 slot 28 0x42ee30 | 2 |
| `0x00430ff0..0x004318d0` | 2272 | 20 (0 unreg., 0 B) | CDAudio.cpp and ClipRectangle.cpp (registered, names ours; [CDAUDIO_CLIPRECT.md](CDAUDIO_CLIPRECT.md)) | literal 'cdaudio' at 0x4311e0 (MCI string), TrackGame+0x3340 object ctor/dtor 0x431050/0x4310b0, own $E static XCU 57 (0x4312b0 -> 0x579730, the clip rectangle); between CarProcedural.cpp (last xref 0x42fb52) and CollisionCharacter.cpp (0x431a12); no __FILE__, no RTTI; 0x430ff0 is the TextureMap.h inline copy (strict exact, registered to CarProcedural.cpp) | 3 |
| `0x004318d0..0x00431da0` | 1232 | 11 (0 unreg., 0 B) | CollisionCharacter.cpp (src/krusty2) | __FILE__ xref 0x431a12; RTTI CollisionCharacter; all registered | 1 |
| `0x0043a130..0x0043b320` | 4592 | 20 (0 unreg., 0 B) | CollisionPoint.cpp (src/krusty2) | __FILE__ xref 0x43a347; RTTI CollisionPoint; XCU 62-65 kVec3 set sits mid-file (XCU order between CollisionObject.cpp and ConstraintMethodCollisionModel.cpp; the y axis 0x579810 is CollisionTypes.h's g_CollisionVec3_579810); the set is strict exact in the unit's source | 1 |
| `0x0043b320..0x0043b950` | 1584 | 6 (0 unreg., 0 B) | pixel helpers called by TextService.cpp | all four helpers strict exact in src/krusty2/ColorBlend.cpp (config/calibration_cases.json); no literal | 2 |
| `0x0043b950..0x0043ca20` | 4304 | 18 (0 unreg., 0 B) | ConstraintMethodCollisionModel.cpp (src/krusty2) | __FILE__ xref 0x43c7f9; RTTI; XCU 66-69 is its kVec3 set (four pairs 0x43c8e0..0x43ca1b), all strict exact in the unit's source | 1 |
| `0x0043ca20..0x0043caa0` | 128 | 1 (0 unreg., 0 B) | out-of-line 3x3 rotation emitted with ConstraintMethodCollisionModel.cpp | 0x43ca20 (115 B) registered exact in src/krusty2/ConstraintMethodCollisionModel.cpp (CollisionRotateVector, defined last); called by that unit's ApplyContactImpulse 0x43bdb0 and placed right after its $E set, so it closes the unit (a header-inline COMDAT; ControlInterface follows at 0x43caa0) | 2 |
| `0x00448560..0x00449e60` | 6400 | 18 (0 unreg., 0 B) | DirectX probing + input key-layout unit (De..Di, provisional 'DeviceSetup.cpp'; [DEVICESETUP.md](DEVICESETUP.md)) | 0x448560 LoadLibrary DINPUT.DLL/DDRAW.DLL/Blade.dll (called from the startup code 0x4a08f7); TrackGame+0x33fc object 0x448960.. with 'Controller%d'/'Key%d'/'CurrentInputDevice' control-file strings; 0x449270 '%s %s' called 54x; between DebugOverlay.cpp (0x447a67) and dirlist.cpp (0x449ea6); DEBUGOVERLAY.md 'not attributed'; no __FILE__/RTTI; may be two units; reconstructed in src/krusty2/DeviceSetup.cpp, all 19 functions from 0x448960 strict exact; 0x448560 (the DirectX SDK GetDXVersion sample) strict exact in src/krusty2/DetectDirectX.cpp ([EVIDENCE.md](EVIDENCE.md#published-sources)) | 3 |
| `0x00455da0..0x0045c830` | 27280 | 52 (16 unreg., 19379 B) | EcoSystem.cpp | __FILE__ D:\aardvark\VC\krusty2\EcoSystem.cpp, 35 xrefs 0x455ee6..0x45c509; RTTI EcoSystem (vtable slots 0/12/14/23) and Vegetation; XCU 99-102 kVec3 set mid-file and 103-104 own statics at the top; 'EcoGen'/'QuadTree' strings; reconstructed in src/krusty2/EcoSystem.cpp (42 strict exact, 8 near misses; 50 real functions) | 1 |
| `0x0045ff80..0x00460b50` | 3024 | 10 (0 unreg., 0 B) | error log / exception report unit (Ev..Fo, provisional 'ExceptionHandler.cpp'; [EXCEPTIONHANDLER.md](EXCEPTIONHANDLER.md)) + FastMath's initialisers | 'errorlog.txt', 'Error creating exception report', exception-code names, '- file date is' (Bruce Dawson's published ExceptionHandler.cpp, external context); 0x45ff80 called from WinMain 0x4a0c19; between EventManager.cpp (0x45e89a) and FollowCam.cpp (0x46315a); no __FILE__/RTTI; all 8 functions strict exact in src/krusty2/ExceptionHandler.cpp (0x45ff80's fs:[4] stack-top load as inline assembly); 0x460ad0/0x460ae0 strict exact in src/krusty2/FastMath.cpp | 3 |
| `0x00460b50..0x004624d0` | 6528 | 25 (9 unreg., 4879 B) | file-stream helpers (provisional 'FileStream.cpp'; FastMath helpers registered) | stream ctor/dtor/Open/Read 0x460d10/0x460d60/0x460f50/0x461640 (called from Track, SceneManager, BoundingBoxTreeBuild...), printf-to-FILE 0x461d40, 0x461d60/0x461e60 (shadow triangle fill); 0x460b50/0x460c00 registered in src/krusty2/FastMath.cpp; no __FILE__/RTTI; same bracket as above; 0x460bb0/0x460c70/0x460cb0 (inverse-sqrt table, estimate, trig tables) strict exact in src/krusty2/FastMath.cpp; the stream class is FileStream (FileStream.h): src/krusty2/FileStream.cpp has 13 strict exact (0x460d10, 0x460d60, 0x460d70, 0x460e70, 0x460f50, 0x461310, 0x461600, 0x461980, 0x461a60, 0x461aa0, 0x461cb0, 0x461d20, 0x461d40), the near misses Seek, Read and WriteHeader are in the same file, tagged `//! nonmatching` (see [FILESTREAM](FILESTREAM.md)); the shadow fill is src/krusty2/FillTriangle.cpp (0x461d60 strict exact with inline-asm floor divisions, 0x461e60 compiled C, a near miss) | 3 |
| `0x004624d0..0x00462620` | 336 | 9 (0 unreg., 0 B) | kVec3 set XCU 109-112 (no readers) + shared 5-byte stub | four-pair set 0x65b3f8..; no reader; opens the Fog unit or closes the stream helpers; 0x4624d0 is a shared stub registered to PCCamera.cpp; the set is strict exact as a standalone unit in samples/initializers/Vec3SetXcu109.cpp | 3 |
| `0x00462620..0x00462ee0` | 2240 | 15 (0 unreg., 0 B) | Fog / FogOff / FogOn (provisional 'Fog.cpp') | RTTI Fog (vtable slots 0/10/12/14/22), FogOff, FogOn; registry string DriverInfo\%s\RenderFog; constructed by QuarryStuntEvent 0x4de590; precedes FollowCam.cpp's first xref 0x46315a (Fo < Fol); reconstructed in src/krusty2/Fog.cpp (Fog.h), 15 of 15 strict exact (slot 14 0x462850 shares one `return 0` through a label) | 2 |
| `0x0047b670..0x0047bb20` | 1200 | 6 (0 unreg., 0 B) | gameui.cpp tail or Ge..Gh unit (unknown) | 0x47b670 called by RaceStatus, 0x47b800 float helper (BikeAI/Track), 0x47b8a0 'NONE' (25 callers), three '%s\%s' path joiners; after gameui.cpp's last xref 0x47b5e0 (GAMEUI.md ends the TU at the vcall thunks 0x47b66f); no literal/RTTI. All six strict exact in src/krusty2/GameUiHelpers.cpp (provisional name) | 3 |
| `0x0047bb20..0x0047bc70` | 336 | 6 (0 unreg., 0 B) | GhostMod1 (provisional 'GhostMod.cpp') | RTTI GhostMod1 (slots 0/10/27 at 0x47bb50/0x47bc20/0x47bb70); between gameui.cpp and Grid1.cpp; reconstructed in src/krusty2/GhostMod.cpp, all 6 functions strict exact | 2 |
| `0x0047bc70..0x0047c880` | 3088 | 19 (1 unreg., 917 B) | GraphicsTest (provisional 'GraphicsTest.cpp') | RTTI GraphicsTest ctor 0x47bc70 / dtor 0x47bce0,0x47bd00; debug-draw helpers 0x47bd10..0x47c6f0 called by CollisionObject/BikeRace (krusty2/GraphicsTest.h); XCU 132-135 kVec3 set 0x47c740 (no readers) precedes Grid1.cpp (0x47c97a), CARPROCEDURAL.md calls it GraphicsTest's; reconstructed in src/krusty2/GraphicsTest.cpp, 18 of 19 strict exact including the XCU 132-135 set (0x47bd10, a near miss, in the same file) | 2 |
| `0x004838a0..0x00484dd0` | 5424 | 5 (3 unreg., 5297 B) | GridNode / DrawableGridNode destructor and slot 1 (provisional 'GridNode.cpp') | RTTI GridNode dtor 0x4838f0 and DrawableGridNode slot 1 0x483d40 (4140 B); GRIDDRAW.md: 'in the next TU' after Griddraw.cpp (0x4825b0); before GUIManager.cpp (0x485430); 0x483910 (1067 B) called by Terrain; destructor and deleting destructor strict exact in src/krusty2/GridNode.cpp; 0x483910 (corner fetch) and 0x484d70 (leaf lookup) strict exact in src/krusty2/GridNode.cpp; slot 1 (4140 B FPU ray walk, 96/4189) is a near miss in the same file, blocked by an `__asm` fistp rounding helper (ebp frame, bare `fistp [eax]`) | 2 |
| `0x0048963c..0x00489780` | 324 | 8 (0 unreg., 0 B) | kVec3 set XCU 147-150 (no readers) | four-pair set 0x67c2b8..; after InGameProcs.cpp (0x488928) and before the InputDevice run; no reader; opens InputDevice or closes InGameProcs.cpp; strict exact as a standalone unit in samples/initializers/Vec3SetXcu147.cpp | 3 |
| `0x00489780..0x0048a5b0` | 3632 | 25 (0 unreg., 0 B) | InputDevice / JoystickDevice / KeyboardDevice / MouseDevice (registered, names ours) | RTTI vtables; only ContainerList.h literals; the binding attachers 0x489f80 (KeyboardDevice) and 0x48a420 (MouseDevice) strict exact in src/krusty2/KeyboardDevice.cpp and KeyboardMouse.cpp | 2 |
| `0x0048d77c..0x00497cb0` | 42292 | 89 (6 unreg., 15927 B) | KrustyBike.cpp (src/krusty2, near misses included) | __FILE__ xrefs 0x48fe58..0x496b18 (0x48fc80, 0x491540, 0x495ff0, 0x496790); RTTI KrustyBike slots and the two vtordisp thunks 0x497c30/0x497ca0 that close it; XCU 155-158 (0x491190) mid-file, read by the constructor and 0x492670; 0x492670 (message 1 builder), slot 10 0x4977a0 and the loader 0x48fc80 (5384 B with its jump table) strict exact, 0x492ad0 (message 13 encoder, 192/2315 strict, candidate 2312 B; cross-jump home of the full-send block), 0x493660 (remote update, 23%; ebp/edi allocation from the second SetAxesPtr call on), the constructor 0x48fa60 (86.36%; delay-slot hoist pick after the kVec3Zero copy) partial, the trick end 0x495ff0 exact; left: 0x48d780 and 0x48e3e0 (inline-asm rounding); 0x48e280 exact, slot 102 0x48eea0 partial | 1 |
| `0x00497cb0..0x004987f0` | 2880 | 25 (2 unreg., 988 B) | KrustyBikeCamera.cpp (registered, name ours) | RTTI KrustyBikeCamera slots; XCU 159-162 kVec3 set 0x4986b0 (in the unit's source) read by slot 10 0x497e20 (y axis 0x67c3e8 for FollowCamera slot 46), closes the unit; slots 10 and 34 (0x498340) are near misses | 2 |
| `0x0049bf0c..0x0049c2f0` | 996 | 6 (0 unreg., 0 B) | KrustyVCR (provisional 'KrustyVCR.cpp') | RTTI KrustyVCR : VCRInterface; 'MCMVCR' literal; all six functions called from BikeRace (BikeRace.h declares the class); after krustyui.cpp (0x49bb93); all six strict exact in src/krusty2/KrustyVCR.cpp (see [KRUSTYVCR](KRUSTYVCR.md)) | 2 |
| `0x0049c2f0..0x0049dd30` | 6720 | 5 (1 unreg., 4810 B) | event/track table + Zone reporting unit (Kr..Li, provisional 'KrustyZone.cpp') | 0x49c2f0 'EventTypeIndex/EventTypeLocation/BikeManufacturer/BikeType' (Parser, MSZoneInterface, Net), 0x49c600 '%d,%d,%d,%d', 0x49c770 called by EventManager, 0x49ca60 (4810 B) track-name strings 'Quarry01'..; before LightEmitter.cpp (0x49e276); no __FILE__/RTTI; all five (0x49c2f0, 0x49c5f0 implicit Parser dtor, 0x49c600, 0x49c770, 0x49ca60) strict exact in src/krusty2/KrustyZone.cpp ([KRUSTYZONE](KRUSTYZONE.md)) | 3 |
| `0x004a05db..0x004a10e0` | 2821 | 5 (0 unreg., 0 B) | program entry unit (provisional 'Main.cpp'; [MAIN.md](MAIN.md)) | WinMain 0x4a0bc0 (called by the CRT start-up 0x538180; 'main thread' __except filter 0x45ff80) calls 0x4a0680 ('Startup','Rainbow','Demo','IsAdmin' registry write, DirectX probe 0x448560, message loop); 0x4a0c50 'blank.cur' window class; 0x4a0d50 window procedure referenced from 0x4a0c8d; between Lzw.cpp (0x4a03ac) and the matrix unit; no __FILE__/RTTI; all 5 functions strict exact in src/krusty2/Main.cpp | 3 |
| `0x004a10e0..0x004a1d10` | 3120 | 14 (3 unreg., 664 B) | MatrixUtil (registered 0x4a13e0..0x4a18dc, name ours) extended | 0x4a10e0/0x4a11e0 read the kVec3 set XCU 175-178 (0x685030..) and 0x4a1300/0x4a18e0/0x4a1a50/0x4a1b00 are matrix helpers between them: one unit with the registered MatrixUtil code; the XCU 175-178 set (8 functions), 0x4a10e0 (reflect), 0x4a1300 (line/plane) and 0x4a18e0 (MatrixInverse) strict exact in src/krusty2/MatrixUtil.cpp ([MATRIX_UTIL](MATRIX_UTIL.md)); 0x4a11e0 exact; 0x4a1a50 not exact (171/175, in the unit); 0x4a1b00 (TransformPoints) strict exact as inline assembly | 2 |
| `0x004a1d10..0x004a2350` | 1600 | 13 (0 unreg., 0 B) | Math3D and quaternion helpers + kVec3 set XCU 179-182, one object (provisional 'Mechanics.cpp') | 0x4a1d10, 0x4a1f90 (first matched as Math3D.cpp), 0x4a1d60/0x4a1e10/0x4a2040 and the set's eight initializers strict exact in src/krusty2/Mechanics.cpp ([QUATUTIL](QUATUTIL.md)); set 0x4a2210 (0x685070..) has no reader; names ours | 3 |
| `0x004a2350..0x004a2ac0` | 1904 | 19 (0 unreg., 0 B) | MediaControl (provisional 'MediaControl.cpp') + MovingPart helpers | RTTI MediaControl (slots 0/10/16/17/18 at 0x4a2470..0x4a2970; GameUi.h declares it); reconstructed in src/krusty2/MediaControl.cpp (MediaControl.h), all 17 strict exact from 0x4a23d0 (0x4a2560 in the DirectShow SDK's `hr` form, [EVIDENCE](EVIDENCE.md#published-sources)); GUIDs identify DirectShow multimedia streams; 0x4a2350 (matrix row getter, MorphBastardModifier/Bike callers) and 0x4a23a0 (MovingPart ctor, the Tire/Shock base) strict exact in src/krusty2/Mechanism.cpp, a unit of its own (U4; provisional 'Mechanism.cpp'; [MEDIACONTROL](MEDIACONTROL.md)) | 2 |
| `0x004a2ac0..0x004a3150` | 1680 | 22 (0 unreg., 0 B) | allocation accounting unit (provisional 'MemTag.cpp'; docs/MEMTAG.md) | MemTagStack push/pop 0x4a2bc0/0x4a2d00, DebugMalloc 0x4a2e20, debug operator new/delete 0x4a3010/0x4a2e60/0x4a30c0 (506 and 48+ callers), 'Unclaimed' root 0x4a2b00 built by own $E XCU 183 (0x4a2ac0 -> 0x6850c0); before MorphBastardModifier.cpp (0x4a3215); no __FILE__; all 22 functions strict exact in src/krusty2/MemTag.cpp (0x4a2e60 is the explicit (ptr, file, line) free, 0x4a3060 the placement delete the unwind funclets call, 0x4a30c0 plain delete) | 2 |
| `0x004a562c..0x004a9aa0` | 17524 | 52 (4 unreg., 6557 B) | Motnctrl.cpp (samples/physics/motion) | __FILE__ xrefs 0x4a5659..0x4a9a87; RTTI Character; XCU 188-192; src/krusty2/Motnctrl.cpp: 42 strict exact (the former masked cases, the XCU 188-191 set, 0x4a6bb0 AdvanceMotion, whose smoothstep input is a float copy through a folded double expression, and 0x4a8470 InterpolatePose); 0x4a5e40, 0x4a70c0 (Character slot 7, registered partial: 3330 vs 3327 bytes, same call sequence, VC6 spends the inline budget differently across the pose-blend expansions and lays the frame out as 0x284 instead of 0x2dc), 0x4a7dc0, 0x4a7fd0 near misses in the sample (0x4a8440, the out-of-line inline copy, and 0x4a8930, CharacterPose's generated constructor, exact there); 0x4a8bf0, 0x4a8c50 and 0x4a9050, which round with direct fistp (__asm in the original), are in Motnctrl.cpp too (0x4a8bf0 strict exact; 0x4a8c50 and 0x4a9050 reviewed near misses; moved in from samples/physics/motion) | 1 |
| `0x004a9aa0..0x004aa010` | 1392 | 5 (0 unreg., 0 B) | followed-racer and ghost helpers (provisional 'MPFollow.cpp', [FOLLOWRACER](FOLLOWRACER.md)) | 0x4a9aa0 (ghost replay delta), 0x4a9d10 (recorder) and 0x4a9f90 strict exact and the switch 0x4a9e80 (95%) in src/krusty2/MPFollow.cpp; the picker 0x4a9d20 (exact) in samples/race/FollowRacerNearMisses.cpp; after Motnctrl.cpp (0x4a9a87), before MSZoneInterface.cpp (0x4aa36c); no literal/RTTI | 3 |
| `0x004aa7ea..0x004aab00` | 790 | 8 (0 unreg., 0 B) | NationalRace.cpp | __FILE__ D:\aardvark\VC\krusty2\NationalRace.cpp xrefs 0x4aa8c7 (slot 27) and 0x4aa9b0 (slot 29); RTTI NationalRace : BaseQuarryEvent (slots 0/10/27/29/30); ctor 0x4aa7f0 and init 0x4aa850 called by EventManager; reconstructed in src/krusty2/NationalRace.cpp, all 8 functions strict exact | 1 |
| `0x004ae2e8..0x004ae460` | 376 | 4 (0 unreg., 0 B) | Net.cpp tail or NetProcs.cpp head (unknown) | serial address conversion 0x4ae410 calling 0x4ae2f0/0x4ae370/0x4ae390/0x4ae3d0; between Net.cpp (0x4ae173) and NetProcs.cpp (0x4ae64d); NET.md: not claimed; all five strict exact in src/krusty2/NetComPort.cpp | 3 |
| `0x004aff74..0x004aff90` | 28 | 1 (0 unreg., 0 B) | NormalDistribution.cpp $E thunk | XCU 202 thunk 0x4aff80 for the registered body 0x4aff90 (UNITS.md#dynamic-initializers-e-and-unit-attribution); strict exact as `_$E4` of src/krusty2/NormalDistribution.cpp | 2 |
| `0x004b08ec..0x004b0df0` | 1284 | 3 (0 unreg., 0 B) | ObjectPicker.cpp tail or ObjectPlacement.cpp head (unknown; provisional 'PlacementQueries.cpp') | 0x4b08f0 'CollisionObject'/'Vegetation' TypeRegistry lookups, 0x4b0ac0, 0x4b0b80 (Terrain callee); after ObjectPicker.cpp (0x4b041c), before ObjectPlacement.cpp's xref 0x4b0fca; no literal; all three strict exact in src/krusty2/PlacementQueries.cpp ([PLACEMENTQUERIES](PLACEMENTQUERIES.md)) | 3 |
| `0x004b0df0..0x004b1ec0` | 4304 | 9 (0 unreg., 0 B) | ObjectPlacement.cpp (src/krusty2, strict exact) | __FILE__ xref 0x4b0fca inside 0x4b0df0 (3971 B); XCU 208-211 kVec3 set 0x4b1d80 (0x688738..) read only by 0x4b0df0 (closes the unit); the query and the XCU 208-211 set (9 functions) strict exact in src/krusty2/ObjectPlacement.cpp | 1 |
| `0x004b5a5e..0x004b5e20` | 962 | 2 (1 unreg., 274 B) | vector helpers between OptionProcs.cpp and overlay.cpp (unknown) | 0x4b5a60 registered partial in samples/physics/helpers; 0x4b5d00 (forward/up axes from roll, pitch, yaw; called by SceneManager/CarProcedural/KrustyBike) strict exact in src/krusty2/OrientationAxes.cpp; no literal | 3 |
| `0x004b89f6..0x004ba390` | 6554 | 37 (0 unreg., 0 B) | particle emitter classes (src/krusty2/ParticleEmitter.cpp, provisional name, and ParticleEmitterSteam.cpp) | RTTI Dust/DirtChunk/DirtSpray/Spark/SteamParticleEmitter (slots 0/10/27); XCU 216-219 kVec3 set 0x4b9e00 (in ParticleEmitter.cpp, was EmitterVec3Constants.cpp; no readers); between Parser.cpp (0x4b8584) and Particles.cpp (0x4ba4f1); every registered function strict exact | 2 |
| `0x004bac5a..0x004bb630` | 2518 | 2 (2 unreg., 2496 B) | Particles.cpp | ParticleManager slot 14 0x4bac60 (2495 B); after Particles.cpp's xrefs 0x4ba4f1..0x4ba5c8, before PCAudio.cpp (0x4bb8d8) | 2 |
| `0x004bed80..0x004bfa80` | 3328 | 18 (2 unreg., 1082 B) | PCCamera.cpp / PCControl.cpp (registered) + DirectInput error reporter | PCControl.cpp __FILE__ xrefs 0x4bf298..0x4bf3da; unregistered PCControlInterface slot 3 0x4bf4f0 and 0x4bf6a0 (DIERR_* names; INPUT_DEVICES.md) before PCGame.cpp (0x4c0ad2) | 2 |
| `0x004c25f0..0x004c2770` | 384 | 5 (0 unreg., 0 B) | PCInputDevice.cpp (registered, name ours) | all registered; retail unit is PCInputDeviceType.cpp (xrefs 0x4c3166..0x4c4d50 cover the joystick/keyboard/mouse code) | 2 |
| `0x004c43c0..0x004c4ee0` | 2848 | 16 (0 unreg., 0 B) | PCInputDeviceType.cpp (registered; its keyboard and mouse halves, in src/krusty2/PCInputDeviceType.cpp) | __FILE__ PCInputDeviceType.cpp xrefs 0x4c45e0/0x4c4cf0; all registered | 1 |
| `0x004cb668..0x004cb6e0` | 120 | 3 (0 unreg., 0 B) | PeakHold.cpp (registered, name ours) | three registered accessors | 2 |
| `0x004cb6e0..0x004cbc50` | 1392 | 9 (0 unreg., 0 B) | physics helper + kVec3 set XCU 220-223 (Pe..Ph, unknown; provisional 'Physics.cpp') | 0x4cb6e0 (1058 B, per-axis settle of two accumulators, declared in src/krusty2/Math3D.h) called from KrustyBike 0x495d51 and SoulTreePhysics 0x50229f; the set 0x4cbb10 (0x689970..) has no reader; PhysicsBody owns the next set, suggesting a separate unit; all 9 strict exact in src/krusty2/Physics.cpp (no __FILE__/RTTI, name ours) | 3 |
| `0x004cbc50..0x004cc120` | 1232 | 23 (0 unreg., 0 B) | PhysicsBody (src/krusty2/PhysicsBody.cpp) | RTTI PhysicsBody slots; 0x4cbc50 reads the XCU 224-227 set (0x6899c0..) at 0x4cbf20, which closes the unit; the ctor 0x4cbc50, dtor 0x4cbde0 and the set's 8 initializers strict exact in the sample | 2 |
| `0x004cc120..0x004ccbd0` | 2736 | 21 (0 unreg., 0 B) | PhysicsRigidBody (src/krusty2/PhysicsRigidBody.cpp) | RTTI PhysicsRigidBody slots; XCU 228-231 set 0x4cca90 (0x6899f0..) read by 0x4cc120/0x4cc500/0x4cc630 (closes the unit); the ctor 0x4cc120, dtor 0x4cc1e0 and the set's 8 initializers strict exact in the sample (0x4cc630 stays partial) | 2 |
| `0x004ccbd0..0x004cde20` | 4688 | 8 (0 unreg., 0 B) | display / controller selection dialogs (Ph..Pi, provisional 'PickDevice.cpp') | 0x4ccd60 chooses the display and 0x4cd610 the joystick (PCGAME.md), registry 'VideoCardClass'/'InputDeviceClass'/'UseVideoCardIdx'/'UseControllerId', Win32 'STATIC'/'BUTTON'/'LISTBOX' controls; window procs 0x4ccc50/0x4cd4b0 (the classes' lpfnWndProc) and accept/cancel helpers 0x4ccbd0/0x4ccc20/0x4cd430/0x4cd480 and the builders 0x4ccd60/0x4cd610 strict exact in src/krusty2/PickDevice.cpp ([PICKDEVICE](PICKDEVICE.md)); before Pixtrans.cpp (0x4cf2f2); no __FILE__/RTTI | 3 |
| `0x004da520..0x004dc620` | 8448 | 31 (1 unreg., 5 B) | ShadowCamera (registered) + ProjectedShadow.cpp (src/krusty2) | __FILE__ ProjectedShadow.cpp xrefs 0x4da745..0x4dacbc; RTTI ProjectedShadow; XCU 244-247; 0x4dc610 shared slot-0 stub | 1 |
| `0x004e8ad0..0x004e8c50` | 384 | 5 (0 unreg., 0 B) | Rectangle2D (provisional 'Rectangle2D.cpp') | RTTI Rectangle2D (vtable 0x5577fc, dtor 0x4e8bc0); ctor/copy/dtor/operator= 0x4e8ad0/0x4e8b60/0x4e8bc0/0x4e8c20 called by TextService and FontTexture; between recorder.cpp (0x4e7ceb) and ResourceManager.cpp (0x4e8de6); Rectangle2D.h declares it; reconstructed in src/krusty2/Rectangle2D.cpp, all 5 functions strict exact | 2 |
| `0x004e8c50..0x004e8d30` | 224 | 6 (0 unreg., 0 B) | RenderTarget.cpp (registered, name ours) | RTTI RenderTarget; all registered | 2 |
| `0x004f9a5a..0x004fb1e0` | 6022 | 27 (0 unreg., 0 B) | Shock family (src/krusty2/Shock.cpp) | RTTI Shock/InlineShock/RotatingShock; XCU 275-278 (second kVec3 set after SelectiveGravityModel's), the `$E` jmp wrappers 0x4fafd0/0x4fb020/0x4fb070/0x4fb0c0 now registered with their bodies; three partials | 2 |
| `0x004fb1e0..0x004fb2b0` | 208 | 5 (0 unreg., 0 B) | SkyCube (provisional 'SkyCube.cpp') | RTTI SkyCube : DrawableCube (ctor 0x4fb1e0 calls the DrawableCube ctor 0x43d910, dtor thunk 0x4fb220 -> 0x43e290, slot 10 0x4fb260); constructed by QuarryStuntEvent (0x4fb230); before soultree.cpp (0x4fdb7d); reconstructed in src/krusty2/SkyCube.cpp, all 5 functions strict exact | 2 |
| `0x005051ed..0x005053b0` | 451 | 6 (0 unreg., 0 B) | SurfaceMap (src/krusty2) | RTTI SurfaceMap; six strict bodies in canonical grouping, original TU unknown; see SURFACEMAP.md | 2 |
| `0x005053b0..0x00505480` | 208 | 4 (0 unreg., 0 B) | Alt-Tab keyboard hook (a unit of its own by data order; provisional 'TaskSwitch.cpp') | SetWindowsHookEx(WH_KEYBOARD, 0x5053d0) install/remove with VK_TAB/VK_ESCAPE+ALT filter; 0x5053b0 called from KrustyUI; XCU 304 (0x505480, builds a PCCamera at 0x68a090) precedes Terrain's timer initializers 305-314, so Terrain.cpp's own statics start here; all four strict exact in src/krusty2/TaskSwitch.cpp (the ALT test is `(WORD)(lParam >> 16) & KF_ALTDOWN`); the XCU 304 thunk 0x505480 strict exact as `_$E4` of src/krusty2/Terrain.cpp | 3 |
| `0x00508add..0x0050a3a0` | 6339 | 8 (1 unreg., 3087 B) | TerrainShadow (src/krusty2/TerrainShadow.cpp, every function in retail order) | RTTI TerrainShadow slots 14/27/28/29/30; ctor, Attach, ~ShadowReceiver COMDAT, slots 28 and 29 and slot 14 0x50a1a0 strict exact (tools/run_calibration.py), slot 30 0x509aa0 partial (inline fistp helper in retail); 0x508bc0 (3087 B) unregistered; before Texmap.cpp (0x50a6bc) | 2 |
| `0x0050beca..0x0050f6a0` | 14294 | 16 (2 unreg., 8762 B) | TextureCache.cpp (registered as TextureCache.cpp) | __FILE__ TextureCache.cpp xref 0x50c4e2 inside 0x50c4a0; RTTI ManagedTextureGroup; 0x50c960 (3742 B), 0x50dad0 (5020 B) unregistered (0x50ef70 registered after the scan), called from ManagedTextureGroup/TextureMapManager code; both now near misses in src/krusty2/TextureCache.cpp (136/3742 and 4913/5020 strict: stack-slot packing, two swapped arrays) | 1 |
| `0x005104fc..0x00510a50` | 1364 | 18 (0 unreg., 0 B) | ManagedTexture (a unit of its own; provisional 'TextureManaged.cpp') | RTTI ManagedTexture; all registered; after CacheTexture's code (provisional 'TextureCachePage.cpp'), before TextureMapManager.cpp (0x510c5e). The bracket and the RTTI put it in TextureCache.cpp's unit, but RTTI and template copies are pick-any COMDATs and nothing else ties it there (U4) | 2 |
| `0x00512e30..0x00515dc0` | 12176 | 29 (4 unreg., 2175 B) | Tire (src/krusty2/Tire.cpp) | RTTI Tire (two vtables); XCU 319-322 kVec3 set 0x515740 read by 0x512f10/0x514550/0x515b50; 0x515b40 is CollisionPoint's inline destructor emitted here for the constructor's unwind; left: the near miss 0x514170 and the partials (0x514550 4258 B) | 2 |
| `0x00520693..0x00520820` | 397 | 4 (0 unreg., 0 B) | TransparencyMod (provisional 'TransparencyMod.cpp') | RTTI TransparencyMod : D3DIMSoultreeModifier (ctor 0x5206a0 bound from ArcadeObject.cpp, dtor 0x5206d0, slot 27 0x5206f0); TRACKRECORD.md excludes it; before trkgame.cpp (0x521086); reconstructed in src/krusty2/TransparencyMod.cpp, all 4 functions strict exact | 2 |
| `0x00520820..0x00520870` | 80 | 1 (0 unreg., 0 B) | debug/trace printf used by MSZoneInterface and TrackGame (unknown) | 0x520820 (SendDebugMessage, 72 B, varargs _vsnprintf to the debug socket) 5 callers in MSZoneInterface; strict exact at the head of src/krusty2/trkgame.cpp, right before trkgame.cpp's first function 0x520870 (ownership by position only); no literal | 3 |
| `0x0052b91a..0x0052d0d0` | 6070 | 29 (4 unreg., 3764 B) | VehicleCamera.cpp (registered, name ours) + vfwdeco.cpp | RTTI VehicleCamera slots; XCU 336-339 between slot 51 (0x52cec0) and slot 75 (0x52d010), its zero vector 0x68a728 is read by the constructor, 0x52bb60 and slot 41, the z axis 0x68a718 by slot 41; left: slots 35/41/68 and slot 36 (near miss); 0x52d050 vfwdeco.cpp (__FILE__ 0x52d07e) | 2 |
| `0x0053303c..0x005330f0` | 180 | 9 (9 unreg., 174 B) | import thunks | 29 jmp [IAT] thunks | 1 |
| `0x005330f0..0x00534426` | 4918 | 1 (1 unreg., 5421 B) | DirectInput data-format tables (dinput.lib) | DIOBJECTDATAFORMAT records {GUID* 0x556a70.., dwOfs, dwType 0x80ffff03/0x8000000c, flags} = c_dfDIKeyboard/Mouse/Joystick; one jmp [IAT] thunk at 0x534420 | 2 |
| `0x00534426..0x00548b50` | 83754 | 5 (5 unreg., 109481 B) | VC6 LIBCMT (docs/compiler/CRT_ATLAS.md) | 443 atlas functions; the gaps between them are LIBCMT sections placed by the span attribution (tier 1-3), except one int3 at 0x54550b | 1 |
| `0x00548b50..0x005495d0` | 2688 | 0 (0 unreg., 0 B) | x87 texture span loops, MASM-shaped (no VC6 library or object matches) | thunk 0x548b50; 0x548b60 and 0x549038 (8- and 16-bit texels) use 'add esp,-0x28', fnstcw/fldcw and subdivided loops, no caller or pointer in the image | 3 |
| `0x005495d0..0x0054f1c6` | 23542 | 0 (0 unreg., 0 B) | EH handlers and unwind funclets of game TUs | 394 '$ehhandler' stubs (mov eax, FuncInfo; jmp ___CxxFrameHandler) from 0x5495f8, the first stub's unwind funclets at 0x5495d0/0x5495e4; excluded from TU extents by convention | 1 |

### Largest attributable work, by unregistered bytes

| Unit | Range | Unregistered | Status |
|---|---|---:|---|
| KrustyBike.cpp | `0x0048d77c..0x00497cb0` | 6 starts, 15.9 KB | tier 1; the loader `0x0048fc80` (5.4 KB) is strict exact; the large bodies `0x00493660` (8.5 KB, partial 23%), `0x0048e3e0` remains (inline-asm rounding); slot 102 `0x0048eea0` is partial; `0x00495ff0` is exact; `0x00492ad0` (192/2315 strict, candidate 2312 B) and the constructor `0x0048fa60` (86.36%) are partial, each down to one scheduling/placement choice |
| EcoSystem.cpp | `0x00455da0..0x0045c830` | 16 starts, 19.4 KB | tier 1; 42 strict exact in src/krusty2/EcoSystem.cpp (the definition load 0x456050, the texture preload 0x45c040, the "CollisionObject%i" reader 0x458360, the PlacementBmp placement 0x459b40 and the xor stream helpers 0x45c6a0 / 0x45c7b0 among them); left as near misses: the generator 0x459ce0, the draw 0x45b060 (0x45b136 is inside it), the .est reader 0x457480 (three instructions short) and five smaller bodies (see [ECOSYSTEM](ECOSYSTEM.md)) |
| TextureCache.cpp (ManagedTextureGroup/ManagedTexture) | `0x0050beca..0x0050f6a0` | 2 starts, 8.8 KB | tier 1; `0x0050c960`, `0x0050dad0` are near misses (slot packing, two swapped arrays; see [TEXTUREMAPMANAGER](TEXTUREMAPMANAGER.md)) |
| Motnctrl.cpp | `0x004a562c..0x004a9aa0` | 5 starts, 6.6 KB | tier 1; 41 strict exact in src/krusty2/Motnctrl.cpp (AdvanceMotion 0x4a6bb0 among them); slot 7 0x4a70c0 partial in the sample (3376 vs 3327 bytes, register choice, inline budget and frame layout); 0x4a8bf0, 0x4a8c50, 0x4a9050 use direct fistp |
| Kr..Li unit (event tables, Zone reporting) | `0x0049c2f0..0x0049dd30` | 1 start, 4.8 KB | tier 3, name unknown; all 5 strict exact in src/krusty2/KrustyZone.cpp |
| file-stream helpers | `0x00460b50..0x004624d0` | 10 starts, 5.1 KB | tier 3, name unknown; 11 strict exact in src/krusty2/FileStream.cpp, 3 in src/krusty2/FastMath.cpp; the 3 FileStream near misses in src/krusty2/FileStream.cpp |

### Remaining uncertainty

- Five `$E` kVec3 sets have no reader anywhere in `.text`: XCU 6-13 (two
  sets, `0x00404e80`), 109-112 (`0x004624e0`), 132-135 (`0x0047c740`),
  147-150 (`0x00489640`) and 179-182 (`0x004a2210`). Position bounds their
  units to two neighbours each; nothing decides between them. The sets at
  `0x00404e80` (both), `0x004624e0` and `0x00489640` are strict exact as
  standalone units in `samples/initializers/`; that proves the shape, not
  the owner.
- Sets 159-162, 175-178, 208-211, 224-227, 228-231 and 319-322 now have
  readers (KrustyBikeCamera slot 10, the matrix helpers `0x004a10e0`/
  `0x004a11e0`, ObjectPlacement `0x004b0df0`, `0x004cbc50`, the
  PhysicsRigidBody methods and the Tire code respectively); those
  attributions are strong inference, not literal evidence.
- XCU 304 (`0x00505480`, a global PCCamera at `0x0068a090`) is listed between
  Terrain.cpp's vector set (300-303) and its timer initializers (305-314), so it
  is Terrain.cpp's; the thunk is strict exact as `_$E4` of
  `src/krusty2/Terrain.cpp`. The keyboard-hook code before it (`0x005053b0..`,
  strict exact in `src/krusty2/TaskSwitch.cpp`) is not Terrain.cpp's top but
  a separate Sv..Te unit (U4): its two globals precede Terrain's data in
  `.data` and `.bss`, which one object could do only by defining them above
  Terrain's includes ([UNITS.md](#status)).
- Provisional file names (`CDAudio`, `ClipRectangle`, `DeviceSetup`,
  `ExceptionHandler`, `FileStream`, `Fog`, `GhostMod`, `GraphicsTest`, `GridNode`,
  `Main`, `MediaControl`, `MemTag`, `PickDevice`, `Rectangle2D`, `SkyCube`,
  `TransparencyMod`, `KrustyVCR`, `KrustyZone`, `PlacementQueries`, `Mechanics`,
  `WinIme`) are ours. None appears in `analysis/source_paths.txt`; they are
  bounded only by the alphabetical bracket given in the evidence column. The
  RTTI class names in them are confirmed; the file ownership is not.
- The IME-UI helpers `0x0052ff00` (saves SPI_GETSHOWIMEUI into `0x0068ace4`
  and sets the flag `0x0068ace8`) and `0x0052ff20` (drains the message queue,
  then restores SPI_SETSHOWIMEUI when the flag is set) are strict exact in
  `src/krusty2/WinIme.cpp`. No literal or RTTI attributes them; they
  sit between VisibilityQuadTree.cpp's initializers and wrecker.cpp's
  constructor `0x0052ff90` (docs/WRECKER.md), so the unit is tier 3.
- `0x00448560..0x00449e60`, `0x0045ff80..0x004624d0` and
  `0x004a05db..0x004a10e0` may each hold more than one unit; nothing in the
  binary separates them.
- The x87 span loops at `0x00548b60..0x005495c5` have no caller in `.text`;
  their provider is unknown (see
  [CRT_ATLAS](compiler/CRT_ATLAS.md#code-after-the-span-0x00548b560x005495d0)).
  The gaps inside the LIBCMT span are whole LIBCMT sections the atlas does
  not admit as rows, not game code.

### Reproduction

The map was produced by a linear capstone pass over `.text` with
`mcm2tool.pe.PEImage` (function-start filter as above, `.CRT$XCU` decode,
`.bss` reader scan) joined with `analysis/source_xrefs.json`,
`analysis/vtables.json`, the calibration cases and every `targets.json`.
The CRT span comes from `make vc6-crt-atlas`.

## Dynamic initializers (`$E`) and unit attribution

This page lists every registered `$E` case and the unit it belongs to. That
covers 580 cases: `_$E*` symbols in `config/calibration_cases.json`, and `$E`
entries in `src/krusty2/targets.json` and the `targets.json` files under `samples/physics`.
Most of them are the per-file vector sets. Each set is four thunk/body pairs
that build (0,0,0), (1,0,0), (0,1,0) and (0,0,1) into four 12-byte `.bss`
globals. The rest initialize a unit's own statics.

### Evidence, strongest first

1. **Readers.** The vectors are file statics, so whatever code reads them is in
   the same unit. To find the readers, disassemble all of `.text` linearly and
   collect every absolute memory operand and immediate inside each vector's
   12 bytes. Leave out the `$E` bodies themselves.
2. **`.CRT$XCU` order.** The table is at `0x00566004..0x00566580` and has 352
   entries. It follows link order, and one unit's entries are contiguous.
   Within a unit, the order is source order. A shared header's vectors come
   before the unit's own statics, except when an own static is declared earlier
   (Spheres, see below). An entry that follows another unit's set, with no
   gap, belongs to that set's unit.
3. **`.bss` block.** File statics are laid out in link order. If a set's
   vectors are interleaved with statics that only one unit reads, the set is
   that unit's.
4. **Position.** A set usually closes its unit (CUBE.md, PROCIRCUIT.md,
   RACESTATUS.md). It can also sit mid-file: racesnd, bikerace, dlgprocs,
   BoundingBoxTreeBuild, gameui and SceneManager. OptionProcs shows that a set
   can also open a unit, because its vectors are interleaved with OptionProcs
   statics. So position alone decides nothing.

### Corrections made

| Set | Was | Now | Evidence |
|---|---|---|---|
| `0x004dc4d0..0x004dc60b` (vectors `0x00689b38..0x00689b74`) | `src/krusty2/Quadtree.cpp` | `src/krusty2/ProjectedShadow.cpp` | Only the ProjectedShadow constructor reads the zero vector `0x00689b48` (`0x004da591`, `0x004da65f`, 12 operands); no Quadtree code reads any of the four. The set follows ProjectedShadow's last function (slot 13 `0x004dc410`, then the shared stub `0x004dc4c0`). `.CRT$XCU` lists it after ProCircuitProcs.cpp's set. |
| `0x005089a0..0x00508adc` (vectors `0x00689fe8..0x0068a064`) | `src/krusty2/TerrainShadow.cpp` | `src/krusty2/Terrain.cpp` | `.CRT$XCU` lists it (300-303) right before Terrain.cpp's own camera and timer initializers at `0x00505480..0x005055e0` (304-314), so they are one unit. The vectors are interleaved in `.bss` with those timers (`0x0068a008`, `0x0068a018`, ...), and Terrain code reads the y axis `0x0068a058` (`0x00507f15`, `0x00508109`, `0x0050843c`, `0x0050868e`). This replaces the former `g_terrainRefDir`. |
| `0x004f1740..0x004f1793` (player records `0x00689d08`) | `src/krusty2/SceneManager.cpp` | `src/krusty2/SelectGamePicProcs.cpp` | `.CRT$XCU` entry 270 comes right after SelectGamePicProcs.cpp's set (266-269), not after SceneManager.cpp's (262-265). The array lies inside that unit's vector `.bss` block, and only SelectGamePicProcs code reads it. The initializers sit at the top of the unit, before its first `__FILE__` user `0x004f17a0`. |

All 28 moved cases remain exact. The 16 physics cases were masked matches without
bindings. With the new `ProjectedShadow.bindings.json` and
`Terrain.bindings.json` they are now strictly exact: the physics run
went from 414 to 430 strict out of 855. The calibration run stays at 2249 of 2257.

### Audit table

Columns: the `.CRT$XCU` indices, the `$E` text range, the lowest vector or
static address written, the units whose code reads what the set writes, the
unit the set is attributed to (after the fixes), and the verdict.
Unregistered `.CRT$XCU` entries are not listed.

| XCU | `$E` text | Data | Readers | Unit | Verdict |
|---|---|---|---|---|---|
| 0 | 401950-4019cc | 5776d0 | none | Arrow.cpp | own static at the top of the unit |
| 1-5 | 402050-403d4b | 5776d8 | AuralScape | AuralScape.cpp | consistent |
| 18-27 | 40d070-414360 | 5779f0 | BikeAI | BikeAI.cpp | consistent; vectors listed before own statics |
| 32-35 | 41cdf0-41cf2b | 578e50 | BikeRace | bikerace.cpp | consistent (mid-file) |
| 45-48 | 42d250-42d38b | 579670 | BoundingBoxTreeBuild | BoundingBoxTreeBuild.cpp | consistent (mid-file) |
| 49-52 | 42f250-42f38b | 5796b0 | none | Camera.cpp | consistent by position (after Camera code) |
| 53-56 | 430eb0-430feb | 5796f0 | CarProcedural | CarProcedural.cpp | consistent |
| 62-65 | 43b050-43b18b | 5797e0 | CollisionPoint (y axis 0x579810) | CollisionPoint.cpp | consistent (mid-file) |
| 66-69 | 43c8e0-43ca1b | 579820 | ConstraintMethodCollisionModel | ConstraintMethodCollisionModel.cpp | consistent |
| 70-73 | 43d750-43d88b | 579860 | cube | cube.cpp | consistent |
| 74-81 | 43d890-43e9ab | 5798a8 | none | cubedraw.cpp | consistent (CUBE.md) |
| 86-89 | 4466e0-44681b | 57ef58 | none | D3DIMSoultreeMotnctrl.cpp | consistent by position |
| 90-93 | 4477d0-44790b | 57ef98 | none | D3DIMSoultreeShadow.cpp | consistent; own static `0x00446820` is listed after, at 94 |
| 94 | 446820-446830 | 581eb8 | D3DIMSoultreeShadow | D3DIMSoultreeShadow.cpp | own static: the shadow-vertex array's empty inline constructor (`$E14` thunk, bare-`ret` `$E13`) |
| 95-98 | 453d50-453e8b | 59adb0 | dlgprocs | dlgprocs.cpp | consistent (mid-file) |
| 117 | 467100-46712b | 65b478 | FontTexture, Game, TextService | FontTexture.cpp | consistent (shared global) |
| 118-127 | 467850-46798f | 65b490.. | Game | Game.cpp | consistent |
| 128-131 | 46e870-46ea5b | 65b550 | none | gameui.cpp | consistent (mid-file) |
| 136-141 | 47dda0-4808fb | 6754b0 | Griddraw, Terrain (global grid size) | Griddraw.cpp | consistent |
| 142-146 | 484dd0-48836b | 67b428 | none | GUIManager.cpp | ambiguous position; left as is |
| 167-170 | 49dd30-49de6b | 67c4a8 | none | LightEmitter.cpp | ambiguous: opens LightEmitter.cpp or closes the code at `0x0049bf10..` |
| 171-174 | 4a01d0-4a030b | 67c4e8 | none | Lzw.cpp | ambiguous: opens Lzw.cpp or closes LightEmitter.cpp |
| 184-187 | 4a54f0-4a562b | 6850e0 | MorphBastardModifier | MorphBastardModifier.cpp | consistent |
| 192 | 4a5630-4a56a7 | 68512c | Motnctrl | Motnctrl.cpp | consistent; follows the Motnctrl set at 188-191 |
| 193-197 | 4aa010-4aa7db | 685160 | code at `0x004aa29e` (after the set) | MSZoneInterface.cpp | consistent; opens the unit |
| 198-201 | 4aab00-4aac3b | 688670 | none | Net.cpp | ambiguous: opens Net.cpp or closes NationalRace.cpp |
| 202 (bodies) | 4aff90-4affcb | 6886e8 | none | NormalDistribution.cpp | consistent |
| 203 | 4b00e0-4b015c | 6886f0 | none | Nulls.cpp | own static at the top of the unit |
| 204-207 | 4b07b0-4b08eb | 6886f8 | ObjectPicker | ObjectPicker.cpp | consistent |
| 212-215 | 4b1ec0-4b1ffb | 688778 | none | OptionProcs.cpp | consistent: `.bss` is interleaved with OptionProcs statics |
| 216-219 | 4b9e00-4b9f3b | 689118 | none | ParticleEmitter.cpp (was samples EmitterVec3Constants.cpp) | between the emitter classes, as retail; unit name provisional |
| 232-235 | 4d3340-4d347b | 689a78 | Powertrain | Powertrain.cpp | consistent (PROCIRCUIT.md) |
| 236-239 | 4d49e0-4d4b1b | 689ab8 | none | ProCircuit.cpp | consistent (PROCIRCUIT.md) |
| 240-243 | 4da3e0-4da51b | 689af8 | ProCircuitProcs | ProCircuitProcs.cpp | consistent |
| 244-247 | 4dc4d0-4dc60b | 689b38 | ProjectedShadow | ProjectedShadow.cpp | **fixed** (was Quadtree.cpp) |
| 248-251 | 4e1b80-4e1cbb | 689b80 | none | QuarryStuntEvent.cpp | consistent by position |
| 252-255 | 4e48f0-4e4a2b | 689bc0 | none | racesnd.cpp | consistent (mid-file) |
| 256-260 | 4e58a0-4e6f7b | 689c00 | none | RaceStatus.cpp | consistent (RACESTATUS.md) |
| 261 | 4e8d30-4e8d5b | 689c78 | none | ResourceManager.cpp | own static at the top of the unit |
| 262-265 | 4ecb70-4ecd5b | 689c98 | none | SceneManager.cpp | consistent (mid-file) |
| 266-270 | 4f1740-4f975b | 689cd8 | SelectGamePicProcs | SelectGamePicProcs.cpp | **fixed** (270 was SceneManager.cpp) |
| 271-274 | 4f9910-4f9a4b | 689e08 | none | SelectiveGravityModel.cpp | consistent by position |
| 283-286 | 502b50-502f0b | 689ed8 | SoulTreePhysics | SoulTreePhysics.cpp | consistent |
| 287-291 | 504940-504b5b | 689f1c | none | Spheres.cpp | consistent; own static 287 is listed before the vectors (declared earlier in source) |
| 292-299 | 504f70-5051eb | 689f60 | SteeringControl (first set only) | SteeringControl.cpp | first set consistent; second set (296-299) unread, could open SurfaceMap.cpp |
| 300-303 | 5089a0-508adb | 689fe8 | Terrain | Terrain.cpp | **fixed** (was TerrainShadow.cpp) |
| 305-314 | 5054c0-5055ff | 68a008.. | Terrain | Terrain.cpp | consistent |
| 315-318 | 50a3a0-50a4db | 68a330 | none | Texmap.cpp | ambiguous: opens Texmap.cpp or closes TerrainShadow's code |
| 323-326 | 51dba0-51dcdb | 68a400 | TrackOverlay | TrackOverlay.cpp | consistent |
| 327-331 | 521d00-521e6b | 68a450 | none | TypeRegistry.cpp | ambiguous: opens TypeRegistry.cpp or closes trkgame.cpp |
| 332-335 | 5278e0-527a1b | 68a6d8 | Vehicle | Vehicle.cpp | consistent |
| 348-351 | 532f00-53303b | 68acf0 | Wrecker | wrecker.cpp | consistent |

### Remaining ambiguity

Six sets have no readers: GUIManager, LightEmitter, Lzw, Net, Texmap and
TypeRegistry. Each sits after the previous unit's last `__FILE__` user and
before the attributed unit's first. Their `.CRT$XCU` and `.bss` neighbours
fit either unit. They stay where they are. Moving one of them needs a reader
or a `.bss` interleave like OptionProcs's.

### Reproduction

```bash
python3 tools/run_calibration.py --exe "$MCM2_EXE" --compiler vc6 --vc6-root "$VC6_ROOT"
python3 tools/run_physics_samples.py --strict --vc6-root "$VC6_ROOT" --exe "$MCM2_EXE"
```

The audit itself was a linear capstone pass over `.text`, using
`mcm2tool.pe.PEImage`. It collected absolute operands in `.data`, and read the
`.CRT$XCU` table as the zero-delimited pointer array around the registered
`$E` stub addresses.

### Later additions

| `$E` text | Unit | Readers | Verdict |
|---|---|---|---|
| `0x004fee70..0x004fefab` (vectors `0x00689e88..0x00689ec0`) | soultree.cpp | none | consistent; closes the unit |
| `0x00429400..0x0042953b` + five empty pairs `0x00424690..0x0042472f` | BoundingBoxTree.cpp (unattested) | this unit | consistent; vectors listed first |
| `0x00466f10..0x004670fb` (XCU 113-116, vectors `0x0065b438..0x0065b468`) | FollowCam.cpp | FollowCam code only | consistent; closes the unit |
| `0x00442e00..0x00442f3b` (XCU 82-85) | D3DIMSoulTree.CPP | not traced | mid-file |
| `0x0045fe40..0x0045ff7b` (vectors `0x0059af18..0x0059af50`) | EventManager.cpp | the podium scene `0x0045d480` reads y and z | consistent; closes the unit |
| `0x00417350..0x0041748b` (vectors `0x00578e10..0x00578e40`) | BikeCamera.cpp | not traced | second Math3D set after BikeAI's |
| `0x00407880..0x004079bb` (vectors from `0x005778a8`) | src/krusty2/Bike.cpp | not traced | consistent |
| `0x004356f0..0x0043582b` (vectors `0x005797a0..0x005797d0`) | src/krusty2/CollisionObject.cpp | not traced | consistent |
| `0x0052d2c0..0x0052d33b`, `0x0052f080..0x0052f09b`, `0x0052fdc0..0x0052fefb` (XCU 340-347) | src/krusty2/VisibilityQuadTree.cpp | this unit (camera, timer, stat) | `.CRT$XCU` order |
| `0x00504f70..0x005051eb` | src/krusty2/SteeringControl.cpp | not traced | was masked in samples; now exact |
| `0x0052ced0..0x0052d00b` (XCU 336-339, vectors `0x0068a718..0x0068a748`) | VehicleCamera.cpp | zero vector was `g_UnknownVector68a728` | consistent |
| `0x004986b0..0x004987eb` (XCU 159-162) | KrustyBikeCamera.cpp | slot 10 reads the y axis `0x0067c3e8` | closes the unit |
| `0x00491190..0x004912cb` (XCU 155-158, vectors from `0x0067c348`) | src/krusty2/KrustyBike.cpp | not traced | consistent |
| `0x00515740..0x0051587b` (XCU 319-322) | src/krusty2/Tire.cpp | Tire code (former `g_Tire*` vectors) | consistent |
| `0x004fafd0..0x004fb10b` (XCU 275-278, vectors `0x00689e48..0x00689e78`) | src/krusty2/Shock.cpp | the Shock family | second Math3D set after SelectiveGravityModel's (271-274), so a unit of its own; the static projection helper `0x004fb110` follows it |
| `0x004a1bd0..0x004a1d0b` (XCU 175-178, `0x00685030..0x00685068`) | MatrixUtil.cpp | 0x4a10e0/0x4a11e0 | consistent |
| `0x004a2ac0..0x004a2aff` (XCU 183, tracker `0x006850c0`) | src/krusty2/MemTag.cpp | MemTagStack ("Unclaimed" root) | own static |
| `0x0047c740..0x0047c87b` (XCU 132-135, `0x0065b620..`) | src/krusty2/GraphicsTest.cpp | not traced | position |
| `0x004b1d80..0x004b1ebb` (XCU 208-211, `0x00688738..0x00688770`) | src/krusty2/ObjectPlacement.cpp | read only by 0x4b0df0 | closes the unit |
| `0x004a8940..0x004a8a7b` (XCU 188-191, `0x00685120..0x00685158`) | src/krusty2/Motnctrl.cpp | not traced | consistent |
| `0x00459830..0x00459b3b` (XCU 99-102) and `0x00455da0..0x00455ddf` (XCU 103-104, peak holds `0x0059aef0`/`0x0059aec8`) | EcoSystem.cpp | this unit | vector set mid-file; own statics open it |

### Count against retail

Measured 2026-12-19: the build's `.CRT$XCU` table has 358 entries, retail's
352 (378 before this pass, 390 before W4 U5's first part).
`tools/static_initializers.py` runs both tables (retail needs the CRT atlas,
`work/vc6-crt-atlas/atlas.json`, for `_initterm`); each entry is joined to a
retail entry through its unit's bindings, the thunk or the body it jumps to.
Retail's own `.bss` was checked at every bracket below. 336 of our entries have
a retail counterpart, 22 have none, and 16 retail entries have none in the
build. Both images now write the same 809,394 initializer bytes.

Removed (20 entries, 2026-12-19). Each object sorts between two retail units
whose runs are adjacent in the table and whose `.bss` blocks leave no room for
four vectors, so retail's object had no `Math3D.h` set. Every other section of
the five objects is unchanged (`tools/objproof.py`: only `.CRT$XCU`, the
`_$E` pairs and `.bss` go).

| Object | Retail bracket (XCU; `.bss`) | Change |
|---|---|---|
| CollisionCharacter.obj (confirmed unit) | ClipRectangle 57, CollisionObject 58; the clip rectangle (80 B from `0x00579730`) leaves 32 B before `0x005797a0` | includes `Vec3Ops.h`, `SoultreeObject.h` and the new `CollisionShapeBodies.h` (the shape payloads, out of `CollisionShapeTests.h`) instead of `Math3D.h`, `SoultreePhysicsCallees.h` and `CollisionShapeTests.h`; CollisionObject.obj IDENTICAL |
| CollisionOverlap.obj | CollisionObject 61, CollisionPoint 62; `0x005797dc` / `0x005797e0` | `CollisionQueries.h` takes `Vec3.h` (its only includer is this unit) |
| BoxTransform.obj | BoundingBoxTreeBuild 48, Camera 49; `0x005796ac` / `0x005796b0` | takes InvertRigid from `BoundingBoxTreeBuild.h`, whose comment already named this copy, instead of `BoundingBoxTreeQuery.h` |
| CrossProduct.obj | ConstraintMethodCollisionModel 69, cube 70; `0x0057985c` is ControlInterface's | `Vec3.h` instead of `Math3D.h`, as VectorCalls.cpp ([MECHANICS](MECHANICS.md#explicit-output-vector-calls)) |
| OrientationAngles.obj | OptionProcs 215, ParticleEmitter 216; OptionProcs's block runs to overlay's `0x00689110` | `Vec3.h` instead of `Math3D.h` |

What is left (22 entries; build indices after the change):

| Build XCU | Object | Initializers | Retail | Why it stays (measured) |
|---|---|---|---|---|
| 28-33 | BikeRaceDebugState.obj | the six debug-line arrays' empty `Vector3` constructors | The lines lie in BikeAI.obj's `.bss` ([BIKERACEDEBUGSTATE](BIKERACEDEBUGSTATE.md#owners)). Retail's BikeAI run (18-27) is the set, the smoother and five empty initializers, and our BikeAI.obj already gives all ten (the five unread `s_BikeAIUnknownStatic_*`). | Five empty initializers cannot cover six arrays, so at least one line had a constructor-less type in retail, and which empties are lines is open. BikeAI.cpp declares five lines as `Vec3[2]` views, so the definitions wait for the two types (W6). |
| 273-276 | SoultreeDrag.obj | Math3D.h's set (`SoultreePhysicsBaseObject.h` > `SoultreePhysicsTypes.h`) | ApplyDrag `0x0040b410` follows Bike.cpp's code, inside Bike.obj's run (14-17); nothing lies between Bike's 17 and BikeAI's 18, and soultree's and SoulTreePhysics's `.bss` leave 12 B | The class header is `Math3D.h` by design for nine units; the body is a header inline (U6). |
| 281-284 | SoultreePhysicsMethods.obj | Math3D.h's set | ResetBodyOrientation `0x004aa210` reads MSZoneInterface.obj's `kVec3YAxis` (`0x00685190`, set 193-197) | The file's copy reads its own `kVec3YAxis`, so the set goes only with the definition (U6; [SOULTREE_PHYSICS_METHODS](SOULTREE_PHYSICS_METHODS.md)). |
| 338-341 | VehicleReset.obj | Math3D.h's set | Vehicle::ResetBodyOrientation `0x0040c710` reads Bike.obj's `kVec3Zero` and `kVec3YAxis` (`0x005778a8`, `0x005778c8`; set 14-17) | As above: the copy reads its own set (header inline, U6). |
| 342-345 | VehicleWheelAttachment.obj | Math3D.h's set (`Vehicle.h` > `SoultreePhysicsCharacter.h`, `ContactImpulse.h`) | Tire::UpdateAttachment `0x00515660`, in Tire.obj (set 319-322) | VehicleWheel is declared in `Vehicle.h`; the merge into Tire.cpp waits for the two wheel types (W6). |

Retail entries the build lacks (16): the reader-less sets 6-9 (`0x00404e80`),
10-13 (`0x00404fe0`), 109-112 (`0x004624e0`) and 147-150 (`0x00489640`). They
are strict exact as standalone units in `samples/initializers/`, but each
owner is one of two neighbours that nothing decides
([PRECOMPILED_HEADERS](compiler/PRECOMPILED_HEADERS.md#reader-less-sets-q5)).

Order: apart from those gaps the build follows retail's order except within
two units. Spheres.obj lists its own static (retail 287) after its vectors
(288-291), and Terrain.obj lists its vector set (retail 300-303) after its
camera and timers (304-314).
