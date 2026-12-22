# Naming

This file records the reconstruction names that replaced address placeholders
(`Fn_XXXXXXXX`, `Method_0xXXXXXXXX`). They describe the behaviour of the
retail code and make no claim about the original identifiers. Renames do not
change code generation: calibration, physics and object fixtures must hold
the same bytes before and after.

Each name has an evidence tier, following [AGENTS.md](../AGENTS.md):

1. **Confirmed.** A literal string in the function or its source file names the
   thing (for example a `__FILE__` path or a resource name).
2. **Strong inference.** RTTI or a vtable slot, an API role, or a behaviour
   that the decoded body and its named callers or callees show without
   ambiguity.
3. **Provisional.** The name comes only from context, such as the call sites of
   an empty body.

A function whose behaviour does not support a name unambiguously keeps its
placeholder. Old names appear only in this table; the rest of the tree uses
the new name and keeps the VA. Later waves append rows.

`tools/check_signatures.py` checks bound signatures against retail. A
thiscall/stdcall body must pop exactly the declared parameter bytes, and a
parameter declared `const T*` must not be stored through. A const pointer that
retail writes is an output, so its name and the names around it are usually
backwards. `tests/test_check_signatures.py` runs the check when `MCM2_EXE` is
set.

## Placeholder ledger

`config/placeholders.json` lists every placeholder still in `src/krusty2`
(declared `field_0xNN` members, keyed `Owner::name`, and every identifier
containing `Unknown`) with the reason it stays and the doc section that shows
it. `tools/placeholder_ledger.py --check` fails when a placeholder has no entry
or an entry names one that is gone; `--sync` adds and drops keys after a rename;
`--strict` also requires every entry to have a reason and a doc anchor.
`tests/test_placeholder_ledger.py` runs the strict check on the tree: since
the 2026-12-20 passes ([engine](#placeholder-ledger-pass-engine-2026-12-20),
[game and UI](#placeholder-ledger-pass-game-and-ui-2026-12-20)) every
placeholder has its reason, so a new one needs a reason too.

`tools/source_inventory.py` and `tools/type_census.py` measure what is still
unnamed: offset-named members, stand-in view types (`source_inventory.py`
by name: `*View`, `Unknown*`, `<Class>A<hex>`, ...; `type_census.py` by
structure, see [the type census](EVIDENCE.md#type-census)),
`reinterpret_cast`s, raw byte-offset pointer arithmetic, classes declared in
more than one file, and RTTI classes without a definition. They scan source
text, not a parsed program, so use them to track the trend and to pick the
next file, not as exact counts.

## Wave 1

| Old name | New name | VA | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `KbBikeLoader::Fn_004079C0` | `KbBikeLoader::LoadBike` | `0x004079c0` | 1 | Bike.cpp `__FILE__` and the node strings "Bike", "Handlebars", "TireFront", "TireRear", "SwingArm", "Shocks", "InlineFront"; same VA as the canonical `Bike::LoadBike` |
| `Bike::Method_0x0040a520` | `Bike::IntegrateSteerTorque` | `0x0040a520` | 2 | integrates `steerTorque` from `steerTorqueGains` and the wheel contacts; `ApplySteerRate` returns `1.0f - IntegrateSteerTorque()` |
| `KrustyBike::Fn_00413200` | `KrustyBike::SimulateAIFrame` | `0x00413200` | 2 | slot 49 `SimulateFrame` calls it in place of `Bike::SimulateFrame` when `aiKind` or `race->forceAiStep` is set; lies in the BikeAI.cpp range |
| `KrustyBike::Fn_00414370` | `KrustyBike::UpdateAIRacingLine` | `0x00414370` | 2 | BikeAI.cpp `__FILE__` at `0x00414846`; `ReadControlAxes` calls it for AI bikes; rebuilds `aiPath` and picks the AI trick |
| `BikeA38::Method_0x00435fe0` | `BikeA38::SnapPlacement` | `0x00435fe0` | 2 | unused view declaration at the VA of `CollisionObject::SnapPlacement` (17 bytes, two `UpdatePlacement` calls) |
| `Fn_00439600` | `CapsuleTouchesObject` | `0x00439600` | 2 | sibling of `SphereTouchesObject` (`0x004394f0`) and `SegmentTouchesObject` (`0x00439820`); calls `CapsuleTreeQueryWithVertices` and `BoxCapsuleOverlap` |
| `KrustyBike::Fn_0048D780` | `KrustyBike::PickTrick` | `0x0048d780` | 2 | chooses a trick id from the trick tables at `0x0056cca0`/`0x0056cc60` that fits the remaining air time |
| `KrustyBike::Fn_0048D8B0` | `KrustyBike::ResetTrickState` | `0x0048d8b0` | 2 | resets the trick multiplier to 1 and clears the trick points, timers, count and chain flags |
| `KrustyBike::Fn_0048D910` | `KrustyBike::StartTrick` | `0x0048d910` | 2 | starts `riderTrickMotions[trick]`/`bikeTrickMotions[trick]` (FindMotion trick clips) |
| `KrustyBike::Fn_0048D990` | `KrustyBike::StartAltTrick` | `0x0048d990` | 2 | starts the alternate ("Alt") trick clips, chained with motion index `trick + 16` |
| `KrustyBike::Fn_0048E280` | `KrustyBike::LookBackAtNearestRival` | `0x0048e280` | 2 | calls `FindNearestRival` and applies pose handle 14, the "LookBack"/"bLookBack" motions |
| `KrustyBike::Fn_004925A0` | `KrustyBike::SendFollowedRacer` | `0x004925a0` | 2 | sends network message 0x13 (request) or 0x87 (announce, recorded) naming the followed racer |
| `KrustyBike::Fn_00492670` | `KrustyBike::SendFullState` | `0x00492670` | 2 | packs position, roll and the rest of the bike state into a message when networked or recording |
| `KrustyBike::Fn_00492AD0` | `KrustyBike::SendStateDelta` | `0x00492ad0` | 2 | sends only the state fields that changed since the last send |
| `KrustyBike::Fn_004933E0` | `KrustyBike::ApplyStateDelta` | `0x004933e0` | 2 | scales the quantised deltas of a received message and adds them to the base velocity, position and angles |
| `KrustyBike::Fn_00493660` | `KrustyBike::InterpolateNetworkState` | `0x00493660` | 2 | blends a remote bike from its received state over `dt` |
| `KrustyBike::Fn_00495C00` | `KrustyBike::ReceivedPositionChanged` | `0x00495c00` | 2 | returns 1 when a remote bike's two newest received positions differ in integer x or z |
| `KrustyBike::Fn_00495FF0` | `KrustyBike::AwardTrickScore` | `0x00495ff0` | 2 | formats `"%s %.0f.00"` (KrustyBike.cpp `__FILE__`) and calls `ReportTrickScore` |
| `KrustyBike::Fn_00496D20` | `KrustyBike::UseBikeCollision` | `0x00496d20` | 2 | swaps `collisionObject` to the "Bike.col" object; slot 101 `SwitchToBikeCollision` tail-jumps here |
| `KrustyBike::Fn_00496DA0` | `KrustyBike::UseBikeAndRiderCollision` | `0x00496da0` | 2 | swaps `collisionObject` back to the "BikeAndRider.col" object |
| `KrustyBike::Fn_00496E20` | `KrustyBike::SetNetRecorder` | `0x00496e20` | 2 | stores the recorder in `netRecorder`, which the send methods consult |
| `KrustyBike::Fn_00496E30` | `KrustyBike::ApplySpawnCollisionIgnores` | `0x00496e30` | 2 | called by `SetSpawnProtection`; ignores (1) or restores (0) collisions with every other bike |
| `KrustyBike::Fn_00496F90` | `KrustyBike::IgnoreCollisionsWith` | `0x00496f90` | 2 | adds the other bike's objects with `AddIgnoredOwner` |
| `KrustyBike::Fn_00497370` | `KrustyBike::RestoreCollisionsWith` | `0x00497370` | 2 | removes them again with `RemoveIgnoredOwner` |
| `Character::Fn_004A8BF0`, `Method_0x004a8bf0` | `Character::ApplyMotionAtPhase` | `0x004a8bf0` | 2 | sets the current motion and its frame at a phase |
| `Character::Method_0x004a8c50` | `Character::ApplyMotionBlendAtPhase` | `0x004a8c50` | 2 | the same for two motions blended by a weight |
| `Character::Method_0x004a9050` | `Character::ApplyFourMotionBlendAtPhase` | `0x004a9050` | 2 | the same for four motions blended by weight and lean (KrustyBike slot 102) |
| `KbPlayer::Fn_004A9E80` | `KbPlayer::SetFollowedRacer` (now `TrackGameViewOwner::SetFollowedRacer`) | `0x004a9e80` | 2 | stores the followed racer, moves collision ignores from the previous one and optionally tells the network |
| `KbRaceHandler::Fn_004DE580` | `KbRaceHandler::NotifyContactImpulse` (now `RaceSound::NotifyContactImpulse`) | `0x004de580` | 3 | empty `ret 0xc` body shared with other handlers; the name comes only from the KrustyBike contact-impulse call sites |
| `Tire::Fn_00515c90` | `Tire::NormalizedCross` | `0x00515c90` | 2 | returns the normalised cross product of two vectors, with a fallback when it is degenerate |

## Wave 2

Wave 2 names enum values, view methods, fields and parameters as well as
functions. Field and parameter renames leave the mangled names unchanged.
View-method renames change them; the bindings and fixture keys were updated to
match. Every affected TU was compiled with VC6 from the base and from the renamed
tree. All non-debug sections and symbols compare equal once the renamed
identifiers are mapped.

| Old name | New name | VA or offset | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `riderPoseHandles[N]`, `bikePoseHandles[N]`, pose literals 1..17 | `enum RiderPose`: `RiderPose_LeanR01` (0) .. `RiderPose_Turn3U` (8), `RiderPose_Wheelie` (10), `RiderPose_CrosOv1..3` (11..13), `RiderPose_LookBack`, `RiderPose_Victory`, `RiderPose_BackUpTop`, `RiderPose_BackUpBottom` (14..17) | Bike +0x66c / +0x6b4 index | 1 | `Bike::LoadBike` (`0x004079c0`) fills slot N with `FindMotion("LeanR01".."BackUpBottom")`. The bike clips use the same slots ("BLeanR02", "BTurn2D/U", "BWheelie", "CrosBik1..3", "bLookBack", "bBackUpTop"). Slot 9 is never loaded. |
| `UnknownBikeRaceRacer::UnknownFunction495c00` | `UnknownBikeRaceRacer::ReceivedPositionChanged` | `0x00495c00` | 2 | Same VA and `this` as `KrustyBike::ReceivedPositionChanged` (wave 1). |
| `UnknownBikeRaceRacer::UnknownFunction4933e0` | `UnknownBikeRaceRacer::ApplyStateDelta` | `0x004933e0` | 2 | Same VA as `KrustyBike::ApplyStateDelta`. |
| `UnknownBikeRaceRacer::UnknownFunction496e20` | `UnknownBikeRaceRacer::SetNetRecorder` | `0x00496e20` | 2 | Same VA as `KrustyBike::SetNetRecorder`. bikerace.cpp now calls KrustyBike's method directly. |
| `UnknownEventRacer::UnknownFunction4925a0` | `UnknownEventRacer::SendFollowedRacer` | `0x004925a0` | 2 | Same VA as `KrustyBike::SendFollowedRacer`. |
| `UnknownEventRacer::UnknownFunction496f90` | `UnknownEventRacer::IgnoreCollisionsWith` | `0x00496f90` | 2 | Same VA as `KrustyBike::IgnoreCollisionsWith`. |
| `Fn_0043caa0` (collision `targets.json` note) | `TestInputEvent` | `0x0043caa0` | 2 | This note was the last place still using the old name. |
| `UnknownBikeRaceRacer::Load` `a`, `c`, `d`, `e` | `engineName`, `gasGyroOption`, `brakeGyroOption`, `withRider` | `0x0048fc80` | 2 | Merged into `KrustyBike::Load` when bikerace.cpp moved to direct canonical calls. Forwarded position for position to `KrustyBike::Load`. |
| `KbBikeLoader::LoadBike` `a2`, `desc`, `a5`, `a6`, `a12`, `noSetup`, `setupName`, `s50`/`s54`/`s58`, `s0c`..`s20`, `gasGyro`, `brakeGyro` | `engineName`, `riderModel`, `desc`, `info`, `name`, `defaultEngine`, `torqueTable`, `rpmLow`/`rpmHigh`/`rpmStep`, `frontSpring`, `frontDamper`, `rearSpring`, `rearDamper`, `frontRatio`, `rearRatio`, `gasGyroOption`, `brakeGyroOption` | `0x004079c0` | 2 | Same VA as `Bike::LoadBike`. Each argument goes unchanged to the parameter in the same position, and the names are `Bike::LoadBike`'s. `a13` (its unused `a19`) is kept. Merged into `Bike::LoadBike`: `KrustyBike::Load` now calls it directly. |
| `KrustyBike::Load` `a2`, `desc`, `a5`, `a6`, `a15` | `engineName`, `riderModel`, `desc`, `info`, `riderName` | `0x0048fc80` | 2 | Forwarded to `LoadBike` in the same positions. `a15` is `LoadBike`'s `name`, which is copied to `Bike::riderName`. `a16` (always 0) is kept. |
| `KrustyBike::Load` `a24` | `aiSkill` | `0x0048fc80` | 3 | BikeRace passes the racer's `skill` there (0 for players). It is stored at +0x15d8. |
| `KrustyBike::field_0x778` | `aiCrashImpactLimit` | +0x778 | 2 | The loader sets 100.0f. The AI step `0x00413200` crashes the bike when the impact exceeds it (`fcomp` at `0x00413f3a`), and nothing else reads it. |
| `KrustyBike::field_0x15d8` | `aiSkill` | +0x15d8 | 3 | Write-only. Holds the loader argument above. |
| `KbRacer::field_0xa8` | `tagFollowedRacer` | +0xa8 | 2 | `KbGame::tagEvent` is TrackGame+0x568, a `TrackGameViewOwner`, whose +0xa8 is `followedRacer`. `KbRacer` also views the race camera, whose +0x3b4 is `followedRacer`. |
| `KbNetDelta::field_0x0e`, `field_0x12` | `motionFlags`, `poseBytes` | +0x0e, +0x12 | 2 | `KbBikeDeltaMessage` (message 13) puts the motion/crash/flag bits at +0x0e..+0x11 and the pose bytes at +0x12..+0x15. |
| `KbNetState::field_0x50`, `field_0x48` | `motionFlags`, `poseBytes` | +0x50, +0x48 | 2 | `KbBikeMessage` (message 1) layout. `ApplyStateDelta` copies the delta's two ints into them. |
| `KbNetPacket::field_0x4`, `field_0x8` | `request`, `followedRacerId` | +0x4, +0x8 | 2 | `SendFollowedRacer` stores its `request` flag and the racer's netId. BikeRace.h names +0x8 `followedRacerId`. |
| `KbBikeMessage::field_0x02` | `elapsedMs` | +0x02 | 2 | `SendFullState` stores `(short)time - (short)state->time`. |
| `KbTrackEntry::field_0x0`, `field_0x28` | `currentDevice`, `throttleCode` | +0x00, +0x28 | 2 | TrackGame+0x33fc is `UnknownTrackGameObject33fc` (`currentDevice`, then `assignments[8][14]`). +0x28 of the device row is `assignments[d][4].code`, and DeviceSetup.cpp binds row 4 to `throttleBinding`. |
| `D3DIMSoultreeCharacter::chr_field_0x10`, `KbA5C4::field_0x10` | `motionTime` | +0x10 | 2 | The motion clock: `AdvanceMotion` adds dt to it and `BlendToMotion` copies it. SceneManager.h's Character view already calls +0x10 `motionTime`. |
| `KbBikeSetup::field_0x8` | `weight` | +0x08 | 2 | The 0x5c-byte record has the `UnknownOptGarageSettings` layout (OptionProcs.h, TrackGame+0x1550): KrustyUI "Weight". The loader passes it as `LoadBike`'s `weight`. |
| `KbBikeSetup::field_0xc`..`field_0x20` | `frontComp`, `frontDecomp`, `rearComp`, `rearDecomp`, `frontDamp`, `rearDamp` | +0x0c..+0x20 | 2 | Garage `suspension[0..5]`, bound to the sliders "SldFrontComp" .. "SldRearDamp" (OptionProcs.cpp `0x004b3e70`). |
| `KbBikeSetup::setupName` (`char[0x2c]`) | `eqBands` (`int[11]`) | +0x24 | 2 | Garage `eqBands` ("SldEQ1..11"), passed by address as `LoadBike`'s `torqueTable`. Same size. |
| `KbBikeSetup::field_0x50`, `field_0x54`, `field_0x58` | `firstBand`, `lastBand`, `bandStep` | +0x50..+0x58 | 2 | Garage `firstBand`/`lastBand` ("RPMUpperLimit")/`bandStep`, which are `LoadBike`'s `rpmLow`/`rpmHigh`/`rpmStep`. |

Left as placeholders in wave 2:

- KrustyBike +0x794, +0x798, +0x15cc, +0x1534 and +0x15e5: a retail displacement scan finds only stores, so nothing shows what they mean. +0x810 is set together with `aiTricksEnabled`, and the scan finds only those stores.
- `KbChild::field_0x4`, `field_0xa4`: their role is unclear.
- `KbGame::field_0x2d74`: a dead compare in `KrustyBike::Load`.
- `Scene::UnknownFunction4de580`, `UnknownFunction464e80`/`464e90` views and `BaseQuarryEvent::UnknownVirtualSlot34`: they share tiny `ret`/`ret N` bodies with named methods. A shared address does not prove the same method.
- `UnknownQuarryOverlayHooks::UnknownFunction51d730` (`ChatOverlay::CollectRacers`): it stays address-named because VisualCue's `CollectRacers` has the same view signature (docs/TRACKOVERLAY.md).
- Tire `field_0x` members: the constructor arguments are literals in `Bike::LoadBike`, not parameter-file keys, so there is no loader-key evidence.

## Wave 3

Wave 3 names types: the most-used `Unknown*` classes and structs. A type name
changes the mangled name of every method and of every function that takes the
type, so the bindings, calibration cases and fixture keys were updated with
it. Every affected translation unit (each `.cpp` under `src/`, `samples/` and
`tests/fixtures/` that includes a changed file) was compiled with VC6 from the
base commit and from the renamed tree, from the tree root with relative paths
so that `__FILE__` is the same. With sections matched by name and COMDAT
symbol, all non-debug section bytes, relocations and symbol values compare
equal once the old names are mapped to the new ones. In some units VC6 emits
the COMDAT sections (RTTI records, vtables) or the symbol table in another
order after a rename; their contents do not change.

A view type that mirrors a named class keeps its placeholder: merging views is
a type change, not a rename. A unit's file name names the unit, not the class
in it, so a name taken from a `__FILE__` path is tier 2 at most.

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `UnknownTextureStream` | `FileStream` | 2 | The 0x134-byte stream at `0x00460d10..0x00461d57` (src/krusty2/FileStream.cpp, [FILESTREAM](FILESTREAM.md)). `Open` calls `fopen`; `Read`, `Write` and `Seek` go through `fread`, `fwrite` and `fseek`; `GetFileTimes` calls `_fstat`. Archive slices and "FAOE"-encoded files are read through the same object. It loads textures, scenes, terrain, motions, sounds and parameter files, not only textures. No RTTI or `__FILE__` names it, so the name is descriptive. The `UnknownParameterStream` and `CollisionFileStream` typedefs still alias it. |
| `UnknownResourceManager` | `ResourceManager` | 2 | The `__FILE__` literal `D:\aardvark\VC\krusty2\ResourceManager.cpp` (`0x00572b64`) is used by the class's own destructor (`0x004e8ea0`, at `0x004e8ee1`/`0x004e8f1d`) and by `AddArchive`, `AddLooseFile` and `AddObject`. The unit (`0x004e8d30..0x004e9960`) holds the constructor, the destructor and every method, and its static initializer builds the global at `0x00689c78`. The class keeps `ResourceItem`s (RTTI) and opens "RS2" archives ([RESOURCEMANAGER](RESOURCEMANAGER.md)). The alias header `UnknownResourceManager.h`, which only holds the `UnknownResourceEntry` typedef of `ResourceItem`, is now `ResourceEntry.h`. |
| `UnknownParameterBlock` | `ParameterBlock` | 2 | The 0x5c4-byte INI reader of `D:\aardvark\VC\krusty2\Parameterblocks.cpp` (`0x004b6f30..0x004b8465`, [PARAMETERBLOCKS](PARAMETERBLOCKS.md)). Its destructor (`0x004b7190`) and section loaders push that `__FILE__` literal (`0x0056f808`), and every method lies in the unit. The partial declaration in `SoultreeObject.h` is the same class (same mangled names) and was renamed with it. |
| `UnknownVcr` | `VCR` | 2 | The nonpolymorphic 0x101c-byte ring of `D:\aardvark\VC\krusty2\VCR.cpp` (literal `0x00575848`): its constructor (`0x00524110`) and destructor (`0x005241b0`) push the literal, and the unit holds every method up to `0x00524a30` ([VCR](VCR.md)). The name follows the unit; no RTTI names the class. |
| `UnknownVcrSlot`, `UnknownVcrBlock` | `VCRSlot`, `VCRPositionBlock` | 2 | The ring's 16-byte slot (`VCR` +0x0000, 256 of them) and the chained 0x804-byte block of (file position, time) pairs (`VCR` +0x100c). |
| `UnknownVcrFile` | `VCRFile` | 2 | The nonpolymorphic 0x248-byte recording file of `D:\aardvark\VC\krusty2\VCRfile.cpp` (literal `0x00575868`): its constructor (`0x00524a50`) and destructor (`0x00524b10`) push the literal, and the unit holds every method up to `0x005254a0`. The name follows the unit. |
| `UnknownVcrFileBlock`, `UnknownVcrFileEntry` | `VCRFileBlock`, `VCRFileEntry` | 2 | `VCRFile`'s 0x19000-byte in-memory data block (+0x234) and its per-handle entry (+0x004). |
| `UnknownTgaFile` | `TgaFile` | 2 | The struct the `D:\aardvark\VC\krusty2\Tgafile.cpp` readers fill and the writers emit ([TGAFILE](TGAFILE.md)). Its first 0x12 bytes are the TGA header fields in file order (ID length, colour-map type, image type, colour-map spec, origin, size, depth, descriptor), unpacked. `ReadTgaHeader` (`0x00511b40`) allocates it under the Tgafile.cpp literal (`0x00511b54`) and `FreeFile` (`0x00512dd0`) frees it. |
| `UnknownGuid` | `Guid` | 2 | The 16-byte Win32 GUID layout (`Data1`, `Data2`, `Data3`, `Data4[8]`) in `Guid.h`. The DirectX, DirectInput, DirectPlay and media IIDs/CLSIDs (PCVideoCard.cpp's GUID block, `tests/test_directx_guids.py`) and every `QueryInterface` argument use it. The SDK `GUID` (`struct _GUID`) would change every mangled name, so the project keeps its own struct. The media-control fixture's `Guid()` helper became `GuidIndex()` to free the name; that fixture's objects differ only in that symbol. |
| `UnknownSurfaceInterface` | `DirectDrawSurface` | 2 | The COM surface interface. Every decoded slot index and argument count lines up with the IDirectDrawSurface4/7 vtable (Blt 5, BltFast 7, Flip 11, GetAttachedSurface 12, Lock 25, Unlock 32; `RenderInterfaces.h`). It is obtained both as IDirectDrawSurface7 (PCRenderTarget) and through `IID_IDirectDrawSurface4` (MediaControl, `0x005560f0`). The two share these slots, so the name carries no version. The VC98 headers stop at DirectX 5 and cannot supply it. |
| `UnknownSurfaceDesc` | `DDSurfaceDesc2` | 2 | The 0x7c-byte DDSURFACEDESC2 layout: size, flags, height, width, pitch, the back-buffer and mip/refresh unions, `lpSurface` at +0x24, the pixel format at +0x48, the caps at +0x68 and the texture stage at +0x78. `CreateSurface`, `Lock`, `GetSurfaceDesc` and `EnumDisplayModes` fill or read it. |
| `UnknownSurfaceCaps` | `DDSCaps2` | 2 | The 16-byte DDSCAPS2 layout (four caps words), passed to `GetCaps` and `GetAttachedSurface` (surface slots 14 and 12). |
| `UnknownPixelFormat` | `DDPixelFormat` | 2 | The 0x20-byte DDPIXELFORMAT layout (size, flags, FourCC, bit count, four masks), at `DDSurfaceDesc2` +0x48 and filled by surface slot 21 `GetPixelFormat` and the device's `EnumTextureFormats` callback. |
| `UnknownPixel32`, `UnknownPixel24` | `RgbaPixel`, `RgbPixel` | 2 | The 4-byte RGBA (format 0x22b8) and 3-byte RGB (format 0x378) pixels, red first in memory. Pixtrans.cpp takes them by value and Tgafile.cpp swaps red and blue on load. |
| `UnknownDialogEvent` | `DialogEvent` | 2 | The one argument of every dialog's message procedure (UIDialog vtable slot 29, `ret 4`; `DialogProc.h`): notification code, control name, kind, dialog, GUI, sending control, parameter, key and a handled flag. `UIDialog::NotifyParent` builds kind 9. |
| `UnknownDialogEventKind` | `DialogEventKind` | 2 | The enum of `DialogEvent` +0x08 kinds, in `DialogEventKind.h`, which already carried the name. |
| `UnknownInputEntry` | `InputButtonState` | 2 | The 20-byte per-key and per-button state in the `keyStates`/`buttonStates` arrays at KeyboardDevice+0x260 and MouseDevice+0x260: a state and four times. The constructors stamp the times with `ReadClock` (`0x004bfa80`), and the PC keyboard and joystick devices copy them into the caller's entry. |
| `UnknownControlEvent` | `ControlEvent` | 2 | The 20-byte input event (control, device kind, device, pressed, modifiers). `ControlInterface` (RTTI) queues it with `QueueEvent` (`0x0043cea0`) into `events[160]` and hands it out in `DispatchInput` (`0x0043cf00`). `TestInputEvent` (`0x0043caa0`) tests one. |
| `UnknownControlBinding` | `ControlBinding` | 2 | The 0x3c-byte binding of a control to an input device (owner device, binding id, axis or keys, value range, dead zone; `0x0043cc40..0x0043cde0`). The joystick lists at JoystickDevice+0x4fc hold them, and `Unbind` makes the owner device drop the id. |
| `UnknownControlMapping` | `ControlMapping` | 2 | The table at ControlInterface+0xcbc: the key, the joystick button per joystick and the mouse button of each of 50 controls. Its constructor and `Set*`/`Get*` methods are at `0x0043cae0..0x0043cc10`. |
| `UnknownMessage` | `TextQueueMessage` | 2 | The 0x8c-byte text line (text, show time, elapsed time, next) queued on `TextQueueOverlay` (RTTI). Callers build one on the stack (constructor `0x0051b200`), and the overlay keeps heap copies (copy constructor `0x0051b250`) in the list at +0x50. |
| `UnknownTextureMapList` | `TextureMapList` | 2 | The intrusive list of `TextureMap`s (RTTI) through their +0x08/+0x0c links, with a cursor and a count. Its methods (`0x00510a50..0x00510b70`) lie among TextureMapManager.cpp's code. |
| `UnknownParser`, `UnknownParserList`, `UnknownParserNode` | `Parser`, `ParserList`, `ParserNode` | 2 | Unit name: the literal `__FILE__` "D:\aardvark\VC\krusty2\Parser.cpp" (`0x0056f864`) is referenced inside `0x004b8510` (the list append), so the code `0x004b8470..0x004b89d0` is Parser.cpp. The parser reads `<Tag>value</Tag>` pairs (`0x004b87f0`) into a singly linked list (head at parser +0x04) of 0x404-byte tag/value nodes linked at +0x400. |

Left as placeholders in wave 3:

- Views of named classes: `UnknownTexturePalette` (`ColorMapper`, Quantize.h),
  `UnknownGuiControl` (`UIControl` as GUIUser and ToolTip see it),
  `UnknownQuarryRace` (`BikeRace` as the quarry loader sees it), and the bringup
  views `UnknownBikeRaceModel`, `UnknownBikeRaceRacer`, `UnknownEventRacer` and
  `UnknownKrustyBikeView` (RaceView.h and EventManager.h types). Naming them
  means merging them into the canonical class, which is a type change.
- `UnknownOverlayRect`, `UnknownMakeOverlayRect` and `UnknownTrackOverlayRect`:
  a RECT-shaped left/top/right/bottom quad, but nothing ties it to an API call,
  and `OverlayRect.h` is a repository file name, not a retail one.
- `UnknownTextureFormatChoice`: only a forward declaration and a pointer use.
- `UnknownParameterStream` stays a typedef of `FileStream`. Removing it moves
  lines, so it waits for a pass that checks the `__LINE__` users.

## Wave 4

Wave 4 names virtual slots of views and the COM interface types. The proof is
the one wave 3 used: every affected translation unit was compiled with VC6
from the base commit and from the renamed tree, and the objects compare equal
once the old names are mapped to the new ones (IDENTICAL, NAME-ONLY, or
NAME-ONLY-COMDAT-ORDER where VC6 emits the RTTI COMDATs in another order).

### View slots

A view is a stand-in declaration of a class that a caller reaches through a
pointer; its padding slots exist only to number the one slot it calls. Where
the object behind the view is established (RTTI, a vptr write, the
constructor that builds it, or a retail VA already bound to a named method),
slot N takes the canonical class's slot-N name. Every view is a single
primary vtable at object_offset 0, and the canonical names are those of the
class's own header. A slot that is itself a placeholder in the canonical
class (GameObject 9 and 19, Game 12, SoultreePhysicsBaseObject 26 and 27)
and every destructor slot keep their placeholder. Only the names change; the
views stay separate types (merging them is a type change).

| Old name | New name | Class / slot / object_offset | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `UnknownTrackRecordListBox::UnknownVirtualSlotN` (TrackRecordDlg.h) | UIListBox's names for slots 1-65 (63 slots, e.g. 1 `AddRef`, 65 `SetSelectedRow`) | `UnknownTrackRecordListBox` primary vtable (object_offset 0) as `UIListBox` | 2 | slot 66 is UIListBox::ReportClick; only UIListBox/UIDDLListBox have a slot 66 |
| `TireVehicle::UnknownVirtualSlotN` (Tire.h) | Vehicle's names for slots 0-47 (46 slots, e.g. 0 `UpdateMass`, 47 `GetDriveShareScale`) | `TireVehicle` primary vtable (object_offset 0) as `Vehicle` | 2 | Vehicle.cpp passes this to 0x00513f90; slot 47 is Vehicle's pure GetDriveShareScale |
| `KbGame::UnknownVirtualSlotN` (KrustyBikeTypes.h) | Game's names for slots 1-20 (19 slots, e.g. 1 `Startup`, 20 `GetRegistryInt`) | `KbGame` primary vtable (object_offset 0) as `Game` | 2 | slot 20 takes (setting name, default) like Game::GetRegistryInt |
| `KbPad::UnknownVirtualSlotN` (KrustyBikeTypes.h) | JoystickDevice's names for slots 0-12 (12 slots, e.g. 0 `RemoveBindings`, 12 `StartEffect`) | `KbPad` primary vtable (object_offset 0) as `JoystickDevice` | 2 | ControlInterface activeJoystick (+0x0c); force-feedback slots 6/7/11/12 |
| `VehicleValueSource::UnknownVirtualSlotN` (Vehicle.h) | JoystickDevice's names for slots 0-16 (16 slots, e.g. 0 `RemoveBindings`, 16 `ResetForceFeedback`) | `VehicleValueSource` primary vtable (object_offset 0) as `JoystickDevice` | 2 | ControlInterface activeJoystick (+0x0c) |
| `VehicleKeyTable::UnknownVirtualSlotN` (Vehicle.h) | 0 `RemoveBindings`, 2 `CreateDevice`, 3 `DetectSubtype`, 4 `IsControlDown`, 5 `IsButtonDown` | `VehicleKeyTable` primary vtable (object_offset 0) as `KeyboardDevice` | 2 | ControlInterface keyboard (+0x34) |
| `VehicleInputMap::UnknownVirtualSlotN` (Vehicle.h) | 1 `CreateDevices`, 2 `IsControlDown`, 3 `IsDeviceButtonDown` | `VehicleInputMap` primary vtable (object_offset 0) as `ControlInterface` | 2 | Vehicle+0x468 is the ControlInterface |
| `VehicleSparkEmitter::UnknownVirtualSlotN` (Vehicle.h) | SparkParticleEmitter's names for slots 1-26 (24 slots, e.g. 1 `AddRef`, 26 `MarkPendingRelease`) | `VehicleSparkEmitter` primary vtable (object_offset 0) as `SparkParticleEmitter` | 2 | SparkParticleEmitter (vtable 0x00555c1c, ctor 0x004b9830) |
| `BikeParticleEmitterView::UnknownVirtualSlotN` (Bike.h) | DustParticleEmitter's names for slots 1-26 (24 slots, e.g. 1 `AddRef`, 26 `MarkPendingRelease`) | `BikeParticleEmitterView` primary vtable (object_offset 0) as `DustParticleEmitter` | 2 | Dust/DirtChunk/Steam particle emitters (ParticleEmitters.h, GameObject slots) |
| `UnknownEcoCamera::UnknownVirtualSlotN` (EcoSystem.h) | Camera's names for slots 1-26 (24 slots, e.g. 1 `AddRef`, 26 `MarkPendingRelease`) | `UnknownEcoCamera` primary vtable (object_offset 0) as `Camera` | 2 | Camera at renderContext+0x08; slots 27-32 already Camera's |
| `UnknownEcoTrackGame::UnknownVirtualSlotN` (EcoSystem.h) | Game's names for slots 1-19 (18 slots, e.g. 1 `Startup`, 19 `SwitchDisplayMode`) | `UnknownEcoTrackGame` primary vtable (object_offset 0) as `Game` | 2 | slots 20-22 already Game's GetRegistryInt/Float/Flag |
| `UnknownKeyboardBoolView::UnknownVirtualSlotN` (ControlInterface.h) | 0 `RemoveBindings`, 2 `CreateDevice`, 3 `DetectSubtype`, 4 `IsControlDown`, 5 `IsButtonDown` | `UnknownKeyboardBoolView` primary vtable (object_offset 0) as `KeyboardDevice` | 2 | ControlInterface keyboard (+0x34); slot 5 IsButtonDown(DIK code) |
| `UnknownJoystickBoolView::UnknownVirtualSlotN` (FollowCamera.h) | 0 `RemoveBindings`, 2 `IsButtonDown`, 3 `GetPovAngle`, 4 `GetPovDirection` | `UnknownJoystickBoolView` primary vtable (object_offset 0) as `JoystickDevice` | 2 | ControlInterface activeJoystick (+0x0c); slot 4 (index, *x, *y) = GetPovDirection |
| `UnknownPodiumArcade::UnknownVirtualSlotN` (Group1_PodiumScene.cpp) | 1 `AddRef`, 2 `Release`, 3 `GetRefCount`, 4 `Disable`, 5 `Enable` | `UnknownPodiumArcade` primary vtable (object_offset 0) as `GameObject` | 2 | ArcadeObject : GameObject (RTTI) |
| `UnknownPodiumArcade::UnknownVirtualSlotN` (EventManagerNearMisses.cpp) | 1 `AddRef`, 2 `Release`, 3 `GetRefCount`, 4 `Disable`, 5 `Enable` | `UnknownPodiumArcade` primary vtable (object_offset 0) as `GameObject` | 2 | ArcadeObject : GameObject (RTTI) |
| `UnknownGuiControl::UnknownVirtualSlotN` (GUIManager.h) | UIControl's names for slots 27-33 (7 slots, e.g. 27 `AdvanceImages`, 33 `KillFocus`) | `UnknownGuiControl` primary vtable (object_offset 0) as `UIControl` | 2 | dialog control; 31 int (focus), 32/33 take a control like EnterHover/LeaveHover/KillFocus |
| `ParticleTexture::UnknownVirtualSlotN` (ParticleManager.h) | 4 `CreateSurface`, 5 `LoadSurface`, 6 `Clone`, 7 `IsResident`, 8 `CreateTextureSurface` | `ParticleTexture` primary vtable (object_offset 0) as `TextureMap` | 2 | TextureMap returned by 0x0050a590 |
| `ShadowCameraProxy::UnknownVirtualSlotN` (ProjectedShadow.h) | 27 `TakeScreenshot`, 28 `UpdateMatrices`, 29 `LookAt` | `ShadowCameraProxy` primary vtable (object_offset 0) as `Camera` | 2 | ShadowCamera ctor 0x004da520 (ShadowCamera : PCCamera : Camera) |
| `VisibilityView::UnknownVirtualSlotN` (VisibilityQuadTree.h) | RenderTarget's names for slots 1-6 (6 slots, e.g. 1 `BeginScene`, 6 `GetTextureStageState`) | `VisibilityView` primary vtable (object_offset 0) as `RenderTarget` | 2 | renderer at camera+0x18; slot 7 SetTextureStageState |
| `VisibilityRenderer::UnknownVirtualSlotN` (VisibilityQuadTree.h) | RenderTarget's names for slots 1-15 (15 slots, e.g. 1 `BeginScene`, 15 `DrawIndexedPrimitive`) | `VisibilityRenderer` primary vtable (object_offset 0) as `RenderTarget` | 2 | renderer at camera+0x18; slot 16 draws a primitive |
| `GridRenderDevice::UnknownVirtualSlotN` (Griddraw.h) | RenderTarget's names for slots 1-15 (15 slots, e.g. 1 `BeginScene`, 15 `DrawIndexedPrimitive`) | `GridRenderDevice` primary vtable (object_offset 0) as `RenderTarget` | 2 | renderer at Terrain+0x18; slots 7/8/15 match RenderTarget |
| `CollisionDebugDevice::UnknownVirtualSlotN` (CollisionObject.cpp) | RenderTarget's names for slots 1-10 (10 slots, e.g. 1 `BeginScene`, 10 `SetTextureBlend`) | `CollisionDebugDevice` primary vtable (object_offset 0) as `RenderTarget` | 2 | renderer at renderContext; slots 7/8/10 match RenderTarget |
| `UnknownScenePhysicsBody::UnknownVirtualSlotN` (SceneManager.cpp) | SoultreePhysicsObject's names for slots 0-40 (39 slots, e.g. 0 `UpdateMass`, 40 `LoadPhysicsModel`) | `UnknownScenePhysicsBody` primary vtable (object_offset 0) as `SoultreePhysicsObject` | 2 | ctor 0x005037c0 writes the SoultreePhysicsObject vtables (object_offset 0) |
| `UnknownTrackGameObject56cItem::UnknownVirtualSlotN` (TrackGame.h) | UIDialog's names for slots 1-26 (24 slots, e.g. 1 `AddRef`, 26 `MarkPendingRelease`) | `UnknownTrackGameObject56cItem` primary vtable (object_offset 0) as `UIDialog` | 2 | its EndDialog is UIDialog::EndDialog 0x0046ff30 |
| `UIStatic::UnknownVirtualSlotN` (CompilerShapeProbe.cpp) | 30 `IsInteractive` | `UIStatic` primary vtable (object_offset 0) as `UIControl` | 2 | same retail VA 0x00478fe0 as UIStatic::IsInteractive (GameUi.h) |
| `UIMultiState::UnknownVirtualSlotN` (CompilerShapeProbe.cpp) | 34 `GetControlText`, 35 `GetTextLength`, 36 `GetTextLines`, 37 `GetTextExtent` | `UIMultiState` primary vtable (object_offset 0) as `UIControl` | 2 | same retail VAs 0x00478260..0x004782c0 as UIMultiState slots 34-37 (GameUi.h) |
| `ParticleDirect3D::UnknownVirtualSlotN` (ParticleManager.h) | 3 `EnumDevices`, 4 `CreateDevice` | `ParticleDirect3D` primary vtable (object_offset 0) as `IDirect3D7` | 2 | slot 5 is CreateVertexBuffer(desc, &vb, flags): only IDirect3D7 puts it at 5; its 3/4 are EnumDevices/CreateDevice |

### COM interface types

Each type is a slot-ordered view of a COM interface (`this` on the stack,
`__stdcall`). Every decoded slot index and argument count matches the
DirectX 7 / DirectShow SDK interface named, and the IID the game passes (in
`.rdata`; PCVideoCard.cpp defines retail's whole GUID block) or
the creating call identifies the interface. Wave 4 dropped the SDK's `I`
prefix, as `DirectDrawSurface` did, to keep SDK types out of the mangled
names and left uncalled slots as `UnknownMethodN`. Since 2026-12-08 each
interface has the SDK's name and method names
([below](#directx-interfaces-under-their-sdk-names-2026-12-08)).

| Old name | New name | Interface | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `UnknownDirectSound` | `DirectSound` | IDirectSound | 2 | Result of the `DirectSoundCreate` import (thunk `0x005330a0`); slot 3 CreateSoundBuffer(desc, &buffer, outer), 4 GetCaps (DSCAPS size 0x60), 5 DuplicateSoundBuffer, 6 SetCooperativeLevel |
| `UnknownSoundBuffer` | `DirectSoundBuffer` | IDirectSoundBuffer | 2 | Created by `DirectSound` slot 3 with a 0x24-byte DSBUFFERDESC; GetCurrentPosition 4, GetStatus 9, Lock 11 (7 arguments), Play 12, SetCurrentPosition 13, SetVolume 15, SetFrequency 17, Stop 18, Unlock 19, Restore 20 |
| `UnknownSound3DBuffer` | `DirectSound3DBuffer` | IDirectSound3DBuffer | 2 | Queried from a buffer with the bytes of IID_IDirectSound3DBuffer (`0x00556ca0`); SetAllParameters 12 through SetVelocity 20 in SDK order |
| `UnknownSoundListener` | `DirectSound3DListener` | IDirectSound3DListener | 2 | Queried from the primary buffer with IID_IDirectSound3DListener (`0x00556c90`); SetDistanceFactor 11 through CommitDeferredSettings 17 |
| `UnknownSoundNotify` | `DirectSoundNotify` | IDirectSoundNotify | 2 | Queried with IID_IDirectSoundNotify (`0x00556cd0`); slot 3 SetNotificationPositions(count, positions) |
| `UnknownPropertySet` | `KsPropertySet` | IKsPropertySet | 2 | Queried with IID_IKsPropertySet (`0x00556ce0`); Set 4 and QuerySupport 5 with the EAX listener property set (`0x00556d20`) |
| `UnknownSoundDevice` | `SoundDeviceRecord` | (not COM) | 2 | The 0xf0-byte record (GUID, 0x80-byte description, DSCAPS) that the `DirectSoundEnumerateA` callback `0x004be7b0` fills for up to four devices through `ProbeSoundDevice` (`0x004be2d0`) |
| `UnknownDirectDrawInterface` | `DirectDraw` | IDirectDraw7 | 2 | IID_IDirectDraw7 (`0x005560b0`) with the `DirectDrawCreateEx` import; CreateClipper 4, CreatePalette 5, CreateSurface 6, EnumDisplayModes 8, GetCaps 11, GetDisplayMode 12, GetGDISurface 14, SetCooperativeLevel 20, SetDisplayMode 21 (5 arguments), WaitForVerticalBlank 22, GetAvailableVidMem 23, GetDeviceIdentifier 27 |
| `UnknownDirect3DInterface` | `Direct3D` | IDirect3D7 | 2 | Queried from `DirectDraw` with IID_IDirect3D7 (`0x00556180`); CreateDevice 4 (GUID, surface, &device), EnumZBufferFormats 6 |
| `UnknownRenderInterface` | `Direct3DDevice` | IDirect3DDevice7 | 2 | Created by `Direct3D` slot 4; BeginScene 5, EndScene 6, Clear 10 (6 arguments), SetTransform 11, SetViewport 13, SetMaterial 16, SetRenderState 20, DrawPrimitive 25, DrawIndexedPrimitive 26, DrawIndexedPrimitiveVB 32, SetTexture 35, SetTextureStageState 37, Load 43 |
| `UnknownClipperInterface` | `DirectDrawClipper` | IDirectDrawClipper | 2 | Created by `DirectDraw` slot 4 CreateClipper; slot 8 SetHWnd(flags, window) |
| `UnknownPaletteInterface` | `DirectDrawPalette` | IDirectDrawPalette | 2 | Created by `DirectDraw` slot 5 CreatePalette; released through slot 2 |
| `UnknownGammaControlInterface` | `DirectDrawGammaControl` | IDirectDrawGammaControl | 2 | Queried from the primary surface with IID_IDirectDrawGammaControl (`0x00556140`); slot 4 SetGammaRamp(flags, ramp) |
| `UnknownInputInterface` | `DirectInputDevice` | IDirectInputDevice7A | 2 | Created by IDirectInput7A::CreateDeviceEx (the `DirectInputCreateEx` import with IID_IDirectInput7A `0x005569e0`; IID_IDirectInputDevice7A at `0x00556a50`); Unacquire 8 before Release, CreateEffect 18, SendForceFeedbackCommand 22 |
| `UnknownEffectInterface` | `DirectInputEffect` | IDirectInputEffect | 2 | Created by `DirectInputDevice` slot 18 CreateEffect; Start 7, Stop 8, GetEffectStatus 9 |
| `UnknownMultiMediaStreamInterface` | `AMMultiMediaStream` | IAMMultiMediaStream | 2 | Created with CLSID_AMMultiMediaStream / IID_IAMMultiMediaStream (`0x00558ec0`/`0x00558ed0`); GetMediaStream 4, GetState 6, SetState 7, GetTime 8, GetDuration 9, Seek 10, Initialize 12, AddMediaStream 15, OpenFile 16 |
| `UnknownMediaStreamInterface` | `DirectDrawMediaStream` | IDirectDrawMediaStream | 2 | Queried with IID_IDirectDrawMediaStream (`0x00558e90`); GetFormat 9, CreateSample 13 |
| `UnknownStreamSampleInterface` | `DirectDrawStreamSample` | IDirectDrawStreamSample | 2 | Created by `DirectDrawMediaStream` slot 13 CreateSample; Update 6 (4 arguments), CompletionStatus 7 |

Left as placeholders in wave 4:

- `GameObject` slots 9 (`0x00469430`) and 19 (`0x00469530`) and `Game` slot 12
  (`0x004688e0`, which returns the root object's slot 19): child-walking
  dispatchers (child flags 0x01 and 0x100) whose event is not identified by a
  literal, caller or override.
- `FollowCamera` slots 55 and 56: the base bodies test DirectInput left Alt
  and left Shift, but `KrustyBikeCamera` tests controls 0x0b and 0x0a, whose
  names are not established; slot 56 enters camera state 7. Slot 50 returns a
  point on the subject (the rider's head, or the vehicle raised by 5).
- `Vehicle` slots 52, 77, 78 and 79, `KrustyBike` slot 27 (starts the tumble
  or the animated wreck) and `SoultreePhysicsBaseObject` 26/27: roles come
  only from call sites, and the base bodies are not known well enough.
- `PhysicsBody` slots 31/32: setters of the unnamed fields +0x180 and +0x184.
- `UIDialog` slot 30 (`0x00470040`): calls the optional callback at +0xd4,
  whose role is unknown.
- Shared stubs: `ShadowReceiver`, `D3DIMSoultreeShadow` and `TerrainShadow`
  slots 27-30, `BackgroundImage` 27, `BaseQuarryEvent` 28/32/34,
  `ConnectionInfoType` 1 (`ret`), `ShadowCamera` 19, `Terrain` 19,
  `ConstraintMethodCollisionModel` 2, and `CollisionPoint`/`SoultreeContact`
  slot 1.
- Views whose object is not established: `KbSink`, `UnknownGameObjectOwnerPart`,
  `UnknownFollowedRacerSlots` and the vbase racer views (`UnknownEventRacer`,
  `UnknownVisualCueRacer`, `UnknownBikeRaceView6c`, `UnknownSceneObject`),
  `VehicleTicker`, `BikeBodyObj` and the quadtree-head views.
  `UnknownBikeRaceCharacter` is a `D3DIMSoultreeCharacter`, whose own slots are
  still placeholders (`CharacterVirtualSlotN`), and `VehicleContactPoint` is a
  `CollisionPoint`, whose slot 1 is a placeholder.
- `UnknownSceneBuffer`: not an interface, only a count and an array of
  `UnknownSceneCaster` at Scene+0xb8.

## Wave 5

Wave 5 names fields of the race and network views and two DirectSound
structures. The 99 affected translation units (`src/`, `samples/` and
`tests/fixtures/`) were compiled with VC6 from the base commit and from the
renamed tree in the same directory: 95 are NAME-ONLY and 4 (`DlgProcs.cpp`,
`DlgProcsNearMisses.cpp`, `Group4_DlgMain.cpp`, `Group6_BikeRaceCreate.cpp`)
are NAME-ONLY-COMDAT-ORDER. Every non-debug section, relocation and symbol
value is equal.

`SendRaw` (`0x004ad280`) stores the type byte at +0x00 of every message it
sends, and the sequence at +0x02 when the type has bit 0x80. `NetMessage::Set`
(`0x004aacc0`) hands the receiver the same bytes. Its type is the first byte,
or the whole first dword when the sender is 0 (a DirectPlay system message).
No `Send` call in the retail image passes type 5, so message 5 is a system
message.

| class | offset | old | new | tier | evidence |
| --- | --- | --- | --- | --- | --- |
| `UnknownKrustyVcrRecord` | +0x04 | `field_0x04` | `points` | 2 | Same 8-byte grid entry as `UnknownTrackGameModeEntry` (`KrustyVCR::gridEntries` copies race settings +0x14c), whose +0x04 is `points`. |
| `UnknownBikeRaceNetPlayer` | +0x04 | `field_0x04` | `points` | 2 | View of the same grid entry (TrackGame+0x2ebc). |
| `UnknownBikeRaceNetState` | +0x00 | `field_0x00` | `type` | 2 | Message 1: `SendRaw` writes the type byte. |
| `UnknownBikeRaceNetState` | +0x01 | `field_0x01` | `finishPosition` | 2 | The sender's message 1 layout (`KbBikeMessage::finishPosition`). |
| `UnknownBikeRaceNetScore` | +0x00 | `field_0x00` | `type` | 2 | Message 10, as `KbBikePing`. |
| `UnknownBikeRaceNetStamp` | +0x00 | `field_0x00` | `header` | 2 | Messages 0x84/0x85: type byte and sequence (`SelectGamePicProcs` convention). |
| `UnknownBikeRaceVcrFollow` | +0x00 | `field_0x00` | `header` | 2 | Message 0x87, sent by `0x004a9d20`. |
| `UnknownBikeRaceVcrFollow` | +0x04 | `field_0x04` | `request` | 2 | `KbNetPacket::request`: `SendFollowedRacer` sends 0x13 or 0x87 with this layout; `0x004a9d20` stores 0. |
| `KbNetPacket` | +0x00 | `field_0x0` | `header` | 2 | Messages 0x13/0x87 (`SendFollowedRacer` `0x004925a0`). |
| `KbBikeMessage` | +0x00 | `field_0x00` | `type` | 2 | Message 1 (`0x004928e8` sends it). |
| `KbBikePing` | +0x00 | `field_0x00` | `type` | 2 | Message 10. |
| `KbBikeDeltaMessage` | +0x00 | `field_0x00` | `type` | 2 | Message 13. |
| `KbNetDelta` | +0x00 | `field_0x00` | `type` | 2 | Received message 13; `BikeRace` passes the message itself to `ApplyStateDelta`. |
| `KbTrack` | +0xac | `field_0xac` | `gateCount` | 2 | Modulus of the lap gates (`nextLapGate = (lapGate + 1) % gateCount`). `UnknownRadarGateOwner` and `UnknownBikeRaceNodeOwner` name +0xac `gateCount`. Merged into `TrackGame` (bajaEnduroEvent is a `TrackGameViewOwner`; KbGame, KbMode and KbTrack retired). |
| `UnknownChatMessage` (TrackOverlay.h) | +0x00 | `field_0x00` | `header` | 2 | Message 0x85 (`0x0051db4b`), as `SelectGamePicProcs`' `UnknownChatMessage`. |
| `UnknownLoadFailedMessage` | +0x00 | `field_0x00` | `header` | 2 | Message 0xcc (`LoadingDlg::Tick`). |
| `UnknownPlayerStateMessage` | +0x00 | `field_0x00` | `type` | 2 | Message 2 (`0x004f5703`). |
| `UnknownQuarryLeaveMessage` | +0x00 | `field_0x00` | `type` | 2 | Message 5 is a system message, so the first dword is its type. |
| `UnknownPlayerLeftMessage` (SelectGamePicProcs.cpp) | +0x00 | `header` | `type` | 2 | Correction: the same message 5, which `SendRaw` never writes. |
| `UnknownQuarryQuadTreeNode` (two views) | +0x04, +0x06, +0x08 | `int field_0x04`, `int field_0x08` | `queryStamp`, `sortKey`, `objectTypeId` | 2 | The `CollisionObject` base (`QuadTreeObject` in CollisionObject.h); the derived view's methods are `CollisionObject`'s. Merged into `CollisionObject` in wave 8. |
| `UnknownSoundCaps` | (type) | `UnknownSoundCaps` | `DirectSoundCaps` | 2 | `GetCaps` is passed size 0x60. The 24 dwords are DSCAPS in order. |
| `UnknownSoundBufferDesc` | (type) | `UnknownSoundBufferDesc` | `DirectSoundBufferDesc` | 2 | Size 0x24: the DirectX 7 DSBUFFERDESC fields in order. |

Left as placeholders in wave 5:

- `UnknownWaveFormat`: its `sizeof` is 20, while the SDK's packed WAVEFORMATEX
  is 18, so it is not the SDK layout.
- `TrackGameViewOwner::field_0xac`: one struct stands in for three owners.
  +0xac is a gate count in two of them, and the tag owner stores 5.0f there
  (`0x004a9f01`).
- `TrackGameMode::field_0xa20` (and `UnknownTrackGameModeOptionsA20::field_0x00`,
  `UnknownOptSoundSettings::field_0x00`):
  - EventManager `0x0045e7b6` calls `StopCDAudio` (`0x00521a40`) when it is 0.
  - `ResetSoundOptions` (`0x005227d0`) clears it.
  - No dialog control or INI key is bound to it, so "CD music on" is only tier 3
    (Wave 20 names it `cdAudioOn` at that tier).
- `TrackGameMode` fields:
  - +0x6a4 and +0x1bdc are only written.
  - +0x25e8 is only created and destroyed.
  - +0xa2c, +0xa44, +0xa58 and +0xa60 are never addressed; only bulk copies touch them.
- `UnknownTrackGameViewOwnerDc::field_0x10a`: `0x004a9ef0` clears it on the tag
  ball. It may be the `SoultreePhysicsBaseObject` asleep flag, but the class
  is not established.
- `UnknownBikeRaceColliderBase` (+0x04/+0x08): its shape is a `CollisionObject`
  base, but the object (30SecMan +0x210) is not established as one.
- Ghost records (`UnknownBikeRaceGhostRecord::field_0x00`,
  `UnknownBikeRaceGhostDelta::field_0x00`): replay kinds 0x11/0x10 are not
  network messages, so the `SendRaw` evidence does not apply.
- `KbNetState::field_0x00` is a decoded state, not a message.
- `UnknownQuarryLeaveMessage::field_0x04` and
  `UnknownPlayerLeftMessage::field_0x04`: the SDK's DPMSG_DESTROYPLAYERORGROUP
  puts dwPlayerType there. That is external context only.
- `UIDialog` +0x180/+0x184/+0x188: loader `0x0046a920` fills them from
  section lookups whose defaults are the `MouseAnim`, `FXAnimIn` and
  `FXAnimOut` buffers. The buffer flow is not proven.
- `UIEditBox` +0x1f4/+0x1f8: no access in the edit box methods.
- `UIControl` +0x1c8: the writers found (`0x00467990`, `0x004685d0`) use
  offsets beyond `UIControl`, so they belong to another class.
- `DebugSocket::field_0x08`: the constructor sets it to 1000, and nothing reads it.
- Padding (`UnknownZone*::field_0x03`, the quarry camera's +0x393) and the
  padding arrays in RaceView.h and Krusty3DObjects.h.

## Wave 6

Wave 6 names the `Tire` members by physics role, the `CollisionPoint` fields
that `Tire` and `SoulTreePhysics.cpp` use, and parameters whose callee already
names them. The 70 affected translation units (`src/`, the bring-up units and
`tests/fixtures/`) were compiled with VC6 from the base commit and from the
renamed tree in the same directory. All 70 are IDENTICAL: the renamed members,
parameters and locals appear only in debug sections. The 71st unit
(`tests/fixtures/bvh_vector_compare.cpp`) needs a header that its test
generates; the suite builds it. No line moved, so `__LINE__` values are
unchanged.

The constructor arguments come from `Bike::LoadBike` and the `VehicleWheel`
view (the same constructor, `0x00512f10`). The `aN` numbers follow that
constructor's argument order. `VehicleWheel` (Vehicle.h) and `BikeWheel`
(Bike.h) are views of `Tire`. `TireVehicle` is a view of `Vehicle` at offset 0,
and `SoultreeContact` is a view of `CollisionPoint`.

| class | offset or param | old | new | tier | evidence |
| --- | --- | --- | --- | --- | --- |
| `Tire` | +0x1d8 | `field_0x1d8` | `driveTorqueScale` | 2 | Constructor argument a11 (Bike passes 0.5/1.0). ApplyDrive `0x00514170` adds `cross(relativePosition, push) * it` to the torque. |
| `Tire` | +0x1dc | `field_0x1dc` | `levelRiseRate` | 2 | Constructor argument a12. Vehicle `0x00529280`: `rampLevel += stepTime * it`, clamped. |
| `Tire` | +0x1e0 | `field_0x1e0` | `levelFallRate` | 2 | Constructor argument a13. Vehicle `0x00529280`: `rampLevel -= stepTime * it`, clamped. |
| `Tire` | +0x20c | `wheelUpAxis` | `wheelForwardAxis` | 2 | Correction. UpdateSuspensionProbe stores the node-rotated `kVec3ZAxis`, else the caller's `savedForward` (body +0xa0). It is the `rollDirection` fallback. |
| `Tire` | +0x224 | `wheelVelocity` | `bodyPosition` | 2 | Correction. UpdateSuspensionProbe copies its position argument here. Both callers (`0x00528f65`, `0x00528fd8`) pass body +0x0c, `position`. |
| `Tire` | +0x248 | `field_0x248` | `driveForce` | 2 | Force output of the engine's `DriveForce` (Vehicle). UpdateDriveShare scales it by `driveShare`. |
| `Tire` | +0x268 | `field_0x268` | `shockEngaged` | 2 | UpdateShock sets it after a shock solve. UpdateSuspensionProbe clears it. |
| `Tire` | +0x26c | `field_0x26c` | `shockExtending` | 2 | UpdateShock copies the shock's flag (+0x54) here. |
| `Tire` | +0x280 | `field_0x280` | `driveMagnitude` | 2 | Magnitude output of `DriveForce`. UpdateDriveShare: `driveMagnitude * invMass - abs(acceleration)`. |
| `Tire` | +0x290 | `field_0x290` | `driveDistance` | 2 | UpdateRoll: `driveShareComplement * driveMagnitude * dt * driveScale`. |
| `Tire` | +0x294 | `field_0x294` | `restLoadWeight` | 2 | Same field as `VehicleWheel::restLoadWeight`. Constructor argument a14. |
| `Tire` | +0x2a0 | `field_0x2a0` | `driveStrength` | 2 | Constructor argument a10. ApplyDrive scales the push by it (`surfaceGrip * driveStrength * rampLevel`). |
| `Tire` | +0x2a8 | `field_0x2a8` | `engine` | 2 | Vehicle calls `UnknownEngineGearbox::DriveForce` on it. Bike's loader stores `engineState` there. |
| `Tire` | +0x2ac | `field_0x2ac` | `rotatingShock` | 2 | Its shock solve is RotatingShock `0x004fac60`. The destructor releases it when `inlineShock` is null. |
| `Tire` | +0x2b0 | `field_0x2b0` | `inlineShock` | 2 | Its shock solve is InlineShock `0x004fa400`. Released first by the destructor `0x004f9f80`. |
| `Tire` | +0x2b4 | `field_0x2b4` | `slipThreshold` | 2 | Constructor argument a7 (Bike passes 45.0f). UpdateDriveShare `0x00513f90` compares `slipSpeed` with it. |
| `Tire` | +0x2b8 | `field_0x2b8` | `driveShare` | 2 | UpdateDriveShare `0x00513f90` sets it; 1.0 otherwise. |
| `Tire` | +0x2bc | `field_0x2bc` | `driveShareComplement` | 2 | UpdateDriveShare: `1 - driveShare`. |
| `Tire` | ctor | `field_0x2b4_`, `field_0x2a0_`, `field_0x1d8_`, `field_0x1dc_`, `field_0x1e0_` | `slipThreshold_`, `driveStrength_`, `driveTorqueScale_`, `levelRiseRate_`, `levelFallRate_` | 2 | The fields they are stored into. Also in `VehicleWheel` (Vehicle.h). |
| `Tire` | UpdateSuspensionProbe | `velocity`, `angle`, `radiusScale`, `a5`, `a6`, `a7`, `a8` | `position`, `pitch`, `sinRoll`, `yaw`, `forward`, `up`, `node` | 2 | Callers `0x00528f65`/`0x00528fd8` pass body +0x0c, +0x4c, +0x54, +0x50, +0xa0, +0xac and +0x42c, whose `SoultreePhysicsBaseObject`/`Vehicle` names these are. `velocity` was a misreading of `position`. |
| `Tire` | UpdateContactPatch | `pos`, `axis`, `ref`, `minLength`, `outValue`, `outSign` | `center`, `angularVelocity`, `velocity`, `speed`, `outSpeed`, `outForward` | 2 | Single caller `0x00529aa7` passes `centerOfMass`, `worldAngularVelocity`, `velocity`, `linearSpeed`. |
| `TireAux` | +0x00 | `value` | `throttleFraction` | 2 | Tire+0x2a8 is the engine gearbox, and its +0x00 is `UnknownEngineGearbox::throttleFraction` (GearRatios.h). |
| `TireVehicle` | +0x24 | `field_0x24` | `invMass` | 2 | View of `SoultreePhysicsBaseObject` at offset 0. |
| `TireVehicle` | +0x60 | `field_0x60` | `savedCosPitch` | 2 | Same view. |
| `TireVehicle` | +0x70 | `field_0x70` | `acceleration` | 2 | Same view. |
| `TireVehicle` | +0xa4 | `field_0xa4` | `savedForwardY` | 2 | y of `savedForward` (+0xa0). |
| `TireVehicle` | +0x444 | `field_0x444` | `crashState` | 2 | `Vehicle::crashState`. |
| `VehicleWheel` | ApplyDrive | `force`, `torque` | `torque`, `force` | 2 | Correction: the last two names were swapped. `Tire::ApplyDrive` adds the moment to its sixth argument and the push to its seventh, and Vehicle passes `(..., worldTorque, force)`. |
| `BikeWheel` | +0x20c | `wheelUpAxis` | `wheelForwardAxis` | 2 | View of `Tire`. |
| `Bike` | LoadBike locals | `roll`, `grip`, `a12`, `a13` | `sideFrictionScale`, `driveTorqueScale`, `levelRiseRate`, `levelFallRate` | 2 | The constructor parameters they are passed to. |
| `CollisionPoint` | +0x5c | `field_0x5c` | `rotationalVelocity` | 2 | Tire `0x005135f0`: `angularVelocity x relativePosition`, where the caller passes `worldAngularVelocity`. |
| `CollisionPoint` | +0x68 | `field_0x68` | `normalLoadVector` | 2 | Vehicle `0x00527a20`: `surfaceNormal * normalLoad`. |
| `CollisionPoint` | +0xa8 | `field_0xa8` | `impactPosted` | 2 | Vehicle slot 18 sets it when it posts the contact effect (wheel +0x160), and slot 30 clears it. |
| `CollisionPoint` | +0xac | `field_0xac` | `slidePosted` | 2 | Vehicle slot 19 sets it when it posts the slide effect (`0x0052a07e`, wheel +0x164), and slot 30 clears it. |
| `CollisionPoint` | +0xb0 | `field_0xb0` | `scrapePosted` | 2 | Vehicle slot 20 sets it when it posts the scrape effect (`0x0052a33f`, wheel +0x168), and slot 30 clears it. |
| `CollisionPoint` | +0xb4 | `field_0xb4` | `contactState` | 2 | `SoultreeContact` view: slot 31 stores 0 or 1 (it keeps 2), and slot 13 reads it. Stays `float`-typed (no type changes). |
| `SoultreeContact` | +0x20 | `field_0x20` | `surfacePosition` | 2 | `CollisionPoint::surfacePosition`. Slot 18 places the contact effect there. |
| `SoultreeContact` | +0x98 | `field_0x98` | `penetration` | 2 | `CollisionPoint::penetration`. |
| `SoultreeContact` | +0xac/+0xb0 | `field_0xac`, `field_0xb0` | `slidePosted`, `scrapePosted` | 2 | As `CollisionPoint`. |
| `SoultreePhysicsBaseObject` | +0x20e | `field_0x20e` | `settledLastFrame` | 2 | Slot 21 stores `(char)settled` at the end. The type-4 Restart runs only on the rise (`settled && !settledLastFrame`). The constructor clears it. |
| `SoultreeGlobals` | +0x574 | `field_0x574` | `sceneObject` | 2 | View of `TrackGame`, whose +0x574 is `sceneObject` (TrackGame.h). |
| `SoultreePhysicsObject` | LoadPhysicsModel | `a4` | `options` | 2 | Forwarded to slot 9 (`0x0043f4b0`) as its fourth argument. |
| `D3DIMSoultreeObject` | slot 9 | `a1`..`a5` | `owner`, `name`, `lights`, `options`, `useOptions` | 2 | Names of `D3DIMSoultreeObject::LoadModel` (tier 2). Also the views in D3DIMSoultreeMotnctrl.cpp (`Load`) and CarProcedural.h (`LoadModel`, whose `carModel` is `new D3DIMSoultreeObject(1)`). |
| `CarProcedural` | Create | `a3`, `a4` | `lights`, `options` | 2 | Forwarded to `carModel->LoadModel` (slot 9) unchanged. |
| `SoultreePhysicsCharacter` | LoadPhysicsModel | `a5` | `loadInfo` | 2 | Forwarded to `D3DIMVirtualSlot11`. Bike passes its info record. |
| `Vehicle` | LoadVehicle | `a5` | `loadInfo` | 2 | Forwarded unchanged to `SoultreePhysicsCharacter::LoadPhysicsModel`. |
| (free) | SoultreeRefreshContacts | `a1` | `enabled` | 2 | The SoulTreePhysics.cpp declaration names it `int enabled`. The caller passes `ShouldRefreshContacts()`. |

Left as placeholders in wave 6:

- `Tire` +0x254, +0x2a4 and +0x298 (with the constructor parameter
  `field_0x298_`): they are only written.
- `TireContactOwner` +0x40, +0x64 and +0x224, `MovingPart` +0x00 and +0x48,
  and `CollisionObject::field_0x5c` as `Tire` uses it: no role was proven.
- `CollisionPoint` +0xb8: only the constructor writes it (1.0).
- `SoultreePhysicsBaseObject` +0x28 and `field_0x164[9]`: only the
  constructor writes them.
- `D3DIMVirtualSlot11`'s fifth argument and `CollisionCharacter`'s `a6`: they
  are stored at +0x68, and nothing shows what reads them.
- The `aN` parameters of `Scene::Load`/`ReadStaticModels` (a3 to a5) and
  `Grid` a1, and the chain `KrustyBike` a16 to `Bike` a19: no callee or
  arithmetic names them.
- `Tire::UpdateShock`'s `offset`: the caller passes a float (`linearSpeed`)
  through a pointer-typed parameter. A name would need a type change, so it
  waits.
- `aN` mentions inside comments that map argument positions (the
  `LoadPhysicsModel` grouping notes): they number the stack dwords.

## Wave 7: UI, text and front-end types

Wave 7 names the text service, the pro circuit career, the KrustyUI
records and the TrackGame objects behind the menus. Type renames change
mangled names, so the bindings, calibration cases, emulator cases and
fixture keys were updated with them. Each affected unit was compiled with
VC6 before and after (057d2c9e): every one is identical, or differs only
in the renamed symbols (some with COMDAT sections in a different order);
four test fixtures that need their own flags or generated headers fail to
compile the same way on both sides.
No line moved.

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `UnknownOverlayText` | `TextService` | 2 | The constructor `0x0050ac30` pushes the TextService.cpp `__FILE__` literal (`0x00574b30`, line 22) and `Create` `0x0050ae80` uses it at line 113. The unit holds every method, as for `VCR` and `ResourceManager` in wave 3 ([TEXTSERVICE](TEXTSERVICE.md)). |
| `UnknownOverlayVertex` | `TLVertex` | 2 | The pre-transformed, lit vertex drawn with FVF `0x1c4` (D3DTLVERTEX: x, y, z, rhw, color, specular, tu, tv). |
| `TextService` +0x10, +0x2c | `bounds`, `vertices` | 2 | The constructor stores `(x, y)-(x + width, y + height)` in the +0x10 rectangle; `LayoutText` fills and returns the +0x2c quads. |
| `Rectangle2D` +0x04, +0x10, `UnknownSet` | `topLeft`, `bottomRight`, `SetCorners` | 2 | The text blitters use +0x04 as the glyph origin and `+0x10 - +0x04` as its extent; the inline setter stores both corners. |
| `UnknownTrackGameObject3444` | `ProCircuit` | 2 | The constructor `0x004d3480` pushes the ProCircuit.cpp `__FILE__` literal (`0x005718ac`, xref `0x004d34a1`); the unit `0x004d3480..0x004d4b1f` holds only its methods ([PROCIRCUIT](PROCIRCUIT.md)). |
| `UnknownProCircuitStats`, `...Racer`, `...Track`, `...Schedule` | `ProCircuitStats`, `ProCircuitRacer`, `ProCircuitTrack`, `ProCircuitSchedule` | 2 | The career records `ProCircuit` reads from PCTables.pb/PCSched.pb and saves. |
| `UnknownSetText` (ProCircuitProcs.cpp) | `SetResourceText` | 2 | Its body is `SetTextFromResource(g_TrackGame->resourceInstance, id)`. |
| `UnknownKrustyUIModel` (SelectGamePicProcs.h) | `KrustyUIModelRecord` | 1 | One `KrustyUI::LoadBikesAndRiders` record of bikes.pb `"Manufacturer_%02d"` or riders.pb `"Rider_%02d"`. |
| `KrustyUIModelRecord` +0x40, +0x80, +0xc4 | `modelFile`, `uiModelFile`, `availability` (were `modelName`, `field_0x80`, `modelKind`) | 1 | The keys `"ModelFile"` (a rider's `"File"`), `"UIModelFile"` and `"Availability"` stored there (krustyui.cpp). |
| `UnknownKrustyUIBike` (SelectGamePicProcs.h) | `KrustyUIBikeRecord` | 1 | The `"BikeName/BikeTexture/BikeEngineSize/BikeFourStroke_%02d"` record. |
| `KrustyUIBikeRecord` +0x00 | `manufacturer` (was `model`) | 2 | Index into KrustyUI+0x48 (the manufacturers); krustyui.cpp's and QuarryStuntEvent.cpp's views already call it that. |
| `ProCircuit` +0x48 | `maxAvailability` (was `maxModelKind`) | 2 | Compared with `availability` when the racers' bikes and riders are picked (and by QuarryStuntEvent). |
| `UnknownTrackGameObject33fc` | `ControlSetup` | 3 | TrackGame+0x33fc (`controlSetup`). It loads and saves control.ctl under `"Setup"`/`"CurrentInputDevice"` and `"Controller%d"`/`"Key%d"`. No RTTI or `__FILE__` names it, so the name is descriptive ([DEVICESETUP](DEVICESETUP.md)). |
| `UnknownControlAssignment` | `ControlAssignment` | 2 | The `"%d,%d"` kind and code of one `ControlSetup` entry. |
| `UnknownTrackGameObject574` | `SceneArchiveFinder` | 3 | TrackGame+0x574 (`sceneObject`): opens the scene archive and finds files in it. The name its header (SceneArchiveFinder.h) and the collision notes already used; no RTTI or `__FILE__` names the class. |
| `UnknownEventRacerPart` | `RaceStatusNode` | 2 | The 0x54-byte node RaceStatus.cpp allocates with DebugCalloc under its `__FILE__` literal (`0x00572990`, lines 214/235/257) and frees; the unit's list helpers build, order and free it ([RACESTATUS](RACESTATUS.md)). |
| `BikeRace::UnknownFunctionCameraView` | `RaceCameraView` | 2 | Inline accessor: returns `raceCamera` as the camera view. |

Left as placeholders in wave 7:

- `TextService::field_0x08` (0.2): only the constructor writes it.
- `EventManager` +0x43c: a sweep of the unit (`0x0045b000..0x0045f800`)
  finds no access.
- `UnknownEventStanding` +0x04/+0x08: only `CompareStandings`
  (`0x0045d3d0`) compares them, and `RankRacers` never writes them.
- `GUIUser` +0xc4 and +0x1dc, `GUIManager` +0x1f8 and +0x304 (and
  `UnknownFunction4864f0`, which returns +0x1f8): the constructors clear
  them and one site reads or compares each; no writer of a value was found.
- `KrustyUI` +0x38 (OpenMenu's argument when the 0x911 track record closes;
  no writer found), +0x49c, +0x4a0, +0x4a4 (cleared on a control press),
  +0x4ac (set when leaving the menus for a race) and the +0x634 slots.
- `GameUi.h`: `UnknownGameUiListRow` +0x2c/+0x30, `UIControl` +0x1c8 and
  the edit box's +0x1f4/+0x1f8 are only cleared. The int members of the
  unions (`field_0x1ec`, `field_0x204`, `field_0x208`, `field_0x218`) are
  the views the code reads; merging them is a type change.
- Griddraw.h's terrain views (`GridGameSettings` +0x94 and the padding):
  not UI, and no role was proven.
- krustyui.cpp's `UnknownKrustyUIModelEntry`/`UnknownKrustyUIBikeEntry` and
  QuarryStuntEvent.cpp's `UnknownQuarryBikeModel`/`UnknownQuarryBikeChoice`
  were views of the two KrustyUI records (merged in wave 8).
  `ProCircuitRank`, `ProCircuitResult` and `ProCircuitSkinned` stay views.

## Wave 8: view merges

Wave 8 folds per-unit views into the class they mirror where the merge is
provably codegen-neutral. Each merge was checked with a before/after VC6
SP3 `/O2` object comparison (`work/naming/objcmp.py`, ignored) of every
unit whose include closure reaches a changed file, against 029dd2a8. It
compares all non-debug section bytes, relocations and symbols. It
normalises the `__FILE__` tree root, anonymous-namespace stamps and the
compiler's local label counters (`$T`, `$L`, `$SG`, ...), and applies an
explicit old-to-new mangled-name map to the base side. A unit passes when
it is identical, or identical apart from the mapped names and possibly
COMDAT order. Where a merge deletes a bring-up forwarder, the forwarder's
COMDAT is named with `--drop` and must be the only other difference
(NAME-ONLY+DROPPED). Negative controls: changing one float constant in
the loader (`1024.0f` to `1023.0f`) and leaving out the name map both
report DIFF. Calibration was unchanged (3058 cases, 3005/3014 strict
pairs, no per-case difference).
The whole-object pin for QuarryStuntEventLoaderNearMiss.cpp in
tests/fixtures/eco_light_objects.json hashes symbol names, so it was
repinned (same 50 sections and 435 relocations; the comparer reports
NAME-ONLY).

| View | Canonical | Files | Evidence |
| --- | --- | --- | --- |
| `UnknownKrustyUIModelEntry`, `UnknownKrustyUIBikeEntry` (krustyui.cpp), `UnknownQuarryBikeModel`, `UnknownQuarryBikeChoice` (QuarryStuntEvent.cpp) | `KrustyUIModelRecord`, `KrustyUIBikeRecord` (SelectGamePicProcs.h) | krustyui.cpp, QuarryStuntEvent.cpp, SelectGamePicProcs.h, BikeRace.h (comment) | Same offsets (+0x00 name, +0x40 model file, +0x80 UI model file, +0x48 texture, +0x8c engine size, +0x90 four-stroke). 38 units: 26 identical, 12 identical apart from COMDAT order. `uiModelFile` became `char[0x40]` because a rider's file may run past `modelFile` into it. |
| `UnknownQuarrySkyCube` | `SkyCube` (SkyCube.h) | QuarryStuntEventLoaderNearMiss.cpp (+ bindings), Group3_QuarryLoad.cpp, Group3_QuarryLinkEco.cpp, Group3_QuarryLoadLinks.h | Constructor 0x004fb1e0 and Create 0x004fb230, 0x48 bytes. Sample NAME-ONLY; loader and link unit NAME-ONLY+DROPPED (the view forwarder and `G3Q_SkyCubeCreate`). |
| `UnknownQuarryEcoSystem` | `EcoSystem` (QuarryEvent.h now declares `Create`, 0x004594d0, with EcoSystem.h's signature) | as above, QuarryEvent.h; Group3_QuarryLinkEco.cpp deleted | Constructor 0x00457250, 0x5c4 bytes. All ten units that include QuarryEvent.h or the link header: seven identical, sample NAME-ONLY, loader NAME-ONLY+DROPPED. |
| `UnknownQuarryShadow` | `ProjectedShadow` (krusty2 ProjectedShadow.h) | sample (+ bindings), Group3_QuarryLoad.cpp, Group3_QuarryLinkKrusty.cpp, Group3_QuarryLoadLinks.h, tools/emu_cases/projected_shadow_init.py (docstring) | Constructor 0x004da570, Init 0x004da7b0, AddCaster 0x004dab00, SetShadowStrength 0x004dace0, SetShadowGrey 0x004dae30, SetLight 0x004dae50; 0x134 bytes. Arguments are cast to the canonical parameter types. Sample NAME-ONLY; loader and link unit NAME-ONLY+DROPPED (five forwarders, five `G3Q_ProjectedShadow*` helpers). |
| `UnknownQuarryQuadTreeNode`, `UnknownQuarryCollision` | `CollisionObject` (krusty2 CollisionObject.h: `QuadTreeObject` at +0, `GraphicsTest : GameObject` at +0xc) | sample (+ bindings), Group3_QuarryLoad.cpp, Group3_QuarryLinkKrusty.cpp, Group3_QuarryLoadLinks.h | SetUseBroadphase 0x00432120, SnapPlacement 0x00435fe0, SetIgnoreListMode 0x00439400, AddIgnoredOwner 0x00439410 (takes `void*`, as canonical), SetOwner 0x004394d0; `Release` goes through the +0xc GameObject as before. Sample NAME-ONLY; loader and link unit NAME-ONLY+DROPPED. |

Blocked merges:

- BikeRace.h's `UnknownBikeRaceUiModel` and `UnknownBikeRaceUiChoice` (to
  `KrustyUIModelRecord`/`KrustyUIBikeRecord`). Removing the two structs from
  BikeRace.h changes `BikeRace::CreateRacers` in
  Group6_BikeRaceCreateRacers.cpp: `xor edi, edi` and `mov ebx, 1` at +0x21a
  swap. Keeping them declared and switching only the uses moves the same
  swap to samples/race/BikeRaceNearMisses.cpp instead. VC6's scheduling
  there depends on the set of declared types, so no neutral form was found.
- `UnknownPodiumSound` (Group1_PodiumScene.cpp, the retired Group1_PodiumViews.cpp,
  EventManagerNearMisses.cpp) to `Sound`. Sound is declared only in
  PCAudio.h, which includes `<windows.h>`. Group1_PodiumScene's code bytes
  stayed identical, but its `.drectve` gains `-defaultlib:uuid.lib` twice.
  In the sample, IMM32's prototype clashes with the local
  `ImmAssociateContext(void*, void*)` declaration (C2733, through
  LeaveRaceForMenu.cpp).
- `UnknownQuarryRace` to `BikeRace`. Including BikeRace.h in the loader
  sample adds an `eh vector constructor iterator` (`??_H`) COMDAT to the
  object. The view's racer and character types also differ from
  BikeRace's.
- Not attempted:
  - `UnknownTexturePalette` to `ColorMapper`. About 40 consumers, including
    the TextureMap/PCTextureMap slot signatures, calibration and emulator
    case symbols and the whole-object palette fixtures.
    [LIGHTEMITTER](LIGHTEMITTER.md#palette-lookup-table-getter-connections) keeps the
    prefix view on purpose.
  - `UnknownGuiControl` to `UIControl`. `LeaveHover`/`KillFocus` take the
    view where UIControl takes `int`, and GUIUser's API uses the view.
  - `UnknownBikeRaceModel` to `D3DIMSoultreeObject`. It lives in BikeRace.h,
    which is scheduling-sensitive as shown above.

## Wave 9: view merges

Wave 9 folds the remaining Group3 quarry-loader views with the Wave 8
method and comparer. Each merge was compared against the commit before it.
A cumulative run from 96b4bcc8 to the final tree applies the full name map
to all six affected units: the sample is NAME-ONLY, Group3_QuarryLoad and
Group3_QuarryLinkKrusty are NAME-ONLY+DROPPED, and Group3_QuarryLinkCamera,
Group3_QuarryLinkRace and KrustyUI are IDENTICAL. Group3_QuarryLinkKrusty
loses its `__fltused` reference together with its last float forwarder
(`G3Q_VisibilitySetup`). The eco-light whole-object pin for the sample was
repinned after each NAME-ONLY result (still 50 sections and 435
relocations). Calibration was unchanged (3058 cases, 3005/3014 strict
pairs, no per-case difference).

| View | Canonical | Files | Proof |
| --- | --- | --- | --- |
| `UnknownQuarryParticles` | `ParticleManager` (krusty2 ParticleManager.h) | sample (+ bindings), Group3_QuarryLoad.cpp | Constructor 0x004ba390, slot 27 Create 0x004ba4d0 (ret 0x10), 0x2058 bytes. Loader IDENTICAL, sample NAME-ONLY. |
| `UnknownQuarryVisibility` (bring-up only) | `VisibilityQuadTree` (krusty2 VisibilityQuadTree.h: QuadTree at +0, GameObject at +0x874) | Group3_QuarryLoad.cpp, Group3_QuarryLinkKrusty.cpp, Group3_QuarryLoadLinks.h, tools/emu_cases/quarry_load_event_objects.py, BUILDING.md#building-the-game-from-c | Constructor 0x0052d340, Setup 0x0052d460 (ret 0x18, returns the GameObject part). Loader and link unit NAME-ONLY+DROPPED (Setup forwarder, `G3Q_VisibilitySetup`). |
| `UnknownQuarryTerrainObject` | `Terrain` (krusty2 Terrain.h) | sample (+ bindings), Group3_QuarryLoad.cpp, Group3_QuarryLinkKrusty.cpp, Group3_QuarryLoadLinks.h, tools/emu_cases/terrain_load.py (docstring) | Constructor 0x00505830, Load 0x005059d0, 0xcc4 bytes. Sample NAME-ONLY; loader and link unit NAME-ONLY+DROPPED (Load forwarder, `G3Q_TerrainLoad`). |
| `UnknownQuarryTerrainShadow` | `TerrainShadow` (src/krusty2/TerrainShadow.h) | sample (+ bindings), Group3_QuarryLoad.cpp, Group3_QuarryLinkKrusty.cpp (its local TerrainShadow view too), Group3_QuarryLoadLinks.h | Constructor 0x00508ae0, Attach 0x00508b80, 0x6780 bytes. Sample NAME-ONLY; loader and link unit NAME-ONLY+DROPPED (Attach forwarder, `G3Q_TerrainShadowAttach`). |

Blocked merges:

- The sample's `UnknownQuarryVisibility`. The near miss passes the scene
  as a seventh argument to the `ret 0x18` Setup. Calling the canonical
  six-argument Setup changes `LoadEventObjects`' bytes and relocations.
  The bring-up already corrects this.
- `UnknownQuarryRaceObject` to `SoultreeQuadTreeRenderer`.
  - SoultreeQuadTreeRenderer.h declared its own TU-local `SoultreeObject`
    and `D3DIMSoultreeObject`.
  - The loader and the sample include EventManager.h, LightEmitter.h and
    SceneManager.h, which reach D3DIMSoulTree.h's definitions of the same
    classes, so the compiler reported C2011.
  - `G3Q_QuadTreeRendererInsertNodes` therefore kept
    Group3_QuarryLinkKrusty.cpp alive.
  - Both local classes are gone since 2026-12-07: SoultreeQuadTreeRenderer.cpp
    includes D3DIMSoulTree.h and reads the real classes.
- `UnknownQuarryBikeCamera` to `KrustyBikeCamera`.
  - KrustyBikeCamera.h itself shares the loader unit without errors.
  - The loader writes nine VehicleCamera, BikeCamera and KrustyBikeCamera
    members directly: `vehicle`, the two cached flags, `vehicleMode`, the
    three targets, `bike` and `krustyBike`, plus FollowCamera's
    `isSettled`. The canonical headers declare these members `protected`.
  - The loader stores one racer view where the canonical headers declare
    three pointer types (`UnknownCameraVehicle*`, `UnknownCameraBike*`,
    `UnknownKrustyBike*`). It reads `bike->modelNode` and
    `bike->riderCharacter` through the racer view's types.
  - The merge needs an access decision or a recovered inline setter chain
    (the store order looks like inlined VehicleCamera, BikeCamera and
    KrustyBikeCamera setters). It is not a name-only change.
- krustyui.cpp's `UnknownKrustyUIShadow` to `ProjectedShadow` (done
  2026-11-25). The function-local static `shadow` is mangled with its
  pointee type, so renaming that type moves the static within KrustyUI's
  `.bss`. Neither layout follows retail's order (0x0067c3f8..0x0067c4a4),
  and with relocations resolved through the bindings `BuildGarageScene`
  stays exact. The view and its Init link alias are retired.
- `UnknownQuarryRace` to `BikeRace` was not retried (Wave 8 blocker).

## Wave 10: placeholder types

Wave 10 names mid-tier `Unknown*` types that are not views of a named
class. Each rename went through every tracked consumer, including source,
bindings keys, calibration and emulator case symbols, tests and docs. It
also covered mangled names, where the identifier follows a type code and
ends at `@`. The proof is the Wave 8 comparer, run against a snapshot of
09687116 with the cumulative old-to-new map. It covers every unit in src,
samples and tests/fixtures whose include closure reaches a changed file.
Every unit is IDENTICAL, IDENTICAL-COMDAT-ORDER, NAME-ONLY or
NAME-ONLY-COMDAT-ORDER. Fixtures that make VC6 `/O2` fail with C1001 are
compiled with `/Od`, as their tests do (follow_camera_tick_compare.cpp).

Negative controls:

- Leaving out the map reports DIFF for the nine PeakHold NAME-ONLY units.
- Changing a live float compare in Terrain.cpp (`dir.y > 0.0f` to `0.25f`
  in `TerrainClipRayToPlaneY`) reports DIFF: a new `__real` constant and
  changed relocations.
- Renaming Game.cpp's file static `s_UnknownFile65b4ac` *with* the map
  applied still reports DIFF. VC6 places `.bss` statics by name, not by
  declaration order, and the rename moved it from 0x2c to 0x4c. Swapping
  the declaration order of two statics leaves every offset unchanged. This
  is the mechanism behind the Wave 9 `UnknownKrustyUIShadow` blocker. None
  of the Wave 10 renames moved a `.bss` symbol.
- Rebuilding unchanged units gives IDENTICAL objects. COMDAT reorders
  therefore come from the renamed identifiers.

Whole-object and partial pins hash symbol names. After the comparer passed,
they were repinned by rerunning their tests. Only digest lines changed;
section and relocation counts were unchanged. Pins whose rows sort COMDATs
did not move. Calibration was unchanged (3058 cases, 3005/3014 strict
pairs, no per-case difference), as were the physics samples (1085/1152
strict) and the unit layout sweep (130 identical).

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `UnknownPeakHold` | `PeakHold` | 3 | 12-byte value (0x004cb670..0x004cb6d8). `Record` raises the peak or restarts it once `holdTime` has passed; `Peak` returns 0 when stale. Used for Game.cpp's ten profile-page peaks and the terrain, eco and visibility cache peaks. No string names it. 50 units: 38 identical, 3 COMDAT order, 9 name-only. |
| `UnknownEcoDefinition`, `UnknownEcoCollisionDefinition` | `VegetationDefinition`, `VegetationCollisionDefinition` | 3 | One "Vegetation_%d" section of the .est file (0x210 bytes, constructor 0x00455de0, keys "BillboardName", "MeanHeight", ...), and one of its "CollisionObject%i" entries (0x24 bytes). `Vegetation` is the placed instance. 9 units: 5 identical, 4 name-only. |
| `UnknownEngineGearbox`, `UnknownGearShiftRange`, `UnknownTorque()`, `UnknownPower()` | `EngineGearbox`, `GearShiftRange`, `TorqueAtCurrentRpm()`, `PowerAtCurrentRpm()` | 3 | 0x1e4 bytes, 0x004d2940..0x004d333f, allocated by Vehicle.cpp. It builds the rpm/torque curve ("Rpm Limits (%d,%d) invalid in %s") and the per-gear shift windows ("Gear Ratios invalid in %s", "Unable to find optimum shift range for GEAR=%d"). The two inline lookups interpolate the torque and power curves at `currentRpm`. 38 units: 30 identical, 1 COMDAT order, 7 name-only. |
| `UnknownSoultreeLod`, `UnknownSoultreeSurface` | `SoultreeLod`, `SoultreeSurface` | 2 | The .slt reader's section names "LOD %i" and "LOD %i - Surface %i" (with "- Vertices", "- Faces" and "- Object Pointer List") name the 8-byte LOD and the 0x38-byte surface records. |
| `UnknownSoultreeVertex`, `UnknownSoultreeFaceGroup`, `UnknownSoultreeUV` | `SoultreeVertex`, `SoultreeVertexGroup`, `SoultreeUV` | 3 | The 0x20-byte vertex in the D3DLVERTEX layout (FVF 0x1e2). The 0x14-byte per-node vertex group transformed by `TransformVertexGroups`. The u/v pair. The soultree families together: 80 units, 65 identical, 11 COMDAT order, 4 name-only. |
| `UnknownTextureRegion` | `CacheTextureRegion` | 3 | 0x30-byte quadtree node of a CacheTexture page (RTTI `CacheTexture`), taken from TextureMapManager+0x70's pool; a leaf holds at most one ManagedTexture. 36 units: 25 identical, 11 name-only. |
| `UnknownGameUiListRow` | `UIListBoxRow` | 3 | 0x38-byte row of UIListBox's (RTTI) `rowTable` (+0x214). gameui.cpp allocates, grows, sorts and clears the table in rows of this size. 70 units: 57 identical, 13 COMDAT order (the type is in no symbol). |
| `UnknownPCAudioObject`, `UnknownPCAudioObject::UnknownThreadProc` | `SoundMemoryManager`, `SoundMemoryManager::LoaderThreadProc` | 3 | The 0x54-byte object at PCSoundInterface+0x46c (the field is already `soundMemoryManager`). Its thread (0x004bdc00, started by `StartLoaderThread`) creates and fills queued streamed sounds and evicts idle ones to stay within the byte budget. No string or RTTI names it. `UnknownSoundNotifier::UnknownThreadProc` (0x004bb630) is a different function and stays. 40 units: 32 identical, 3 COMDAT order, 5 name-only. |
| `UnknownTrackGameObject3400` | `TrackRecord` | 2 | The 0xe8-byte high-score table at TrackGame+0x3400. Its constructor 0x0051ef30 pushes the TrackRecord.cpp `__FILE__` literal (0x0057536c), as for `ProCircuit` and `TextService`. The unit also holds `TrackRecordDlg` (RTTI), so the class name is tier 2 at most ([TRACKRECORD](TRACKRECORD.md)). |
| `UnknownTrackRecord` | `TrackRecordEntry` | 3 | The table's 0x14-byte entry (16-byte name and a float time or score; constructor 0x0051ee90). TrackRecord.h's families: 173 units, 146 identical, 12 COMDAT order, 15 name-only (cumulative map). |
| `UnknownBikeRaceNode` | `RaceGate` | 3 | The 0x3c-byte box chained from BikeRace+0xc8. `AppendNode` DebugCallocs one per course gate, and RaceStatus counts laps through it. "Gate" is the game's own term ("LstNumGates", "ChkRandomGates", "StartGate.slb"). The start and finish probes (+0xcc, +0x108) share the layout. 180 units: 151 identical, 10 COMDAT order, 16 name-only, 3 name-only with COMDAT order (cumulative). |

Left as placeholders:

- EcoSystem `field_0x588[8]` and `field_0x598`. The only write is
  `field_0x598 = 0xcd` in the constructor, and no reader was found.
- EngineGearbox `field_0x74`, `field_0x80`, `field_0x14c` and
  `field_0x1d8`. A scan of retail operands finds them written only inside
  0x004d2940..0x004d3340 (the constructor), so no consumer gives a role.
- UIListBoxRow `field_0x2c` and `field_0x30`.
- `UnknownSoultreeMesh` (MorphBastardModifier.h), later
  `ModifierSoultreeSurfaceView`: a view of `SoultreeSurface` with MorphBastard
  member types. Retired on 2026-11-28 ("Three deferred views retired").
- `UnknownSoultreeScreenRect` and `UnknownSoultreeCameraView`. The first
  holds two 16-byte blocks, and only the one at +0x298 is shown to be a
  rectangle. The second is a partial camera view that ObjectPicker.h's
  `UnknownPickCamera` mirrors.
- `UnknownBikeRaceBikeSetup` (BikeRace.h). It is a view of `KbBikeSetup`
  (krusty2 KrustyBikeTypes.h), but `fourStroke` is `int` here and
  `char` there. BikeRace.h is scheduling-sensitive (Wave 8), so the merge
  needs its own byte proof.
- `UnknownBikeRaceNodeOwner`, `UnknownBikeRaceNodeSource` and
  `UnknownBikeRaceNodeEntry`. These are the event-side gate records that
  `BuildNodeList` reads, which are different types from `RaceGate`.
- Out of scope by request: the views of named classes (`UnknownEventRacer`,
  `UnknownGuiControl`, `UnknownBikeRaceRacer`, `UnknownKrustyBikeView`,
  `UnknownQuarryRace`, `UnknownTexturePalette`) and the shared stubs
  `UnknownFunction4de580`, `UnknownFunction464e80` and
  `UnknownFunction464e90`.

## Wave 11: hotspot fields and the gate event records

Wave 11 targets the headers with the most `field_0x` placeholders (BikeRace.h,
TrackGame.h, Krusty3DObjects.h, RaceView.h, TrackOverlay.h, Griddraw.h) and
the event-side gate records left in Wave 10. Most hotspot hits are padding
arrays (`unsigned char field_0xNN[...]`) between named members, not fields.
Krusty3DObjects.h and RaceView.h hold only padding. Of the typed
placeholders, only the ones below have a reader that gives them a role. The
rest are listed under "Left as placeholders". `git grep -c field_0x -- src
samples` fell from 2034 to 2016 lines.

Method: a new before/after comparer compiles every unit in src, samples and
tests/fixtures whose include closure reaches a changed file. It compiles
each unit twice, from an archive of b991bf7c and from a copy of the renamed
tree. The two roots have equal length, so `__FILE__` literals keep their
size. The comparer compares non-debug section bytes, relocations and
symbols, applying the old-to-new map
(`UnknownBikeRaceNode{Owner,Source,Entry}` to `RaceGate{Event,Pose,Object}`).
It normalises the tree root inside literals and the string-literal name
hash that covers it, anonymous-namespace stamps and `$T`/`$L`/`$SG`
counters. Units under `src/` use the game build's include directories.
Samples and fixtures compile as their tests do. Three fixtures stop VC6
`/O2` with C1001 (follow_camera_controls_compare.cpp,
follow_camera_tick_compare.cpp and profile_displays_compare.cpp), so they
are compiled with `/Od`, as their tests do.

Result: 237 units. 226 are IDENTICAL. 6 are IDENTICAL-COMDAT-ORDER: the RTTI
`.rdata$r`/`??_R0` COMDATs of the dialog units (dlgprocs.cpp, krustyui.cpp,
Group4_DlgMain.cpp and three UI near-miss samples) move, as in earlier
waves. 5 are NAME-ONLY: bikerace.cpp, BikeRaceNearMisses.cpp,
Group3_QuarryLinkRace.cpp, Group6_BikeRaceCreate.cpp and
Group6_BikeRaceCreateRacers.cpp, whose symbols mangle the gate types.

Negative controls:

- Without the map, bikerace.cpp reports DIFF (`AppendNode`'s section, whose
  mangled name holds `UnknownBikeRaceNodeSource`, is only in the old object).
- Swapping CompareDisplayModes' subtraction in VideoCard.cpp
  (`a->bufferCount - b->bufferCount` to `b->bufferCount - a->bufferCount`)
  reports DIFF: the bytes of `?CompareDisplayModes@@YAHPBX0@Z` change.

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `UnknownTrackGameModeOptions6ac360::field_0x00`..`field_0x10` | `curve125cc`, `curve250cc`, `curve400cc`, `curve500cc`, `curve600cc` | 2 | The five ints at Options6ac+0x360 (TrackGameMode+0xa0c, `garageCurveChoice[5]`), which OptionProcs.h reads as `curveRows[BikeClassOf(cc)]`. Class i is `g_BikeClassEngineSizes[i]`, read from retail .data at 0x0056cb6c as 125, 250, 400, 500, 600. |
| `UnknownDisplayMode::field_0x10` | `bufferCount` | 2 | `CreateModeSurfaces` (0x004ca520) budgets `w*h*bpp/8*buffers` and passes `buffers - 1` to `CreateFlipChain`, which sets `backBufferCount` with DDSD_BACKBUFFERCOUNT. Enumeration stores 2. `CompareDisplayModes`, `FindDisplayMode` and PCGame's duplicate filter compare it. |
| `UnknownBikeRaceNodeOwner` | `RaceGateEvent` | 3 | The event as `BuildNodeList` (0x0041d170) reads it. `BikeRace::Create` (0x00417ed0) receives the race's event (`BaseQuarryEvent::LoadEventObjects` 0x004de590 pushes `this`) and appends one `RaceGate` per gate: `gateCount` at +0xac, placements at +0xd8, gate objects at +0x420. "Gate" is the game's term ("LstNumGates", "ChkRandomGates", "StartGate.slb"). It is a view: BaseQuarryEvent is 0xa4 bytes and NationalRace's +0xac is `finishTextShown`, and no retail allocation of an event with gates was found. |
| `UnknownBikeRaceNodeSource` | `RaceGatePose` | 3 | The 0x18-byte record at RaceGateEvent+0xd8 + 0x18*i. `AppendNode` (0x0041d0d0) copies its center and direction into the new RaceGate. RadarOverlay reads the same records as `UnknownRadarGate` {position, direction}. |
| `UnknownBikeRaceNodeEntry` | `RaceGateObject` | 3 | The per-gate object at RaceGateEvent+0x420. `BuildNodeList` passes its +0x50 width to `AppendNode`. SelectLapGates (0x00404df0) flags the object at its +0x58. |

The gate types remain distinct from `RaceGate` (the 0x3c-byte box chained from
BikeRace+0xc8) and from the other views of the same records
(`UnknownRadarGateOwner`/`UnknownRadarGateEntry` in TrackOverlay.h,
`TrackGameViewOwner`/`UnknownTrackGameViewEntry` in TrackGame.h). Merging
them would be a type change, not a rename.

Left as placeholders:

- Padding arrays in all six hotspot headers. Krusty3DObjects.h and RaceView.h
  contain nothing else.
- RaceGateObject `field_0x54`. It goes to AppendNode's last argument and
  then to `RaceGate::field_0x28`, and no reader was found.
- TrackGameViewOwner `field_0xac`. It is a gate count in the gated owners,
  but the tag owner stores a float there (Wave 5). UnknownTrackGameViewEntry
  `field_0x58` and its target's `field_0x44`. SelectLapGates writes 1 to the
  +0x44 flag for the two gates it leaves and 0 for the two it picks. No
  reader of the flag was found, so "hidden" or "inactive" is a guess.
- UnknownTrackGameViewOwnerDc `field_0x10a`. It may be the physics `asleep`
  byte, but the ball's class is unproven.
- TrackGameMode `field_0x6a4`, `field_0xa20`, `field_0xa2c`, `field_0x1bdc`
  and `field_0x25e8`. Options6ac `field_0x34`..`field_0x44`, OptionsA20
  `field_0x00`/`0x0c`/`0x24` and OptionsA4c `field_0x0c`/`0x14`. Each is
  only cleared, bulk-copied, or has an unexplained single test.
- `UnknownEventStanding::field_0x04`/`field_0x08` (EventManager.h).
  `CompareStandings` breaks ties on them, but the reconstructed `RankRacers`
  (0x0045e9d0) fills only `points` and `racer` of its stack array.
- BikeRace.h `UnknownBikeRaceViews::field_0x40` and RaceSound's matching
  `field_0x40`/`field_0x48`. The group is created or zeroed, then only
  paused and unpaused. `UnknownBikeRaceNetState::field_0x04` spans
  KbBikeMessage's two shorts (`lapCount`, `gatesPassed`), so naming it would
  need a type split. Ghost `field_0x5e0` and the ghost record's
  `field_0x04`: delta1 feeds +0x5e0, the slot KrustyBike calls
  `deltaBasePosition`, which may mean the existing ghost names are swapped.
- Griddraw.h. `field_0x2d54` (GridVertexCache), GridNodeExtra `field_0x10`,
  GridBlockRecord `field_0x04`, `field_0x12e`, `field_0x17a`, `field_0x2b`
  and `field_0x94` are only written. Terrain `field_0xc9c`/`field_0xca0`
  are the float views of the `unlitColor`/`unlitSpecular` unions.
- TrackOverlay.h `field_0x170` is only written.
- VCRfile.h `field_0x00`. Open/Load claim an entry when it and `size` are 0,
  and Close clears it, but nothing sets it.

## Wave 12: read-backed placeholder fields

Wave 12 names scalar `field_0xNN` members that retail code reads, instead of
the members of the densest headers. Leads came from three places: the
readers left open in Wave 11, a scan of each class's bound methods for
non-store reads of `[reg + 0xNN]` at the placeholder's offset, and members
next to literals (registry keys, `.dtm` section markers). A scan hit is only a
lead, because the register can hold another object. Each name below was
checked against the decoded readers. `git grep -c field_0x -- src samples`
fell from 2016 to 1907 lines. No `UnknownVirtualSlotN` was renamed (see the
end of this section).

Method: as in Wave 11. The comparer built every unit in src, samples and
tests/fixtures whose include closure reaches a changed file (359 units, plus
57 for the last three families), once from an archive of b6adb807 and once
from a copy of the renamed tree. The map holds the one mangled rename,
`UnknownMethod4c3ae0` to `SetJoystickFilter`. Two changes to the comparer:

- VC6 also names anonymous namespaces `?%<source path><path hash>@`. The path
  holds the tree root, so Group2_ShadowCameraLookAt.cpp first reported DIFF
  on `StoreNormalised`. The comparer now normalises that form too, and the
  unit compares IDENTICAL.
- bvh_vector_compare.cpp includes `bvh_vector_patches.h`, which its test
  writes from the retail image. Both trees were compiled with the same stub
  header (`static void InstallPatches() {}`), and the objects are IDENTICAL.

Result: of the 359 units, 348 are IDENTICAL (with the two above). 6 are
IDENTICAL-COMDAT-ORDER: the RTTI COMDATs of the dialog and race units move
(DlgProcsNearMisses.cpp, SelectGamePicProcsNearMisses.cpp,
Group4_DlgMain.cpp, Group6_BikeRaceCreate.cpp, bikerace.cpp,
ProCircuitProcs.cpp), as in earlier waves. 4 are NAME-ONLY:
PCInputDeviceType.cpp, OptionProcs.cpp and the fixture
krusty_ui_create_compare.cpp, plus krustyui.cpp, which is NAME-ONLY with the
same COMDAT move.
The 57 units that reach the last three families (BackgroundImage,
D3DIMSoultreeModifier, MorphBastardModifier) were compiled again after them:
51 IDENTICAL and the same 6 IDENTICAL-COMDAT-ORDER.

Negative controls:

- Without the map, PCInputDeviceType.cpp and krusty_ui_create_compare.cpp
  report DIFF (`?UnknownMethod4c3ae0@PCJoystickDevice@@QAEXE@Z` is only in the
  old object). OptionProcs.cpp and krustyui.cpp report DIFF on the
  relocations of the callers (`OptAdvancedGraphicsDlg::HandleEvent`,
  `KrustyUI::Create`).
- Live changes report DIFF. `joystickFilter = !value` in SetJoystickFilter
  changes the bytes of `?SetJoystickFilter@PCJoystickDevice@@QAEXE@Z`, and
  `texelSize = 0.015625f` in TerrainShadow's constructor changes the bytes
  of `??0TerrainShadow@@QAE@H@Z`.

tests/fixtures/eco_light_objects.json pins a digest of the whole
krustyui.cpp object. After the NAME-ONLY result it was repinned: the section
and relocation counts (317, 1847) are unchanged and only the digest moves. The
calibration case for 0x004c3ae0 (tools/run_calibration.py), the bindings in
krustyui.bindings.json and OptionProcs.bindings.json, the fixture
krusty_ui_create_compare.cpp and test_joystick_buffered_behavior.py's layout
probe use the new names.

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `PCJoystickDevice::field_0x5d5` | `joystickFilter` | 1 | krustyui.cpp and OptionProcs.cpp pass the registry flag `"JoystickFilter"` to 0x004c3ae0, which stores it here. FilterAxisSpike (inline in ReadBufferedState) keeps the previous axis value when the jump exceeds 10000 only when it is set. |
| `PCJoystickDevice::UnknownMethod4c3ae0` | `SetJoystickFilter` | 1 | The same: its only callers pass the `"JoystickFilter"` registry flag, and its body stores the byte at +0x5d5. |
| `UnknownGameUiSection::field_0x38` | `sectionKind` | 2 | ReadDialogResource stores 0 for `"Set_Info"`, 3 for `"Set_Default"`, and otherwise the kind of the last marker section (`"Set_Anim"` 1, `"Set_Sound"` 2, `"Set_Control"` 4). Each pass switches on it. |
| `KrustyUI::field_0x38` | `trackRecordReturnMenu` | 3 | Its only reader, DlgProcs at 0x0045314d, reopens it with `OpenMenu` when the 0x911 track-record dialog closes. Only the constructor (0x00498824) writes it, with 0. |
| `VCRDlg::field_0x7f58` | `leftForMenu` | 2 | HandleEvent sets it after `LeaveRaceForMenu(kMenuMain)` and `ShowCursors(1)`. On kDialogClose, `ShowCursors(0)` is skipped when it is set. |
| `Overlay::field_0x118` | `layOutOnRender` | 3 | The constructor's second argument. Every reconstructed caller passes 1. Render3D (0x004b61a0) calls LayOutQuad before drawing when it is set. The constructor parameter has the same name. |
| `GUIUser::field_0xc4` | `keepAnimationPhase` | 3 | SetCursorAnimation (0x00487fb0) copies `currentFrame`, `playForwards` and `lastStepTime` from the current animation to the new one when it is set. The constructor clears it; no other writer is known. |
| `BackgroundImage::field_0x5c` | `drawnBefore` | 3 | The constructor clears it. RenderPost3D (0x00403ec0) passes it as DrawImage's `dirty` argument and then sets it, so the first draw skips the region restore. |
| `UnknownBikeRaceGhost::position` (+0x5d4) | `velocity` | 3 | ApplyReplayDelta (0x004a9aa0) adds delta0 here. KrustyBike's ApplyStateDelta (0x004933e0) adds the same message field to `deltaBaseVelocity`, and SendStateDelta encodes `message.velocity` there. |
| `UnknownBikeRaceGhost::field_0x5e0` | `position` | 3 | delta1 goes here, the field KrustyBike adds to `deltaBasePosition` and SendStateDelta encodes from the position. This resolves the swap noted in Wave 11. |
| `UnknownBikeRaceGhostRecord::position` (+0x28), `field_0x04` | `velocity`, `position` | 3 | The record fields that the ghost's +0x5d4 and +0x5e0 are copied from (RecordFrame 0x00421d50) and into (0x004a9aa0). |
| `TerrainShadow::field_0x6668`..`field_0x6674` | `screenMinX`, `screenMaxX`, `screenMinY`, `screenMaxY` | 2 | Slot 27 resets them to FLT_MAX/-FLT_MAX and keeps the min/max of each projected hit's screen x and y. The visibility test compares them with the viewer's width and height and requires a 10 x 5 extent. |
| `TerrainShadow::field_0x677c` | `texelSize` | 2 | Slot 28 sets it to 0.5 or 1.0 over the texture size, the value D3DIMSoultreeShadow's slot 28 keeps in `g_d3dimShadowTexel`. Slot 30 scales tu and tv by it. |
| `ProjectedShadow::field_0x98` | `downsampleOnPresent` | 2 | The constructor sets 1 and Init clears it for surface format 0x613. Present (0x004dbd30) returns unless it is set, then halves the clip rectangle and box-filters 2x2 texels. The receivers' slot 28 uses 0.5 / size when it is set. |
| `ShadowCaster::field_0x27c` (view retired; ProjectedShadow holds D3DIMSoultreeObject*) | `currentLod` | 2 | ShadowCaster was a D3DIMSoultreeObject view: its methods are 0x00444fe0 and 0x00445030 (`GetVertexCount`, `GetSurfaceCount`), and D3DIMSoulTree.h names +0x27c `currentLod`. 0x004db8c0 calls ReleaseParts (SoultreeObject::MarkSubtreeDirty 0x004fdab0) unless it is -1. |
| `ShadowCaster::mesh` (+0x1a4) | `useLighting` | 2 | D3DIMSoulTree.h's name at this offset: SetUseLighting 0x004444c0 writes it, and TintCasterVertices 0x004dc2b0 skips casters where it is zero. The old name assumed a pointer. |
| `SoultreeObject::field_0x150` (core view) | `boundsFound` | 2 | D3DIMSoulTree.h's name at +0x150. UpdateSubtreeBounds (0x004fe0f0) and AccumulateBounds (0x004fe2e0) include the local bounds only when it is set. |
| `SoultreeObject::field_0x190` (core and quadtree views), `D3DIMSoultreeObject::field_0x190` | `drawsItself` | 3 | 1 after construction. InsertNodesInQuadtree (0x005046e0) clears it and RemoveNodesFromQuadtree (0x005047f0) sets it again. D3DIMSoultreeObject's slot 12 (PrepareGeometry) does its work only when it is set. |
| `D3DIMSoultreeObject::field_0x28c`, `field_0x2d4` (quadtree view) | `lodTable`, `visible` | 2 | D3DIMSoulTree.h's names at the same offsets of the same class. The view keeps its `int` types. |
| `D3DIMSoultreeModifier::field_0x3c` | `onFirstModifierList` | 2 | The constructor sets 1 and MorphBastardModifier clears it. MorphBastardModifier is added with AddSecondModifier (KrustyBike.cpp). DetachFromAll removes the modifier from the first list (+0x264) when it is set and from the second (+0x26c) otherwise. |
| `ParticleManager::field_0x2054` | `lightManager` | 2 | Slot 27 stores its last argument here. The render slot passes it to LightManager::LightVertices for the corner normals. The argument is renamed `lights`. |
| `ParticleManager::field_0x1f8c` | `quadVertexBuffer` | 2 | An FVF 0x1c4 vertex buffer of 4000 vertices. The render slot locks it, writes four transformed vertices per visible particle and draws it with DrawIndexedPrimitiveVB. |
| `PCGame::field_0x544` | `bladeLoaded` | 2 | Main passes it as GetDXVersion's third output, which is 1 when `LoadLibrary("Blade.dll")` succeeds. PCGame and PickDevice skip the z-buffer and pick devices differently when it is set. |

Left as placeholders:

- HiResMeter `field_0x38` (GameTick). Registration and resets write it
  (0x00468668, 0x00468687, 0x00488576, 0x004885b1, 0x00467de4). The reads at
  +0x38 in Tick are of another object (0x0056e26c), so no reader is known.
- Recorder.h `UnknownRecorderRecord::field_0x04` and TrackRecordDlg.h
  `UnknownTrackRecordRow::field_0x04`. No reader. 0x0051fbe7 reads only the
  row's +0x00.
- UnknownTrackGameViewEntry +0x58, its target's +0x44 flag and RaceGateObject
  `field_0x54` (and so `RaceGate::field_0x28`). A search along the pointer
  chain found no reader.
- FollowCamera `field_0x33c`. It is the tenth `CAMERA` float of a `sscanf`
  and is never read.
- UIScrollBar and UIEditBox `int` aliases of named unions. They are
  intentional views.
- ConstraintMethodCollisionModel +0xbc, +0xd8, +0xdc and +0xe0. The scan hits
  are reads through `this` adjusted by `lea ecx, [esi - 0xc]`, so they belong
  to other offsets.
- Particle emitter `field_0x38`/`field_0x3c`. +0x3c is copied to +0x5c every
  tick, but the role is unclear.
- Tire `field_0x2a4` (a 1.0 divisor in the shock retraction), UIDialog
  `field_0x180` (passed to PlayControlSound's unused parameter), GUIManager
  `field_0x1f8` (only read by the getter 0x004864f0, no writer known), Scene
  `field_0x88` (a flag passed to LoadPhysicsModel), PCVideoCard
  `field_0x198` (only cleared, then passed as CreateSurface's palette).
- SoultreeMaterial `field_0xb8`, LightEmitter `field_0xa8`, ObjectPicker
  `field_0x2c`, CarProcedural `field_0x58`, Terrain `field_0x94` and
  TrackGameMode `field_0x25e8`. Each is only cleared or has one unexplained
  test.

`UnknownVirtualSlotN`: of the 58 remaining names, none sits at a vtable index
and `object_offset` whose canonical class already names the slot. The game
views' slot 0 is Game's destructor (a different kind of member) and the
canonical Game and GameObject slots 9, 12 and 19 are themselves unnamed. The
shadow receivers' slots 27-30 and the physics slots 26/27 would need
behavioural names, which this wave's rule excludes.

## Wave 13: replay deltas, the tag ball and shadow slot 30

Wave 13 follows up the leads Wave 12 left: the byte-delta arrays shared by
the network and replay messages, the "ghost" types in BikeRace.h, the shadow
receivers' virtual slots 27-30 and a stale SoulTreePhysics.cpp comment. It
also rewrote the lead finder (work/naming/classreads.py) to type registers
from compiled layouts (see "Lead finder" below), and named the fields that
its scan exposed. `git grep -c field_0x -- src samples` fell from 1907 to
1881 lines. `UnknownVirtualSlot` lines fell from 352 to 342.

The "ghost" was misnamed. The object at TrackGameViewOwner+0xdc, which the
replay recorder callback reaches as TrackGame+0x568's +0xdc, is the Tag
event's ball: StatsOverlay (0x0051aa40) shows string 0x14b7 `"FREE BALL!"`
while it is set and no racer "is IT!". The VCR ghost
bike is `aiRacers[0]`, a KrustyBike. The Wave 12 rows for
`UnknownBikeRaceGhost` and `UnknownBikeRaceGhostRecord` above describe the
same members under their new names.

Method: as in Wave 12. The comparer built every unit in src, samples and
tests/fixtures whose include closure reaches a changed file (196 units), once
from an archive of 1fe5ed5a and once from a copy of the renamed tree. The map
holds the four type renames (`UnknownBikeRaceGhostRecord`, `...Delta`,
`...Part` and `UnknownBikeRaceGhost@`) and the three slot 30 symbols
(`UnknownVirtualSlot30@ShadowReceiver@@`, `@D3DIMSoultreeShadow@@`,
`@TerrainShadow@@`).

Result: of the 196 units, 186 are IDENTICAL. 2 are IDENTICAL-COMDAT-ORDER
(Group6_BikeRaceCreate.cpp and krustyui.cpp, the RTTI COMDAT move of earlier
waves). 8 are NAME-ONLY: bikerace.cpp, FollowRacer.cpp,
D3DIMSoultreeShadow.cpp, src/krusty2/TerrainShadow.cpp,
BikeRaceNearMisses.cpp, FollowRacerNearMisses.cpp,
D3DIMSoultreeShadowNearMisses.cpp and samples/physics/shadow/TerrainShadow.cpp.
SoulTreePhysics.cpp, whose comments changed, is IDENTICAL. The 64 units that
reach the last two families (the focal length and the sound lists) were
compiled again after them, against the same archive and map: 54 IDENTICAL
(PCAudio.cpp and AuralScape.cpp among them), the same 2
IDENTICAL-COMDAT-ORDER and the same 8 NAME-ONLY.

Negative controls:

- Without the map, bikerace.cpp reports DIFF on the relocations of
  `?RecordFrame@BikeRace@@...`, TerrainShadow.cpp on the relocations of its
  vtable `??_7TerrainShadow@@6B@`, and FollowRacerNearMisses.cpp has
  `?ApplyReplayDelta@UnknownBikeRaceGhost@@...` only in the old object.
- A live change reports DIFF: `delta->velocity[0] * 0.25f` in
  `TagBall::ApplyReplayDelta` changes that function's section.

Fixture pins: five whole-object digests of NAME-ONLY units were repinned with
section and relocation counts unchanged. They are D3DIMSoultreeShadow.cpp and
D3DIMSoultreeShadowNearMisses.cpp in clipper_global_objects.json,
FollowRacer.cpp and FollowRacerNearMisses.cpp in
followed_racer_collisions_objects.json, and BikeRaceNearMisses.cpp in
soultree_position_objects.json. No other digest of a NAME-ONLY unit appears
under tests/. work/naming/repin.py does this: it repins only a failure whose
counts are unchanged and whose unit the proof report marks NAME-ONLY. The
calibration case for 0x004a9aa0 (tools/run_calibration.py), the bindings,
the shadow samples' targets.json, test_garage_connections.py and the
emu cases d3dim_shadow_slot30.py and terrain_shadow_slot30.py use the new
names.

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `KbNetDelta::delta0`..`delta3` (+0x0b, +0x01, +0x08, +0x05) | `velocity`, `position`, `angularVelocity`, `angles` | 2 | ApplyStateDelta (0x004933e0) adds them, at 15/64 and pi/64 per unit, to KrustyBike's `deltaBaseVelocity` (+0x1358), `deltaBasePosition` (+0x1364), `deltaBaseAngularVelocity` (+0x1370) and roll/pitch/yaw (+0x137c..+0x1384). KbBikeDeltaMessage encodes the same fields at the same offsets. |
| `UnknownBikeRaceGhostDelta::delta0`..`delta3` | the same four names | 2 | The replay record kind 0x10 has the KbNetDelta layout. ApplyReplayDelta (0x004a9aa0) applies it with the same scales into the matching ball fields. |
| `UnknownBikeRaceGhost` | `TagBall` | 2 | TrackGameViewOwner+0xdc is the Tag event's ball (StatsOverlay 0x0051aa40 shows `"FREE BALL!"` while it is set). The VCR ghost is `aiRacers[0]`, a KrustyBike. The accessor `GhostBike()` becomes `Ball()`. |
| `UnknownBikeRaceGhostRecord`, `...Delta`, `...Part` | `TagBallState`, `TagBallStateDelta`, `TagBallReceivedState` | 2 | The ball's record kind 0x11 state, its kind 0x10 byte deltas and the four received states the ball keeps (newest first, rotated by 0x00421d50). |
| `TagBallState::field_0x00` (`short`) | `header` | 2 | SendRaw (0x004ad280) writes the message type byte here, as in the other kind records. |
| `UnknownVirtualSlot30` of ShadowReceiver, D3DIMSoultreeShadow, TerrainShadow | `BuildShadowVertices` | 3 | The base (0x0044d710) is empty. Both overrides (0x00446f40, 0x00509aa0) turn the receiver geometry into the textured vertices their slot 14 draws. They map positions to the shadow texture's tu/tv, scale by `texelSize` and set `vertexCount`. ProjectedShadow's update loop calls it on every receiver. No literal names it. |
| `ShadowCameraProxy::field_0x198`, `TerrainShadowCamera::field_0x198` | `focalLength` | 2 | The object is a ShadowCamera: its constructor 0x004da520 calls PCCamera's (0x004bed80), which calls Camera's (0x0042e340), and the vtable 0x00557540 has ShadowCamera's RTTI. Camera.h names +0x198 `focalLength`. TerrainShadow's slot 28 passes it to atan2 as x. |
| `SoundInterface::field_0x04`, `field_0x18` (`ContainerList<void*>`) | `loadedSounds`, `loaded3DSounds` | 2 | PCSoundInterface's start-up Inits both to 8 entries growing by 8. LoadWave (0x004bbef0) adds every Sound to the first and 3D ones to the second too; ~Sound (0x004bbb60) removes them. AuralScape's debug page prints the first count as `"Sounds %d"`. |

SoulTreePhysics.cpp's comments still named `field_0x150` and other offsets
that earlier waves had renamed. They now name the members (`totalWeight`,
`stepTime`/`invStepTime`, `attachments`, `collisionObject`, `restitution`,
`invMass` and the rest state fields).

Lead finder: work/naming/classreads.py now compiles every src and samples
unit with the VC6 profile vc6_o2_mt (which emits `.debug$T`) and reads the class layouts from `.debug$T` (LF_FIELDLIST
members, base classes and nested arrays; a member of a forward-declared class
gets its size by name). 1187 classes compile; 55 names have several layouts
(local views that share a name across units), and each keeps every variant. A
bound function resolves through the layout of its own bindings unit, and
anything else through the canonical one. The scan starts `this` at the
`object_offset` of every vtable entry and adds the adjustment of each thunk
in vtable_thunks.json, so an MI method sees its secondary view's offsets.
It follows registers through `mov`/`lea`/`add`/`sub`, loads of pointer
members (pointer-chain views) and typed globals, and kills eax/ecx/edx at
calls. It typed `this` in 2732 functions and found 372 placeholder paths
accessed, 122 of them read. Wave 12's ConstraintMethodCollisionModel false
positives (+0xbc, +0xd8, +0xdc, +0xe0 through `lea ecx, [esi - 0xc]`) no
longer appear. Two units do not compile on their own
(samples/allocation/test_accounting.cpp, samples/category_pilots/test_models.cpp).
Usage: `python work/naming/classreads.py layouts`, then
`python work/naming/classreads.py scan [--class C] [--field F] [--every C]`.

Left as placeholders:

- `TagBallState::field_0x38`. Nothing reads or writes it outside
  whole-record copies.
- The shadow receivers' slots 27-29. The two overrides do different work.
  Slot 27 is a visibility test (a shadow-camera box test in
  D3DIMSoultreeShadow, a screen footprint of at least 10 x 5 in
  TerrainShadow). Slot 28 computes the texel size in both, but
  TerrainShadow's also fits the shadow camera and light matrix to the screen
  footprint and returns whether it did. Slot 29 is a camera-view test in one and collects cell keys in
  the other.
- UnknownBikeRaceViews (RaceSound) +0x40. Only the constructor writes it,
  with 0.
- UnknownFollowCameraSubject (Terrain) +0xbe8. A header flag that chooses
  the constants at 0x005507f8 or 0x00550bac. The role is unclear.
- UIDialog +0xd4. UIControl::SetTextDrop (0x00470d60) writes +0xd4 on
  UIControl, so the two views disagree and the base must be settled first.
- KbBikeNetState `field_0x5c`. The readers test it as "lap fields valid",
  but the receive path's writer was not found.
- UnknownAuralScapeReverbOwner +0xa4. The owner class is unknown.
- TrackGameViewOwner +0xac. Its readers vary by event.
- Cube +0x10, GridNodeExtra +0x10, GridTerrain +0xc9c/+0xca0, PCTextureMap
  +0x40, UIListBox +0x218, UIListBoxRow +0x30 and GameCursor +0x50. One or
  two reads each with no role. VCRFile `entries[].field_0x00` and the pad
  arrays (`field_0xNN[...]` byte runs) need their structure first, which
  this wave's rule excludes.
- The UIScrollBar and UIEditBox `int` aliases of named unions stay as
  intentional views (Wave 12).

`UnknownVirtualSlotN`: slot 30 of the shadow receivers was the only family
whose behaviour is the same in every override. 57 distinct `UnknownVirtualSlotN`
identifiers remain (slot 30 survives on UIDialog and other classes), and the
bindings hold 17 distinct `?UnknownVirtualSlotN@Class@@` symbols (20 before).

## Wave 14: the most-used placeholder types

Wave 14 takes the most-used remaining `Unknown*` types and sorts them into
local views of an already-named class, which stay (merging them is a type
change), and distinct types, which are renamed. Members keep their names
unless noted. `git grep -ohE '\bUnknown[A-Z][A-Za-z0-9_]*' -- src samples`
fell from 661 unique names and 4427 uses to 626 and
3841. `field_0x` lines fell from 1881 to 1880 (one comment).

Method: as in Wave 13. work/naming/rename.py rewrites a whole identifier,
and an identifier inside a decorated name, in every tracked text file except
this one. That covers source, bindings keys, calibration and emulator case
symbols, tests and docs. The comparer built every unit in src, samples and
tests/fixtures whose include closure reaches a changed file (408 units),
once from an archive of 48df4fbc and once from the renamed tree, with the
cumulative map work/naming/map-wave14.json.

Result: of the 408 units, 330 are IDENTICAL, 2 IDENTICAL-COMDAT-ORDER
(Group4_DlgMain.cpp, surface_map_smoke.cpp), 71 NAME-ONLY and 4
NAME-ONLY+COMDAT-ORDER (BikeRaceNearMisses.cpp, DlgProcsNearMisses.cpp,
ProCircuitProcsNearMisses.cpp, krustyui.cpp). tests/fixtures/bvh_vector_compare.cpp
fails to compile in both trees on its own: it includes a header its test
generates (bvh_vector_patches.h), so the suite covers it. The final tree was
proved after it was split into one commit per family, and it equals the tree
proved in two earlier batches (404 and 243 units).

`UnknownParameterStream` is a typedef of `FileStream`, so every declaration
now spells `FileStream`. The typedef lines stay in SoultreeObject.h and
FileStream.h, because the first proof run removed them and reported 39 DIFF
units. 37 differed only in VC6's internal `$label$N` and `$TN` numbers (one
fewer symbol). Two, tests/fixtures/character_motion_routes.cpp and
bike_motion_routes.cpp, swapped the order of two loads in `_main` /
`CharacterMotionCases` (`mov eax, [ebp-0x2cc]` and `mov edx, [ebp-0x790]`).
With the typedefs kept, all 40 of those units are IDENTICAL or NAME-ONLY.
An unused typedef is therefore not codegen-neutral under VC6 SP3 `/O2`.

Statics: `g_DrawImageRectSourceRect` (BackgroundImage.cpp, now `Win32Rect`)
keeps `.bss` offset 0x40 in the object, and the fixtures' `static DisplayMode
modes[...]` arrays (mode_surfaces_compare.cpp, partial_texture_uploads_compare.cpp,
profile_displays_compare.cpp) are IDENTICAL or NAME-ONLY. No renamed type
moved a `.bss` or `.data` symbol.

Negative controls:

- Without the map, BackgroundImage.cpp reports DIFF: its `.bss` section key
  holds `?g_DrawImageRectSourceRect@@3UUnknownRect@@A` only in the old object.
- A live change reports DIFF: `regionCapacity = 5` (was 4) in
  `BackgroundImage::SetRenderContext` changes that function's section.
- The typedef removal above.

Fixture pins: 52 digest lines were repinned: 51 in 23 files under
tests/fixtures, plus the `Terrain::Load` partial row in
tests/test_terrain_connections.py. Every changed digest belongs to a NAME-ONLY unit, and its section,
relocation, size and matching-position counts did not change. The units
are EcoSystem.cpp, krustyui.cpp, TrackOverlay.cpp, dlgprocs.cpp,
ProCircuitProcs.cpp, QuarryStuntEvent.cpp, SceneManager.cpp, TrackGame.cpp,
ZoneReport.cpp, DirectoryList.cpp, uiinfo.cpp, PCTexMap.cpp, Terrain.cpp,
and the samples DlgProcsNearMisses.cpp, ProCircuitProcsNearMisses.cpp,
SceneManagerNearMisses.cpp, BikeRaceNearMisses.cpp, TrackOverlayNearMisses.cpp,
QuarryStuntEventLoaderNearMiss.cpp, PCTextureMapNearMisses.cpp,
StatsStandingsDraw.cpp and GameUiNearMisses.cpp. Some units are pinned in several files, and those
copies were repinned together.

work/naming/repin.py now accepts a digest pinned under the same unit in
several fixtures. The new work/naming/repin2.py repins the forms repin.py
does not parse: aggregate pins (`"source"`), partial rows (unit, symbol,
size, digest) and tuple diffs whose other elements must be equal.
tests/test_scene_connections.py asserts that no Parameterblocks
symbol contains `UnknownParameterStream`, so the rename skips it.

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `UnknownOverlayRect`, `UnknownMakeOverlayRect` | `OverlayRect`, `MakeOverlayRect` | 3 | The RECT-shaped int quad that Overlay keeps at +0xe8/+0xf8 and TextQueueOverlay at +0x30/+0x40. ChatOverlay::Setup and `Overlay::RestoreRect` take it. No string names it. |
| `UnknownTrackOverlayRect` | `TrackOverlayRect` | 3 | TrackOverlay.h's 16-byte rectangle with constructors 0x00518d50/0x00518d60. |
| `UnknownChatInput`, `UnknownChatEntry` | `ChatInput`, `ChatHistoryEntry` | 3 | ChatOverlay+0x13c (field `chatInput`; 0x0051ea50..0x0051eb40) holds the typed line, and its 0x5c-byte history lines. |
| `UnknownTextureFormatChoice` | `TextureContext` | 3 | The six-field block (manager, opaque/alpha groups and formats, halvings) at Game+0x1c..+0x30, whose field is `textureContext`. The texture loader 0x0050a590 reads it. `UnknownKrustyUIContext` (krustyui.cpp) is a same-layout view and stays. |
| `UnknownTrackGameObject3410` | `MSZoneInterface` | 2 | TrackGame+0x3410 (field `networkGameObject`). Its methods push the MSZoneInterface.cpp `__FILE__` literal (0x0056e1b4; xrefs 0x004aa36c..0x004aa64d in GetLobbyPreset, GetLobbyRank and SubmitScores). ZoneReport.cpp (0x0049c2f0..) drives it. |
| `UnknownTrackGameObject3410Base` | `MSZoneInterfaceBase` | 3 | Its base, whose constructor body 0x004676a0 is shared by identical code folding. |
| `UnknownBikeNumberPainter` | `BikeNumberPainter` | 2 | Constructor 0x00417500 loads the "BikeNumbers128.tga" literal. The painter draws the plate digits into the "PROCEDURAL" textures. |
| `UnknownRect`, `UnknownOSVersionInfo` | `Win32Rect`, `OSVersionInfo` | 2 | The Win32 RECT layout PCGame passes to GetWindowRect (`windowRect`, +0x308), and the 0x94-byte OSVERSIONINFOA. |
| `UnknownDisplayMode` | `DisplayMode` | 2 | The 36-byte record EnumDisplayModes fills and the "%d x %d %d bit" page lists. |
| `UnknownVectorDifference`, `UnknownVectorSum`, `UnknownVectorLength` | `VectorDifference`, `VectorSum`, `VectorLength` | 2 | The static inline helpers of dlgprocs.cpp, ProCircuitProcs.cpp, SelectGamePicProcs.cpp and the bike-rider dialogs. The names state their decoded bodies. |
| `UnknownRecordFileHeader` | `KrustyVCRHeader` | 2 | The 0xeb0-byte header (`push 0xeb0` at 0x0044ec50, 0x004507a0, 0x00454030, 0x00454640, 0x00454a50, 0x00455040) that GhostFilesDlg, ReplayFilesDlg and SPEventDlg read. It is KrustyVCR+0xdc's block: magic "MCMVCR" (0x0056da6c) and version at +0x00, description +0x10, length +0x30, race settings +0x34. KrustyVCR (0x0049bf10, 0x0049c010) hands it to VCRInterface::Start. `field_0x00[0x10]` stays one array (splitting it is a shape change). |
| `UnknownDriveList`, `UnknownDriveEntry`, `UnknownDirectoryEntry` | `DriveList`, `DriveEntry`, `DirectoryEntry` | 2 | The dirlist.cpp unit (literal 0x00569204). TrackGame's `driveList` walks GetLogicalDriveStrings, GetDriveTypeA and GetVolumeInformationA to find the "MCM2" CD. |
| `UnknownTokenizer` | `Tokenizer` | 3 | The strtok-style splitter 0x00515dc0/0x00515df0. Its header moved to src/krusty2/Tokenizer.h. |
| `UnknownSound3DParameters`, `UnknownNotifyPosition`, `UnknownPcmFormat`, `UnknownWaveHeader` | `DS3DBuffer`, `DSBPositionNotify`, `PcmWaveFormat`, `WaveFileHeader` | 2 | The DS3DBUFFER passed to IDirectSound3DBuffer::SetAllParameters, the DSBPOSITIONNOTIFY and PCMWAVEFORMAT layouts, and the 44-byte RIFF/WAVE header. |
| `UnknownFollowCameraValue` | `FollowCameraEase` | 3 | A value FollowCamera eases toward a target. Its owners are `fieldOfViewEase`, `distanceEase`, `targetEaseX/Y/Z` and `positionEaseX/Y/Z`. |
| `UnknownParameterStream` (uses) | `FileStream` | 1 | A typedef of `FileStream`. The two typedef lines stay (see above). |
| `UnknownBitmapFile`, `UnknownBitmapFileHeader`, `UnknownBitmapInfoHeader` | `BitmapFile`, `BitmapFileHeader`, `BitmapInfoHeader` | 2 | bmpfile.cpp (`__FILE__` 0x00568290) reads and writes 0x4bc-byte records. 0x004245f0 stores "BM", 0x28 and 0x436, which fit the BITMAPFILEHEADER/BITMAPINFOHEADER layout. |
| `UnknownFontTextureNode` | `FontTextureNode` | 2 | The 8-byte list node FontTextureManager.cpp (`__FILE__` 0x0056b2fc) allocates at lines 25 and 29. The list itself (`UnknownStatic65b478`) stays. |
| `UnknownLobbySlotTable`, `UnknownLobbySlot` | `LobbySlotTable`, `LobbySlot` | 3 | MultiPlayerDlg+0x7f68 (constructor 0x004f2f00) and its eight player/requested/granted slots, which the lobby settings message carries at +0x54. |
| `UnknownGameUiTextRun` | `UITextRun` | 3 | The 0x18-byte colored run that `UIDialog::DrawTextRuns` (0x0046f420) draws. gameui.cpp splits "~N" and "\|x" text into these runs. |
| `UnknownTrackGameModeSettings` | `RaceSettings` | 3 | The 0x1ec-byte block TrackGameMode keeps as `raceSettings` (+0x27f8) and two saved copies. |
| `UnknownTrackGameRacerSlot`, `UnknownTrackGameRacerChoice` | `RacerSlot`, `RacerChoice` | 3 | TrackGameMode's `racers[8]` entry (0xf8 bytes, constructor 0x00521f30) and the player's bike and rider choice (`racerChoice`, +0x1974). |

Left as placeholders (views of a named class, so merging them changes types):

- `UnknownEventRacer` (RaceView.h) and `UnknownBikeRaceRacer` (BikeRace.h)
  are KrustyBike as EventManager and BikeRace see it. Both have a virtual
  GameObject base at vbptr +4, as KrustyBike's RTTI shows.
  `UnknownBikeRaceRacer` declares 95 `UnknownRacerVirtualSlotN`.
- `UnknownGuiControl` (GUIManager.h) is a UIControl as GUIUser and ToolTip
  see it, and it is never constructed.
- `UnknownTexturePalette` is TextureMap+0x2c's palette. It is a view of
  ColorMapper (Quantize.h): the getters 0x004de270..0x004de290 and the
  members already carry ColorMapper's names and offsets.
- `UnknownEcoTrackGame` (EcoSystem.h) is TrackGame as EcoSystem reads it.
- `UnknownSoultreeNodeView` is a SoultreeObject view. It is kept out of
  D3DIMSoulTree.h because more declarations there change SceneManager.cpp's
  0x004eb570.
- `UnknownBikeRaceModel` is the D3DIMSoultreeModifier detail-level view at
  the racer's +0x3bc and the rider's +0x1a0.
- `UnknownTimer` (PeakHold), `UnknownCursorAnimation` (UIAnim), `UnknownStream`
  (FileStream), `UnknownKrustyUIContext` (TextureContext),
  `UnknownKrustyUIModelObject` (a model object), and `UnknownRunwayTerrain`
  and `UnknownBikeRaceProjector` (Terrain::QueryGround 0x00507c10).
- `UnknownSceneEntry`, `UnknownSceneEntry2` and `UnknownSceneTable`
  (SceneManager.h). These are distinct, but "Animation<n>" and
  "RandomSet<n>" alone do not settle the names.
- Typedef aliases (`UnknownParameterStream`, ResourceEntry.h's
  `UnknownResourceEntry`). Removing the typedef line is not neutral (see
  above).
- Skipped by request: `UnknownKrustyBikeView`, `UnknownQuarryRace`,
  `UnknownBikeRaceBikeSetup`, `UnknownSoultreeMesh`,
  `UnknownSoultreeCameraView`, `UnknownPodium*`, `UnknownStatic65b478`, the
  shared stubs `UnknownFunction4de580/464e80/464e90` and
  `UnknownVirtualSlotN`.

## Wave 15: racer view slots, error reporters and scene records

Wave 15 names the virtual slots of the racer views and a few placeholder
functions and types with literal or vtable evidence. The views stay
separate types. `git grep -ohE '\bUnknown[A-Z][A-Za-z0-9_]*' -- src samples`
fell from 626 unique names and 3841 uses to 504 and 3610.
`UnknownRacerVirtualSlotN` fell from 95 names and 112 uses to 6 and 6, and
`UnknownVirtualSlotN` from 58 names and 374 uses to 33 and 325.
`field_0x` lines fell from 1880 to 1879 (one comment).

Method: as in Wave 14. work/naming/rename.py renamed the unique
identifiers in every tracked text file except this one. The view slots
named `UnknownVirtualSlotN`, which other classes share, were renamed line by
line with work/naming/sub.py (work/naming/w15_views.py). The comparer built
every unit in src, samples and tests/fixtures whose include closure reaches a
changed file (227 units), once from an archive of e983d669 and once from the
final tree, with the map work/naming/map-wave15.json (146 entries, the
shared slot names scoped by class).

Result: 227 units, 214 IDENTICAL, 4 IDENTICAL-COMDAT-ORDER
(samples/ui/DlgProcsNearMisses.cpp, src/bringup/Group4_DlgMain.cpp,
src/bringup/Group6_BikeRaceCreate.cpp, src/krusty2/krustyui.cpp) and 9
NAME-ONLY (the units that define or reach `ReportDirectInputError` or the
scene records: JoystickBufferedState.cpp, PCJoystickDeviceNearMisses.cpp,
PCControl.cpp, PCInputDeviceType.cpp, PCKeyboardDevice.cpp, PCMouseDevice.cpp,
PCTexMap.cpp, tests/fixtures/joystick_buffered_compare.cpp and
tests/fixtures/scene_motion_compare.cpp). There was no DIFF and no compile
failure, and no .bss or .data offset moved.

Negative controls:

- Without the map, PCControl.obj gives DIFF (the `.text` COMDAT
  `?UnknownReportError@@YAXJPBDH@Z` exists only in the old object).
- A live change (`char name[256]` to `[260]` in the new tree's
  PCControl.cpp) gives DIFF in the bytes of `?ReportDirectInputError@@YAXJPBDH@Z`.

Fixture pins: one digest, the PCTexMap.cpp entry of
tests/fixtures/texture_lzw_objects.json (aa90ac201d76 to 0239eba56a15). It is
NAME-ONLY; its 157 sections and 462 relocations are unchanged.

### Racer view slots

The racer views are KrustyBike as BikeRace and EventManager see it.
`UnknownBikeRaceRacer` is built by KrustyBike's constructor 0x0048fa60, and
`UnknownEventRacer`'s methods are KrustyBike.cpp code (0x004925a0,
0x00496f90). Both have their own vfptr at +0 and reach the virtual GameObject
base through a vbptr at +4, as KrustyBike's RTTI shows, so their own slot N is
KrustyBike's primary-vtable slot N (vtable 0x00554548, object_offset 0, 103
slots). The canonical names were read from the linked build: work/naming/w15_slots.py
lists, for each slot, the retail entry and the symbol the build puts there
(the vtable audit reports every slot ok). The retail call sites agree with the
names: BikeRace 0x004205e7 calls +0xb0 (slot 44, `RemoveFromRace`) for a
player who left, 0x004209d9 calls +0xac (43, `SnapshotRespawnPose`) on a
restart, 0x0041dcb7/0x0041dcc9 pass +0xb4's float (45,
`GetSpawnProtectionDuration`) to +0xc8 (50, `SetSpawnProtection`), and
0x0041d32c calls +0x178 (94, `UpdateForceFeedback`) each frame.

The slots keep their placeholder where KrustyBike's slot is itself a
placeholder: 26 and 27 (SoultreePhysicsBaseObject), 52 and 77-79 (Vehicle).
Slot 87's built and retail entries are the folded empty stub 0x00464e90,
which many names share, so its name comes from VehicleCore.h's declaration
order (`ApplyCrashedControl`). The views keep their own signatures.

| Old name | New name | Class / slot / object_offset | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `UnknownBikeRaceRacer::UnknownRacerVirtualSlotN` (BikeRace.h) | KrustyBike's names for slots 0-94 (89 slots): 0 `UpdateMass`, 1 `ResetDynamicState`, 2 `InitializePhysics`, 3 `ApplyStaticContactImpulse`, 4 `ApplyBodyContactImpulse`, 5 `ShouldRefreshContacts`, 6 `ApplyDrag`, 7 `DistributeContactForce`, 8 `UpdateLocalCenterOfMass`, 9 `ComputeFrameSteps`, 10 `IsAtBaseWeight`, 11 `FindPlacement`, 12 `ClassifyOutOfBounds`, 13 `AccumulateContactForces`, 14 `IntegrateMotion`, 15 `ApplyWorldTorque`, 16 `LocalTorqueToAngularAcceleration`, 17 `AverageAttachmentPosition`, 18 `UpdateContactEffect`, 19 `UpdateSlideEffect`, 20 `UpdateScrapeEffect`, 21 `UpdateAttachmentEffects`, 22 `ShouldUpdateShadowLight`, 23 `ShouldEmitMovingEffects`, 24 `ShouldRestartSteamEffect`, 25 `ShouldBurstSteamEffect`, 28 `ResolveSubstepCollisions`, 29 `SaveBodyOrientation`, 30 `ClearContactEffectFlags`, 31 `UpdateContactStates`, 32 `EffectiveLoadWeight`, 33 `ResetToPlacement`, 34 `LoadBodyAxes`, 35 `StoreBodyAxes`, 36 `ResetBodyOrientation`, 37 `AddAttachment`, 38 `ApplyCollisionEvent`, 39 `ApplyPendingRespawn`, 40 `LoadPhysicsModel`, 41 `EndMotion`, 42 `CheckMotionComplete`, 43 `SnapshotRespawnPose`, 44 `RemoveFromRace`, 45 `GetSpawnProtectionDuration`, 46 `ComputeRotationPivot`, 47 `GetDriveShareScale`, 48 `AdvancePosition`, 49 `SimulateFrame`, 50 `SetSpawnProtection`, 51 `IsSpawnProtected`, 53 `ApplySteerRate`, 54 `GetContactGroundNormal`, 55 `GetPivotAndForwardAxis`, 56 `UpdateLeanFromNormal`, 57 `GetLeanAngle`, 58 `SettleBodyToWheels`, 59 `GetMaxSteerAngle`, 60 `ComputeSteerRate`, 61 `ComputeSlideAngle`, 62 `ClassifyGroundContact`, 63 `ReadControlAxes`, 64 `UpdateControlInput`, 65 `ApplyLaunchImpulse`, 66 `IsRiderPoseLocked`, 67 `ClearCrashState`, 68 `GetRespawnKey`, 69 `ResetCrashTimer`, 70 `IsSpeedGainBelowLimit`, 71 `UpdateAirborneState`, 72 `ComputeGroundNormalAndTurn`, 73 `GetTurnRadius`, 74 `DeflectVelocity`, 75 `ComputeWheelForwardAlignment`, 76 `ComputeDriveTorque`, 80 `IsThrottleRequested`, 81 `IsClutchRequested`, 82 `IsReverseRequested`, 83 `IsBrakeRequested`, 84 `QueryControlInput`, 85 `UpdateWheelRolls`, 86 `UpdateWheelDriveForces`, 87 `ApplyCrashedControl`, 88 `ClassifyInputDirection`, 89 `SelectRiderPose`, 90 `ClampSubStepsOnCrash`, 91 `ApplyAirControl`, 92 `ApplyLeanCorrection`, 93 `InitForceFeedback`, 94 `UpdateForceFeedback` | `UnknownBikeRaceRacer` own vtable (object_offset 0) as `KrustyBike` | 2; 3 for 47, 65, 66, 81, 87, 89, 90 and 91 | constructor 0x0048fa60 is KrustyBike's; the call sites above. The tier-3 slots are the ones VehicleCore.h marks as provisional names. |
| `UnknownEventRacer::UnknownVirtualSlot0` (RaceView.h) | `UpdateMass` | `UnknownEventRacer` own vtable (object_offset 0) as `KrustyBike` | 2 | its methods are KrustyBike.cpp code (0x004925a0, 0x00496f90); FollowRacer.cpp 0x004a9e80 calls its slot 50 with (1, 5.0f, 0) like `SetSpawnProtection` |
| `UnknownFollowedRacerSlots::UnknownVirtualSlotN` (FollowRacerNearMisses.cpp) | KrustyBike's names for slots 0-49 (48 slots, the same names as above) | `UnknownFollowedRacerSlots` (the `UnknownEventRacer` vtable) as `KrustyBike` | 2; 3 for 47 | its slot 50 is already `SetSpawnProtection` |

### Functions and types

| Old name | New name | VA | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `UnknownReportError` | `ReportDirectInputError` | `0x004bf6a0` | 1 | formats "DirectInput Error %s in file %s at line %d\n" (0x0056fc84, pushed at 0x004bf975) with the DIERR_* name of the result and the caller's `__FILE__` and line |
| `UnknownReportDirectDrawError` | `ReportDirectDrawError` | `0x004c86e0` | 2 | the same (result, `__FILE__`, line) arguments; formats the DDERR_* name of a DirectDraw result (literals such as 0x00571270 "DDERR_NOGDI"). No format string survives, so the "Report" part is by analogy with 0x004bf6a0. |
| `UnknownEnumEffectsCallback` | `EnumEffectsCallback` | `0x004c4260` | 2 | `PCJoystickDevice::EnumEffects` (0x004c4190) passes it to IDirectInputDevice2::EnumEffects (method 19); it copies each effect into the caller's array |
| `UIDialog::UnknownInlineField18` | `UIDialog::GetRenderContext` | inline | 2 | returns GameObject+0x18 `renderContext`; every caller casts the result to RenderTarget or PCRenderTarget |
| `UnknownTrackGameModeEntry` | `GridEntry` | | 3 | the 8-byte record of `RaceSettings::gridOrder[8]` (+0x14c): player id and championship points. `CompareGridEntries` (0x004f2080) sorts them by points, and the BikeRace loader seats the racers from them. No string names it. |
| `UnknownSceneTable` | `SceneAnimationTable` | | 2 | Scene+0xb4 `animationTable`. Scene::ReadAnimations (0x004edfe0) fills it from the "Animations" section: "NumberOfAnimations" (0x00573954) and "NumberOfRandomSets" (0x0057374c). |
| `UnknownSceneEntry` | `SceneAnimation` | | 2 | the table's 0x44-byte records, one per "Animation%d" section (0x00573910, pushed at 0x004ee153) |
| `UnknownSceneEntry2` | `SceneRandomSet` | | 2 | the table's 0x10-byte records, one per "RandomSet%d" section (0x00573740, pushed at 0x004eeff0) |

Left as placeholders:

- `UnknownRacerVirtualSlot26`, `27`, `52`, `77`, `78`, `79` and the matching
  `UnknownFollowedRacerSlots` slots 26 and 27: KrustyBike's slots are
  placeholders.
- The racer views themselves (`UnknownBikeRaceRacer`, `UnknownEventRacer`,
  `UnknownFollowedRacerSlots`): merging them into KrustyBike is a type change.
- `UnknownInlineSetField18` (GameUi.h) stores `renderContext`. The natural
  name, `SetRenderContext`, is GameObject's slot 8 and would hide it.
- `Scene::UnknownFunction4ea7e0`, `GUIManager::UnknownFunction4864f0`,
  `UnknownRecorderThread` and `UnknownSoundNotifier::UnknownThreadProc`: no
  string names them.
- `UnknownEffectInfo` (the DIEFFECTINFO layout) and the statics
  `s_UnknownEffectCount`: out of this wave's scope (a type, and a static).

## Wave 16: crash, shadow-receiver and camera slots

Wave 16 names the canonical virtual slots whose retail overrides and call
sites agree on a role, and carries the names to the views that share the
slot index and object_offset. `git grep -ohE '\bUnknown[A-Z][A-Za-z0-9_]*' --
src samples` fell from 504 unique names and 3610 uses to 496 and 3526.
Counted with the same command, `UnknownVirtualSlotN` fell from 32 names and
322 uses to 27 and 241, and `UnknownRacerVirtualSlotN` from 6 to 3.
`field_0x` lines stay at 1879.

Method: the overrides of each slot were listed across every class that
contains the base, from analysis/vtables.json and the RTTI base offsets, with
the symbol the linked build puts at the same (class, object_offset, slot)
(work/naming/w16_overrides.py); the retail call sites of the slot's vtable
offset were listed with the bound name of the calling function
(work/naming/w16_callers.py). A slot was named only when its overrides and
callers agree on one role. The shared names were renamed per class with
work/naming/w16_scoped.py: `Class::Old` and the decorated `Old@Class`
everywhere, the unqualified declarations and calls as count-checked edits
(spec files work/naming/w16_spec[ABC].json); the unique names with
work/naming/rename.py. The comparer built every unit in src, samples and
tests/fixtures whose include closure reaches a changed file (104 units), once
from an archive of 5b987282 and once from the final tree, with the map
work/naming/map-wave16.json (24 entries, every one scoped by class).

Result: 104 units, 85 IDENTICAL, 2 IDENTICAL-COMDAT-ORDER
(src/bringup/Group6_BikeRaceCreate.cpp, src/krusty2/krustyui.cpp) and 17
NAME-ONLY (the units that define or call a renamed slot:
FollowCameraConstructor.cpp, FollowCameraNearMisses.cpp, LayoutProbe.cpp,
KrustyBikeNearMisses.cpp, D3DIMSoultreeShadowNearMisses.cpp,
samples/physics/shadow/TerrainShadow.cpp, D3DIMSoultreeShadow.cpp,
SoulTreePhysics.cpp, Bike.cpp, KrustyBike.cpp, Vehicle.cpp, BikeCamera.cpp,
FollowCam.cpp, KrustyBikeCamera.cpp, src/krusty2/TerrainShadow.cpp,
VehicleCamera.cpp and VehicleMethods.cpp). There was no DIFF and no compile
failure, and no .bss or .data offset moved.

Negative controls:

- Without the map, VehicleMethods.obj gives DIFF (the `.text` COMDAT
  `?UnknownVirtualSlot52@Vehicle@@UAEHXZ` exists only in the old object), and
  D3DIMSoultreeShadow.obj gives DIFF in the relocations of its vtable
  `??_7D3DIMSoultreeShadow@@6B@`.
- A live change (`crashState == 0` to `== 1` in the new tree's
  `Vehicle::CanCrash`) gives DIFF in the bytes of `?CanCrash@Vehicle@@UAEHXZ`.

Fixture pins: whole-object and aggregate digests of NAME-ONLY units only, each
with unchanged section and relocation counts: Bike.cpp (two compile forms),
KrustyBike.cpp (two), Vehicle.cpp (two), SoulTreePhysics.cpp, FollowCam.cpp,
VehicleMethods.cpp, D3DIMSoultreeShadow.cpp, KrustyBikeNearMisses.cpp (two),
FollowCameraNearMisses.cpp (three), FollowCameraConstructor.cpp and
D3DIMSoultreeShadowNearMisses.cpp, in 14 fixture files and in
tests/test_bike_connections.py. Every occurrence of each old
digest was replaced (work/naming/repin.py, then work/naming/w16_repin3.py for
the pins repin.py cannot attribute: aggregate keys and digests inside test
modules). tests/test_vehicle_method_providers.py maps the new slot name
`CanCrash` to slot 52, as it does for the other named Vehicle slots.

### Slots

| Old name | New name | Class / slot / object_offset | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `SoultreePhysicsBaseObject::UnknownVirtualSlot27`, `KrustyBike::UnknownVirtualSlot27` | `StartWreck` | SoultreePhysicsBaseObject slot 27, object_offset 0 (KrustyBike 0x0048da00; the base entry is the folded empty stub 0x00464e90) | 2 | KrustyBike is the only override: it starts the wrecker's tumble (crash reason 9 or a running motion) or its animated wreck in the crash direction, then switches to the bike collision. Slot 28 (base and Vehicle) calls it once when the +0x138 flag is set and clears the flag; Bike's UpdateCrashState and Vehicle::CheckCrash set the flag on a crash. |
| `slot27Pending` (+0x138) | `wreckPending` | SoultreePhysicsBaseObject field | 2 | the flag above |
| `Vehicle::UnknownVirtualSlot52`, `KrustyBike::UnknownVirtualSlot52` | `CanCrash` | Vehicle slot 52, object_offset 0 (0x0040c8a0, KrustyBike 0x00495800) | 2 | Vehicle returns `crashState == 0`, KrustyBike also 0 for a remote bike. Its callers (Bike's collision callbacks 0x00500c00/0x00500c30 and Bike::ApplyCollisionEvent, KrustyBike's callback) use it to decide whether the hit runs UpdateCrashState. |
| `Vehicle::UnknownVirtualSlot77` | `IsPovHatPressed` | Vehicle slot 77, object_offset 0 (0x00529200, not overridden) | 2 | true when the argument is set and the active joystick's POV hat 0 angle is not -1 (centred); the throttle, brake and slot 78/79 input checks skip their joystick buttons while it holds |
| `ShadowReceiver::UnknownVirtualSlot27` and the D3DIMSoultreeShadow / TerrainShadow overrides | `IsShadowVisible` | ShadowReceiver slot 27, object_offset 0 (base 0x00468c90 return 1; 0x004468f0; 0x00508bc0) | 3 | ProjectedShadow::PrepareGeometry (0x004db000) asks each receiver first and skips it on 0. D3DIMSoultreeShadow tests the caster's bounds against the shadow camera's box (inShadowView); TerrainShadow tests the footprint's screen rectangle against the viewer (at least 10 x 5 pixels). |
| `ShadowReceiver::UnknownVirtualSlot28` and overrides | `UpdateTexelSize` | ShadowReceiver slot 28, object_offset 0 (base 0x004aa190 return 0; 0x00446bf0; 0x005097d0) | 3 | called next, result ignored; both overrides compute the shadow texture's texel size (g_d3dimShadowTexel, TerrainShadow::texelSize) |
| `ShadowReceiver::UnknownVirtualSlot29` and overrides | `NeedsShadowRender` | ShadowReceiver slot 29, object_offset 0 (base 0x00468c90 return 1; 0x00446c30; 0x005099c0) | 3 | its result is OR'd into dirtyFlags, which makes PrepareGeometry render the shadow and run slot 30 (BuildShadowVertices). D3DIMSoultreeShadow tests the render camera (inCameraView); TerrainShadow returns whether it gathered any height-field cells. |
| `FollowCamera::UnknownVirtualSlot50` (pure), `VehicleCamera::`, `BikeCamera::` | `GetOnboardEyePosition` | FollowCamera slot 50, object_offset 0 (__purecall; 0x0052cb80; 0x00417290, which KrustyBikeCamera inherits) | 2 | ComputeCameraPosition (0x00464b30) takes it as the camera position in state 3, the state in which Tick hides the subject and applies GetRoll. BikeCamera returns the rider's "Head" node position (literal "Head"), VehicleCamera the vehicle's position raised by 5. |
| `FollowCamera::UnknownVirtualSlot55`, `KrustyBikeCamera::` | `IsLookBackHeld` | FollowCamera slot 55, object_offset 0 (0x00464ea0, 0x00498080) | 2 | while it returns nonzero, FollowCamera::Tick (0x00465c20, call at 0x00466859) saves the view and switches to state 6 with ApplyReverseViewPreset, restoring it on release. FollowCamera reads keyboard code 0x38, KrustyBikeCamera control 0x0b. |
| `FollowCamera::UnknownVirtualSlot56`, `KrustyBikeCamera::` | `IsTargetViewHeld` | FollowCamera slot 56, object_offset 0 (0x00464ec0, 0x004980a0) | 3 | while it returns true, Tick (call at 0x00466740) saves the view and switches to state 7 with LookAtTargetPoint, restoring it on release. FollowCamera reads keyboard code 0x2a, KrustyBikeCamera control 0x0a with extra airborne conditions. |

Views (same slot index and object_offset 0, names only):

| Old name | New name | Class / slot / object_offset | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `UnknownBikeRaceRacer::UnknownRacerVirtualSlot27`, `52`, `77` (BikeRace.h) | `StartWreck`, `CanCrash`, `IsPovHatPressed` | `UnknownBikeRaceRacer` own vtable as `KrustyBike` | 2 | Wave 15's racer view rule |
| `UnknownFollowedRacerSlots::UnknownVirtualSlot27` (FollowRacerNearMisses.cpp) | `StartWreck` | as `KrustyBike` slot 27 | 2 | Wave 15's racer view rule |
| `UnknownScenePhysicsBody::UnknownVirtualSlot27` (SceneManager.cpp), `TireVehicle::UnknownVirtualSlot27` (Tire.h) | `StartWreck` | SoultreePhysicsBaseObject slot 27 views at object_offset 0 | 2 | their slots 0-25 and 28 on already carry SoultreePhysicsBaseObject's names in the same order |

Left as placeholders:

- GameObject slots 9 and 19 and Game slot 12: no class overrides slot 9 and
  only GameObject's own child walk calls it; slot 19's only overrides are the
  `return 0` bodies of Terrain (0x00507920) and ShadowCamera (0x004da550),
  and its only caller is Game slot 12, which no retail code calls (neither
  MainWindowProc 0x004a0d50 nor ControlInterface::DispatchInput 0x0043cf00).
  The GameObject and game views keep them too, and slot 0 stays a placeholder
  in the views (Waves 4 and 12).
- SoultreePhysicsBaseObject slot 26: empty in every class (0x00464e90); its
  two call sites (after IntegrateMotion, and after placement in the AI frame)
  name no single role. So `UnknownRacerVirtualSlot26` and the views' slot 26.
- Vehicle slots 78 and 79: no retail caller; they read keys 0x1f/0x2d and
  joystick buttons 3/4, which name no action. So `UnknownRacerVirtualSlot78`
  and `79`.
- PhysicsBody slots 31 and 32: not overridden, no caller found; they store
  `field_0x180` and `field_0x184`, which have no reader evidence.
- UIDialog slot 30 (calls the +0xd4 callback), BackgroundImage slot 27 (the
  shared `return 1` body) and BaseQuarryEvent slots 28, 32 and 34 (shared
  empty bodies): not overridden, and the call sites name no role.
- `UnknownBikeRaceCharacter` slots: D3DIMSoultreeCharacter's own slots were
  still `CharacterVirtualSlotN` / `D3DIMVirtualSlot11` placeholders (named in
  Wave 17).
- The GridEntry views (`UnknownKrustyVcrRecord`, `UnknownBikeRaceNetPlayer`):
  their `networkPlayerId` already says what GridEntry's `playerId` says, and
  `UnknownGridEntry` already uses GridEntry's names.
- `UnknownMethodN` (COM interfaces in GUIManager.h and MSZoneInterface.cpp;
  all but MSZoneInterface's named in Wave 17)
  and the folded-stub names (`UnknownFunction4de580`, `UnknownFunction464e80`,
  `UnknownFunction464e90`): no literal names them.

## Wave 17: Character slots, COM method names and view merges

Wave 17 names D3DIMSoultreeCharacter's primary slots and carries them to the
character views. It gives the COM interface views their SDK method names and
tries eight view merges, smallest first. `git grep -ohE
'\bUnknown[A-Z][A-Za-z0-9_]*' -- src samples` fell from 496 unique names and
3526 uses to 466 and 3350. Counted the same way, `UnknownMethodN` fell from
154 uses to 17, the MSN Zone score interface's. `CharacterVirtualSlotN`,
`ModelVirtualSlotN`, `D3DIMVirtualSlot11` and `ApplyPoseListSlotN` fell from
173 uses to none. `field_0x` lines stay at 1879.

Method: the slot renames are scoped by class and use the Wave 16 tools
(work/naming/w17_char.json, w17_editsA.py, w17_editsA2.py), and the COM names
use work/naming/w17_com.py. Each merge is one script (work/naming/w17_m1.py to
w17_m4.py) that edits the view out, drops casts made redundant and renames the
decorated consumers. The comparer builds every unit in src, samples and
tests/fixtures whose include closure reaches a changed file. It builds each
unit once from the previous commit (work/naming/mkold.py, which restores the
changed files from git with the checkout's CRLF) and once from the edited
tree.

The comparer gained one verdict, NAME-ONLY-LABELS. VC6 names a goto label
`$<label>$<counter>` (storage class 6, no bytes), and the counter moves when a
header declares one name more or fewer. When an object is equal only after
these counters are renumbered by first appearance on both sides, the verdict
is NAME-ONLY-LABELS. Every byte, section flag and relocation target still has
to match. The whole-object test pins hash only external and section symbols,
so these units need no repin.

Result (cumulative, every unit whose closure reaches one of the 81 changed
files, from bb33e20f to the final tree, map work/naming/map-final.json with 18
entries): 318 units, 263 IDENTICAL, 5
IDENTICAL-COMDAT-ORDER (DlgProcsNearMisses.cpp, Group4_DlgMain.cpp,
Group6_BikeRaceCreate.cpp, dlgprocs.cpp, ProCircuitProcs.cpp), 15 NAME-ONLY
(the units that define or call a renamed Character slot: LayoutProbe.cpp,
CharacterMotionStart.cpp, samples Motnctrl.cpp, WreckerNearMisses.cpp,
CollisionCharacter.cpp, D3DIMSoultreeMotnctrl.cpp, Motnctrl.cpp,
SoulTreePhysics.cpp, Bike.cpp, KrustyBike.cpp, Vehicle.cpp,
CharacterDefaults.cpp, Wrecker.cpp and the fixtures character_defaults.cpp and
character_motion_start_compare.cpp) and 35 NAME-ONLY-LABELS (the units that
include Track.h, and krustyui.cpp). There was no DIFF and no compile failure, and no .bss or
.data offset moved.

Negative controls:

- Without the map, samples/physics Motnctrl.obj gives DIFF in the relocations
  of the vtable `??_7Character@@6B0@@`, and Wrecker.obj gives DIFF in the
  relocations of `?EndWreck`. Without the map, the Track.obj of the FileStream
  merge gives DIFF: the COMDAT `?FreeNodeArray@...PAVUnknownStream@@...` exists
  only in the old object.
- A live change (`motionTime = 0.0f` to `1.0f` in the new tree's
  Motnctrl.cpp) gives DIFF in the bytes of `??0Character@@QAE@H@Z`. The same
  control was rerun after the label pass was added and still gives DIFF.

Fixture pins: whole-object and aggregate digests of NAME-ONLY units only, each
with unchanged section and relocation counts: Bike.cpp, KrustyBike.cpp,
Vehicle.cpp, SoulTreePhysics.cpp, D3DIMSoultreeMotnctrl.cpp, Wrecker.cpp,
KrustyBikeNearMisses.cpp, WreckerNearMisses.cpp, samples Motnctrl.cpp and
CharacterMotionStart.cpp. They live in 12 fixture files and in the digest
tuples of tests/test_bike_connections.py (work/naming/repin.py,
then work/naming/w17_repinA.py and w17_repinA2.py). The two merges changed no
pinned digest.

### Slots

| Old name | New name | Class / slot / object_offset | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `CharacterVirtualSlot0` | `BuildModel` | Character slot 0, object_offset 0 (0x00464e90 empty stub; D3DIM 0x00445a70) | 2 | D3DIM loads "Base Character Frame" and the character model; slot 1 calls it first |
| `CharacterVirtualSlot1` | `LoadFromSlt` | Character slot 1 (0x004a6930, not overridden) | 2 | reads the .slt "General info" keys, then calls slot 0, slot 2, LoadMotions and ApplyRestPose |
| `CharacterVirtualSlot2` | `CaptureRestPose` | Character slot 2 (0x00464e90; D3DIM 0x00445fc0) | 2 | D3DIM stores every node's current pose in poseList, the rest pose |
| `CharacterVirtualSlot3` | `CaptureFramePoses` | Character slot 3 (0x00464e80; D3DIM 0x00446110) | 2 | CaptureMotion's per-frame call; D3DIM overwrites the frame's records with the live node poses |
| `CharacterVirtualSlot4` | `ApplyPose` | Character slot 4 (0x004a6ba0; D3DIM 0x00446210) | 2 | applies one pose record to its node under the per-row enables |
| `CharacterVirtualSlot5` | `ApplyMirroredPose` | Character slot 5 (0x004a6ba0; D3DIM 0x00446300) | 2 | the same, through mirrorMap |
| `CharacterVirtualSlot6` | `ApplyFullPose` | Character slot 6 (0x004a6ba0; D3DIM 0x00446480) | 2 | ignores applyRotation/applyTranslation; the rest-pose path |
| `CharacterVirtualSlot7` | `AdvanceMotionInterpolated` | Character slot 7 (0x004a70c0, not overridden) | 2 | per-frame playback; the float argument is added to motionTime (+0x10) and the frames are interpolated |
| `CharacterVirtualSlot8` | `CopyStateFrom` | Character slot 8 (0x004a98b0; D3DIM 0x00445e70) | 2 | copies another character's motion state, names and rest pose, then calls slot 9 |
| `CharacterVirtualSlot9` | `CopyModelFrom` | Character slot 9 (0x00464e80; D3DIM 0x00445ec0) | 2 | D3DIM clones the other character's node model |
| `CharacterVirtualSlot10` | `DumpNodeTransforms` | Character slot 10 (0x00464e90; D3DIM 0x00446520) | 2 | D3DIM formats a "Position/Orientation Data" line per node (the output is stripped) |
| `CharacterVirtualSlot11`, `D3DIMVirtualSlot11` | `LoadCharacter` | D3DIMSoultreeCharacter slot 11, object_offset 0 (0x00445680) | 2 | loads the character resource and returns it, or releases itself and returns 0 when the resource is missing |
| `ApplyPoseListSlot4`, `ApplyPoseListSlot6` | `ApplyPoseList`, `ApplyFullPoseList` | non-virtual Character helpers 0x004a8a80, 0x004a8ac0 | 2 | they apply a pose list through slot 4 or slot 6 |

Views (same slot index and object_offset 0, names only; the objects are
D3DIMSoultreeCharacters): `UnknownBikeRaceCharacter` (BikeRace.h),
`UnknownKrustyUICharacter` and KrustyUI's model view (`ModelVirtualSlotN`).

### COM methods

| Interface view | SDK interface | Slots declared | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `DirectDraw` (RenderInterfaces.h) | IDirectDraw7 | 28 | 1 | IID_IDirectDraw7 and the DirectDrawCreateEx import; every decoded index and argument count agrees |
| `Direct3D` | IDirect3D7 | 7 | 1 | IID_IDirect3D7 |
| `UnknownDirectInput`, `DirectInputDevice` (PCInputDevice.h) | IDirectInput7A, IDirectInputDevice7A | 10, 26 | 1 | IID_IDirectInput7A 0x005569e0, IID_IDirectInputDevice7A 0x00556a50 |
| `AMMultiMediaStream`, `DirectDrawMediaStream` (MediaControl.h) | IAMMultiMediaStream, IDirectDrawMediaStream | 26, 14 | 1 | IID_IAMMultiMediaStream 0x00558ed0, IID_IDirectDrawMediaStream 0x00558e90 |
| `UnknownGuiDirectDraw`, `Direct3DDevice`, `DirectDrawSurface`, `UnknownGuiSurface`, `DirectDrawClipper`, `UnknownGuiClipper`, `DirectDrawPalette`, `DirectDrawGammaControl`, `DirectDrawStreamSample` | IDirectDraw7 (GUIManager's two-method view), IDirect3DDevice7, IDirectDrawSurface7, IDirectDrawClipper, IDirectDrawPalette, IDirectDrawGammaControl, IDirectDrawStreamSample | the remaining `UnknownMethodN` | 2 | created by a confirmed interface's method; there is no own IID literal, but the indices and argument counts agree with the SDK order |

All 137 renamed slots keep their index. Every slot that was already named
agrees with the same SDK tables.

### Merges

| View | Into | Result |
| --- | --- | --- |
| `UnknownKrustyUIContext` (krustyui.cpp) | `TextureContext` | merged (6604ab6b). It is KrustyUI's copy of Game+0x1c..+0x33, with TextureContext's six fields at the same offsets. 1 unit, NAME-ONLY: only the label `$found$` in PickRandomRacers moved. |
| `UnknownStream` (Track.h) | `FileStream` | merged (e77fe250). Track::FreeNodeArray (0x00515e70) receives the loader's FileStream, and the forward-declared view only forced 14 casts in LoadTrack. 181 units: 143 IDENTICAL, 3 IDENTICAL-COMDAT-ORDER, 35 NAME-ONLY-LABELS. |
| `UnknownCursorAnimation` (GUIManager.h) | `UIAnim` | blocked: samples/race/BikeRaceNearMisses.cpp gives DIFF in the bytes of `?CreateRacers@BikeRace@@...`. That sample includes GUIManagerCore.h before bikerace.cpp, and BikeRace's register allocation is sensitive to the declarations before it (Wave 8). The other 85 units were IDENTICAL or name-only. The diff is work/naming/w17_m3_blocked.diff. |
| `UnknownTexturePalette` (TextureMap.h) | `ColorMapper` | blocked: 148 units, 3 DIFF and 3 COMPILE-FAIL. Terrain.cpp's `Render3D` swaps the order of its `g_terrainRender3DTicks` and `g_terrainPrepareGeometryTicks` references, TextureCache.cpp's `DrawSelection` grows 4 bytes before its `__ftol` calls, and BikeRaceNearMisses' CreateRacers changes as above. PCTexMap.cpp, PCTextureMapNearMisses.cpp and TextureClone.cpp read `colorMapper->indexFrom555`/`entries` and would need Quantize.h. The new BikeRaceNearMisses object is identical to the one from the CursorAnimation attempt, so CreateRacers reacts to one struct fewer, not to which struct. The diff is work/naming/w17_m4_blocked.diff. |
| `UnknownTimer` (TextureMapManager.h) | `PeakHold` | merged 2026-11-28 with the OptionProcs.h and soultree-surface folds ("Three deferred views retired"). Earlier: [PEAKHOLD](PEAKHOLD.md) records that both the alias and the moved view changed strict Scene::ReadLight from 2102 to 2065 matching positions. Retried 2026-11-25 (histories typed `PeakHold`, TextureHistoryTimer.cpp dropped as a duplicate of PeakHold.cpp's constructor): ReadLight stays strict, but Terrain.cpp (Terrain.h already includes PeakHold.h) loses the view's declarations and strict `Terrain::Render3D` (0x00506220) leaves its declaration-count window. With k typedefs prepended it is strict at k = 2..5 and 8, not at k = 0, 1, 6 or 7. BikeRace::CreateRacers also flips. Probe: work/tmp-audit/render3d.sh. Alone it still moves CreateRacers (13394); with the other two folds every window holds. |
| `UnknownGuiControl` (GUIManager.h) | `UIControl` | blocked: the view's +0x210/+0x214 (acceptedCharacters, caretRect) are UIEditBox fields, and `LeaveHover`/`KillFocus` take `int` in UIControl and its six overrides but the view in GUIUser. |
| `UnknownEcoTrackGame` (EcoSystem.h) | `TrackGame` | blocked: TrackGame's display is a PCVideoCard. The view's +0x28 colorKeyFormat is element 5 of `VideoCard::field_0x14[16]` and +0x1c0 capabilityBits is inside `PCVideoCard::field_0x1c0[]`, so the PCVideoCard fields must be split first. The EcoSystem units would also need TrackGame.h. |
| `UnknownSoultreeNodeView` (bringup, D3DIMSoulTreeNearMisses) | `SoultreeObject` | blocked: the view takes and returns Vector3 by pointer where SoultreeObject uses `Vec3&` and returns Vec3, so the call sites would need conversions. Its comment also records that more declarations in D3DIMSoulTree.h change SceneManager.cpp 0x004eb570. |
| `UnknownEventRacer`, `UnknownBikeRaceRacer` | `KrustyBike` | not attempted (out of scope unless the rest was done). Both have a virtual GameObject base and BikeRace.h is scheduling-sensitive. |

Left as placeholders:

- PhysicsBody `field_0x180`/`field_0x184` and slots 31 and 32: still no
  reader of the fields and no caller of the slots.
- UIDialog slot 30: it calls the +0xd4 callback, and no caller of the slot
  names a role.
- MSZoneInterface's `UnknownZoneScore` methods 3 to 5: its IID
  3FAF0AFD-B48B-11D2-8A51-00C04F8EF4E9 is not a public SDK interface.

## Wave 18: the declaration count behind the blocked view merges

Wave 18 asked why removing one view struct changes
`?CreateRacers@BikeRace@@...` (0x00419970) and whether a readable source form
keeps it stable, so the three view merges blocked in Wave 17 can proceed.
The answer is the declaration-count tie-break of
[OPERAND_ORDER.md](compiler/OPERAND_ORDER.md) section 2, and no merge could be
kept: every candidate also moves at least one other exact or pinned function.
No source file changed. `git grep -ohE '\bUnknown[A-Z][A-Za-z0-9_]*' -- src
samples` stays at 466 unique names and 3350 uses.

### Characterisation

Method: work/w18/probe.py compiles a wrapper that is a prefix file followed by
`#include "<unit>"`, with the unit's own profile. work/w18/gen.py writes
prefixes of k declarations of one kind. work/w18/bscan.py `base UNIT` keeps
the unit's whole object for k = 0..63 typedefs. `fit UNIT MAP` then finds
the k at which a candidate tree's object equals the base object under the
proof map, which is the candidate's counter shift.

Measured on samples/race/BikeRaceNearMisses.cpp, which includes
GUIManagerCore.h and the canonical headers before bikerace.cpp:

- The order at body offset 0x21a is the only difference. That is
  `xor edi,edi; mov ebx,1` (retail, 13,396 of 13,428 strict bytes) against
  `mov ebx,1; xor edi,edi` (the current sample, 13,390). It depends only on
  k mod 64. Over 131 typedef counts the outcome has exact period 64:
  `MMMMMMXXXMXXMMMMMMXMMXMXXXMMMMXXXXMXMXMMMMXXMXMMMXXMMMXXMMMMMXMM`
  (k = 0 first; M is the current order, X the retail order). The
  whole-object scan gives the same pattern, so CreateRacers is the only
  sensitive function in that object.
- Weights, in typedefs:
  - typedef, forward declaration of a new name, function declaration, extern
    variable, class member, enumerator: 1 each;
  - one-enumerator enum: 2;
  - class or struct definition: 8 plus 1 per member;
  - first class with an inline constructor: 11, later ones: 10;
  - redeclaration of an existing name: 0.

  These are the half-units of section 2.1. Name length, the environment,
  `/Z7`, `/Zi` and no debug information do not matter, and neither does
  anything after the function. Shifts add across header positions.
- KRUSTYBIKE.md#bikerace-received-state-and-recorder-connections said the order depends only on how many
  inline-bearing classes the unit declares. That is a special case: any
  declaration counts by its weight.
- Wave 17's two merges shift the sample as follows:
  - the CursorAnimation merge (`UnknownCursorAnimation` -> `UIAnim`) by -15:
    UIDialog.h's forward declaration -1 and GUIManager.h's 6-member struct
    -14;
  - the TexturePalette merge by -15: the 8-member struct -16 and
    `class ColorMapper;` +1.

  Alone, either one lands k = 49, which is X. Together they land k = 34,
  which is M.

The forms tried for the CursorAnimation merge all give X, as the weights
predict:

- a `typedef UIAnim UnknownCursorAnimation;` alias;
- a `class UIAnim;` forward declaration;
- keeping `struct UnknownCursorAnimation;`;
- dropping GUIManagerCore.h's forward declaration.

Only keeping a struct definition gives M, even an empty
`struct UnknownCursorAnimation {}`, and that would be a padding declaration.

The counter is per unit and per function, so one edit is a different lottery
in every unit it reaches. Base tables at 28aaba41 (whole object equal to the
k = 0 object, `=`):

| Unit (sensitive function) | k = 0..63 |
| --- | --- |
| BikeRaceNearMisses.cpp (CreateRacers) | `======DDD=DD======D==D=DDD====DDDD=D=D====DD=D===DD===DD=====D==` |
| Group6_BikeRaceCreateRacers.cpp (CreateRacers) | `===DDDDDDD====DD===DDDD=DDD===D==DD==DDDD=DDDD=====DD====DDD==D=` |
| Terrain.cpp (Render3D 0x00506220, exact) | `=DDDDD==DDDDDDD====D==DDDD==DDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDD=` |
| TextureCache.cpp (DrawSelection 0x0050ef70, exact) | `======DDD===========DDDD==========DDDDDDDDDDDDDDDDDDDDDDDDDDD===` |
| tests/fixtures/edit_box_draw_compare.cpp (Setup) | `===================================DDDDDDDDDDDDDD=D=D==D========` |
| gameui.cpp, GameUiNearMisses.cpp | all `=` |

Terrain's Render3D is exact only at k in {63, 0, 6, 7, 15..18, 20, 21, 26,
27}. That set replaces the windows that compiler/OPERAND_ORDER.md section 2.3
recorded before later header changes. Any edit before it that shifts its
count by 1 to 5 or by -2 to -36 swaps its two tick loads.

Allowed levers are the ones section 2.3 already names: function order that
follows retail addresses, and dropping includes a unit does not use. Neither
applies here:

- Terrain.cpp's two definitions before Render3D are already in retail order.
- Terrain.cpp reads `PCVideoCard::driverGuidText` and includes Quantize.h
  itself.

So no meaningful source form keeps every unit stable, and padding
declarations are excluded (AGENTS.md).

### Merges

Proof: work/naming/proof.py over every unit whose include closure reaches a
changed file, old tree 28aaba41 (work/w18/runproof.sh).

| View | Into | Result |
| --- | --- | --- |
| `UnknownCursorAnimation` (GUIManager.h) | `UIAnim` | blocked. 86 units: 63 IDENTICAL, 6 IDENTICAL-COMDAT-ORDER, 4 NAME-ONLY, 12 NAME-ONLY-LABELS, 1 DIFF. The DIFF is BikeRaceNearMisses' CreateRacers (shift -15, k = 49). That DIFF is the retail order: match_one gives 13,396 strict bytes instead of 13,390. The merge improves the unadmitted sample, but it changes its pinned CreateRacers fingerprint (test_race_connections.py), so the strict rule keeps it out. Diff: work/naming/w17_m3_blocked.diff. |
| `UnknownTexturePalette` (TextureMap.h) | `ColorMapper` | blocked. Alone, it fails 149 units: DIFF in the sample's CreateRacers, Terrain's Render3D relocations (shift -16, k = 48), ManagedTextureGroup's DrawSelection bytes and GameUi/GameUiNearMisses' `?Tick@UIDialog@@` relocations. Together with the CursorAnimation merge (work/w18/m3m4.diff) the sample and both GameUi units pass. 192 units: 138 IDENTICAL, 5 IDENTICAL-COMDAT-ORDER, 11 NAME-ONLY, 30 NAME-ONLY-LABELS. The combination still fails: Group6_BikeRaceCreateRacers.cpp's CreateRacers bytes (shift -30), Terrain's Render3D (still -16) and DrawSelection (-16 or -30) give DIFF, and so does edit_box_draw_compare's Setup. PCTexMap.cpp, PCTextureMapNearMisses.cpp and TextureClone.cpp fail to compile without Quantize.h. Terrain already includes Quantize.h, so its -16 is the same whether TextureMap.h forward-declares ColorMapper or includes Quantize.h, and a typedef alias gives -15. No form reaches Terrain's window. |
| `UnknownEcoTrackGame` (EcoSystem.h) | `TrackGame` | blocked at the prerequisite split. +0x1c0 is DDCAPS `dwCKeyCaps`: the DDCAPS block starts at +0x1b4, and the block's `dwVidMemTotal` lands on `driverVideoMemory` +0x1f0. Splitting `PCVideoCard::field_0x1c0[]` into `unsigned int driverColorKeyCaps; unsigned char field_0x1c4[...]` adds one member. 236 units: 190 IDENTICAL, 7 IDENTICAL-COMDAT-ORDER, 38 NAME-ONLY-LABELS, and DIFF in Terrain's Render3D relocations (shift +1). Diff: work/w18/b3split.diff. +0x28 cannot be split at all: it is element 5 of `VideoCard::field_0x14[16]`, which TextureMapManager.cpp indexes by texture kind. The view's `colorKeyFormat` name also conflicts with that per-kind role, so +0x28 needs its own evidence first. |
| `UnknownEventRacer`, `UnknownBikeRaceRacer` | `KrustyBike` | not attempted (the brief's condition was not met). |

Negative controls (CursorAnimation merge, old 28aaba41, units GUIManager.cpp
and UIDialogTick.cpp):

- With work/w18/map-m3.json both are NAME-ONLY.
- Without the map, GUIManager.cpp gives DIFF: the COMDAT
  `?SetAnimation@GUICursor@@QAEXPAUUnknownCursorAnimation@@@Z` exists only
  in the old object. UIDialogTick.cpp gives DIFF in the relocations of
  `?Tick@UIDialog@@UAEHM@Z`.
- A live change in the new tree (`currentFrame = 0` to `1` in
  GUICursor::SetAnimation) gives DIFF in the bytes of
  `?SetAnimation@GUICursor@@QAEXPAVUIAnim@@@Z`. UIDialogTick.cpp stays
  NAME-ONLY.

No fixture was repinned.

Follow-up (2026-11-13): the `PCVideoCard::field_0x1c0[]` split is on main as
`unsigned int driverColorKeyCaps; // +0x1c0` (DDCAPS `dwCKeyCaps`, tier 2:
the DDCAPS block starts at +0x1b4 and EcoSystem.cpp tests bit 8 there). The
Render3D change it causes is the one retail needs: the physics runner row
0x00506220 (src/krusty2/targets.json) went from 3171/3173 to
strict exact, and the Terrain.cpp calibration rows stayed exact. Other units
that include the header differ only in `$L`/`$T` label numbers or RTTI
COMDAT order. `UnknownEcoTrackGame::display->capabilityBits` can now become
`driverColorKeyCaps`; the +0x28 `colorKeyFormat` part of that merge is still
blocked as described above.
Resolved (2026-11-28): the view's +0x10 object is Game::renderTarget, not the
PCVideoCard (Game+0x0c), so EcoSystem's +0x1c0 bit 8 is PCRenderTarget::triTextureCaps
and +0x28 is RenderTarget::surfacePixelFormat. The DDCAPS reading of PCVideoCard+0x1c0
still rests on the block layout, not on EcoSystem.cpp; see the retired-view table.

## Wave 19: SDK layouts, scene sections, helpers and messages

Wave 19 names the long tail of distinct `Unknown*` types and helpers that are
not views of named classes. It skips `UnknownVirtualSlotN`, `UnknownMethodN`,
the shared stubs, `UnknownPodium*`, statics and the types of statics. Names
only: no declaration, typedef, forward declaration or member was added or
removed. `git grep -ohE '\bUnknown[A-Z][A-Za-z0-9_]*' -- src samples` fell
from 466 unique names and 3350 uses to 394 unique names and 2947 uses. `field_0x` lines fell
from 1879 to 1872 (1998 to 1991 occurrences).

Method: work/naming/w19/triage.py lists each name's definitions and the
comments before them, show.py prints the bodies, strs.py finds a literal in
mcm2.exe's .rdata/.data and the retail instructions that reference it, and
coll.py counts a candidate name across the tracked tree. The renames are the
maps work/naming/w19/map-A.json, map-B.json, map-D.json, map-E.json and
map-E2.json, applied with work/naming/rename.py (map-E2 excludes
InGameProcs.cpp), and the field renames are work/naming/w19/fields.py. A new
name that two units define locally replaces one old name shared by exactly
those definitions, so no unit gains a second definition. The field leads came
from work/naming/classreads.py v2 (`layouts`, then `scan`).

Result (every unit whose closure reaches one of the 96 changed files,
from 664e1883 to the final tree, map work/naming/w19/map-wave19.json with 73
entries): 307 units, 292 IDENTICAL, 6 IDENTICAL-COMDAT-ORDER
(DlgProcsNearMisses.cpp, Group4_DlgMain.cpp, Group5_PCBailoutDlg.cpp,
Group6_BikeRaceCreate.cpp, krustyui.cpp, OptionProcs.cpp) and 9 NAME-ONLY
(MSZoneInterface.cpp, PCControl.cpp, PCInputDeviceType.cpp,
Parameterblocks.cpp, TrackGame.cpp, TrackOverlay.cpp and the fixtures
media_control_open_compare.cpp, primary_sound_format_compare.cpp and
race_sound_refill_compare.cpp: the units whose decorated names carry a
renamed type). There was no DIFF and no compile failure, and no .bss or
.data offset moved. No unit is NAME-ONLY because of a helper or field
rename.

Negative controls:

- Without the map, PCControl.obj gives DIFF in the relocations of
  `?CreateDevices@PCControlInterface@@UAEHXZ`.
- A live change (`return 1` to `return 2` after "GUID_ConstantForce" in the
  new tree's PCControl.cpp, work/naming/w19/live.py) gives DIFF in the
  bytes of `?GetForceFeedbackEffectName@@YAHUGuid@@PAD@Z`.

Fixture pins: whole-object digests of NAME-ONLY units only, each with
unchanged section and relocation counts: TrackOverlay.cpp in
chat_name_tag_objects.json, stats_standings_objects.json,
clipper_global_objects.json and visibility_connections_objects.json, and
TrackGame.cpp in startup_list_objects.json (work/naming/repin.py; the two
canonical TrackOverlay records by hand after the same check). The
mangled names in the bindings of MSZoneInterface, TrackGame, PCControl,
PCJoystickDevice, Parameterblocks and TrackOverlay and in
tools/run_calibration.py were renamed with the types.

### Types

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `UnknownDirectInput` | `DirectInput7` | 1 | IID_IDirectInput7A `0x005569e0`, passed to `DirectInputCreateEx`; the view's ten slots are the SDK's IDirectInput7A order (Wave 17). |
| `UnknownDirectPlay4A`, `UnknownDirectPlayLobby3A` | `DirectPlay4A`, `DirectPlayLobby3A` | 1 | IID_IDirectPlay4A `0x005567b0` and IID_IDirectPlayLobby3A `0x00556870`; MSZoneInterface::SetDirectPlay (`0x004aa350`) stores both. |
| `UnknownEnumerateEx` | `DirectDrawEnumerateExFunction` | 1 | The typedef of the pointer `GetProcAddress(library, "DirectDrawEnumerateExA")` returns (PCVideoCard.cpp). |
| `UnknownDeviceObjectData`, `UnknownEffectParams`, `UnknownEffectInfo`, `UnknownDeviceInstance`, `UnknownObjectInstance`, `UnknownDataFormat`, `UnknownDeviceCaps`, `UnknownInputProperty`, `UnknownInputPropertyRange`, `UnknownEnvelope`, `UnknownPeriodic`, `UnknownJoystickState` | `DIDeviceObjectData`, `DIEffect`, `DIEffectInfo`, `DIDeviceInstance`, `DIDeviceObjectInstance`, `DIDataFormat`, `DIDevCaps`, `DIPropDword`, `DIPropRange`, `DIEnvelope`, `DIPeriodic`, `DIJoyState` | 2 | PCInputDevice.h and PCJoystickDevice.h: each layout and size is the DirectInput 7 structure the call that fills it takes (GetDeviceData, CreateEffect, GetEffectInfo, EnumDevices, EnumObjects, SetDataFormat with `c_dfDI*`, GetCapabilities, Get/SetProperty with DIPROP_* headers, GetDeviceState). `c_dfDIKeyboard`/`c_dfDIMouse`/`c_dfDIJoystick` are `extern "C"`, so their decorated names do not carry the type. |
| `UnknownDeviceIdentifier`, `UnknownBltFx`, `UnknownEnumCallback`, `UnknownViewport`, `UnknownScreenVertex`, `UnknownMediaSurfaceDesc` | `DDDeviceIdentifier2`, `DDBltFx`, `DDEnumCallback`, `D3DViewport7`, `D3DTLVertex`, `DDSurfaceDesc` | 2 | The 0x430-byte GetDeviceIdentifier record, the Blt effects record, the DirectDrawEnumerateA callback, the SetViewport record, the FVF 0x1c4 vertex and MediaControl's 0x6c-byte (DirectX 6) surface description. Earlier waves' convention: `DDSurfaceDesc2`, `DDSCaps2`, `DDPixelFormat`. |
| `UnknownFogBackdropVertex` | `FogBackdropVertex` | 3 | Fog.cpp's backdrop vertex; it is the D3DTLVERTEX layout, but PCVideoCard.cpp's `D3DTLVertex` is a separate local definition, so the role name avoids two definitions of one name. |
| `UnknownLogFont`, `UnknownTextExtent`, `UnknownMemoryStatus`, `UnknownWaveFormat`, `UnknownPaletteEntry` | `LogFont`, `Win32Size`, `MemoryStatus`, `WaveFormatEx`, `PaletteEntry` | 2 | The CreateFontIndirectA record (0x3c bytes, defined in TrackOverlay.cpp), GetTextExtentPoint32A's SIZE, GlobalMemoryStatus's record (one stand-in, `src/sdk/MemoryStatus.h`), the WAVEFORMATEX the primary buffer's SetFormat takes, and the PALETTEENTRY table. Win32Size follows Wave 14's `Win32Rect`. |
| `UnknownEaxListenerParameters` | `EaxReverbProperties` | 2 | The 16-byte {environment, volume, decayTime, damping} record RaceSound passes to PCSoundInterface `0x004bed40` (for example environment 9, volume 0.361, decay 7.0, damping 0.332): EAX 1.0's EAX_REVERBPROPERTIES. |
| `UnknownLobbyGetProperty`, `UnknownLobbyGetPropertyResponse` | `DPLMsgGetProperty`, `DPLMsgGetPropertyResponse` | 2 | MSZoneInterface.cpp's lobby messages type 7 and type 8: DPLMSG_GETPROPERTY and DPLMSG_GETPROPERTYRESPONSE. |
| `UnknownQuarryLeaveMessage` (QuarryStuntEvent.cpp), `UnknownPlayerLeftMessage` (SelectGamePicProcs.cpp only) | `DPMsgDestroyPlayerOrGroup` | 2 | System message 5 is DPSYS_DESTROYPLAYERORGROUP; both views read the player id at +0x08 (dpId) and leave +0x04 (dwPlayerType). Neither unit includes the other. |
| `UnknownChatMessage`, `UnknownKickMessage`, `UnknownLobbyStartMessage`, `UnknownLoadFailedMessage` | `ChatMessage`, `RemovePlayerMessage`, `LobbyStartMessage`, `LoadFailedMessage` | 3 | Application messages 0x85 (chat text), 0x8e (the removed player's id), 0x83 (the 0x8d8-byte race start with the racer slots) and 0xcc (a race failed to load), named after the handlers that read them. |
| `UnknownSceneLight`, `UnknownSceneEnvironment`, `UnknownSceneFog`, `UnknownSceneBuffer`, `UnknownSceneCaster` | `SceneLight`, `SceneEnvironment`, `SceneFog`, `SceneStaticModels`, `SceneStaticModel` | 2 | The .scn sections the loaders read into Scene+0xac, +0xa4, +0xb0 and +0xb8: "Light%d" (`0x00572f54`), "Environment" (`0x00573300`), "Fog" (`0x00573060`), "StaticModels" (`0x005735f8`) with one "Model%d" (`0x0057359c`) element each. |
| `UnknownParameterValue`, `UnknownParameterSection` | `ParameterValue`, `ParameterSection` | 2 | Parameterblocks.cpp's parsed row value (0 int, 1 float, 2 string) and its 0x40c-byte section index (stream offset, line count, name). |
| `UnknownHiResMeterEntry` | `HiResMeterTimer` | 2 | HiResMeter's `timers[50]`; the columns are slot 10's "MS Timers [...]" literal (`0x0056c4ec`). |
| `UnknownGameUiSection` | `DialogSection` | 2 | UIDialog+0x9cc: one 0x3c-byte .dtm section per name, its kind set by the "Set_*" markers (Wave 12's `sectionKind`). |
| `UnknownTrackRecordRow`, `UnknownRaceSoundChannel`, `UnknownSoundFade`, `UnknownRecorderThreadParameters`, `UnknownGauge` | `TrackRecordRow`, `EngineSoundChannel`, `SoundFade`, `RecorderThreadParameters`, `GaugeNeedle` | 3 | The track-record list row, RaceSound's eleven per-racer engine channels, PCAudio's volume fade, what 0x004e7a90 passes to the recorder's worker thread, and InstrumentOverlay's dial needle (+0x11c). |

### Helpers

Static inline helpers named after their decoded bodies (tier 3, the Wave 14
precedent):

| Old name | New name | Unit |
| --- | --- | --- |
| `UnknownMin`, `UnknownMax` | `MinFloat`, `MaxFloat` | GearRatios.cpp |
| `UnknownFunctionMax` | `MaxFloat` | bikerace.cpp |
| `UnknownMinInt`, `UnknownMaxInt` | `MinInt`, `MaxInt` | gameui.cpp |
| `UnknownSquareMagnitude` | `EcoSquareMagnitude` | EcoSystem.cpp (Math3D.h already has a `SquareMagnitude` with another summation order) |
| `UnknownSetIdentity`, `UnknownEcoNormalizeXZ`, `UnknownEcoScaleXZ`, `UnknownEcoMin1`, `UnknownEcoZ`, `UnknownEcoOffset`, `UnknownEcoRandom`, `UnknownEcoTgaIsSet`, `UnknownEcoLean`, `UnknownEcoLitColor`, `UnknownEcoLightOn` | `EcoSetIdentity`, `EcoNormalizeXZ`, `EcoScaleXZ`, `EcoMinOne`, `EcoComponentZ`, `EcoSum`, `EcoRandomUnit`, `EcoTgaIsSet`, `EcoLean`, `EcoLitColor`, `EcoLightIntensity` | EcoSystemNearMisses.cpp, Group4_EcoSystem.cpp |
| `UnknownScaled`, `UnknownRandomSkill` | `ScaledVector`, `RandomSkill` | BikeRaceNearMisses.cpp, Group6_BikeRaceCreate*.cpp |
| `UnknownFileExists` | `FileExists` | ProCircuitProcs.cpp |
| `UnknownDropDownList` | `DropDownListBox` | OptionProcs.cpp |
| `UnknownAsVec3` | `Vector3AsVec3` | Group6_BikeRaceViews.cpp (other bringup units already have an `AsVec3`); removed with that file |

### Fields

| Class | Offset | Old name | New name | Tier | Evidence |
| --- | --- | --- | --- | --- | --- |
| `ObjectPicker` | +0x2c | `field_0x2c` | `pickedObject` | 2 | PickerHitCallback (`0x00417b00`) stores the hit CollisionObject there, and PickAt (`0x004b0500`) returns it when QueryCollisions hits. |
| `GameCursor` | +0x50 | `field_0x50` | `drawScale` | 3 | Draw (`0x0043ed40`) multiplies the destination's right and bottom by it; the constructor stores 1.0 and nothing else writes it. |

Left as placeholders:

- `UnknownBltRect` and `UnknownBltEffects` (TextureCache.cpp): copies
  of `Win32Rect` and `DDBltFx`. Using those names would be a merge, not a
  rename.
- `UnknownPlayerLeftMessage` (InGameProcs.cpp): application message 0x89,
  a different record from the type-5 view renamed above (Wave 20 names it
  `LeaveRaceMessage`).
- `UnknownSceneKeyword`: the type of the static `s_lightTypes`.
  `UnknownSceneShapeKeyword` and `UnknownSceneEmitterKeyword` (samples) wait
  with it.
- The `UnknownOpt*Settings` types (globals), `UnknownFunction4ea7e0`,
  `UnknownFunction4864f0`, and the `UnknownCompare*` comparators: no literal
  names them, and the sort keys were not decoded this wave (Wave 20 names
  the comparators and `IsPaletteLocked`).
- `TrackGameMode::field_0xa20` and `UnknownOptSoundSettings::field_0x00`
  (TrackGame+0xf98): the default is 0, and LeaveRaceForMenu and EventManager
  (`0x0045e7b6`) call StopCDAudio when it is clear. That suggests a CD music
  option, but no dialog control or literal names it (Wave 20: tier 3
  `cdAudioOn`).
- `Scene::field_0x88`: Scene's initialiser (`0x004ea7e0`) stores its char
  argument, and 0x004ecd60 passes it to a constructor whose parameter is not
  decoded.
- `UIDialog::field_0x180` (7 by default): it is passed as the second argument
  of PlayControlSound, which the base implementation ignores.
- The union arms `UIScrollBar::field_0x1ec/0x204/0x218`,
  `UIEditBox::field_0x204` and `UIListBox::field_0x218` are already named by
  their typed arms.

## Wave 20: comparators, race result records, lobby messages and read-backed fields

Wave 20 decodes the sort keys of the `UnknownCompare*` comparators, names
the race result and lobby records and the messages Wave 19 left, and names
fields whose only reader or writer decides their role. Names only: no
declaration, typedef, forward declaration or member was added or removed,
and no static or type of a static was renamed.
`git grep -ohE '\bUnknown[A-Z][A-Za-z0-9_]*' -- src samples` fell from 394
unique names and 2946 uses to 377 unique names and 2840 uses. `field_0x`
lines fell from 1872 to 1844 (1991 to 1973 occurrences).

Method: work/naming/w20/storers.py lists the stores to `[reg + offset]` in a
VA range with their containing function. work/naming/xref.py and writers.py
were used as in Wave 19, and so was classreads.py v2 (`layouts`, then `scan`).
The type and comparator renames are work/naming/w20/map-A.json, applied with
work/naming/rename.py. InGameProcs.cpp is the only unit where
`UnknownPlayerLeftMessage` was renamed. The field renames are the scripts
work/naming/w20/t1.py, cdaudio.py and fields.py, plus the four
`fullState` uses in Group3_KrustyBike.cpp. The method rename is
work/naming/w20/map-B.json.

Result: two proofs, each run over every unit whose closure reaches a changed
file.

- Batch A runs from 0eb90ea3 to 98ffa4f3 with map-A (16 entries). It has
  250 units: 242 IDENTICAL, 3 IDENTICAL-COMDAT-ORDER and 5 NAME-ONLY.
  - The COMDAT-ORDER units are DlgProcsNearMisses.cpp, Group4_DlgMain.cpp
    and krustyui.cpp, as in Wave 19.
  - The NAME-ONLY units are AuralScape.cpp, EventManager.cpp,
    TextureCache.cpp, ManagedTextureGroupNearMisses.cpp and
    Group2_ManagedTextureGroup.cpp. These are the units whose decorated names
    carry a renamed comparator or record.
- Batch B runs from 98ffa4f3 to 04cbe105 with map-B (1 entry). It
  has 139 units: 125 IDENTICAL, 9 IDENTICAL-COMDAT-ORDER and 5 NAME-ONLY.
  - The COMDAT-ORDER units are BikeRaceNearMisses.cpp,
    DlgProcsNearMisses.cpp, SelectGamePicProcsNearMisses.cpp,
    Group4_DlgMain.cpp, Group6_BikeRaceCreate.cpp, dlgprocs.cpp, krustyui.cpp,
    OptionProcs.cpp and SelectGamePicProcs.cpp.
  - The NAME-ONLY units are GUIManager.cpp, gameui.cpp,
    GUIManagerNearMisses.cpp, GameUiNearMisses.cpp and
    Group2_UIDialogResource.cpp (since retired into gameui.cpp). These are the units that define or call
    `IsPaletteLocked`.
  - The first run gave one compile failure: Group3_KrustyBike.cpp still read
    `field_0x5c`. Those four uses were renamed, and the unit is IDENTICAL.

There was no DIFF, and no .bss or .data offset moved. No unit is NAME-ONLY
because of a field rename.

Negative controls:

- Without the map:
  - EventManager.obj gives DIFF: `??0UnknownEventEntry@@QAE@XZ` is in the
    old `.text` only.
  - GUIManager.obj gives DIFF in the same way through
    `?UnknownFunction4864f0@GUIManager@@QAEHXZ`.
- A live change gives DIFF in the bytes of
  `?CompareEmittersFarthestFirst@@YAHPBX0@Z`. The change is `return -1` to
  `return -2` in the new tree's CompareEmittersFarthestFirst
  (work/naming/w20/live.py). After the change is reverted, the unit is
  IDENTICAL again.

Fixture pins: only whole-object digests of NAME-ONLY units were repinned. In
each case the pinned section and relocation counts still held.

- TextureCache.cpp in file_printf_objects.json and
  texture_history_timer_objects.json, and ManagedTextureGroupNearMisses.cpp
  in texture_history_timer_objects.json.
- GUIManager.cpp and GUIManagerNearMisses.cpp in
  uianim_connection_objects.json.
- GameUiNearMisses.cpp's aggregate view in edit_box_draw_aggregate.json,
  multi_state_draw_aggregate.json (the same digest) and
  edit_box_on_char_aggregate.json.

work/naming/repin.py made the `{relocations, sections, sha256}` pins. The
aggregate-view pins were changed by hand after the same check
(work/naming/w20/swap.py).

The renamed mangled names were also updated in the bindings of AuralScape,
EventManager, ManagedTextureGroup (source and sample), GUIManager and GameUi
(source and sample) and in tools/run_calibration.py.
docs/EVENTMANAGER.md and the layout snippet in
tests/test_stats_standings_draw.py follow the record names.

### Types

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `UnknownEventEntry` | `RacerResult` | 2 | EventManager's `results[11]`, one per racer; CopyFromRacer fills it from the racer's score and times. |
| `UnknownEventRanking` | `RacerTimeRank` | 2 | {racer, totalRunningTime}, sorted by CompareRankings. |
| `UnknownEventScore` | `RacerScoreRank` | 2 | {value, racer} (8 bytes), sorted by CompareScoresDescending. |
| `UnknownEventStanding` | `RacerStanding` | 2 | The points row that CompareStandings sorts. |
| `UnknownProCircuitRank` | `CircuitPointsRank` | 2 | {points, racer index}, sorted by CompareRankPoints (`0x004d8c20`). |
| `UnknownTrackNameEntry`, `UnknownTrackNameList` | `LobbyTrackEntry`, `LobbyTrackList` | 2 | ZoneReport's ConvertLobbyNumbering tables, which map lobby track numbers to the game's tracks. |
| `UnknownEventRacerMessage` | `RacerResultsMessage` | 3 | Application message 0x86: one racer's score and times, which EventManager copies into its results. |
| `UnknownPlayerStateMessage` | `PlayerStateMessage` | 3 | Application message type 2, the player state. |
| `UnknownLobbySettingsMessage` | `LobbySettingsMessage` | 3 | Application message 0xf: the 0xb4-byte lobby settings. |
| `UnknownPlayerLeftMessage` (InGameProcs.cpp) | `LeaveRaceMessage` | 3 | Application message 0x89: ExitDlg's leave button (ButLeft) sends it, and EventManager marks the sender done. This is not the system message 5 that Wave 19 named `DPMsgDestroyPlayerOrGroup`. |

### Comparators

These are qsort callbacks named after their decoded keys.

| Old name | New name | Tier | Key |
| --- | --- | --- | --- |
| `UnknownCompare402d40` | `CompareWaitingEmitters` | 3 | AuralScape (static): emitters with SoundEmitter+0x1a0 bit 2 set sort first. It sorts `waitingEmitters` in PickEmittersToPlay (`0x00403150`). |
| `UnknownCompare402d70` | `CompareEmittersFarthestFirst` | 2 | `listenerDistance` descending. |
| `UnknownCompare50ee70` | `CompareTexturesByPlannedLevel` | 2 | ManagedTextureGroup: `plannedLevel` descending, then address. |
| `UnknownCompare50eeb0` | `CompareTexturesByLevelSurplus` | 2 | `allocatedLevel - plannedLevel` descending, then address. |
| `UnknownCompare50ef00` | `CompareTexturesByUnhappiness` | 2 | Unhappiness() descending, then address descending (the "unhappy=%.2f" literal). |

### Methods

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `GUIManager::UnknownFunction4864f0` | `IsPaletteLocked` | 3 | 0x004864f0 returns +0x1f8; see `paletteLocked` below. |

### Fields

| Class | Offset | Old name | New name | Tier | Evidence |
| --- | --- | --- | --- | --- | --- |
| `UnknownEcoTrackGame::display` view | +0x1c0 | `capabilityBits` | `driverColorKeyCaps` | 2 | The DDCAPS `dwCKeyCaps` that PCVideoCard keeps as `driverColorKeyCaps`. EcoSystem tests bit 8. This is a member rename; the view was not merged. |
| `TrackGameMode` | +0xa20 | `field_0xa20` | `cdAudioOn` | 3 | The first word of the 0x2c-byte sound block. Its only reader is LeaveRaceForMenu (`0x0045e7b6`, `cmp [eax+0xf98]`), which calls StopCDAudio (`0x00521a40`) when it is clear. Its writers are the defaults (ResetSoundOptions `0x00522780`, 0), the options file (UiInfo) and the options dialog's block copies. The CDAudio class (`0x00431050..0x004312a8`) sends only open, set, status, stop and close. The same name is used for the sound block views `UnknownTrackGameModeOptionsA20::field_0x00` and `UnknownOptSoundSettings::field_0x00`. |
| `LightEmitter` | +0xa8 | `field_0xa8` | `lastColor` | 3 | SetColor (`0x0049e020`) returns early when the colour equals it. Only the constructor (`0x0049deb0`) writes it (0). |
| `GUIManager` | +0x1f8 | `field_0x1f8` | `paletteLocked` | 3 | When it is set, an 8-bit UIDialog skips its "PaletteFile" load (the code near `0x0046a920`), and UIDialog's destructor (`0x0046a070`) skips the palette restore. Only the constructor (`0x00485219`) writes it (0). |
| `KbBikeNetState` | +0x5c | `field_0x5c` | `fullState` | 2 | BikeRace sets the matching +0x5c to 1 on message 1 (full state) and to 0 on message 13 (delta). KrustyBike reads the lap and race fields only when it is set. |
| `UnknownAuralScapeReverbOwner` | +0xa4 | `field_0xa4` | `environment` | 2 | The owner is read as a Scene: Scene+0xa4 is the SceneEnvironment. |
| `UnknownAuralScapeReverbTable` | +0x410 | `field_0x410` | `enviroID` | 2 | SceneEnvironment's `enviroID[4]` (the "EnviroID" key), indexed by reverb zone. |
| `GridNodeExtra` | +0x10 | `field_0x10` | `builtTexture` | 2 | Grid1.h's view of the same record names it `builtTexture`. SelectTexture (`0x0047caa0`) stores the result of AcquireOwnedObject (`0x00505600`) there. |

Left as placeholders:

- `UnknownEventPlayerMessage`: an overlay of several message types. Naming it
  would be a merge.
- `UnknownBikeRaceNetMessage13`, `UnknownProCircuitResult` and
  `UnknownProCircuitSkinned`: views of `KbNetDelta`, `RacerResult` and
  `D3DIMSoultreeObject`. Merging them would add or remove declarations
  (Wave 18). The tests also name `UnknownProCircuitSkinned`.
- SoundEmitter+0x1a0 bit 2 (`field_0x1a0_bit2`): Create sets it when
  `!(flags & 2) || (flags & 4) || is2D`, and it is counted as `waiting3D`.
  Its meaning is not settled, so its comparator stays tier 3.
- `TrackGameViewOwner::field_0xac`: it has two roles, an int gate count and,
  in the bike race owner, a float.
- The Terrain/FollowCamera subject +0xbe8: the first dword of the TRN header.
  A value of 1 selects crash limit 0.766 and camera rate 0.25. What it means
  needs track data to settle.
- Sound block +0x0c/+0x24 and graphics block +0x0c/+0x14: nothing reads them.
- `RaceSound::field_0x40`: only ever 0.
- `Cube::field_0x10`: only 0 is written, and bit 1 is tested.
- `RacerStanding::field_0x04/0x08`: nothing sets them.
- `GridTerrain::field_0xc9c/0xca0`: union arms.
- `UIDialog::field_0xd4`: the slot 30 callback; its writer is not known.
- `FollowCamera::field_0x33c`: the tenth CAMERA value; its meaning is not
  known.
- From Wave 19:
  - `UnknownBltRect` and `UnknownBltEffects`: views.
  - `UnknownSceneKeyword`: the type of a static.
  - The `UnknownOpt*Settings` types: globals.
  - `UnknownFunction4ea7e0` and `Scene::field_0x88`: Scene's initialiser
    argument is not decoded.
  - `UIDialog::field_0x180`.
  - The union arms.

## Wave 21: score interface slots, the race view hook and generic parameters

Wave 21 names the placeholder methods that the retail call sites can name.
It also renames generic parameter and local names (`aN`, `valueN`) whose
role is clear from the body or from the decoded callers. Names only: no
declaration, typedef, forward declaration or member was added or removed,
and no static or type of a static was renamed. No line count changed, so the
`__LINE__` values that DebugAlloc.h's macros take did not move.
`git grep -ohE 'UnknownVirtualSlot[0-9]+|UnknownMethod[0-9]+|Method_[0-9A-Fa-f]+|\bFn_[0-9A-Fa-f]+' -- src samples`
fell from 283 uses to 270. Of those, `UnknownMethodN` fell from 17 to 9.
work/naming/w21/generic.py strips comments and strings, then counts the
generic names in tracked src, samples and fixture sources:

- `aN` fell from 110 to 18 (from 104 to 12 outside the files this wave
  could not touch);
- `valueN` fell from 22 to 0;
- `argN` stayed at 6;
- `temp` stayed at 0.

Method:

- work/naming/w16_overrides.py and w16_callers.py resolve each slot's
  overrides and retail call sites.
- The method renames are work/naming/w21/editA.py, applied with
  work/naming/sub.py.
- The parameter and local renames are work/naming/w21/specB.py, applied with
  work/naming/w21/pren.py. pren.py renames whole words within a line range
  and skips member accesses. It stops if an old name is missing from the
  range or if the new name is already used there, so a parameter cannot
  capture a member or global that the body reads. The one allowed existing
  use is `g_TrackGame->textureManager` in Scene::Load, which is a member
  access.

Result: two proofs, each run over every unit whose closure reaches a changed
file.

- Batch A runs from d39d250a to 70698a05 with map-A (1 entry,
  `?UnknownVirtualSlot32@BaseQuarryEvent@@` to
  `?OnRaceViewAttached@BaseQuarryEvent@@`). It has 21 units: 19 IDENTICAL
  and 2 NAME-ONLY.
  - The NAME-ONLY units are QuarryStuntEvent.cpp and NationalRace.cpp. These
    are the units that emit BaseQuarryEvent's vtable or NationalRace's
    vtable, which holds the slot.
  - MSZoneInterface.cpp is IDENTICAL: the score interface is never defined,
    and its calls go through the vtable.
- Batch B runs from 70698a05 to 3c92fa73 with an empty map. It has 86 units:
  85 IDENTICAL and 1 IDENTICAL-COMDAT-ORDER (Group6_BikeRaceCreate.cpp, as in
  Wave 20; a rerun gives the same verdict). No mangled name changed.

There was no DIFF and no compile failure, and no .bss or .data offset moved.

Negative controls:

- Without the map, QuarryStuntEvent.obj and NationalRace.obj give DIFF. Their
  vtable `.rdata` (`??_7BaseQuarryEvent@@6B@`, `??_7NationalRace@@6B@`)
  differs in its relocations.
- Live changes give DIFF in the changed function's `.text` bytes. After each
  change is reverted, the new tree matches the work tree again.
  - In the new tree's SubmitScores, `? 4 : 16` became `? 4 : 17`
    (work/naming/w21/live.py). This gives DIFF in
    `?SubmitScores@MSZoneInterface@@QAEHIPAX0@Z`.
  - In DistanceToStripEdge, `mode == 17` became `mode == 18` before the
    second edge (work/naming/w21/liveB.py). This gives DIFF in
    `?DistanceToStripEdge@Track@@QAEHUTrackVec3@@PAUTrackSegment@@PAMH@Z`
    (now `UVec3@@`).

Fixture pins:

- QuarryStuntEvent.cpp's whole-object digest is pinned in two fixtures,
  eco_light_objects.json and race_detail_objects.json. Because it occurs
  twice, repin.py's one-occurrence check does not apply, so the digest was
  replaced by hand in both. The pinned section and relocation counts
  (86, 393) still held.
- NationalRace.cpp has no whole-object pin. Batch B needed no repin.
- The renamed mangled name was also updated in
  QuarryStuntEvent.bindings.json and race_event_partials.json.
- tools/run_calibration.py does not spell any renamed name.

### Methods

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `UnknownZoneScore::UnknownMethod3` | `Initialize` | 3 | SubmitScores (`0x004aa670`) calls it first, with the application GUID, the player count, 0, 0 and 0x1000. The interface's IID (3FAF0AFD-B48B-11D2-8A51-00C04F8EF4E9) is not public, so the name comes from the arguments. |
| `UnknownZoneScore::UnknownMethod4` | `SetPlayerResult` | 3 | It is called once per player with the index, name and score, 0, and the place flags (2 first, 4 placed, 16 no position). |
| `UnknownZoneScore::UnknownMethod6` | `SetResultData` | 3 | Its arguments are a block and its size: ZoneReport passes `&raceStatus, sizeof(raceStatus)`. |
| `UnknownZoneScore::UnknownMethod15` | `SendThroughLobby` | 3 | It is called last, with the DirectPlayLobby3A. |
| `BaseQuarryEvent::UnknownVirtualSlot32` | `OnRaceViewAttached` | 3 | The quarry loader calls slot 32 (`call [edx+0x80]`, `0x004dff03`) with the race view right after AppendChild of the view at +0x34. The base body is the shared empty stub (`0x00464e80`), and no class overrides it. |

### Parameters and locals

| Function | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `Scene::Load` (and the ReadStaticModels/ReadAnimations declarations and bodies) | `a3`, `a4`, `a5` (`a2`-`a4`, `a3`-`a4`) | `particleManager`, `textureManager`, `modelTextures` | 2 | Group3_QuarryLoad passes `(int)particleManager`, the TrackGame texture manager and `&modelTextures`. ReadStaticModels hands the first to the particle emitters and the last to the model loads. |
| `Scene::Load` | local `camera` | `flareTextureManager` | 2 | It is the texture manager when the light has a lens flare, and 0 otherwise. It is LightEmitter::Create's ninth argument. |
| SceneManager.cpp's LoadPhysicsModel view | `a4`, `a8`, `a10`, `a14`-`a17`, `a21`, `a22` | `options`, `terrainProbe`, `weight`, `fixedStep`, `maxSteps`, `drag`, `elasticity`, `probeMask`, `createCollision` | 3 | The names SoultreePhysicsObject.h gives the same parameters. `a9` stays: the scene passes the particle manager there, which does not fit the canonical `linkedObject`. |
| SceneManager.cpp's AddCollisionPoint view | `a4`, `a7` | `threshold`, `surfaceOwner` | 3 | CollisionPoint.h's names. |
| SceneManager.h's character Load and CarProcedural Create views | `a4`, `a6` / `a4`, `a5` | `loadInfo`, `unused` / `options`, `ground` | 3 | CollisionCharacter.h's and CarProcedural.h's names. |
| `FollowCamera::SetupFollowCamera` and the Vehicle, Bike and KrustyBike camera setups | `value`, `rate294`, `rate298`, `value228`, `value2d0`, `value2e8` | `context`, `fieldOfViewEaseRate`, `distanceEaseRate`, `initialLookAhead`, `initialFollowHeight`, `initialYawOffset` | 2 | `0x00463140` passes the context to SetRenderContext. It builds the field-of-view and distance eases from the two rates, then stores the look-ahead distance, the default and current follow height, and the yaw offset. The wrappers forward the arguments unchanged. |
| `BikeCamera::SteerToKeepTargetOnScreen` | locals `value10`, `value14` | `raiseRate`, `lowerRate` | 2 | SetTableEntry's raise-rate and lower-rate arguments. |
| `DrawableGridNode` constructor, `ReadNode`, `CreateChildNode`, `DrawableGridNodeSharedTextures` | `a1` | `loadChildren` | 2 | ReadNode creates the children only when it is set, and passes it down. |
| `TestVisibility`, `WalkVisibilityQuadrants` (also its sample), `UpdateLevelOfDetail` | `a1` | `screenMatrix` | 2 | It is TestBox's matrix. Terrain passes `visibilityCamera->screenMatrix`. |
| `GridVisibilityClipper::TestBox` (now `VisibilityClipper::TestBox`) | `a6` | `unused` | 2 | The body ignores it. This is VisibilityClipper.h's name. |
| `RadarOverlay::LoadMap` | `a3` | `camera` | 2 | It is stored as `radarCamera`. QuarryStuntEvent passes `raceCamera`. |
| `RadarOverlay::TakeRacers` | `a2` | `chat` | 3 | It is unused, and the callers pass the chat overlay. |
| QuarryEvent.h's `VisualCue::LoadVisualCue` view | `value`, `a9`, `a10`, `a11` | `options`, `size`, `screenXFraction`, `screenYFraction` | 3 | Krusty3DObjects.h's names. |
| `FontTexture::Load` | `a5` | `textureContext` | 2 | It is cast to TextureContext* for TerrainLoadTexture. |
| `Track::DistanceToStripEdge` | locals `a`, `d`, `a2`, `d2` | `startA`, `directionA`, `startB`, `directionB` | 2 | The chosen edge's start and direction, and the second edge's start and direction (mode 17). |

Left as placeholders:

- Not touched because another agent owns the file:
  - Out of bounds for this wave: src/krusty2/ and samples/physics/.
  - GameObject slot 19: the only override is Terrain (src/krusty2), and the
    only caller is Game slot 12, which nothing calls. Game slot 12 itself
    stays a placeholder too.
  - PhysicsBody slots 31 and 32, Vehicle slots 78 and 79,
    SoultreePhysicsBaseObject slot 26 and its views, KrustyBikeTypes slots
    1-5 and 12, Bike slot 43, ConstraintMethodCollisionModel slot 2,
    CollisionPoint/SoultreeContact slot 1 and VehicleContactPoint slot 1.
  - `Method_00478FE0` (declared in VehicleCore.h) and `Method_00528EB0`.
  - The `Fn_*` names, which appear only in krusty2 targets.json notes and
    samples/physics.
  - `Method_00527A20`, `Method_00529450` and `Method_005293E0`, which another
    agent is matching.
  - The generic names left in src/krusty2 (CollisionCharacter,
    D3DIMSoultreeMotnctrl, Vehicle, VehicleCore).
  - `D3DIMSoultreeObject::GetPart`'s `a6`, which sits next to the SoulTree
    work (D3DIMSoulTreeNearMisses.cpp).
- Not enough evidence for a name:
  - GameObject slot 9: nothing overrides it, and its only caller is its own
    child walk.
  - BaseQuarryEvent slots 28 and 34: shared stubs, and no caller passes
    three arguments to 34.
  - UIDialog slot 30.
  - BackgroundImage slot 27: a shared `return 1` stub with no override.
  - DrawableGridNode slot 5: empty in the base and the override. ReadNode
    calls it with the stream.
  - ConnectionInfoType slot 1: a `ret` stub.
  - UnknownGameObjectOwnerPart slots 1-4: the object is not identified.
  - The score interface's `UnknownMethod5` and `UnknownMethod7` to
    `UnknownMethod14`: nothing calls them.
- Destructor slots keep their placeholders:
  - slot 0 in the views;
  - slot 1 in the keyboard and joystick InputDevice views (InputDevice slot 1
    is `~InputDevice`);
  - UnknownEcoTrackGame slot 12, which is Game's placeholder.
- Generic parameters with no use that decides a role:
  - LightEmitter::Create's `a8` to `a10`: the body ignores them. The scene
    passes 0, the flare texture manager and the flare texture name.
  - TrackOverlay CastSegment's `a4` to `a6`: the canonical names are tier 3.
  - The `a5` of SceneManager.h's character Load view.
  - The `a9` of the LoadPhysicsModel view (see above).
  - GearRatios' `arg6`, which is stored at +0x1d8 and never read.
  - The D3DIMSoulTreeNearMisses.cpp `a7`.

## Wave 22: krusty2 slots, the vehicle helpers and the motion parameters

Wave 22 takes up Wave 21's list of names it could not touch in src/krusty2
and samples/physics. It names the slots and helpers whose bodies, overrides
or callers fix a role, and renames the generic parameters whose use decides
one. Names only: no declaration, typedef, forward declaration or member was
added or removed, and no static or type of a static was renamed. No line
count changed, so the `__LINE__` values that DebugAlloc.h's macros take did
not move.
`git grep -ohE 'UnknownVirtualSlot[0-9]+|UnknownMethod[0-9]+|Method_[0-9A-Fa-f]+|\bFn_[0-9A-Fa-f]+' -- src samples`
fell from 270 uses to 146. In src/krusty2 and samples/physics alone it fell
from 112 to 45. No `Method_` name is left, and the only `Fn_` name left is
the historical one in samples/physics/hierarchy/MIGRATION.md.
work/naming/w21/generic.py counts `aN` falling from 18 to 8 and `argN` from
6 to 3; `valueN` and `temp` stay at 0.

Method:

- work/naming/w16_overrides.py resolves each slot's overrides.
  work/naming/w22_callers.py is w16_callers.py with any base register, and
  small displacements (`+ 8]`) were grepped in work/naming/retail.asm.
- The unique identifiers (`UnknownVirtualSlot19`, `12`, `26`, `43`,
  `CollisionPointVirtualSlot1` and the `Method_` names) were renamed across
  the tracked tree with work/naming/rename.py and work/naming/w22/renameA.json.
  The name of a slot that other views share (`UnknownVirtualSlot0` and `1`)
  was changed only at its own declaration and call sites, with
  work/naming/w22/editB.py and work/naming/sub.py. The stale
  "UnknownVirtualSlot12" comment in D3DIMSoulTreeNearMisses.cpp, which
  describes PrepareGeometry, was corrected first (work/naming/w22/pre.py).
- The parameter renames are work/naming/w22/specB.py, applied with
  work/naming/w21/pren.py.

Result: one proof over every unit whose closure reaches a changed source
(461 units, run in two halves), from 1a8c08c9 to the renamed tree, with
work/naming/w22/map.json (14 entries: the renamed slots and methods of
GameObject, Game, ShadowCamera, Terrain, SoultreePhysicsBaseObject,
BikeBodyObj, CollisionPoint, Tire, SoultreeContact, VehicleContactPoint,
VehicleTicker, KbSink and Vehicle). Parameter names are not mangled, so the
map needs no entry for them.

- 351 IDENTICAL, 104 NAME-ONLY and 5 NAME-ONLY+COMDAT-ORDER.
  - The COMDAT-ORDER units are DlgProcsNearMisses.cpp, Group4_DlgMain.cpp,
    krustyui.cpp and ProCircuitProcs.cpp, where VC6 emits the dialog RTTI
    COMDATs in another order once TrackRecordDlg's view slot is renamed, and
    SoulTreePhysics.cpp, where the vtordisp thunks of SoultreePhysicsObject
    and SoultreePhysicsBaseObject change places. Every section, relocation
    and symbol is equal after the map; only the COMDAT order differs, as in
    Waves 4 and 14.
- tests/fixtures/bvh_vector_compare.cpp fails to compile in the old tree as
  well: it includes the header its test generates (Wave 14).

There was no DIFF, no other compile failure, and no .bss or .data offset
moved. Every edited file keeps its line count.

Negative controls:

- Without the map, GameObject.obj, Tire.obj and Vehicle.obj give DIFF: the
  vtable `.rdata` of GameObject and CollisionPoint, and SimulateFrame's
  `.text`, differ in their relocations.
- A live change gives DIFF in the changed function's `.text` bytes. In the
  new tree's ApplyShockDamping, `lastStepTime` became `stepTime`
  (work/naming/w22/live.py). This gives DIFF in
  `?ApplyShockDamping@Vehicle@@QAEXPAM@Z`. After the change is reverted,
  Vehicle.cpp is NAME-ONLY again and the new tree matches the work tree.

Fixture pins: only whole-object digests of NAME-ONLY units were repinned,
and every pinned section and relocation count still held.

- work/naming/w22/repin_all.py ran work/naming/repin.py, repin2.py and
  w16_repin3.py on the 41 failing modules (log: work/naming/w22/repin.log).
  37 passed. w16_repin3.py does not check the verdict, so its units were
  checked against the proof by hand: FollowCameraNearMisses.cpp,
  FollowCameraConstructor.cpp, Terrain.cpp and VisibilityQuadTree.cpp are
  all NAME-ONLY. The "FollowCameraControls.cpp" keys in
  follow_camera_constructor_objects.json and the "?" key in
  follow_camera_load_file_objects.json name the FollowCameraNearMisses.cpp
  aggregate (66, 337) and the FollowCameraConstructor.cpp candidate
  (31, 139).
- The other four modules were repinned by hand:
  - test_collision_point_storage (CollisionPoint.cpp, 32, 128) and
    test_race_sound_refill (the RaceSoundNearMisses.cpp aggregate, 107, 580):
    work/naming/w22/repin_manual.py.
  - test_bike_connections pins Bike.cpp (243, 1105),
    KrustyBike.cpp (248, 1082) and KrustyBikeNearMisses.cpp (271, 1443) in
    the test itself. test_chat_name_tag_draw's "canonical" digest is
    TrackOverlay.cpp (215, 920), pinned in both chat_name_tag_objects.json
    and stats_standings_objects.json: work/naming/w22/repin_bike.py.
- test_soultree_physics_methods lists the slots renamed away from
  `UnknownVirtualSlotN`. `'OnPhysicsStep': 26` was added to it
  (work/naming/w22/testfix.py).
- The renamed mangled names were also updated in tools/run_calibration.py
  (the ShadowCamera, Game and GameObject OnInputEvent rows),
  tools/emu_cases/vehicle_wheel_impulse.py, test_vector_add_assign.py,
  test_vector_constructors.py, the bindings, the targets.json files and
  docs/MATCHING.md#physics-reconstruction-and-verification, compiler/OPERAND_ORDER.md and VECTORADDASSIGN.md.

### Methods

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `GameObject::UnknownVirtualSlot19` (with the ShadowCamera and Terrain overrides and the Bike, Vehicle, EcoSystem, TrackGame and TrackRecordDlg views) | `OnInputEvent` | 3 | The base body (`0x00469530`) runs only when childFlags has bit 0x100. It passes its int to each enabled child that is not pending release, and returns 1 at the first child that returns nonzero, like OnChar and OnKeyDown, which follow it. ShadowCamera (`0x004da550`) and Terrain (`0x00507920`) override it with `return 0`, as they do OnControlRelease. Its only caller is Game slot 12. |
| `Game::UnknownVirtualSlot12` (with the UnknownEcoTrackGame and KbGame views) | `OnInputEvent` | 3 | `0x004688e0` returns `rootObject->OnInputEvent(value) != 0`. It sits before Game's OnControlRelease and OnControlPress. Nothing in retail calls it. The `call [eax+0x4c]` sites in LeaveMenusForRace and KrustyUI::OpenMenu are g_TrackGame's slot 19, not this one. |
| `SoultreePhysicsBaseObject::UnknownVirtualSlot26` (with the Tire, FollowRacer and SceneManager views) | `OnPhysicsStep` | 3 | The entry is the shared empty stub (`0x00464e90`) and nothing overrides it. It is called once in each step of the three step loops: RunSteps (after IntegrateMotion, before the position update), Vehicle::SimulateFrame (before AdvancePosition) and KrustyBike::SimulateAIFrame. |
| `CollisionPoint::CollisionPointVirtualSlot1` (and `Tire`) | `ComputeFrictionForce` | 2 | The base (`0x0043b240`) computes frictionForce (+0x78) from the normal load. The Tire override (`0x00515b50`) computes an anisotropic friction. Both retail callers add frictionForce right after the call. |
| `SoultreeContact::UnknownVirtualSlot1`, `VehicleContactPoint::UnknownVirtualSlot1` | `ComputeFrictionForce` | 2 | Both are views of CollisionPoint. RunSteps' contact loop and ApplyWheelDriveAndFriction call slot 1 and then read frictionForce. |
| `BikeBodyObj::UnknownVirtualSlot43` (Bike.cpp view) | `GetWorldAngularVelocity` | 2 | The view's fields match PhysicsBody (angularVelocity at +0x16c, invMass at +0x17c, invInertia at +0x1d0), and PhysicsBody slot 43 (`0x004cbed0`) is GetWorldAngularVelocity. The call fills a Vec3 out-parameter, which the collision response uses as the other body's angular velocity. |
| `KbSink::UnknownVirtualSlot0`, `UnknownVirtualSlot1` | `Reset`, `ClearForces` | 2 | KrustyBike::InterpolateNetworkState (`0x00493660`) calls slot 0 of frontWheel+0x2b0 and rearWheel+0x2ac (`0x00494890`-`0x004948a8`), which hold the InlineShock and the RotatingShock. Shock's vtable has two entries: Reset (`0x004f9ba0`) and ClearForces (`0x004f9c70`). |
| `VehicleTicker::UnknownVirtualSlot0` | `Reset` | 2 | Bike's loader passes the RotatingShock (constructor `0x004fa700`) to AddLateTicker and the InlineShock (`0x004f9ee0`) to AddEarlyTicker, so RunTickers calls Shock::Reset. |
| `Vehicle::Method_00478FE0` | `DetectCrash` | 3 | The shared `xor eax,eax; ret` stub. CheckCrash (`0x00526830`) calls it directly and stores the result as its crash state. |
| `Vehicle::Method_00527A20` | `ApplyWheelDriveAndFriction` | 2 | It applies each wheel's drive share (Tire's per-wheel drive step `0x00514170`), then the contact friction impulses limited by frictionMagnitude. |
| `Vehicle::Method_005293E0` | `ApplyShockDamping` | 2 | It calls Shock::ApplyDamping for each wheel whose shock is engaged. |
| `Vehicle::Method_00529450` | `ApplyShockForces` | 2 | It projects each engaged wheel's spring force on the ground normal and adds the force, the torque and the displacement impulse. |

The `Fn_` and `Method_00528EB0` names in the targets.json notes became the
bound names of the same addresses: FindObjectPlacement (`0x004b0df0`),
CastSegment (`0x00506e90`), RemoveNodesFromQuadtree (`0x005047f0`),
ResolveContactImpulse (`0x00500220`) and PlaceWheels (`0x00528eb0`).

### Parameters

| Function | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `Vehicle::LoadVehicle` | `arg18` | `suspensionScale` | 2 | It is stored in suspensionWeightScale, which slot 0 multiplies into the suspension mass. Bike passes 0.9f. |
| `D3DIMSoultreeCharacter::LoadCharacter` | `a5` | `useOptions` | 2 | It is stored at character +0x20c (`loadUseOptions`). BuildModel (`0x00445c17`) passes it to LoadModel as useOptions. Every caller passes 1. |
| `CollisionCharacter::Load`, SceneManager.h's character Load view | `a6`, `a5` | `useOptions` | 2 | Both forward it to LoadCharacter unchanged. |
| `D3DIMSoultreeObject::GetPart` | `a6` | `unused` | 2 | The body ignores it, and the callers pass 0. |
| The GetPart views (retired; ProjectedShadow calls D3DIMSoultreeObject::GetPart) | `c`, `d` | `unused`, `lod` | 2 | D3DIMSoultreeObject::GetPart's names. |
| D3DIMSoulTreeNearMisses.cpp's TestBox view | `a7` | `unused` | 2 | VisibilityClipper.h's name. |

Left as placeholders:

- PhysicsBody slots 31 and 32: they set +0x180 (an int) and +0x184 (a Vec3),
  which nothing reads. No call site uses vtable offset 0x7c or 0x80, and
  nothing overrides them.
- Vehicle slots 78 and 79 (`0x00492220`, `0x00492270`): nothing calls or
  overrides them. 78 reads joystick button index 3 or DIK_S, and 79 reads
  button index 4 or DIK_X. The booklet's control list does not pair these
  keys and buttons with one action, so no name is defensible.
- ConstraintMethodCollisionModel slot 2: the shared bare `ret`
  (`0x0044d710`), added on the QuadTreeObject primary vtable. No caller was
  found.
- KbSink slots 2-5: they lie past the end of Shock's two-entry vtable, and
  nothing calls them.
- GameObject slot 9 (see Wave 21).
- Destructor slots keep their placeholders: slot 0 in the views
  (VisibilityQuadTree.h, CollisionObject.cpp, VehicleInputMap,
  VehicleContactPoint, the Bike and Vehicle GameObject views, KbGame) and
  slot 1 in the KbPad and Vehicle.h InputDevice views (`~InputDevice`).
- Generic parameters with no use that decides a role:
  - GearRatios' `arg6` (and LoadVehicle's `gearArg`): stored at gearbox
    +0x1d8 and never read. Bike passes 0.18f.
  - LightEmitter::Create's `a8` to `a10`, TrackOverlay CastSegment's `a4`
    to `a6` and the LoadPhysicsModel view's `a9` (see Wave 21).
- RunTickers could be renamed after Shock::Reset; it was left for a later
  wave.

## Wave 23: GameObject slot 9, the render target's display view and message fields

Wave 23 takes up the slots and fields that Waves 21 and 22 left as
placeholders, and names those whose body, caller or the class they view
fixes a role. Names only: no declaration, typedef, forward declaration or
member was added or removed, and no static or type of a static was renamed.
Every edited file keeps its line count, so the `__LINE__` values that
DebugAlloc.h's macros take did not move.
`git grep -ohE 'UnknownVirtualSlot[0-9]+|UnknownMethod[0-9]+|Method_[0-9A-Fa-f]+|\bFn_[0-9A-Fa-f]+' -- src samples`
fell from 146 uses to 85. `\bfield_0x[0-9a-fA-F]+` fell from 1920 uses to
1899, and `\bUnknown[A-Za-z0-9_]*` from 2768 uses (370 names) to 2704 (366
names). The `flagN` bit-fields of the Kb bike messages are all named.

Method:

- work/naming/w16_overrides.py and work/naming/w22_callers.py resolved the
  overrides and callers, as in Wave 22.
- The unique identifiers (`UnknownVirtualSlot9`, `UnknownVirtualSlot27` and
  `UnknownGameObjectOwnerPart`) were renamed across the tracked tree with
  work/naming/rename.py and work/naming/w23/renameA.json, and the message
  bits with work/naming/w23/renameB.json. Shared names (DrawableGridNode
  slot 5, the display view's slots, the `field_0xNN` names and the
  UIEditBox parameters) were changed only at their own declaration and uses,
  with work/naming/w23/editB.py and work/naming/sub.py.
  work/naming/w23/align.py realigned the bit-field comments (whitespace).

Result: one proof over every unit whose closure reaches a changed source
(463 units), from ae01415a to the renamed tree, with work/naming/w23/map.json
(8 entries: GameObject slot 9, BackgroundImage slot 27, DrawableGridNode
slot 5, and the display view's type and slots 1-4). Field and parameter names
are not mangled into these objects, so the map needs no entry for them.

- 357 IDENTICAL, 95 NAME-ONLY and 10 NAME-ONLY+COMDAT-ORDER.
  - The COMDAT-ORDER units are dlgprocs.cpp, DlgProcsNearMisses.cpp,
    Group4_DlgMain.cpp, krustyui.cpp, OptionProcs.cpp, ProCircuitProcs.cpp,
    ProCircuitProcsNearMisses.cpp, SelectGamePicProcs.cpp,
    SelectGamePicProcsNearMisses.cpp and VisibilityQuadTree.cpp. VC6 emits
    their RTTI and vtable COMDATs in another order once the GameObject views'
    slot 9 is renamed. Every section, relocation and symbol is equal after
    the map; only the COMDAT order differs, as in Waves 4, 14 and 22.
- tests/fixtures/bvh_vector_compare.cpp fails to compile in the old tree as
  well: it includes the header its test generates (Wave 14).

There was no DIFF, no other compile failure, and no .bss or .data offset
moved.

Negative controls:

- Without the map, GameObject.obj and Griddraw.obj give DIFF in the
  relocations of the GameObject and DrawableGridNode vtables, and
  BackgroundImageHooks.obj gives DIFF because the old object's slot 27
  `.text` has no counterpart.
- A live change gives DIFF in the changed function's `.text` bytes. In the
  new tree's Tire::HandleContact, the car branch read `physicsVelocity`
  instead of `carPathVelocity` (work/naming/w23/live.py). This gives DIFF
  in `?HandleContact@Tire@@QAEXHHPAVCollisionObject@@@Z`. After the new
  tree's Tire.cpp is restored, Tire.cpp is NAME-ONLY again and the new tree
  matches the work tree.

Fixture pins: only whole-object digests of NAME-ONLY units were repinned,
and every pinned section and relocation count still held.

- 149 test modules reach a changed file, a renamed name or a NAME-ONLY unit
  (work/naming/w23/pick_tests.py). 31 failed on digests only.
- work/naming/w22/repin_all.py ran work/naming/repin.py, repin2.py and
  w16_repin3.py on them (logs: work/naming/w23/repin1.log and repin2.log).
  29 passed: 22 through repin.py, 3 through repin2.py and 4 through
  w16_repin3.py. w16_repin3.py does not check the verdict, so its units were
  checked against the proof by hand: VisibilityQuadTree.cpp,
  FollowCameraNearMisses.cpp, Terrain.cpp and FollowCameraConstructor.cpp
  are all NAME-ONLY (or NAME-ONLY+COMDAT-ORDER). As in Wave 22, the
  "FollowCameraControls.cpp" keys of follow_camera_constructor_objects.json
  and the "?" key of follow_camera_load_file_objects.json name the
  FollowCameraNearMisses.cpp aggregate and the FollowCameraConstructor.cpp
  candidate.
- The other two were repinned by hand with work/naming/w23/repin_manual.py:
  - test_chat_name_tag_draw's "canonical" digest, TrackOverlay.cpp
    (215, 920), pinned in both chat_name_tag_objects.json and
    stats_standings_objects.json; and test_race_sound_refill's
    RaceSoundNearMisses.cpp aggregate (107, 580).
  - test_bike_connections pins Bike.cpp (243, 1105),
    KrustyBike.cpp (248, 1082) and KrustyBikeNearMisses.cpp (271, 1443) in
    the test itself.
- The 31 modules pass after the repins. So do the seven modules whose
  fixtures share a repinned digest (test_multi_state_draw,
  test_race_connections, test_stats_standings_draw,
  test_vegetation_collision_object, test_ecosystem_connections,
  test_vehicle_input_subtype and test_ecosystem_connections).

### Methods and types

| Old name | New name | Tier | Evidence |
| --- | --- | --- | --- |
| `GameObject::UnknownVirtualSlot9` (with the Bike, Vehicle, EcoSystem, TrackGame and TrackRecordDlg views) | `PreTick` | 3 | The body (`0x00469430`) is Tick's (`0x004693d0`) child walk without the display hook: it runs only when childFlags has bit 0x01, the bit below Tick's 0x02, and passes its argument to each enabled child that is not paused or pending release. It is the slot just before Tick. Nothing overrides or calls it, so the name rests on the shape alone. |
| `UnknownGameObjectOwnerPart` (GameObject.cpp) | `RenderTargetDisplayView` | 2 | Tick reads it from renderContext +0x04, which is RenderTarget's targetDisplay, a VideoCard. It tests +0x70 bit 2, VideoCard's lastFlipFailed. |
| Its `UnknownVirtualSlot1` to `UnknownVirtualSlot4` | `ReleaseResources`, `SetDisplayMode`, `Present`, `RetryFlip` | 2 | VideoCard's slots 1-4. Tick calls RetryFlip(0) when lastFlipFailed is set. |
| `BackgroundImage::UnknownVirtualSlot27` | `DrawBackground` | 3 | The shared `return 1` body (`0x004627f0`), slot 27 of the primary vtable `0x005506d8`, with no override. RenderPre3D (`0x00403dc0`) calls it with the off-screen copy and then sets copyValid, or with the render surface for a full restore, so it is where a background is drawn into a surface. |
| `DrawableGridNode::UnknownVirtualSlot5` | `ReadExtraData` | 3 | The shared empty body (`0x004806f0`), empty in the override too. The node reader calls it last, with the stream it read the node from. |

### Fields and parameters

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `KbBikeMessage`, `KbBikeDeltaMessage` | `flag4` to `flag9` | `spawnProtected`, `finished`, `onTrack`, `throttleOn`, `driveDisengaged`, `trickPoseHeld` | 2 | The message builder copies them from IsSpawnProtected() (slot 51), hasFinished (+0x7a4) and the KrustyBike members onTrack (+0x78c), throttleOn (+0x478), driveDisengaged (+0x479) and trickPoseHeld (+0x153c). |
| `KbBikeDeltaMessage` | `field_0x11`, `field_0x16` | `lapGate`, `loaderKind` | 2 | KbBikeMessage's names for the same values: the delta builder stores lapGate (lapCount in event types 2 and 3) and loaderKind (KrustyBike +0x11c0). |
| `LobbySettingsMessage` | `field_0x2d78` (3 bits) | `series` | 2 | The sender stores `mode.raceSettings.series` in it, and the receiver stores it back there. |
| `TireContactOwner` (Tire.cpp) | `field_0x40`, `field_0x64`, `field_0x224` | `carPathVelocity`, `physicsVelocity`, `characterVelocity` | 2 | HandleContact picks one by the owner's tag: 0x69 (CarProcedural, whose +0x40 is pathVelocity), 0x64/0x68 (physics bodies, velocity at +0x64) and 0x2711 (CollisionCharacter, nodeVelocity at +0x224). |
| `UIEditBox::UIEditBox` | `a`, `b` | `keyClickSound`, `fullTextSound` | 2 | They are stored at +0x204 and +0x208, whose union members are clickSound (the key click) and fullSound (the "full" sound). |

DlgProcsNearMisses.cpp's comment now calls the podium camera slot by its
Wave 21 name, `LookAt(podiumFocus)`. docs/MSZONEINTERFACE.md#startup-and-background-default-methods,
tools/run_calibration.py, test_startup_default_methods.py and the
particle_emitter_objects.json symbols use the new mangled names.

Left as placeholders:

- PhysicsBody slots 31 and 32: still no caller and no reader of +0x180 or
  +0x184 (see Wave 22).
- Vehicle slots 78 and 79 (`0x00492220`, `0x00492270`): no caller or
  override, and the booklet does not pair joystick button 3 with DIK_S or
  button 4 with DIK_X (see Wave 22).
- UIDialog slot 30: the callback at +0xd4 it uses is set only by the
  constructor (to 0), and no caller was found.
- BaseQuarryEvent slots 28 and 34, ConstraintMethodCollisionModel slot 2,
  KbSink slots 2-5, ConnectionInfoType slot 1 and the score interface's
  `UnknownMethod5` and `UnknownMethod7` to `UnknownMethod14`: shared stubs
  or no caller.
- RenderTargetDisplayView slot 0 and the other destructor slots (see Wave 22).
- Fields whose uses do not decide a role: RaceSound `field_0x40`,
  TrackGame `field_0xac` and `field_0x25e8`, VideoCard `field_0x14[16]`
  (read, but no writer found), PCTextureMap `field_0x38`, and
  KrustyBikeCore's write-only fields.
- The generic parameters listed in Wave 22.

## Wave 24: fields named by the SDK, a retail string and the values they copy

Wave 24 takes up the `field_0xNN` placeholders and names those whose value
goes straight to a DirectX or DirectInput parameter, is printed with a retail
string, or is copied to or from a member that already has a name. It also
renames the generic parameters and one struct field whose use fixes the
meaning. Names only: no declaration, typedef, forward declaration or member
was added or removed, no array was split, and no static or type of a static
was renamed. Every edited file keeps its line count, so the `__LINE__` values
that DebugAlloc.h's macros take did not move.
`git grep -ohE '\bfield_0x[0-9a-fA-F]+' -- src samples` fell from 1899 uses
to 1786. `\bUnknown[A-Za-z0-9_]*` stays at 2704 uses (366 names), and the
placeholder method names (`UnknownVirtualSlotN`, `UnknownMethodN`,
`Method_`, `Fn_`) stay at 85: this wave renamed no type or method.

Method:

- work/naming/w24_survey.py lists every `field_0xNN` declaration with its
  struct (1001 declarations: 629 padding arrays and 372 scalars), and
  work/naming/classreads.py (layouts in work/naming/cv/layouts.json) maps
  the retail reads and writes of each placeholder (work/naming/w24_reads.txt).
  Fields with only proximity, only constructor stores, or no reader were
  left alone.
- The retail string resources are in LANG.DLL and UILANG.DLL (mcm2.exe has
  no string table). `LoadResourceString(0x13ad)` is "Gate: ".
- The renames were applied at their own declaration and uses with
  work/naming/w24/editA.py, editB.py and editC.py (work/naming/sub.py,
  count-checked, line endings kept).

Result: one proof over every unit whose closure reaches a changed source
(313 units), from afc56028 to the renamed tree, with an empty map
(work/naming/w24/map.json): no mangled name changed.

- 305 IDENTICAL and 8 IDENTICAL-COMDAT-ORDER (BikeRaceNearMisses.cpp,
  DlgProcsNearMisses.cpp, ProCircuitProcsNearMisses.cpp, Group4_DlgMain.cpp,
  Group4_DlgPCBunny.cpp, Group6_BikeRaceCreate.cpp, krustyui.cpp and
  SelectGamePicProcs.cpp). Every section, relocation and symbol is equal;
  only the COMDAT order differs, as in earlier waves.

There was no DIFF, no compile failure, and no .bss or .data offset moved.

Negative control: the first attempt gave the Sound bit 6 member the name
`preferHardware`, which PlayWithOptions' argument already has. Inside
PlayWithOptions the member store became a self-assignment of the argument and
the test read the argument, and the proof gave DIFF in the `.text` of
`?PlayWithOptions@Sound@@QAEHHKH@Z` (work/naming/w24/first-run-report.txt).
The member is `hardwarePreferred` instead. The same run also caught the
SoultreeSurface and UnknownTimer uses that the first script missed (compile
failures in the new tree), which work/naming/w24/editC.py renamed.

Fixture pins: no digest changed, so nothing was repinned. 76 test modules
reach a changed file or a renamed name (work/naming/w24/pick_tests.py); all
84 of their tests pass.

### Fields and parameters

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `TrackGameViewOwner` (TrackGame.h) | `field_0xac` | `gateCount` | 1 | TrackOverlay's instrument rows print `LoadResourceString(0x13ad)` (LANG.DLL: "Gate: ") with `"%s %d / %d"`, `lapGate + 1` and this value. RaceStatus.cpp (`0x004e6a50`) wraps a racer's next gate by it. The bike race owner still stores a float there through a cast (FollowRacerNearMisses.cpp, see Wave 5); that role keeps the cast and has no name of its own. |
| `InputDevice` | `field_0x14_axis0` to `field_0x14_axis5` | `hasXAxis`, `hasYAxis`, `hasZAxis`, `hasRxAxis`, `hasRyAxis`, `hasRzAxis` | 2 | PCJoystickDevice's EnumAxisObjectsCallback (`0x004c2cb0`) sets each bit when the DirectInput object's guidType is GUID_XAxis, GUID_YAxis, GUID_ZAxis, GUID_RxAxis, GUID_RyAxis or GUID_RzAxis. Each bit then gates the DIPROP_RANGE GetProperty at DIJOYSTATE offsets 0, 4, 8, 12, 16 and 20 (lX to lRz), and JoystickDevice reads that axis only when its bit is set. |
| `Sound` (PCAudio.h) | `field_0x1f4_bit6` | `hardwarePreferred` | 2 | PlayWithOptions stores its `preferHardware` argument there and then plays with flag 2 (DSBPLAY_LOCHARDWARE) when it is set and hardware 3D buffers are free, else with flag 4 (DSBPLAY_LOCSOFTWARE). The constructor and ReleaseBuffers clear it. The argument already has the name `preferHardware`, so the member could not take it (see the negative control). |
| `Sound` (PCAudio.h) | `field_0x1f4_bit7` | `loadQueued` | 2 | PlayWithOptions sets it when it hands a sound whose buffer is not ready to the loader queue (QueueSoundLoad), and only then. IsPlaying reports the sound as playing while it is set and the buffer is not ready, and the loader thread (0x004bdc00) clears it when the buffer is filled. |
| `SoundGroup` | `field_0x2c_bit0` | `playEnabled` | 3 | The constructor sets it, and PlayWithOptions returns without playing a member when it is clear. No other writer was found, so the name rests on that one test. |
| `TrackGameMode` raceSettings (TrackGame.h) | `field_0x18c[0x60]` | `lobbySlots` | 2 | SelectGamePicProcs.cpp copies it into `lobbySlots.slots` (8 LobbySlot of 12 bytes: 0x60), and the lobby start message senders copy `lobbySlots.slots` into it (Group5_MultiPlayerDlg.cpp, SelectGamePicProcsNearMisses.cpp). The array type is kept. |
| `UnknownBlitSource` (PCRenderTarget.h) | `field_0x70` | `systemSurface` | 2 | PCRenderTarget's Blit (`0x004c53f0`) passes it to Blt as the source surface. The callers pass PCTextureMaps, whose +0x70 is `systemSurface`. |
| `PCVideoCard` | `field_0x198` | `surfacePalette` | 2 | The constructor stores 0, and every read (`0x004cacbb`, `0x004cade4`, GameCursor.cpp, PartialTextureUploads.cpp) passes it as CreateSurface's `surfacePalette` argument, which other callers fill with a palette. |
| `DDSurfaceDesc2` (RenderInterfaces.h) | `field_0x14` (union with `backBufferCount`) | `depth` | 2 | DDSURFACEDESC2's union of `dwBackBufferCount` and `dwDepth`. Nothing reads it. |
| `DPMsgDestroyPlayerOrGroup` (QuarryStuntEvent.cpp, SelectGamePicProcs.cpp) | `field_0x04` | `playerType` | 2 | DPMSG_DESTROYPLAYERORGROUP's `dwPlayerType`, between `dwType` (5, DPSYS_DESTROYPLAYERORGROUP) and `dpId`. Nothing reads it (SDK layout, as in Wave 19). |
| `UnknownGuiRgb` (GUIManager.cpp) | `field_0x00` to `field_0x02` | `red`, `green`, `blue` | 2 | CreateFilledTexture (`0x00486740`) fills them with `color >> 16`, `color >> 8` and `color`, then loads the pixels as source format 0x378, whose pixel is RgbPixel {red, green, blue}. |
| `UnknownTimer` (TextureMapManager.h) | `field_0x04` | `peakSample` | 2 | LargestRecentSample (`0x004cb690`) returns it while the interval runs, and RecordSample (`0x004cb6b0`) stores a larger sample in it. |
| `SoultreeSurface` (D3DIMSoulTree.h) | `field_0x2c`, `field_0x30`, `field_0x34` | `mappingScale`, `mappingOffsetU`, `mappingOffsetV` | 2 | The draw passes their addresses to ManagedTexture::RemapTexCoordsIfMoved as `scale`, `offsetU` and `offsetV`, and restoring the coordinates resets them to 1.0, 0 and 0, as Griddraw.h's records named `mappingScale`, `mappingOffsetU` and `mappingOffsetV` are. The two offsets keep their int type. |
| `GridManagedTexture::RemapTexCoordsIfMoved` (Griddraw.h, Group5_GridManagedTexture.cpp; both since retired) | `a`, `b`, `c` | `scale`, `offsetU`, `offsetV` | 2 | The view forwarded them to ManagedTexture::RemapTexCoordsIfMoved, whose parameters have these names. |
| `CarProceduralSensorContact` (CarProcedural.cpp) | `field_0x08` | `normal` | 2 | The car copies it into the ground normal in place of QueryGround's normal, and the value feeds `smoothedNormal`. |
| `Scene` (SceneManager.h) | `field_0x88` | `groundProbeMask` | 3 | 0x004ea7e0 stores its last argument (`flag`, now `probeMask`) there; Quarry passes 8. The scene loader passes it to LoadPhysicsModel as `probeMask`, which the physics object keeps as `groundProbeMask`. The canonical names are tier 3. |

Left as placeholders:

- TrackGameViewOwner +0xac in the bike race owner: a float stored through
  a cast (5.0 when the followed racer changes); its own role has no name.
- Overlay `field_0x40` (a copy of the render target's surfacePixelFormat),
  HiResMeter `field_0x38` (the last selected timer) and TrackGame
  `field_0x1bdc` (saved in the profile): no reader that decides a role was
  found.
- Overlay::Attach's `a12` and TextService::Create's `a10`: forwarded, never
  interpreted.
- D3DIMSoultreeCharacter `d3d_field_0x1a4[0x6c]`: a 0x50-byte name followed
  by ints; naming it would need a split. Split since into `sltFileName[0x50]`,
  `d3d_field_0x1f4[4]`, `loadDesc`, `loadInfoCopy` and `loadUseOptions`.
- The sound and graphics option blocks' `field_0x0c`/`field_0x24`/`field_0x14`,
  RaceSound `field_0x40`, Cube `field_0x10`, RacerStanding +0x04/+0x08,
  UIDialog `field_0x180` and `field_0xd4`, GridTerrain `field_0xc9c`/`0xca0`,
  the Terrain/FollowCamera header word +0xbe8 and FollowCamera
  `field_0x33c`: as in Wave 23, their uses do not decide a role.
- The union int aliases of named UI members (UIScrollBar +0x1ec/+0x204/+0x218,
  UIListBox +0x218, UIEditBox +0x204/+0x208): kept for codegen; a name would
  add nothing to the member they alias.
- `Scene::UnknownFunction4ea7e0` (it stores the owner and settings and adds
  the sound group) and the generic parameters listed in Wave 22.

## Wave 25: the view types named after the class they view

Wave 25 renames 149 `Unknown*` types, typedefs and inline methods. The views
are partial declarations of a retail class, seen by one consumer. Each one
is named `<Consumer><Class>View`, and the class is the one the view's
constructor, vtable write, RTTI or member offsets identify. Several
consumers view the same class (KrustyBike is seen from EventManager,
BikeRace, the visual cue, the number, the runway, the bonus, the cue gate,
the instrument and the chat overlays), so the consumer prefix keeps the
views apart. Wave 18's declaration count still forbids merging them. A
record or a network message takes its role name instead
(`RacerStateMessage`, `KrustyVcrGridEntry`, `VcrTickRecord`). Tier 2 means
the class or role is fixed by a constructor, vtable write, RTTI, the
member offsets shared with the named class, or an SDK layout. Tier 3 means
the role rests on how one consumer uses the object.

Names only: no declaration, typedef, forward declaration or member was
added or removed, and no static, global or type of a static or global was
renamed. Every edited file keeps its line count. The excluded progress
documents (NEAR_MISS_INDEX.md, REBUILD_GAPS.md, STATUS.md,
config/decompilation_progress.json) spell none of the renamed names.

`git grep -ohE '\bUnknown[A-Za-z0-9_]*' -- src samples` fell from 2704 uses
(366 names) to 1317 uses (217 names). `field_0xNN` stays at 1786 uses and
the placeholder method names (`UnknownVirtualSlotN`, `UnknownMethodN`,
`Method_`, `Fn_`) stay at 85.

Method:

- work/naming/w25/triage.txt lists every remaining name with its uses and
  definitions. The specs work/naming/w25/specA.py, specB.py and specC.py
  hold each row with its tier and evidence. work/naming/w25/check.py flags
  names with no use, new names that already exist as an identifier or
  inside a decorated name, duplicates, and variables whose type is the old
  name (static or global hazard).
- check.py stopped two renames. `UnknownProgressCallback` could not take
  `LoadProgressCallback`, which is already the name of the function
  0x0045cb20 that is passed through it, so the typedef is `LoadProgressFn`.
  `UnknownSoultreeClipper` is the type of the extern `g_visibilityClipper`
  in D3DIMSoulTreeNearMisses.cpp, so it keeps its name. (The view is gone
  since 2026-12-07: D3DIMSoulTree.cpp includes VisibilityClipper.h.)
- work/naming/rename.py rewrote each name as an identifier and inside
  decorated names (`PAVOld@@`, `?Method@Old@@`, `??0Old@@`) across the
  tracked tree, .bindings.json keys, tools/run_calibration.py, tests and docs
  included (work/naming/w25/map.json).

Result: one proof over every unit whose closure reaches a changed source
(272 units), from dc8253e8 to the renamed tree. The map
(work/naming/w25/proofmap.json) holds `Old@` -> `New@` for every rename.

- 199 IDENTICAL, 71 NAME-ONLY, 1 IDENTICAL-COMDAT-ORDER (Group4_DlgMain.cpp)
  and 1 NAME-ONLY+COMDAT-ORDER (DlgProcsNearMisses.cpp).

There was no DIFF in the final tree, no compile failure, and no .bss or
.data offset moved.

- The first run renamed `UnknownSoultreeQuadTreeObject` as well and gave
  DIFF in D3DIMSoulTree.cpp. The type descriptor
  `??_R0?AVSoultreeQuadTreeObjectView@@@8` is emitted in `.data`, so the
  name's length changes the section. The rename was reverted. A 70-unit
  rerun over the files that spell the name gave 45 IDENTICAL, 23 NAME-ONLY,
  1 IDENTICAL-COMDAT-ORDER and 1 NAME-ONLY+COMDAT-ORDER.
- Negative control: GameUiNearMisses.cpp and bikerace.cpp proved with an
  empty map give DIFF in the relocations of `?EnterHover@UIControl@@UAEHXZ`
  and `?PickerHitCallback@@YAXPAVCollisionObject@@0@Z`. These are the
  renamed symbols they reference.

Fixture pins: the whole-object digests of 48 NAME-ONLY units changed with
the decorated names, in 45 fixture files and three test modules
(test_race_sound_refill's RaceSoundNearMisses.cpp aggregate and
test_bike_connections' KrustyBike.cpp and
KrustyBikeNearMisses.cpp tuples). They were repinned with
work/naming/repin.py, repin2.py and w16_repin3.py, and by hand for the
three test modules. Each one is checked against the proof's NAME-ONLY
verdict for the unit, and no IDENTICAL or DIFF unit was repinned.
115 test modules reach a changed file, a renamed name or a repinned digest
(work/naming/w25/pick_tests.py, pinmods.py). All of them pass
(160 tests, 1 skipped). tools/static_check.py passes. tools/audit_bindings.py reports
0 mismatches and the same 6 `_kVec3*`/`_g_gridRow*` symbol conflicts that
the base dc8253e8 already reports without a linked build.

Left for later:

- Statics, globals and the types of statics: `UnknownStatic65b478`,
  `UnknownFontTextureManager`, `UnknownSoultreeStaticVector`,
  `UnknownKrustyUIVector`, `UnknownVisibilityStatic`, the `UnknownOpt*Settings`
  blocks, `UnknownBikeAIFilter` (0x00577ac0), `UnknownCubeTextureMapping`
  (0x0057ea10), `UnknownEcoDetailBand` (0x0056a600/0x0056a740),
  `UnknownBonusKey` (0x0056c820), `UnknownFilterKeys` (0x00689940),
  `UnknownSceneKeyword` and its sample siblings, and `UnknownSoultreeClipper`
  (the extern `g_visibilityClipper`).
- `UnknownSoultreeQuadTreeObject`: its RTTI type descriptor is emitted, so a
  rename changes `.data` (see above). Merged since into `QuadTreeObject`
  (src/krusty2/QuadTreeObject.h), whose descriptor is retail's.
- Shared stubs and folded helpers (`UnknownFunction4de580`,
  `UnknownFunction464e80`, `UnknownFunction464e90`, `UnknownFolded4de580`)
  and `Scene::UnknownFunction4ea7e0`.
- Views whose class is not yet fixed: `UnknownTexturePalette` and
  `UnknownCursorAnimation` (blocked merges), `UnknownSoultreeNodeView`,
  `UnknownSoultreeMesh`, `UnknownSoultreeCameraView`, `UnknownKrustyUIModelObject`,
  `UnknownResourceEntry`, `UnknownGridEntry`, `UnknownGridDraw`, `UnknownTimer`,
  `UnknownCubeTextureContext`, `UnknownTrackGameModeOptions*`,
  `UnknownSoundNotifier`, `UnknownInlineButton`, `UnknownBikeAIPath`, the
  Wrecker, Recorder, Background, Scene emitter and Podium views, and the
  remaining single-file helpers in work/naming/w25/triage.txt.
- The fields and parameters listed at the end of Waves 23 and 24. Their uses
  still do not decide a role, and this wave found no new reader for them.

### Race, bike race, 3D object and overlay views

| Old | New | Tier | Rewrites | Evidence |
| --- | --- | --- | --- | --- |
| `UnknownEventRacer` | `EventKrustyBikeView` | 2 | 166 | RaceView.h: a vfptr at +0 and GameObject through a vbptr at +4, as KrustyBike's RTTI (virtual GameObject base, pdisp 4); its methods (0x004925a0, 0x00496f90) are KrustyBike.cpp code and its members sit at KrustyBike offsets (aiKind +0x734, isRemote +0x735, isGhost +0x736). |
| `UnknownKrustyBikeView` | `EventBikeRaceView` | 2 | 129 | TrackGameViewOwner+0x34: its methods are bikerace.cpp code (NextCameraTarget 0x0041f1d0, RestartRace 0x00420650, NextBike 0x004204e0; 0x004210f0 is bound as BikeRace::WriteRelativePositions) and its members are BikeRace's (localRacer +0x38, raceSound +0x44, raceCamera +0x50, youIndicator +0x60). |
| `UnknownKrustyBikeViewReplay` | `EventKrustyVCRView` | 2 | 2 | BikeRace+0x1a0 is the replay being recorded or played, a KrustyVCR (BikeRace.h). |
| `UnknownEventRacerModel` | `EventBikeWheelView` | 2 | 2 | A racer's +0x5f0 is Bike::frontWheel; its +0x200 is VehicleWheel nodePosition. |
| `UnknownBikeRaceRacer` | `BikeRaceKrustyBikeView` | 2 | 147 | BikeRace.h: its constructor is KrustyBike's (0x0048fa60), its slots are KrustyBike's (vtable 0x00554548, object_offset 0) and it reaches GameObject through the vbptr at +4. |
| `UnknownBikeRaceRacerInfo` | `LodBikeRaceView` (retired, unused) | 2 | 3 | A racer's +0x740 is its BikeRace (RaceView.h bikeView); +0x18c is BikeRace's "ForceHighLOD". |
| `UnknownBikeRaceRacerPart604` | `BikeRaceWreckerView` | 2 | 2 | A racer's +0x604 is the Wrecker (Bike SetupWrecker); +0x38 is Wrecker::collisionModel. |
| `UnknownBikeRaceViews` | `BikeRaceRaceSoundView` | 2 | 5 | BikeRace+0x44 is the RaceSound (RaceView.h raceSound); +0x3c and +0x44 are RaceSound's engineGroup and effectsGroup. |
| `UnknownBikeRaceCharacter` | `BikeRaceD3DIMSoultreeCharacterView` | 2 | 13 | Its slots 0-11 are D3DIMSoultreeCharacter's primary slots (LoadCharacter is slot 11) and 0x004a8b10 is the character's SetMotionByName. Merged into `D3DIMSoultreeCharacter`: BikeRace constructs the flag girl as one; `motionFinished` is `motionStopped`. |
| `UnknownBikeRaceMesh` | `StartD3DIMSoultreeObjectView` | 2 | 13 | The model at +0x1a0 of the start character and of the BikeRace+0x64/+0x6c objects; the methods called on it are D3DIMSoultreeObject's (0x004444c0, 0x004fc630, 0x004fbd70) and +0x28c is the LOD table. Merged into `D3DIMSoultreeObject` (BikeRace.h) when bikerace.cpp moved to direct canonical calls. |
| `UnknownBikeRaceModel` | `RacerD3DIMSoultreeObjectView` | 2 | 34 | A racer's +0x3bc model and its rider's +0x1a0: 0x00444d00, 0x00444d40 and 0x00444c70 are D3DIMSoulTree/D3DIMSoultreeModifier code, and +0x274/+0x27c/+0x280/+0x28c are the LOD count, level, distances and table. Merged into `D3DIMSoultreeObject` (BikeRace.h) when bikerace.cpp moved to direct canonical calls. |
| `UnknownBikeRaceMeshGroup` | `BikeRaceSoultreeLodView` | 2 | 5 | An entry of the +0x28c LOD table (8 bytes): D3DIMSoulTree's SoultreeLod, item count and surfaces. Merged into `SoultreeLod` when bikerace.cpp moved to direct canonical calls. |
| `UnknownBikeRaceMeshItem` | `BikeRaceSoultreeSurfaceView` | 3 | 3 | One of a LOD's surfaces (0x38 bytes); ReplaceMeshId walks its ids. Merged into `SoultreeSurface` when bikerace.cpp moved to direct canonical calls. |
| `UnknownBikeRaceRider` | `BikeRaceRiderView` -> `CollisionCharacter` | 3 | 6 | A racer's +0x5c4 rider character, seen only for its +0x1a0 model. |
| `UnknownBikeRaceNetPlayer` | `BikeRaceGridEntryView` | 2 | 7 | TrackGame+0x2ebc (race settings +0x14c) is the grid; +0x04 is GridEntry::points (TrackGame.h). |
| `UnknownKrustyVcrRecord` | `KrustyVcrGridEntry` -> `GridEntry` | 2 | 3 | KrustyVCR+0x25c holds the race settings' grid (+0x14c) copied with the settings: player id and points per slot. |
| `UnknownKrustyVcrRacer` | `KrustyVcrRacerRecord` | 2 | 2 | KrustyVCR+0x300: the 0x124-byte record KrustyVCR::SetRacer (0x0049c070) writes and GetRacer (0x0049c1e0) reads. |
| `UnknownBikeRaceEventAi` | `EventAiRacerRecord` | 2 | 5 | EventManager+0x444: one 0xcc-byte record per AI racer (textures, model path, engine, skill) that the loader reads. Declared in EventManager.h as `aiRacers[11]` (+0x444); eleven 0xcc records fill the object to 0xd08. |
| `UnknownBikeRaceView6c` | `StartObjectCharacterView` | 3 | 9 | BikeRace+0x64/+0x6c ("StartGate.slb", "30SecMan.slt"): vbptr GameObject at +4, model at +0x1a0 and CollisionCharacter::collisionObject at +0x210; the class is not established. Merged into `CollisionCharacter`: BikeRace+0x64/+0x6c come from Scene::FindEntryByFileName (a `CollisionCharacter*`); `model` is `modelNode`. |
| `UnknownBikeRaceColliderBase` | `StartObjectColliderBase` | 3 | 2 | The object at +0x210 of the 30SecMan: a base with its own vfptr in front of the GameObject part 0x00421050 releases. Merged into `CollisionObject` (QuadTreeObject at +0). |
| `UnknownBikeRaceCollider` | `StartObjectCollider` | 3 | 2 | The same object with its GameObject base. Merged into `CollisionObject` (GameObject part at +0xc). |
| `UnknownBikeRaceProjector` | `BikeRaceTerrainView` | 2 | 26 | BikeRace+0x4c: 0x00507c10 is Terrain::QueryGround and +0x40 is Terrain::gridCellSize. Merged into `Terrain` when bikerace.cpp moved to direct canonical calls. |
| `UnknownBikeRaceObjectFlags` | `BikeRaceGameObjectFlags` | 2 | 10 | GameObject's +0x25 flags (GameObject.h keeps them protected). Merged into `GameObject` (`isEnabled` is public). |
| `UnknownBikeRaceSceneCharacter` | `BikeRaceSceneCharacterView` | 3 | 13 | A Scene+0xb4 entry with bit 3 set, reaching its GameObject flags through a vbptr at +4. Merged into `CollisionCharacter` (SceneAnimation::character). |
| `UnknownBikeRaceCameraView` | `BikeRaceKrustyBikeCameraView` | 2 | 8 | BikeRace+0x50 is the KrustyBikeCamera; the members are FollowCamera's +0x244/+0x274, VehicleCamera's +0x384..+0x394, BikeCamera's +0x3b0 and KrustyBikeCamera's +0x3b4. |
| `UnknownBikeRaceShadow` | `BikeRaceProjectedShadowView` | 2 | 18 | BikeRace+0x5c: 0x004dab00 and 0x004dab90 are ProjectedShadow.cpp code (RTTI ProjectedShadow). Merged into `ProjectedShadow` when bikerace.cpp moved to direct canonical calls. |
| `UnknownBikeRacePickModel` | `PickPhysicsObjectView` | 2 | 2 | A scene caster's +0x08 physics object: +0x128 is SoultreePhysicsBaseObject::collisionObject. |
| `UnknownBikeRacePickCaster` | `PickSceneStaticModelView` | 2 | 3 | A Scene+0xb8 caster: SceneStaticModel's flags, physicsObject (+0x08) and collisionObject (+0x0c). |
| `UnknownBikeRacePickCharacter` | `PickCollisionCharacterView` | 2 | 2 | +0x210 is CollisionCharacter::collisionObject. |
| `UnknownBikeRacePickObject` | `PickProceduralObjectView` | 3 | 2 | A Scene+0xb4 procedural entry's object; +0x3c is its collision. |
| `UnknownBikeRaceVcrTick` | `VcrTickRecord` | 2 | 4 | Replay record kind -1: the time played and the tick count. |
| `UnknownBikeRaceVcrFollow` | `VcrFollowRecord` | 2 | 9 | Record and message kind 0x87: FollowRacer sends the followed racer's networkPlayerId, RecordFrame matches it to recorderId. |
| `UnknownBikeRaceNetState` | `RacerStateMessage` | 2 | 7 | Network message 1 (0x58 bytes): the KbBikeMessage layout the sender builds (position, angles, velocities, time). |
| `UnknownBikeRaceNetMessage13` | `RacerDeltaMessage` | 2 | 9 | Network message 13, which KrustyBike 0x004933e0 applies as deltas (KbNetDelta). |
| `UnknownBikeRaceNetScore` | `RacerScoreMessage` | 2 | 5 | Network message 10: racer index and KrustyBike score (+0x768). |
| `UnknownBikeRaceNetStamp` | `TimeStampMessage` | 2 | 5 | Network messages 0x84 (a time stamp at +4) and 0x85 (text at +4). |
| `UnknownBikeRaceRacerPart` | `ReceivedRacerState` | 2 | 14 | One of a racer's received states (+0x11c8, newest first): a message 1 state, its flags and a fresh flag (as TagBallReceivedState). |
| `UnknownBikeRaceBikeSetup` | `BikeEngineSetup` | 2 | 33 | The 0x5c-byte engine setup (engine size, four-stroke, KrustyUI "Weight", preset curve, "RPMLowerLimit"/"RPMUpperLimit") KrustyBike::Load takes as `setup`. |
| `UnknownBikeRaceUiModel` | `BikeRaceManufacturerRecord` | 3 | 10 | KrustyUI+0x48 records (0xc8 bytes, "ModelFile" at +0x40); the bike records' +0 indexes them. |
| `UnknownBikeRaceUiChoice` | `BikeRaceBikeRecord` | 3 | 6 | KrustyUI+0x50 records (0x94 bytes): manufacturer index, bike name, engine size, four-stroke flag. |
| `UnknownFunctionFollow` | `StartFollowing` | 2 | 7 | Inline (three times in 0x0041eb20): follows `racer`, restoring the previous racer's LOD and setting the camera's followed bike and racer. |
| `UnknownFunctionTargetCaster` | `TargetShadowCaster` | 2 | 3 | Inline: stores a scene shadow caster as the target and clears the others. |
| `UnknownFunctionTargetCharacter` | `TargetSceneCharacter` | 2 | 4 | Inline: stores a scene character as targetCharacter and clears the others. |
| `UnknownFunctionTargetObject` | `TargetSceneObject` | 2 | 4 | Inline: stores a scene procedural object as targetCar and clears the others. |
| `UnknownFunctionFreeNodes` | `FreeGateList` | 2 | 4 | Inline: frees each RaceGate of gateList (DebugFree at bikerace.cpp line 0xd3) and clears it. |
| `UnknownVisualCueRacer` | `VisualCueKrustyBikeView` | 2 | 11 | The racers BikeRace::NextBike (0x004204e0) returns: vfptr at +0, GameObject through the vbptr at +4 (KrustyBike RTTI). |
| `UnknownNumberCamera` | `NumberCameraView` | 2 | 11 | NumberObjectManager+0x34: Camera's +0x170 position, +0x17c/+0x188 axes and +0x198 focal length. Merged into `Camera`: NumberObjectManager::SetupDigits takes a `Camera*` (BikeRace passes its KrustyBikeCamera). |
| `UnknownNumberRacerState` | `NumberKrustyBikeView` | 2 | 2 | BikeRace's localRacer; +0x76c is the racer's offTrackTime. |
| `UnknownNumberRacer` | `NumberBikeRaceView` | 2 | 10 | NumberObjectManager+0x2c: BikeRace's localRacer (+0x38), 30SecMan (+0x6c) and startCountdown (+0x15c). |
| `UnknownRunwayTrackPos` | `RunwayTrackPos` | 2 | 11 | Track.h's TrackPos (node, segment, t), as Track::PointAt (0x00518080) takes it. Merged into `TrackPos` (Track.h). |
| `UnknownRunwayTrack` | `RunwayTrackView` | 2 | 9 | BikeRace's raceTrack (+0x48); 0x00518080 is Track::PointAt. Merged into `Track`: the lights and the cue call Track::PointAt directly, and the Group5 bring-up forwarder is gone. |
| `UnknownRunwayView` | `RunwayBikeRaceView` | 2 | 2 | A racer's +0x740 BikeRace, read only for raceTrack (+0x48). Merged into `BikeRace`. |
| `UnknownRunwayRacerPart` | `RunwayRaceStatusNodeView` | 2 | 2 | A racer's +0x744 RaceStatusNode: placedPos (+0x38) and progressPos (+0x44). Merged into `RaceStatusNode` (RaceView.h). |
| `UnknownRunwayRacer` | `RunwayKrustyBikeView` | 2 | 13 | The racer NationalRace passes (its view's +0x38): trackPoint, bikeView, statusNode, onTrack, hasFinished at the KrustyBike offsets of RaceView.h. |
| `UnknownRunwayTerrain` | `RunwayTerrainView` | 2 | 25 | NationalRace+0x40; 0x00507c10 is Terrain::QueryGround. Merged into `Terrain`: SetupLights and LoadVisualCue take a `Terrain*`. |
| `UnknownVisualCueCamera` | `VisualCueKrustyBikeCameraView` | 2 | 2 | BikeRace's raceCamera (+0x50), a KrustyBikeCamera; +0x3b0 is BikeCamera's followed bike. |
| `UnknownVisualCueView` | `VisualCueBikeRaceView` | 2 | 17 | VisualCue+0xa8: BikeRace::NextBike (0x004204e0), localRacer +0x38, raceTrack +0x48, raceCamera +0x50, racing +0x18a. |
| `UnknownBonusRacerPart` | `BonusSoultreeObjectView` -> `SoultreeObject` | 2 | 8 | A racer's +0x3bc model node; 0x004fc970 is SoultreeObject::GetPosition. |
| `UnknownBonusRacerModel` | `BonusBikeWheelView` | 2 | 2 | The racer's rearWheel (Bike +0x5f4); +0x230 is BikeWheel rollDirection. |
| `UnknownBonusRacerState` | `BonusKrustyBikeView` | 2 | 2 | BikeRace's localRacer: model node +0x3bc, crashState +0x444, rearWheel +0x5f4. |
| `UnknownBonusRacer` | `BonusBikeRaceView` | 2 | 9 | BonusObjectManager+0x2c, read only for BikeRace's localRacer (+0x38). |
| `UnknownBonusCamera` | `BonusCameraView` | 2 | 11 | The render target's current camera: Camera's +0x16c field of view, +0x170 position, +0x198 focal length. Merged into `Camera`: BonusObjectManager::SetupCounter takes a `Camera*`. |
| `UnknownBonusRenderTarget` | `BonusRenderTargetView` | 2 | 2 | g_TrackGame+0x10, the render target; +0x08 is its current camera. Merged into `RenderTarget`. |
| `UnknownKrustyRacerRef` | `CueGateKrustyBikeView` | 2 | 3 | The camera's followed racer; +0x7b8 is the racer's lapGate. |
| `UnknownKrustyCamera` | `CueKrustyBikeCameraView` | 2 | 2 | BikeRace's raceCamera (KrustyBikeCamera); +0x3b4 is its followed racer. |
| `UnknownKrustyCameraHolder` | `CueBikeRaceView` | 2 | 2 | The course event's +0x34 race view (BikeRace), read for raceCamera (+0x50). |
| `UnknownKrustyGate` | `CueCourseGate` | 2 | 2 | One 24-byte gate record at the course event's +0xd8 (RaceGatePose: centre and direction). |
| `UnknownKrustyCourse` | `CueCourseEventView` | 3 | 2 | TrackGame+0x560 (the Baja/Enduro event): raceView at +0x34, gate records at +0xd8. Its class is not established. |
| `UnknownKrustyFollowed` | `CueTagCameraView` | 3 | 2 | The tag event's raceCamera (+0x3c): GameObject flags at +0x25 and KrustyBikeCamera's followed racer at +0x3b4. |
| `UnknownKrustyNode` | `CueTagBallView` | 2 | 2 | TrackGameViewOwner::ball (the tag ball); its SoultreeObject subobject at +0x21c. |
| `UnknownKrustyPlayer` | `CueTagEventView` | 3 | 2 | TrackGame+0x568 (the Tag event): raceCamera +0x3c, followedRacer +0xa8, ball +0xdc. Its class is not established. |
| `UnknownKrustyGame` | `CueTrackGameView` | 2 | 15 | The game global 0x0056e26c (g_TrackGame): render target +0x10, events +0x560/+0x568, cameraMode +0x2d74. |
| `UnknownInstrumentState` | `InstrumentKrustyBikeView` | 2 | 3 | InstrumentOverlay+0x184's +0x3b4 (the followed racer): airborne +0x108, isGhost +0x736, lastLapTime +0x74c, fastestLap +0x750, finishPosition +0x784 at KrustyBike offsets. |
| `UnknownInstrumentSource` | `InstrumentKrustyBikeCameraView` | 2 | 10 | InstrumentOverlay+0x184, read only for +0x3b4, KrustyBikeCamera's followed racer. |
| `UnknownTerrain` | `OverlayTerrainView` | 2 | 31 | 0x00506e90 casts a segment against the terrain and 0x00507960 is Terrain::SelectQuality (src/krusty2/Terrain.h). |
| `UnknownNameOverlayWorld` | `NameOverlayEventView` | 3 | 11 | NameOverlay+0x12c, read only for its terrain at +0x4c. |
| `UnknownStatsSource` | `StatsBikeRaceView` | 2 | 7 | StatsOverlay+0x124: BikeRace::NextBike (0x004204e0), localRacer +0x38, replayTime +0x1b8. |
| `UnknownRadarCamera` | `RadarKrustyBikeCameraView` | 2 | 3 | The camera RadarOverlay's loader is given (KrustyBikeCamera); +0x3b0 is the followed bike. |
| `UnknownRadarGate` | `RadarGatePose` | 2 | 2 | The gate event's +0xd8 records: position and direction (BikeRace.h's RaceGatePose). |
| `UnknownRadarGateEntry` | `RadarGateObjectView` | 2 | 2 | The gate event's +0x420 entries (BikeRace.h's RaceGateObject): draw flag +0x30, half width +0x50. |
| `UnknownRadarGateOwner` | `RadarGateEventView` | 2 | 3 | TrackGame+0x560 as RadarOverlay reads it (BikeRace.h's RaceGateEvent): gate count +0xac, current/next gate, records +0xd8, entries +0x420. |
| `UnknownChatRacerState` | `ChatSoultreeObjectView` -> `SoultreeObject` | 3 | 2 | A racer's +0x3bc model, read for +0x14c (hides the name tag). |
| `UnknownChatRacer` | `ChatKrustyBikeView` -> `KrustyBike` | 2 | 22 | The racers BikeRace::NextBike returns: Vehicle driveForceScale +0x4a4, name +0x5e0, finishPosition +0x784. |
| `UnknownChatCamera` | `ChatKrustyBikeCameraView` | 2 | 3 | ChatOverlay+0x128: KrustyBikeCamera's followed racer at +0x3b4. |
| `UnknownChatView` | `ChatBikeRaceView` | 2 | 15 | ChatOverlay+0x12c: BikeRace::NextBike (0x004204e0) and localRacer +0x38. |

### Quarry loader, camera, GUI, ground fog and ecosystem views

| Old | New | Tier | Rewrites | Evidence |
| --- | --- | --- | --- | --- |
| `UnknownQuarryPhysicsObject` | `QuarryLoadPhysicsObjectView` -> `SoultreePhysicsObject` | 2 | 12 | PhysicsObject members the loader reads |
| `UnknownQuarryTerrain` | `QuarryLoadTerrainView` -> `Terrain` | 2 | 4 | Terrain (QueryGround 0x00507c10) |
| `UnknownQuarryCar` | `QuarryLoadCarProceduralView` | 2 | 4 | CarProcedural fields the loader sets Merged into `CarProcedural` (CarProcedural.h); the loader sets `groundProvider` directly. |
| `UnknownQuarryRacerRider` | `QuarryLoadRiderView` | 3 | 4 | rider member of the racer as the loader reads it |
| `UnknownQuarryRacerState` | `QuarryLoadWreckerView` | 2 | 4 | Wrecker offsets on the racer |
| `UnknownQuarryRaceView` | `QuarryLoadLodBikeRaceView` | 2 | 4 | LodBikeRace members |
| `UnknownQuarryRacer` | `QuarryLoadKrustyBikeView` | 2 | 21 | KrustyBike members |
| `UnknownQuarryRaceCharacter` | `QuarryLoadStartObjectView` | 3 | 6 | start-object character the loader places Merged into `CollisionCharacter` (BikeRace::startGate/thirtySecondMan). |
| `UnknownQuarryRace` | `QuarryLoadBikeRaceView` | 2 | 78 | ctor 0x00417c30 = BikeRace, Create 0x00417ed0 |
| `UnknownQuarryBikeCamera` | `QuarryLoadKrustyBikeCameraView` | 2 | 21 | ctor 0x00497cb0 = KrustyBikeCamera |
| `UnknownQuarryFog` | `QuarryLoadFogView` | 2 | 7 | 0x0046262f writes Fog vtable 0x005526dc |
| `UnknownQuarryFogObject` | `QuarryLoadFogOffView` | 2 | 6 | 0x00462e1d writes FogOff vtable 0x0055274c |
| `UnknownQuarryFogLink` | `QuarryLoadFogOnView` | 2 | 7 | 0x00462e9d writes FogOn vtable 0x005527bc |
| `UnknownQuarryRaceObject` | `QuarryLoadSoultreeQuadTreeRendererView` | 2 | 11 | 0x005044b9 writes vtable 0x00558168 |
| `UnknownQuarryVisibility` | `QuarryLoadVisibilityQuadTreeView` | 2 | 7 | ctor 0x0052d340; VisibilityQuadTree : QuadTree, GameObject |
| `UnknownQuarryQuadTreeHead` | `QuarryLoadQuadTreeView` | 2 | 2 | QuadTree head the loader resets |
| `UnknownQuarryOverlayHooks` | `QuarryLoadOverlayHooks` | 3 | 18 | overlay calls the loader makes |
| `UnknownFunction51d730` | `CollectChatRacers` | 2 | 6 | ChatOverlay::CollectRacers 0x0051d730 |
| `UnknownProgressCallback` | `LoadProgressFn` | 2 | 8 | BaseQuarryEvent.h typedef; LoadProgressCallback 0x0045cb20 is the function passed |
| `UnknownQuarryCamera` | `QuarryEventKrustyBikeCameraView` | 2 | 14 | KrustyBikeCamera offsets |
| `UnknownQuarryCameraSubject` | `QuarryEventKrustyBikeView` | 2 | 2 | KrustyBike offsets |
| `UnknownArcadeView` | `ArcadeCameraView` | 2 | 20 | arcade camera fields Merged into `Camera`: ArcadeObject::Create and VisualCue::LoadVisualCue take a `Camera*`. |
| `UnknownRaceSoundCamera` | `RaceSoundKrustyBikeCameraView` | 2 | 13 | KrustyBikeCamera offsets |
| `UnknownRaceStatusCamera` | `RaceStatusKrustyBikeCameraView` | 2 | 2 | KrustyBikeCamera offsets |
| `UnknownCameraBikeState` | `BikeCameraWreckerView` | 2 | 5 | Wrecker offsets |
| `UnknownCameraBikeRider` | `BikeCameraRiderView` | 3 | 4 | rider member |
| `UnknownCameraBikeBody` | `BikeCameraPhysicsRigidBodyView` | 2 | 2 | PhysicsRigidBody offsets |
| `UnknownCameraBike` | `BikeCameraBikeView` | 3 | 2 | bike the camera follows |
| `UnknownCameraVehicle` | `VehicleCameraVehicleView` | 2 | 4 | Vehicle offsets (+0x53c wheelList) |
| `UnknownCameraRider` | `VehicleCameraWheelView` | 2 | 3 | Vehicle+0x53c wheelList entries are VehicleWheel |
| `UnknownInlineRider` | `PickCameraWheel` | 3 | 2 | wheel entry the inline pick reads |
| `UnknownCameraTargetA` | `VehicleCameraCharacterTargetView` | 2 | 3 | character target offsets Merged into `CollisionCharacter` (krusty2/CollisionCharacter.h); VehicleCamera::targetCharacter is a `CollisionCharacter*`. |
| `UnknownCameraTargetB` | `VehicleCameraCarProceduralView` | 2 | 3 | CarProcedural offsets Merged into `CarProcedural` (CarProcedural.h); VehicleCamera::targetCar is a `CarProcedural*`. |
| `UnknownGuiControl` | `GuiControlView` | 2 | 136 | dialog control as GUIUser/ToolTip see it; UIEditBox +0x214 caretRect |
| `UnknownGuiClipper` | `GuiDirectDrawClipper` | 2 | 5 | IDirectDrawClipper slot layout (SetClipList 7, SetHWnd 8) |
| `UnknownGuiDirectDraw` | `GuiDirectDraw` | 2 | 2 | IDirectDraw slot 4 CreateClipper |
| `UnknownGuiSurface` | `GuiDirectDrawSurface` | 2 | 3 | IDirectDrawSurface slot 28 SetClipper |
| `UnknownGroundFogCamera` | `GroundFogCameraView` | 2 | 3 | Camera position +0x170 (same as EcoSystem camera view) |
| `UnknownGroundFogOwner` | `GroundFogRenderTargetView` | 2 | 2 | RenderTarget at GameObject+0x18, camera at +0x08 |
| `UnknownGroundFog` | `GroundFogView` | 3 | 6 | found by name "GroundFog" (0x00484f10); class not established |
| `UnknownGroundFogShader` | `GroundFogCacheOwner` | 3 | 9 | object whose first member caches the fog (0x00484f10) |
| `UnknownFogVertex` | `GroundFogVertex` | 2 | 11 | D3DLVERTEX layout the fog pass edits |
| `UnknownEcoQuadTree` | `EcoQuadTreeView` | 2 | 15 | QuadTree global 0x0068aba4; Insert 0x004dcac0 Merged into `QuadTree` (Vegetation slot 1 takes `QuadTree*`). |
| `UnknownEcoTerrain` | `EcoTerrainView` | 2 | 24 | Terrain QueryGround 0x00507c10 Merged into `Terrain`: EcoSystem::Create takes a `Terrain*` and GetHeightRange is Terrain's 0x00508970. |
| `UnknownEcoHullShape` | `EcoHullShape` | 3 | 6 | CollisionObject shapeType 0 data |
| `UnknownEcoCapsuleShape` | `EcoCapsuleShape` | 3 | 2 | CollisionObject shapeType 3 data |
| `UnknownEcoSphereShape` | `EcoSphereShape` | 3 | 2 | CollisionObject shapeType 4 data |
| `UnknownEcoLight` | `EcoLightEmitterView` | 2 | 16 | LightManager::FindLightOfType 0x004a0190 result Merged into `LightEmitter`: LightingChanged reads ambientRGBA (+0x54) and lightDirection (+0x70); EcoSystem.h's partial LightManager is replaced by LightEmitter.h. |
| `UnknownEcoCamera` | `EcoCameraView` | 2 | 13 | Camera slots 27-32, RenderTarget+0x08 Merged into `Camera`: eyePosition, viewDirection, focalLength, farPlane, viewMatrix and screenMatrix. |
| `UnknownEcoRenderTarget` | `EcoRenderTargetView` | 2 | 14 | GameObject+0x18 render target; IDirect3DDevice7 forwards Merged into `RenderTarget` (currentCamera, targetWidth, verticesDrawn, trianglesDrawn; slot 18 is SetAlphaTest). |
| `UnknownEcoTexture` | `EcoTextureMapView` | 2 | 9 | TextureMap slots 4-19; 0x0050a590 returns TextureMap Merged into `TextureMap`: TerrainLoadTexture already returns one; +0x20 is `mapFormat`. |
| `UnknownEcoModelVertex` | `EcoModelVertex` | 2 | 5 | .slt loader vertex (8 floats) |
| `UnknownEcoVertex` | `EcoLitVertex` | 2 | 9 | D3DLVERTEX FVF 0x1e2 |
| `UnknownEcoVisibilityClipper` | `EcoVisibilityClipperView` | 2 | 9 | visibility clipper 0x00575a98, SphereInFrustum 0x0052fbb0 |
| `UnknownEcoDisplay` | `EcoVideoCardView` | 3 | 2 | TrackGame+0x10; +0x1c0 PCVideoCard::driverColorKeyCaps |
| `UnknownEcoDebugOverlay` | `EcoDebugOverlayView` | 2 | 8 | DebugOverlay Print/Title 0x00447f40/0x00447fa0 Merged into `DebugOverlay` (Print/Title, nextPage +0x26c0). |
| `UnknownEcoTrackGame` | `EcoTrackGameView` | 2 | 48 | cast from g_TrackGame; Game registry slots 20-22 |

### Scene, follow camera and other views

| Old | New | Tier | Rewrites | Evidence |
| --- | --- | --- | --- | --- |
| `UnknownFollowCameraSubject` | `FollowCameraTerrainView` | 2 | 15 | Terrain QueryGround 0x00507c10 |
| `UnknownSceneCollisionObject` | `SceneCollisionObjectView` | 2 | 16 | CollisionObject members SceneManager reads Merged into `CollisionObject` (src/krusty2). |
| `UnknownSceneAnimatedObject` | `SceneCarProceduralView` | 2 | 20 | CarProcedural members Merged into `CarProcedural` (CarProcedural.h). |
| `UnknownSceneObject` | `SceneCollisionCharacterView` | 2 | 29 | CollisionCharacter ctor 0x004318d0 (0x294 bytes); SetMotion 0x004a8b40 Merged into `CollisionCharacter` (src/krusty2). |
| `UnknownKrustyUICharacter` | `KrustyUID3DIMSoultreeCharacterView` | 2 | 13 | RTTI D3DIMSoultreeCharacter. Merged into `D3DIMSoultreeCharacter` (KrustyUI::garageCharacter/riderPreview). |
| `UnknownWreckerParticles` | `WreckerParticleManagerView` | 2 | 7 | RTTI ParticleManager |
| `UnknownCubeVertex` | `CubeLitVertex` | 2 | 7 | D3DLVERTEX layout |

## Wave 26: fields named by the layout they share, and stale comment references

Wave 26 names `field_0xNN` members whose struct is a second view of a layout
that already has names (the soultree surface and vertex group, the BVH box
node, the grid block record, the quadtree object), whose value is copied
from a named record, or whose one reader fixes the role. It also rewrites
the comments and notes that still spell a member by the placeholder it had
before an earlier wave named it. Names only: no declaration, typedef or
member was added, removed or reordered, no array was split, and no static or
type of a static was renamed. Every edited file keeps its line count.
`git grep -ohE '\bfield_0x[0-9a-fA-F]+' -- src samples` fell from 1786 uses
(377 distinct spellings) to 1499 (345): 69 uses went with the 28 renamed
member declarations and the parameter, 218 with the comment edits. `\bUnknown[A-Za-z0-9_]*`
stays at 1317 uses: no type or method was renamed.

Method:

- work/naming/w26/viewmatch.py and pairmatch.py read the compiled layouts
  (work/naming/cv/layouts.json) and list each placeholder whose offset and
  size match a named member of another class that agrees with it on other
  named offsets. Most leads are padding blocks of the Wave 25 views; the
  scalar leads were checked against their uses and retail by hand.
  work/naming/classreads.py lists the retail accesses (work/naming/w26/reads.txt).
- The renames were applied with work/naming/w26/editA.py, editB.py and
  editC.py (work/naming/sub.py, count-checked, line endings kept).
- work/naming/w26/comments.py lists every comment occurrence of a placeholder
  spelling. Each was resolved to the class it names (from its `Class::`
  qualifier, the `->` operand, the enclosing method or the surrounding text)
  and the member now declared at that offset in the canonical header
  (work/naming/w26/comment_edits.json, 192 proposed line edits, 118 left with
  a reason). work/naming/w26/editD.py replaces whole lines at their line
  numbers. It skips Quadtree.cpp, CollisionObject.cpp, FollowCam.cpp,
  TrackOverlayNearMisses.cpp and BikeRaceNearMisses.cpp (21 edits), whose near
  misses are being matched at the same time, and applies 171 edits in 60 files.

Result: one proof over every unit whose closure reaches a changed file
(472 units), from 9fe68b72 to the renamed tree, with an empty map
(work/naming/w26/map.json): no mangled name changed.

| Verdict | Units |
| --- | --- |
| IDENTICAL | 465 |
| IDENTICAL-COMDAT-ORDER | 7 (DlgProcsNearMisses.cpp, SelectGamePicProcsNearMisses.cpp, Group4_DlgMain.cpp, dlgprocs.cpp, krustyui.cpp, OptionProcs.cpp, SelectGamePicProcs.cpp) |
| NAME-ONLY, DIFF, compile failure | 0 |

tests/fixtures/bvh_vector_compare.cpp was compiled in both trees with the
stub `bvh_vector_patches.h` (`static void InstallPatches() {}`), as in
earlier waves; it is IDENTICAL. No .bss or .data offset moved.

Negative control: in the new tree only, the GameObject bit was given the
name `flags`, which the constructor's argument already has. The constructor's
store became `flags = flags;`, a self-assignment of the argument, and the
proof gave DIFF in the `.text` of `??0GameObject@@QAE@H@Z`
(work/naming/w26/negcontrol.txt). The tree was then restored.

Fixture pins: no digest changed, so nothing was repinned.
138 test modules reach a changed file or a renamed name
(work/naming/w26/pick_tests.py); their 233 tests pass except test_emu_diff's vehicle_simulate_frame case (retail_faults 50 != 0), which fails the same way on the base tree 9fe68b72; 1 is skipped. tools/static_check.py
passes.

### Fields and parameters

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `GameObject` | `field_0x25_bit1` | `receivesNetworkMessages` | 2 | Set and cleared with `isEnabled` (constructor, Enable `0x004690b0`, Disable `0x004690a0`), and the only test of it is OnNetworkMessage (`0x00469620`), which forwards the message to a child only when the bit is set. |
| `MorphBastardMeshGroup` (MorphBastardModifier.h) | `field_0x08`, `field_0x0c`, `field_0x10` | `vertices`, `localVertices`, `normals` | 2 | The 0x14-byte group is D3DIMSoulTree.h's SoultreeVertexGroup (node, vertexCount, sourceVertices, transformedVertices, normals). CopyMesh (`0x004a5290`) points them into the copy's `vertices`, `drawnVertices` and `normals`, and ModifyMesh indexes the group by `sourceVertices - mesh->vertices`. |
| `MorphBastardMeshPair` (MorphBastardModifier.h) | `field_0x00`, `field_0x04` | `materialCount`, `materialIndices` | 2 | The 8-byte value at UnknownSoultreeMesh+0x20, which is SoultreeSurface's `materialCount` and `materialIndices` (+0x20, +0x24). The int type is kept. |
| `UnknownSoultreeMesh` (MorphBastardModifier.h) | `field_0x20` | `materials` | 2 | The pair above; CopyMesh copies it as one value. |
| `UnknownSoultreeMesh` (MorphBastardModifier.h) | `field_0x2c`, `field_0x30`, `field_0x34` | `mappingScale`, `mappingOffsetU`, `mappingOffsetV` | 2 | The 0x38-byte mesh is the SoultreeSurface that slot 27 receives (the draw casts the surface to it), and Wave 24 named SoultreeSurface's +0x2c..+0x34 so. The int types are kept. Nothing reads them through this view. |
| `MorphBastardChannel` (MorphBastardModifier.h) | `field_0x64`, `field_0x68` | `currentValue1`, `currentValue2` | 2 | ModifyMesh (`0x004a4c60`) reads `currentValue` for axis 0 and these two for axes 1 and 2; the controller update stores `-angleX`, `-angleZ` and `-angleY` into the three. |
| `UnknownSoultreeQuadTreeObject` (D3DIMSoulTree.h) | `field_0x04`, `field_0x06`, `field_0x08` | `queryStamp`, `sortKey`, `objectTypeId` | 2 | The RTTI QuadTreeObject base (vtable `0x005511c4`), whose CollisionObject.h declaration names the same offsets and sizes. The type keeps its name (Wave 25: its type descriptor is emitted). Merged into `QuadTreeObject` (src/krusty2/QuadTreeObject.h). |
| `RaceGate` (BikeRaceNode.h) | `field_0x28` | `height` | 2 | The crossing test (GameUiHelpers.cpp) compares the crossing point's height above the gate centre with it, read as a float; AppendNode (`0x0041d0d0`) stores its int argument there. |
| `RaceGateObject` (BikeRace.h) | `field_0x54` | `height` | 2 | BuildNodeList (`0x0041d170`) passes it to AppendNode as the value stored at RaceGate+0x28. |
| `BikeRace::AppendNode` (bikerace.cpp, BikeRaceCore.h) | `value` | `height` | 2 | The argument stored in RaceGate's `height`. |
| `LightManager` (LightEmitter.h) | `field_0x114` | `storeVertexColors` | 2 | LightVertices sets it when a colour array is passed and clears it otherwise, and the lighting loops keep the clamped per-vertex RGB in `vertexRed`/`vertexGreen`/`vertexBlue` only while it is set. |
| `Tire`, `VehicleWheel`, `BikeWheel`, `ShockCarrier` | `field_0x2a4` (`w_0x2a4` in BikeWheel) | `leanCos` | 2 | 1.0 after construction and ResetWheelContacts; Bike::UpdateLeanFromNormal stores the bike's `leanCos` in both wheels, and InlineShock::Retract (`0x004fa310`, called at `0x00528f1c` with `wheelList[i]` as the carrier) divides the retraction by it. |
| `CollisionBoxBounds` (CollisionShapeBodies.h) | `field_0x00` | `volume` | 2 | The root is the 0x24-byte BVH node (center +0x04, halfExtents +0x10, children +0x1c/+0x20), BoundingBoxTreeBuild.h's BoxTreeNode, whose +0x00 is `volume`. The int type is kept. |
| `GridBlockRecord` (Griddraw.h) | `field_0x04` | `texture` | 2 | The record is Grid1.h's Grid1BlockTexture (same 0x2c bytes, same mapping fields), whose +0x04 is the texture used when the own bit is set; the allocation clears it. The int type is kept. |
| `CollisionCharacter` | `field_0x248`, `field_0x254` | `contactPoint`, `contactNormal` | 2 | Tick copies the contact record's +0x18 (the contact position CollisionObject copies into `hitPoint`) and +0x0c (`contactNormal`, CollisionSweepQuery) after QueryCollisions. |
| `SoultreeObject` (SoultreeObject.h, D3DIMSoulTree.h) | `field_0x170` | `subtreeBoundsValid` | 3 | It sits before the subtree bounds as `localBoundsValid` sits before the local bounds; the node record load reads it in that place, and BonusObjectManager::CreateFrameNode (`0x0048c8a0`) sets it to 1 with the subtree bounds as it sets `localBoundsValid` with the local bounds. No reader decoded. |

### Stale comment references

171 comment and note lines in 60 files spelled a member by the placeholder of
an earlier wave. They now use the member's name, resolved per mention (the
same offset can belong to different classes in one file: Tire.cpp mixes
CollisionPoint offsets of the +0xb8 base with Tire's own). Examples:
Tire.cpp's friction derivation (`frictionMagnitude = -friction(normalForce) *
surfaceGrip * frictionCoefficient`, `frictionDirection . rollDirection`),
the SoultreePhysicsBaseObject offsets in the physics headers (`sceneNode`,
`collisionPoints`, `terrainScale`, `asleep`), Terrain.h's `surfaceRegistry`,
`qualityIndex` and `drawDistance`, CollisionShapeTests.h's `swept`, Quantize.h's
ColorMapper tables, and samples/ui/DlgProcsNearMisses.cpp's `(results + i)->`.

Left as written: mentions of members that are still placeholders
(Vehicle `field_0x4e8`, FollowCamera `field_0x33c`, VisibilityCamera
`field_0x17c`, VCRFileEntry `field_0x00`), ranges and compound mentions
(`field_0x40..0x4c`), a Vec3 component (`field_0x504` is `controlInput.x`),
the bitfield byte `GameObject::field_0x25`, JSON files, the historical record
in samples/physics/hierarchy/MIGRATION.md (4 of its 44 mentions changed), and
the 21 edits in the files skipped above.

Left for later:

- The 21 comment edits in Quadtree.cpp, CollisionObject.cpp, FollowCam.cpp,
  TrackOverlayNearMisses.cpp and BikeRaceNearMisses.cpp
  (work/naming/w26/comment_applied.json, `skipped_concurrent`), once their
  near-miss work has merged.
- The tag ball's byte +0x10a (TrackGame.h UnknownTrackGameViewOwnerDc), which
  0x004a9e80 clears when the followed racer changes: it would be
  SoultreePhysicsBaseObject's `asleep` if the ball is a physics object, which
  no constructor or RTTI shows yet.
- Members with only lifecycle or constructor stores: TrackGame
  `field_0x25e8` (a CombinedDirectoryList created and freed, never read),
  KrustyBike `field_0x810` (set with `aiTricksEnabled`), SoultreeObject's
  second screen rectangle `field_0x2a8`, the Terrain cell's `field_0x40`
  (TerrainShadow slot 30's gate, role not decided), Vehicle `field_0x4e8`,
  and the fields listed at the end of Waves 23 and 24.
- The padding arrays of the Wave 25 views that cover named members of their
  class (viewmatch.txt): naming them needs a split.

## Wave 27: fields named by the view they share, and the held-back comment edits

Wave 27 names `field_0xNN` members whose struct is a second view of a class
that already names the offset (CollisionPoint inside the vehicle wheel,
the soultree surface behind the BVH and shadow meshes, the Camera and
RenderTarget views, the RaceSettings copy in the VCR header), members that
sit at a known DirectX SDK struct position (D3DLVERTEX, DDCOLORKEY,
D3DDEVICEDESC7), and the exact-size padding members of the Wave 25 views. It
also applies the 21 comment edits Wave 26 held back. Names only: no
declaration, typedef or member was added, removed or reordered, no array was
split, and no static or type of a static was renamed. Every edited file
keeps its line count.

`git grep -ohE '\bfield_0x[0-9a-fA-F]+' -- src samples` fell from 1499 uses
(345 distinct spellings) to 1288 (326): 28 uses went with the held-back
comment edits and 183 with the renamed members, their uses and their
comments. 93 member renames changed 102 member declarations (some types have
two copies: the BVH tree types in krusty2 and reconstructed, the Quarry views
in bringup and samples, CarProceduralSensorContact in bringup and samples),
and 7 parameters were renamed. `\bUnknown[A-Za-z0-9_]*` stays at 1317 uses:
no type or method was renamed.

| Tier | Renames |
| --- | --- |
| 2 | 92 (85 members, 7 parameters) |
| 3 | 8 (`speed` and `previousSpeed` in the three Dirt/Spark particle emitters, CollisionModelBody `sceneNode`, VCRFileEntry `isOpen`) |

Method:

- work/naming/classreads.py rebuilt work/naming/cv/layouts.json and listed
  the retail accesses to each remaining placeholder (work/naming/w27/reads.txt,
  annotated in reads_annot.txt). Wave 26's viewmatch.py and pairmatch.py listed
  the placeholders whose offset and size match a named member of a class that
  agrees with them at other named offsets (viewmatch.txt, pairmatch.txt).
- Four groups worked the placeholders by area (A: game, UI, network and
  track; B1: vehicle, bike and particles; B2: terrain, collision, soultree
  and shadow; C: render, texture and camera). Each lead was checked against
  its uses and the retail accesses, and the groups listed what they left and
  why (work/naming/w27/leftA.txt, leftB1.txt, leftB2.txt, leftC.txt).
  Two names were reached independently by two groups and agree: the
  VisibilityGlobalEntry D3DLVERTEX names (A and B2, two copies of the
  struct) and `triTextureBlendCaps` at RenderTarget+0x1c8 (B2 and C).
- The exact-size padding members of the Wave 25 views (an array that covers
  exactly one member of the viewed class) took that member's name, with the
  byte-array type kept. Padding blocks that cover several members still need
  a split and were left.
- The renames were applied with work/naming/w27/editA.py, editB1.py,
  editB2.py, editC.py and editV.py (work/naming/sub.py, count-checked, line
  endings kept). work/naming/w27/editE.py applied Wave 26's held-back comment
  edits (comment_applied.json `skipped_concurrent`), matched by the whole
  line rather than the line number.
- Two test fixtures use renamed members and were updated with them:
  tests/fixtures/texture_loader_layout.cpp (its `SAME_OFFSET` pins now
  compare `alphaFormat` and `halvings` with themselves) and
  tests/fixtures/recorder_worker_compare.cpp (`entries[0].isOpen`).
- The functions being matched at the same time were left alone: no renamed
  member is used in Camera::UpdateMatrices `0x0042ee30`,
  GUIUser::SetPointerDevice `0x00488120`, NetworkInterface::DispatchMessages
  `0x004aced0`, the Vehicle constructor `0x005257a0`, PCGame::ProfileDisplays
  `0x004c0d10`, Wrecker::SprayContactParticles `0x00531740` or
  UIEditBox::OnChar `0x00474150`.

Result: one proof over every unit whose closure reaches a changed file
(388 units), from 4c945166 to the renamed tree, with an empty map
(work/naming/w27/map.json): no mangled name changed.

| Verdict | Units |
| --- | --- |
| IDENTICAL | 377 |
| IDENTICAL-COMDAT-ORDER | 11 (BikeRaceNearMisses.cpp, DlgProcsNearMisses.cpp, SelectGamePicProcsNearMisses.cpp, Group4_DlgMain.cpp, Group6_BikeRaceCreate.cpp, SoulTreePhysics.cpp, dlgprocs.cpp, krustyui.cpp, OptionProcs.cpp, ProCircuitProcs.cpp, SelectGamePicProcs.cpp) |
| NAME-ONLY, DIFF, compile failure | 0 |

The held-back comment edits were proved on their own first (6 units,
all IDENTICAL).

Negative control: in the new tree only, MovingPart's constructor parameter
was given the member's new name, `ownerRef`. The constructor's store became
`ownerRef = ownerRef;`, a self-assignment of the argument, and the proof gave
DIFF in the `.text` of `??0MovingPart@@QAE@PBDPAVSoultreeObject@@H@Z`
(work/naming/w27/negcontrol.txt). The tree was then rebuilt for the final proof.

Fixture pins: no digest changed, so nothing was repinned.
221 test modules reach a changed file or a renamed name
(work/naming/w27/pick_tests.py). Their 632 tests pass, 12 are skipped, and one
fails: test_emu_diff's vehicle_simulate_frame case (retail_faults 50 != 0), a
known failure of worktree checkouts that passes on main and does not involve
any renamed member.
tools/static_check.py passes.

### Fields and parameters

#### Game, UI, network and track (group A)

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| KrustyVCRHeader (DlgProcs.h) | `field_0x69` | `networkPlayerCount` | 2 | Header +0x34 is a RaceSettings copy: its named offsets line up (raceMode +0x34=RS+0, laps +0x54=RS+0x20 lapCount, randomGates +0x60=RS+0x2c, trackIndex +0x68=RS+0x34 trackNumber (TrackGame+0x2da4), trackName +0x6a=RS+0x36), so +0x69 = RaceSettings+0x35 networkPlayerCount (TrackGame+0x2da5). SinglePlayerDlg::HandleEvent 0x0044cf20 copies 0x1ec bytes from KrustyUI+0x4e8 (= header+0x34) into mode.raceSettings (rep movsd at 0x0044d456). Declaration only. |
| KrustyVCRHeader (DlgProcs.h) | `field_0x180` | `gridOrder` | 2 | 0x34 + 0x14c = 0x180 = RaceSettings::gridOrder of the header's RaceSettings copy; the existing comment TrackGame+0x2ebc = mode (0x578) + raceSettings (0x27f8) + 0x14c agrees. Declaration only. |
| KrustyUI (KrustyUI.h) | `field_0x634` | `gridOrder` | 2 | KrustyUI+0x4b4 holds the KrustyVCRHeader (dlgprocs.cpp:1188 copies a whole one there); +0x634 = header +0x180 = the RaceSettings copy (KrustyUI+0x4e8, copied whole at 0x0044d456) + 0x14c gridOrder. Declaration only. |
| UnknownKrustyUISlot (KrustyUI.h) | `field_0x00` | `playerId` | 2 | The element of both gridOrder arrays above: the same 8-byte layout and role as GridEntry (TrackGame.h: int playerId; char points), RaceSettings::gridOrder's element. Ctor init list + declaration. |
| UnknownKrustyUISlot (KrustyUI.h) | `field_0x04` | `points` | 2 | As playerId: GridEntry +0x04 points. Ctor init list + declaration. |
| VisibilityGlobalEntry (the former src/bringup/Group1_Globals.cpp) | `field_0x00` | `reserved` | 2 | The entries alias g_visibilityBoxVertices +0xc (0x0068a774 vs 0x0068a768; 0x20-byte vertices); DrawBox draws the vertices with FVF 0x1e2 = D3DFVF_LVERTEX, whose +0x0c is dwReserved. Same names as group B's VisibilityQuadTree.cpp copy (already in the ROOT working tree). |
| VisibilityGlobalEntry (the former src/bringup/Group1_Globals.cpp) | `field_0x04` | `color` | 2 | D3DLVERTEX +0x10 color; the ctor's 0x2000ffff reset lands here (file comment, lines 38-40). |
| VisibilityGlobalEntry (the former src/bringup/Group1_Globals.cpp) | `field_0x08` | `specular` | 2 | D3DLVERTEX +0x14 specular. |
| UnknownScenePhysicsBody (SceneManager.cpp) | `field_0x04` | `vbptr` | 2 | Retail ctor 0x005037c0 stores the vbtable 0x557ff8 to [esi+4] (0x005037fb) under the most-derived flag; SoultreePhysicsBaseObject : virtual GameObject keeps its vbptr at +4 ([SOULTREEPHYSICS.md](SOULTREEPHYSICS.md#class-layout)). Declaration only. |
| UnknownPodiumSoultree (EventManager.h) | `field_0x290` | `materialTable` | 2 | UnknownPodiumSoultree is a D3DIMSoultreeObject view (its methods bind to D3DIMSoultreeObject::SetUseLighting 0x004444c0 and ReplaceMaterialTexture 0x00444c70, SoultreeObject::SetPosition/SetAxesPtr); D3DIMSoulTree.h:307 names +0x290 materialTable. The podium code reads entry [0]'s +0x2c (SoultreeMaterial::textureName) and passes it as ReplaceMaterialTexture's name. |
| Overlay (Overlay.h) | `field_0x40` | `pixelFormat` | 2 | Overlay::Attach 0x004b5f50 copies renderContext->surfacePixelFormat (RenderTarget+0x28) into it (0x004b5f9e); ctor 0. Nothing in Overlay's code reads it. |
| TrackProbe (Track.cpp) | `field_0x28` | `height` | 2 | TrackProbe is the start/finish probe Track::LoadTrack fills; BikeRace passes &startProbe/&finishProbe, declared RaceGate (BikeRaceCore.h:141). RaceGate names +0x00 center, +0x0c direction, +0x18 halfExtents and +0x24 width (all agree with TrackProbe), and +0x28 height, read as a float by GameUiHelpers' crossing test. LoadTrack stores 150.0f. TrackProbe is now RaceGate itself ("Tire, placement and track probe views retired"). |
| VCRFileEntry (VCRfile.h) | `field_0x00` | `isOpen` | 3 | Readers decide the role: Load/Open claim an entry only when !field && !size; Close 0x00525000 acts only when it is set, then clears it and the position (0x0052502d). Nothing in retail sets it nonzero, so the name rests on the readers' intent. |
| NetFileChunk (Net.h) | `field_0x00` | `header` | 2 | NetFile::SendNextChunk 0x004ab1b0 sends the struct through Send(0xcf) -> SendRaw 0x004ad280, which writes the type byte at data+0 (the sequence at +2 when guaranteed); HandleReceivedMessage dispatches on that byte (0xcf) before casting the buffer. Same name as the other message structs' +0x00 (BikeRace.h, DlgProcs.h, SelectGamePicProcs.h, TrackOverlay.h). |
| NetFileHeader (Net.h) | `field_0x00` | `messageHeader` | 2 | The 0xcd message HandleReceivedMessage casts from the received buffer after dispatching on its byte 0: the message header. Named messageHeader, not header, because the struct is NetFileHeader and its users name their pointer `header` (NetThread.cpp:250, BeginReceive's parameter). |
| TrackGameMode::FindFileDirectory 0x00523a60 (TrackGame.h / uiinfo.cpp) | `value (param 1)` | `subdirectory` | 2 | Formatted as the directory before the file name ("%s\\%s.%s") when nonempty; callers pass seriesDirectories[...] / currentSeriesDirectory. `directory` is already a local of the function, hence subdirectory. |
| GUIManager::SwapModalDialog 0x00485ee0 (GUIManagerCore.h / GUIManager.cpp) | `value (param)` | `dialog` | 2 | Stored into modalDialog (+0x2c, the newest modal UIDialog); UIDialog passes (int)this (gameui.cpp:218). |
| UIDialog::SetShown 0x0046ea60 (UIDialog.h / gameui.cpp) | `value (param)` | `shown` | 2 | Stored into isShown; selects Enable/Disable. UIDialog derives from GameObject, not UIControl, so UIControl::shown is not in scope. |
| UIDialog::SetPopupAlignment 0x0046ffc0 (UIDialog.h / gameui.cpp) | `value (param)` | `alignment` | 2 | Stored into popupAlignment. |
| StatsOverlay::SetStatsSource 0x00519880 (TrackOverlay.h / TrackOverlay.cpp) | `value (param)` | `source` | 2 | Stored into statsSource. |

#### Vehicle, bike and particles (group B1)

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| DirtChunkParticleEmitter (ParticleEmitters.h) | `field_0x3c` | `speed` | 3 | Same ctor constants as DustParticleEmitter (+0x3c 1.0, +0x5c 0); the only non-ctor access is the Tick tail +0x5c = +0x3c (0x004b92f7), which is Dust's previousSpeed = speed. Nothing writes it after the ctor in this class, so the name rests on the Dust analogy. |
| DirtChunkParticleEmitter (ParticleEmitters.h) | `field_0x5c` | `previousSpeed` | 3 | Tick tail stores +0x3c here (0x004b92f7), exactly as Dust's slot 10 stores speed into previousSpeed; there is no reader in this class. |
| DirtSprayParticleEmitter (ParticleEmitters.h) | `field_0x3c` | `speed` | 3 | Same ctor constants as DustParticleEmitter (+0x3c 1.0, +0x5c 0); the only non-ctor access is the Tick tail +0x5c = +0x3c (0x004b9817), which is Dust's previousSpeed = speed. Nothing writes it after the ctor in this class, so the name rests on the Dust analogy. |
| DirtSprayParticleEmitter (ParticleEmitters.h) | `field_0x5c` | `previousSpeed` | 3 | Tick tail stores +0x3c here (0x004b9817), exactly as Dust's slot 10 stores speed into previousSpeed; there is no reader in this class. |
| SparkParticleEmitter (ParticleEmitters.h) | `field_0x3c` | `speed` | 3 | Same ctor constants as DustParticleEmitter (+0x3c 1.0, +0x5c 0); the only non-ctor access is the Tick tail +0x5c = +0x3c (0x004b9d8b/0x004b9da5), which is Dust's previousSpeed = speed. Nothing writes it after the ctor in this class, so the name rests on the Dust analogy. |
| SparkParticleEmitter (ParticleEmitters.h) | `field_0x5c` | `previousSpeed` | 3 | Tick tail stores +0x3c here (0x004b9d8b/0x004b9da5), exactly as Dust's slot 10 stores speed into previousSpeed; there is no reader in this class. |
| VehicleWheel (Vehicle.h) | `field_0x114` | `rotationalVelocity` | 2 | CollisionPoint base at +0xb8, and CollisionPoint+0x5c is rotationalVelocity; UpdateContactPatch 0x005135f0 writes it and UpdateShock 0x00513c70 takes its address; ResetWheelContacts 0x00525a90 zeroes it. |
| VehicleWheel (Vehicle.h) | `field_0x16c` | `contactState` | 2 | CollisionPoint+0xb4 contactState (base +0xb8; slot 31 stores 0/1 and keeps 2); AccumulateWheelContacts 0x00529c20 scales the torque when it is 2 and then clears it. |
| VehicleWheel (Vehicle.h) | `field_0x228` | `bodyPositionY` | 2 | Tire.h names +0x224 bodyPosition (UpdateSuspensionProbe 0x00514550 copies its position argument there); +0x228 is its y, which SettleBodyToWheels reads against wheelPosition.y. |
| VehicleTrackView (Vehicle.h; now Scene) | `field_0x88` | `probeMask` (Scene `groundProbeMask`) | 2 | LoadVehicle passes it as SoultreePhysicsCharacter::LoadPhysicsModel's unsigned char probeMask parameter, which is stored as groundProbeMask. |
| Bike (BikeCore.h) | `field_0x5c8` | `loadInfo` | 2 | LoadBike copies *info here; the same info pointer is passed as D3DIMSoultreeCharacter::LoadCharacter's loadInfo (the 0x18-byte block it copies) and as LoadVehicle/LoadPhysicsModel's loadInfo. No Bike method has a loadInfo parameter. |
| BikeQuadTreeHead (Bike.cpp) | `field_0x08` | `objectTypeId` | 2 | The 0xc-byte QuadTreeObject head (+0x04 queryStamp, +0x06 sortKey, +0x08 objectTypeId char); this is the view's +0x08. The int type is kept, and it has no uses. |
| BikeBodyObj (Bike.cpp) | `field_0x178` | `mass` | 2 | BikeBodyObj is a PhysicsBody view: angularVelocity +0x16c, invMass +0x17c, invInertia +0x1d0, centerOfMass +0x228, node +0x234 and slot 43 GetWorldAngularVelocity all agree. PhysicsBody +0x178 is mass. No uses. |
| BikeKindInfo (Bike.cpp) | `field_0x24` | `fraction` | 2 | BikeKindParty is a ConstraintMethodCollisionModel, so +0x5c is CollisionObject::contactRecord, a CollisionSweepQuery whose +0x24 is fraction (ApplyContactImpulse's t between prev velocity and velocity); ApplyCollisionEvent case 0x3ea uses it the same way. |
| KbGame (KrustyBikeTypes.h) | `field_0xc50` | `wreckResetOnTrack` | 2 | KbGame is a TrackGame view (frameTime, bajaEnduroEvent, mode +0x578 and difficulty agree); TrackGame.h names mode +0x6d8 wreckResetOnTrack after the retail string ChkWreckResetOnTrack (Tier 1 backing). FindPlacement 0x00491e31 respawns at the stored position when it is set. Merged into `TrackGame` (bajaEnduroEvent is a `TrackGameViewOwner`; KbGame, KbMode and KbTrack retired). |
| KbChild (KrustyBikeTypes.h) | `field_0x4` | `ownerNode` | 2 | The collisionPoints (+0x12c) elements are CollisionPoint objects; CollisionPoint+0x04 is ownerNode. ClearCrashState tests it before clearing the contact. |
| KbChild (KrustyBikeTypes.h) | `field_0xa4` | `inContact` | 2 | CollisionPoint+0xa4 inContact (SoultreeContact calls it touching, VehicleContact contactActive); ClearCrashState clears it. |
| CarProceduralNode (CarProcedural.h) | `field_0x08` | `objectTypeId` | 2 | The QuadTreeObject head (+0x08 objectTypeId char); the int type is kept. Merged into `SoultreeObject`. |
| CarProceduralSensorContact (CarProcedural.cpp) | `field_0x00` | `fraction` | 2 | The sensor collider's contact record is a CollisionBoxResult (fraction +0, point +4, normal +8); Tick reads 1 - fraction. |
| CarProceduralSensorContact (CarProcedural.cpp) | `field_0x04` | `point` | 2 | CollisionBoxResult +4 is point; the float type is kept. No uses. |
| CarProceduralSensorContact (CarProcedural.cpp) | `field_0x08` | `normal` | 2 | CollisionBoxResult +8 is normal; CarProcedural::Tick copies it into its local normal. |
| MorphBastardFace (MorphBastardModifier.h) | `field_0x00` | `vertexIndices` | 2 | The element of SoultreeSurface+0x1c, unsigned short* indices (three per face); CopyMesh 0x004a5290 allocates faceCount of them and memcpy's them. |
| MovingPart (MovingPart.h) | `field_0x44` | `ownerRef` | 2 | The MovingPart views in Tire.h and Suspension.h name +0x44 ownerRef (ctor argument). The ctor parameter field_0x44_ becomes ownerRef_ to avoid a self-assignment. |
| TireAttachB (TireAttachmentViews.h) | `field_0x00` | `vtable` | 2 | The RotatingShock is a polymorphic Shock (slot 0 Reset), so +0x00 is its vptr; G3ShockView names the same offset vtable. No uses. TireAttachB is now RotatingShock ("Tire, placement and track probe views retired"). |

#### Terrain, collision, soultree and shadow (group B2)

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| TerrainCell (src/krusty2/Terrain.h) | `field_0x40` | `childMask` | 2 | The cell is a DrawableGridNode (Griddraw.h), whose +0x40 is childMask (Griddraw.h:371, updated by the visibility walk). TerrainShadow slot 30 (src/krusty2/TerrainShadow.cpp) emits the cell's vertices only when it is nonzero, which is the Griddraw visibility gate. |
| TerrainHost (src/krusty2/Terrain.h) | `field_0x00` | `vtable` | 2 | TerrainHost is the cast of the renderContext argument (Terrain.cpp:203/1114). That object is the polymorphic RenderTarget (virtual dtor 0x004e8cb0), so +0x00 is its vptr. +0x04 display lines up with RenderTarget::targetDisplay. Same spelling as G3ShockView/TireAttachmentViews' vtable. |
| CollisionModelShapeData (src/krusty2/CollisionObject.cpp) | `field_0x04` | `elementEnabled` | 2 | This is the dtor's view of the type-1 payload. It is the same object as CollisionModelBody: the count at +0x00 and the elements/hulls at +0x14 agree, and both are 0x198-stride hull elements. CollisionModelBody +0x04 is elementEnabled: allocated elementCount*4 at lines 0xaa9/0xf4, and the model tests read it (ModelVsModel 0x00438280 etc.). The shape dtor frees it. |
| CollisionModelShapeData (src/krusty2/CollisionObject.cpp) | `field_0x08` | `elementHighlight` | 2 | Same view match: CollisionModelBody +0x08 is elementHighlight, allocated at lines 0xaaa/0xf5 and read by the debug draw 0x00432b30 (a set element is drawn green). The shape dtor frees it. |
| CollisionModelBody (src/krusty2/CollisionShapeBodies.h) | `field_0x10` | `sceneNode` | 3 | ReadShape 0x00439e10 stores its node argument here for a type-1 model; for a type-0 hull it stores the same argument into CollisionHullBody::sceneNode. ReadModelShape 0x0043a050 stores the same node again. No reader was found, so this rests on the stores (tier 3). |
| D3DIMSoultreeObject desc view (src/krusty2/D3DIMSoultreeCharacter.h) | `field_0x25` | `statusFlags` | 2 | GameObject +0x25 is the byte whose bit 0 is the `isEnabled` bitfield (GameObject.h:150). SoulTreePhysics.cpp (two readers) and Bike.cpp test desc->+0x25 & 1, the enabled bit. |
| TreeModelPart (BoundingBoxTreeBuild.h) | `field_0x0c` | `localVertices` | 2 | TreeModelPart is SoultreeVertexGroup (D3DIMSoulTree.h): 0x14 bytes, with node +0x00, vertexCount +0x04 and vertices +0x08 matching frame/vertexCount/firstVertex. Its +0x0c is localVertices, which TransformVertexGroups 0x00440d40 reads. |
| TreeModelPart (BoundingBoxTreeBuild.h) | `field_0x10` | `normals` | 2 | Same view: SoultreeVertexGroup +0x10 is normals. |
| TreeModelMesh (BoundingBoxTreeBuild.h) | `field_0x14` | `localVertices` | 2 | TreeModelMesh is SoultreeSurface: 0x38 bytes, and groupCount/groups/vertexCount/faceCount/vertices/indices at +0x00..+0x10 and +0x1c agree. +0x14 is localVertices (D3DIMSoulTree.h; MorphBastardModifier.h uses the same name). 0x0042c260 gathers a single frame's positions from it. |
| TreeModelMesh (BoundingBoxTreeBuild.h) | `field_0x18` | `normals` | 2 | Same view: SoultreeSurface +0x18 is normals (freed by the surface dtor). |
| TreeModelSource (BoundingBoxTreeBuild.h) | `field_0x1a4` | `useLighting` | 2 | TreeModelSource is the D3DIMSoultreeObject (TransformVertexGroups 0x00440d40). Its +0x1a4 is useLighting (D3DIMSoulTree.h:159, which gates vertex lighting; copied by D3DIMSoulTree.cpp:1157). 0x0042c260 saves it, clears it around TransformVertexGroups(-1) and restores it, i.e. it transforms without lighting. |
| D3DIMShadowMesh (retired: slot 30 walks the real SoultreeSurface) | `field_0x14` | `localVertices` | 2 | The mesh view (vertexCount +0x08, triangleCount +0x0c, vertices +0x10, triangles +0x1c, size 0x38) is SoultreeSurface, whose +0x14 is localVertices. |
| D3DIMShadowMesh (retired) | `field_0x18` | `normals` | 2 | Same view: SoultreeSurface +0x18 is normals. |
| SoultreeSurface (src/krusty2/D3DIMSoulTree.h) | `drawnVertices` (+0x14) | `localVertices` | 2 | Earlier names had the roles reversed. The loader reads the file's vertices into +0x14 (D3DIMSoulTree.cpp: `stream->Read(surface->localVertices, 0x20, surface->vertexCount)`) and only allocates +0x10, and both DrawIndexedPrimitive calls draw +0x10 `vertices`. TransformPoints 0x004a1b00 stores through its first pointer (decoded `fstp [ebx+ecx]`, ebx = arg1 + count*arg5) and reads its second, so TransformVertexGroups 0x00440d40 writes +0x10's ranges from +0x14's. |
| SoultreeVertexGroup (src/krusty2/D3DIMSoulTree.h) | `sourceVertices` (+0x08), `transformedVertices` (+0x0c) | `vertices`, `localVertices` | 2 | Same evidence: TransformVertexGroups passes +0x08 as TransformPoints' destination and +0x0c as its source. DrawCurrentLod subtracts the node-local eye (`WorldToLocalPoint`) from +0x0c positions and writes generated texture coordinates into +0x08. The loader points them into SoultreeSurface +0x10 and +0x14. |
| TransformPoints 0x004a1b00 (D3DIMSoulTree.h) | `(source, target, .., sourceStride, targetStride)` | `(target, source, .., targetStride, sourceStride)` | 1 | Decoded: stores go through arg1 with stride arg5, loads through arg2 with stride arg6, and arg6 0 takes arg5. The const qualifier moved to the source pointer. |
| ConstraintMethodCollisionModel (src/krusty2/ConstraintMethodCollisionModel.h) | `groundQuery` (+0xe4, type ConGroundQuery*) | `terrain` (Terrain*) | 2 | The probe loop calls 0x00507c10, Terrain::QueryGround (a nonvirtual Terrain member), on the object, so it is the Terrain. The CollisionPoint (CollisionFrameHelper), Tire (TireWorld) and CarProcedural (CarProceduralTerrain) views of the same call were retired too, and all four call sites now cast to TerrainVec3 where they make the call. |
| CollisionFrameHelper::QueryGround (retired) | `const CollisionVec3* n` | Terrain::QueryGround's `TerrainVec3* normal` | 1 | Decoded: 0x00507c10 stores the negated face normal through its second argument (0x00507f5f..0x00507f6c), so the view's `const` was wrong. tools/check_const_params.py found it. |
| PCRenderTarget (src/krusty2/PCRenderTarget.h; was the D3DIMSoultreeShadow.cpp view D3DIMShadowRenderTarget) | `field_0x1c8` | `triTextureBlendCaps` | 2 | SDK position: the render target embeds D3DDEVICEDESC7, and +0x1c8 falls on dpcTriCaps.dwTextureBlendCaps. Slot 14 tests bit 2 (D3DPTBLENDCAPS_MODULATE) to choose the blend path. Group C gives TerrainShadowRenderTarget +0x1c8 the same name. |
| ProjectedShadow (src/krusty2/ProjectedShadow.h) | `field_0x60` | `textureSurface` | 2 | Init copies the PCTextureMap's texture surface (+0x74 `textureSurface`) here after CreateTextureSurface, and tests it before PageLock on the system surface (ProjectedShadowNearMisses.cpp:60-62). Earlier name `texturePixels`. |
| shadow camera view (src/bringup/Group2_ShadowCameraLookAt.cpp) | `field_0x194` | `roll` | 2 | This is a view of the Camera: lensScale +0x16c and eyePosition +0x170 agree with Camera.h. Camera +0x194 is roll (Camera.h:96; the setter's `const float* roll` argument). 0x0042e930 copies *c there. |
| shadow camera view (src/bringup/Group2_ShadowCameraLookAt.cpp) | `field_0x1d0` | `projectionChangeFrames` | 2 | Camera +0x1d0 is projectionChangeFrames (Camera.h:109). 0x0042e930 sets it to renderContext->frameModulus + 1. |
| LensRenderContextView (src/bringup/Group2_ShadowCameraLookAt.cpp) | `field_0x14` | `frameModulus` | 2 | RenderTarget +0x14 is frameModulus (RenderTarget.h:53; Camera slots 5/18 read it). 0x0042e930 reads renderContext+0x14 for the same projectionChangeFrames update. |
| VisibilityGlobalEntry (src/krusty2/VisibilityQuadTree.cpp) | `field_0x00` | `reserved` | 2 | SDK position: the entries at 0x0068a774 are the box vertices 0x0068a768 + 0xc. Those 0x20-byte vertices are D3DLVERTEX (FVF 0x1e2: x,y,z,dwReserved,color,specular,tu,tv), so entry +0x00 = vertex +0x0c dwReserved; the ctor stores 0. |
| VisibilityGlobalEntry (src/krusty2/VisibilityQuadTree.cpp) | `field_0x04` | `color` | 2 | Same SDK position: vertex +0x10 is the D3DLVERTEX color. The ctor stores 0x2000ffff, the colour of DrawBox's debug lines. |
| VisibilityGlobalEntry (src/krusty2/VisibilityQuadTree.cpp) | `field_0x08` | `specular` | 2 | Same SDK position: vertex +0x14 is the D3DLVERTEX specular (the ctor stores 0). |

#### Render, texture and camera (group C)

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| GameCursor (GameCursor.h) | `field_0x4c` | `redrawFrames` | 2 | RenderPost3D 0x0043ed40 passes &field_0x4c as BackgroundImage::DrawImageRect 0x00404700's `int* frames` (decremented, reset to Target()->frameModulus); UIControl passes its own redrawFrames (+0x1bc, GameUi.h) in the same argument position next to backgroundRegion. Otherwise only the ctor 0. |
| TextureMap (TextureMap.h) | `field_0x38` | `colorKeyHighValue` | 2 | SDK struct position: SetColorKey 0x004c7e30 and ColorKeyLevel store each key to +0x34 and +0x38 together, and &colorKeyValue (+0x34) is passed as the LPDDCOLORKEY of IDirectDrawSurface::SetColorKey(DDCKEY_SRCBLT) (PCTexMap.cpp's Upload and ApplyColorKey, ManagedTexture.cpp's Bind), so +0x38 is DDCOLORKEY.dwColorSpaceHighValue. colorKeyValue's comment updated. |
| UnknownPickCamera (ObjectPicker.h) | `field_0x19c` | `displayAspect` | 2 | Camera view at RenderTarget+0x08; agrees with Camera.h at eyePosition +0x170, focalLength +0x198, viewport +0x1a0.., +0x1c4; Camera.h names +0x19c displayAspect (written 0x0042e550). No use in the view; type int kept. |
| UnknownSoultreeCameraView (D3DIMSoulTree.h) | `field_0x19c` | `displayAspect` | 2 | Camera view (0x004439c0); agrees with Camera.h at position +0x170, viewDirection +0x17c, focalLength (imagePlaneDistance) +0x198, viewport +0x1a0; Camera.h names +0x19c displayAspect. No use; type int kept. |
| SoultreeTextureOptions (SoultreeMaterial.h) | `field_0x10` | `alphaFormat` | 2 | SoultreeMaterial.cpp:227 passes &textureOptions as TerrainLoadTexture's TextureContext*; TextureContext (TextureLoader.h) names +0x10 alphaFormat (PCTextureMap slots 4/5) and agrees at +0x00 manager, +0x04/+0x08 opaque/alpha groups, +0x0c format. |
| SoultreeTextureOptions (SoultreeMaterial.h) | `field_0x14` | `halvings` | 2 | Same TextureContext view: +0x14 is TextureContext::halvings (PCTexMap.cpp:98, 111, 243 halve wide textures that many times). |
| GroundFogableObject (GroundFogableObject.h) | `field_0x00` | `groundFog` | 2 | Griddraw calls 0x00484f10 with ecx = Terrain+0x2c (lea ecx,[eax+0x2c] at 0x00480dc1/0x00480ec9), the GroundFogableObject base; 0x00484f10 (GroundFogCacheOwner::FogVertices, GUIManager.cpp, member already named groundFog) caches FindByClassName(1, "GroundFog" 0x0056c338) or 1 in [this+0] and reads planeHeight through it. Class comment updated. |
| GridVertexLighter (Griddraw.h) | `field_0x00` | `groundFog` | 2 | GridVertexLighter is GridTerrain+0x2c, the same GroundFogableObject base, and declares FogVertices 0x00484f10; +0x00 is the cached GroundFog object as above. +0x04/+0x08 left. |
| GridRenderDevice (Griddraw.h) | `field_0x04` | `targetDisplay` | 2 | RenderTarget view (slots 7/8/15; +0x08 camera = currentCamera); RenderTarget.h declares PCVideoCard* targetDisplay at +0x04. No use; type void* kept. |
| Grid1RenderHost (Grid1.h) | `field_0x04` | `targetDisplay` | 2 | View of the RenderTarget at Terrain+0x18 (+0x08 camera); RenderTarget.h +0x04 is targetDisplay. No use; type int kept. field_0x00 (vptr word) left. |
| PCRenderTarget (was the TerrainShadow.cpp view TerrainShadowRenderTarget) | `field_0x1c8` | `triTextureBlendCaps` | 2 | SDK struct position: PCRenderTarget's D3DDEVICEDESC7 at +0x164 puts dpcTriCaps at +0x1a0 and dwTextureBlendCaps at +0x1c8; PCRenderTarget.h already names triRasterCaps 0x1a8, triTextureCaps 0x1c0, triTextureFilterCaps 0x1c4. Slot 14 0x0050a1a0 tests bit 4 (D3DPTBLENDCAPS_DECALALPHA) at 0x0050a214 before picking the stage-0 blend. |
| Cube::SetVectors 0x0043d400 (Cube.h/cube.cpp) | `a` | `newCenter` | 2 | Parameter copied to the named member center when nonzero; SkyCube.cpp:34 calls SetVectors(&center, 0, 0). |
| DrawableGridNode::SelectTexture slot (Griddraw.h, Grid1.h) | `a` | `distance` | 2 | The override DrawableGridNodeSharedTextures::SelectTexture 0x0047caa0 (src/krusty2/Grid1.cpp:92) already names it distance and divides (16 << shift) * cameraFocalLength by it to get the on-screen detail; the caller passes ComputeViewerDetail 0x004815e0's viewer-to-bounds distance (local named detail at Griddraw.cpp:1161). |

#### Exact-size padding members of the Wave 25 views

Each array covers exactly one member of the class the view stands for, and the view
agrees with that class at two or more other named offsets (work/naming/w27/viewmatch.txt).
The `unsigned char` array type is kept and a trailing comment records it (`(bytes kept)`).
Nothing uses these members. All are tier 2.

| View (file) | Viewed class | Old | New | Viewed member |
| --- | --- | --- | --- | --- |
| `BikeRaceKrustyBikeView` (BikeRace.h) | KrustyBike | `field_0x124[0x128 - 0x124]` | `particleManager` | +0x124 `particleManager` (SoultreePhysicsBaseObject) |
| `BikeRaceKrustyBikeView` (BikeRace.h) | KrustyBike | `field_0x748[0x74c - 0x748]` | `finishTimeStamp` | +0x748 `finishTimeStamp` |
| `BikeRaceKrustyBikeView` (BikeRace.h) | KrustyBike | `field_0x76c[0x770 - 0x76c]` | `offTrackTime` | +0x76c `offTrackTime` |
| `BikeRaceKrustyBikeView` (BikeRace.h) | KrustyBike | `field_0x7a2[0x7a4 - 0x7a2]` | `prevLapCount` | +0x7a2 `prevLapCount` |
| `BikeRaceKrustyBikeView` (BikeRace.h) | KrustyBike | `field_0x11d8[0x1358 - 0x11d8]` | `stateBuffers` | +0x11d8 `stateBuffers` |
| `PickSceneStaticModelView` (BikeRace.h) | SceneStaticModel | `field_0x10[0x28 - 0x10]` | `fileName` | +0x10 `fileName` |
| `EventKrustyBikeView` (RaceView.h) | KrustyBike | `field_0x008[0x0c - 0x08]` | `sceneNode` | +0x08 `sceneNode` (SoultreePhysicsBaseObject) |
| `EventKrustyBikeView` (RaceView.h) | KrustyBike | `field_0x73c[0x740 - 0x73c]` | `plateNumber` | +0x73c `plateNumber` |
| `EventKrustyBikeView` (RaceView.h) | KrustyBike | `field_0x778[0x77c - 0x778]` | `aiCrashImpactLimit` | +0x778 `aiCrashImpactLimit` |
| `EventKrustyBikeView` (RaceView.h) | KrustyBike | `field_0x7a2[0x7a4 - 0x7a2]` | `prevLapCount` | +0x7a2 `prevLapCount` |
| `EventBikeRaceView` (RaceView.h) | BikeRace | `field_0x1a4[0x1a8 - 0x1a4]` | `ghostVcr` | +0x1a4 `ghostVcr` |
| `EventBikeRaceView` (RaceView.h) | BikeRace | `field_0x1e0[0x1e4 - 0x1e0]` | `appliedReplayMode` | +0x1e0 `appliedReplayMode` |
| `NumberCameraView` (Krusty3DObjects.h) | Camera | `field_0x194[0x198 - 0x194]` | `roll` | +0x194 `roll` |
| `VisualCueBikeRaceView` (Krusty3DObjects.h) | BikeRace | `field_0x04c[0x50 - 0x4c]` | `raceTerrain` | +0x4c `raceTerrain` |
| `SceneCollisionCharacterView` (SceneManager.h) | CollisionCharacter | `field_0x008[0x0c - 0x08]` | `sltFile` | +0x08 `sltFile` (Character) Merged into `CollisionCharacter`. |
| `InstrumentKrustyBikeView` (TrackOverlay.h) | KrustyBike | `field_0x7a2[0x7a4 - 0x7a2]` | `prevLapCount` | +0x7a2 `prevLapCount` |
| `EcoRenderTargetView` (EcoSystem.h) | RenderTarget | `field_0x04[4]` | `targetDisplay` | +0x04 `targetDisplay` |
| `GuiControlView` (GUIManager.h) | UIControl | `field_0x2c[0x3c - 0x2c]` | `screenArea` | +0x2c `screenArea` |
| `GuiControlView` (GUIManager.h) | UIControl | `field_0x4c[0x5c - 0x4c]` | `visibleArea` | +0x4c `visibleArea` |
| `ArcadeCameraView` (ArcadeObject.h) | Camera | `field_0x0ec[0x16c - 0xec]` | `screenMatrix` | +0xec `screenMatrix` (`screenMatrix[2]`) |
| `QuarryLoadKrustyBikeCameraView` (Group3_QuarryLoad.cpp, QuarryStuntEventLoaderNearMiss.cpp) | KrustyBikeCamera | `field_0x3b8[0x3bc - 0x3b8]` | `raceView` | +0x3b8 `raceView` |
| `QuarryLoadFogOnView` (Group3_QuarryLoad.cpp, QuarryStuntEventLoaderNearMiss.cpp) | FogOn | `field_0x2c[0x30 - 0x2c]` | `fog` | +0x2c `fog` |

### Held-back comment edits

Wave 26's 21 held-back comment lines now use member names: Quadtree.cpp (9:
`quantScale`, `cellSizes`, `extentZ`, `yCenter`/`yHalfExtent`, `rootNode`,
`queryListHead`, `queryStamp`, `sortedStack`/`sortKey`,
`resultArray`/`resultCapacity`/`resultCount`), CollisionObject.cpp (8:
`shapeType`, `contactRecord`, `triangleTree`/`pointTree`, `centerScale`,
`radiusScale`, `endpointScale`), FollowCam.cpp (`settleChecked`),
BikeRaceNearMisses.cpp (`racers[i]`) and TrackOverlayNearMisses.cpp
(`gridSlotStep`, `node`).

Left for later:

- VehicleWheelAux `field_0x8c`/`field_0x90` (Vehicle.h). Vehicle::UpdateWheelsInContact
  `0x00529a20` reads them through the wheel's Shock pointers (+0x2ac, +0x2b0),
  where Suspension.h names them `prevLength` and `clearedLength`. However, the
  same view is the engine gearbox at Vehicle+0x2a8, and
  tests/fixtures/vehicle_gearbox_boundaries.cpp pins them to EngineGearbox
  `throttleTimeScale`/`gearCount`. Naming them needs the view split into a
  Shock view and a gearbox view. The rename was applied and reverted.
- Members used by functions that were being matched at the same time:
  Vehicle `field_0x4e8` and SoultreePhysicsBaseObjectCore `field_0x28` (both
  in the Vehicle constructor `0x005257a0`), and the UIEditBox union aliases
  used in UIEditBox::OnChar.
- Undecided after this wave's reads:
  - The tag ball's `field_0x10a` (TrackGame.h), probably SoultreePhysicsBaseObject's `asleep`.
  - Terrain `field_0xbe8` (compared with 1 by Bike::UpdateCrashState and two others).
  - Terrain `field_0xc94`/`field_0xc98` (Load stores 5 and 6; never read).
  - QuadTree `field_0x58`, `field_0x860`, `field_0x868` (write-only).
  - ConstraintMethodCollisionModel `field_0xbc`/`field_0xd8`. The pairmatch lead to CollisionPoint's `ownerNode`/`surfacePosition` is spurious: slots 10 and 11 address this+0xc.
  - UIDialog `field_0x180`, passed only as PlayControlSound's ignored argument, and `field_0xd4`, a function pointer set only to 0.
  - GUIUser `field_0x1dc`.
  - RaceSound `field_0x40`, `field_0x48`, `field_0x5c`.
  - KrustyUI `field_0x4a4`, `field_0x4ac`.
  - The TrackGame and OptionProcs option blocks (resets and whole-block profile I/O only).
  - GridTerrain `field_0xc9c`/`field_0xca0` (union arms).
  - FollowCamera `field_0x33c`.
  - HiResMeter `field_0x38`.
  - Cube `field_0x10` (one reader; tier 3 at best).
  - AuralScape `field_0x1a0_bit2`, whose set condition and qsort role contradict.
- Placeholders that cover several members of the layout they view, which need a split:
  - BikeQuadTreeHead and CarProceduralNode `field_0x04` (the two shorts `queryStamp`/`sortKey`).
  - KbNetState `field_0x00`/`field_0x04` and RacerStateMessage `field_0x04`.
  - The DIDEVCAPS tail `field_0x18[5]`.
  - TreeModelVertex `field_0x0c[5]`.
  - The padding arrays of the Wave 25 views that cover more than one member.
- Exact-size view pads whose view agrees with the class at fewer than two other offsets: GroundFogView `visibilityOffset`, VisualCueKrustyBikeView `sceneNode`, RacerD3DIMSoultreeObjectView `lowestLod`.
- Constructor-only, lifecycle-only and write-only members, listed per group
  in work/naming/w27/leftA.txt, leftB1.txt, leftB2.txt and leftC.txt (particle
  emitter `field_0x38`/`field_0x68`/`field_0x6c`, the KrustyBike reset-only
  fields, CarProcedural's Create arguments, PhysicsBody `field_0x180`/`field_0x184`,
  Camera `field_0x1e8..field_0x1fc`, VideoCard, TextureMapManager, UIDialog,
  Game and RaceSound constructor stores, and others).

## Wave 28: the remaining Unknown types, the 0x464e90 hooks and the last view pads

Wave 28 is the leftovers wave. It worked the remaining `UnknownVirtualSlotN`
slots, the `Unknown*` types, functions and methods, the `field_0xNN`
placeholders in samples/ that a canonical src/ view settles, and the Wave 27
leftover list. Names only: no declaration, typedef or member was added,
removed or reordered, and every edited file keeps its line count. No static,
global or type of a static was renamed, and no type whose RTTI descriptor is
emitted.

Counts over `src` and `samples` (`git grep -ohE`, work/naming/w28/counts.py):

| Placeholder | Before (b28e75a1) | After |
| --- | --- | --- |
| `\bUnknownVirtualSlot[0-9]+` | 74 uses, 17 names | 74 uses, 17 names |
| placeholder methods (`UnknownVirtualSlotN`, `UnknownMethodN`, `Method_`, `Fn_`) | 85 uses | 85 uses |
| `\bUnknown[A-Za-z0-9_]*` | 1317 uses, 217 names | 573 uses, 86 names |
| `\bfield_0x[0-9a-fA-F]+` | 1288 uses, 326 spellings | 1274 uses, 326 spellings |
| `field_0x` in samples/ only | 118 uses | 113 uses |

The `Unknown*` count includes the 74 `UnknownVirtualSlotN` uses, which did not
change, and the `UnknownNodeVirtualSlotN` names of CarProceduralNode, which
did. That is why the placeholder-method count stays the same.

| Tier | Renames |
| --- | --- |
| 1 | 0 |
| 2 | 118: 109 types, typedefs and functions, and 9 members |
| 3 | 24: 12 types and functions, the three per-class names of the shared `0x00464e90` stub, and CarProceduralNode slots 0-8 |

Method:

- work/naming/w28/triage.py listed every remaining `Unknown*` name with its
  definitions and uses (work/naming/w28/triage.txt). Three groups worked
  through them:
  - R covered render, soultree, texture, camera, input and the ecosystem
    (work/naming/w28/specR.py, editR.py, leftR.txt).
  - G covered game, UI, race, podium, recorder, network and audio
    (specG.py, editG.py, leftG.txt).
  - F covered the samples field placeholders and the Wave 27 leftovers
    (editF.py, leftF.txt).
- Views follow Wave 25's `<Consumer><Class>View` convention. The class is
  fixed by bound method addresses, offsets that agree with the named class at
  several members, or the same retail pointer. Records, helpers and callbacks
  take role names.
- The type and function renames (121 names, work/naming/w28/map.json) were
  applied tree-wide with work/naming/rename.py. The run skipped
  docs/NEAR_MISS_INDEX.md, docs/REBUILD_GAPS.md,
  docs/STATUS.md and config/decompilation_progress.json.
  It also updated the `.bindings.json` mangled keys, tools/run_calibration.py
  and the test text and fixtures that spell those names. Two cases were edited
  separately with count-checked substitutions (work/naming/sub.py):
  - The per-class renames of the shared stub spelling and the CarProceduralNode
    slots (editR.py).
  - The members (editG.py and editF.py).
- The functions being matched at the same time were left alone. No rename
  touches the bodies of:
  - Scene::ReadStaticModels `0x004ecd60`
  - Bike `0x004060c0`
  - PCJoystickDevice `0x004c3790`
  - CubeDraw `0x0043dc60`
  - MatrixUtil `0x004a1a50`
  - BoundingBoxTreeBuild `0x0042c260`
  - SoultreeBounds `0x004fd340`

  The names used there were deferred. These are
  `UnknownSceneLodObject`, `UnknownFunction464e80`, `UnknownFunction4de580`,
  `UnknownFolded4de580`, the Scene emitter and keyword views, and
  `UnknownWreckerCharacter`.

Scope A, the virtual slots: no slot that is not a destructor gained evidence.
None of them is the same retail slot, at the same `object_offset`, as a named
method, and none has a named or bound target:

- UIDialog slot 30 has no override and no UIDialog caller.
- BaseQuarryEvent slot 28 is not an attach step: Create3DObjects appends its
  child itself.
- Slot 34 has no new evidence.
- PhysicsBody slots 31 and 32 have none either. Their `+0x180` and `+0x184`
  are written only by the constructor, at `0x004cbd1f` and `0x004cbd50`.
- Vehicle slots 78 and 79 have no retail caller.
- ConstraintMethodCollisionModel slot 2, KbSink slots 2-5 and
  ConnectionInfoType slot 1 have no new evidence.
- `UnknownVirtualSlot0` (26 uses) is always the destructor slot of a view of
  GameObject, RenderTarget, Game, ArcadeObject, ControlInterface or
  QuadTreeObject. The InputDevice views' slot 1 is also the destructor. Both
  stay placeholders under the policy of Waves 4, 12, 21, 22 and 23.

`0x00464e90` is one shared `RET`. Each class's name for it comes from that
class's own call sites only, so the names are tier 3:

- GUIManager: `OnPaletteChanged`
- DrawableGridNode: `OnMaskCleared`
- ManagedTextureGroup: `OnOutOfPageSpace`

CarProceduralNode slots 0-8 take the QuadTreeObject and SoultreeObject slot
names of the class it views. It has no constructor or virtual definition, so
no vtable is emitted and the calls go by offset.

Two proposed renames were reverted:

- `UnknownEventGraphicsTest` → `GraphicsTest` (tier 1, from RTTI).
  EventManager.cpp already sees the real `GraphicsTest` class through
  src/krusty2/GraphicsTest.h, so the local view became a redefinition
  (C2011, COMPILE-FAIL in the proof). Using the real class means deleting the
  local declaration, which is outside a names-only wave.
- `UnknownSoultreeClipper` → `D3DIMSoultreeVisibilityClipperView` (tier 2).
  Its only method, TestBox `0x0052f570`, is bound as `VisibilityClipper::TestBox`,
  and the object is the clipper at `0x00575a98`. The unit was NAME-ONLY. But
  the type is the type of the extern global `g_visibilityClipper`, so the
  global's decorated name changed. test_collision_connections could then
  no longer resolve it to retail (`RelocationError: unresolved symbol`).
  Renaming the type of a global is excluded, so it was reverted. The view
  itself is gone since 2026-12-07: D3DIMSoulTree.cpp includes
  VisibilityClipper.h.

A check of every old object (work/naming/w28/datasyms.py, rttisyms.py) found
that no data, RTTI, vtable or guard symbol name contains a renamed name.

Result: one proof from b28e75a1 to the renamed tree covered every unit whose
closure reaches a changed file: 361 units. The map was the old→new decorated
spellings (`Old@` → `New@`, 133 entries, work/naming/w28/proofmap.json). The
EventManager.cpp revert and the D3DIMSoulTreeNearMisses.cpp revert were
proved again on their own (work/naming/w28/report-fix.txt). The final verdicts
are in work/naming/w28/report-final.txt:

| Verdict | Units |
| --- | --- |
| IDENTICAL | 286 |
| IDENTICAL-COMDAT-ORDER | 8 (Group4_DlgMain.cpp, Group5_PCBailoutDlg.cpp, Group6_BikeRaceCreate.cpp, dlgprocs.cpp, krustyui.cpp, OptionProcs.cpp, ProCircuitProcs.cpp, SelectGamePicProcs.cpp) |
| NAME-ONLY | 65 |
| NAME-ONLY+COMDAT-ORDER | 2 (DlgProcsNearMisses.cpp, SelectGamePicProcsNearMisses.cpp) |
| DIFF, compile failure | 0 |

Negative controls (work/naming/w28/negcontrol.txt):

1. Three NAME-ONLY units were compared again without the map, and each gave
   DIFF:
   - D3DIMSoulTreeNearMisses.cpp: the relocations of
     `?PrepareGeometry@D3DIMSoultreeObject@@UAEHXZ` differ.
   - GUIManagerHooks.cpp: `?UnknownFunction464e90@GUIManager@@QAEXXZ` exists
     only in the old object.
   - EventManagerNearMisses.cpp: the relocations of `CreatePodiumScene` differ.
2. One edit was made in the new tree only. ProjectedShadow::Init was changed to
   store `textureOwner` instead of `target` into the renamed `renderTarget`.
   The proof gave DIFF in the `.text` of
   `?Init@ProjectedShadow@@QAEPAV1@PAVShadowRenderTarget@@PAX@Z`.

Fixture pins: the whole-object digests of 22 NAME-ONLY units changed, which
made 24 test modules fail. They were repinned with
work/naming/w22/repin_all.py, which runs repin.py and then repin2.py:

- 38 digest swaps (30 distinct old/new pairs) in 22 tests/fixtures files.
  The logs are work/naming/w28/repin.log and repin2.log.
- Every repinned unit is NAME-ONLY or NAME-ONLY+COMDAT-ORDER in the report.
- Where a pin records relocation and section counts, they did not change.
- No digest in a test-module tuple changed.

The other edits under tests/ and tools/ change the spelling of a renamed
name. They cover:

- mangled names in tests/test_empty_lifecycle_providers.py and
  tools/run_calibration.py, for the GUIManager hook;
- view and type names in the test texts and the compare fixtures.

130 test modules reach a changed file, a renamed name, a NAME-ONLY unit or a
changed digest (work/naming/w28/pick_tests.py and pinmods.py). All 139 of
their tests pass; the log is work/naming/w28/tests-final.log.
tools/static_check.py passes.

### Types, typedefs and functions

| Old | New | Tier | Evidence |
| --- | --- | --- | --- |
| `UnknownAuralScapeReverbOwner` | `AuralScapeSceneView` -> `Scene` | 2 | +0xa4 is Scene::environment |
| `UnknownAuralScapeReverbTable` | `AuralScapeSceneEnvironmentView` -> `SceneEnvironment` | 2 | +0x410 enviroID[4] is SceneEnvironment::enviroID |
| `UnknownAuralScapeTarget` | `AuralScapeRenderTargetView` | 2 | GameObject+0x18 renderContext (RenderTarget); +0x08 currentCamera |
| `UnknownAuralScapeViewer` | `AuralScapeCameraView` | 2 | RenderTarget currentCamera; +0x170 is Camera eyePosition (Camera.h:93) |
| `UnknownBackgroundCamera` | `BackgroundCameraView` | 2 | BackgroundImage.h view of the render target camera; offsets are Camera.h members |
| `UnknownBackgroundRegion` | `BackgroundRegion` | 2 | BackgroundImage.h: one tracked dirty region (0x40 bytes, a DebugMalloc array at BackgroundImage+0x50) |
| `UnknownBikeAIPath` | `BikeAIRacingLine` | 2 | KrustyBike+0x838 aiPath, the racing line UpdateAIRacingLine (0x00414370) rebuilds each frame (KrustyBikeCore.h) |
| `UnknownBlitSource` | `BlitPCTextureMapView` | 2 | PCRenderTarget::Blit 0x004c53f0 reads +0x70 = PCTextureMap::systemSurface (PCTextureMap.h +0x70); GameUi passes textures as sources |
| `UnknownBltEffects` | `BltFillEffects` | 2 | TextureCache.cpp: DDBLTFX layout (dwSize +0, dwFillColor +0x50, 0x64 bytes) for the DDBLT_COLORFILL (0x400) Blt |
| `UnknownBltRect` | `BltDestinationRect` | 2 | TextureCache.cpp: RECT layout passed as the destination of DirectDrawSurface::Blt |
| `UnknownCreateOverlayIconService` | `CreateOverlayIconService` | 2 | OverlayIconService.h inline: new OverlayIconService(10) at OverlayIconService.h line 90, inlined by Overlay 0x004b5f50 |
| `UnknownCubeCameraView` | `CubeCameraView` | 2 | CubeDraw.h: +0xac view matrix and +0x170 eye position = Camera.h viewMatrix/eyePosition |
| `UnknownCubeClipper` | `CubeVisibilityClipperView` | 2 | CubeDraw.h methods TransformPoints 0x0052f0a0, CanFaceCamera 0x0052f140, IsQuadOnScreen 0x0052f4d0 are VisibilityClipper TransformVectors/TestDot/CullQuad (tests/fixtures/visibility_connections_objects.json joins) |
| `UnknownCubeFace` | `CubeFace` | 2 | Cube.h: the 0xf8-byte per-face record of DrawableCube |
| `UnknownCubeTextureContext` | `CubeTextureContextView` -> `TextureContext` | 2 | Cube.h {manager, textureGroup}: the TextureContext pair DrawableCube::Load and SkyCube::Create receive |
| `UnknownCueOwner` | `VisualCueRenderTargetView` | 2 | GameObject+0x18 renderContext is a RenderTarget; +0x08 is RenderTarget currentCamera (RenderTarget.h:50) |
| `UnknownCursorAnimation` | `CursorUIAnimView` | 2 | GUIManager.h cursor animation; AdvancePastSounds joined to UIAnim::AdvancePastSounds (tests/test_ui_connections.py RENAMES) |
| `UnknownCursorPosition` | `CursorPixelPosition` | 2 | GameCursor.h: {x, y} in pixels returned by GameCursor::CursorPosition 0x0043f100 |
| `UnknownDialogImage` | `DialogUIAnimView` | 2 | GameUi.h: "DlgProcs.h's UnknownDialogImage is the same object" as UIAnim; GetCurrentTexture 0x00472f90 joined to UIAnim::GetCurrentTexture (tests/fixtures/uianim_connection_objects.json) |
| `UnknownEcoCoordinates` | `EcoQuantizedPosition` | 2 | EcoCoordinates.h {x,y,z} ushorts: Vegetation::quantizedPosition (unitsPerCoordinate units), the 6-byte record EcoSystem::PlaceStoredObjects reads |
| `UnknownEcoSampleTga` | `SampleEcoProbabilityTga` | 2 | EcoSystem.cpp static inline: the green channel of a probability TGA at terrain (x,z), scaled 0..1 |
| `UnknownEcoSampleTgaWeighted` | `SampleEcoProbabilityTgaWeighted` | 2 | EcoSystem.cpp static inline: the same sample times `weight` in retail's multiply order |
| `UnknownEulaProc` | `EulaEntryProc` | 2 | typedef of EBUEula.dll's entry point (TrackGame.cpp) |
| `UnknownFollowCameraPoint` | `FollowCameraPoint` | 2 | FollowCamera.h: element of the points table at FollowCamera+0x2e4 |
| `UnknownFollowCameraProjector` | `FollowCameraVisibilityClipperView` | 2 | FollowCamera.h ProjectPoint 0x0052f340 = VisibilityClipper::ProjectPoint; object at 0x00575a98 |
| `UnknownFollowedRacerSlots` | `FollowRacerKrustyBikeView` | 2 | the racer's own vtable (KrustyBike slot names); FollowRacer 0x004a9e80 calls slot 50 |
| `UnknownFunctionRacerAt` | `RacerAtIndex` | 2 | BikeRace inline: localRacer for index 0 single player, else the racer slot (Group1_BikeRaceCamera.cpp:157) |
| `UnknownFunctionRacerCount` | `CountRaceRacers` | 2 | static inline body: own + AI racers single player (playerCount in mode 4), own + remote multiplayer |
| `UnknownGameUiState` | `UIMultiStateEntry` | 2 | UIMultiState+0x1f4 stateTable entries, 32 bytes each |
| `UnknownGridEntry` | `SelectGameGridEntryView` -> `GridEntry` | 2 | view of TrackGame.h GridEntry at RaceSettings +0x14c (gridOrder), qsorted by points; retired for GridEntry |
| `UnknownGuiRgb` | `FilledTexturePixel` | 2 | GUIManager.cpp: the 24-bit pixel {red, green, blue} GUIManager::CreateFilledTexture 0x00486740 fills |
| `UnknownInlineArchiveUsed` | `IsArchiveInUse` | 2 | ResourceManager.h inline: 1 when any item's archive == `archive` (ResourceManager.cpp:90 deletes the old archive only when unused) |
| `UnknownInlineButton` | `GetButtonPart` | 2 | inline returning UIDropDownList buttonPart |
| `UnknownInlineFrame` | `GetFrameAt` | 2 | inline returning frameList[index] |
| `UnknownInlineIdle` | `IsSubjectUncrashed` | 2 | VehicleCamera.h inline: !vehicleMode \|\| vehicle->crashState == 0, the complement of sibling IsSubjectCrashed |
| `UnknownInlineSetField18` | `StoreRenderContext` | 2 | inline storing renderContext (+0x18) |
| `UnknownIsEnabled` | `IsCueRacerEnabled` | 2 | inline returning GameObject isEnabled for a cue racer |
| `UnknownJoystickBoolView` | `FollowCameraJoystickDeviceView` | 2 | FollowCamera.h: FollowCamera view of the active JoystickDevice at ControlInterface+0x0c (slot 4 read as bool); no ctor, vtable not emitted |
| `UnknownKeyboardBoolView` | `FollowCameraKeyboardDeviceView` | 2 | ControlInterface.h: FollowCamera view of the KeyboardDevice at ControlInterface+0x34 (slot 5 IsButtonDown read as bool); no ctor, vtable not emitted |
| `UnknownKrustyBike` | `KrustyBikeCameraKrustyBikeView` | 2 | KrustyBikeCamera+0x3b4; every member sits at a KrustyBike offset with a matching use (KrustyBikeCamera.h) |
| `UnknownKrustyBikeAxis` | `KrustyBikeCameraBikeWheelView` | 2 | KrustyBike+0x5f4 rearWheel is a BikeWheel; +0x150 penetration |
| `UnknownKrustyUIEntry` | `KrustyUITrackEntry` | 2 | 0x54-byte KrustyUI+0x60 list appended by AddEntry 0x0049ba70 (directory index, scene, series, file time/size, .env name) |
| `UnknownKrustyUIGui` | `KrustyUIGuiManager` | 2 | typedef GUIManager (KrustyUI.h:22; +0x2c built by GUIManager ctor 0x00485190); typedefs are not mangled |
| `UnknownKrustyUIGuiLayer` | `KrustyUIGuiUser` | 2 | typedef GUIUser (KrustyUI.h:23) |
| `UnknownKrustyUIModelObject` | `SelectGameD3DIMSoultreeCharacterView` | 2 | krustyui.cpp:347 casts new D3DIMSoultreeCharacter(0) to it; slots carry Character names. Merged into `D3DIMSoultreeCharacter` (KrustyUIModelRecord::uiModel; `plateTexture` is `modelNode`). |
| `UnknownKrustyUISlot` | `KrustyUIGridEntryView` -> `GridEntry` | 2 | KrustyUI+0x634 and DlgProcs.h header +0x180 are RaceSettings::gridOrder; layout = TrackGame.h GridEntry (playerId, points) |
| `UnknownKrustyUISoultree` | `KrustyUISoultreeObjectView` | 2 | SetPosition 0x004fc660 / SetAxes 0x004fbd10 are SoultreeObject methods. Merged into `SoultreeObject` (D3DIMSoultreeCharacter::modelNode). |
| `UnknownKrustyUIToolTipView` | `KrustyUIToolTipView` | 2 | +0x5c enabled is GUIManager.h ToolTip::enabled; GUIManagerCore.h +0xc0 userToolTip is a ToolTip* |
| `UnknownModelTexture` | `DialogSoultreeObjectView` | 2 | DlgProcs.h: ReplaceMaterialTexture joined to D3DIMSoultreeObject::ReplaceMaterialTexture (tests/fixtures/garage_material_objects.json); the object is the bike/rider model |
| `UnknownNumberOwner` | `NumberRenderTargetView` | 2 | GameObject+0x18 renderContext is a RenderTarget; +0x08 is RenderTarget currentCamera (RenderTarget.h:50) Merged into `RenderTarget`: NumberObjectManager::Tick casts `renderContext` to `RenderTarget*`. |
| `UnknownOptKrustyUIRecord` | `OptionsBikeRecord` | 2 | KrustyUI+0x50 0x94-byte bike records (KrustyUI.h 'each manufacturer's bikes'); +0x8c engineSize as BikeRace.h BikeRaceBikeRecord |
| `UnknownPickCamera` | `PickerCameraView` | 2 | ObjectPicker.h view; its offsets are Camera.h members (Camera +0xac viewMatrix, +0x170 eyePosition, +0x1a0 viewport) |
| `UnknownPodiumArcade` | `PodiumArcadeObjectView` | 2 | SetPosition 0x004014f0 / SetAxes 0x00401520 are ArcadeObject.h methods. Merged into `ArcadeObject` (EventManager::podiumObject is one); CreatePodiumScene calls it directly and Group1_PodiumViews.cpp is gone. |
| `UnknownPodiumContext` | `PodiumTextureContextView` | 2 | Game+0x1c resource context as the podium characters' slot 11 takes it; laid out like TextureMap.h TextureContext |
| `UnknownPodiumGrid` | `PodiumSceneView` -> `Scene` | 2 | reached through BaseQuarryEvent+0x2c eventScene; reads Scene podiumPosition +0x8c / podiumDirection +0x98 / environment +0xa4 (SceneManager.h) |
| `UnknownPodiumModel` | `PodiumSceneEnvironmentView` -> `SceneEnvironment` | 2 | Scene+0xa4 environment; the field read at +0x398 is SceneEnvironment terrainBreadth (SceneManager.h) |
| `UnknownPodiumNode` | `PodiumSoultreeObjectView` | 2 | methods bound to SoultreeObject (0x004fc970 / 0x004fc4f0 / 0x004fc660 / 0x004fbd10). Merged into `SoultreeObject` (D3DIMSoulTree.h); PodiumStartGateView's model node is typed as one. |
| `UnknownPodiumNodeOwner` | `PodiumStartGateView` -> `CollisionCharacter` | 2 | BikeRace+0x64 startGate (BikeRaceCore.h); its model node is read for GetPosition |
| `UnknownPodiumOwner` | `PodiumBaseQuarryEventView` -> `BaseQuarryEvent` | 2 | FindRaceMode() result; offsets read are BaseQuarryEvent.h members (eventScene +0x2c, raceView +0x34, lightManager +0x7c, texture groups +0x94/+0x98) |
| `UnknownPodiumRacer` | `PodiumKrustyBikeView` -> `KrustyBike` | 2 | racer list entries; +0x784 finishPosition (KrustyBikeCore.h) and +0x5c4 riderCharacter (BikeCore.h) |
| `UnknownPodiumRacerModel` | `PodiumRiderView` -> `D3DIMSoultreeCharacter` | 2 | Bike+0x5c4 riderCharacter (BikeCore.h) as the podium reads it |
| `UnknownPodiumSoultree` | `PodiumD3DIMSoultreeObjectView` | 2 | calls 0x004444c0 D3DIMSoultreeObject::SetUseLighting; ArcadeObject+0x2c arcadeModel is a D3DIMSoultreeObject*. Merged into `D3DIMSoultreeObject`: PODIUM_MODEL casts to it and PodiumRiderView's model node is typed as one. |
| `UnknownPodiumSound` | `PodiumSoundView` | 2 | ctor 0x004bba10, Load 0x004bc320 and PlayWithOptions 0x004bc6b0 are PCAudio.h Sound methods. Merged into `Sound`: CreatePodiumScene constructs one directly (EventManager.cpp now includes `<windows.h>`, so its `.drectve` adds `-defaultlib:uuid.lib`; code bytes unchanged). |
| `UnknownPodiumTextureEntry` | `PodiumSoultreeMaterialView` | 2 | entries of D3DIMSoultreeObject+0x290 materialTable (SoultreeMaterial**, D3DIMSoulTree.h:182); +0x2c texture name = SoultreeMaterial::textureName (first member after GameObject 0x2c). Merged into `SoultreeMaterial`. |
| `UnknownPodiumTrackObject` | `PodiumTerrainView` | 2 | BikeRace+0x4c raceTerrain; +0x40 is BikeRaceTerrainView gridCellSize. Merged into `Terrain`: PodiumBikeRaceView's +0x4c is typed `Terrain*`. |
| `UnknownPodiumViewFields` | `PodiumBikeRaceView` -> `BikeRace` | 2 | BaseQuarryEvent+0x34 raceView; +0x4c raceTerrain and +0x64 startGate match BikeRaceCore.h |
| `UnknownProCircuitResult` | `ProCircuitRacerResultView` -> `RacerResult` | 2 | view of EventManager's 0x50-byte RacerResult entries (eventManager->results) |
| `UnknownProjector` | `OverlayVisibilityClipperView` | 2 | TrackOverlay.h ProjectPoint 0x0052f340 is bound as VisibilityClipper::ProjectPoint; FollowCamera.h says it views the same pointer 0x00575a98 |
| `UnknownRaceSettings` | `SelectGameRaceSettingsView` -> `RaceSettings` | 2 | TrackGame+0x2d70 = mode.raceSettings (TrackGame.h RaceSettings, 0x1ec bytes) |
| `UnknownRadarView` | `RadarBikeRaceView` -> `BikeRace` | 2 | TrackOverlay.h radarView is EventBikeRaceView*; +0x48 Track* is BikeRaceCore.h raceTrack |
| `UnknownRecorderCallback` | `RecorderCallbackProc` | 2 | typedef of the VCRInterface+0x80 cdecl callback; BikeRace 0x004230e0 is passed as one (typedef not mangled) |
| `UnknownRecorderOwner` | `RecorderVCRFileView` -> `VCRFile` | 2 | VCRInterface+0xac: the worker calls VCRFile methods on it and +0x23c is VCRFile memory (Recorder.h) |
| `UnknownRecorderThread` | `RecorderWorkerThread` | 2 | 0x004e6f80 is the _beginthreadex start routine of VCRInterface 0x004e7a90 (docs/RECORDER.md worker thread) |
| `UnknownRegionStep` | `CacheRegionWalkStep` | 2 | CacheTexture.cpp: {region, index} step of CacheTexture::ReserveRegions 0x0050f9b0's depth-first walk |
| `UnknownRenderStateEntry` | `CachedRenderState` | 2 | PCRenderTarget.h: {state, value} of the 300-entry SetRenderState cache at +0x264 (PCRenderTarget.cpp:275 compares value) |
| `UnknownRenderStatePair` | `TextureRenderState` | 2 | TextureMap.h: {state, value} pairs at +0x48 applied through RenderTarget::SetRenderState (ManagedTexture.cpp's and PCTexMap.cpp's Bind) |
| `UnknownReplayTapeHeader` | `ReplayTapeHeader` -> `KrustyVCRHeader` | 2 | "VCRtape.dat" header, 0xeb0 bytes, RaceSettings at +0x34 |
| `UnknownScoreBoard` | `EventKbScoreBoardView` | 2 | EventBikeRaceView+0xbc; ShowValue 0x0048d1e0 is BonusObjectManager::ShowValue (Krusty3DObjects.h) |
| `UnknownScreenX` | `ScreenXFraction` | 2 | returns the cue's screenX fraction (LoadVisualCue's screenXFraction) |
| `UnknownScreenY` | `ScreenYFraction` | 2 | returns the cue's screenY fraction (LoadVisualCue's screenYFraction) |
| `UnknownSkyCubeCamera` | `SkyCubeCameraView` | 2 | SkyCube.cpp: +0x170 eyePosition = Camera.h eyePosition (comment: Camera +0x170 is its position) |
| `UnknownSkyCubeTarget` | `SkyCubeRenderTargetView` | 2 | SkyCube.cpp: renderContext cast, +0x08 currentCamera = RenderTarget +0x08 current Camera |
| `UnknownSoultreeCameraView` | `D3DIMSoultreeCameraView` | 2 | D3DIMSoulTree.h: +0xec viewMatrix, +0x170 position, +0x17c viewDirection, +0x198 imagePlaneDistance, +0x1a0 viewport = Camera.h screenMatrix/eyePosition/viewDirection/focalLength/viewport |
| `UnknownSoultreeMatrix` | `SoultreeD3DMatrix` | 2 | D3DIMSoulTree draw samples: a 4x4 with D3DMATRIX element names |
| `UnknownSoultreeMesh` | `ModifierSoultreeSurfaceView` | 2 | MorphBastardModifier.h: 0x38-byte record whose members mirror SoultreeSurface (D3DIMSoulTree.h:61) offset for offset |
| `UnknownSoultreeNodeView` | `DrawSoultreeObjectView` -> `SoultreeObject` | 2 | derives SoultreeObject in the D3DIMSoulTree draw samples; retired for SoultreeObject (see the retired-view table); GetMatrixIn 0x004fca80, GetPositionIn 0x004fc9a0, WorldToLocalDirection 0x004fd710 are soultree.cpp SoultreeObject helpers |
| `UnknownSoultreeScreenRect` | `SoultreeScreenRect` | 2 | D3DIMSoulTree.h: screen rectangles at +0x298/+0x2a8 |
| `UnknownTexturePalette` | `TextureColorMapperView` -> `ColorMapper` | 2 | GetColors/GetIndexFrom555/GetIndexFrom565 0x004de270/80/90 are ColorMapper methods (Quantize.h, RTTI ColorMapper vtable 0x00557658); entries +0x10, entries555 +0x310, entries565 +0x510, indexFrom555 +0x710 match ColorMapper; Quantize.h says TextureMap.h views the same object |
| `UnknownThreadProc` | `RefillThreadProc` | 2 | 0x004bb630, started by StartRefillThread 0x004bb740; refills the half that finished playing |
| `UnknownTrackGameModeOptions6ac` | `TrackGameInterfaceOptions` | 2 | TrackGameMode+0x6ac; ResetInterfaceOptions 0x00522720; members are OptionProcs interface check boxes |
| `UnknownTrackGameModeOptions6ac360` | `GarageCurveChoice` | 2 | the member is garageCurveChoice (+0x360 of the interface block): one chosen curve row per bike class |
| `UnknownTrackGameModeOptionsA20` | `TrackGameSoundOptions` | 2 | TrackGameMode+0xa20; ResetSoundOptions 0x00522780; CD audio, sound, EAX, volumes |
| `UnknownTrackGameModeOptionsA4c` | `TrackGameGraphicsOptions` | 2 | TrackGameMode+0xa4c; ResetGraphicsOptions 0x005227d0; display mode, shadows, particles, sky cube, detail |
| `UnknownTrackGameModeOptionsA68` | `TrackGameControlOptions` | 2 | TrackGameMode+0xa68; ResetControlOptions 0x00522800; response sliders, feedback, joystick, gyros |
| `UnknownTrackGameModeOptionsFd8` | `TrackGameGarageOptions` | 2 | TrackGameMode+0xfd8/+0x1034/+0x1090; ResetGarageOptions 0x00522cb0 / ResetEngineOptions / ResetSuspension / CopyGarageTables |
| `UnknownTrackGameObject56cItem` | `TrackGameUIDialogView` | 2 | returned by 0x00485df0 GUIManager::FindInputDialog (UIDialog*); slot bound 0x0046ff30 UIDialog::EndDialog |
| `UnknownTrackGameSessionList` | `SessionList` | 2 | TrackGameMode+0xa98 sessions: SessionInfoType entries[5] (NetProcs.cpp enumerates sessions into it) |
| `UnknownTrackGameViewEntry` | `TrackGameRaceGateView` -> `RaceGateObject` | 2 | RaceGateEvent+0x420 gates (BikeRace.h RaceGateObject); SelectLapGates 0x00404df0 toggles each gate +0x58 object +0x44 flag |
| `UnknownTrackGameViewOwnerDc` | `TrackGameTagBallView` -> `TagBall` | 2 | TrackGameViewOwner+0xdc ball ("FREE BALL!" in StatsOverlay 0x0051aa40); bikerace.cpp reads the same object as BikeRace.h TagBall |
| `UnknownTrackGameViewPart` | `TrackGameSceneView` | 2 | BaseQuarryEvent+0x2c eventScene as TrackGame.h reads it (Scene members by offset) |
| `UnknownTrackRecordListBox` | `TrackRecordUIListBoxView` -> `UIListBox` | 2 | only slot 66 is called, UIListBox::ReportClick 0x00477d30 (TrackRecordDlg.h) |
| `UnknownUpdateDistances` | `UpdateListenerDistances` | 2 | inline: calls UpdateListenerDistance on every emitter |
| `UnknownWreckerMatrix` | `WreckerD3DMatrix` | 2 | Wrecker.h: 4x4 with D3DMATRIX element names _11.._44 (64 bytes, tests/fixtures/camera_wrecker_math_layout.cpp) |
| `UnknownWreckerMotion` | `WreckerMotionView` | 2 | Wrecker.h: frameCount +0xa8, fps +0xb4 = Motion (Motnctrl.h), asserted by tests/fixtures/wrecker_model_layout.cpp |
| `UnknownWreckerParticle` | `WreckerParticleView` | 2 | Wrecker.h: layout of ParticleManager.h Particle (position, color, frame, age, lifetime, size, growth, flags +0x34, velocity +0x38); sibling WreckerParticleManagerView |
| `UnknownZonePlayerRecord` | `ZonePlayerRecord` | 2 | MSZoneInterfaceBase+0x08 players[8], reported by 0x004aa670 (MSZoneInterface.cpp) |
| `UnknownZoneRaceRecord` | `ZoneRaceRecord` | 2 | one racer's line of the race status; labels from 0x0049c770's debug messages |
| `UnknownZoneRaceStatus` | `ZoneRaceStatus` | 2 | MSZoneInterfaceBase+0x2a4 raceStatus, sent through 0x004aa670 by 0x0049c770 with size 0x88 |
| `UnknownZoneScore` | `ZoneScoreInterface` | 2 | CoCreateInstance(g_ZoneScoreClassGuid, ..., g_ZoneScoreInterfaceGuid, &score) (MSZoneInterface.cpp:182): the COM interface of that IID |
| `UnknownBikeAIPointOwner` | `BikeAIDirectionObstacle` | 3 | CollisionObject::ownerObject for ownerType 0x69 (direction +0x40); roles tier 3 |
| `UnknownBikeAISegmentOwner` | `BikeAISegmentObstacle` | 3 | CollisionObject::ownerObject for ownerType 0x64/0x65 (start +0x0c, direction +0x64); roles tier 3 |
| `UnknownFunction4ea7e0` | `AttachSceneManager` | 3 | 0x004ea7e0: stores the SceneArchiveFinder owner, aural scape and probe mask, adds the SoundGroup child |
| `UnknownGridDraw` | `GridDrawKey` | 3 | a racer's 12-byte random grid key sorted by CompareGridDraws 0x004f20a0 |
| `UnknownPlace` | `PlaceCue` | 3 | the placement block slot 10 repeats; places the cue at its screen position in front of the camera |
| `UnknownPlaceEmitter` | `ApplyNearestListenerVolume` | 3 | static inline: the emitter's volume from its nearest listener (pan always 0) |
| `UnknownRecorderRecord` | `RecorderRecordHeader` | 3 | head of the VCRInterface+0x7c record buffer: slot 10 reads time and count from it |
| `UnknownReset` | `ClearCurveChoices` | 3 | uncalled in-class inline that zeroes the five curve choices |
| `UnknownSceneTextureInfo` | `SceneTextureRecord` | 3 | SceneManager.h: the record CountTexture 0x004f00e0 reads (texture name +0x2c), built on the stack by its two callers |
| `UnknownSoundNotifier` | `SoundRefillNotifier` | 3 | 0x1c-byte helper at Sound+0x3c whose thread refills the buffer halves on DirectSound notifications |
| `UnknownVideoDecoder` | `VfwDecompressor` | 3 | VfwDeco.h: vfwdeco.cpp TU; destructor 0x0052d050 ICClose/ICDecompressExEnd on its HIC; held at PCTextureMap+0x7c (class name unproven) |
| `UnknownWreckerFrame` | `WreckerPoseFrame` | 3 | Wrecker.h: 4x4 read as right/up/forward/position rows; Wrecker::lastPose +0x6c and slot 10's pose local |

### Methods and virtual slots

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| GUIManager | `UnknownFunction464e90` | `OnPaletteChanged` | 3 | GUIManager::Tick 0x00485870 calls it after clearing paletteChanged (+0x1f0); ~UIDialog 0x0046a070 calls it in 8-bit mode unless the palette is locked |
| DrawableGridNode | `UnknownFunction464e90` | `OnMaskCleared` | 3 | Griddraw: all three calls follow childMask becoming 0 (child->childMask = 0, or oldMask != 0 && childMask == 0) |
| ManagedTextureGroup | `UnknownFunction464e90` | `OnOutOfPageSpace` | 3 | placement loop calls it when cachePages.Next() returns no page; TextureMapManager.h already notes "out of page space" |
| CarProceduralNode | `UnknownNodeVirtualSlot0` | `ComputeSortKey` | 3 | QuadTreeObject slot 0 (QuadTreeObject.h) Merged into `SoultreeObject`. |
| CarProceduralNode | `UnknownNodeVirtualSlot1` | `ComputeQuadTreeCode` | 3 | QuadTreeObject slot 1 (QuadTreeObject.h) Merged into `SoultreeObject`. |
| CarProceduralNode | `UnknownNodeVirtualSlot2` | `LoadHierarchy` | 3 | SoultreeObject slot 2, 0x004fdc00 Merged into `SoultreeObject`. |
| CarProceduralNode | `UnknownNodeVirtualSlot3` | `LoadHierarchyFromParameters` | 3 | SoultreeObject slot 3, 0x004fddc0 Merged into `SoultreeObject`. |
| CarProceduralNode | `UnknownNodeVirtualSlot4` | `CreateNode` | 3 | SoultreeObject slot 4, 0x004fe020 Merged into `SoultreeObject`. |
| CarProceduralNode | `UnknownNodeVirtualSlot5` | `UpdateLocalBounds` | 3 | SoultreeObject slot 5 (shared empty 0x00464e90) Merged into `SoultreeObject`. |
| CarProceduralNode | `UnknownNodeVirtualSlot6` | `ResetLocalMatrices` | 3 | SoultreeObject slot 6, 0x004fec70 Merged into `SoultreeObject`. |
| CarProceduralNode | `UnknownNodeVirtualSlot7` | `CloneFrom` | 3 | SoultreeObject slot 7, 0x004feb10 Merged into `SoultreeObject`. |
| CarProceduralNode | `UnknownNodeVirtualSlot8` | `CopySubtree` | 3 | SoultreeObject slot 8, 0x004feb30 Merged into `SoultreeObject`. |

### Fields

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| podium Scene environment view (Group1_PodiumScene.cpp, EventManagerNearMisses.cpp) | `racerCount` | `terrainBreadth` | 2 | Scene+0xa4 environment +0x398 is SceneEnvironment terrainBreadth (SceneManager.h) |
| podium terrain view (Group1_PodiumScene.cpp, EventManagerNearMisses.cpp) | `gridSpacing` | `gridCellSize` | 2 | BikeRace+0x4c raceTerrain +0x40 is Terrain gridCellSize (BikeRace.h BikeRaceTerrainView) |
| PodiumSoultreeMaterialView (was UnknownPodiumTextureEntry; now `SoultreeMaterial`) | `field_0x2c` | `textureName` | 2 | The podium materialTable entries are SoultreeMaterial objects, whose +0x2c is char textureName[0x40] (SoultreeMaterial : GameObject); the only uses pass it as ReplaceMaterialTexture's texture name (EventManagerNearMisses.cpp:341, Group1_PodiumScene.cpp:311). |
| PodiumBaseQuarryEventView (was UnknownPodiumOwner) | `field_0x30[0x34 - 0x30]` | `skyCube[0x34 - 0x30] (bytes kept)` | 2 | Exact-size view pad of BaseQuarryEvent +0x30 skyCube; the view (commented TrackGameViewOwner) agrees with BaseQuarryEvent at +0x34 raceView, +0x7c lights and +0x94 opaqueTextureGroup. |
| TrackGameViewOwner | `field_0x30[0x34 - 0x30]` | `skyCube[0x34 - 0x30] (bytes kept)` | 2 | Exact-size view pad of BaseQuarryEvent +0x30 skyCube; the view agrees with BaseQuarryEvent at +0x2c eventScene, +0x34 raceView, +0x3c raceCamera, +0x5c..+0x6c overlays and +0x9c auralScape (its own comments cite them). No TrackGameViewOwner method has a skyCube parameter or local; nothing derives from it. |
| TrackGameViewOwner | `field_0x38[0x3c - 0x38]` | `visualCue[0x3c - 0x38] (bytes kept)` | 2 | Exact-size view pad of BaseQuarryEvent +0x38 visualCue (VisualCue*); same view agreement as skyCube. |
| QuerySweepRecord | `field_0x0c[0x0c]` | `contactNormal[0x0c] (bytes kept)` | 2 | The struct comment names it CollisionShapeTests.h's CollisionSweepQuery (same pointer as g_CollisionBoxResult); that struct has +0x0c contactNormal and agrees at +0x00 offset/contactOffset, +0x18 contact, +0x28 count/contactCount. |
| KbTrackRec | `field_0x00` | `position` | 2 | bajaEnduroEvent[lapGate + 9] is gates[lapGate] at +0xd8 (24-byte records); the gate record is Krusty3DObjects.h CueCourseGate, whose +0x0 is Vector3 position. KbTrackRec has no methods. |
| ProjectedShadow | `field_0x5c` | `renderTarget` | 2 | Write-only. Init 0x004da7b0 stores its PCRenderTarget* argument here right after SetRenderContext(target); the ctor clears it; no retail reader. Named like wave 27's Overlay pixelFormat (write-only copy of a named value). Not `target` (Init's parameter); no renderTarget identifier in the shadow units and ProjectedShadow has no derived classes. |

### What remains and why

This was the last planned naming wave. The placeholders it leaves fall into
groups, and the reason for each group decides whether another wave would help.

The 573 remaining `Unknown*` uses (86 names), grouped by work/naming/w28/remain.py:

| Uses | Names | Group | Why it remains | What would clear it |
| --- | --- | --- | --- | --- |
| 197 | 12 | Scene loader: the `Scene::UnknownFunction4de580` key setters, the `Scene::UnknownFunction464e80` message hook, `UnknownFolded4de580` and the SceneManagerNearMisses.cpp views (`UnknownSceneLodObject`, the emitter, physics-body and keyword views) | Their uses are in Scene::ReadStaticModels `0x004ecd60`, which is being matched. `0x004de580` and `0x00464e80` are also shared empty bodies, so their names can be tier 3 at most. | A small follow-up once that function is free. `UnknownSceneLodObject` → `SceneSoultreeObjectView` (tier 2) is ready: SetAxesPtr `0x004fbd70` and SetPosition `0x004fc660` are SoultreeObject methods. That rename must also update config/game_build.json and the view tuple in test_scene_connections. |
| 177 | 25 | Types of statics or globals, and their accessors: the options `UnknownOpt*Settings` statics and their `Unknown*SettingsOf` / `UnknownMessagesOf` accessors, `UnknownStatic65b478` / `UnknownFontTextureManager`, the `UnknownTimer` fixture static, the KrustyUI and soultree static vectors, `UnknownEcoDetailBand`, `UnknownVisibilityStatic`, `UnknownBonusKey`, `UnknownFilterKeys`, `UnknownBikeAIFilter`, `UnknownCubeTextureMapping`, `UnknownSoultreeClipper`, `UnknownSceneKeyword` | A static's decorated name includes its type. That name changes the .bss/.data placement or the retail symbol resolution (see `UnknownSoultreeClipper` above). | A wave whose proof also compares the section layout and the resolved retail addresses, not the object alone. Several names are ready: `UnknownTimer` is a PeakHold view (`0x004cb670/90/b0`), and `UnknownSoultreeClipper` is a VisibilityClipper view. |
| 87 | 30 | `UnknownVirtualSlotN`, `UnknownMethodN` (ZoneScore slots 5 and 7-14), `UnknownRacerVirtualSlot26/78/79` | 34 uses are destructor slots: slot 0 of the views and slot 1 of InputDevice. The rest have no retail caller and no override, or point at shared stubs. No slot was the same retail slot as a named method. | For the destructors, one mechanical pass with a convention name such as `DeletingDestructor`, if the policy is changed (about 34 uses). For the rest, only new retail evidence. |
| 46 | 7 | Typedef aliases of named classes (`UnknownResourceEntry` = ResourceItem, `UnknownSceneResourceManager` = ResourceManager, `UnknownParameterStream` = FileStream, `UnknownPickCallback` = CollisionCallback, `UnknownWreckerSkeleton` = SoultreeObject, `UnknownWreckerCharacter` = D3DIMSoultreeCharacter, `UnknownVehiclePart` = SoultreeObject) | The target is already known. A role name would only add a second name for the same class. | Spell the target at the uses and drop the typedef. That is a declaration edit, not a rename. |
| 33 | 5 | Retired or comment-only names (`UnknownQuarry`, `UnknownBikeRaceOverlay19c`, `UnknownBikeRaceNewRacer`, `UnknownProCircuitSkinned`) and the retail string literal `"Unknown"` (23 uses, not a placeholder) | Some old names are asserted absent by tests, or are stale bindings keys. `UnknownProCircuitSkinned` is an unused declaration. | Clean up the comments and stale keys. Deleting `UnknownProCircuitSkinned` needs its fixture pin moved. |
| 20 | 4 | Class or role not established (`UnknownLightEmitterTarget`, `UnknownTrackGameViewEntryTarget`, ~~`UnknownAxisSettle_4cb6e0`~~ (now `AddAccelerationWithoutReversal`, a name for its arithmetic; see "Encoded strings, radar statics and the axis helper"), `UnknownEventPlayerMessage`) | No constructor, vtable, binding or offset join fixes the class. A name would be a guess. | New retail evidence. |
| 11 | 2 | ~~`UnknownEcoQuadTreeObject`, `UnknownSoultreeQuadTreeObject`~~ | Polymorphic bases whose `??_R0` type descriptors are emitted in .data. | Resolved by merging, not renaming: both are now the real `QuadTreeObject` (QuadTreeObject.h), and EcoSystem.cpp emits retail's `.?AVQuadTreeObject@@` descriptor. |
| 2 | 1 | `UnknownEventGraphicsTest` | The RTTI name `GraphicsTest` collides with the real class that EventManager.cpp includes. | Delete the local view and use GraphicsTest.h (a declaration edit). |

The 1274 remaining `field_0x` uses fall into these groups
(work/naming/w28/leftF.txt and the Wave 27 left lists):

- **Padding arrays that span several members of the viewed class.** These are
  the podium, Quarry loader, DDSURFACEDESC2 colour-key and EventManager AI
  table pads. They need a split into members, which changes declarations.
- **Members that are only written.** Examples are Vehicle `field_0x4e8`
  (tier-3 candidate `scaledTurnRadius`), SoultreePhysicsBaseObjectCore
  `field_0x28` (candidate `inverseLoadMass`), CacheTexture `field_0x188`,
  Terrain `field_0xc94`/`field_0xc98` and QuadTree `field_0x58`. They stay by
  the write-only precedent, except where a write copies a named value.
- **Int/float union arms.** These are the Griddraw unlit colour arms and the
  UIEditBox, UIScrollBar and UIListBox arms. Wave 24 keeps alias arms as
  placeholders on purpose.
- **The tag ball `field_0x10a`.** The ball's class is not established.
- **Members inside SceneManagerNearMisses.cpp.** That file is deferred with
  the Scene loader.

Is another wave worth it? Probably not a general naming wave. Waves 25-28
took the placeholders that a view, a binding or a shared layout settles. What
is left is blocked by one of four things:

- **Concurrency.** The Scene loader group, about 200 uses, is ready for a
  small follow-up once Scene::ReadStaticModels is matched.
- **The static and global rule.** About 180 uses. These need a proof that also
  checks the layout and the resolved symbols, not a bigger rename.
- **Declaration edits.** The typedef aliases and the padding-array splits.
  This is layout work that needs fixture repins, not renaming.
- **Policy.** The destructor-slot convention and the union arms. One decision
  on each would clear them mechanically.

The rest has no new evidence and should wait for matching work to produce it.

## Wave 29: the Scene loader names

Wave 29 is the Scene loader follow-up that Wave 28 deferred while
Scene::ReadStaticModels `0x004ecd60` was being matched. That function is now
strict exact, so the names used in it and in the rest of the Scene readers
could be taken. Names only: no declaration, typedef or member was added,
removed or reordered, and every edited file keeps its line count and line
endings. No static, global or type of a static was renamed, and no type whose
RTTI descriptor is emitted.

Counts over `src` and `samples` (`git grep -ohE`, work/naming/w28/counts.py):

| Placeholder | Before (78e01ae0) | After |
| --- | --- | --- |
| `\bUnknownVirtualSlot[0-9]+` | 74 uses, 17 names | 74 uses, 17 names |
| placeholder methods (`UnknownVirtualSlotN`, `UnknownMethodN`, `Method_`, `Fn_`) | 85 uses | 85 uses |
| `\bUnknown[A-Za-z0-9_]*` | 573 uses, 86 names | 376 uses, 74 names |
| `\bfield_0x[0-9a-fA-F]+` | 1274 uses, 326 spellings | 1274 uses, 326 spellings |
| `field_0x` in samples/ only | 113 uses | 113 uses |

The 197 cleared uses are the whole Wave 28 "Scene loader" group
(work/naming/w28/remain.py now reports 0 for it). That group also counted the
two `int` forms of `UnknownFunction464e80` (StatsOverlay and
MorphBastardModifier), so they were named here too.

| Tier | Renames |
| --- | --- |
| 1 | 2 types: the two keyword records, named by the retail keys they hold |
| 2 | 7 types: the view of SoultreeObject and the emitter and physics views |
| 3 | 5 methods: the Scene report hooks on the shared empty bodies `0x004de580` and `0x00464e80`, and the two other per-class names of `0x00464e80` |

Method:

- The type renames and the `0x004de580` names (11 names,
  work/naming/w29/map.json) were applied tree-wide with work/naming/rename.py.
  The run skipped docs/NAMING.md, docs/NEAR_MISS_INDEX.md,
  docs/REBUILD_GAPS.md, docs/STATUS.md and
  config/decompilation_progress.json. It updated the `.bindings.json`
  mangled keys, the config/game_build.json link aliases (the four view
  constructors and the two `SceneSoultreeObjectView` methods),
  tools/run_calibration.py, the view tuple and alias keys of
  tests/test_scene_connections.py, tests/test_scene_callbacks.py
  and the scene_callbacks.cpp fixture.
- `UnknownFunction464e80` names three different methods, so each class was
  edited separately with count-checked substitutions (work/naming/sub.py,
  work/naming/w29/sub464.py and sub464b.py): Scene's `const char*` form in
  the Scene units and `?...@Scene@@` keys, then the StatsOverlay and
  MorphBastardModifier `int` forms.
- Two comments in SceneManager.h and one sentence in docs/SCENEMANAGER.md#scene-reader-callbacks
  were reworded to the new names without changing their line counts.
- None of the renamed names is used in the bodies the concurrent matching
  work edits (BikeRace `0x00419970`, BikeAI `0x0040e510`/`0x00415640`,
  EventManager `0x0045d480`, Tire `0x005135f0`, SoultreeMatrix `0x004fc050`,
  TextService `0x0050ba00`).

The four Scene report hooks are tier 3. `0x004de580` (`ret 0xc`) and
`0x00464e80` (`ret 4`) are shared empty bodies, so the name comes from the
Scene call sites alone: every reader passes (section, key, value read) to
`0x004de580`, with a "(Default)" key or a "NOT FOUND" value when the key is
missing, and passes the formatted error text, or "" between sections, to
`0x00464e80`. Scene::Load `0x004efb20` reads the "LogProgress" key
(`0x00573b3c`) and opens "scnmgr.log" (`0x00573b30`) into `logFile` when it
is set; these calls are what such a log would print. The retail bodies write
nothing, so the names say what the calls report, not what they do.

The `field_0x` pads of SceneManagerNearMisses.cpp stay. Each one spans
several members of the class it views, so naming it would split an array:

- the emitter views' `field_0x2c` (DustParticleEmitter +0x2c firstUpdate,
  +0x30 manager and the rest, ParticleEmitters.h);
- SceneCollisionObjectView `field_0x38` and `field_0x64` (CollisionObject.h
  members +0x38..+0x5c, and +0x64 ownerType..+0xb4).

A check of every old object (work/naming/w29/datasyms.py, rttisyms.py) found
that no data, RTTI, vtable or guard symbol name contains a renamed name.

Result: one proof from 78e01ae0 to the renamed tree covered every unit whose
closure reaches a changed file: 56 units. The map was the old→new decorated
spellings (`Old@` → `New@`, plus `UnknownFunction464e80@Scene@`,
`@StatsOverlay@` and `@MorphBastardModifier@`; 14 entries,
work/naming/w29/proofmap.json). The verdicts are in
work/naming/w29/report-final.txt:

| Verdict | Units |
| --- | --- |
| IDENTICAL | 47 |
| IDENTICAL-COMDAT-ORDER | 1 (Group6_BikeRaceCreate.cpp) |
| NAME-ONLY | 8 (SceneManagerNearMisses.cpp, SceneManager.cpp, SceneCallbacks.cpp, scene_callbacks.cpp, QuarryStuntEvent.cpp, StatsOverlayDefaults.cpp, MorphBastardModifierNearMisses.cpp, Group3_MorphBastard.cpp) |
| DIFF, compile failure | 0 |

SceneManagerNearMisses.cpp is NAME-ONLY, so Scene::ReadStaticModels keeps the
bytes that made it strict exact.

Negative controls (work/naming/w29/negcontrol.txt):

1. Three NAME-ONLY units were compared again without the map, and each gave
   DIFF:
   - SceneManagerNearMisses.cpp: the relocations of
     `?ReadStaticModels@Scene@@QAEHPAVLightManager@@HHHP6AXH@ZH@Z` differ.
   - SceneManager.cpp: the relocations of
     `?ReadVector@Scene@@QAEHPAUVector3@@PBD11HPAVParameterBlock@@@Z` differ.
   - StatsOverlayDefaults.cpp: `?UnknownFunction464e80@StatsOverlay@@QAEXH@Z`
     exists only in the old object.
2. One edit was made in the new tree only. The "Sphere" ObjectShape value in
   ReadStaticModels was changed from 1 to 2. The proof gave DIFF in the
   `.text` bytes of `?ReadStaticModels@Scene@@...`.

Pins: the eight NAME-ONLY units change their decorated names, so their
whole-object digests change. Three of them are pinned:

- SceneManager.cpp (relocations 1273, sections 272);
- QuarryStuntEvent.cpp (393, 86);
- SceneManagerNearMisses.cpp (484, 96).

They are pinned 10 times across six fixtures, and those pins made six
modules fail:

- eco_light_objects.json
- race_detail_objects.json
- scene_motion_objects.json
- soultree_attachment_emitters_objects.json
- soultree_position_objects.json
- texture_history_timer_objects.json

work/naming/w22/repin_all.py (work/naming/repin.py) swapped each digest only
after checking that the unit is NAME-ONLY in report-final.txt and that its
relocation and section counts were unchanged. The log is
work/naming/w29/repin.log. Pinned digests:

| Unit | Old | New | Fixtures |
| --- | --- | --- | --- |
| SceneManager.cpp | `b3cd7b3bcecb` | `07aefc358850` | eco_light, texture_history_timer |
| SceneManager.cpp | `cffb89f0c58c` | `d71f442dee04` | scene_motion |
| SceneManager.cpp | `3ba831ee951d` | `f4f2d6e5e6ca` | soultree_position |
| QuarryStuntEvent.cpp | `1395805734a3` | `6978c516b78e` | eco_light, race_detail |
| SceneManagerNearMisses.cpp | `93b93afe7d7a` | `52b885be7378` | eco_light, soultree_attachment_emitters |
| SceneManagerNearMisses.cpp | `7e53a949b61b` | `17b3b60a914b` | scene_motion |
| SceneManagerNearMisses.cpp | `dc538fc9481f` | `26d0bddc6e68` | soultree_position |

The different digests of one unit come from different compile profiles.

Tests: work/naming/w29/pick_tests.py and pinmods.py selected 79 modules,
including:

- test_scene_connections;
- test_scene_callbacks;
- test_stats_overlay_default;
- the six repinned modules.

All of them pass after the repin except one: the
vehicle_simulate_frame case of test_emu_diff. That case fails in a worktree
before and after this wave.
tools/static_check.py passes.

### Types

| Old | New | Tier | Evidence |
| --- | --- | --- | --- |
| `UnknownSceneShapeKeyword` | `SceneObjectShapeKeyword` | 1 | The 0x24-byte {name, value} record of ReadStaticModels' shape table, {"Box", 0} and {"Sphere", 1}, looked up with the model's "ObjectShape" string (`0x005734f0`) |
| `UnknownSceneEmitterKeyword` | `SceneEmitterTypeKeyword` | 1 | The 0x1c-byte record of the "EmitterType%d" table (`0x005734a8`): "DustEmitter", "DirtChunkEmitter", "DirtSprayEmitter", "ExhaustEmitter"; the default case prints "Unknown EmitterType (%s) for [%s]." (`0x00573418`) |
| `UnknownSceneLodObject` | `SceneSoultreeObjectView` | 2 | Its methods SetAxesPtr `0x004fbd70` and SetPosition `0x004fc660` are SoultreeObject methods; config/game_build.json aliases both to `SoultreeObject`. The objects behind it (character +0x1a0, CarProcedural +0x34 carModel) are D3DIMSoultreeObjects, whose primary base is SoultreeObject at +0 (RTTI). Ready since Wave 28. Merged into `D3DIMSoultreeObject`: SceneManager.h types the character and car model nodes as `D3DIMSoultreeObject*`, and the aliases are gone. |
| `UnknownScenePhysicsObject` | `SceneSoultreePhysicsObjectView` | 2 | Constructor `0x005037c0` is bound as `SoultreePhysicsObject` (SoulTreePhysics.bindings.json) and aliased to it in config/game_build.json; slot 40 LoadPhysicsModel `0x00503970`; bases SoultreePhysicsBaseObject (+0) and D3DIMSoultreeObject (+0x21c), as RTTI gives them Merged into `SoultreePhysicsObject` (src/krusty2). |
| `UnknownScenePhysicsBody` | `SceneSoultreePhysicsBaseObjectView` | 2 | The +0 base of that view: RTTI SoultreePhysicsObject : SoultreePhysicsBaseObject (+0), D3DIMSoultreeObject (mdisp 540 = 0x21c, the view's extent); its 41 slots end with slot 37 AddAttachment and slot 40, the SoultreePhysicsObject primary vtable `0x00557f54` Merged into `SoultreePhysicsObject`'s `SoultreePhysicsBaseObject` base. |
| `UnknownSceneDustEmitter` | `SceneDustParticleEmitterView` | 2 | Constructor `0x004b8a00` is DustParticleEmitter's (RTTI, vtable `0x00555ab8`, Bike.bindings.json) and the game_build alias target; created for "DustEmitter" Merged into `DustParticleEmitter` (ParticleEmitters.h); ReadStaticModels constructs it directly. |
| `UnknownSceneChunkEmitter` | `SceneDirtChunkParticleEmitterView` | 2 | Constructor `0x004b8df0` is DirtChunkParticleEmitter's (vtable `0x00555b34`); created for "DirtChunkEmitter" Merged into `DirtChunkParticleEmitter` (ParticleEmitters.h); ReadStaticModels constructs it directly. |
| `UnknownSceneSprayEmitter` | `SceneDirtSprayParticleEmitterView` | 2 | Constructor `0x004b9310` is DirtSprayParticleEmitter's (vtable `0x00555ba8`); created for "DirtSprayEmitter" Merged into `DirtSprayParticleEmitter` (ParticleEmitters.h); ReadStaticModels constructs it directly. |
| `UnknownSceneParticleEmitter` | `SceneParticleEmitterView` | 2 | The view-only base of the three emitter views: slot 27 Create, which all three call (`0x004ba040`, one ICF-folded body). Retail has no ParticleEmitter class (each RTTI chain is Emitter : GameObject : BaseObject); the name describes the view, not a retail base. Retired with the three emitter views; the real emitters each declare slot 27 `Create`. |

### Methods

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| Scene | `UnknownFunction4de580` (4 overloads) | `LogParameter` | 3 | Shared empty `ret 0xc` body `0x004de580`; the Scene readers pass (47 calls in the ten readers test_scene_callbacks checks) (section, key, value read) in string, float, int and Vector3* forms (docs/SCENEMANAGER.md#scene-reader-callbacks); see the paragraph above for "LogProgress" |
| Scene | `UnknownFolded4de580` | `LogDefaultParameter` | 3 | The same empty body under a second declaration; its two calls in ReadEnvironment `0x004ebfc0` pass the literal defaults "dirtpart.tga" and "graynoise.tga" when ParticleTextureMapName or DetailTextureMapName is missing |
| Scene | `UnknownFunction464e80` | `LogMessage` | 3 | Shared empty `ret 4` body `0x00464e80`; the Scene readers (25 calls in those ten) pass the formatted error or notice text ("Cannot find data for [%s] in %s.", "Scene:  No AuralScape, ...") or "" after a section |
| StatsOverlay | `UnknownFunction464e80` | `SetCueIndex` | 3 | The same empty body; its only caller, BaseQuarryEvent::Tick (`0x004de4a3`), passes visualCue->NextCueIndex() right after storing it in radarOverlay->cueIndex |
| MorphBastardModifier | `UnknownFunction464e80` | `OnChannelsUpdated` | 3 | The same empty body; ModifyMesh (`0x004a4ce9`) calls it with the object index i right after UpdateChannels(&morphObjects[i]) |

### What remains

The Wave 28 table still holds for the other groups (376 uses, 74 names, by
work/naming/w28/remain.py):

| Uses | Names | Group |
| --- | --- | --- |
| 177 | 25 | types of statics or globals and their accessors (`UnknownSceneKeyword` among them: `s_lightTypes` is a static array of it) |
| 87 | 30 | `UnknownVirtualSlotN` and `UnknownMethodN` |
| 46 | 7 | typedef aliases of named classes |
| 33 | 5 | retired or comment-only names and the retail string "Unknown" |
| 20 | 4 | class or role not established |
| 11 | 2 | types whose RTTI descriptor is emitted |
| 2 | 1 | `UnknownEventGraphicsTest` |

The Scene loader group is closed. The SceneManagerNearMisses.cpp pads and the
other multi-member pads need a declaration split, not a rename.

## Wave 30: members and parameters named by their readers

Wave 30 names the remaining `field_0x` members and placeholder parameters
wherever a reader, a named parameter, an SDK position or another view of the
same class decides the role. Names only: no declaration was added, removed or
reordered, and every edited file keeps its line count and line endings. No
static, global, type of a static, or type with an emitted RTTI descriptor was
renamed. Four read-only research passes (UI and sound; render and terrain;
vehicle, physics and collision; game, events and views) proposed names with
evidence. Each one was checked before it was applied. The proposals, the
left-over lists and the scripts are in work/naming/w30/:

- proposalA-D.json and leftA-D.txt;
- accepted*.json, apply.py and comments*.py;
- prove.sh and negcontrol.sh.

Counts over `src` and `samples` (`git grep -ohE`, work/naming/w28/counts.py):

| Placeholder | Before (38d2a74e) | After |
| --- | --- | --- |
| `\bUnknownVirtualSlot[0-9]+` | 74 uses, 17 names | 74 uses, 17 names |
| placeholder methods | 85 uses | 85 uses |
| `\bUnknown[A-Za-z0-9_]*` | 376 uses, 74 names | 376 uses, 74 names |
| `\bfield_0x[0-9a-fA-F]+` | 1274 uses, 326 spellings | 1214 uses, 322 spellings |
| `field_0x` in samples/ only | 113 uses | 112 uses |

The spelling count drops by only 4 because most renamed spellings (`field_0x00`,
`field_0x10`, `field_0x14` and so on) remain in unrelated structs.

| Tier | Members | Parameters |
| --- | --- | --- |
| 2 | 23 | 31 |
| 3 | 9 | 0 |
| Total | 32 | 31 |

The 63 renames edit 170 lines. Most of the 31 parameter renames are virtual
overrides that take the name of their base declaration, or view declarations
that take the name of the canonical declaration of the same retail function.

That is well short of the 100 the wave aimed at. The four passes looked at
every code use of a `field_0x` member (306 lines) and at the scalar members
that retail reads. What is left is mostly:

- constructor-only or lifecycle-only stores;
- members written but never read;
- union arms kept by policy;
- multi-member pads, which need a declaration split.

None of these was named to raise the count. The left-over lists give the
reason for each one.

Method:

- Each accepted name was applied with a line-targeted word substitution
  (work/naming/w30/apply.py). Every listed line must hold the old spelling,
  and the line endings are kept at the byte level.
- Comments that name the member were reworded in the same line
  (comments0.py, commentsA.py, commentsB.py, commentsD.py, work/naming/sub.py).
- The single-letter parameters (`a`, `b`) were applied only on their own
  declaration and code lines. Comment lines were edited by hand.
- An exact-size view pad that names one member of the viewed class keeps its
  byte-array type and gets a "(bytes kept)" comment (the Wave 27 rule).
- Every new name was checked against the parameters, locals, members and
  globals visible at each use.
- No renamed member or local is used in the bodies the concurrent matching
  work edits:
  - DlgProcs `0x0044fae0`;
  - ProCircuitProcs `0x004d72c0`, `0x004d8fc0`, `0x004d9860`;
  - SelectGamePicProcs `0x004f8820`;
  - SceneManager `0x004edfe0`;
  - MorphBastardModifier `0x004a33b0`.

  Three view declarations in SelectGamePicProcs.h and ProCircuitProcs.h were
  renamed. Their pads have no code use.
- One `targets.json` note (Vehicle::DeflectVelocity) spelled `field_0x4e8`
  and now says `scaledTurnRadius`. No test or fixture spells a renamed
  member or parameter.

### Decisions requested by the brief

- Vehicle `field_0x4e8` -> `scaledTurnRadius` (tier 3). DeflectVelocity
  (`0x005281cf`) is the only writer apart from the constructor, which stores
  0 at `0x0052556a`. It stores GetTurnRadius(point, dir) * d there, then
  reads the member back for the abs test and into k. Nothing else reads +0x4e8
  on a Vehicle. The name describes the stored value. Its purpose beyond
  DeflectVelocity is not shown, hence tier 3.
- SoultreePhysicsBaseObjectCore `field_0x28` -> `inverseLoadMass` (tier 3).
  Bike::LoadBike stores 32.2f / loadWeight there (or 1.0f when loadWeight is
  0), right after riderMass = loadWeight * 0.0310559f, so the value is
  1 / riderMass. The constructors store 1.0f. It is the load-weight
  counterpart of invMass (+0x24 = 1 / bodyMass, UpdateMass `0x005008d0`).
  The member is write-only, but the value is derived from the named
  loadWeight, which is the Overlay `pixelFormat` rule. Hence tier 3.
- VideoCard `field_0x14[16]` -> `textureKindCost` (tier 3). Its only reader is
  the texture memory report in TextureMapManager (`0x005116ce`,
  `mov ecx,[eax+ebx*4+0x14]`). The report indexes it with the texture kind:
  bits 6/4/2 for the size, bit 0 for mips and bit 3 for 8-bit. It adds the
  value to `cost`. No writer outside the constructor was found. The indexed
  store at `0x004c9703` writes a 36-byte record of a PCVideoCard list, not
  this member.

### Proof

One proof from 38d2a74e to the renamed tree (work/naming/w30/prove.sh all)
covered every unit whose closure reaches a changed file: 471 units. A member,
parameter or local name is not part of any decorated name, so the map is
empty (work/naming/w30/map.json is `{}`).

| Verdict | Units |
| --- | --- |
| IDENTICAL | 458 |
| IDENTICAL-COMDAT-ORDER | 13 |
| NAME-ONLY / NAME-ONLY-LABELS | 0 |
| DIFF | 0 |

The 13 IDENTICAL-COMDAT-ORDER units are:

- BikeRaceNearMisses.cpp, DlgProcsNearMisses.cpp,
  ProCircuitProcsNearMisses.cpp and SelectGamePicProcsNearMisses.cpp;
- Group4_DlgMain.cpp, Group4_DlgPCBunny.cpp and Group5_PCBailoutDlg.cpp;
- VisibilityQuadTree.cpp;
- dlgprocs.cpp, krustyui.cpp, OptionProcs.cpp, ProCircuitProcs.cpp and
  SelectGamePicProcs.cpp.

tests/fixtures/bvh_vector_compare.cpp includes a header that its test writes,
so it does not compile on its own in either tree. It was compiled in both
trees with the same stub `bvh_vector_patches.h`, as in Wave 26
(work/naming/w30/bvhstub.sh), and it is IDENTICAL. It is counted among the
458 above.

Negative control (work/naming/w30/negcontrol.sh, negmutate.py): two wrong
edits were made in the new tree only.

- In Vehicle::DeflectVelocity, `scaledTurnRadius = ...` became
  `float scaledTurnRadius = ...`. A local now shadows the renamed member,
  which is what a name collision would do.
- In Bike::LoadBike, the inverseLoadMass store became 32.0f / loadWeight
  instead of 32.2f / loadWeight.

Both units gave DIFF, in the `.text` bytes of
`?DeflectVelocity@Vehicle@@UAEMPAUVec3@@0MM@Z` and of `?LoadBike@Bike@@...`.

Pins: no unit is NAME-ONLY and no object digest changed, so nothing was
repinned (work/naming/w30/pinmods.py: 0 changed digests).

Tests: work/naming/w30/pick_tests.py selected 131 modules. It matches the
changed files' basenames and the renamed spellings. All 131 pass
(work/naming/w30/tests-picked.log). tools/static_check.py passes.

### Members

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| BikeRaceBikeRecord | `field_0x04` | `displayName` | 2 | Both views read the same retail array g_TrackGame->ui->bikes (bikerace.cpp:668 vs dlgprocs.cpp:1419); KrustyUIBikeRecord (SelectGamePicProcs.h:74) names +0x04 `char displayName[0x44]` ("BikeName_%02d") and agrees at +0x00 manufacturer, +0x8c engineSize, +0x90 fourStroke; the pad is exactly 0x44 bytes. Both records name +0x48 `texture` ("BikeTexture_%02d"). Keep `unsigned char[0x48 - 0x04]`; comment `// +0x04 KrustyUI "BikeName_%02d" (bytes kept)`. No code uses. |
| CollisionMeshBody | `field_0x00` | `sceneNode` | 3 | Third view of the type-2 mesh payload. Its +0x04 boxTree and +0x08 bodyTransform agree with CollisionMeshShapeBlock. The +0 role is set by the SyncTransformFromNode reader at 0x00435f75 (GetMatrixIn 0x004fca80 on it). No code use spells it; it is the declaration only. The type stays void*. |
| CollisionMeshShapeBlock | `field_0x00` | `sceneNode` | 3 | The only retail reader is SyncTransformFromNode 0x00435f10 case 2 (shapeType 2 = mesh): `mov ecx,[shape]` at 0x00435f75, then it calls SoultreeObject::GetMatrixIn 0x004fca80 with that value as `this`. The hull payload's +4 and the model payload's +0x10, read the same way in cases 0 and 1, are already named `sceneNode` (CollisionHullShape, CollisionModelShape). MeshNodeView in the same file names this offset `node`. SetMeshShape 0x00432ab0 stores 0 (0x00432ae2), and I found no other writer: one reader, so this is close to tier 3. |
| CollisionMeshShapeData | `field_0x00` | `sceneNode` | 3 | Another view of the same type-2 mesh payload. Its +0x04 boxTree agrees with CollisionMeshShapeBlock and CollisionMeshBody. Same evidence as CollisionMeshShapeBlock::field_0x00: GetMatrixIn 0x004fca80 is called on [shape+0] in SyncTransformFromNode 0x00435f75. Only the declaration spells it. |
| CollisionVegetation | `field_0x0e` | `cellY` | 2 | CollisionVegetation is 0x00438e70's view of a Vegetation. Vegetation's base UnknownEcoQuadTreeObject is 0xc bytes, followed by EcoQuantizedPosition quantizedPosition {x, y, z} at +0x0c/+0x0e/+0x10 (Vegetation.h:41, EcoCoordinates.h). This view already names +0x0c cellX and +0x10 cellZ, which both agree with x and z (both are scaled by the EcoSystem cell size at CollisionObject.cpp:2197-2198). So +0x0e is quantizedPosition.y, read as y in Group4_EcoSystem.cpp:290/745. The name follows the view's cellX/cellZ pattern. Declaration only. |
| Cube | `field_0x10` | `headerFlags` | 2 | Cube::LoadTexture 0x0043d460 reads it (0x0043d5f9 `test byte ptr [esi+0x10],2`), and bit 1 gates SkipToSector(textureStream, alignmentBase). That is the same header-flag bit that Load 0x0043d230 tests (0x0043d3ae) before the same SkipToSector. The member sits in the file-header slot between fileFormat (+0xc) and field_0x12. Retail Load reads the flags into a stack local (0x0043d26a lea [esp+0x20]), so the member keeps Reset's 0 (0x0043d110). The obvious name `flags` would clash with Load's local `flags`. |
| EcoLightEmitterView | `field_0x64` | `lightPosition` | 2 | The view is the LightEmitter LightManager::FindLightOfType 0x004a0190 returns in EcoSystem::LightingChanged 0x0045a9a0 (EcoSystem.cpp:1556/1566/1568). It agrees with LightEmitter at +0x54 colour[4] (= ambientRGBA float[4]) and +0x70 direction (= lightDirection Vector3); LightEmitter +0x64 is `Vector3 lightPosition`, exactly 12 bytes (0x64..0x70). Keep the array; comment `// +0x64 LightEmitter lightPosition (bytes kept)`. No code uses; `lightPosition` elsewhere is LightEmitter's own member and locals in D3DIMSoulTree draw code, none in EcoSystem.h/.cpp. |
| EventKrustyBikeView | `field_0x5c8` | `loadInfo` | 2 | Exact 24-byte pad = Bike +0x5c8 `BikeA5C8 loadInfo` (BikeCore.h; sizeof BikeA5C8 = 24, the loader's info block copied by Bike::LoadBike 0x005498b0 path). The view is the racer KrustyBike and agrees with Bike/KrustyBike at riderCharacter +0x5c4, racerName +0x5e0 (= riderName[16]), frontWheel +0x5f0, outOfRace +0x4a0, vehicleModel +0x3bc and further offsets (viewmatch agree=47). Keep `unsigned char[0x5e0 - 0x5c8]`; comment `// +0x5c8 Bike loadInfo (BikeA5C8) (bytes kept)`. No code uses. |
| GridBaseCell | `field_0x7_b0` | `flipDiagonal` | 3 | Retail reads it only in DrawableGridNode::EmitLeafEdgeFan 0x0047fe70 (0x0047ff82, 0x00480122 `test byte ptr [cell*8+7],1`). There the bit (or 1 - bit for the opposite neighbour cell), combined with vertexFlags & 0x80, decides whether the fan's third vertex shifts to the diagonal corner. So it selects which way the cell's split diagonal runs. Tier 3: one function. Terrain::QueryGround uses a checkerboard instead, so collision code does not confirm the bit. |
| GridBlockRecord | `field_0x08` | `ageEntry` | 2 | Grid1.h's Grid1BlockTexture is the same 0x2c-byte record at GridNodeExtra::blockRecords and names +0x08 `AgeEntry ageEntry` (0x14 bytes, matching the +0x08..+0x1c pad). It is registered with textureAgeManager in Grid1.cpp:173 and cleared at Grid1.cpp:72. The views agree on texture +0x04, mappingScale/OffsetU/OffsetV +0x1c..+0x24 and detail +0x28. |
| GridNodeExtra | `field_0x14` | `ageEntry` | 2 | Grid1.h's Grid1NodeExtra, a view of the same DrawableGridNode+0x3c block, names +0x14 `AgeEntry ageEntry` (0x14 bytes = exactly the +0x14..+0x28 pad). That view registers the entry with textureAgeManager (Grid1.cpp:256), marks it used (Grid1.cpp:347) and reads its size field (retail 0x0047d325 [extra+0x24]). The views agree on byteCount, data, texture, textureReference, builtTexture, mappingScale/OffsetU/OffsetV, detail and blocks. Keep the type; only the identifier changes. Same name as the precedent at Terrain.h:125. |
| GridNodeExtra | `field_0x3c` | `textureFlags` | 2 | The Grid1NodeExtra view of the same block names +0x3c `int textureFlags`. Bit 0x10000 means the node texture is built and bit n means block n is built. Retail 0x0047caa0 reads and writes it, as do Grid1.cpp:60/71 and Grid1.cpp:143/162/171/254. The alignment checks out against the other named offsets (see ageEntry above). |
| Group1ParticleCamera | `field_0x194` | `roll` | 2 | Cast directly from Camera*; agrees with Camera at screenMatrix +0xec, eyePosition +0x170, viewDirection +0x17c, upDirection +0x188, focalLength +0x198, nearPlane +0x1bc, farPlane +0x1c0, targetWidth +0x1c4, targetHeight +0x1c8. Camera +0x194 is `roll` (Camera.h:96). No code uses; no `roll` identifier in the file. |
| GuiControlView | `field_0x15c` | `italic` | 2 | Exact-size (4-byte) view pad of UIControl +0x15c `italic` (GameUi.h:305); GuiControlView agrees with UIControl at controlType 0x5c, ownerDialog 0xb8, ownerGui 0xbc, toolTipText 0xf0, fontFace 0x130, bold 0x158 and fontHeight 0x160 (bytes kept, W27/W28 precedent). No code uses. |
| HullNodeView | `field_0x00` | `swept` | 2 | HullNodeView is SyncTransformFromNode's (0x00435f10) view of the type-0 hull payload. It reads only +4 (`node`, 0x00435f2f). The other views of the same payload, CollisionHullShape (CollisionObject.h:27-28) and CollisionHullBody (CollisionShapeTests.h:32-33), name +0x00 `swept` and +0x04 `sceneNode`, and their +4 agrees with this view's node. SetHullShape 0x00432720 stores its `swept` argument there, and HullVsHull 0x00436720 branches on it. |
| KbEffectParams | `field_0x0` | `angle` | 2 | This is the direction array for joystick slot 7, SetConstantForce (PCInputDeviceType.cpp:641). It forwards to SetDirection 0x004c3db0, which copies direction[0..1] into the DIEFFECT rglDirection with cAxes 2 and dwFlags 0x22 (DIEFF_OBJECTOFFSETS\|DIEFF_POLAR). By SDK position, element 0 of a polar direction is the angle in hundredths of a degree. KrustyBike::UpdateForceFeedback passes 0x4650 = 18000 = 180 degrees (KrustyBike.cpp). It is used only through the brace initializer, so it is the declaration only. |
| KrustyUI | `field_0x480` | `riderPosition` | 2 | One Vector3 (12 bytes, not a multi-member pad): BuildGarageScene 0x00498cf0 stores kVec3Zero with y += 0.1 there (0x00498ede..0x00498f08) and passes &this+0x480 (0x004995c9 lea [ebp+0x480]) to the "UIRider.mcf" rider model's SoultreeObject::SetPosition(const Vector3* position) 0x004fc660; krustyui.cpp's own comment and the KRUSTYUI_RIDER_POSITION macro already call it the rider's position. |
| MovingPart (Suspension.h) | `field_0x00` | `matrix` | 2 | Second declaration of the same MovingPart (sceneNode +0x40, ownerRef +0x44 agree with MovingPart.h); +0x00 is MovingPart.h `Matrix4 matrix` filled by ctor 0x004a23a0 through GetLocalMatrix 0x004fca60 and read back by the shock path (Group3_KrustyBikeAISupport.cpp:182 SetLocalMatrix). Keep `char[0x40]`; same comment. No code uses; no `matrix` identifier in Suspension.h/.cpp. |
| MovingPart (Tire.h) | `field_0x00` | `matrix` | 2 | Same retail class as the canonical src/krusty2/MovingPart.h, which names +0x00 `Matrix4 matrix` (the node's local matrix): ctor 0x004a23a0 calls node->GetLocalMatrix(&matrix) (SoultreeObject::GetLocalMatrix 0x004fca60) into +0x00; agrees at +0x40 sceneNode and +0x44 ownerRef. The matrix has a reader: Group3_KrustyBikeAISupport.cpp:182 G3ShockView passes its MovingPart localMatrix to sceneNode->SetLocalMatrix. Keep `char[0x40]`; comment `// +0x00 the node's local matrix at construction (MovingPart.h matrix) (bytes kept)`. Tire.cpp's hinge setup passes it to SetLocalMatrix (`hinge->matrix`). |
| Particle | `field_0x24` | `screenRect` | 2 | ParticleManager Render slot 14 0x004bac60 stores the projected sprite's top/bottom/left/right floats at +0x24/+0x28/+0x2c/+0x30 (0x004bae2f, 0x004bae4f, 0x004badfa, 0x004bae19) and reads them back for clipping, all through the one 16-byte Group1ParticleRect {top,bottom,left,right} view (Group1_ParticleRender.cpp:100/136). It is a single rect, not a multi-member pad. No local or member named screenRect exists in the particle files; the hits for that name are TestBox parameters in the visibility/shadow code. |
| ProCircuitRacerResultView | `field_0x40` | `name` | 2 | The view is cast from EventManager results, which are RacerResult (ProCircuitProcs.cpp:1150 reads them as RacerResult; dlgprocs.cpp:1737 reads `name`). It agrees with RacerResult at +0x00 racer (= playerId), +0x04 position, +0x28 points, +0x34/0x38/0x3c repairs/medical/stunts (= repairDamage/injuryDamage/stuntEarnings); RacerResult +0x40 is `char name[16]`, identical type and size. No code uses, so the locked ProCircuitProcs bodies (0x004d72c0/0x004d8fc0/0x004d9860) are untouched. Comment `// +0x40: the racer's name (RacerResult name)`. |
| RacerD3DIMSoultreeObjectView | `field_0x278` | `lowestLod` | 2 | Exact 4-byte pad = D3DIMSoultreeObject +0x278 `int lowestLod` (D3DIMSoulTree.h:176). D3DIMSoultreeObject::SetLowestLod 0x00444d40 writes [ecx+0x278] (0x00444d57) and SetLod 0x00444d00 clamps the requested level from below with it. The view agrees at +0x274 detailLevelCount (= lodCount), +0x27c currentDetailLevel (= currentLod), +0x280 detailDistances (= autoLodDistances), +0x28c levelGroups (= lodTable). Keep the array type; comment `// +0x278 D3DIMSoultreeObject lowestLod (bytes kept)`. No code uses. |
| SelectGameD3DIMSoultreeCharacterView | `field_0x008` | `sltFile` | 2 | The models are `new D3DIMSoultreeCharacter(0)` (krustyui.cpp:347). The view agrees with D3DIMSoultreeCharacter at +0x0c motionFinished (= motionStopped), +0x1a0 plateTexture (= modelNode, cast to D3DIMSoultreeObject* in dlgprocs.cpp:1450/1558/1566, SelectGamePicProcs.cpp:2171/2487/2495) and the vfptr/vbptr-to-virtual-GameObject layout. D3DIMSoultreeCharacter.h:88 names +0x008 `ParameterBlock* sltFile` (LoadCharacter 0x00445680 creates it, D3DIMSoultreeMotnctrl.cpp:122). Keep the array; comment `// +0x08 D3DIMSoultreeCharacter sltFile (bytes kept)`. No code uses. |
| SelectGameRaceSettingsView | `field_0x08` | `series` | 2 | The view covered &g_TrackGame->mode.raceSettings, which dlgprocs.cpp:879/1149 and SelectGamePicProcs.cpp:1588/1663/1845 read through a `RaceSettings*`; RaceSettings.h names +0x08 `series` (TrackGame+0x2d78, also the `series : 3` bitfield of LobbySettingsMessage at SelectGamePicProcs.h:111). The view agrees at 15 offsets (raceMode, eventType, races, treeCollision, laps, opponents, multiplayerAiRacerCount, gateSeed, trackNumber, trackName, minutes, tagBall, stuntMode, ...). Keep the array; comment `// +0x08: series (+0x2d78) (bytes kept)`. No `settings->field_0x08` use exists, so the locked SelectGamePicProcs 0x004f8820 body is untouched (declaration only). |
| SoultreeObject (D3DIMSoulTree.h view) | `field_0x148` | `prevSibling` | 2 | The canonical src/krusty2/SoultreeObject.h:273 names +0x148 `SoultreeObject* prevSibling`, which AppendSibling and RemoveChild link (soultree.cpp:817-847). This view agrees on firstChild +0x140, nextSibling +0x144, hidden +0x14c, boundsFound/localBounds* +0x150..+0x164 and parameterBlock +0x1a0. The 4-byte pad covers exactly one pointer. |
| SoultreePhysicsBaseObjectCore | `field_0x28` | `inverseLoadMass` | 3 | Bike::SetLoadWeight-path (Bike.cpp) stores 32.2f / loadWeight (1 / riderMass, riderMass = loadWeight * 0.0310559 = loadWeight / 32.2), else 1.0f; ctors store 1.0f; write-only, value derived from the named loadWeight, beside invMass (+0x24 = 1 / bodyMass) |
| StartObjectColliderBase | `field_0x08` | `objectTypeId` | 2 | StartObjectCollider is StartObjectCharacterView +0x210 collisionObject, which krusty2 CollisionCharacter.h:24 types `CollisionObject*` (0xb8 bytes): QuadTreeObject at +0 and GameObject at +0xc, the same split as StartObjectCollider (StartObjectColliderBase, GameObject at +0xc). QuadTreeObject +0x08 is `objectTypeId` (QuadTreeObject.h:19; ctor 0x00431e70 stores TypeRegistry::FindTypeId, 0x00438e70 compares [obj+8]); the int covers that char plus padding up to the GameObject base, as BikeQuadTreeHead (Bike.cpp) and CarProceduralNode already name it (pairmatch agree=13, conflict=0). No code uses. field_0x04 stays (spans queryStamp + sortKey). Merged into `CollisionObject` (QuadTreeObject at +0). |
| Terrain | `field_0x84` | `runMeshChecks` | 3 | It has one reader, Terrain::PrepareGeometry (0x0050789e). When nonzero, it gates GridRoot()->TestDroppableVertices() 0x00481580 and CountEdgeDifferences() 0x004813e0, a per-frame mesh consistency pass whose results nothing reads. The constructor (0x0050587b) is the only writer and stores 0, so the checks are off in retail. Wave 27 (leftB2) missed this reader. The name rests on that single gate; tier 3 is also defensible. |
| TrackGameTagBallView (now TagBall) | `field_0x10a` | `asleep` | 2 | The tag ball is a SoultreePhysicsBaseObject: retail reads its +0x128 collisionObject at 0x0048dae6, and its SoultreeObject subobject sits at +0x21c, where the base's own part ends. SoultreePhysicsBaseObjectCore.h:147 names +0x10a `asleep`: UpdateRestState 0x00502c40 sets it, and GameObject slot 10 (0x005036f0) skips the update while it is set. SetFollowedRacer 0x004a9e80 clears it to wake the ball. The canonical body of the same function (src/krusty2/MPFollow.cpp) spells it `ball->asleep = 0`. The declaration comment can say: 'SoultreePhysicsBaseObject asleep; SetFollowedRacer 0x004a9e80 clears it (wakes the ball)'. |
| Vehicle | `field_0x4e8` | `scaledTurnRadius` | 3 | DeflectVelocity 0x005281cf stores GetTurnRadius(point, dir) * d there and reads it back for the abs test; ctor 0x0052556a stores 0; no other reader |
| VideoCard | `field_0x14` | `textureKindCost` | 3 | Only reader TextureMapManager 0x00511580 (0x005116ce mov ecx,[eax+ebx*4+0x14]) indexes it with the texture kind (size bits 6/4/2, mip bit 0, 8-bit bit 3) and sums it into the texture cost; no writer found outside the ctor |
| VisualCueKrustyBikeView | `field_0x08` | `sceneNode` | 3 | The objects are the racers BikeRace::NextBike 0x004204e0 returns (VisualCue CollectRacers 0x0048af20), i.e. KrustyBike: vfptr +0, vbptr +4 to virtual GameObject (isEnabled read through it), position Vector3 +0x0c = SoultreePhysicsBaseObject position. SoultreePhysicsBaseObjectCore.h:109 names +0x08 `SoultreeObject* sceneNode`. Only one named data offset (+0x0c) agrees directly; the rest is the shared vfptr/vbptr layout. No code uses. |

### Parameters

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| BackgroundImage::GetDc | `a` | `more` | 2 | 0x004049d0 stores 0 then 1 when it returns the copy surface / a further dirty region (samples/render/BackgroundImageNearMisses.cpp:36/43/70) so the caller draws again; UIDialog::BeginControlDraw forwards its `more` out-parameter here. Near miss 108/606; param rename is codegen-neutral. |
| GameObject::OnChar / PCGame::OnChar / BikeRace::OnChar | `value` | `character` | 2 | Same virtual slot as UIControl::OnChar (character, below): GameObject 0x00469c00 passes it to each child's OnChar, PCGame 0x004c0340 to the root object's, BikeRace 0x0041f590 to ChatOverlay::HandleChatKey |
| GameObject::OnKeyDown / PCGame::OnKeyDown | `value` | `key` | 2 | Same virtual slot as UIControl::OnKeyDown (key): GameObject 0x00469c40 passes it to each child's OnKeyDown, PCGame 0x004c0370 to the root object's |
| KrustyUI::Create | `value` | `showIntro` | 2 | Declaration only: the exact definition 0x004988a0 (krustyui.cpp:151) already names the parameter showIntro and opens Intro1Dlg only when it is set (krustyui.cpp:222). |
| KrustyUID3DIMSoultreeCharacterView::AdvanceMotion | `a` | `mirror` | 2 | View declaration of Character::AdvanceMotion 0x004a6bb0, canonically (float dt, int mirror, const int* rowMask) in D3DIMSoultreeCharacter.h:83 / Motnctrl.cpp:540. Declaration only. |
| KrustyUID3DIMSoultreeCharacterView::AdvanceMotion | `b` | `mask` | 2 | Same as `mirror`: third parameter of 0x004a6bb0, `rowMask` in D3DIMSoultreeCharacter.h:83. Declaration only. |
| KrustyUID3DIMSoultreeCharacterView::LoadCharacter | `a` | `useOptions` | 2 | View declaration of D3DIMSoultreeCharacter slot 11 0x00445680, canonically (int context, const char* path, const SoultreeLoadDesc* desc, int loadInfo, int useOptions, int unused) (D3DIMSoultreeCharacter.h:140; useOptions is forwarded to LoadModel's useOptions). Declaration only. |
| KrustyUID3DIMSoultreeCharacterView::LoadCharacter | `b` | `unused` | 2 | Sixth parameter of 0x00445680, `unused` in the canonical D3DIMSoultreeCharacter.h:140 declaration. Declaration only; no `unused` identifier in krustyui.cpp code. |
| KrustyUISoultreeObjectView::SetAxes | `a` | `zx` | 2 | View declaration of SoultreeObject::SetAxes 0x004fbd10 (?SetAxes@SoultreeObject@@QAEXMMMMMMHH@Z), whose canonical declaration (src/krusty2/SoultreeObject.h:189) names the parameters zx, zy, zz, yx, yy, yz, orthogonalize, keepZ. Declaration only (callers use SoultreeObject directly). The view's 7th parameter `g` was typed float, but retail's is int `orthogonalize`. |
| KrustyUISoultreeObjectView::SetAxes | `b` | `zy` | 2 | View declaration of SoultreeObject::SetAxes 0x004fbd10 (?SetAxes@SoultreeObject@@QAEXMMMMMMHH@Z), whose canonical declaration (src/krusty2/SoultreeObject.h:189) names the parameters zx, zy, zz, yx, yy, yz, orthogonalize, keepZ. Declaration only (callers use SoultreeObject directly). The view's 7th parameter `g` is typed float but retail's is int `orthogonalize`; left (see leftA). |
| KrustyUISoultreeObjectView::SetAxes | `c` | `zz` | 2 | View declaration of SoultreeObject::SetAxes 0x004fbd10 (?SetAxes@SoultreeObject@@QAEXMMMMMMHH@Z), whose canonical declaration (src/krusty2/SoultreeObject.h:189) names the parameters zx, zy, zz, yx, yy, yz, orthogonalize, keepZ. Declaration only (callers use SoultreeObject directly). The view's 7th parameter `g` is typed float but retail's is int `orthogonalize`; left (see leftA). |
| KrustyUISoultreeObjectView::SetAxes | `d` | `yx` | 2 | View declaration of SoultreeObject::SetAxes 0x004fbd10 (?SetAxes@SoultreeObject@@QAEXMMMMMMHH@Z), whose canonical declaration (src/krusty2/SoultreeObject.h:189) names the parameters zx, zy, zz, yx, yy, yz, orthogonalize, keepZ. Declaration only (callers use SoultreeObject directly). The view's 7th parameter `g` is typed float but retail's is int `orthogonalize`; left (see leftA). |
| KrustyUISoultreeObjectView::SetAxes | `e` | `yy` | 2 | View declaration of SoultreeObject::SetAxes 0x004fbd10 (?SetAxes@SoultreeObject@@QAEXMMMMMMHH@Z), whose canonical declaration (src/krusty2/SoultreeObject.h:189) names the parameters zx, zy, zz, yx, yy, yz, orthogonalize, keepZ. Declaration only (callers use SoultreeObject directly). The view's 7th parameter `g` is typed float but retail's is int `orthogonalize`; left (see leftA). |
| KrustyUISoultreeObjectView::SetAxes | `f` | `yz` | 2 | View declaration of SoultreeObject::SetAxes 0x004fbd10 (?SetAxes@SoultreeObject@@QAEXMMMMMMHH@Z), whose canonical declaration (src/krusty2/SoultreeObject.h:189) names the parameters zx, zy, zz, yx, yy, yz, orthogonalize, keepZ. Declaration only (callers use SoultreeObject directly). The view's 7th parameter `g` is typed float but retail's is int `orthogonalize`; left (see leftA). |
| KrustyUISoultreeObjectView::SetAxes | `h` | `keepZ` | 2 | View declaration of SoultreeObject::SetAxes 0x004fbd10 (?SetAxes@SoultreeObject@@QAEXMMMMMMHH@Z), whose canonical declaration (src/krusty2/SoultreeObject.h:189) names the parameters zx, zy, zz, yx, yy, yz, orthogonalize, keepZ. Declaration only (callers use SoultreeObject directly). The view's 7th parameter `g` is typed float but retail's is int `orthogonalize`; left (see leftA). |
| Overlay::Attach | `a12` | `textureContext` | 2 | 0x004b5f50 forwards it as TextService::Create's last argument, i.e. FontTexture::Load's textureContext (all callers pass 0: TrackOverlay.cpp:121, 275, 499, 1359, 1894, 1904, 1913). Exact. |
| PCSoundInterface::InitializeSound | `value` | `budget` | 2 | 0x004be5a0 passes it to SoundMemoryManager::StartLoaderThread(int budget) (PCAudio.cpp:1439, 1249), which stores it as byteBudget; callers pass 4000000 (GUIManager.cpp:208, trkgame.cpp:242). Exact; `budget` is otherwise only StartLoaderThread's parameter. |
| PCVideoCard::SetDisplayMode | `a` | `bufferCount` | 2 | 0x004c9ec0 passes it straight into FindDisplayMode's bufferCount parameter (PCVideoCard.cpp:283). PCGame passes 2 (PCGame.cpp:530). The pure-virtual base declaration VideoCard.h:20 should be renamed with it. The body has no other `bufferCount`. The trailing `c` is unused and stays. |
| RaceSound::PlayScoreSounds | `value` | `score` | 2 | KrustyBike's trick scoring (KrustyBike.cpp, `race->raceSound->PlayScoreSounds`) passes its score; 0x004e57d0 compares it with 10000.0f to play bonus.wav for the listened racer. Exact; no `score` identifier in RaceSound. |
| RaceSound::PlayScoreSounds (bring-up redeclaration) | `value` | `score` | 2 | The same function 0x004e57d0 as RaceSound.h (score) |
| SoultreeQuadTreeRenderer::OnControlPress | `a` | `event` | 2 | This is the slot 23 override (0x005048d0, expect exact in src/krusty2/targets.json) of GameObject::OnControlPress(ControlEvent* event, InputButtonState* entry) (GameObject.h:64). It passes `a` to TestInputEvent's event parameter and forwards both to GraphicsTest::OnControlPress. Neither SoultreeQuadTreeRenderer nor GraphicsTest/GameObject has a member named event or entry. |
| SoultreeQuadTreeRenderer::OnControlPress | `b` | `entry` | 2 | This is the slot 23 override (0x005048d0, expect exact in src/krusty2/targets.json) of GameObject::OnControlPress(ControlEvent* event, InputButtonState* entry) (GameObject.h:64). It passes `a` to TestInputEvent's event parameter and forwards both to GraphicsTest::OnControlPress. Neither SoultreeQuadTreeRenderer nor GraphicsTest/GameObject has a member named event or entry. |
| TextService::Create | `a10` | `textureContext` | 2 | 0x0050ae80 passes it unchanged as FontTexture::Load's `textureContext` (FontTexture.h:46-47, named in b0754c51; TerrainLoadTexture casts it to TextureContext*). Wave 24 left it as never interpreted. Exact; no textureContext identifier in TextService/Overlay. |
| UIControl::KillFocus (+ overrides UIEditBox, UIDDLScrollBar, UIDDLStatic, UIDDLButton, UIDDLListBox, UIDropDownList) | `value` | `next` | 2 | GUIUser::MoveFocus 0x00487870 calls focusControl->KillFocus(control) with the control receiving the focus (GUIManager.cpp:1179; 0 at 1263); GuiControlView::KillFocus(GuiControlView* next) names it; the drop-down parts' overrides (0x004796e0, 0x00479bc0, 0x00479ce0, 0x00479e70, 0x0047a7d0) test ownerList->IsPart((UIControl*)value) to close the list only when the focus leaves it. All exact; UIEditBox 0x004740b0 forwards it. |
| UIControl::LeaveHover | `value` | `next` | 2 | GUIUser::SetHoverControl 0x00487800 (GUIManager.cpp:1159, 1177) calls hoverControl->LeaveHover(control) with the control taking the hover; GUIManager.h's former GuiControlView::LeaveHover(GuiControlView* next) named this slot-32 parameter `next`. The body 0x00472630 ignores it. Exact; no member/local `next` in UIControl (GameObject has nextSibling; UpdateHoverAt's local `next` is another function). |
| UIControl::OnChar | `value` | `character` | 2 | 0x00472320 receives the WM_CHAR wParam (Main.cpp:232 via g_TrackGame->OnChar -> GameObject::OnChar children), copies it into DialogEvent::key for kind 0xb and forwards it to GameObject::OnChar. Exact (not in NEAR_MISS_INDEX); no `character` identifier in GameUi/UIDialog/GameObject. |
| UIControl::OnKeyDown | `value` | `key` | 2 | 0x004723d0 receives the WM_KEYDOWN wParam (virtual key), copies it to DialogEvent::key and forwards it to GameObject::OnKeyDown; the sibling override UIListBox::OnKeyDown (GameUi.h:482, 0x00478040) already names it `key`. `event.key = key;` stays unambiguous. Exact. |
| UIDialog::BeginControlDraw | `a` | `more` | 2 | 0x0046ed70 clears *a then forwards it to BackgroundImage::GetDc, which sets it when another surface/dirty region remains; every caller passes &more and loops `while (more && BeginControlDraw(...))` (gameui.cpp:2627/2656, 3732, 4846, 5825, 6808/6813). Exact; no `more` in UIDialog. |
| UIEditBox::OnChar | `value` | `character` | 2 | 0x00474150 (near miss 1018/1044, body in gameui.cpp) narrows it to `char c` and forwards it to UIControl::OnChar; it is the WM_CHAR character as for UIControl::OnChar. Parameter renames do not change the mangled name or codegen. |
| UIEditBox::OnKeyDown | `value` | `key` | 2 | 0x00474570 switches on it over VK_HOME/VK_END/VK_DELETE/VK_LEFT/VK_RIGHT after UIControl::OnKeyDown(value); same name as UIListBox::OnKeyDown(int key). The `char key` local at gameui.cpp:1840 is in another function. Exact. |
| VideoCard::FindDisplayMode | `a` | `bufferCount` | 2 | The body of 0x0052d250 compares it with DisplayMode::bufferCount (`!a \|\| mode->bufferCount == a`, VideoCard.cpp:81), the same any-match pattern used for refreshRate. Callers pass 0 (EventManager.cpp:761) and the 2 that PCGame sends through SetDisplayMode (front plus back buffer). VideoCard has no member or local named bufferCount. tests/fixtures/leave_race_menu_compare.cpp:96 defines its own stub with params (a, b) and is unaffected. |

### Left for wave 31

The full lists, with a reason for each line, are work/naming/w30/leftA.txt
(UI, sound), leftB.txt (render, terrain), leftC.txt (vehicle, physics,
collision) and leftD.txt (game, events, views). These open points need a
decision rather than more evidence:

- VehicleWheelAux `field_0x8c`/`field_0x90` (Vehicle.h). Retail
  `0x00529a20` copies +0x90 into +0x8c on the shock pointers at wheel+0x2b0
  and +0x2ac. Shock names those offsets prevLength and clearedLength. The same
  struct also types the gearbox pointer at wheel+0x2a8, and
  tests/fixtures/vehicle_gearbox_boundaries.cpp equates the two members with
  EngineGearbox throttleTimeScale/gearCount. The fix is a separate shock view
  for those casts, which is not a rename.
- KbEffectParams `field_0x4` (KrustyBikeTypes.h). It is the second
  element of the DIEFF_POLAR direction array: SetDirection `0x004c3db0`,
  flags 0x22, two axes. DirectInput requires that element to be 0. `field_0x0`
  became `angle`; the second element is left until a name is chosen.
- BikeRaceBikeRecord `bikeName` (+0x48, BikeRace.h:212). KrustyUIBikeRecord
  fills that offset from "BikeTexture_%02d" (`texture`), so the existing name
  looks wrong. Its size (0x44) also differs from `texture` (0x40).
- Terrain `field_0xbe8`. The level file supplies it, and every reader compares
  it with 1. It drives two unrelated tunings: the Bike nose-over limit and
  the FollowCamera rate, 0.25 or 0.3. All 51 shipped `.env` terrains store 3,
  so the `== 1` branches never run on shipped data.
- GameObject `field_0x24`. The GameObject constructor stores 0xff and the
  SoultreeObject constructor stores FindTypeId("SoultreeObject"). These are
  constructor stores only (`objectType` was proposed at tier 3 and not
  taken).
- EventManager RacerStanding `field_0x04`/`field_0x08`. These are comparator
  tie-breakers, but the only sort caller, EndRace, never fills them.
- Constructor-only or write-only members, not named:
  - TrackGameMode `field_0x1bdc`: saved and loaded with the profile, never
    read.
  - NameOverlay `field_0x170`.
  - EngineGearbox `field_0x74`/`field_0x80`/`field_0x14c`/`field_0x1d8`, and
    the `arg6` that the last one is stored from.
  - FollowCamera `field_0x33c`.
  - CarProcedural `a11`-`a15`, and KrustyBike `a16`, which only passes
    through to LoadBike's unused `a19`.
- Union arms kept by policy:
  - UIEditBox, UIScrollBar and UIListBox `field_0x1ec`/`1f4`/`1f8`/`204`/
    `208`/`218`;
  - GridTerrain `field_0xc9c`/`field_0xca0`, the float arms of
    unlitColor/unlitSpecular.
- Not renamed because of the concurrent matching work:
  - KrustyUI `field_0x4ac`: dlgprocs.cpp may set it inside `0x0044fae0`, and
    nothing reads it.
  - The MorphBastard channel `field_0x5c` (-1), and
    KbMorphMod::LoadParameterFile `a` (MorphBastardModifier `0x004a33b0`).
  - The SceneManager `0x004edfe0` body.

Multi-member pads that need a declaration split, not a rename:

- RaceView, BikeRace and racer views of KrustyBike:
  - EventKrustyBikeView `field_0x018`, `field_0x070`, `field_0x094`, and
    `field_0x488` (takeoffPosition + takeoffVelocity);
  - BikeRaceKrustyBikeView `field_0x070`, `field_0x094`, `field_0x0c0`, and
    `field_0x5c8` (loadInfo + riderName);
  - QuarryLoadKrustyBikeView `field_0x5c8` (Group3_QuarryLoad.cpp,
    QuarryStuntEventLoaderNearMiss.cpp);
  - BikeCameraBikeView `field_0x5c8` (loadInfo .. tailContact);
  - InstrumentKrustyBikeView `field_0x0c0`;
  - VehicleCameraVehicleView `field_0x070`, `field_0x094` and `field_0x0c0`;
  - EventManagerNearMisses.cpp:110 and Group1_PodiumScene.cpp:79
    `field_0x5c8[0x784 - 0x5c8]`;
  - the `field_0x10a[2]` racer/tag-ball view at BikeRace.h:182 (asleep and
    +0x10b).
- Camera views:
  - ArcadeCameraView, BonusCameraView and PickerCameraView `field_0x17c`
    (viewDirection, upDirection and roll);
  - D3DIMSoultreeCameraView `field_0x188` and EcoCameraView `field_0x188`
    (upDirection + roll);
  - EcoCameraView `field_0xec` (screenMatrix + 0x12c..0x170);
  - Group1ParticleCamera `field_0x000`, `field_0x12c` and `field_0x19c`;
  - BikeRaceKrustyBikeCameraView and QuarryLoadKrustyBikeCameraView
    `field_0x398` (cachedTargetHeading + cachedTargetPoint);
  - QuarryLoadKrustyBikeCameraView `field_0x02c`.
- SoultreeObject views:
  - StartD3DIMSoultreeObjectView `field_0x278` (lowestLod .. useAutoLod);
  - RacerD3DIMSoultreeObjectView `field_0x284`;
  - D3DIMSoulTree.h `field_0x194` (inQuadtree, quadtreeCell,
    loadedNodeCount);
  - SelectGameD3DIMSoultreeCharacterView `field_0x010`;
  - SceneSoultreePhysicsBaseObjectView and SceneSoultreePhysicsObjectView
    `field_0x0c`.
- Race settings and results:
  - SelectGameRaceSettingsView `field_0x14` and `field_0x14c`;
  - KrustyVCRHeader (DlgProcs.h) `field_0x40`, `field_0x58` and `field_0x61`;
  - KrustyUI `field_0x4b4` and `field_0x674` (a KrustyVCRHeader copy around
    gridOrder);
  - ProCircuitRacerResultView `field_0x08` and `field_0x2c`;
  - EventManager `field_0x444` (the AI racer table);
  - TrackGameRaceGateView `field_0x00`;
  - SceneCarProceduralView `field_0x40`.
- UI:
  - GuiControlView `field_0x60`, `field_0xc0`, `field_0xf4` and
    `field_0x164`;
  - CursorUIAnimView `field_0x00` and `field_0x14`;
  - KrustyUIToolTipView `field_0x00`;
  - the Instrument, Chat, Stats, RadarGateEvent and NameOverlayEvent view
    pads;
  - DDSurfaceDesc2 `field_0x28` (the four DDCOLORKEYs) and `field_0x1c`
    (dwAlphaBitDepth + dwReserved).
- Render and terrain:
  - Particle corner `field_0x0c` (rhw .. v of the FVF 0x1c4 vertex);
  - GridTerrain `field_0x540`, `field_0xc18` and `field_0xc90`;
  - GridManagedTexture `field_0x00`.
- Quad-tree heads:
  - CarProcedural.h `field_0x04`, Bike.cpp BikeQuadTreeHead `field_0x04` and
    StartObjectColliderBase `field_0x04` (queryStamp + sortKey);
  - CarProcedural model `field_0x38`.
- KbNetState `field_0x00` and `field_0x04`.

## Wave 31: multi-member pads split by the class they view

Wave 31 works through the Wave 30 lists "Multi-member pads that need a
declaration split" and "Left for wave 31". A pad is split only where every
new member has evidence of one of these kinds:

- the canonical class names that offset (CodeView layouts,
  work/naming/cv/layouts.json; work/naming/w31/padmap.py lists the canonical
  members inside each pad);
- another view of the same object names it;
- an SDK layout fixes it.

Gaps without evidence stay as smaller `field_0xNN` pads, so every size and
offset is unchanged. A member whose type the view cannot spell keeps a byte
array named after the member, with "(bytes kept)" (the Wave 27 rule). No
static, global, type of a static, or type with an emitted RTTI descriptor was
renamed. No union arm was touched. No real class changed member order or
size. Some splits are in declarations that are not views: SoultreeObject in
D3DIMSoulTree.h, CarProceduralNode, KbNetState and VehicleShock. They keep
every member offset and the size.

The helpers and the edit specs are in work/naming/w31/:

- edit.py (exact replacement that keeps CRLF) and spec/*.py;
- padmap.py;
- prove.sh, try1.sh and kscan.py (the counter scan below);
- negcontrol.sh and negmutate.py.

Counts over `src` and `samples` (`git grep -ohE`, work/naming/w28/counts.py):

| Placeholder | Before (1011ac65) | After |
| --- | --- | --- |
| `\bUnknownVirtualSlot[0-9]+` | 74 uses, 17 names | 74 uses, 17 names |
| placeholder methods | 85 uses | 85 uses |
| `\bUnknown[A-Za-z0-9_]*` | 376 uses, 74 names | 376 uses, 74 names |
| `\bfield_0x[0-9a-fA-F]+` | 1214 uses, 322 spellings | 1167 uses, 316 spellings |
| `field_0x` in samples/ only | 112 uses | 106 uses |
| `field_0x` declarations (`\bfield_0x[0-9a-fA-F]+(\[[^]]*\])?;`) | 815 | 776 |

The wave adds 127 named member declarations from splits and renames five
members:

- `carriedFlagPosition` -> `centerOfMass`;
- `bikeName` -> `texture`;
- VehicleWheelAux `field_0x8c`/`field_0x90` -> `throttleTimeScale`/`gearCount`;
- KbEffectParams `field_0x4` -> `reserved`.

The splits leave four new residual pads: BikeRace.h and TrackOverlay.h
`field_0x0fc`, GUIManager.h `field_0x126`, and DDSurfaceDesc2
`field_0x28[0x40 - 0x28]`. They also shorten two pads: VehicleShock
`pad_0x80` and Group1ParticleCamera `field_0x12c`. The edited files gain 86
lines.

### Splits

Tier 2 throughout, except where the row says otherwise. "SPBO" is
SoultreePhysicsBaseObject, the KrustyBike/Vehicle base that the canonical
layout puts at those offsets.

| Struct (file) | Old pad | New members | Tier | Evidence |
| --- | --- | --- | --- | --- |
| EventKrustyBikeView (RaceView.h) | `field_0x018[0x50 - 0x18]` | centerOfMass, invMass, inverseLoadMass, bodyRoll, bodyPitch, bodyYaw, bodySinRoll, bodyCosRoll, bodySinPitch, bodyCosPitch, savedRoll, savedPitch | 2 | SPBO layout +0x18..+0x4c |
| EventKrustyBikeView | `field_0x070` | acceleration, prevVelocity | 2 | SPBO +0x70, +0x7c |
| EventKrustyBikeView | `field_0x094[0xb8 - 0x94]` | bodyUp, savedForward, savedUp | 2 | SPBO +0x94..+0xac |
| EventKrustyBikeView | `field_0x488` | takeoffPosition, takeoffVelocity | 2 | Vehicle +0x488, +0x494 |
| BikeRaceKrustyBikeView (BikeRace.h) | `field_0x008` | sceneNode (bytes kept), position | 2 | SPBO +0x8, +0xc; RaceView.h names both |
| BikeRaceKrustyBikeView | `field_0x070` | acceleration, prevVelocity | 2 | SPBO |
| BikeRaceKrustyBikeView | `field_0x094` | bodyUp, savedForward, savedUp, prevSpeed | 2 | SPBO +0x94..+0xb8 |
| BikeRaceKrustyBikeView | `field_0x0c0[0x109 - 0xc0]` | angularAcceleration, worldAngularVelocity, angularVelocity, invInertia, shapeInvInertia, `field_0x0fc[0x108 - 0xfc]`, airborne | 2 | SPBO +0xc0..+0x108; +0xfc is a pad in the canonical class too |
| BikeRaceKrustyBikeView | `field_0x10a[2]` | asleep (+0x10b is padding) | 2 | SPBO +0x10a |
| BikeRaceKrustyBikeView | `field_0x5c8[0x5f0 - 0x5c8]` | loadInfo (bytes kept), riderName | 2 | Bike +0x5c8 (BikeA5C8), +0x5e0; EventKrustyBikeView racerName |
| BikeRaceKrustyBikeCameraView | `field_0x398` | cachedTargetHeading, cachedTargetPoint | 2 | VehicleCamera.h; the flags at +0x391/+0x392 guard them |
| StartD3DIMSoultreeObjectView | `field_0x278` | lowestLod, currentLod, autoLodDistances, inverseLodThreshold, useAutoLod | 2 | D3DIMSoultreeObject layout |
| RacerD3DIMSoultreeObjectView | `field_0x284` | inverseLodThreshold, useAutoLod | 2 | D3DIMSoultreeObject layout |
| StartObjectColliderBase | `int field_0x04` | short queryStamp, short sortKey | 2 | QuadTreeObject (CollisionObject.h, D3DIMSoulTree.h) Merged into `CollisionObject` (QuadTreeObject at +0). |
| BikeRaceBikeRecord | `char bikeName[0x44]` | char texture[0x40], int engineSizeSelectable | 2 | KrustyUIBikeRecord (SelectGamePicProcs.h): "BikeTexture_%02d" fills +0x48, and DlgProcs/MPBikeRiderDlg read +0x88; CreateRacers resolves it to the AI bike's texture |
| VehicleCameraVehicleView (VehicleCamera.h) | `field_0x070`, `field_0x094` | acceleration, prevVelocity; bodyUp, savedForward, savedUp, prevSpeed | 2 | SPBO |
| BikeCameraBikeView (BikeCamera.h) | `field_0x5c8[0x604 - 0x5c8]` | loadInfo, riderName, frontWheel, rearWheel, leftBarContact, rightBarContact (bytes kept), tailContact | 2 | Bike layout +0x5c8..+0x600 |
| InstrumentKrustyBikeView (TrackOverlay.h) | `field_0x0c0` | the five angular Vector3s, `field_0x0fc` | 2 | SPBO |
| ArcadeCameraView, BonusCameraView, PickerCameraView | `field_0x17c` | viewDirection, upDirection, roll | 2 | Camera layout +0x17c..+0x194 |
| D3DIMSoultreeCameraView (D3DIMSoulTree.h) | `field_0x188` | upDirection, roll | 2 | Camera |
| SoultreeObject (D3DIMSoulTree.h) | `field_0x194` | inQuadtree, quadtreeCell, loadedNodeCount | 2 | canonical SoultreeObject (src/krusty2/core) |
| EcoCameraView (EcoSystem.h) | `field_0xec` | Matrix4 screenMatrix[2], fieldOfView | 2 | Camera; EcoSystem.cpp passes `&camera->screenMatrix` to the clipper, which the old comment called "the clipper's matrix" |
| Group1ParticleCamera (Group1_ParticleRender.cpp) | `field_0x12c[0x170 - 0x12c]` | `field_0x12c[0x16c - 0x12c]` (screenMatrix[1]), fieldOfView | 2 | Camera |
| Group1ParticleCamera | `field_0x19c` | displayAspect, viewport[6], heightWidthRatio | 2 | Camera |
| ParticleCornerVertex (ParticleManager.h) | `field_0x0c` | rhw, color, specular, tu, tv | 2 | FVF 0x1c4 = XYZRHW, DIFFUSE, SPECULAR, TEX1, which is the D3DTLVERTEX layout; Group1CornerColor reads color |
| QuarryLoadKrustyBikeView (Group3_QuarryLoad.cpp, QuarryStuntEventLoaderNearMiss.cpp) | `field_0x5c8` | loadInfo (bytes kept), riderName | 2 | Bike |
| QuarryLoadKrustyBikeCameraView (same two files) | `field_0x398` | cachedTargetHeading, cachedTargetPoint | 2 | VehicleCamera.h |
| CarProceduralNode (CarProcedural.h), BikeQuadTreeHead (Bike.cpp) | `int field_0x04` | short queryStamp, short sortKey | 2 | QuadTreeObject |
| KbNetState (KrustyBikeTypes.h) | `short field_0x00`, `int field_0x04` | char type, unsigned char finishPosition; short lapCount, short gatesPassed | 2 | KbBikeMessage (KrustyBikeRecords.h), whose fields the state is decoded from |
| DDSurfaceDesc2 (RenderInterfaces.h) | `field_0x28[0x48 - 0x28]` | `field_0x28[0x40 - 0x28]`, srcBltColorKey[2] | 2 | DDSURFACEDESC2 +0x40 ddckCKSrcBlt; UIButton/UIMultiState::ContainsPoint (gameui.cpp) compare the surface with it (it spelled `field_0x28[0x18]`) |
| CursorUIAnimView (GUIManager.h) | `field_0x14` | passesLeft, passCountdown, frameDelay | 2 | UIAnim |
| GuiControlView (GUIManager.h) | `field_0xc0[0xf0 - 0xc0]` | controlText, textColor, dropColor, currentTextColor, controlTextLength, textDrop, textAlign, textExtent[2], textLines, textLeftMargin, textTopMargin | 2 | UIControl layout |
| GuiControlView | `field_0xf4[0x130 - 0xf4]` | controlName[0x32], `field_0x126[2]`, fontHandle, ownsFont | 2 | UIControl layout |
| VehicleShock (Vehicle.h) | `pad_0x80[0x14]` | `pad_0x80[0xc]`, prevLength, clearedLength | 2 | Suspension.h Shock |

### Decisions requested by the brief

- VehicleWheelAux and the shock pointers. VehicleShock gets prevLength
  (+0x8c) and clearedLength (+0x90), the Suspension.h Shock names.
  UpdateWheelsInContact (`0x00529a20`) now casts the wheel's
  secondaryAux/primaryAux pointers to `VehicleShock*` and copies
  clearedLength into prevLength. VehicleWheelAux keeps typing only the
  gearbox pointer at wheel+0x2a8. Its two members take the EngineGearbox
  names throttleTimeScale and gearCount (GearRatios.h:77-78), which
  tests/fixtures/vehicle_gearbox_boundaries.cpp already equated. The float
  copy instead of the old int copy compiles to the same bytes: Vehicle.cpp
  is IDENTICAL. VehicleWheel `secondaryAux`/`primaryAux` stay `int`;
  retyping them is left.
- KbEffectParams `field_0x4` -> `reserved` (tier 2). With DIEFF_POLAR the
  DirectInput documentation ("Effect Direction" and DIEFFECT) says the last
  element of rglDirection is reserved and must be 0. SetDirection
  (`0x004c3db0`) passes flags 0x22 with two axes.
- KrustyUISoultreeObjectView::SetAxes `float g` -> `int orthogonalize`. This
  matches SoultreeObject::SetAxes `0x004fbd10` (SoultreeObject.h:189). The view
  declaration has no caller; the callers cast to SoultreeObject. krustyui.cpp
  is NAME-ONLY-LABELS.
- BikeRaceBikeRecord `bikeName[0x44]` -> `texture[0x40]` +
  `engineSizeSelectable`, as in KrustyUIBikeRecord. CreateRacers and
  BikeRaceNearMisses.cpp now pass `.texture` to ResolveBikeFile.
- BikeRaceKrustyBikeView `carriedFlagPosition` -> `centerOfMass`. The
  canonical class has centerOfMass at +0x18, which RaceView.h also names. Its
  only reader (bikerace.cpp) puts the "you" indicator 4.25 above it.

### Reverted or tuned edits

Proof run "a" gave four DIFFs. All four were the declaration-count lottery
of Wave 18. Every new member adds 1 to the count of each unit that includes
its header. No member's code changed.

work/naming/w31/kscan.py compiles a unit behind k typedefs (k = 0..63) and
lists the k whose function bytes equal the base. That gives the shifts that
restore each function:

- `?MapReference@@` in tests/fixtures/game_tick_compare.cpp. It reaches only
  RenderInterfaces.h. The full DDSurfaceDesc2 split (+4) was a DIFF, and so
  were the four DDCOLORKEYs alone (+3) and alpha + reserved + srcBltColorKey
  (+2). srcBltColorKey alone (+1) is IDENTICAL, and it is the one member
  code reads. Reverted: alphaBitDepth/reserved (+0x1c) and
  destOverlayColorKey, destBltColorKey and srcOverlayColorKey.
- `?Check@@` in tests/fixtures/vegetation_collision_compare.cpp. It reaches
  only EcoSystem.h. The base table holds k = 0, 1, 27, 28, 42 and 52..63.
  The edit was +2, so it gave DIFF. Reverted: EcoCameraView `field_0x188`
  (upDirection + roll), which leaves the screenMatrix split at +1. That is
  IDENTICAL.
- `?CreateRacers@BikeRace@@` (0x00419970) in BikeRaceNearMisses.cpp and
  Group6_BikeRaceCreateRacers.cpp. This is the Wave 18 `xor edi,edi` /
  `mov ebx,1` order at body offset 0x21a. After the two reverts above, the
  scan showed that one more declaration (+1) in their shared closure restores
  both units. The BikeRaceKrustyBikeView `field_0x008` split (sceneNode +
  position, both named in RaceView.h and the canonical class) supplies it.
  Both units are then IDENTICAL or IDENTICAL-COMDAT-ORDER.

### Proof

work/naming/w31/prove.sh final, from 1011ac65 to the final tree, over every
unit whose closure reaches a changed file: 325 units. The map is empty: no
decorated name changed.

| Verdict | Units |
| --- | --- |
| IDENTICAL | 272 |
| IDENTICAL-COMDAT-ORDER | 7 |
| NAME-ONLY-LABELS | 46 |
| NAME-ONLY | 0 |
| DIFF | 0 |

The seven IDENTICAL-COMDAT-ORDER units are:

- BikeRaceNearMisses.cpp, DlgProcsNearMisses.cpp and
  ProCircuitProcsNearMisses.cpp;
- Group4_DlgMain.cpp, Group4_DlgPCBunny.cpp and Group6_BikeRaceCreate.cpp;
- SoulTreePhysics.cpp.

NAME-ONLY-LABELS means that only the goto-label counters (`$label$N`)
moved. tests/fixtures/bvh_vector_compare.cpp is not in the unit list.

Negative control (negcontrol.sh, negmutate.py): two wrong edits were made in
the new tree only.

- UpdateWheelsInContact: the shock store was reversed
  (`clearedLength = prevLength`).
- EcoSystem.cpp: `&camera->screenMatrix` became `&camera->screenMatrix[1]`.

Both units gave DIFF, in the `.text` bytes of
`?UpdateWheelsInContact@Vehicle@@QAEXXZ` and `?PrepareGeometry@EcoSystem@@UAEHXZ`.

Pins: one digest changed. test_terrain_connections pins `?Load@Terrain@@`
with its relocation names. The EH label moved from `$L6434` to `$L6435`, and
the 2117 body bytes and the other 64 relocation records are unchanged. It was
repinned with a comment (work/naming/w31/pinmods.py: 2 digests, 1 module).
No layout fixture counts declarations.
tests/fixtures/vehicle_gearbox_boundaries.cpp now spells VehicleWheelAux's new
names. It is IDENTICAL, and its 48 native cases pass.

Tests: work/naming/w31/pick_tests.py selected 119 modules: the changed files'
basenames, the old spellings and the NAME-ONLY-LABELS units. 118 passed at
first. test_terrain_connections failed on the Terrain::Load pin above and
passes after the repin (work/naming/w31/tests-picked.log). The full suite
(`python -m unittest discover -s tests` with VC6_ROOT and MCM2_EXE) ran 675
tests: 674 pass and 12 are skipped. The one failure is the worktree-only
test_emu_diff case vehicle_simulate_frame (retail_faults 50), which fails the
same way at 1011ac65. tools/static_check.py passes once
docs/STATUS.md is regenerated (see below). The EOL check
(work/naming/w31/eolcheck.py) finds every edited file with its original line
endings.

### Left for wave 32

- tools/static_check.py fails only on docs/STATUS.md, because
  the splits add 86 canonical source lines (112,913 -> 112,999). The brief
  forbids touching that file. `make progress` in the merge fixes it; it
  changes only that line, and config/decompilation_progress.json is
  unchanged. With the regenerated file, static_check passes.
- Splits reverted for the lottery (evidence-backed; a later wave can include
  them if other edits move the count):
  - DDSurfaceDesc2 `field_0x1c` (alphaBitDepth + reserved) and the first
    three DDCOLORKEYs in `field_0x28`;
  - EcoCameraView `field_0x188` (upDirection + roll).
- The headers this wave edits that are in the include closure of the
  concurrent matching units: RaceView.h, D3DIMSoulTree.h, GUIManager.h,
  RenderInterfaces.h, KrustyBikeTypes.h and Vehicle.h. The lead should
  re-prove those units after merging that work, because each declaration
  moves their counters.
- Not split because the concurrent matching work uses them, or because they
  sit next to declarations it uses:
  - SelectGameRaceSettingsView `field_0x14`/`field_0x14c`;
  - KrustyVCRHeader `field_0x40`/`field_0x58`/`field_0x61`;
  - KrustyUI `field_0x4ac`, `field_0x4b4` and `field_0x674`;
  - ProCircuitRacerResultView `field_0x08`/`field_0x2c`;
  - SelectGameD3DIMSoultreeCharacterView `field_0x010`;
  - the SceneSoultreePhysics views and SceneCarProceduralView `field_0x40`;
  - the MorphBastard channel.
- Not split: too many members or uncertain members.
  - EventKrustyBikeView `field_0x054`/`field_0x0bc`.
  - VehicleCameraVehicleView `field_0x0c0` (764 bytes).
  - QuarryLoadKrustyBikeCameraView `field_0x02c`.
  - GuiControlView `field_0x60` and `field_0x164`.
  - EventManager `field_0x444` (later typed `EventAiRacerRecord aiRacers[11]`).
  - EventManagerNearMisses.cpp and Group1_PodiumScene.cpp
    `field_0x5c8[0x784 - 0x5c8]`.
  - GridManagedTexture `field_0x00` and the GridTerrain pads.
  - Group1ParticleCamera `field_0x000`.
  - BikeRaceKrustyBikeView `field_0x024` (16 SPBO floats) and
    `field_0x5f8`.
- No clear evidence: TrackGameRaceGateView `field_0x00` (the RaceGate
  identity is uncertain) and KrustyUIToolTipView `field_0x00`.
- Not done: CursorUIAnimView `field_0x00` (vfptr + refCount), the
  CarProcedural model `field_0x38`, the MediaControl DDSurfaceDesc
  `field_0x10`, and RacerStateMessage `field_0x02`/`field_0x04`.
- VehicleWheel `secondaryAux`/`primaryAux` (`int`) could be typed as
  `VehicleShock*`. Bike.h's wheel view now types them `RotatingShock*` /
  `InlineShock*`.

## Wave 32: the wave 31 leftovers split, and the declaration counter

Wave 32 works through the Wave 31 lists "Left for wave 32". The rules are the
same as in Wave 31. A pad is split only where every new member has evidence:
the canonical class layout (work/naming/cv/layouts.json), another view of the
same object, or an SDK layout. Gaps without evidence stay as smaller
`field_0xNN` pads, so every size and offset is unchanged. A member whose type
the view cannot spell is a byte array named after the member, marked "(bytes
kept)". A pointer to a type the view cannot spell is `void*`, and the comment
names the real type. No static, global, type of a static, or type with an
emitted RTTI descriptor was renamed. No union arm was touched, and no real
class changed member order or size.

The helpers are in work/naming/w32/:

- gen.py (emits a split from the canonical layout) and spec/*.py;
- prove.sh, trial.py (a quick re-proof of a few units), kscan.py;
- trim.py and the search scripts pcsearch.py, dsearch.py, sgsearch.py,
  gsearch.py and lowsearch.sh (the counter search below);
- reach.py and byheader.py (which changed headers a unit reaches);
- negcontrol.sh and negmutate.py;
- pick_tests.py, runtests.sh, pinmods.py, eolcheck.py and members.py.

Counts over `src` and `samples` (`git grep -ohE`, work/naming/w28/counts.py):

| Placeholder | Before (18acf8e7) | After |
| --- | --- | --- |
| `\bUnknownVirtualSlot[0-9]+` | 74 uses, 17 names | 74 uses, 17 names |
| placeholder methods | 85 uses | 85 uses |
| `\bUnknown[A-Za-z0-9_]*` | 376 uses, 74 names | 376 uses, 74 names |
| `\bfield_0x[0-9a-fA-F]+` | 1167 uses, 316 spellings | 1165 uses, 313 spellings |
| `field_0x` in samples/ only | 106 uses | 109 uses |
| `field_0x` declarations (`\bfield_0x[0-9a-fA-F]+(\[[^]]*\])?;`) | 781 | 780 |

The `field_0x` counts barely move because most splits leave a residual pad
next to the named members. The wave adds 551 named member declarations
(work/naming/w32/members.py), removes 45 pads and adds 44 smaller ones.
The edited files gain 557 lines.

Two edits are not splits:

- CarProcedural.cpp `ReadPath(pathFile, carModel->field_0x38)` is now
  `carModel->nodeName`.
- dlgprocs.cpp SinglePlayerDlg::HandleEvent (`0x0044cf20`) copied the race
  settings from `(unsigned char*)g_TrackGame->ui + 0x4e8`. It now copies from
  `g_TrackGame->ui->ghostRaceSettings`.

One parameter was renamed. The first parameter of LoadParameterFile was
`void* value` in MorphBastardModifier and `void* a` in KbMorphMod. Both are
now `renderContext`, in MorphBastardModifier.h, Group0_KbMorphMod.cpp and
MorphBastardModifierNearMisses.cpp. The body passes it straight to
D3DIMSoultreeModifier::SetRenderContext (`0x004452e0`).

### Splits

Tier 2 throughout. "SPBO" is SoultreePhysicsBaseObject, the KrustyBike and
Vehicle base that the canonical layout puts at those offsets.

| Struct (file) | Old pad | New members | Tier | Evidence |
| --- | --- | --- | --- | --- |
| KrustyVCRHeader (DlgProcs.h) | `field_0x40[0x54 - 0x40]` | races, treeCollision, riderCollision, shortTimeLimit, maxBikeClass | 2 | the header holds a RaceSettings copy at +0x34 (raceMode, eventType, series, laps and randomGates are already named from it); TrackGame.h RaceSettings +0x0c..+0x1c |
| KrustyVCRHeader | `field_0x58[0x60 - 0x58]` | aiRacerCount, multiplayerAiRacerCount | 2 | RaceSettings +0x24, +0x28 |
| KrustyVCRHeader | `field_0x61[0x64 - 0x61]` | gateCount, `field_0x62[2]` | 2 | RaceSettings +0x2d |
| KrustyVCRHeader | `field_0x1c0[0x229 - 0x1c0]` | lobbySlots[0x60], `field_0x220[9]` | 2 | RaceSettings lobbySlots |
| KrustyUI (KrustyUI.h) | `field_0x4b4[0x634 - 0x4b4]` | `field_0x4b4[0x10]`, ghostDescription[0x20], ghostLengthSeconds, ghostRaceSettings (bytes kept) | 2 | SPEventDlg::SyncValues (`0x0044e6c0`) copies the chosen ghost's KrustyVCRHeader here whole; the members sit at header offset + 0x4b4. SinglePlayerDlg::HandleEvent copies +0x4e8 (header +0x34, the RaceSettings) to TrackGame+0x2d70 |
| SelectGameRaceSettingsView (SelectGamePicProcs.h) | `field_0x14[0x20 - 0x14]` | riderCollision, shortTimeLimit, maxBikeClass | 2 | TrackGame.h RaceSettings |
| SelectGameRaceSettingsView | `field_0x14c[0x1ec - 0x14c]` | gridOrder (bytes kept), lobbySlots | 2 | RaceSettings gridOrder +0x14c, lobbySlots +0x18c |
| SelectGameD3DIMSoultreeCharacterView | `field_0x010[0x1a0 - 0x10]` | motionTime .. vutLoaded (21 members, `field_0x038` kept, poseList bytes kept) | 2 | D3DIMSoultreeCharacter layout |
| ProCircuitRacerResultView (ProCircuitProcs.h) | `field_0x08[0x28 - 0x08]` | fastestLap, largestStuntPoints, totalTrickTime, totalRunningTime, bestTagRun, totalTagRun, finished, outOfRace | 2 | RacerResult layout |
| ProCircuitRacerResultView | `field_0x2c[0x34 - 0x2c]` | score, `field_0x30[4]` | 2 | RacerResult score |
| SceneCarProceduralView (SceneManager.h) | `field_0x2c`, `field_0x40`, `field_0x60`, `field_0x198` | drawColor, specularColor; pathVelocity, groundSpeed, steersFrontWheels, started; numWheels .. smoothedNormal; wheelNodes, bodyContactPoint, bodyContactNormal (pads kept at +0x58, +0x68, +0x178, +0x1b8, +0x1e8, +0x20c) | 2 | CarProcedural and SoultreeObject layouts Merged into `CarProcedural`. |
| SceneManager.cpp SPBO view | `field_0x0c[0x12c - 0x0c]`, `field_0x134[0x21c - 0x134]` | position .. collisionObject; lastCollisionType .. centerNode | 2 | SPBO layout |
| SceneManager.cpp SceneCollisionObjectView | `field_0x38[0x60 - 0x38]`, `field_0x64[0xb8 - 0x64]` | drawColor .. contactRecord; ownerType .. hitNormal | 2 | CollisionObject layout Merged into `CollisionObject`. |
| EventKrustyBikeView (RaceView.h) | `field_0x054[0x64 - 0x54]` | savedSinRoll, savedCosRoll, savedSinPitch, savedCosPitch | 2 | SPBO |
| VehicleCameraVehicleView (VehicleCamera.h) | `field_0x050[0x64 - 0x50]` | savedYaw, savedSinRoll, savedCosRoll, savedSinPitch, savedCosPitch | 2 | SPBO |
| VehicleCameraVehicleView | `field_0x0c0[0x3bc - 0xc0]` | angularAcceleration, worldAngularVelocity, angularVelocity, invInertia, shapeInvInertia, `field_0x0fc`, airborne, respawnPending, asleep, `field_0x10b` | 2 | SPBO (+0xfc is a pad in the canonical class too) |
| QuarryLoadKrustyBikeCameraView (Group3_QuarryLoad.cpp, QuarryStuntEventLoaderNearMiss.cpp) | `field_0x02c[0x274 - 0x2c]`, `field_0x275[0x384 - 0x275]` | worldMatrix .. recordsPerSecond; isPlaced .. orientation (89 members) | 2 | Camera, FollowCamera and KrustyBikeCamera layouts |
| GuiControlView (GUIManager.h) | `field_0x60[0xb8 - 0x60]` | currentState .. transitionType (22 members) | 2 | UIControl layout |
| GuiControlView | `field_0x164[0x210 - 0x164]` | transitionFrame .. textScrollX (UIControl, then UIEditBox textLength, textCapacity, textWidth, textScrollX); transitionStep bytes kept; `field_0x204[0x210 - 0x204]` keeps the UIEditBox sound unions | 2 | UIControl and UIEditBox layouts |
| CursorUIAnimView (GUIManager.h) | `field_0x00[0x08]` | `field_0x00[4]` (vfptr), refCount | 2 | BaseObject |
| PodiumKrustyBikeView (Group1_PodiumScene.cpp, EventManagerNearMisses.cpp) | `field_0x5c8[0x784 - 0x5c8]` | loadInfo (bytes kept), riderName, frontWheel, rearWheel, leftBarContact, rightBarContact, tailContact, wrecker, `field_0x608`, aiKind .. heapBufferB | 2 | Bike and KrustyBike layouts |
| GridManagedTexture (Griddraw.h) | `field_0x00[0x68]` | vfptr pad, refCount, nextTexture .. averageColor, `field_0x40`, statePairCount, statePairs (bytes kept) | 2 | TextureMap layout |
| GridTerrain (Griddraw.h) | `field_0x03c`, `field_0x07c`, `field_0x540`, `field_0xc18`, `field_0xc90` | stream; invDistanceRatioSq, invDistanceRatio, runMeshChecks; ownedObjectCount, ownedObjects, drawDistance, qualityIndex, drawDistanceDirty, profileEval, profileMesh, profileSetup, blockCount (pads kept); surfaceDesc (bytes kept), invGridCellSize; detailAverageColor | 2 | Terrain layout |
| Group1ParticleCamera (Group1_ParticleRender.cpp) | `field_0x000[0xec]` | `field_0x000[0x2c]` (GameObject), worldMatrix, projectionMatrix, viewMatrix (float[16] each) | 2 | Camera layout |
| BikeRaceKrustyBikeView (BikeRace.h) | `field_0x024[0x64 - 0x24]` | invMass .. bodyCosPitch (9 floats), `field_0x048[0x64 - 0x48]` | 2 | SPBO |
| BikeRaceKrustyBikeView | `field_0x5f8[0x604 - 0x5f8]` | leftBarContact, rightBarContact, tailContact | 2 | Bike layout |
| RacerStateMessage (BikeRace.h) | `field_0x02[2]`, `int field_0x04` | short elapsedMs, short lapCount, short gatesPassed | 2 | KbBikeMessage (KrustyBikeRecords.h), which the message is |
| RacerStateMessage | `field_0x20[0x28 - 0x20]` | lastLapTime, `field_0x24[4]` | 2 | KbBikeMessage +0x20 |
| CarProceduralModel (CarProcedural.h; a real class, offsets and size kept) | `char field_0x38[0x2d8 - 0x38]` | nodeName[0x80], `field_0xb8` | 2 | SoultreeObject nodeName at +0x38; the old comment said it starts with the model name (0x0042fa00) Merged into `D3DIMSoultreeObject` (`name`). |
| DDSurfaceDesc (MediaControl.h) | `field_0x10[0x6c - 0x10]` | pitch, backBufferCount, mipMapCount, alphaBitDepth, reserved, surface, `field_0x28[0x6c - 0x28]` | 2 | DDSURFACEDESC (ddraw.h) |

### Reverted or trimmed edits

Every reverted split below is evidence-backed. A later wave can restore it
if other edits move the counter.

- VehicleWheel `secondaryAux`/`primaryAux` typed as `VehicleShock*`
  (Vehicle.h). This was a real code change, not the counter.
  `?ApplyShockForces@Vehicle@@` gave DIFF, and
  tests/fixtures/wheel_attachment_compare.cpp failed to compile, because it
  assigns an int. Reverted; both stay `int`.
- Proof a1 (253 units) gave 7 DIFFs and that COMPILE-FAIL. The DIFFs were
  CreateRacers in two units, FillFileList in two, and Setup in
  edit_box_draw_compare and multi_state_draw_compare, plus `_main` in
  grid_corner_compare. Reverted for the counter:
  - EventKrustyBikeView `field_0x0bc` (6 SPBO members) and `field_0x109`;
  - GridTerrain `field_0x01c` (GameObject) and `field_0x044` (heightField and
    bounds);
  - DDSurfaceDesc's four DDCOLORKEYs, ddpfPixelFormat and ddsCaps. They stay
    in `field_0x28`, and the comment names them.
- Proof a2 (230 units) gave 5 DIFFs, all counter cases. Trimmed:
  - `?Startup@TrackGame@@` (TrackGame.cpp reaches only KrustyUI.h and
    RaceView.h): the KrustyUI `field_0x674` split was dropped (ghostLobbySlots,
    ghostRiderName, ghostEngineSize, ghostFourStroke). The pad's comment
    names them.
  - `?CreateRacers@BikeRace@@`. That KrustyUI trim broke it, so
    BikeRaceKrustyBikeView keeps savedRoll..savedCosPitch (+0x48..+0x60) as
    `field_0x048`.
  - `?AddCircuitRow@PCStartupDlg@@` in ProCircuitProcs.cpp and
    ProCircuitProcsNearMisses.cpp: RacerResult aiIndex (+0x30) stays in
    `field_0x30`. Every other count of the RacerResult splits (0..8) passes.
    Only the full split (+9) fails.
  - `?SendStartMessage@MultiPlayerDlg@@` in Group5_MultiPlayerDlg.cpp and
    SelectGamePicProcsNearMisses.cpp: GuiControlView backgroundBrush (+0x20c)
    stays in `field_0x204[0x210 - 0x204]`.

The counter is not a plain linear count here. Both SendStartMessage units
reach the same changed headers, yet the shifts that restore them did not
overlap. SelectGamePicProcs.h and DlgProcs.h shifts from 0 to 31 restored
Group5_MultiPlayerDlg.cpp at 0, 2, 3 and 9..14. They restored the samples
copy only at 28..30. Folding the GUIManager.h split restored both at most
fold points (work/naming/w32/gsearch.py).

kscan.py (k typedefs ahead of the unit) also mispredicted one unit.
ProCircuitProcsNearMisses.cpp matched at k = 0 through the probe, but a direct
compile gave DIFF. So this wave searched by direct compiles (trial.py and the
search scripts) rather than by kscan tables.

### Proof

work/naming/w32/prove.sh a3, from 18acf8e7 to the final tree, over every
unit whose closure reaches a changed file: 230 units. The map is empty: no
decorated name changed.

| Verdict | Units |
| --- | --- |
| IDENTICAL | 183 |
| IDENTICAL-COMDAT-ORDER | 7 |
| NAME-ONLY-LABELS | 40 |
| NAME-ONLY | 0 |
| DIFF | 0 |

The seven IDENTICAL-COMDAT-ORDER units are:

- DlgProcsNearMisses.cpp and ProCircuitProcsNearMisses.cpp;
- Group4_DlgMain.cpp and Group5_PCBailoutDlg.cpp;
- bikerace.cpp, dlgprocs.cpp and ProCircuitProcs.cpp.

Negative control (negcontrol.sh, negmutate.py): two wrong edits were made in
the new tree only.

- dlgprocs.cpp: the ghost settings copy read `ghostRaceSettings + 1`.
- CarProcedural.cpp: ReadPath got `carModel->nodeName + 1`.

Both units gave DIFF, in the `.text` bytes of
`?HandleEvent@SinglePlayerDlg@@` and `?Create@CarProcedural@@`.

Pins: one digest changed. test_terrain_connections pins `?Load@Terrain@@`
with its relocation names. The EH label moved from `$L6435` to `$L6468`, and
the 2117 body bytes and the other 64 relocation records are unchanged
(work/naming/w32/loadpin.py compares the proof objects). It was repinned with
a comment (pinmods.py: 2 digests, 1 module).

Tests: work/naming/w32/pick_tests.py selected 99 modules. It picked them by
the changed files' basenames, the removed spellings and the non-IDENTICAL
proof units. 98 passed at first; test_terrain_connections failed on the pin
above and passes after the repin.

The full suite (`python -m unittest discover -s tests`, with VC6_ROOT and
MCM2_EXE set) ran 675 tests, with 12 skipped. The one failure is the
worktree-only test_emu_diff case vehicle_simulate_frame (retail_faults 50),
which fails the same way at the base. tools/static_check.py passes once
docs/STATUS.md is regenerated: canonical source lines went
from 112,999 to 113,222, and config/decompilation_progress.json is
unchanged. The EOL check (work/naming/w32/eolcheck.py, now strict CRLF)
finds every edited file still CRLF.

### Left for wave 33

- Splits reverted or trimmed for the counter (see above):
  - KrustyUI `field_0x674`;
  - EventKrustyBikeView `field_0x0bc` and `field_0x109`;
  - GridTerrain `field_0x01c` and `field_0x044`;
  - DDSurfaceDesc `field_0x28`;
  - BikeRaceKrustyBikeView `field_0x048`;
  - ProCircuitRacerResultView `field_0x30` (aiIndex);
  - GuiControlView backgroundBrush.
- Held from Wave 31 and not retried: DDSurfaceDesc2 `field_0x1c` and the first
  three DDCOLORKEYs, and EcoCameraView `field_0x188`.
- VehicleWheel `secondaryAux`/`primaryAux` stay `int`. The retype changes
  ApplyShockForces and breaks the wheel_attachment fixture.
- Not split, because the evidence is uncertain:
  - KrustyUI `field_0x4ac`;
  - the MorphBastard channel `field_0x5c`;
  - EventManager `field_0x444` (later typed `EventAiRacerRecord aiRacers[11]`).
- src/krusty2/KrustyBikeTypes.h still spells the KbMorphMod
  LoadParameterFile parameter `void* a`. That header is in the closure of the
  concurrent KrustyBike matching work.
- The concurrent matching units reach headers this wave edits. The lead
  should re-prove them after merging, because each declaration moves their
  counters:
  - FollowCam.cpp, NetThread.cpp, PCAudio.cpp, uiinfo.cpp and
    Group3_KrustyBike.cpp reach KrustyUI.h and RaceView.h (+6);
  - KrustyBikeCamera.cpp also reaches VehicleCamera.h (+13);
  - gameui.cpp also reaches GUIManager.h (+53) and MediaControl.h (+6).
  - GR_BitString.cpp, FileStream.cpp, Motnctrl.cpp and GraphicsTest.cpp reach
    none.

## VisibilityClipper views retired (2026-11-25)

| Old | New | Tier | Evidence |
| --- | --- | --- | --- |
| `EcoVisibilityClipperView::SphereInFrustum` | `VisibilityClipper::SphereInFrustum` 0x0052fbb0 | 2 | Same pointer cell 0x00575a98 and VA; the link alias is gone. Proof: 43 units, no game-object byte change. |
| `CubeVisibilityClipperView`, `FollowCameraVisibilityClipperView`, `OverlayVisibilityClipperView` | removed | 1 | No users left; their calls already name `VisibilityClipper` methods. Overlay's `float* depth` was wrong: 0x0052f340 stores a dword code (`mov [eax], esi` at 0x0052f4b5). |
| `SoultreeLoadDesc` (D3DIMSoultreeCharacter.h), `desc`, `loadDesc` | `LightManager`, `lights`, `loadLights` | 2 | Every caller passes its scene's `lights`; the loaders hand it to D3DIMSoultreeObject::LoadModel's light-manager argument, and the only read, +0x25 bit 0, is GameObject::isEnabled (it selects SetUseLighting(1)). Applies to LoadCharacter, CollisionCharacter::Load, both LoadPhysicsModel slots, Vehicle::LoadVehicle and Bike::LoadBike; the podium view's +0x7c is the same LightManager*. |
| `BikeA5C8` (BikeLoaderRecord.h), `LoadDescCopy`, `PodiumTextureContextView`; the loaders' `int loadInfo`/`options`, Bike `info`/`loadInfo`, `loadInfoCopy`, Scene `int modelTextures` | `TextureContext` (`const TextureContext* textures`, `loadTextures`, `modelTextures`) | 2 | Every caller passes a texture context: BikeRace and KrustyBike their `textures`, KrustyUI its garage copy and Game+0x1c's block, the podium its local one, BaseQuarryEvent its `modelTextures` through Scene::Load. D3DIMSoultreeCharacter slot 11 copies its 0x18 bytes to +0x208, Bike::LoadBike to +0x5c8, and both slot 40s forward it to D3DIMSoultreeObject::LoadModel (still `int options`, like CarProcedural::Create's). Applies to LoadCharacter, CollisionCharacter::Load, both LoadPhysicsModel slots, Vehicle::LoadVehicle, Bike::LoadBike and Scene::Load/ReadStaticModels/ReadAnimations. Proof over 186 units: identical or name-only. Game+0x1c stays six members: one TextureContext member moves TrackGame::Startup and ManagedTextureGroup::DrawSelection (both exact) out of their declaration-count windows. |
| D3DIMSoultreeObject::LoadModel `int lights, int options`; the same pair in ArcadeObject::Create, CarProcedural::Create, RunwayLights::SetupLights, VisualCue::LoadVisualCue, NumberObjectManager::SetupDigits and BonusObjectManager's SetupCounter/LoadDigitModels/CreateFrameNode; BaseQuarryEvent/NationalRace::Create3DObjects `int value` | `const LightManager* lights`, `const TextureContext* textures` | 2 | LoadModel stores the first at +0x1bc (the LightManager the shading modes light with) and copies the second's six dwords to +0x248 and its manager to +0x240. Every creator forwards both unchanged; BaseQuarryEvent passes `&modelTextures` to Create3DObjects, which hands it to the visual cue and the runway lights. +0x248 stays `int textureOptions[6]` (the materials' Attach casts it). Proof over 75 units: identical or name-only. |
| FontTexture::Load, TextService::Create and Overlay::Attach `int textureContext`; ParticleManager slot 27 `int lights` and its +0x2054 `int lightManager` | `TextureContext* textures`; `LightManager* lights`, `lightManager` | 2 | FontTexture::Load hands its argument to TerrainLoadTexture's TextureContext* (it was reinterpret_cast there); TextService and Overlay forward it unchanged and every caller passes 0. BaseQuarryEvent passes its LightManager to the particle manager, which keeps it for slot 14's LightManager::LightVertices. Proof over 35 units: identical or name-only. |
| D3DIMSoultreeObject +0x248 `int textureOptions[6]` (and the motion controller's ModelObject view `char textureOptions[0x2c]`) | `TextureContext textureOptions` | 2 | LoadModel copies its TextureContext there and CopyFrom copies it whole; every SoultreeMaterial::Attach call and the LOD copy's LoadModel take its address. D3DIMSoulTree.h includes TextureLoader.h; the struct copies replace the memcpys. Proof over 71 units: identical. |
| Scene::Load/ReadStaticModels `int particleManager, int textureManager` (ReadAnimations `int textureManager`); BaseQuarryEvent `void* particleManager`; LightEmitter::Create `int a9, int a10` | `ParticleManager*`, `TextureMapManager*`; `ParticleManager* particleManager`; `TextureMapManager* flareTextures, const char* flareName` | 2 | BaseQuarryEvent constructs the ParticleManager and passes it with g_TrackGame->textureManager to Scene::Load; ReadStaticModels hands the first to every ParticleEmitter::Create and LoadPhysicsModel. LightEmitter::Create never reads a9/a10; Scene::Load's lights pass the lens flare's texture manager and texture name there. Proof over 44 units: identical or name-only, except that CreateRacers' declaration-count window returns to retail's order (13,400). |
| BikeRace::Create `void* particles`, BikeRace +0x54 `int particleManager`, KrustyBike::Load `int particles` | `ParticleManager*` | 2 | BaseQuarryEvent passes its ParticleManager to BikeRace::Create, which keeps it at +0x54 and forwards it to every KrustyBike::Load; Load hands it to Bike::Load as the emitters' manager. Proof over 35 units: identical or name-only, except that CreateRacers' declaration-count window swaps xor edi/mov ebx again (13,394). |
| `BikeParticleEmitterView`, `BikeDustEmitter`, `BikeDirtChunkEmitter`, `BikeSteamEmitter` (Bike.h); `VehicleSparkEmitter` (Vehicle.h) | `DustParticleEmitter`, `DirtChunkParticleEmitter`, `SteamParticleEmitter`, `SparkParticleEmitter` (ParticleEmitters.h) | 1 | Bike's loader and LoadVehicle construct the real classes (constructors 0x004b8a00, 0x004b8df0, 0x004b9f40, 0x004b9830) and only reinterpret_cast them to the views, which repeated their sizes, slot 27 and the +0x60/+0x78 fields. Bike +0x728..+0x730 and Vehicle +0x5ac take the real types; slot 27 gets the physics base's +0x124 manager cast to ParticleManager*. Proof over 32 units: identical. |
| StatsOverlay::LoadPanel / ChatOverlay::Setup `void* camera`, RadarOverlay::LoadMap `int camera`, StatsOverlay::SetStatsSource `int source` | `InstrumentKrustyBikeCameraView*`, `ChatKrustyBikeCameraView*`, `RadarKrustyBikeCameraView*`, `StatsBikeRaceView*` | 2 | Each body only cast the argument to the view it stores in a member, as InstrumentOverlay::Setup already took its view; the cast moves to QuarryStuntEvent.cpp's calls. The camera is the race's KrustyBikeCamera, still seen through per-reader views. Proof over 12 units: names only. |
| `BikeA5C4` (Bike.h), `KbA5C4` (KrustyBikeTypes.h); Bike +0x5c4 `BikeA5C4* riderCharacter` | `D3DIMSoultreeCharacter* riderCharacter` (`c_0xc` -> `motionStopped`, `+0x10` -> `motionTime`, `c_0x1a0` -> `modelNode`) | 1 | Bike's loader (line 0x583) stores `new D3DIMSoultreeCharacter` there, and every view member is that class's own (Character +0xc/+0x10, D3DIMSoultreeCharacter +0x1a0, Character's FindMotion/SetMotion/ApplyMotionAtPhase/ApplyMotionBlendAtPhase/ApplyRestPose, already bound under Character). About 80 casts through Character*, SoultreeObject* and the views go. Proof over 23 units: identical apart from goto-label counters. |
| `BikeA34` / `BikeA1A0` (Bike.h; `r_0x1a0`, `d_0x140`), unused `BikeA128`, Wrecker.h `typedef D3DIMSoultreeCharacter UnknownWreckerCharacter` | `D3DIMSoultreeCharacter::modelNode`, `SoultreeObject::firstChild`; `D3DIMSoultreeCharacter` spelled directly | 1 | Wrecker::character (+0x34) is already the D3DIMSoultreeCharacter alias, so the views over it are that class's +0x1a0 modelNode and SoultreeObject's +0x140 firstChild. The proof over 52 units leaves Bike.cpp, KrustyBike.cpp and RaceStatus.cpp identical apart from goto-label counters. BikeRace::CreateRacers (nonexact) moves back to retail's XOR EDI/MOV EBX window (13400; docs/BIKERACE.md). |
| Bike.h `BikeElem` (`h_0x4`, `h_0xa4`), `BikeA38` (`n_0x64`, `n_0xe4`), `BikeA1F4` (`i_0xbe8`) | `CollisionPoint` (`ownerNode`, `inContact`); `Wrecker::collisionModel` (`ownerType`, `terrain`); `Terrain::field_0xbe8` | 1 | ClearCrashState walks collisionPoints, which hold the CollisionPoints AddCollisionPoint registers. CreateWrecker writes through the already-typed ConstraintMethodCollisionModel. UpdateCrashState reads the same +0xbe8 header dword Terrain::Load fills and FollowCamera tests. Bike.cpp includes Terrain.h. Proof over 23 units: identical apart from goto-label counters. |
| Bike.h `BikeA640` (`steerValue`, `l_0x4`, `l_0x8`); Bike +0x640 `BikeA640* steerAxis` | `VehicleSmoother` (`smoothedValue`, `timeConstant`, `blendFactor`); constructor `VehicleSmoother(float tc, float value = 0.0f)` | 2 | Same 0x14 layout and the same inline five-store constructor as Vehicle's two smoothers, and Bike's BikeSteerToward is Vehicle's VehSmooth term for term. Only the initial value differs, so it becomes a defaulted argument. Proof over 32 units: identical apart from goto-label counters. The +0x644 rate-limited smoother (BikeA644) has a different shape and stays. |
| Bike.h `BikeQ` (`q_0x98`, `q_0xc0`, `ClampAndStepAlong`, `ClampAndStep`); BikeWheel `BikeQ* secondaryAux` / `primaryAux` | `RotatingShock* secondaryAux` / `InlineShock* primaryAux` (`Shock::length`, `InlineShock::axis`, `InlineShock::ClampAndStep`, `RotatingShock::ClampAndStep`) | 1 | Bike's loader passes the RotatingShock as AddWheel's secondaryAux and the InlineShock as its primaryAux. BikeAI's look-ahead step calls the Shock.cpp bodies, so the bring-up copies in Group3_KrustyBikeAISupport.cpp go, and BikeAI binds the Shock names. The emu cases now check Shock.cpp. SimulateAIFrame's bytes are identical; only the two callee names change. |
| Bike.h `BikeGlobal_0056e26c` (`g_0x2f0`) | `g_TrackGame->frameTime` (`Game::frameTime`, +0x2f0) | 1 | Bike::ApplyPendingRespawn counts the crash timer down by the global game's +0x2f0, the same field DropTextOverlay::Tick and the network timers add. Bike.cpp includes TrackGame.h. Proof over 19 units: identical apart from goto-label counters. Bike.h's `BikeA5F8` handlebar contacts stay a view: they are CollisionPoints (tests/fixtures/bike_contact_compare.cpp), but CollisionPoint declares +0xb4 `contactState` as float where Bike stores the integer 2. |
| CollisionPoint `float impactPosted` / `slidePosted` / `scrapePosted` / `contactState` (+0xa8..+0xb4) | `int` | 2 | Every writer stores 0, 1 or 2 (the inline constructor, Tire, SoultreePhysics slots 30/31, Bike's handlebar contacts), slot 13 compares contactState with 2, and the SoultreeContact view types all four int. Proof over 22 units: identical. |
| Bike.h `BikeA5F8` (`point`, `axis`, `active`, `state`); BikeCore `int tailContact` | `CollisionPoint` (`worldPosition`, `surfaceNormal`, `inContact`, `contactState`); `CollisionPoint* tailContact` | 2 | The loader stores AddCollisionPoint's results at +0x5f8/+0x5fc/+0x600; the view's offsets are CollisionPoint's. IntegrateSteerTorque casts the CollisionVec3 members to Vec3 at the use site. Proof over 23 units: identical apart from labels. |
| Bike.h `BikeWheelFrame` (`axis`) | `SteeringControl` (`axis`) | 2 | BikeWheel+0x1c0 is the Tire's MovingPart ownerRef, and the loader passes `steered[i] ? steerState : 0` (a SteeringControl) for it; IntegrateSteerTorque reads its +0xc axis. Proof over 19 units: identical apart from labels. |
| BikeRace.h `BikeRaceWreckerView`, `BikeRaceRaceSoundView`, `BikeRaceGridEntryView`, `PickPhysicsObjectView`, `PickSceneStaticModelView`, `PickCollisionCharacterView`, `PickProceduralObjectView` | `Wrecker`, `RaceSound`, `GridEntry`, `SoultreePhysicsObject`, `SceneStaticModel`, `CollisionCharacter`, `CarProcedural::bodyCollider` | 2 | Offset probes line up every member the views named; GridEntry gains `char racerIndex` (+0x05, SelectGamePicProcs' name; retail 0x00522cd0 copies the whole dword). Proof over 121 units: identical apart from labels and COMDAT order. |
| ConstraintTypes.h `ConVec3` | `Vec3` (Vec3.h) | 2 | Same 12-byte x/y/z value; the constraint unit, its wrecker caller and the scene routes use Vec3, and six ConVec3 link aliases go. ApplyContactImpulse's inline helpers return the `ConstraintVec3Call` view (the out-of-line ctor at 0x00404e60; the shared `Vec3Call` since W5 S7) so they stay inline; the proof is identical apart from names and relocations that resolve to the same retail addresses. |
| ConstraintTypes.h `ConNode`, `ConMatrix`, `ConStaticVec3`, `ConBody` (header deleted) | `SoultreeObject`, `Matrix4`, `Vec3`, `PhysicsBody` | 2 | ConNode had no data members and its three methods are SoultreeObject's (bindings already present); ConBody's vtable 0x00556e0c (44 slots, slot 43 0x004cbed0) and its field offsets 0x154..0x234 are PhysicsBody's; the ConStaticVec3 statics are plain `static const Vec3`. Three link aliases go (49 -> 46). ConstraintMethodCollisionModel and wrecker objects identical with relocations resolved through the bindings; the 22 other includers identical. |
| Krusty3DObjects.h `NumberBikeRaceView`, `NumberKrustyBikeView`, `BonusBikeRaceView`, `CueTrackGameView`; TrackOverlay.h `StatsBikeRaceView`, `ChatBikeRaceView`, `NameOverlayEventView`, `OverlayTerrainView` | `BikeRace`, `KrustyBike::offTrackTime`, `TrackGame` (mode.raceSettings.eventType/tagBall, bajaEnduroEvent, tagEvent, renderTarget, uiInteractionBlocked), `Terrain` | 2 | Every named member lines up by offset (probe_k3d/probe_trackoverlay). CueTrackGameView's `cameraMode` (+0x2d74) is the race settings' eventType. VisualCue::Tick keeps the event casts at the use site: small `static inline` accessors moved its x87 operand order (strict 401 -> 377). Proof: identical apart from symbol renames, label numbering and the CreateRacers window. |
| Duplicate declarations of `ChatMessage` (SelectGamePicProcs.cpp), the DirectPlay destroy-player message (now DirectPlayMessages.h), `RunwayLights` (NationalRace.cpp) and the one-method `Terrain` views (ObjectPlacement.cpp, Group1_SoultreeProbe.cpp) | the owning headers (TrackOverlay.h, DirectPlayMessages.h, Krusty3DObjects.h, Terrain.h) | 2 | Same layouts and signatures, so no mangled name changes; proof over 9 units identical apart from labels. |
| Duplicate declarations of `Vegetation` (EventManager.cpp), `EcoSystem` (QuarryEvent.h), `CollisionObject` (EcoSystem.h; `shapeData` -> `shape`), `NormalDistribution` (EcoSystem.h and NormalDistribution.cpp), `D3DIMSoultreeShadow` (SceneManager.h), `VisibilityBoxVertex` (VisibilityQuadTree.cpp, Group1_Globals.cpp), `ParameterBlock` (soultree.cpp), `QuadTree` (PlacementQueries.cpp), `TypeRegistry` (5 units), `GameObjectIterator` (3 units) | the owning headers; new `krusty2/NormalDistribution.h` (retail TU krusty2\NormalDistribution.cpp) and `VisibilityBoxVertex` in VisibilityQuadTree.h | 2 | Same layouts, sizes and signatures, so no mangled name changes. NormalDistribution::Lookup keeps the definition's parameter names (mean, value, sigma). Proof over 37 units identical apart from labels and the CreateRacers window. |
| `CursorUIAnimView` (GUIManager.h) | `UIAnim` (GameUi.h) | 2 | The cursor animation is the dialog's "MouseCursorAnim" or a control's "MouseAnim" section object, a UIAnim (retail stores at UIDialog+0x95c / UIControl+0x180 feed GUIUser::SetCursorAnimation 0x00487fb0 -> GUICursor::SetAnimation 0x00485150 -> UIAnim::AdvancePastSounds 0x004730b0). `UIControl::mouseAnim` is now a `UIAnim*`. Two mangled names change (SetAnimation, SetCursorAnimation); proof over 59 units identical apart from those names and labels. |
| `GroundFogCacheOwner` (GUIManager.h), `GridVertexLighter` (Griddraw.h) | `GroundFogableObject` | 1 | RTTI gives Terrain and EcoSystem a nonpolymorphic GroundFogableObject base at +0x2c; constructor 0x004aae20 stores its one dword and Terrain's own fields start at +0x30. 0x00484f10 caches the "GroundFog" object in that dword, so it is `GroundFogableObject::FogVertices` (method name provisional). The fog's `GroundFogRenderTargetView`/`GroundFogCameraView` are `RenderTarget` (+0x08 currentCamera) and `Camera` (+0x170 eyePosition). The Group1_GridVertexLighter.cpp bring-up forwarder is gone; Griddraw casts its GridVertex* at the two call sites. Proof over 89 units identical apart from the FogVertices name and labels. |
| `VehicleCameraVehicleView`, `VehicleCameraWheelView` (VehicleCamera.h), `BikeCameraBikeView`, `BikeCameraRiderView`, `BikeCameraWreckerView`, `BikeCameraPhysicsRigidBodyView` (BikeCamera.h), `KrustyBikeCameraKrustyBikeView`, `KrustyBikeCameraBikeWheelView` (KrustyBikeCamera.h) | `Vehicle`, `Tire`, `Bike`, `D3DIMSoultreeCharacter`, `Wrecker`, `PhysicsRigidBody`, `KrustyBike`, `Tire` | 2 | The cameras' followed racer (+0x394 vehicle, +0x3b0 bike, +0x3b4 krustyBike) is the KrustyBike BikeRace hands to StartFollowing; every view field sat at a member of the same offset. The wheel list +0x53c is Vehicle wheelList/wheelCount/auxWheelCount, read as Tires like Bike.cpp's `(Tire*)wheelList[i]` (slot 35's PickCameraWheel becomes a static inline in VehicleCamera.cpp; its +0x2a8 test is Tire::engine). VehicleCamera.h includes VehicleCore.h because the inline IsSubjectCrashed reads crashState; Vec3 members are cast to Vector3 at the use sites. RaceView.h's EventKrustyBikeView now types riderCharacter and wrecker as D3DIMSoultreeCharacter and Wrecker. Proof over 124 units identical. |
| `BikeRaceKrustyBikeCameraView` (BikeRace.h), `QuarryEventKrustyBikeCameraView`, `QuarryEventKrustyBikeView` (QuarryEvent.h), `QuarryLoadKrustyBikeCameraView`, `QuarryLoadKrustyBikeView`, `QuarryLoadRiderView`, `QuarryLoadWreckerView`, `QuarryLoadLodBikeRaceView` (QuarryStuntEvent.cpp), `InstrumentKrustyBikeCameraView`, `InstrumentKrustyBikeView`, `RadarKrustyBikeCameraView`, `ChatKrustyBikeCameraView` (TrackOverlay.h), `RaceSoundKrustyBikeCameraView` (RaceSound.h), `RaceStatusKrustyBikeCameraView` (RaceStatus.cpp), `VisualCueKrustyBikeCameraView`, `CueKrustyBikeCameraView` (Krusty3DObjects.h) | `KrustyBikeCamera`, `KrustyBike` | 1 | BikeRace+0x50 and BaseQuarryEvent+0x3c hold the race camera the loader builds with KrustyBikeCamera::KrustyBikeCamera 0x00497cb0; every view field sat at the FollowCamera/VehicleCamera/BikeCamera/KrustyBikeCamera member of the same offset. The camera members become public (BikeRace, the quarry loader, the overlays, the race sound and VCRDlg write them; access is not recoverable from the binary). Conflicting names took the camera's: followingRacer->vehicleMode, shadowCaster->targetCaster, followedBike->bike (+0x3b0), followedRacer->krustyBike (+0x3b4); the radar and visual cue read +0x3b0, the rest +0x3b4. StartFollowing and the three Target helpers become camera members (KrustyBikeCameraFollow.h, VehicleCamera.h). The instrument racer's names took KrustyBike's (gaugeValue->linearSpeed, position->finishPosition, lapsDone->lapCount, finished->hasFinished, trtTime->totalRunningTime, tblTime->timeBehindLeader). Retail widens +0x108 with movzx (InstrumentOverlay 0x00518940), so SoultreePhysicsBaseObject::airborne is `unsigned char`; VehicleCamera::vehicleMode is a byte (NextCameraTarget 0x0041f1d0 stores its int argument without normalising). Five mangled names change (RaceSound::Create, InstrumentOverlay::Setup, StatsOverlay::LoadPanel, RadarOverlay::LoadMap, ChatOverlay::Setup). Proof over 89 units identical apart from those names, labels and the CreateRacers declaration-count window. |
| `KbRace`, `KbRaceSub`, `KbRaceHandler`, `KbScoreBoard`, `KbSensor`, `KbRacer`, `KbGhost`, `KbGate`, `KbRaw3`, `KbTrackItem` (KrustyBikeTypes.h, BikeRaceHandlerView.h); KrustyBike +0x740 `KbRace* race`, +0x744 `KbGhost* statusNode` | `BikeRace* race` (`raceTrack` Track, `raceSound` RaceSound, `scoreBoard` BonusObjectManager*, `chatOverlay` ChatOverlay, `raceCamera` KrustyBikeCamera, `aiSettings[8..10]`, `startProbe`/`finishProbe.trackPos`), `RaceStatusNode* statusNode` (`RaceGate`, `TrackPos`, `TrackListItem`) | 2 | KrustyBike::Load takes `BikeRace* race` and stores it at +0x740 (BikeRace::CreateRacers passes `this`), so every view offset is a BikeRace member already named in BikeRaceCore.h. BikeAI calls the Track entries it was bound to (0x00516ca0..0x00518230) directly, and the Group3 forwarders are gone. +0x44 is the RaceSound object (`RaceSound::Create` in the setup), and 0x004e57d0 is its PlayScoreSounds. The empty 0x004de580 (`ret 0xc`, an identical-COMDAT fold) is called on that same object, so it is declared as `RaceSound::NotifyContactImpulse`. That is provisional: it could equally be a GameObject member. +0xbc is SetupCounter's BonusObjectManager, whose 0x0048d1e0 Krusty3DObjects.h already declares as ShowValue. |
| `TrackVec3` (Track.h); TrackSegment `pointX`..`edgeBZ` | `Vec3`; `point`, `edgeA`, `edgeB` | 2 | A plain three-float struct passed by value and pointer between Track and BikeAI, BikeRace, RaceStatus and Krusty3DObjects, whose arguments were already Vec3 or cast to it. Retail's out-of-line vector COMDATs match a D3DVECTOR-shaped type, and that shape compiles identically in every unit that includes Track.h (work/vecexp experiment; fold proof: 126 units, names and label counters only). TrackSegment's point triples are read as whole points (0x00518130, 0x00518230, IsInsideStrip). |
| `EventKrustyBikeView` (RaceView.h) `heading`, `previousSpeed`, `trackPoint`, `trackDirection`, `racerName`, `bikeView`, `networkPlayerId`, `aiIndex`, `loadInfo` | `savedYaw`, `prevSpeed`, `respawnPosition`, `respawnHeading`, `riderName`, `race`, `netId`, `loaderKind`, `loadTextures` | 2 | The racer view is a KrustyBike (+0x740 is the BikeRace that loads it), so its fields take the names the class already carries at the same offsets (SoultreePhysicsBaseObjectCore.h, BikeCore.h, KrustyBikeCore.h). RaceStatus writes the track point into +0x10c/+0x118, which KrustyBike respawns from. Renamed with tools/rename_members.py; the proof (130 units) is byte-identical. |
| KrustyBike `heapBufferA`, `heapBufferB` (KrustyBikeCore.h) | `float* lapStartTimes`, `float* gateTimes` | 1 | The loader callocs 100 and 600 floats (0x006fa, 0x00702), and RaceStatus indexes them by `lapCount % 100` and `gatesPassed % 600`. |
| `EventKrustyBikeView`, `EventBikeWheelView` (RaceView.h) | `KrustyBike` (KrustyBikeCore.h), `Tire` (Tire.h) | 1 | The view's racers are the bikes BikeRace loads (+0x38/+0x3c/+0x40, as `BikeRaceKrustyBikeView`), and after the field renames every view member was a KrustyBike member at the same offset. Retail fixes four member types the view had wrong: `lapCount` and `prevLapCount` are `unsigned short` (NationalRace::Tick 0x004aaa70, OrderByLapDistance 0x004e5f40 and RaceSound::Tick 0x004e3730 zero-extend +0x7a0; SimulateFrame 0x00496790 compares +0x7a0/+0x7a2 as 16-bit), `isRemote` is `unsigned char` (UpdateLapRace 0x004e63e0 zero-extends +0x735), `loaderKind` is `char` (RankRacers 0x0045e9d0 `movsx` +0x11c0), and `totalTrickTime` stays `float` through RacerResult and its message. Every function of the 136 reaching units compiles identically except CreateRacers 0x00419970, which returns to 13400/13428 (XOR EDI/MOV EBX at +538 in retail's order). |
| `EventBikeRaceView`, `EventKrustyVCRView`, `EventKbScoreBoardView` (RaceView.h); KrustyVCR `timePlayed` | `BikeRace` (BikeRaceCore.h), `KrustyVCR` (new KrustyVCR.h), `BonusObjectManager` (Krusty3DObjects.h); `recordedLength` | 1 | FindRaceView 0x0045d2f0 returns TrackGameViewOwner+0x34, the BikeRace each event builds, and bikerace.cpp already cast `this` to the view; every view member was a BikeRace member at the same offset. +0xbc is the BonusObjectManager whose ShowValue is 0x0048d1e0, and +0x1a0 the replay KrustyVCR. KrustyVCR+0x10c is stored by SaveRecording 0x0049c010 and returned by RecordedLength 0x0049c000 (InGameProcs shows it as the replay length). KrustyVCR moves to KrustyVCR.h for its own unit; including it emits the `??_H` vector constructor COMDAT that BikeRace.h units already carry. Dropping the three definitions moved FillFileList 0x004f17a0 out of its declaration-count window; retiring SelectGamePicProcs' `SelectGameGridEntryView` (identical to TrackGame.h `GridEntry`) restores it. Proof: 129 units, no code differences. |
| KrustyVCR +0xdc..+0xf8c (`magic`, `version`, `description`, `recordedLength`, `raceSettings` bytes, `KrustyVcrGridEntry`, `racerCount`, `racers`), KrustyUI +0x4b4..+0x1364 (`ghostDescription`, `ghostLengthSeconds`, `ghostRaceSettings`, `KrustyUIGridEntryView gridOrder`), dlgprocs.cpp `ReplayTapeHeader`, DlgProcs.h `KrustyVCRHeader` | `KrustyVCRHeader` (new KrustyVCRHeader.h) with a whole `RaceSettings` (new RaceSettings.h) at +0x34 and `KrustyVcrRacerRecord racers[11]` at +0x224; `KrustyVCR::header`, `KrustyUI::ghostHeader` | 2 | KrustyVCR hands +0xdc to the recorder as one 0xeb0-byte block (0x0049bf10 Start, 0x0049c010 CloseFile), the file dialogs read 0xeb0-byte headers (0x00454640, VCRtape.dat in 0x004507a0) and SPEventDlg::SyncValues copies one whole to KrustyUI+0x4b4. 0x0049bf10 copies 0x1ec bytes of TrackGame+0x2d70 to +0x34, so the header's settings are a RaceSettings; the per-view names map onto it (laps -> raceSettings.lapCount, trackIndex -> trackNumber, eventNumber -> gateSeed, riderName/engineSize/fourStroke -> racers[0].name/engineSize/fourStroke). GridEntry and RaceSettings move from TrackGame.h to RaceSettings.h so KrustyUI.h can hold the header (TrackGame.h includes KrustyUI.h first). The header gets its own file because KrustyVCR.h pulls in Recorder.h/windows.h. Proof (vcrh1, 126 units): no differences besides SendStartMessage 0x004f2340 (an existing near miss, 934 -> 935 positions) and TrackGame::Startup 0x00520ab0 leaving its declaration-count window. |
| `TrackGameRaceGateView`, `UnknownTrackGameViewEntryTarget` (TrackGame.h) | `RaceGateObject` (+0x58 `marker`), `RaceGateMarker` (RaceGateEvent.h) | 2 | TrackGameViewOwner+0x420 is RaceGateEvent+0x420, the gate list BuildNodeList 0x0041d170 walks as RaceGateObject; SelectLapGates 0x00404df0 tests the object at +0x58 and writes its +0x44. Dropping the duplicate also returns TrackGame::Startup to its window. Proof (vcrh2, both rows, 129 units): no code differences. |
| `VisualCueKrustyBikeView`, `RunwayKrustyBikeView`, `VisualCueBikeRaceView`, `BonusSoultreeObjectView`, `BonusBikeWheelView`, `BonusKrustyBikeView`, `CueGateKrustyBikeView`, `CueBikeRaceView`, `CueCourseGate`, `CueCourseEventView`, `CueTagCameraView`, `CueTagBallView`, `CueTagEventView` (Krusty3DObjects.h), `VisualCueRenderTargetView` (Krusty3DObjects.cpp) | `KrustyBike`, `BikeRace`, `SoultreeObject`, `Tire`, `KrustyBikeCamera`, `RaceGatePose`/`RaceGateEvent`, `TrackGameViewOwner`, `RenderTarget` | 1 | VisualCue's race is the BikeRace QuarryStuntEvent passes (0x00417c30's object; CollectRacers calls BikeRace::NextBike 0x004204e0), and NationalRace hands RunwayLights its race's localRacer; every racer view field was a KrustyBike member at the same offset (respawnPosition/respawnHeading +0x10c/+0x118, race +0x740, statusNode +0x744, onTrack +0x78c, hasFinished +0x7a4, lapGate +0x7b8, crashState +0x444, modelNode +0x3bc, rearWheel +0x5f4 whose Tire rollDirection is +0x230). The cue's tag/course reads are TrackGame+0x560/+0x568 as TrackGameViewOwner (raceView +0x34, raceCamera +0x3c, followedRacer +0xa8, ball +0xdc) and the gate centers as RaceGateEvent::gateSources (+0xd8); the camera's +0x25 bit 0 is GameObject::isEnabled (VisualCue becomes a GameObject friend) and its +0x3b4 KrustyBikeCamera::krustyBike. The Group1_VisualCueViews.cpp forwarder for SoultreeObject::GetPosition goes. Three mangled names change (RunwayLights::SetRacer, VisualCue::LoadVisualCue, VisualCue::CollectRacers). Tire.h and CollisionPoint.h include their siblings by relative path so Krusty3DObjects.cpp needs no krusty2 include directory. Proof over 360 units: identical apart from those names, labels, Tire.cpp's `.file` records and one test harness function. Retiring only the racer views moved CreateRacers 0x00419970 to 13394; retiring the Cue* event views as well returns it to 13400. |
| `ChatSoultreeObjectView`, `ChatKrustyBikeView` (TrackOverlay.h), `RadarBikeRaceView` (TrackOverlay.cpp), `SelectGameRaceSettingsView` (SelectGamePicProcs.h) | `SoultreeObject`, `KrustyBike`, `BikeRace`, `RaceSettings` | 2 | ChatOverlay+0x16c holds what BikeRace::NextBike returns, so its racers are KrustyBikes: the name tag reads modelNode (+0x3bc) `hidden` (+0x14c), Vehicle driveForceScale (+0x4a4), riderName (+0x5e0) and finishPosition (+0x784). RadarOverlay's +0x12c is already a BikeRace and its +0x48 is raceTrack. The dialogs' settings view is TrackGame+0x2d70 = mode.raceSettings field for field (laps -> lapCount, minutes -> timeLimitMinutes, opponents -> aiRacerCount at +0x24). Retiring the two TrackOverlay.h views alone moves FillFileList 0x004f17a0 (2258 -> 2254, a declaration-count window); retiring the settings view too returns it to 2258. No mangled names change. |
| `PodiumSceneEnvironmentView`, `PodiumSceneView`, `PodiumBaseQuarryEventView`, `PodiumStartGateView`, `PodiumBikeRaceView`, `PodiumRiderView`, `PodiumKrustyBikeView` (EventManager.cpp); `PODIUM_OWNER`, `PODIUM_VIEW` | `SceneEnvironment`, `Scene`, `BaseQuarryEvent`, `CollisionCharacter`, `BikeRace`, `D3DIMSoultreeCharacter`, `KrustyBike` | 2 | EventManager::CreatePodiumScene 0x0045d480 casts FindRaceMode() once to BaseQuarryEvent and reads its members directly: eventScene +0x2c (podiumPosition +0x8c, podiumDirection +0x98, environment +0xa4 terrainBreadth +0x398, soundGroup +0xc4), raceView +0x34 (raceTerrain +0x4c, startGate +0x64 modelNode +0x1a0), lightManager +0x7c, opaque/alphaTextureGroup +0x94/+0x98; racers are KrustyBike finishPosition +0x784 and riderCharacter +0x5c4 (its modelNode read as a D3DIMSoultreeObject for materialTable). EventManager.cpp now includes SceneManager.h and CollisionCharacter.h. Proof: EventManager.obj identical. |
| `AuralScapeSceneEnvironmentView`, `AuralScapeSceneView` (AuralScape.h); `QuarryLoadPhysicsObjectView`, `QuarryLoadTerrainView` (QuarryStuntEvent.cpp) | `SceneEnvironment`, `Scene`; `SoultreePhysicsObject`, `Terrain` | 2 | AuralScape+0x94 `reverbOwner` is the event Scene: the reverb reads environment (+0xa4) enviroID[zone] (+0x410). The quarry loader 0x004de590 walks Scene static models whose +0x08 physicsObject is already a SoultreePhysicsObject*: it stores the event terrain in its +0x1f4 `terrain` (declared SoultreeProbe*, so cast) and copies Terrain::gridCellSize (+0x40) into `terrainScale` (+0x1f8), then calls its collisionObject (+0x128). Proof: AuralScape, QuarryStuntEvent and the two other units reaching AuralScape.h identical. |
| `BikeRaceRiderView` (BikeRace.h) | `CollisionCharacter` | 2 | BikeRace::Tick 0x0041d2b0's scene-animation loop reads entry->character (a CollisionCharacter*) +0x1a0 modelNode and casts it to D3DIMSoultreeObject at the use site. `LodBikeRaceView` was unused and went with the next slice (retiring it alone with the rider view moved CreateRacers 0x00419970 out of its accepted 13400 window, a declaration-count effect). race_detail_compare.cpp's rider oracle uses D3DIMSoultreeCharacter (modelNode +0x1a0). Proof: BikeRace.obj and every other unit reaching BikeRace.h identical. |
| `LodBikeRaceView` (BikeRace.h), `TrackRecordUIListBoxView` (TrackRecordDlg.h), `MorphBastardSoultreeView` (MorphBastardModifier.h), `VehSceneNodeView` (Vehicle.h) | -, `UIListBox`, `D3DIMSoultreeObject`, `SoultreeObject` | 2 | LodBikeRaceView and VehSceneNodeView had no users (SoultreeObject declares SetAxesPtr 0x004fbd70). TrackRecord 0x00520390 already holds the LstTrack control as the UIListBox it casts FindControl's result to, so slot 66 is UIListBox::ReportClick without a view. MorphBastardModifier::ModifyMesh 0x004a4c60 draws the mesh unchanged while the object's currentLod (+0x27c) is nonzero; MorphBastardModifier.cpp now includes D3DIMSoulTree.h. Proof: all 50 units reaching the four headers identical; CreateRacers stays at 13400. |
| `SoultreeSlot1f0`, `SoultreeFlagBlock` (SoultreePhysicsContact.h), `VehicleTrackView` (Vehicle.h), `KbTrackA`, `KbTrackB`, `KbPartList`, `KbPart`, `KbPartObj` (KrustyBikeTypes.h); `TrackGameTagBallView` (TrackGame.h) | `Scene`, `SceneEnvironment`, `Scene`, `Scene`, `SceneEnvironment`, `SceneAnimationTable`, `SceneAnimation`, `CarProcedural`; `TagBall` | 2 | SoultreePhysicsBaseObject+0x1f0 `track` is the event Scene: Scene::ReadStaticModels 0x004ecd60 passes `this` to LoadPhysicsModel; Vehicle::LoadVehicle reads its +0x88 groundProbeMask (zero-extended, so Scene declares it unsigned char); slot 18 0x00502420 tests environment (+0xa4) generateDust (+0x400) by the contact material; KrustyBike reads environment terrainWidth/terrainBreadth (+0x394/+0x398) and walks the animation table (+0xb4: entryCount, 0x44-byte entries) skipping keyFramed (bit 3) entries and taking the CarProcedural (+0x08) bodyCollider (+0x3c). Mangled names now carry `PAVScene@@`. The tag ball's two views merge into TagBall (SetRecorder 0x004a9d10, asleep +0x10a, sceneObject +0x21c, recorder +0x708); Krusty3DObjects.cpp includes BikeRace.h for it. Retiring the SoultreeSlot1f0 name alone moved CreateRacers 0x00419970 out of its 13400 window; with the TagBall merge it stays. Proof: every renamed function identical byte for byte with relocations mapped (work/tmp-audit/renamecmp.py), all other units identical. |
| `GuiControlView` (GUIManager.h), `ProCircuitRacerResultView` (ProCircuitProcs.h) | `UIControl`, `RacerResult` | 2 | GuiControlView repeated UIControl's layout member for member (+0x2c..+0x1ec, slots 27-33) plus UIEditBox's tail; GUIUser's hover/focus controls and ToolTip::ShowControlToolTip 0x00486b10 now take UIControl, and the callers' casts go. UIControl declares LeaveHover/KillFocus with an int parameter, so GUIUser casts the next control at the call; MoveFocus 0x00487870 and EnableImeInput read acceptedCharacters and caretRect through UIEditBox. Mangled names now carry `PAVUIControl@@`. The pro circuit payout (ProCircuitProcs.cpp) reads EventManager's RacerResult directly: the view's racer/repairs/medical/stunts are playerId/repairDamage/injuryDamage/stuntEarnings. DialogUIAnimView (DlgProcs.h) and TrackGameUIDialogView (TrackGame.h) stay for now: every combination of retiring them with this fold moves CreateRacers 0x00419970, FillFileList 0x004f17a0 or AddCircuitRow 0x004d59a0 (work/tmp-audit/togglehdr.py). Proof: renamed functions identical with relocations mapped; all other units identical. |
| `TextureColorMapperView` (TextureMap.h) | `ColorMapper` (Quantize.h) | 2 | The view repeated ColorMapper's prefix (entries +0x10, entries555 +0x310, entries565 +0x510, indexFrom555 +0x710) and its getters 0x004de270/80/90. The palette argument's only producer is ColorMapper::LoadShared via Palette8+0x708 and TerrainLoadTexture (docs/LIGHTEMITTER.md#palette-lookup-table-getter-connections), so the Pixtrans converters, PCTextureMap::CreateSurface/LoadSurface, TextureMap+0x2c and Cube's texture loaders take ColorMapper*. The bring-up GetColors (src/bringup/Group2_TexturePalette.cpp) is gone; Quantize.cpp's body is the one at 0x004de270. Proof: renamed functions identical with relocations mapped. |
| `TerrainCellOwner`, `TerrainCellSection` (Terrain.h) | `GridNodeDrawData`, `GridBlockRange` (Griddraw.h) | 2 | TerrainCell+0x38 is the node's draw data: +0x121 bit 3 (`b3`, sixteen sections), +0x134/+0x138 vertex/index buffers, +0x13c/+0x13e counts, +0x144 AgeEntry and +0x17c the GridBlockRange records (`end` is the next section's vertex base). TerrainShadow::BuildShadowVertices (samples/physics/shadow/TerrainShadow.cpp) casts blockRanges and indexBuffer at the use. Retired together with TextureColorMapperView: that fold alone moves Terrain::Render3D 0x00506220 (3173 -> 3171 strict); with both, Render3D, CreateRacers, FillFileList and AddCircuitRow keep their counts. |
| `RecorderVCRFileView` (Recorder.h) | `VCRFile` (VCRfile.h) | 2 | VCRInterface+0xac is the VCR file: the worker thread calls VCRFile methods on it and reads its memory flag (+0x23c) for the poll interval. VCRInterface::Start 0x004e7a90 takes and stores VCRFile* (mangled `PAVVCRFile@@`); KrustyVCR::OpenRecording and the worker drop their casts. |
| `CubeTextureContextView` (Cube.h) | `TextureContext` (TextureLoader.h) | 2 | The view was TextureContext's head: manager +0x0 and the group taking ManagedTextures +0x4 (`opaqueGroup`). Cube::LoadTexture 0x0043d460 already handed the same pointer to PCTextureMap::LoadSurface as its TextureContext*, and QuarryStuntEvent passes its TextureContext skyTextures to SkyCube::Create; both casts go. |
| `KbXform` (KrustyBikeTypes.h) | `SoultreeObject` (SoultreeObject.h) | 2 | KrustyBike::ApplyWorldTorque cast `modelNode`, already a `SoultreeObject*`, to call 0x004fd710; that address is `SoultreeObject::WorldToLocalDirection` (strict-exact, soultree.cpp). The call is now a plain member call; the pointer and reference parameters pass the same address, and the unit is identical with the mangled name mapped. |
| `TerrainShutdownObject` (Terrain.h) | `GridNode` (Griddraw.h) | 2 | Terrain::heightField (+0x44) is the quadtree root Load allocates as a DrawableGridNodeSharedTextures. LookupCell 0x00484d70 is GridNode::FindLeaf (exact), slot 1 is GridNode::IntersectSegment 0x00483d40 and GetCellCorners 0x00483910 is GridNode's. The member is typed `GridNode*`: retail's Terrain::CastSegment 0x00506e90 (exact) keeps the end-point ClipZ out of line only when the slot-1 call carries no conversions, so it is not reached through a DrawableGridNode pointer (no derived-to-base `this` conversion), takes non-const vectors and receives outNode/outX/outZ uncast. Those three parameters are now `GridNode**`/`int*`/`int*` on both functions. The draw and release calls cast down to DrawableGridNode. |
| `TerrainCell` (Terrain.h) | `DrawableGridNode` (Griddraw.h) | 2 | Every offset the shadow code reads is DrawableGridNode's: +0x08 `key` is `parent`, +0x24/+0x26 the grid position, +0x38 `owner` is `data` (GridNodeDrawData), +0x40 `childMask`. TerrainShadow::NeedsShadowRender now takes the leaf from FindLeaf and climbs to `parent`. |
| `GridVec3` (Griddraw.h) | `TerrainVec3` (broadphase/TerrainVec3.h) | 3 | The same shape (three floats, the same two constructors). Terrain passes its TerrainVec3 segment and normals straight to IntersectSegment and GetCellCorners, which removes the boundary casts; TerrainVec3 now has its own header, which both Terrain.h and Griddraw.h include. |
| `FollowCameraTerrainView` (FollowCamera.h) | `Terrain` (Terrain.h) | 2 | FollowCamera::subject (+0x240) and AuralScape::groundSubject (+0x98) are the Terrain: SetSubject 0x00463600 copies Terrain::gridCellSize (+0x40), slots 43/44 test Terrain's +0xbe8, and every ground query through it is Terrain::QueryGround 0x00507c10. QuarryStuntEvent passes BaseQuarryEvent::eventTerrain (a Terrain*) to both, uncast. The camera's QueryGround calls lose their reinterpret_casts. |
| `GroundFogView` (GUIManager.h) | `GroundFog` | 2 | GroundFogableObject::FogVertices 0x00484f10 finds the object with `FindByClassName(1, "GroundFog")`, which matches a GameObject's class-name list (+0x28) or RTTI name. No RTTI exists for it, so the literal is its class-list name. Members stay the four FogVertices reads. |
| `KrustyUIToolTipView` (KrustyUI.h) | `ToolTip` (GUIManager.h) | 2 | GUIUser::userToolTip (+0xc0) is already a ToolTip*, and the view's only member, +0x5c, is ToolTip::enabled. krustyui.cpp and EventManager.cpp now include GUIManager.h (which includes GUIManagerCore.h) and write `enabled` through the ToolTip. KrustyUI::Create 0x004988a0 stays exact (1104) with its named tooltip local. |
| `Group3FollowRaceView` (the former src/bringup/Group3_FollowedRacer.cpp) | `BikeRace` (BikeRaceCore.h) | 2 | The race view at owner +0x34 is TrackGameViewOwner::raceView, a BikeRace whose +0x38/+0x44/+0xbc are localRacer, raceSound and scoreBoard. The bring-up re-reads it through that member at every use, as retail does. |
| `EcoTrackGameView`, `EcoVideoCardView` (EcoSystem.h) | `TrackGame` (TrackGame.h), `Game::renderTarget` (`RenderTarget` / `PCRenderTarget`) | 2 | The view's `display` at game +0x10 is not the video card: Game keeps the PCVideoCard at +0x0c (TextureMapManager 0x005116c4 `mov eax, [edx+0xc]`, then `[eax+ebx*4+0x14]` textureKindCost) and the render target at +0x10 (LoadModel 0x00456231 `mov edx, [ecx+0x10]`; 0x00456234 `test byte [edx+0x1c0], 8`; 0x00456256 `mov edi, [edx+0x28]`). So +0x28 is RenderTarget::surfacePixelFormat, the format the other texture loaders take from the target, and +0x1c0 is PCRenderTarget::triTextureCaps (D3DDEVICEDESC7 dpcTriCaps at +0x1a0, dwTextureCaps +0x20; bit 8 is D3DPTEXTURECAPS_TRANSPARENCY, the colour-key support "KeyColorTrees" needs). VideoCard::textureKindCost[16] (+0x14..+0x53) was never in conflict and keeps its bounds; PCVideoCard::driverColorKeyCaps (DDCAPS dwCKeyCaps) is not read here. The other members are Game's (+0x38 debugOverlay, +0x2d0 bladeRenderer, slots 20/22 GetRegistryInt/GetRegistryFlag, both int) and PCGame's (+0x54c..+0x554 magFilter/minFilter/mipFilter). EcoSystem.cpp includes TrackGame.h and reads `g_TrackGame->...` without casts; the two colour-key tests cast the render target to PCRenderTarget, as PCTexMap.cpp does. EcoSystem.h drops the views and its now-unused TrackGameGlobal.h include. No mangled name changes. All 46 EcoSystem.cpp calibration rows stay exact, the four near misses are unchanged (BuildCollisionObjects 1105/1153, GenerateObjects 366/3316, Render3D 3714/3967, ReadEst 561/2629), and the 75 rows of the other EcoSystem.h includers (EventManager, NationalRace, QuarryStuntEvent) stay exact. |
| `WreckerParticleView`, `WreckerParticleManagerView` (Wrecker.h) | `Particle`, `ParticleManager` (krusty2/ParticleManager.h) | 2 | Wrecker+0x11c is the ParticleManager that Bike's loader hands over (Bike.cpp already casts the same pointer to ParticleManager* for its emitters; RTTI ParticleManager COL 0x0055e0b0, vtable 0x00555d10). Every view offset was ParticleManager's: +0x2c activeCount, +0x30 visibleCount, +0x40 particles (0x48-byte Particle: position +0, velocity +0x38) and +0x1f98 gravity. EmitProbeTrail 0x00531da0 calls AddParticle 0x004baa50 directly, so wrecker.cpp's link alias is gone. The Vector3/ParticleVec3 split stays as reinterpret_casts at the crossings. Every wrecker.cpp function is unchanged (Spray 1606/1624, EmitProbeTrail 634/634, Bike::CreateWrecker 1516/1516). |
| `NetKeepAliveView` (NetThread.h) | `NetworkInterface::ResendPending(float)` (Net.h) | 2 | The receive thread computes `fild; fmul 0.001; fstp dword [esp]` and calls 0x004acc50 at 0x004af809. Game::Tick pushes its clamped frame time (`fst [ebp-4]` ... `push [ebp-4]`) to Update 0x004acde0 at 0x004687d1, and Update and DispatchMessages forward that dword unchanged. So the original parameter is float along the whole chain: Update, DispatchMessages, ResendPending, FlushHeldMessages, NetPendingList::ResendExpired and NetFile::Update are now `(float elapsed)`. ResendPending's `mov ebp, [esp+0x14]` is VC6 seeding the uninitialised lostPlayer from the argument slot, and it stays 73/73. ResendExpired must take float too, because an int parameter adds `__ftol`. |
| `GameHiResMeterView` (Game.h) | stays (deferred) | - | The global at 0x0056c470 points at the HiResMeter 0x0067b468, and the view has the same layout (counterUsable +0x2c). Retyping the global and deleting the view keeps Game.cpp identical. It moves ManagedTextureGroup::DrawSelection 0x0050ef70 off 1834/1834: 1029 with a forward declaration in Game.h, 1025 with Game.h including HiResMeter.h, and 1828 with the extern in HiResMeter.h. It also moves FillFileList and CreateRacers, though pairing with DialogUIAnimView restores those two. DrawSelection's headers hold no other view to pair with, so the note sits in Game.h. Rechecked 2026-11-28 against the PeakHold fold in TextureMapManager.h (DrawSelection's only other edited header): with the fold included after GameObject.h, after BlockAllocator.h or in place of UnknownTimer, DrawSelection is 1029 for the HiResMeter.h extern and Game.h forward declarations (standalone, `extern class`, or in Game.h's forward-declaration list), and 1025 when Game.h includes HiResMeter.h. With the extern in Game.cpp it is 1828 and AddCircuitRow drops to 747. Paired with DialogUIAnimView (extern in HiResMeter.h) FillFileList returns to 2258 but CreateRacers stays at 13394. |
| `BikeWheel` (Bike.h) | `Tire` (Tire.h) | 1 | Bike+0x5f0/+0x5f4 are the two wheels LoadBike builds through Tire::Tire 0x00512f10 (RTTI Tire : CollisionObject(+0xb8), MovingPart, CollisionPoint); every BikeWheel field had a Tire member at the same offset (clang layout dump). Conflicting names took Tire's: contactLoad->surfaceGrip, loadWeight->blendWeight, w_0x16c->contactState, nodePosition->wheelCenter, driveForceMagnitude->driveMagnitude, aux/secondaryAux/primaryAux->engine/rotatingShock/inlineShock, groundPoint/groundNormal->surfacePosition/surfaceNormal. Bike's Vec3 math casts Tire's CollisionVec3 members at the use sites. One mangled name changes (UpdateDriveShare@BikeWheel -> UpdateDriveShare@Tire, 0x00513f90), so Group2_VehicleWheel's forwarder goes. Proof over 139 units identical apart from that name and labels. |
| `BikeRaceKrustyBikeView` (BikeRace.h) | `KrustyBike` (KrustyBikeCore.h) | 1 | BikeRace+0x38/+0x3c/+0x40 hold the bikes CreateRacers builds with the KrustyBike constructor 0x0048fa60 (0x1638 bytes; the view's slots were KrustyBike's, vtable 0x00554548 at object_offset 0, GameObject through the vbptr at +4), and every view field had a KrustyBike member at the same offset (clang layout dump). Conflicting names took the canonical ones: heading->bodyForward, restarted->respawnPending, startPosition/startDirection->respawnPosition/respawnHeading, recorderId->netId, messageDelay->clockOffset, finished->hasFinished, recordStateTimer->recordState.timer, bikeView->race, receivedStates->states (KbBikeNetState: state->its KbBikeMessage base, messageFlags->timeReceived, fresh->fullState). Unresolved: BikeRace matches message racerIndex against +0x734 (`aiKind`, was netIndex) and the RacerSlot racerIndex against +0x11c0 (`loaderKind`, was aiMessageIndex), which does not fit KbBikeMessage+0x54 being the +0x11c0 copy. Type differences are cast at the use sites (D3DIMSoultreeObject model nodes, CollisionObject wheels, RaceStatusNode status node, BikeRace race for forceHighLod, Vector3& and int& raw copies, unsigned lapCount/aiKind, char loaderKind). StartFollowing's body moved to bikerace.cpp. NextBike and the constructor change mangled names, so the game_build.json constructor alias goes. Proof over 26 units identical apart from those names, labels, one fixture's __LINE__ values and the accepted CreateRacers window (retail's 13400 order; pins updated). |
| `RadarGatePose`, `RadarGateObjectView`, `RadarGateEventView` (TrackOverlay.h) | `RaceGatePose`, `RaceGateObject`, `RaceGateEvent` (new RaceGateEvent.h) | 2 | Both read the Baja/Enduro gate event at TrackGame+0x560 (the demo never allocates it): +0xac count, +0xd8 poses, +0x420 entries. BikeRace.h's records move to RaceGateEvent.h, which TrackOverlay.h also includes. Name conflicts: currentGate/nextGate -> lapGate/nextLapGate (0x00404df0, TrackGameViewOwner), halfWidth -> width (BikeRace's node width), position -> center; the radar's drawEnabled (+0x30) and the 0x23-entry pose array join the shared records. Proof over 22 units identical. |
| `TrackGameSceneView` (TrackGame.h) | `Scene` (SceneManager.h) | 2 | TrackGameViewOwner+0x2c is BaseQuarryEvent::eventScene, which 0x004df108 sets to `new Scene`; Scene+0xc4 is the soundGroup racesnd.cpp pauses. racesnd.cpp now includes SceneManager.h. The unused TrackGameUIDialogView stays: deleting it moves ProCircuitProcs AddCircuitRow (0x004d59a0) out of its declaration-count window. Proof over 121 units identical apart from labels and the CreateRacers window (now 13400). |
| `HullPositionView`, `ModelPositionView`, `MeshPositionView`, `HullNodeView`, `ModelNodeView`, `MeshNodeView` (CollisionObject.cpp) | `CollisionHullBody`, `CollisionModelBody`, `CollisionMeshBody` (CollisionShapeBodies.h) | 2 | GetShapePosition 0x00436000 reads +0xf8/+0xb8/+0x38, each payload's bodyTransform (+0xc8/+0x88/+0x08) translation row (`_41.._43`); SyncTransformFromNode 0x00435f10 reads each record's sceneNode (+4/+0x10/+0). Proof identical. |
| `SkyCubeCameraView`, `SkyCubeRenderTargetView` (SkyCube.cpp), `AuralScapeCameraView`, `AuralScapeRenderTargetView` (AuralScape.h), `CubeCameraView` (CubeDraw.h), `D3DIMSoultreeCameraView` (D3DIMSoulTree.h), `BackgroundCameraView` (BackgroundImage.h) | `Camera` (Camera.h), `RenderTarget::currentCamera` | 1 | RenderTarget+0x08 is already `Camera*` and the members are public (the views' "Camera.h keeps them protected" was stale). Renames: position -> eyePosition (+0x170); D3DIM viewMatrix (+0xec) -> screenMatrix[0], imagePlaneDistance -> focalLength, viewportX/Y -> viewport[0]/[1]; Background viewportWidth/Height -> viewport[2]/[3], viewportEnabled -> viewportClearFrames (+0x1cc), redrawFrames -> projectionChangeFrames (+0x1d0). PickerCameraView stayed then (retired below). Proof identical apart from labels and the CreateRacers window (13394). |
| `PickerCameraView` (ObjectPicker.h) | `Camera` (Camera.h) via `RenderTarget::currentCamera` | 2 | The view's offsets are Camera's: +0xac `viewMatrix`, +0x170 `eyePosition`, +0x198 `focalLength` (float), +0x1a0 `viewport`, +0x1d4/+0x1d8 `targetWidth`/`targetHeight`. Camera::viewport becomes `unsigned int[6]` (the D3DVIEWPORT7 layout: UpdateViewport 0x0042e550 also writes +0x1b0 = 0 and +0x1b4 = 1.0f): every retail reader treats the first four unsigned. PickAt `shr` 0x004b055e/0x004b0570; UpdateViewport `fild qword` with a zero high dword 0x0042e5eb; Tick `jae` 0x0042e88d, `jbe` 0x0042e8c0; UpdateMatrices `fild qword` 0x0042eeca/0x0042efd6; SetViewportWidth `jbe` 0x0042f146, `shr` 0x0042f157; SetViewport `jbe` 0x0042f1c6/0x0042f1d6; BackgroundImage::MarkAllDirty `jae` 0x00404dce; InstrumentOverlay::Render3D 0x00518a06, Fog 0x004628e1 and VisibilityClipper 0x0052f190/0x0052f340 `fild qword`. GetViewportRect, RenderPre3D, DrawScreenRect, PCRenderTarget::Clear and SwitchDisplayMode are sign-agnostic. The only signed use is VisibilityClipper::TestBox's clamp (`jge` 0x0052fa43/0x0052fa67), and the same function converts the size unsigned, so it needs a cast under either type. The `(unsigned int)` casts in Camera, TrackOverlay, BackgroundImage and Fog go. Proof over 26 units identical. |
| `VisibilityView` (VisibilityQuadTree.h) | `RenderTarget` (RenderTarget.h) | 2 | GameObject::renderContext. Render3D 0x0052e3b0 calls its slot 7 SetTextureStageState (+0x1c) with (0, 1, 1) and (0, 4, 1), and Render3D/OnControlPress 0x0052eec0/PrepareGeometry 0x0052ef50 read +0x08 `currentCamera` as the camera record. The record is still cast to the VisibilityCamera view. Proof over 7 units identical. |
| `FollowCameraKeyboardDeviceView` (ControlInterface.h) | `KeyboardDevice` (KeyboardDevice.h) | 2 | 0x00464ea0 and 0x00464ec0 are `mov ecx,[eax+0x14]; mov ecx,[ecx+0x34]; call [edx+0x14]; ret`: KeyboardDevice slot 5 IsButtonDown, whose PCKeyboardDevice body 0x004c4570 returns int, passed through with no conversion. FollowCamera slot 55 already returned `unsigned char`; slot 56 `IsTargetViewHeld` was `bool`, which needs the view to hide the int. Slot 56 now returns `unsigned char` in FollowCamera and KrustyBikeCamera (0x004980a0, exact); the exact one-byte type is tier 3 (any non-bool byte type gives these bytes). Mangled: `?IsTargetViewHeld@FollowCamera@@UAE_NXZ` and `?IsTargetViewHeld@KrustyBikeCamera@@UAE_NXZ` -> `...@@UAEEXZ` (run_calibration.py). Removing the view moves ProCircuitProcs AddCircuitRow 0x004d59a0 (756 -> 747); deleting TrackGame.h's unused `TrackGameUIDialogView` restores it. The joystick view stays: slot 45 tests `al` on an int result (FollowCamera.h). Proof identical with the names mapped. |
| `TrackGameUIDialogView` (TrackGame.h) | removed (`UIDialog`) | 2 | No users. It stayed only for AddCircuitRow's declaration-count window, which the keyboard view's removal now balances; win4 exact. |
| `CollisionSphereView`, `CollisionCapsuleView` (CollisionObject.cpp) | `CollisionSphereShape`, `CollisionCapsuleShape` (CollisionObject.h) | 2 | Same offsets (sphere center +0, centerScale +0x18, transform +0x1c; capsule p0, p1, radius +0x18, transform +0x28). The views existed only to spell the members as Vec3/Matrix4; Render3D 0x00434540 now casts the CollisionVec3/CollisionMatrix4 members at the use sites, as Bike does for Tire. Unifying CollisionVec3 with Vec3 is deferred (757 uses in 42 files). Render3D stays exact (1068); proof identical. |
| `VisibilityCamera`, `VisibilityRenderer` (VisibilityQuadTree.h) | `Camera` (Camera.h), `RenderTarget` (RenderTarget.h) | 2 | The record is RenderTarget+0x08 `currentCamera`, and every field the view named sits at Camera's offset: screenMatrix[0] +0xec, viewMatrix +0xac (`.m[k][2]`), viewport +0x1a0 (the old width/height are `viewport[2]`/`[3]`, Group4's origin `viewport[0]`/`[1]`), heightWidthRatio +0x1b8. The renderer was the camera's Owner() (renderContext +0x18), and its slot 16 is RenderTarget::DrawPrimitive. Camera::Owner() becomes public (a friend declaration moved CreateRacers out of its window). OnControlPress 0x0052eec0's frozen copy is `rep movsd` of 0x88 dwords including the vptr, so it is a memcpy of the Camera. OnControlPress stays strict EXACT 135/135. Proof over 85 units: identical, name-only or goto labels only. The visibility_testbox and visibility_traverse emu cases match. The three frozen-camera fixture renames stay as history. |
| `Group1ParticleCamera` (Group1_ParticleRender.cpp) | `Camera` via `RenderTarget::currentCamera` | 1 | It was already documented field by field as Camera (screenMatrix[0] +0xec, targetWidth/targetHeight +0x1c4/+0x1c8). The body reads `target->currentCamera` directly. The object is identical, with or without /QIfist; Render3D 0x004bac60 stays at the same near miss. |
| `TerrainVisibilityCamera` (Group3_TerrainPrepareGeometry.cpp) | `Camera` (cast from Terrain's `int visibilityCamera`) | 2 | The offsets are Camera's: screenMatrix +0xec, eyePosition +0x170, focalLength +0x198. The eye position is copied as a TerrainVec3 (vector unification is out of scope). Terrain.h keeps the member as an int. The object is identical, with or without /QIfist. |
| `GridCamera` (Griddraw.h), `Grid1Camera` (Grid1.h) | `Camera` (Camera.h) | 2 | GridTerrain+0xc8c and GridRenderDevice+0x08 hold the camera, whose screenMatrix[0] (+0xec) feeds the box test; Grid1RenderHost+0x08 reads lastMoveDistance +0x200. `?TestBox@GridVisibilityClipper@@QAEHPAUGridCamera@@PBM11PAH22@Z` becomes `...PAVCamera@@...`, and Group2's forwarder drops its reinterpret_cast. Proof over 16 units: identical, name-only or goto labels only. The exception is the grid_corner_compare test driver, whose test still passes. The GridVisibilityClipper view stays. |
| `TerrainCamera` (Terrain.cpp) | `Camera` (Camera.h) | 1 | TerrainRenderTarget+0x08 is the camera, and its only use is slot 30 SetWorldMatrix (+0x78), Camera::SetWorldMatrix(const Matrix4*). The call casts `&transform` (TerrainMatrix) to Matrix4*. The object changes only its goto labels, and Render3D 0x00506220 stays strict EXACT 3173/3173. After all six retirements win4 is unchanged (3173, 2258, 756, 13400/13428, 2102). |
| `WreckerMotionView` (Wrecker.h), `RenderTargetDisplayView` (gameobj.cpp), `BlitPCTextureMapView` (PCRenderTarget.h) | `Motion` (new Motion.h), `PCVideoCard` via `RenderTarget::targetDisplay`, `PCTextureMap` | 1 | Character::currentMotion is `Motion*` (+0xa8 frameCount, +0xb4 fps); `Motion` moves from Motnctrl.h into Motion.h so wrecker.cpp avoids Math3D.h's per-TU vector initializers. GameObject::Tick 0x004693d0 reads RenderTarget+0x04 and tests VideoCard::lastFlipFailed (+0x70 bit 2) before slot 4 RetryFlip. PCRenderTarget::Blit 0x004c53f0 reads PCTextureMap::systemSurface (+0x70). Proof identical apart from labels and a test harness's own code. |
| `SoultreeTextureOptions` (SoultreeMaterial.h) | `TextureContext` (TextureLoader.h) | 2 | Same size and offsets as the loader's TextureContext, which SoultreeMaterial.cpp handed it as; the material member is that struct, and `TextureContext` moved beside the loader declaration. |
| `D3DIMSoultreeObject::ReplaceMaterialTexture` `int unused` | `TextureContext* textures` (unused) | 2 | BikeRace passes its `TextureContext*`; the dialogs pass Game+0x1c's context block and the podium a local copy, both laid out like TextureContext. The dead `DialogSoultreeObjectView` and `UnknownProCircuitSkinned` views are gone. |
| `GUIManager::ShowDialog` `int area`, `int name` | `CameraRect* area`, `const char* name` | 1 | 0x00485a70 hands both straight to `UIDialog::Create`'s rectangle and name parameters; 18 callers passed `(int)&area`. |
| Character slots 3-7, `AdvanceMotion`, `ApplyPoseList`, `ApplyFullPoseList` `int` record/mask | `MotionPoseList*`, `const CharacterPose*`, `const int* rowMask` | 1 | The D3DIM bodies read the record as a CharacterPose (nodeIndex +0, hasPose +4) and the mask as `mask[nodeIndex]`; callers no longer cast addresses to int. Proof: 102 units, no byte change. |
| `VisibilityClipper::TestBox` `int unused` | `int* unused` | 1 | The seventh argument is a pointer. The body never reads ebp+0x20, but callers push addresses (lea at 0x00443d74 and 0x004822f2), and D3DIMSoulTree.cpp had to pass `(int)&field_0x260`. Griddraw.h's `GridVisibilityClipper` view stayed at first because removing it moved the declaration count that Terrain::Render3D's exact relocation order depends on; it is now retired (see the end of this table). |
| `ShadowTransformPointsOrtho` / `ShadowTransformPointsProjective` | `TransformPoints` 0x004a1b00 / `ProjectPoints` 0x004a1a50 | 2 | Same VAs in MatrixUtil's range; the shadow passes call them by name. |
| `DrawSoultreeObjectView` (D3DIMSoulTree.cpp) and its forwarders (src/bringup/Group5_SoultreeNodeView.cpp) | `SoultreeObject` (SoultreeObject.h) | 2 | The view derived SoultreeObject, had no members and only forwarded to GetMatrixIn 0x004fca80, GetPositionIn 0x004fc9a0, WorldToLocalDirection 0x004fd710, WorldToLocalPoint 0x004fd7f0 and LocalToWorldDirection 0x004fd5c0, the soultree.cpp bodies (strict-exact). The drawing function and PrepareGeometry call those members with Vec3 casts at the call sites; no header gains a declaration and no link alias is added. The emu case `soultree_local_to_world_direction` tested only the forwarder and is gone; `tire_node_local_to_world_direction` still covers 0x004fd5c0. Proof on c861251b: D3DIMSoulTree.obj's 62 code symbols identical apart from the five callee names; win4 and DrawSelection exact. |
| `KbPlayer`, `KbSession`, `KbMsgSink` (KrustyBikeTypes.h); `KbPlayer::SetFollowedRacer(Vehicle*, Vehicle*, int)` | `TrackGameViewOwner` (TrackGame.h); `TrackGameViewOwner::SetFollowedRacer(KrustyBike*, KrustyBike*, int)` 0x004a9e80 | 2 | EventManager::FindRaceMode returns the TrackGameViewOwner, and KbPlayer named only its +0xa8 `followedRacer` and +0xdc `ball` (the tag ball; its collision object is SoultreePhysicsBaseObject +0x128 and the position +0x0c). The switch body moved from src/bringup/Group3_FollowedRacer.cpp into FollowRacer.cpp (259/272, a better near miss than the bring-up's 257); KrustyBike.cpp changes only the two call relocations' symbol names. |
| `GridVisibilityClipper` (Griddraw.h) and its bring-up forwarder | `VisibilityClipper::TestBox` 0x0052f570 (VisibilityClipper.h) | 2 | The view had one method, the same thiscall signature (seven dwords, ret 0x1c) as VisibilityClipper::TestBox, and its bring-up only forwarded every argument to that body (Group4_Visibility.cpp). Griddraw.cpp includes VisibilityClipper.h and calls `g_visibilityClipper->TestBox` at its three sites; Griddraw.obj changes only those relocations' symbol name. Removing the view no longer moves a declaration window: Terrain.cpp, GridNode.cpp, Grid1.cpp, the TerrainShadow units and the Griddraw.h bring-ups compile to the same objects, and win4 is unchanged. |

## Bring-up views retired into their real classes (2026-11-28)

| Old | New | Tier | Evidence |
|---|---|---|---|
| `D3DIMSoultreeObject::SelectLod(int, int)` view (Group5_D3DIMForwarders.cpp; SoultreeQuadTreeRenderer.cpp) | `SelectLod(Vector3* center, Vector3* extents)` 0x00443de0 | 1 | The D3DIMSoulTree.cpp declaration of the same retail body; ret 8, and the quadtree renderer passes two null pointers. The bring-up forwarder is gone. |
| `GridManagedTexture` (Griddraw.h, Group5_GridManagedTexture.cpp) | `ManagedTexture` (ManagedTexture.h) | 2 | GridNodeExtra+0x08 is called at `RemapTexCoordsIfMoved` 0x00510910, a ManagedTexture method; the view only forwarded to it. |
| `SoultreeProbe` (SoultreePhysicsBaseObjectCore.h, Group1_SoultreeProbe.cpp) | `Terrain` (Terrain.h) | 2 | SoultreePhysicsObject+0x1f4 reads gridCellSize at +0x40 and calls `Terrain::CastSegment` 0x00506e90; QuarryStuntEvent's loader stores its event Terrain there. The same pointer reaches FindObjectPlacement, SoultreeRefreshContacts, VehContactsA and VehicleWheel::UpdateSuspensionProbe. |
| `TerrainSharedState` (Terrain.h, Group1_TerrainSharedState.cpp) | `PCCamera` (PCCamera.h) | 2 | 0x0068a090 is constructed by `PCCamera(1)` 0x004bed80 and destroyed through 0x004624d0 (`jmp ~Camera`); TerrainHost+0x08 is copied 0x220 bytes, vptr included, by Terrain slot 23. |
| `GridVertexSink` (Griddraw.h, Group4_GridLighting.cpp, Group5_LightManagerLightVertices.cpp) | `LightManager` (LightEmitter.h) | 2 | Terrain+0xc40 receives `LightVertices` 0x0049e4a0, whose workers 0x0049e6b0/0x0049f1c0/0x0049f8d0 are now private LightManager members; the last argument is the colour buffer pointer (`void* colors`). |
| `ShadowMatrixIdentity`, `TerrainMatrixIdentityInto`, `TerrainMatrixMultiplyInto`, `TerrainShadowSum`, `TerrainShadowDifference`, `TerrainShadowVecCall`, `TerrainShadowCaster::CastSegment` forwarders (Group5_ShadowBridges.cpp, Group6_TerrainShadow.cpp) | link aliases to `IdentityMatrix`, `MatrixMult`, `Vec3AddCall`, `Vec3SubtractCall`, `Vec3Call::Vec3Call`, `Terrain::CastSegment` | 2 | Same retail VAs and argument dwords as the strict-exact providers ([BUILDING.md](BUILDING.md#building-the-game-from-c)). The views stay declared in the shadow samples. |
| `Group1ParticleGame` (Group1_ParticleRender.cpp) | `Game::renderTarget` (+0x10), `Game::bladeRenderer` (+0x2d0) through `g_TrackGame` | 2 | The view named only those two offsets, which Game.h already declares (TrackGame derives PCGame and Game). Render3D 0x004bac60 now lives in `src/krusty2/Particles.cpp`; its bytes are unchanged. |
| `Group1ParticleVertexBuffer` | `ParticleVertexBuffer` (ParticleManager.h), new slot 5 `ProcessVertices` | 1 | IDirect3DVertexBuffer7 layout: Render3D calls slot 5 on +0x1f84 with +0x1f88 as the source, and the view's seven-dword signature is kept. No other ParticleVertexBuffer user changes: Particles.obj is identical. |
| `Group1ParticleTLVertex` (`u`, `v`) | `ParticleCornerVertex` (`tu`, `tv`) | 1 | Same 0x20-byte FVF 0x1c4 layout at the same offsets. |
| `Group1ParticleRect`, `Group1Rect`; `Particle::screenRect` `char[0x10]` | `ParticleScreenRect` {top, bottom, left, right}; `Particle::screenRect` of that type | 2 | The single 16-byte rect of the `Particle` `screenRect` row above. |
| `Group1CornerColor` | `ParticleCornerVertex::color` | 1 | It returned `corner.color`. |
| `Group1Normalize`, `Group1Cross` | `ParticleFrameNormalize`, `ParticleFrameCross` | 3 | Static inline helpers with no retail body; descriptive names. |
| `TerrainHost` cast in PrepareGeometry (Group3_TerrainPrepareGeometry.cpp) | `RenderTarget::currentCamera` (+0x08) | 2 | The render context is the RenderTarget (the TerrainHost row above). TerrainHost stays for Terrain.cpp. PrepareGeometry 0x00507610 now lives in `src/krusty2/Terrain.cpp`; bytes unchanged. |
| `Group4Vis_*` helpers, `kGroup4Light*` (Group4_GridLighting.cpp); `Group4Vis_ColorByte` (Group4_GridLightColor.cpp) | `Lighting*` (`LightingOverAmbient` for `Group4Vis_LightOverAmbient`), `kLight*`; `LightingColorByte` | 3 | Prefix renames only. `?Group4Vis_ColorByte@@YAHM@Z` becomes `?LightingColorByte@@YAHM@Z`. The Lighting helpers are in LightEmitter.cpp. |
| `Group4Ovl_ShowModel` (Group4_ScoreBoard.cpp) | `ShowBonusModel` | 3 | Static helper with no retail body. The file is `src/krusty2/Krusty3DObjects.cpp`. Retired on 2026-11-29: ShowValue now writes each show out, which matches retail. |
| `s_group4BoxCorners` (Group4_Visibility.cpp) | `s_boxCorners` (0x0068abc8) | 3 | File static. The file is `src/krusty2/VisibilityQuadTree.cpp`; the visibility_testbox binding is `_s_boxCorners`. |

## TrackGame views retired (2026-11-28)

Each view named only offsets the `TrackGame`/`PCGame`/`Game` classes already
declare; the callers include `TrackGame.h` and read `g_TrackGame` directly.
No member was added and no mangled name changed. Evidence VAs are in
[MSZONEINTERFACE.md](MSZONEINTERFACE.md).

| Old | New | Tier | Evidence |
|---|---|---|---|
| `TerrainGameSettings` (Terrain.cpp): `display`, `overlay`, `softwareRendering`, `debugFlags & 4`, `magFilter`/`minFilter`/`mipFilter`, slots `GetRegistryInt`/`SetRegistryInt` | `Game::display` (+0x0c), `Game::debugOverlay` (+0x38), `Game::bladeRenderer` (+0x2d0), `Game::testKey` (+0x2d4 bit 2), `PCGame::magFilter`/`minFilter`/`mipFilter` (+0x54c..+0x554), `PCGame::GetRegistryInt`/`SetRegistryInt` (slots 20/25) | 2 | Same offsets, widths and vtable slots in Terrain::Load and Render3D. |
| `GridGameSettings` (Griddraw.h): `softwareRenderer`, `minFilter`, `mipFilter` | `Game::bladeRenderer`, `PCGame::minFilter`, `PCGame::mipFilter` | 2 | DrawableGridNode 0x00480c90 and 0x00480fb0 read +0x2d0, +0x550 and +0x554. |
| `SoultreeGlobals` (SoulTreePhysics.cpp): `sceneObject` | `TrackGame::sceneObject` (+0x574) | 2 | The slot 40 loaders read +0x574 (the wave row above already named it). |
| `SoultreeStats` (SoultreeQuadTreeRenderer.cpp): `log`, `debugFlags & 4` | `Game::debugOverlay`, `Game::testKey` | 2 | Slot 14 0x00504570 reads +0x38; slot 23 0x005048d0 tests +0x2d4 bit 2. |
| `VisibilityProfiler` (VisibilityQuadTree.h): `log` | `Game::debugOverlay` | 2 | PrepareGeometry 0x0052ef50 reads +0x38. |

## Types of statics and globals named (2026-11-28)

These are the wave 28 "types of statics or globals" group. A static's decorated
name includes its type, so each rename was checked against a full baseline
build. All 260 objects differ from the baseline only in symbol names (and
compiler label numbers); sections, raw bytes and relocations are the same. The declaration-count
windows are unchanged: Render3D 3173, FillFileList 2258, AddCircuitRow 756,
CreateRacers 13400/13428, ReadLight 2102 and DrawSelection 1834.

| Old | New | Tier | Evidence |
|---|---|---|---|
| `UnknownStatic65b478` (FontTextureManager.h) | `FontTextureManager` | 2 | All of its methods (0x004676a0..0x00467847) are in FontTextureManager.cpp. AddFont pushes that unit's `__FILE__` literal 0x0056b2fc (0x004676da, 0x0046771a). This is a unit name, so it is tier 2 at most. |
| `UnknownSceneKeyword` (SceneManager.h) | `SceneKeyword` | 2 | `FindKeyword` 0x004e9980 scans {name, value} pairs with `_stricmp`. `s_lightTypes` pairs the scene file's light keywords ("VertexPoint", ...) with their values. |
| `UnknownEcoDetailBand` (EcoSystem.h) | `EcoDetailLevel` | 2 | Every read indexes the table (0x0056a600 or 0x0056a740, picked by `bladeRenderer`; the pointer is at 0x0059af14) by `EcoSystem::detailLevel`. |
| `UnknownCubeTextureMapping` (CubeDraw.h) | `CubeCellMapping` | 2 | `s_cellMappings` 0x0057ea10 holds one scale/offsetU/offsetV per cube cell. These are the arguments of `ManagedTexture::RemapTexCoordsIfMoved` 0x00510910. |
| `UnknownBonusKey`, `g_UnknownBonusKeys` (Krusty3DObjects.h/.cpp) | `BonusAnimationKey`, `g_BonusAnimationKeys` (0x0056c820) | 2 | `BonusObjectManager::NextKey` 0x0048cad0 and its Tick interpolate between these keyframes. |
| `UnknownBikeAIFilter` (BikeAI.cpp) | folded into `VehicleSmoother` (Vehicle.h) | 2 | Same 20-byte layout, and 0x00577ac0's initializer stores the same five fields in the constructor's order. BikeAIFilterStep is Vehicle.cpp's VehSmooth step. The 1/-1 starts became the constructor's new `minStart`/`maxStart` defaults, so the other constructor calls are unchanged. |

Left, each with a one-line note at its definition:

- `UnknownFontTextureManager`: its constructor 0x00467690 only calls the
  list's, and its destructor 0x00467150 is implicit. Base and member cannot
  be told apart, and either class could be the original FontTextureManager.
- `UnknownLightEmitterTarget`: only LightEmitter's constructor writes +0x9c
  (0), so no target class is established.
- `UnknownFilterKeys` (0x00689940): only the constructor clears it, and no
  SystemParametersInfoA call (0x004c9e25, 0x00520bee, 0x00521c2e, 0x0052ff0d,
  0x0052ff86) uses it. SERIALKEYS is also 24 bytes, so FILTERKEYS would be
  tier 3.
- `UnknownKrustyUIVector`, `UnknownSoultreeStaticVector`: Vector3 wrappers
  with an empty destructor, kept for retail's empty atexit handlers. No string
  or symbol names them.
- `UnknownEventPlayerMessage`: one local view over several DirectPlay message
  types.
- `UnknownOpt*Settings` (OptionProcs.h) and `UnknownTimer`
  (TextureMapManager.h): each fold alone moved CreateRacers to 13394/13428.
  Both landed together with the soultree-surface fold; see "Three deferred
  views retired" below.
- `UnknownVisibilityStatic`: it lives in VisibilityQuadTree.cpp, which this
  pass did not edit.

## Three deferred views retired (2026-11-28)

Five deferred views were tried as separate retirements: A `UnknownOpt*Settings`
(OptionProcs.h), B `ModifierSoultreeSurfaceView` (MorphBastardModifier.h), C
`GameHiResMeterView` (Game.h), D `DialogUIAnimView` (DlgProcs.h) and E
`UnknownTimer` (TextureMapManager.h). Each one alone keeps its own units to
name-only changes, but A, B, C and D each move at least one of the six
declaration-count windows. A, B and E landed together. All 259 objects are
identical to the previous build apart from symbol names, `$L`/`$T`/`$SG`
and goto-label counters, and the order of RTTI type-descriptor COMDATs in
DlgProcs.obj and BikeRace.obj. E alone also reorders those COMDATs.
TextureHistoryTimer.obj is gone. Render3D 3173, FillFileList 2258,
AddCircuitRow 756, CreateRacers 13400/13428, ReadLight 2102 and DrawSelection
1834 are unchanged.

| Old | New | Tier | Evidence |
|---|---|---|---|
| `UnknownOptGameSettings`, `UnknownOptSoundSettings`, `UnknownOptGraphicsSettings`, `UnknownOptControlSettings`, `UnknownOptGarageSettings` (OptionProcs.h); `Unknown{Game,Sound,Graphics,Control,Garage}SettingsOf` | `TrackGameInterfaceOptions`, `TrackGameSoundOptions`, `TrackGameGraphicsOptions`, `TrackGameControlOptions`, `TrackGameGarageOptions` (TrackGame.h); `InterfaceOptionsOf`, `SoundOptionsOf`, `GraphicsOptionsOf`, `ControlOptionsOf`, `GarageOptionsOf` | 2 | `0x004b4280` copies TrackGame +0xc24, +0xf98, +0xfc4, +0xfe0 and +0x1550 into the `g_Edited*Settings` globals with `rep movsd`, and each view had the TrackGame block's size and offsets. OptionProcs.h forward-declares the five TrackGame types. The members take TrackGame.h's names (for example showGauges -> instrumentOverlayOn, inGameSoundEffects -> soundOn, resolutionRow -> displayMode, the seven control sliders -> `responseSliders[0..6]`, curveRows -> `garageCurveChoice`). Five global names change. |
| `ModifierSoultreeSurfaceView`, `MorphBastardVertex`, `MorphBastardFace`, `MorphBastardMeshGroup`, `MorphBastardMeshPair` (MorphBastardModifier.h); SoultreeSurface `materialCount`/`materialIndices` | `SoultreeSurface`, `SoultreeVertex`, `unsigned short` indices, `SoultreeVertexGroup` (D3DIMSoulTree.h); `SoultreeMaterialList materials` (`count`, `indices`) | 2 | The modifiers' slot 27 receives the surface D3DIMSoultreeObject draws (`TransformVertexGroups`, `DrawCurrentLod`), which passed `SoultreeSurface*` through a cast. Every view member sat at a SoultreeSurface member of the same offset. CopyMesh 0x004a5290 copies +0x20/+0x24 as one 8-byte value (it reloads meshCopy between the two stores at 0x004a538d), so the pair is a `SoultreeMaterialList` (grouping tier 2, names tier 3). GhostMod and TransparencyMod drop their MorphBastardModifier.h include. Four mangled names change. |
| `UnknownTimer` (TextureMapManager.h), TextureHistoryTimer.cpp | `PeakHold` (PeakHold.h) | 2 | The same 12-byte type (0x004cb670/0x004cb690/0x004cb6b0). TextureMapManager.h includes PeakHold.h, ManagedTextureGroup calls `Record`/`Peak`, and the duplicate constructor provider, its calibration row and the two link aliases are gone ([PEAKHOLD](PEAKHOLD.md)). |

Mangled names:

- `?g_EditedGameSettings@@3UUnknownOptGameSettings@@A` -> `?g_EditedGameSettings@@3UTrackGameInterfaceOptions@@A`
- `?g_EditedSoundSettings@@3UUnknownOptSoundSettings@@A` -> `?g_EditedSoundSettings@@3UTrackGameSoundOptions@@A`
- `?g_EditedGraphicsSettings@@3UUnknownOptGraphicsSettings@@A` -> `?g_EditedGraphicsSettings@@3UTrackGameGraphicsOptions@@A`
- `?g_EditedControlSettings@@3UUnknownOptControlSettings@@A` -> `?g_EditedControlSettings@@3UTrackGameControlOptions@@A`
- `?g_EditedGarageSettings@@3UUnknownOptGarageSettings@@A` -> `?g_EditedGarageSettings@@3UTrackGameGarageOptions@@A`
- `?ModifyMesh@{GhostMod1,TransparencyMod,MorphBastardModifier}@@UAEXPAVD3DIMSoultreeObject@@PAUModifierSoultreeSurfaceView@@PAPAU3@@Z` -> `...PAUSoultreeSurface@@PAPAU3@@Z`
- `?CopyMesh@MorphBastardModifier@@QAEXPAUModifierSoultreeSurfaceView@@@Z` -> `?CopyMesh@MorphBastardModifier@@QAEXPAUSoultreeSurface@@@Z`
- `??0UnknownTimer@@QAE@H@Z` -> `??0PeakHold@@QAE@I@Z`; `?RecordSample@UnknownTimer@@QAEXH@Z` -> `?Record@PeakHold@@QAEXH@Z`; `?LargestRecentSample@UnknownTimer@@QAEHXZ` -> `?Peak@PeakHold@@QAEHXZ`

Windows (Render3D, FillFileList, AddCircuitRow, CreateRacers, ReadLight,
DrawSelection; a dash is unchanged):

| Set | Result |
|---|---|
| A | CreateRacers 13394 |
| B | CreateRacers 13394 |
| C (extern in HiResMeter.h) | FillFileList 2254, CreateRacers 13394, DrawSelection 1828 |
| D | FillFileList 2254, CreateRacers 13394 |
| E | - |
| AB, AD, BE, ABE, ADE | - |
| AE | CreateRacers 13394 |
| BD, DE | FillFileList 2254, CreateRacers 13394 |
| ABD, ABDE | CreateRacers 13394 |
| BDE | FillFileList 2254 |
| any set with C | DrawSelection 1828 or 1029 |

ABE and ADE are the largest sets that hold every window; ABE retires more and
was kept. C and D stay deferred with notes at their definitions. The other C
spellings are in the `GameHiResMeterView` row above.

## Scalar offset members named (2026-11-28)

A sweep of the 200 scalar `field_0xNN` members that were left. Each row is
a rename only. No declaration, type or size changed. "No retail access"
means a search of the whole retail listing (work/naming/retail.asm) found
no `+ 0xNN]` operand of the member's width on any non-stack base. The
`pad_` rows are alignment holes. In each one the next member's natural
alignment already fixes the following offset, and no access was found.

| Owner | Old | New | Tier | Evidence |
|---|---|---|---|---|
| QuadTree (QuadTreeDeclarations.h) | `field_0x6e` | `pad_0x6e` | 2 | The only word operands at +0x6c..+0x6f are queryStamp's (0x004dc73b, 0x004dd336, 0x0052d575...). Nothing reads +0x6e; the pointer at +0x70 is 4-aligned. |
| VisibilityResultList (VisibilityQuadTree.h) | `field_0x04` | `item` | 2 | Query 0x0052d560 passes `(QuadTreeResultLink*)&list` as the walk's tail link. The struct therefore stands in for a QuadTreeResultLink `{next; item}`, and +0x04 overlays `item`. Nothing accesses it. |
| TgaFile (Tgafile.h) | `field_0x03`, `field_0x09` | `pad_0x03`, `pad_0x09` | 2 | The header reader and writer handle each field in turn and skip these bytes. Each one sits before an `unsigned short` (colorMapStart, x) at an even offset. |
| DDDeviceIdentifier2 (PCVideoCard.h) | `field_0x42c` | `pad_0x42c` | 2 | DDDEVICEIDENTIFIER2 ends at 0x42c (dwWHQLLevel). The LARGE_INTEGER driver version 8-aligns it to 0x430, the size the profile saves. Nothing accesses it. |
| ZoneRaceRecord, ZoneRaceStatus (TrackGame.h) | `field_0x03` | `pad_0x03` | 2 | Builder 0x0049c770 stores the status bytes +0x2a4 and +0x2a6 (0x0049dbe9 stores +0x2a5) and the dword +0x2a8, with no access to +0x2a7 anywhere. Each record gets bytes [ebx], [ebx+1], [ebx+2] and dwords +4/+8/+0xc. Byte +3 is never written in either; the 0x88-byte block is sent whole. |
| SceneAnimation (SceneManager.h) | `field_0x27` | `pad_0x27` | 2 | No retail access. The `char*` motionSequence at +0x28 is 4-aligned after the three signed chars at +0x24..+0x26. |
| GridNodeDrawData (Griddraw.h) | `field_0x12e`, `field_0x17a` | `pad_0x12e`, `pad_0x17a` | 2 | No retail access at either offset. Each sits between a `short` and a 4-aligned int or pointer (+0x130 testFrame, +0x17c blockRanges). |

Left unnamed, with the reasons:

- Union arms are kept by policy.
- Members read from a stream or file but never interpreted:
  - Cube `field_0x12`, `field_0x20`, `field_0x2c`;
  - GridNode `field_0x2b`;
  - CubeFace's per-texture arrays.
- Constructor-only or write-only members (tier 3 at best):
  - Camera +0x1e8..+0x1fc;
  - the particle emitters' +0x38 (6.0 / 3.0 / 0) and +0x68/+0x6c, which are
    cleared while inactive and never read. The +0x38 hits inside slot 10 use
    the particle, not the emitter.
  - CarProcedural `field_0x58`, `field_0x68`, `field_0x1b8`, `field_0x1e8`.
    Its `field_0x178`..`field_0x180` are Create's last three float
    arguments (a13..a15; Scene passes 0, 0, 0) and are never read.
  - KrustyBike +0x794/+0x798/+0x810/+0x1534/+0x15cc/+0x15e5;
  - the UIDialog, RaceSound and TrackGame option-block words.
  - TrackGameSoundOptions `field_0x0c` (1) and `field_0x24` (100) look like a
    third on/volume pair, but nothing reads them and no dialog binds them.
- Terrain `field_0xc94`/`field_0xc98` (5, 6) are write-only. Terrain::Load
  passes the same 5 and 6 to TerrainLoadTexture as `addressU`/`addressV`.
  PCTextureMap stores those arguments as render states 0x13/0x14, which are
  D3DRENDERSTATE_SRCBLEND/DESTBLEND (5 = SRCALPHA, 6 = INVSRCALPHA), not
  address modes. With an alpha format PCTextureMap first clears 0x29
  (COLORKEYENABLE) and sets 0x1b (ALPHABLENDENABLE), so the pair is the blend
  factors: the parameters are now `srcBlend`/`destBlend`, ManagedTextureGroup's
  members `groupSrcBlend`/`groupDestBlend`, and 0x0050abd0 (which rewrites the
  0x13/0x14 state pairs) `TextureMap::SetBlendModes` (was SetAddressModes;
  tier 2, D3D constants).
- Excluded because a concurrent patch owns the headers: the tire,
  suspension, shock and VehicleWheel headers and the probe declarations
  (ConstraintMethodCollisionModel.h).

## Tire, placement and track probe views retired (2026-11-28)

TireAttachmentViews.h is gone. Each fold was checked against a full baseline
build: all 259 compiled objects differ only in symbol names and `$L`/`$T`/`$SG`
or `$search$`/`$next$` label counters. link-aliases.obj loses the ten retired
aliases, and the linked mcm2.exe differs only in its PE timestamp. Render3D 3173,
FillFileList 2258, AddCircuitRow 756, CreateRacers 13400/13428, ReadLight 2102
and DrawSelection 1834 are unchanged. No member was added.

| Old | New | Tier | Evidence |
|---|---|---|---|
| `TireAttachA` (TireAttachmentViews.h): `node`, `extending`, `ratio`, `stepDisplacement`, `position`, `direction`; type of `Tire::inlineShock` (+0x2b0) | `InlineShock` (Suspension.h): `MovingPart::node` (+0x44), `Shock::extending`/`ratio`/`stepDisplacement`, `Shock::length` (+0x98), `axis` (+0xc0) | 2 | UpdateShock 0x00513c70 calls `InlineShock::SolveContact` 0x004fa400 on +0x2b0 and reads +0x54, +0x70 and +0x80..+0x88; the view's destructor was 0x004f9f80, InlineShock's. UpdateAttachment 0x00515660 reads +0x44, +0x98 and +0xc0..+0xc8 as those members. The view's names were link aliases of the Shock.cpp bodies. |
| `TireAttachB`: `vtable`, `restMatrix`, `node`, the same Shock fields, `position`, `scale`, `axis`; type of `Tire::rotatingShock` (+0x2ac) | `RotatingShock`: the Shock vptr, `MovingPart::matrix` (+0x04), `MovingPart::node`, the Shock members, `Shock::length`, `armLength` (+0xc8), `rotationAxis` (+0xd4) | 2 | UpdateShock calls `RotatingShock::SolveContact` 0x004fac60 on +0x2ac; the destructor was 0x004fa8a0. UpdateAttachment's `lea +4` (SetLocalMatrix 0x004fca30), `fdiv +0xc8` and +0xd4 axis (Rotate 0x004fceb0) match. |
| `TireNode` members `SetPosition`, `GetPositionIn`, `SetLocalMatrix`, `RotateAbout`, `Rotate`, `GetLocalBounds` (Tire.h) | `SoultreeObject::SetPositionVec3` 0x004fc630, `GetPositionIn` 0x004fc9a0, `SetLocalMatrix` 0x004fca30, `RotateAbout` 0x004fcce0, `Rotate` 0x004fceb0, `GetLocalBounds` 0x004fe0a0, called through `MovingPart::node` | 2 | MovingPart+0x44 is the shock's and tire's SoultreeObject; each member was a link alias of the soultree.cpp body with the same arguments and `ret`. |
| `TireNode::LocalToWorldDirection` | kept | 3 | Its result-pointer spelling stays a link alias of `SoultreeObject::LocalToWorldDirection` 0x004fd5c0. The by-value call moves UpdateSuspensionProbe's frame slots and operand order (two spellings tried), so it stays a near-view with a note at its definition. |
| `PlacementProbe` (PlacementQueries.cpp, ObjectPlacement.cpp) | `Terrain` (Terrain.h) | 2 | ClampToPlacementSquare 0x004b0b80 calls `Terrain::QueryGround` 0x00507c10 four times on that argument, and FindObjectPlacement passes its Terrain (the `SoultreeProbe` row above). |
| `TrackProbe` (Track.cpp) | `RaceGate` (BikeRaceNode.h) | 2 | The start/finish records LoadTrack 0x00515ed0 fills are BikeRace's `startProbe`/`finishProbe`, declared RaceGate; every TrackProbe offset is a RaceGate member. LoadTrack's parameters became `RaceGate*` later, with D and T1-T6 ("Remaining views and aliases rechecked" below). |
| `RaceGate::height` `int`; `BikeRace::AppendNode(..., int height)`; `RaceGateEvent` +0x54 `int` | `float` | 1 | CrossesGate 0x0047b670 does `fcomp dword ptr [esi+0x28]` (0x0047b7af); LoadTrack stores 0x43160000 (150.0f). AppendNode 0x0041d0d0 only copies the dword (`mov [eax+0x28], ecx`), so the bytes don't change. |
| `ConstraintProbe` (ConstraintMethodCollisionModel.h) | kept | 2 | A genuine 32-byte record: AddProbePoint 0x0043c7f0 DebugReallocs `probes` (+0x104) by `(count+1) << 5` and stores node, point and hit. There is a note at its definition. |

Mangled names:

- `??1TireAttachA@@QAE@XZ` -> `??1InlineShock@@QAE@XZ`
- `??1TireAttachB@@QAE@XZ` -> `??1RotatingShock@@QAE@XZ`
- `?SolveContact@TireAttachA@@QAEXMPBUCollisionVec3@@000MPAMPAH@Z` -> `?SolveContact@InlineShock@@QAEXMPBUShockVec3@@000MPAMPAH@Z`
- `?SolveContact@TireAttachB@@QAEXMPBUCollisionVec3@@00000MPAMPAH@Z` -> `?SolveContact@RotatingShock@@QAEXMPBUShockVec3@@00000MPAMPAH@Z`
- `?GetLocalBounds@TireNode@@QAEXPAUCollisionVec3@@0@Z` -> `?GetLocalBounds@SoultreeObject@@QAEXPAUVec3@@0@Z`
- `?GetPositionIn@TireNode@@QAEXPAV1@PAUCollisionVec3@@@Z` -> `?GetPositionIn@SoultreeObject@@QAEXPAV1@PAUVec3@@@Z`
- `?Rotate@TireNode@@QAEXUCollisionVec3@@M@Z` -> `?Rotate@SoultreeObject@@QAEXUVec3@@M@Z`
- `?RotateAbout@TireNode@@QAEXMMMM@Z` -> `?RotateAbout@SoultreeObject@@QAEXMMMM@Z`
- `?SetLocalMatrix@TireNode@@QAEXPBUCollisionMatrix4@@@Z` -> `?SetLocalMatrix@SoultreeObject@@QAEXPBUMatrix4@@@Z`
- `?SetPosition@TireNode@@QAEXUCollisionVec3@@@Z` -> `?SetPositionVec3@SoultreeObject@@QAEXUVec3@@@Z`
- `?ClampToPlacementSquare@@YAXPAVCollisionObject@@PAVPlacementProbe@@PBUCollisionVec3@@MHHH2PAU3@3@Z` -> `?ClampToPlacementSquare@@YAXPAVCollisionObject@@PAVTerrain@@PBUCollisionVec3@@MHHH2PAU3@3@Z`
- `?AppendNode@BikeRace@@QAEHHPAURaceGatePose@@PAPAPAURaceGate@@MH@Z` -> `?AppendNode@BikeRace@@QAEHHPAURaceGatePose@@PAPAPAURaceGate@@MM@Z`

## Destructor slots, the quadtree head and the font cache (2026-11-28)

This pass changes the policy of Waves 4, 12, 21, 22 and 23: a view's
destructor slot now takes the convention name `DeletingDestructor`. In every
case the retail slot holds a scalar deleting destructor (`call` the
destructor, `test byte ptr [esp+8], 1`, `operator delete`, `ret 4`) or an
adjustor thunk to one, decoded from the bytes. The views declare no virtual
bodies, so no vtable is emitted for them and the slot keeps its `void ()`
declaration; only the identifier changes. Slot order, count and signatures
are unchanged.

A full VC6 build before and after (259 objects) differs only in symbol
names. Every non-debug section has the same bytes and the same relocations
(targets compared after the renames below and the `$L`/`$T`/`$SG` label
counters). The linked mcm2.exe differs only in its PE timestamp.

| Old | New | Class / slot / object_offset | Tier | Evidence |
|---|---|---|---|---|
| `CollisionDebugDevice::UnknownVirtualSlot0` (CollisionObject.cpp) | `DeletingDestructor` | RenderTarget slot 0, offset 0 | 2 | RenderTarget vtable 0x00557804 slot 0 = 0x004e8c80, the `~RenderTarget` wrapper; PCRenderTarget 0x00555f98 slot 0 = 0x004c4f60 (calls 0x004c5320, then the flag test and delete). |
| `GridRenderDevice::UnknownVirtualSlot0` (Griddraw.h) | `DeletingDestructor` | RenderTarget slot 0, offset 0 | 2 | The same RenderTarget slot (the view's slots 7, 8 and 15 are RenderTarget's). |
| `VehicleInputMap::UnknownVirtualSlot0` (Vehicle.h) | `DeletingDestructor` | ControlInterface slot 0, offset 0 | 2 | ControlInterface 0x00551270 slot 0 = 0x0043ce40; PCControlInterface 0x00555e2c slot 0 = 0x004bf220 (calls 0x004bf600, flag test, delete, `ret 4`). |
| `VehicleValueSource::UnknownVirtualSlot1` (Vehicle.h), `KbPad::UnknownVirtualSlot1` (KrustyBikeTypes.h), `FollowCameraJoystickDeviceView::UnknownVirtualSlot1` (FollowCamera.h) | `DeletingDestructor` | JoystickDevice slot 1, offset 0 | 2 | JoystickDevice 0x005541fc slot 1 = 0x00489900; PCJoystickDevice 0x00555ef8 slot 1 = 0x004c28b0 (calls 0x004c28d0, flag test, delete). All three views are the ControlInterface's active joystick (+0x0c). |
| `VehicleKeyTable::UnknownVirtualSlot1` (Vehicle.h) | `DeletingDestructor` | KeyboardDevice slot 1, offset 0 | 2 | KeyboardDevice 0x00554258 slot 1 = 0x00489f00 (the implicit destructor's wrapper); PCKeyboardDevice 0x00555f58 slot 1 = 0x004c43e0. |
| `VehicleContactPoint::UnknownVirtualSlot0` (Vehicle.h) | `DeletingDestructor` | CollisionPoint slot 0; Tire object_offset 0xb8 | 2 | The view is the CollisionPoint base of Tire at +0xb8. Tire's vtable 0x005584fc (object_offset 184) slot 0 = 0x00515730, `sub ecx, 0xac; jmp 0x005133a0`, the thunk to Tire's deleting destructor in the GameObject table at +0xc. CollisionPoint's own slot 0 is 0x0043b300 (vptr store, flag test, delete). |
| `BikeQuadTreeHead::UnknownVirtualSlot0` (Bike.cpp) | `ComputeSortKey` | QuadTreeObject slot 0, offset 0 | 2 | Not a destructor: QuadTreeObject has none. Tire's +0 vtable 0x00558578 has slot 0 = 0x004dc610 (`or ax, 0xffff; ret`), `QuadTreeObject::ComputeSortKey`, and slot 1 = 0x00434ce0 `ComputeQuadTreeCode`. Wave 28's census counted this view among the destructor slots by mistake. |
| `UnknownFontTextureManager` (FontTextureManager.h) | `LoadedFontTextureManager` | type of the static at 0x0065b478 | 2 | The static holds the fonts loaded so far: FontTexture::Load 0x004673d0 calls FindFont on it before reading a cell file (0x004673f3) and AddFont 0x004676c0 after (0x00467612); ~FontTexture 0x00467290 and ~TextService 0x0050ad30 unlist their fonts; Game::Shutdown 0x00468a30 calls DeleteFonts (0x00468a63). Whether it is the base or a member of the list class is still open. |
| `FontTexture::s_UnknownManager65b478` | `FontTexture::s_loadedFonts` | 0x0065b478 | 2 | The same object. Its owning class is still not established. |

The class name was picked with the build in the loop. `FontTextureCache`,
`FontCache`, `FontTextureRegistry`, `LoadedFontList`, `LoadedFontTextures`,
`FontTextureCaches`, `FontTextureCacheManager` and `FontTextureLoadCache`
each reorder two `.rdata$r` RTTI COMDATs in CollisionObject.obj (QuadTreeObject's
`??_R1` moves ahead of CollisionObject's `??_R0`). CollisionObject.cpp only sees
the class through TrackGame.h. `UnknownFontTextureManagerX`,
`LoadedFontTextureManager` and `CachedFontTextureManager` keep the order.
VC6 seems to emit a TU's RTTI records in the order of a hash of the type names
it has seen, so renaming any class can move RTTI in a TU that never uses it.
A rename proof therefore has to compare whole objects, not only the objects
that name the class. The static's name has no such effect.

Left unnamed, with the reasons:

- `ConstraintMethodCollisionModel::UnknownVirtualSlot2`: slot 2 of its
  QuadTreeObject-headed table, the shared bare `ret` 0x0044d710. No caller
  was found.
- `PhysicsBody::UnknownVirtualSlot31/32` (0x004cc0a0, 0x004cc0b0): they store
  +0x180 and +0x184. Only the constructor (0x004cbd1f, 0x004cbd50) and these
  slots write them; there is no reader in the physics code
  (0x004cb000..0x004ce000) and no identified caller.
- `Vehicle::UnknownVirtualSlot78/79` (0x00492220, 0x00492270): joystick
  button 3 / 4 (kind 2) unless the POV hat is pressed, else keyboard DIK_S
  (0x1f) / DIK_X (0x2d). No retail caller, and no binding table names those
  keys' roles, so a name would be tier 3.
- `KbSink::UnknownVirtualSlot2..5`: past the end of Shock's two-entry vtable;
  nothing calls them. Removing them is a declaration edit, not a rename.
- `BaseQuarryEvent::UnknownVirtualSlot28` (0x00464e90) and
  `UnknownVirtualSlot34` (0x004de580): shared empty bodies, and NationalRace
  keeps the same stubs. LoadEventObjects calls 28 between appending the
  particle manager and AttachOverlays. No call to slot 34 was found in the
  loader. A name would come from the call site alone (tier 3).
- `UIDialog::UnknownVirtualSlot30` (0x00470040): it calls the callback at
  +0xd4. Only the constructor writes +0xd4 (0). The 14 retail `call [reg+0x78]`
  sites sit in render, physics, UIControl and quarry-loader code (the last is
  BaseQuarryEvent's AttachOverlays), and none is on a dialog.
- `UnknownLightEmitterTarget`: LightEmitter's +0x9c is written only by the
  constructor (0), and 0x0049de70/0x0049de90 are called only from
  LightEmitter::SetColor (0x0049e0ce) and SetPosition (0x0049e1c3). No
  object of the target's layout (+0xb8 position, +0xd0 RGB colour) was found.

Stale labels for slots named in earlier waves were updated: the
run_calibration.py case names for Scene slots 5, 7, 22 and 23
(`Enable`, `OnEnable`, `OnControlRelease`, `OnControlPress`), the PCGame
reason string (`Game::Initialize`), and the emulator stubs for Camera slots 28
and 29 (`UpdateMatrices`, `LookAt`) and JoystickDevice slot 4
(`GetPovDirection`), and compiler/OPERAND_ORDER.md's TrackGame slot 1 (`Startup`).

Mangled names:

- `??0UnknownFontTextureManager@@QAE@XZ` -> `??0LoadedFontTextureManager@@QAE@XZ`
- `??1UnknownFontTextureManager@@QAE@XZ` -> `??1LoadedFontTextureManager@@QAE@XZ`
- `?s_UnknownManager65b478@FontTexture@@2VUnknownFontTextureManager@@A` -> `?s_loadedFonts@FontTexture@@2VLoadedFontTextureManager@@A`

The view slots have no definitions, so they have no symbols.

## Remaining views and aliases rechecked: D, E and T1-T6 retired (2026-11-28)

The views and aliases left after the passes above were tried as separate
retirements and in combination. Each set was measured on the six
declaration-count windows (Render3D 3173, FillFileList 2258, AddCircuitRow
756, CreateRacers 13400/13428, ReadLight 2102, DrawSelection 1834) and, when
the windows held, by a full VC6 build against the base build. A rebuild of
the unchanged base differs from it only in the PE timestamp. No set holds
every window and also leaves every object identical apart from symbol names,
but D+T1..T6+E holds all six windows and changes only COMDAT order (RTTI
records and thunks; every function's bytes and resolved relocations are
unchanged). COMDAT order is accepted, as for the three views retired
earlier (proof verdict COMDAT-ORDER), so that set landed together. C and F
stay with their notes.

| Id | Old | New | Tier | Evidence |
|---|---|---|---|---|
| C | `GameHiResMeterView` (Game.h), `g_HiResMeter` | `HiResMeter` | 2 | The `GameHiResMeterView` row above. |
| D | `DialogUIAnimView` (DlgProcs.h) | `UIAnim` | 2 | The UIDialog lookup 0x0046e9a0 returns the image entry; GetCurrentTexture 0x00472f90 is UIAnim's (tests/fixtures/uianim_connection_objects.json). |
| E | `Track::LoadTrack(FileStream*, void*, void*, int*, int*)` | `RaceGate*` start and finish | 2 | The `TrackProbe` row above. |
| F | `TireNode::LocalToWorldDirection` (Tire.h) | `SoultreeObject::LocalToWorldDirection` 0x004fd5c0 | 2 | The `TireNode::LocalToWorldDirection` row above. |
| T1 | `UnknownResourceEntry` (ResourceEntry.h) | `ResourceItem` | 2 | Typedef of ResourceItem. |
| T2 | `UnknownVehiclePart` (RaceView.h) | removed (unused) | 2 | Typedef of SoultreeObject. |
| T3 | `UnknownParameterStream` (a: SoultreeObject.h, b: FileStream.h) | removed (unused) | 2 | Typedef of FileStream. |
| T4 | `UnknownPickCallback` (ArcadeObject.h, ObjectPicker.h) | `CollisionCallback` | 2 | ArcadeObject::BuildCollision and ObjectPicker both store the callback in `CollisionObject::onHitCallback` (+0x88), which CollisionObject.h declares as `CollisionCallback`. |
| T5 | `UnknownSceneResourceManager` (SceneManager.h) | `ResourceManager` | 2 | Typedef of ResourceManager. |
| T6 | `UnknownWreckerSkeleton` (Wrecker.h) | `SoultreeObject` | 2 | Typedef of SoultreeObject. |

A typedef mangles as its target, so T1-T6 change no symbol. D renames
`?GetCurrentTexture@DialogUIAnimView@@QAEHXZ` to
`?GetCurrentTexture@UIAnim@@QAEPAVTextureMap@@XZ`, and E renames `?LoadTrack@Track@@QAEHPAVFileStream@@PAX1PAH2@Z` to
`?LoadTrack@Track@@QAEHPAVFileStream@@PAURaceGate@@1PAH2@Z`.

Windows (a dash means all six hold):

| Set | Result |
|---|---|
| C, forward declaration in Game.h | CreateRacers 13394, DrawSelection 1029 |
| C, Game.h includes HiResMeter.h | CreateRacers 13394, DrawSelection 1025 |
| C, extern in HiResMeter.h | CreateRacers 13394, DrawSelection 1029 |
| D | CreateRacers 13394 |
| E | - |
| F, by-value call | UpdateSuspensionProbe 0x00514550 2566 -> 2467 of 4258 |
| T1, T2, T4, T5, T6 (each alone) | CreateRacers 13394 |
| T3a, T3b | - |
| T4+T5, T4+T6, T5+T6 | CreateRacers 13394 |
| T4+T5+T6, T3a+T4+T5+T6, T3+T4+T5+T6 | - |
| D+T1..T6, D+T1..T6+E | - |

Full builds of the sets that hold, and of each single candidate (259
objects; object names as in work/game-build):

| Set | Objects that are not identical apart from names |
|---|---|
| D | DlgProcs, KrustyUI (COMDAT order); BikeRace (CreateRacers bytes) |
| E | SoulTreePhysics, BikeRace, KrustyUI (COMDAT order) |
| T1, T2 | SoulTreePhysics, DlgProcs, KrustyUI (COMDAT order); BikeRace (CreateRacers bytes) |
| T3a | SoulTreePhysics, BikeRace (COMDAT order) |
| T3b | DlgProcs, KrustyUI (COMDAT order) |
| T4, T5, T6 (each alone) | BikeRace (CreateRacers bytes) |
| T4+T5+T6 | BikeRace (COMDAT order: DemoDlg's RTTI records move ahead of VCRInterface's) |
| T3a+T4+T5+T6 | SoulTreePhysics, BikeRace (COMDAT order) |
| T3+T4+T5+T6 | SoulTreePhysics, BikeRace, DlgProcs, KrustyUI (COMDAT order) |
| D+T1..T6+E | BikeRace, DlgProcs, KrustyUI (dialog RTTI records), SoulTreePhysics (SoultreePhysicsObject vtordisp thunks), VisibilityQuadTree (QuadTree RTTI) (COMDAT order); mcm2.exe differs in 1018 bytes |

Every COMDAT-order row also changes the linked mcm2.exe beyond its
timestamp. The order is not a declaration-count window. krustyui.cpp and
dlgprocs.cpp keep their COMDAT order only with no extra declaration:
prefixing 1 to 299 (KrustyUI) or 1 to 63 (DlgProcs) typedefs moves it every
time. bikerace.cpp keeps it at 0, 2, 6, 7, 13, 34, 37, 40 and 59 prefixed
typedefs. One observation, not proven: T3a reorders the units where
SoultreeObject.h's typedef is the first declaration of the name
(SoulTreePhysics, BikeRace), but not KrustyUI, where FileStream.h declares it
first.

- C stays: DrawSelection moves with every spelling, and its headers hold no
  other retirement to pair with.
- F stays: the by-value call moves UpdateSuspensionProbe's frame slots.
- D, E and T1-T6 retired together (the D+T1..T6+E row); none of them
  holds the windows alone.
- `FollowCameraJoystickDeviceView` (FollowCamera.h) stays as tier-2
  evidence of a separate declaration, not a duplicate. FollowCamera's slot
  45 (0x00463a30) tests only `al` of slot 4's result (0x00463d1b,
  0x004641dc, 0x004647a6). PCJoystickDevice::GetPovDirection 0x004c3ba0
  returns a full int, which JoystickDevice.h declares, so the bool
  declaration is what FollowCam.cpp saw.

## Placeholder members of the race, track and sound headers (2026-11-28)

A pass over the files with the most placeholder members: TrackGame.h,
Griddraw.h, BikeRace.h, RaceSound.h/racesnd.cpp, Cube.h/cube.cpp,
uiinfo.cpp and CarProcedural.cpp. Each row is a rename only; no type,
size, offset or declaration order changed. A byte array that covers
exactly one member of the record it views keeps its bytes and takes that
member's name ("bytes kept"), as `skyCube` and `visualCue` already do.
"No retail access" means a search of work/naming/retail.asm found no
operand at the offset on the record's base.

| Owner | Old | New | Tier | Evidence |
|---|---|---|---|---|
| BikeEngineSetup (BikeRace.h) | `field_0x0c[0x24 - 0x0c]` | `suspension` | 2 | BikeRace copies the record from `TrackGameMode::garageOptions` (+0xfd8), a TrackGameGarageOptions whose +0x0c is `float suspension[6]`. It passes the copy to `KrustyBike::Load` as a KbBikeSetup, whose +0x0c..+0x20 are frontComp..rearDamp (sliders "SldFrontComp".."SldRearDamp", wave 2). |
| RacerStateMessage (BikeRace.h) | `field_0x48[0x4c - 0x48]` | `poseBytes` | 2 | The record is network message 1 (KbBikeMessage): BikeRace copies it into a racer's `states[0]`, a KbBikeNetState. KbBikeMessage +0x48..+0x4b are poseIndex/poseState, poseParam, poseBlend and poseLeanBlend. KbNetState calls the same four bytes `poseBytes` (`ApplyStateDelta` 0x004933e0 copies KbNetDelta::poseBytes there). |
| RacerStateMessage (BikeRace.h) | `field_0x55[0x58 - 0x55]` | `pad_0x55` | 2 | KbBikeMessage's last member is the byte loaderKind at +0x54. Its int members align the 0x58-byte message, so +0x55..+0x57 are the tail padding. |
| RacerScoreMessage (BikeRace.h) | `field_0x02[0x04 - 0x02]` | `pad_0x02` | 2 | The same message 10 as KbBikePing, which declares `pad_0x02[2]` before the 4-aligned float score at +0x04. |
| VcrFollowRecord (BikeRace.h) | `field_0x05[0x08 - 0x05]` | `pad_0x05` | 2 | The same record 0x87 as KbNetPacket `{header; request; pad_0x5[3]; followedRacerId}`. The int at +0x08 is 4-aligned. |
| BikeRaceManufacturerRecord (BikeRace.h) | `field_0x00[0x40]` | `displayName` | 2 | KrustyUI+0x48 records are KrustyUIModelRecord (SelectGamePicProcs.h), whose +0x00 is `displayName[0x40]` ("Name"). The view's +0x40 `modelFile` already follows that record. |
| RacerSlot (TrackGame.h) | `field_0xf5[0xf8 - 0xf5]` | `pad_0xf5` | 2 | The constructor 0x00521f30 stores only the byte +0xf4 (`mov byte ptr [esi + 0xf4], 1`). The only other access near the end of the record is the byte read 0x0041ae33 (`[esi + eax + 0x2250]`, TrackGame+0x578+0x1be4+0xf4). Nothing touches TrackGame +0x2251..+0x2253 or TrackGameMode +0x1cd9..+0x1cdb. The int members pad the record to 0xf8. |

### Proof

The tree was built with `python tools/build_game.py` before and after the
change. `work/tmp-audit/objcmp.py --norm` reports 252 objects compared and 0
differing. The two linked mcm2.exe files differ only in the PE timestamp
(file offsets 0xf8 and 0xf9). Render3D 3173/3173, FillFileList 2258/2258,
AddCircuitRow 756/756, CreateRacers 13400/13428 and ReadLight 2102/2102 hold.

### Held back: RacerStateMessage `field_0x50`

The bytes at +0x50..+0x53 are KbNetState's `motionFlags`: KbBikeMessage's
motion, crash and flag bits, then lapGate. KbNetDelta's motionFlags packs
the same bytes. Renamed alone, or with every other row except `poseBytes`,
the build stays identical. Renamed together with `poseBytes`, BikeRace.obj
swaps the type descriptor COMDATs of VCRDlg and DemoDlg. The linked exe
then has `.?AVDemoDlg@@` before `.?AVVCRDlg@@`, but retail has VCRDlg
first (0x00167b40, then 0x00167b70). The subset test was:

| Renamed set | BikeRace.obj |
|---|---|
| each row alone; poseBytes + suspension; motionFlags + pad_0x55 | identical |
| everything except poseBytes; everything except motionFlags | identical |
| poseBytes + motionFlags, with or without other rows | COMDAT order swapped |

`poseBytes` keeps the name because it describes its four bytes exactly. The
placeholder carries a comment that names `motionFlags` as the evidence-backed
candidate. This is the BikeRace COMDAT order that the "Remaining views and
aliases rechecked" section found to be sensitive to declarations.

### Left as placeholders

Write-only, constructor-only or unread members (no name is supported):

- TrackGameMode: `field_0x6a4` is cleared by ResetNetworkRace (0x00522692)
  and LoadingDlg (0x0045106e) and never read. `field_0x1bdc` is cleared by
  ResetDefaults (0x005225bc) and read and written whole by
  LoadProfile/SaveProfile (0x00523406, 0x00523759); no other access.
  `field_0x25e8` is a CombinedDirectoryList created by
  CreateDirectoryLists (0x00522ddf) and deleted by the destructor
  (0x00522635). Nothing scans or reads it.
- TrackGameMode `field_0x6e0`, `field_0xa44`, `field_0xa58`, `field_0xa60`
  and the matching TrackGameInterfaceOptions `field_0x34`..`field_0x44`,
  TrackGameSoundOptions `field_0x0c`/`field_0x24` and
  TrackGameGraphicsOptions `field_0x0c`/`field_0x14`: only the reset
  helpers store them. They are saved with their blocks, and no OptionProcs
  control binds them. There is no access at TrackGame +0xc58..+0xc68,
  +0xfa4, +0xfbc, +0xfd0 or +0xfd8. The two `+ 0xfd8` operands
  (0x0052249f, 0x005234fd) are TrackGameMode code addressing its own
  garage block.
- DebugSocket `field_0x08`: the constructor stores 1000 (0x004ad3b8). No
  method 0x004ad3b0..0x004ad5b0 reads it.
- MSZoneInterfaceBase `field_0x248`: no access in its constructor
  (0x004676a0), in MSZoneInterface.cpp (0x004aa350..0x004aa7c0) or in
  0x0049c2f0..0x0049cb00.
- RaceSound: `field_0x30`, `field_0x58`..`field_0x64` and `field_0x1200`
  are constructor stores (0x004e203d..0x004e205e) or have no access.
  `field_0x40` (a SoundGroup*) is cleared and then only null-tested and
  paused by slot 23 (0x004e4738..0x004e4887); nothing assigns it.
  `field_0x48` is the fourth SoundGroup (racesnd.cpp line 216, stored at
  0x004e25a0), and no Sound is created in it. EngineSoundChannel
  `field_0x40` is only cleared by AssignChannels (0x004e3480).
- GridTerrain/Terrain `field_0x94` is cleared with the per-frame counters
  by PrepareGeometry (0x00507742) and never incremented. The reads at
  0x005079a3 and 0x005088e2 index the quality table at 0x0068a32c
  (table[9]+4), not the terrain. GridVertexCache `field_0x2d54` is a store
  of 0 at 0x0047df22 with no reader. The `field_0xc9c`/`field_0xca0` float
  arms are union arms, which are kept by policy.
- Cube `field_0x12`, `field_0x20`, `field_0x2c` and the CubeFace arrays
  are read from the stream or set by SetVectors (SkyCube passes 0, 0 for
  the last two). The reconstructed cubedraw.cpp reads only `center`, `presentTextures`,
  `sizeCodes`, `visibleCells`, `textures` and `fileFormat`.
- CarProcedural `field_0x58`, `field_0x68`, `field_0x178`..`field_0x180`,
  `field_0x1b8` and `field_0x1e8`: write-only, as the scalar sweep above
  found.
- TagBallState `field_0x38`, KbBikeMessage/RacerStateMessage +0x24: no
  writer or reader was found.
- Multi-member byte arrays (the TrackGameViewOwner, GridTerrain, TagBall
  and RaceSound spans, and RacerDeltaMessage +0x00..+0x15) would need
  declaration splits, which this pass excludes.

## Names that contradicted their Direct3D, DirectDraw and DirectInput roles (2026-11-28)

c229c469 spelled the raw render-state, caps and key arguments with their
SDK names, which exposed locals, parameters and members named for some
other state. Each row is a rename only. No mangled name, type, size, offset
or declaration order changed: the members are non-static data members, and
VC6 decorations do not include parameter names. The evidence is the SDK
constant or API the value is passed to, so every row is tier 2.

| Owner | Old | New | Tier | Evidence |
|---|---|---|---|---|
| `D3DIMSoulTree::DrawCurrentLod` (D3DIMSoulTree.cpp) | `savedCull`, `savedShade` | `savedTexturePerspective`, `savedShadeMode` | 2 | Saved with GetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE / D3DRENDERSTATE_SHADEMODE) and restored with SetRenderState of the same states. |
| `DrawableCube::Render3D` (cubedraw.cpp) | `fog` | `savedShadeMode` | 2 | GetRenderState(D3DRENDERSTATE_SHADEMODE) before the faces, SetRenderState(D3DRENDERSTATE_SHADEMODE) after them. |
| D3DIMSoultreeShadow.cpp and TerrainShadow.cpp shadow draws | `blend` | `savedTexturePerspective` | 2 | GetRenderState(D3DRENDERSTATE_TEXTUREPERSPECTIVE) before the shadow draw, SetRenderState of the same state after it. |
| `EcoDetailLevel` (EcoSystem.h) | `specular` | `gouraudShading` | 2 | `EcoSystem::SetRenderStates` (0x0045ade0) sets D3DRENDERSTATE_SHADEMODE to D3DSHADE_GOURAUD when it is nonzero and D3DSHADE_FLAT otherwise. No other code reads it. |
| `EcoDetailLevel` (EcoSystem.h) | `fog` | `texturePerspective` | 2 | `EcoSystem::Render3D` (0x0045b060) passes it as the D3DRENDERSTATE_TEXTUREPERSPECTIVE value when `bladeRenderer` is set. No other code reads it. |
| PCVideoCard/VideoCard `SetDisplayMode`, `CreateWindowedSurfaces`, `SetFullscreenDisplayMode` parameters | `windowed` | `hardware` | 2 | The flag selects DDSCAPS_VIDEOMEMORY over DDSCAPS_SYSTEMMEMORY (0x004ca790), and a flip chain over the system render surface (`CreateModeSurfaces`); it is also stored in `useFlipChain`. Callers pass `bladeRenderer == 0`. ProfileDisplays passes 0 under "DisabledSoftware" and 1 under "DisabledHardware". Windowed mode is chosen separately, by DDSCL_NORMAL. |
| `PCVideoCard::CreateModeSurfaces` parameter | `fullScreen` | `hardware` | 2 | It receives the `hardware` flag above, and every caller is already full screen. |

DeviceSetup.cpp's `FormatAssignmentName` key table now spells each case as
a DIK_ name. The values come from the DX5 DINPUT.H shipped with VC6 SP3 and
were parsed from the header, not typed by hand. They are held in a local
`enum DeviceSetupKeyCode`, because the unit cannot include DINPUT.H next to
PCInputDevice.h's `DIKeyCode`; 0x29 uses the shared `DIK_GRAVE`.
`KeyboardDevice::ModifierHolds` reads `keyStates[DIK_GRAVE]`. The
`event->key` tests in Dialog and TrackOverlay (0x0d, 0x1b, 0x2f, 0x0a, 8)
were later shown to be WM_CHAR characters; see the next section.

Left unchanged: PCRenderTarget's `memory` local (first a DDSCAPS memory
flag, then reused for that flag plus DDSCAPS_ZBUFFER: vague, not
contradictory). The Overlay/TextService `saved` locals (D3DTSS_ADDRESS) are
also kept.

### Proof

The tree was built with `python tools/build_game.py` before and after the
change. `work/tmp-audit/objcmp.py --norm` reports 251 objects compared and 0
differing. The two linked mcm2.exe files differ only in the PE timestamp
(file offsets 0xf0 and 0xf1). Render3D 3173/3173, FillFileList 2258/2258,
AddCircuitRow 756/756, CreateRacers 13400/13428, ReadLight 2102/2102 and
DrawSelection 1834/1834 hold, and audit_bindings reports 0 findings.

## Mode, flag and type arguments of the game's own APIs (2026-11-28)

The raw values these APIs take are now enums. Each enum sits in a small
header included only by the units that spell its values, following the
DialogEventKind.h precedent. This keeps the declarations out of GameUi.h,
UIDialog.h, GUIManagerCore.h, KeyboardDevice.h and ControlInterface.h,
which gameui.cpp, bikerace.cpp and Terrain.cpp also include.

| Enum (header) | API and values | Evidence | Tier |
| --- | --- | --- | --- |
| `UIControlType` (UIControlType.h) | `UIDialog::FindControl` type and `UIControl::controlType`: 0 any, 1 BUTTON, 2 MULTISTATE, 3 LISTBOX, 4 RADIOBUTTON, 5 STATIC, 6 DROPDOWNLIST, 7/8 VSCROLLBAR/HSCROLLBAR, 9/10 SCROLLUP/SCROLLDOWN, 11 EDITBOX, 12 STATICTEXT | The .dtm parser (0x0046a920) builds each control from its literal "Type" keyword and passes the value to the constructor. The constructors (0x00470170, 0x004731f0 to 0x00479ea0) store it. FindControl (0x0046ebf0) treats 0 as any type. | 1 |
| `UITextAlign` (UITextAlign.h) | `UIControl::SetTextAlign` (0x00470da0): 1 left, 2 center, 4 right, 8 top, 0x10 middle, 0x20 bottom | The parser 0x0046a920 maps the literal "TextAlign" RIGHT/CENTER and "TextAlignV" TOP/BOTTOM keywords to these bits. The text placement code (0x0046f6c0) tests them. | 1 |
| `D3DTextureBlend` (D3DConstants.h) | `PCRenderTarget::SetTextureBlend` (0x004c5740) mode: D3DTBLEND_DECAL, _MODULATE, _DECALALPHA, _MODULATEALPHA, _COPY, _ADD | The values are those in VC98 D3DTYPES.H. The switch in 0x004c5740 maps each one to the stage states that D3D documents for that legacy mode. | 2 |
| `DialogShowFlags` (DialogShowFlags.h) | `GUIManager::ShowDialog` (0x00485a70) flags: 1 in parent, 2 modal, 4 modal with grabbed background, 8 dim, 0x10 full screen | Decoded behaviour: AttachDialog (0x00485bd0) tests &1. Create (0x0046a300) is modal when flags&6. SetModalPause (0x00470070) and GrabBackground (0x004860a0) take &8, and CopyScreenToTexture (0x00486170) halves each pixel when it is set. ShowDialog uses &0x10 to cover the whole screen. | 2, names provisional |
| `InputModifier` (InputModifier.h) | The `modifier` argument of TestInputEvent, IsControlDown, IsDeviceButtonDown and IsButtonDown, all of which end in `KeyboardDevice::ModifierHolds` (0x0048a240): bits 1/2 L/R Shift, 4/8 L/R Ctrl, 0x10/0x20 L/R Alt; 0x3f any, 0x40 exact, 0x80 debug (grave), 0x80000000 none | PCKeyboardDevice::RefreshModifierState (0x004c4830) sets the bits from DIK_LSHIFT through DIK_RMENU and DIK_GRAVE. The special values are ModifierHolds' own tests: 0x80 is honoured only with `testKey`. | 2, names provisional |

Also spelled with SDK names (tier 2, values from VC98 D3DTYPES.H):
TrackOverlay's `SetBlendModes(5, 6)` now reads `D3DBLEND_SRCALPHA,
D3DBLEND_INVSRCALPHA`, and Texmap's SetBlendModes tests of states 0x13/0x14
read `D3DRENDERSTATE_SRCBLEND`/`D3DRENDERSTATE_DESTBLEND`.

The `event->key` question is settled (tier 1, decoded call chain). Event
kind 11 carries the WM_CHAR character: Main.cpp passes WM_CHAR to
PCGame::OnChar (0x004c0340), which reaches UIControl::OnChar (0x00472320).
Kind 12 carries the WM_KEYDOWN virtual key (OnKeyDown 0x004723d0).
TrackOverlay's HandleChatKey (0x0051da30) is fed by BikeRace::OnChar
(0x0041f590) and appends the key with AppendChar. So the tests in
RemoveProfileDlg, SelectGamePicProcs and HandleChatKey are written as
character literals (`'\r'`, `'\n'`, `'\b'`, `'\x1b'`, `'/'`), which add no
declarations. DialogProc.h's `key` comment records both kinds.

Converted call sites: SetTextureBlend 13 (D3DIMSoulTree, PCGame,
CollisionObject), FindControl 411 (EventManager, InGameProcs, KrustyUI,
NetProcs, OptionProcs, SelectGamePicProcs, TrackRecord) and SetTextAlign 9.
ShowDialog has 36 plus the ShowDialog/AttachDialog bodies. The modifier
argument has 92 across 22 units, plus the ModifierHolds body.

### Deferred

- dlgprocs.cpp and ProCircuitProcs.cpp take none of the UI enums. Any one
  of the headers flips DlgProcs' RTTI COMDAT order and moves AddCircuitRow.
  An `edit->controlType = 12` in DlgProcs therefore stays numeric.
- SelectGamePicProcs.cpp takes UIControlType but not UITextAlign or
  DialogShowFlags. Either of those moves FillFileList.
- Character and key-down kinds in DialogEventKind.h (11, 12) are left out,
  because two extra enumerators change DlgProcs; they are described in
  comments at the `case 11`/`case 12` sites instead.
- bikerace.cpp, Terrain.cpp and gameui.cpp are not touched, and their
  modifier, FindControl and ShowDialog values stay raw.
  ControlInterface::QueueEvent's `modifiers = 0x3f` also stays raw.
- DIK key codes and EAX property ids were spelled later, in the third pass
  (see "Key codes, EAX properties and DirectX API flags").
- Network message kinds and race/camera mode values were not converted in
  this pass.

### Proof

The whole game was rebuilt with `python tools/build_game.py`.
`work/tmp-audit/objcmp.py --norm` against the baseline build reports 251
objects compared and 0 differing. win4.sh gives Render3D 3173/3173,
FillFileList 2258/2258, AddCircuitRow 756/756, CreateRacers 13400/13428 and
ReadLight 2102/2102. DrawSelection gives 1834/1834, and audit_bindings
reports 0 findings. The reduced-prelude tests that compile extracted
bodies now include the new headers (device_button_query, input_provider,
gui_show_dialog, krusty_ui_create, leave_race_menu).

### Race modes, event types, camera states and network messages (2026-11-28)

Second pass, with the same rule: a small header per enum, included only by
the units that spell its values, while the struct fields stay `int`. The
strings cited below are LANG.DLL resources, as dumped from
`work/game/MCM2_ISO_Europe/GAME/LANG.DLL`. That ISO's MCM2.EXE hash is not the
one in `work/game/mcm2.exe`, but the ids line up with the retail
`LoadResourceString` call sites quoted here.

| Enum (header) | Field / API and values | Evidence | Tier |
| --- | --- | --- | --- |
| `RaceMode` (RaceMode.h) | `raceSettings.raceMode`: 0 Practice, 1 Single Event, 2 Tournament, 4 Ghost Race | The "RaceModeDropDown" rows in SPEventDlg::HandleEvent (0x0044d950) and MPEventDlg::HandleEvent (0x004f6370) pair each row value with string 0x13f3..0x13f6. Ghost Race is offered in single player only. No row carries 3. | 1 |
| `EventType` (RaceMode.h) | `raceSettings.eventType`: 0 Stunt, 1 Baja, 2 Nationals, 3 Supercross, 4 Tag, 5 Enduro | The "EventTypeDropDown" rows pair 0x13ee "Stunt Event", 0x13ed "Baja Race", 0x13ef "Nationals Race", 0x13f2 "Supercross Race" and 0x13f0 "Enduro Race" with their values. MainDlg::HandleEvent (0x0044b200) matches the buttons to the Teraform\Quarries/Baja/National/SX/Enduro directories. 4 is Moto-Tag (0x13f1 "Moto-Tag Event"): MPEventDlg shows ChkTagBall/ChkStuntMode for it, and KrustyBikeCamera::Tick (0x00497e20) takes the tagEvent view. | 1 |
| `CameraState` (CameraState.h) | `FollowCamera::cameraState` (+0x244) and its saved/resume copies: 0 Chase, 1 Slot, 2 Sky, 3 Rider, 4 User, 5 Bird's-Eye; 6 look back, 7 look at target | For 0..5, KrustyBikeCamera::ShowCameraStateName (0x004982c0) shows string 0x13b9 + state: 0x13b9 "Chase Cam", 0x13ba "Slot Cam", 0x13bb "Sky Cam", 0x13bc "Rider Cam", 0x13bd "User Cam", 0x13be "Bird's-Eye Cam". The behaviour agrees: FollowCamera::Tick hides the rider for 3 (the head view); SetCameraState (0x00466e50) applies presets 0..3 and RestoreCameraPreset for 4; VCRDlg's "ButCamera" and OnControlPress (0x00466ad0) control 0x4c leave 5 before cycling the list. 6 and 7 have no string (ShowCameraStateName skips 6): Tick enters the state while IsLookBackHeld (control slot 55, key 0x38) or IsTargetViewHeld (slot 56, key 0x2a) is down, calls ApplyReverseViewPreset or LookAtTargetPoint, and restores the previous state on release. | 1 for 0..5; 2 for 6/7, names provisional |
| `NetMessageType` (NetMessageType.h) | Type byte of `NetworkInterface::Send` (0x004ac830) and `SendRaw` (0x004ad280), and the `type` that OnNetworkMessage receives: 0x01, 0x02, 0x0a, 0x0d, 0x0f, 0x13, 0x40, 0x4b, 0x83..0x87, 0x89, 0x8e, 0x92, 0xcc..0xcf; bit `kNetGuaranteed` 0x80 | Each value is named after its sender and receiver, which the header cites per value. For example, 0x86 is EventManager::SendRacerResults (0x0045f9a0), 0x8e is RemoveLobbyPlayer (0x004f3a10), whose receiver shows 0x13d1 "The host has removed you.", and 0xcf is NetFile::SendNextChunk (0x004ab1b0). Send passes types with bit 0x80 to SendGuaranteed (0x004acbc0), and HandleReceivedMessage (0x004afa90) answers them with 0x40. Bit 0x20 (the routing trailer cleared by StripMessageTrailer 0x004abd40) is described there but not given its own enumerator. | 2, names provisional |

Converted spellings, counting code only:
- RaceMode: 139 in 14 units.
- EventType: 196 in 13 units. These include the SPEventDlg/MPEventDlg `AddRow` rows next to their strings.
- CameraState: 67 in 7 units, mostly FollowCam.cpp.
- NetMessageType: 44 in 9 units, covering Send/SendRaw first arguments, receiver tests and the 0x80 bit tests in Net.cpp/NetThread.cpp.

Messages from player 0 carry DPSYS ids and keep their DirectPlayMessages.h names.

#### Deferred

- bikerace.cpp spells RaceMode, EventType and CameraState but not
  NetMessageType. Adding NetMessageType.h as a third header moves
  CreateRacers (0x00419970). Its OnNetworkMessage tests (`type == 1`, 13,
  10, 0x85, 0x84) and the `Send(0x84, ...)` start stamp therefore stay
  numeric.
- `!raceMode`/`raceMode` truth tests (BikeAI.cpp and others) stay as
  written. They test "not practice" without naming a value.
- `series` (ProCircuit/ProCircuitProcs `circuit->series`, `SelectSeries`,
  `savedSettings.series`) is a separate field. It indexes `schedules[]` and
  `seriesDirectories[]`, and its values coincide with EventType for Baja,
  Nationals, Supercross and Enduro. Retail never compares the two, so
  EventType is not applied to it.
- Surface/material kinds: the retail strings name parameters
  ("SurfaceTraction", "SurfaceDrag", "SurfaceFriction", "GenerateDirt") and
  model sections ("Material#%i", "LOD %i - Surface %i"). None of them names
  a kind value, so no enum is added.
- DIK key codes and EAX properties: see the third pass below.

#### Proof

The whole game was rebuilt, and objcmp `--norm` against the pre-change build
reports 251 compared and 0 differing. win4.sh gives Render3D 3173/3173,
FillFileList 2258/2258, AddCircuitRow 756/756, CreateRacers 13400/13428 and
ReadLight 2102/2102. DrawSelection gives 1834/1834, and audit_bindings reports
14,506 bindings and 0 findings. DlgProcs, SelectGamePicProcs and
ProCircuitProcs take RaceMode.h, and the first two also take
NetMessageType.h; all three objects stay identical. Reduced-prelude tests
that compile extracted bodies now include the header they spell:
NetMessageType.h in bike_network_connections (NetworkInterface::Send), and
RaceMode.h in followed_racer_collisions, followed_racer_picker_behavior,
nextbike_connections, stats_standings_draw (BikeRace::NextBike),
leave_race_menu_behavior and race_detail_connections.

## Key codes, EAX properties and DirectX API flags (2026-11-28)

Third constant pass. It covers the DIK codes and EAX values deferred above,
plus raw DirectSound, DirectInput and DirectPlay flags that go straight to
an API parameter. SDK `#define`s stay macros, as in the SDK headers. Values
were parsed or copied from the VC98 headers (DINPUT.H, DSOUND.H, DPLAY.H,
DPLOBBY.H) unless the row says otherwise. Every object is byte-identical.

| Names (where declared) | Use sites | Evidence | Tier |
| --- | --- | --- | --- |
| DIK_* (DIKeyCodes.h: the 123 hex-valued DINPUT.H codes as macros, without the 15 aliases) | First argument of `TestInputEvent(code, 0, ...)` and `IsDeviceButtonDown(code, 0, ...)`, `keyboard->IsButtonDown(code, ...)`, and kind-0 `event->control` tests and `case` labels. 103 spellings in 22 units: BikeRace 24, QuarryStuntEvent 14, FollowCamera 9, racesnd 6, Camera 5, TextureMapManager 5, Vehicle 4, trkgame 4, and 1 to 3 each in Terrain, CollisionObject, SoultreeQuadTreeRenderer, VisibilityQuadTree, EcoSystem, EventManager, Fog, Game, GameUi, Krusty3DObjects, PCGame, SceneManager, TrackOverlay and VehicleMethods | Kind 0 is the keyboard (PCControlInterface::IsDeviceButtonDown 0x004bf4f0, case 0). The keyboard reads c_dfDIKeyboard, and PCKeyboardDevice::IsButtonDown (0x004c4570) indexes `keyStates` by the code. | 2 |
| DSPROPERTY_EAX_ALL/_ENVIRONMENT/..., EAX_ENVIRONMENT_GENERIC..._COUNT (EAXProperties.h, enums as in EAX.H) | ProbeEAXSupport (0x004be9e0) probes DSPROPERTY_EAX_ALL and sets EAX_ENVIRONMENT_ARENA. SetEAXEnvironment (0x004bed00) sets DSPROPERTY_EAX_ENVIRONMENT, and SetEAXListenerParameters (0x004bed40) sets DSPROPERTY_EAX_ALL. RaceSound (0x004e3430 for series 3 and 4, OnControlPress 0x004e44e0 on Ctrl+V) switches between EAX_ENVIRONMENT_ARENA and EAX_ENVIRONMENT_MOUNTAINS with zero volume. | The names are from Creative's EAX 1.0 EAX.H, recalled rather than read from a copy in the tree. Retail agrees with them: property 1 takes a 4-byte value and property 0 takes 16 bytes. Environment 9's volume 0.361 and damping 0.332 equal EAX_PRESET_ARENA's. | 2 |
| KSPROPERTY_SUPPORT_GET/_SET (SdkCompat.h, VC98 DSOUND.H) | SupportsProperty's `support` mask in ProbeEAXSupport (3) | Passed to IKsPropertySet::QuerySupport's result test | 1 |
| DSBPLAY_LOOPING, DSBPLAY_LOCHARDWARE, DSBPLAY_LOCSOFTWARE, DSBCAPS_LOCDEFER, DS3DMODE_DISABLE (SdkCompat.h), WAVE_FORMAT_PCM (windows.h) | Sound::Play (0x004bbcd0) and PlayWithOptions play flags, CreateBuffer's `flags | 0x50000` (now GETCURRENTPOSITION2 | LOCDEFER), `Set3DMode(2)`, and `formatTag = 1` (twice) | The play flags reach IDirectSoundBuffer::Play's dwFlags; 0x50000 reaches DSBUFFERDESC.dwFlags; Set3DMode passes its mode to IDirectSound3DBuffer::SetMode. LOCHARDWARE/LOCSOFTWARE/LOCDEFER are DirectX 7 values, from memory, which the VC98 DX5 DSOUND.H lacks. The unit already uses DX7's DS3DALG_NO_VIRTUALIZATION. | 1 for DS3DMODE_DISABLE, DSBPLAY_LOOPING and WAVE_FORMAT_PCM; 2 for the DX7 values |
| DISFFC_RESET/_PAUSE/_CONTINUE (SdkCompat.h) | ResetForceFeedback (0x004c4350), PauseForceFeedback (0x004c4390) | Passed to device slot 22. Its IDirectInputDevice2::SendForceFeedbackCommand identity is inference (PCInputDevice.h). | 2 |
| DPSEND_ASYNC, DPSEND_NOSENDCOMPLETEMSG, DPPLAYER_SERVERPLAYER, DPGETCAPS_GUARANTEED, DPOPEN_CREATE/_JOIN, DPENUMPLAYERS_REMOTE, DPRECEIVE_ALL (SdkCompat.h) | SendEx 0x600 (3 sites), CreatePlayer 0x100 (2), GetCaps 1 (2), Open `flags | 2` / `| 1`, EnumPlayers 0x10, Receive 1 | Each value is passed directly as the dwFlags of the IDirectPlay4 method declared in Net.h. NOSENDCOMPLETEMSG (0x400) is DirectX 6, from memory. Note that retail passes DPENUMPLAYERS_REMOTE, not DPENUMPLAYERS_SESSION, with a session GUID. | 1 (VC98 values); 2 for NOSENDCOMPLETEMSG |
| DPLMSG_STANDARD, DPLSYS_GETPROPERTY, DPLSYS_GETPROPERTYRESPONSE (SdkCompat.h) | SendLobbyMessage flags (2 sites), request type 7 and response type 8 (2 sites each) | VC98 DPLOBBY.H defines these. The old comment, which said VC6's headers predate them, was wrong and is corrected. | 1 |

### Header and tie-break notes

- DIKeyCodes.h is macro-only. It leaves out the eight codes that
  PCInputDevice.h's `DIKeyCode` enum declares, but only when that header has
  been seen. The test is `#ifndef DIERR_INPUTLOST`, a macro PCInputDevice.h
  already defines. Units without it get those eight as macros (Vehicle.cpp
  uses DIK_LCONTROL). A new guard macro in PCInputDevice.h itself was tried
  first and changed KrustyUI.obj's RTTI COMDAT order. Including
  DIKeyCodes.h in bikerace.cpp moved that unit's RTTI COMDAT order in an
  earlier trial; on 2026-12-07, at two include positions, it changed
  CreateRacers at +538 instead ([BIKERACE.md](BIKERACE.md#key-codes)).
  Even macro names, then, can move code and COMDAT order.
- bikerace.cpp therefore defines only the 13 codes it tests, as local
  macros. That form is identical; the three include positions tried were
  not.

### Left numeric

- `PlayWithOptions(0, 1, 0)` in EventManager.cpp and SceneManager.cpp was
  left in this pass; the next section spells it DSBPLAY_LOOPING.
- The GUID at 0x00556d20 is `DSPROPSETID_EAX_ReverbProperties` since W6 T2
  (2026-12-13): EAX 1.0's eax.h names it so, and the next GUID,
  DSPROPSETID_EAXBUFFER_ReverbProperties, follows it as in that header.
- `SetEAXListenerParameters`' size 16 (PCAudio.cpp cannot see RaceSound.h's
  EaxReverbProperties), the DIPROPHEADER `headerSize = 0x10` stores, and
  CreateBuffer's format arguments (0x400, 11025, 16, 2) are left as written.
- Joystick and mouse controls (kind 1/2) and VehicleKeyTable lookups are not
  key codes and keep their numbers.
- Win32 dialog and window values (MB_*, WS_*, SW_*, PM_*, LB_*) were already
  spelled. No raw value remained in Main.cpp, PickDevice.cpp or
  ImeUiState.cpp.

### Proof

The whole game was rebuilt with `python tools/build_game.py`.
`work/tmp-audit/objcmp.py --norm` against the pre-change build reports 251
compared and 0 differing. win4.sh gives 3173/3173, 2258/2258, 756/756,
13400/13428 and 2102/2102, and audit_bindings reports 14,506 bindings and 0
findings.

## SDK pads and write-only leftovers rechecked (2026-11-28)

This pass looked at the placeholder members that sit outside the units other
work had in hand. The candidates were the SDK-shaped pads (DIDEVCAPS,
DIDEVICEOBJECTINSTANCEA, DDBLTFX, DDSURFACEDESC, DDSURFACEDESC2,
D3DDEVICEDESC7, DDCAPS) and the remaining `field_0xNN` members.

### Proposed and not kept

`GR_BitString` `field_0x0c`/`field_0x10`/`field_0x14` could be `input`, `mask` and
`rack`: the constructor (0x00423d50) stores the buffer, `0x80` into an
`unsigned char` and 0, the layout and constants of the LZW15V BIT_FILE reader
state that Lzw.h already names (external code, context only). Nothing in retail
reads the three members, so they stay placeholders by the write-only precedent.

### Tried and reverted

Every SDK split below was written from the VC98 header layout and then
reverted. None of them is in the tree.

| Header | Split | Units that changed |
| --- | --- | --- |
| PCInputDevice.h | DIDEVCAPS +0x18..+0x28, DIDEVICEOBJECTINSTANCEA +0x124..+0x13a | bikerace.cpp, krustyui.cpp |
| PCVideoCard.h | DDBLTFX +0x04..+0x4c and the two colour keys; DDCAPS +0x1c4..+0x1ec | BikeRace, DlgProcs, KrustyUI, OptionProcs, SelectGamePicProcs |
| RenderInterfaces.h | DDSURFACEDESC2 +0x1c/+0x20 and the colour keys at +0x28..+0x3f | all six dialog and race units |
| MediaControl.h | DDSURFACEDESC colour keys, `ddpfPixelFormat` (+0x48), `ddsCaps` (+0x68) | all six |
| PCRenderTarget.h | D3DDEVICEDESC7 `dpcLineCaps` and the tail from +0x1cc to +0x24f | BikeRace, DlgProcs, KrustyUI |
| TextureCache.cpp | its own DDBLTFX copy, `BltFillEffects` | TextureCache.cpp itself: DrawSelection's .text (section 103) |

"All six" means bikerace.cpp, dlgprocs.cpp, krustyui.cpp, OptionProcs.cpp,
ProCircuitProcs.cpp and SelectGamePicProcs.cpp. In each of these units the
RTTI `.rdata$r` COMDATs come out in a different order. This is the Wave 18
declaration count again: every one of these headers is in the include
closure of those six units.

A pure rename can flip the order too. Bike's loader (0x004fb578..0x004fb5d8)
stores the rider's box inverse inertia, 1 / (riderMass / 12 * (a^2 + b^2))
per axis, into SoultreePhysicsBaseObjectCore `field_0xfc`. The member would
be `riderInvInertia` (tier 2). bikerace.cpp includes that header, and the
member name was varied with nothing else changed:

- These names leave bikerace.cpp identical: `field_0xfd`, `aaaa`,
  `abcdefghij`, `bcdefghijk` and `abcdefghijk` (10 or 11 characters, or
  fewer).
- These names move its RTTI COMDATs: `riderInvInertia`, `riderInvInertiaX`,
  `invInertiaRider`, `respawnPosition2`, and every test name of 12, 13, 14,
  15, 16, 20, 24, 28, 32, 36, 44 or 60 characters.

So in that header the total length of the identifiers matters, not only
the number of declarations. The member stayed `field_0xfc`: choosing an
11-character name to fit the limit would be compiler gaming. On a later tree
the same rename left bikerace.cpp IDENTICAL and was applied
([engine pass](#engine-rename-2026-12-20)). The scripts are
in the session scratchpad (`each.sh`, `without.sh`, `cc.sh`). Each one
compiles a single unit with `tools/compile.py` and compares it with the
baseline object using `objcmp.py --norm`.

### Write-only or unproven, left as placeholders

Retail was checked inside each unit's extent. These members have no reader,
or their only writes are constants or unnamed values:

- EngineGearbox `field_0x74`, `field_0x80` (3000), `field_0x14c` (rpmHigh, or
  10000) and `field_0x1d8` (ctor `arg6`). The only accesses in
  0x004d2940..0x004d333f are stores.
- MemTagStack `field_0x14` and `field_0x18`. The only accesses are the
  constructor's stores at 0x004a2b0a and 0x004a2b1e.
- ParticleManager `field_0x1f90`. It is stored at 0x004ba3e6 and 0x004ba660
  and never read.
- TextService `field_0x08` (0.2). The only access in 0x0050ac30..0x0050be80
  is the constructor's store.
- Tire `field_0x298`. It receives a per-wheel argument from the loader
  (call at 0x004084d7, fifth argument). The only Tire-range access is the
  store at 0x0051328a.
- CacheTexture `field_0x188`. CopyMipLevels sets it instead of uploading
  when the display has no partial blits, and nothing reads it. It stays by
  the write-only precedent above.
- CarProcedural `field_0x178`..`field_0x180` (Create's `a13`..`a15`). The
  only caller, the Scene loader, passes 0, 0, 0.
- Cube `field_0x20`/`field_0x2c`. The only SetVectors caller (SkyCube,
  0x004fb29c) passes null for both.
- MediaControl `field_0x4c` (only released) and SoultreeMaterial
  `field_0xb8` (saved and loaded, and no text key sets it).
- DirectoryEntry `field_0x108`. Its values 3 and 5 come from
  CombinedDirectoryList's merge, but their meaning is not established.

### Proof

The whole game was rebuilt with `python tools/build_game.py`.
`work/tmp-audit/objcmp.py --norm` against the baseline build reports 251
objects compared and 0 differing. win4.sh gives Render3D 3173/3173,
FillFileList 2258/2258, AddCircuitRow 756/756, CreateRacers 13400/13428 and
ReadLight 2102/2102.

## Raw byte-offset casts retired (2026-11-28)

The `((char*)p + 0xNN)` casts in reconstructed source now name the member
they reach. Each typed form uses a member that a header already declared. No
member, size or offset changed. Where the object is a different class than
the pointer's static type, the cast happens at the use site, as before.

| Site | Old | New | Tier | Evidence |
|---|---|---|---|---|
| OptionProcs.cpp, dlgprocs.cpp `InterfaceOptionsOf`/`SoundOptionsOf`/`ControlOptionsOf` | `game + 0xc24`, `+ 0xf98`, `+ 0xfe0` | `&game->mode.instrumentOverlayOn`, `&game->mode.cdAudioOn`, `game->mode.responseSliders` | 2 | `mode` sits at TrackGame +0x578. TrackGame.h already places each block's first member at TrackGameMode +0x6ac, +0xa20 and +0xa68. `GraphicsOptionsOf` already used `&game->mode.displayModeIndex`. |
| OptionProcs.cpp `UnknownMessagesOf` | `game + 0x19d4` | `MessagesOf`, returning `game->mode.resourceStrings` | 2 | +0x578 + 0x145c. These are the ten 0x80-byte strings that OptMessagesDlg binds to the "Message0".."Message9" edit boxes. The accessor is a static inline with no symbol. |
| Griddraw.cpp ReadNode | `data + 0x180`, `blockRanges + 0xc0`, `extra + 0x40` | `data + 1`, `(GridBlockRange*)blockRanges + 16`, `extra + 1` | 2 | One 0x540-byte DebugCalloc holds the 0x180-byte GridNodeDrawData, sixteen 12-byte GridBlockRanges, the 0x40-byte GridNodeExtra and its sixteen 0x2c-byte GridBlockRecords. The 0x1c0 block has no ranges. |
| Griddraw.cpp WalkVisibleQuadrants | `vertexBuffer + 0xc`, `0x20` | `&((GridVertex*)vertexBuffer)->nx`, `sizeof(GridVertex)` | 2 | LightVertices takes the normals and the stride of the 32-byte GridVertex. |
| Vehicle.cpp ApplyCollisionEvent | `other + 0x10a` | `other->asleep` | 2 | SoultreePhysicsBaseObject +0x10a. Bike.cpp and SoulTreePhysics.cpp already spell the same store. |
| Vehicle.cpp AddWheel | `wheel + 0xb8` | `&wheel->contactPoint` | 2 | VehicleWheel +0xb8, the CollisionPoint base of Tire. |
| Bike.cpp ApplyCollisionEvent (kind 100) | `*(int*)(other + 0x3bc)` | `(int)other->modelNode` | 2 | D3DIMSoultreeCharacter (+0x21c) `modelNode` (+0x1a0). Vehicle.cpp reads it the same way. |
| Vehicle.cpp, Bike.cpp ApplyCollisionEvent (kind 0x69) | `body + 0x34`, `body + 0x40` | `CarProcedural::carModel`, `pathVelocity` | 2 | QuarryStuntEvent tags the car's body collider with `SetOwner(car, 0x69)`, so the event's owner (+0x60) is the CarProcedural. |
| Vehicle.cpp, Bike.cpp ApplyCollisionEvent (kind 0x2711) | `body + 0x1a0`, `body + 0x224` | `CollisionCharacter::modelNode`, `nodeVelocity` | 2 | CollisionCharacter::Load tags its collider with `SetOwner(this, 0x2711)`. |
| SoulTreePhysics.cpp UpdateAttachmentEffects | `sceneNode + 0x1bc` | `((D3DIMSoultreeObject*)sceneNode)->lightManager` | 2 | D3DIMSoultreeObject +0x1bc is the LightManager. The local SoultreeLightList view stays, because its count (+0x2c) and items (+0x30) are LightManager's lightCount and lights, and `shadowLight` keeps its view type in SoultreePhysicsBaseObjectCore.h. |
| SteeringControl.cpp destructor | `(GameObject*)((char*)node + 0xc)` | `GameObject* base = node` | 2 | SoultreeObject : QuadTreeObject (0xc bytes), GameObject. The one-line `node->Release()` gives the same code. It drops a line record from the destructor's `.lf`, though, so objcmp reports the object as different. |
| CollisionCharacter.cpp Load | `modelNode + 0x140` | `modelNode->firstChild` | 2 | SoultreeObject +0x140. |
| ConstraintMethodCollisionModel.cpp ConstraintContactCallback | `*(PhysicsBody**)(other + 0xc4)` | `((ConstraintMethodCollisionModel*)other)->body` | 3 | The class is inferred from the layout. A kind-0x3ea object carries a PhysicsBody pointer at +0xc4, the same as this class's `body`. No retail store of 0x3ea to `ownerType` was found. |
| Quadtree.cpp QuadTreeNode::Grow | `node + 0x14` | `node + 1` | 2 | The 0x14-byte node is reallocated to 0x24 bytes, so its four child pointers sit right after it. |
| CollisionPoint.cpp CollisionRefreshContact | `*(char**)(surfaceOwner + 0xa4)` then `+ 0x3a0` | `((Scene*)surfaceOwner)->environment->surfaceFriction[]` | 2 | Bike's loader passes `track` and Scene's loader passes `this` as the owner. Scene +0xa4 is the SceneEnvironment, and +0x3a0 is its `surfaceFriction[8]`. `surfaceType &= 7` keeps the index in range. |
| Tire.cpp TireCollisionCallback | `__fastcall` call through `vtable + 0xcc` | `((Vehicle*)other->ownerObject)->IsSpawnProtected()` | 2 | Kind 100 is KrustyBike's tag. Vehicle slot 51 (+0xcc) returns `spawnProtected`. Bike.cpp's callback makes the same call. |

The typed forms needed four new includes: CarProcedural.h and
CollisionCharacter.h in Vehicle.cpp and Bike.cpp, SceneManager.h in
CollisionPoint.cpp, and VehicleCore.h in Tire.cpp. Including Vehicle.h in
Tire.cpp fails because Math3D.h's `kVec3*` clash with Tire.cpp's own. Each
include is a declaration change in its unit, so the whole game was compared.

Still raw, with the reasons:

- `TireContactOwner` (Tire.cpp), `BikeKindParty`/`BikeBodyObj` (Bike.cpp)
  and `UnknownEventPlayerMessage` (EventManager.cpp) are views over several
  owner or message classes. They are not single casts.
- Camera.cpp `((float*)viewport)[4..5]` is D3DVIEWPORT7's dvMinZ/dvMaxZ in an
  `int viewport[6]`. Typing it would change the declaration.
- gameui.cpp's `((int*)position)[0..1]` reads a point passed as an `int`
  argument, so the fix would be a signature change.
- Net.cpp and NetThread.cpp's `*(short*)(message + 2)` and similar reads,
  and the pixel indexing in EcoSystem.cpp and gameui.cpp, parse byte
  buffers. They are not member accesses.
- The remaining `Unknown*` names keep the reasons given in the Wave 28 table
  and the 2026-11-28 destructor-slot section. No new RTTI, vtable,
  constructor or string evidence was found for them. The static and global
  types (`UnknownKrustyUIVector`, `UnknownSoultreeStaticVector`,
  `UnknownVisibilityStatic`, `UnknownFilterKeys`) also appear in decorated
  symbol names.

### Proof

The whole game was built before and after with `python tools/build_game.py`.
`work/tmp-audit/objcmp.py --norm` reports 251 compared and 0 differing.
win4.sh gives 3173/3173, 2258/2258, 756/756, 13400/13428 and 2102/2102.
audit_bindings reports 14,506 bindings and 0 findings.

## HRESULT switches, joystick values and stale comments (2026-11-28)

Fourth constant pass. It names the SDK values that were still raw in the
input, network, sound and movie units, and fixes comments and docs that
used retired names. As in the earlier passes, SDK values were local
`#define`s in the unit, because these units declare the interfaces
themselves and include no SDK header. W5 S5 (2026-12-07) moved them into
`src/sdk/SdkCompat.h` ([UNITS.md](UNITS.md#sdk-names));
the tables here name the header that declares each one now. Every object is byte-identical.

| Names (where declared) | Use sites | Evidence | Tier |
| --- | --- | --- | --- |
| DPERR_* (SdkCompat.h, 64 macros plus DPERR_OUTOFMEMORY as DPERR_NOMEMORY) | The 64 `case` labels of ReportDirectPlayError (0x004ad5a0), and the uses of the former NET_DPERR_*/NET_E_* macros (BUFFERTOOSMALL, INVALIDPLAYER, NOTLOBBIED, INVALIDOBJECT, CONNECTING, PENDING, OUTOFMEMORY) | Each case prints its own name as a retail string. 57 values match VC98 DPLAY.H. The seven marked `// DX6` (CONNECTIONLOST, UNKNOWNMESSAGE, CANCELFAILED, INVALIDPRIORITY, ABORTED, CANCELLED, NOTHANDLED) are newer than that header, so their values rest on the retail switch alone. | 1 |
| DPERR_INVALIDPARAM, DPERR_BUFFERTOOSMALL (SdkCompat.h) | ReceiveMessages' two invalid-interface returns and its Receive result test | They replace NET_E_INVALIDARG and NET_DPERR_BUFFERTOOSMALL. The value 0x80070057 is the one ReportDirectPlayError prints as DPERR_INVALIDPARAM. | 1 |
| DIERR_*, DI_*, E_PENDING (SdkCompat.h, 33 macros) | The 35 `case` labels of ReportDirectInputError (0x004bf6a0). Where a string lists several names, such as "DIERR_OBJECTNOTFOUND\|DIERR_NOTFOUND", the label uses the first. DIERR_INPUTLOST and DIERR_NOTACQUIRED come from PCInputDevice.h. | Retail strings, and all 35 values and every listed alias match VC98 DINPUT.H and WINERROR.H (checked by script). The unit cannot see windows.h, so E_PENDING is a local macro. | 1 |
| DIERR_INPUTLOST, DIERR_NOTACQUIRED (PCInputDevice.h, existing) | PCJoystickDevice::CheckPollResult's retry test | Same values and form as the existing macros | 1 |
| DIJOFS_X..RZ, DIJOFS_POV(n), DIJOFS_BUTTON(n) (SdkCompat.h) | ButtonIndexFromOffset's 32 cases, ReadBufferedState's axis (12) and POV (4) cases, the effect axes (6 stores), and `button + 0x30` triggers (2) | The device uses c_dfDIJoystick, and the offsets equal DINPUT.H's FIELD_OFFSET(DIJOYSTATE, ...) values. The SDK form needs DIJOYSTATE, so the macros give the offsets as numbers. | 1 |
| DIDC_FORCEFEEDBACK, DIEFF_OBJECTOFFSETS, DIEFF_POLAR, DIEP_DIRECTION, DIEP_TYPESPECIFICPARAMS, DIEB_NOTRIGGER, DIEGES_PLAYING (SdkCompat.h) | DIDEVCAPS flags test (1), effect `flags = 0x22` (4), trigger -1 (3), SetParameters (2), GetEffectStatus result (1) | Passed straight to the DIDEVCAPS and DIEFFECT fields and to the effect methods. Those method identities are inference (PCJoystickDevice.h), so these are tier 2. | 2 |
| DIDEVTYPEJOYSTICK_GAMEPAD/RUDDER/WHEEL/HEADTRACKER, DIDEVTYPEMOUSE_FINGERSTICK/TOUCHPAD/TRACKBALL (SdkCompat.h) | `GET_DIDEVICE_SUBTYPE(deviceType)` tests (3 joystick and 4 DetectSubtype tests; 3 mouse tests) | GET_DIDEVICE_SUBTYPE is DINPUT.H's macro (PCInputDevice.h), applied to DIDEVICEINSTANCE.dwDevType | 1 |
| DSBPLAY_LOOPING (EventManager.cpp, SceneManager.cpp) | `PlayWithOptions(0, DSBPLAY_LOOPING, 0)`: crowd loop (1), Scene::Enable and OnEnable (2) | PlayWithOptions passes its second argument to IDirectSoundBuffer::Play's dwFlags (PCAudio.cpp). Both units take it from SdkCompat.h's dsound.h group. | 1 |
| STREAMTYPE_READ, STREAMSTATE_RUN/STOP, AMMSF_ADDDEFAULTRENDERER, DDSFF_PROGRESSIVERENDER, SSUPDATE_ASYNC, COMPSTAT_WAIT, VFW_E_NO_AUDIO_HARDWARE (SdkCompat.h); DDBLT_WAIT (D3DConstants.h); E_FAIL (windows.h) | 13 sites: Initialize, AddMediaStream, the no-audio-hardware test, CreateSample, CompletionStatus, Update, the BlitFrame flags and failure return, SetState (4) and IsRunning | VC98 AMSTREAM.H, MMSTREAM.H, DDSTREAM.H and VFWMSGS.H, for the interfaces MediaControl.h declares | 1 |

### Comments and docs

- Comments that used retired names now use the current members: BikeCore.h
  (`riderCharacter->modelNode`, `controlInput`), Bike.h, Bike.cpp
  (`controlInput`, `maxFall/maxRise and smoothTime`),
  SoultreePhysicsCharacterCore.h, PhysicsBody.h (`GameObject::isEnabled`),
  D3DIMSoultreeCharacter.h and Cube.h.
- Docs: SOULTREE.md#bike-rider-node-connections (the retired BikeA1A0/BikeA5C4/BikeA34
  views, now `D3DIMSoultreeCharacter::modelNode`), BUILDING.md#building-the-game-from-c (the
  former G3SampleMotion helper), TRACKOVERLAY.md (`Overlay::TintRows`) and
  FOLLOWRACER.md (EventKbScoreBoardView, retired for BonusObjectManager).
- To find these, every backticked identifier in docs/*.md (except this file)
  was checked against the names in src, samples, tests and tools, and
  comment-only placeholder names were checked the same way. About 190
  identifiers were missing from code. Read by hand, nearly all were
  deliberate history (retired bring-up files and views next to "former",
  "retired" or "was"), SDK or CRT names, or pieces of decorated symbols.
  The ones above were the only stale ones.

### Left numeric

- Camera's `unsigned int viewport[6]` and its `((float*)viewport)[4..5]`
  casts. VC98 has no D3DVIEWPORT7, about nine units index the array, and
  typing it changes Camera.h's declarations, the kind of change that has
  moved RTTI COMDAT order before. PCVideoCard.cpp keeps its own local
  `D3DViewport7` struct.
- NetThread's `WaitForMultipleObjects(...) != 2` and its cases 0 and 1 are
  indices into its own event array, not SDK values.
- `events[i].data & 0x80` (a button's down bit, with no SDK name),
  `0xffff` beside the centred POV value, MediaControl's Restart
  `Update(0, ...)`, and `RegOpenKeyEx(...) == 0`.
- The ZoneReport parser's 0x80070005 is a result of the game's own API.
- Terrain.cpp's raw SetRenderState and SetTextureStageState values were not
  touched. Terrain, BikeRace and GameUi are left out of these passes.
- Game timer, menu and resource-string ids have no SDK name.

### Proof

The whole game was rebuilt with `python tools/build_game.py`.
`work/tmp-audit/objcmp.py --norm` against the pre-change build reports 251
compared and 0 differing. PCControl.cpp first failed to compile on
E_PENDING; that is why the macro is local. win4.sh gives 3173/3173,
2258/2258, 756/756, 13400/13428 and 2102/2102, and audit_bindings reports
14,506 bindings and 0 findings.

Tests that compile single functions out of a unit need the unit's macros
too. `tools/unit_source.py` gained `define_lines`, which the two joystick
behaviour tests now pass as the prelude, and MediaControl.cpp's block sits
before `#define TARGET()`, inside the prelude its test already copies. The
SceneManager.cpp object pin in soultree_attachment_emitters_objects.json
was repinned: the three added lines move only its line records, and
objcmp, which skips debug sections, reports it identical.

## Encoded strings, radar statics and the axis helper (2026-11-29)

A readability pass over Game, GUIManager, TrackOverlay, Krusty3DObjects,
SceneManager, ParticleEmitter, KrustyBike, Bike, VisibilityQuadTree,
soultree, SoulTreePhysics, the two shadow units, Motnctrl, Particles and
Terrain. Most of the remaining `field_0x` members of these units are
written but never read, or only streamed, so they keep their placeholders.

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| Game.cpp (.data 0x0056b334) | `s_UnknownEncoded56b334` | `s_rainbowStudiosKey` | 1 | Decodes (XOR 0x5b) to "SOFTWARE\Rainbow Studios\\". CreateObjects opens it under HKEY_LOCAL_MACHINE. |
| Game.cpp (.data 0x0056b350) | `s_UnknownEncoded56b350` | `s_testKeyValueName` | 1 | Decodes to "TestKey". CreateObjects reads it as a REG_DWORD into `testKey`. |
| TrackOverlay.cpp (.data 0x0057513c) | `s_UnknownGlobal57513c` | `s_radarZoom` | 2 | RadarOverlay::OnControlPress steps it with '.' and ',' and clamps it to 1..5. LoadMap and the zoom keys divide the map scale by it. |
| TrackOverlay.cpp (.data 0x00575140) | `s_UnknownGlobal575140` | `s_wasAirborne` | 2 | InstrumentOverlay::Render3D stores `krustyBike->airborne` into it every frame (0x00518bc7) and tests it first (0x00518b44) to latch the take-off speed. |
| Math3D.h, AxisSettle.cpp (0x004cb6e0) | `UnknownAxisSettle_4cb6e0(a, b, c, dt, mask)` | `AddAccelerationWithoutReversal(velocity, accel, added, dt, mask)` | 3 | Both callers are ApplyWorldTorque (KrustyBike 0x00495d51, SoulTreePhysics 0x0050229f). They pass `&angularVelocity`, the angular acceleration and the torque's local acceleration, so the first two parameter names are tier 2. The function name describes the decoded arithmetic: `added` never starts an axis at rest and never reverses a moving one. What the torque models (friction, say) is not established. |

Kept placeholders:

- The .bss statics `s_UnknownGlobal68a448`, `s_UnknownGlobal68a440`,
  `s_UnknownGlobal68a444` and `s_UnknownVector68a400`..`68a430`
  (TrackOverlay.cpp), `s_UnknownFile65b4ac` (Game.cpp) and the SceneManager
  vector statics were renamed and then reverted. VC6 lays out .bss statics
  by name, not by declaration order. The rename moved their section
  offsets, so the objects were no longer identical. The 0x0068a448 role
  (the held, decaying speedometer value) is now in the comment.
- `s_UnknownFile65b4ac` is touched only by the constructor and destructor
  (0x00467a05, 0x00468a16).

Constants: GUIManager.cpp (which includes windows.h) names the IME
composition font's `lfQuality`, `lfPitchAndFamily`, `lfCharSet`,
`lfOutPrecision`, `lfClipPrecision` and weights, and the two CreateFontA
precision arguments. TrackOverlay.cpp gains local `OUT_DEFAULT_PRECIS` and
`CLIP_DEFAULT_PRECIS` defines (both 0, as in wingdi.h) for its three LOGFONT
setups and its CreateFontA call.

Comments: "moved from samples/..." narration and session tags were
dropped from the status lines. Status values, evidence and the forms tried
are unchanged.

### Proof

`work/tmp-audit/objcmp_map.py --norm` (objcmp with an old-to-new symbol
name map) compares every rebuilt object with the pre-change build and
reports all 227 identical. The linked mcm2.exe differs from the pre-change
link only in the PE TimeDateStamp. win4.sh gives 3173/3173, 2258/2258,
756/756, 13400/13428 and 2102/2102, DrawSelection is 1834/1834, and
audit_bindings reports 14,457 bindings and 0 findings.

## Detail tables and shared-layout splits (2026-11-29)

A second readability pass over TrackGame, Griddraw, GameUi, racesnd,
Cube, UiInfo, UIDialog, MSZoneInterface, EcoSystem, CarProcedural,
BikeRace and the two video-card units. Almost every `field_0x`/`Unknown`
name left in these units is a constructor-only store, has no access in
retail, is a union arm or is only streamed, so it keeps its placeholder.

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| EcoSystem.cpp (.data 0x0056a600) | `g_UnknownGlobal56a600` | `s_softwareDetailLevels` | 2 | EcoSystem::Create (0x004594d0) selects it when `g_TrackGame->bladeRenderer` (the software renderer) is set. Its entries use the 1555 billboard format. |
| EcoSystem.cpp (.data 0x0056a740) | `g_UnknownGlobal56a740` | `s_hardwareDetailLevels` | 2 | It is the other arm of the same choice, and its entries use the 4444 format. |
| Griddraw.h GridTerrain +0x30..+0x37 | `field_0x030[8]` | `colorMapper`, `directDrawPalette` | 2 | GridTerrain is Griddraw's view of Terrain. The names come from Terrain.h +0x30/+0x34. |
| Griddraw.h GridTerrain +0x44..+0x5f | `field_0x044[0x1c]` | `heightField`, `boundsMin[3]`, `boundsMax[3]` | 2 | The same view; the names come from Terrain.h +0x44/+0x48/+0x54. |
| GameUi.h +0x126 | `field_0x126[2]` | `pad_0x126[2]` | 2 | Alignment padding. `controlName` ends at +0x126 and the int that follows is 4-aligned. |

The .data tables are static, and .data keeps declaration order, so the
rename moves nothing. EcoSystem.bindings.json was renamed to match.

### Tried and reverted

Each of these splits takes its names from a layout that another class
already names. Each one changed objects in a full build, through the
declaration-count tie-break on `.rdata$r` COMDAT order, so it was
reverted:

- TrackGame.h TrackGameInterfaceOptions `field_0x48[0x318]` split into
  `trackNames[6][0x80]` and `trackIndices[6]`, after TrackGameMode
  +0x6f4/+0x9f4. Six objects differed: Terrain (.text relocs),
  SoulTreePhysics and ProCircuitProcs (.text), and VisibilityQuadTree,
  BikeRace and KrustyUI (`.rdata$r`).
- TrackGame.h TrackGameViewOwner `field_0x40[0x1c]` and
  `field_0x78[0x24]` split with BaseQuarryEvent's names (`eventTerrain`
  .. `projectedShadow`, `particleManager` .. `alphaTextureGroup`). Four
  objects differed: SoulTreePhysics (.text), BikeRace, DlgProcs and
  KrustyUI (`.rdata$r`).
- BikeRace.h RacerDeltaMessage `field_0x00[0x16]` split with KbNetDelta's
  names (`type`, `position`, `step`, `angles`, `angularVelocity`,
  `velocity`, `motionFlags`, `poseBytes`). BikeRace.obj's `.rdata$r`
  relocs and .data changed.

KbNetDelta (KrustyBikeTypes.h) already documents the RacerDeltaMessage
layout. TrackGameMode and BaseQuarryEvent do the same for the other two.

### Kept placeholders

- The EcoSystem .bss statics `g_UnknownGlobal59aefc`, `59af00`, `59af0c`,
  `59af10` and `59af14` are left alone. VC6 lays out .bss by name, so a
  rename would move them. 0x0059af14 already carries its role (the active
  detail table) in a comment. The same rule leaves the `s_UnknownVector*`
  .bss statics in racesnd, SceneManager, TrackOverlay and TypeRegistry.
  They look like the zero vector and the three axes, but they stay as
  they are. TrackOverlay's .bss placeholders `s_UnknownGlobal68a440`,
  `68a444` and `68a448` stay for the same reason.
- UIDialog:
  - +0xc0, +0x184, +0x188 and +0x7f14 are stored only by the constructor.
  - +0x150, +0x7f08 and +0x7f38 are never accessed.
  - `field_0xd4` and `UnknownVirtualSlot30` have no writer and no caller.
  - `field_0x180` (7) is passed only as PlayControlSound's unused
    argument.
- GUIUser `field_0x1dc` is only cleared (0x0046f172) and compared
  (0x004720b8).
- None of these are accessed:
  - UIListBoxRow +0x2c/+0x30
  - UIEditBox +0x1f4/+0x1f8
  - UIListBox +0x1f8
  - UIControl +0x1e4
- MSZone `UnknownMethod5` and `UnknownMethod7`..`14`: retail calls only
  slots +0x8, +0xc, +0x10, +0x18 and +0x3c.
- The +0x4c of TrackGameViewOwner is a constructor store in
  BaseQuarryEvent too (0x004de2f2), and its +0x8c..+0x93 is never accessed.

### Proof

`objcmp_map.py --norm --map` (with the two EcoSystem names mapped)
reports all 227 rebuilt objects identical to the pre-change build. The
linked mcm2.exe differs only in the PE TimeDateStamp. win4.sh gives 3173/3173,
2258/2258, 756/756, 13400/13428 and 2102/2102, DrawSelection is 1834/1834,
and audit_bindings reports 14,457 bindings and 0 findings. The GridTerrain
splits renumber Terrain::Load's EH label, so test_terrain_connections'
sha-only Load pin was repinned (body bytes and relocation targets unchanged).

## TerrainVec3 folded into Vec3 (2026-11-30)

TerrainVec3 (with its own header, which GridVec3 had already
folded into) was a second three-float struct with the same layout and the same
operator set as Vec3. It is folded into Vec3, as TrackVec3 was.

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| Terrain.h, Terrain.cpp, Griddraw.h and every QueryGround/CastSegment caller | `TerrainVec3` | `Vec3` | 2 | Same layout (x, y, z at 0/4/8, 12 bytes). Retail's out-of-line operator COMDATs (0x0049f180 unary -, 0x00421cb0 +, 0x00421d00 -, 0x005015b0 v * s, 0x0043c890 / s, 0x0040ae00 *=) are each one body, called from terrain and non-terrain code alike. |
| Math3D.h, Terrain.cpp | the free operators in Math3D.h and Terrain.h | `src/krusty2/Vec3Ops.h` | 2 | One operator set, included by Math3D.h and by Terrain.cpp. The terrain code does not include Math3D.h, because its per-unit constants would add `$E` initializers that Terrain.cpp does not have. `operator/` multiplies by the reciprocal, as 0x0043c890 does (`fld 1.0; fdiv s`, then three `fmul`). |
| VectorScaleAssign.cpp | `TerrainVec3::operator*=` | removed | 2 | Terrain.cpp now calls the inline `Vec3::operator*=` out of line where it scales the segment hit into world units, as retail does, so it emits 0x0040ae00 itself. |

The casts at the QueryGround and CastSegment call sites are gone where the
operand is already a Vec3. About 45 remain, to `Vec3*`, where the operand
is a Vector3 or CollisionVec3; those two types are still separate.

The operators can't live in Vec3.h: Track.cpp defines its own file-local
Vec3 operators, and ConstraintMethodCollisionModel.cpp declares them out of
line on purpose and includes Terrain.h. So Terrain.h includes only Vec3.h,
and Terrain.cpp includes Vec3Ops.h.

### Proof

`proof.py` with the map `{"TerrainVec3@@": "Vec3@@"}` and
`PROOF_SKIP_FILE=1` (the `.file` debug records move with the includes)
covers 104 units: 70 identical, 1 identical up to COMDAT order, 27 name-only
(8 of them in goto-label counters only), and these differences:

- Terrain.cpp gains the `??XVec3@@QAEAAU0@M@Z` COMDAT, and
  VectorScaleAssign.cpp loses it. Every other Terrain section is
  byte-identical. Only relocation names and EH label numbers changed, so
  the QueryGround and Load digests in the terrain tests were repinned.
- BikeAI SimulateLookAhead goes from 1742 to 1763 strict (aligned 3655 ->
  3613, 132 -> 131 calls; see docs/BIKEAI.md). Terrain.h no longer
  declares a second operator set, which moves where the inline budget runs
  out. The reciprocal `operator/` is not the cause.
- Test harness `main`s: grid_corner_compare now calls `Vec3::operator*=`,
  and vector_calls_compare swaps two registers.
- bvh_vector_compare fails to compile before and after the change.

win4.sh gives 3173/3173, 2258/2258, 756/756, 13400/13428 and 2102/2102,
DrawSelection is 1834/1834, build_game links 224/224 TUs, and
audit_bindings reports 0 findings.

## Gearbox views folded into EngineGearbox (2026-11-30)

The engine gearbox (GearRatios.h, ctor 0x004d2940, 0x1e4 bytes) had three
field views besides `EngineGearbox`. Two are folded.

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| VehicleCore.h | `VehicleSpeedState* engineState` | `EngineGearbox* engineState` | 1 | LoadVehicle stores the result of `new EngineGearbox(...)` here (0x005260df). ~Vehicle (0x0052640f) and ~Bike (0x00409acc) call 0x00464e90 on it and then free it. |
| VehicleSpeedState.h | `gearTimer`, `gear`, `randomStart`, `shiftRanges[].a`, int `currentRpm`/`lastUpdateRpm` | `shiftTimer`, `currentGear`, `upShiftRpm`, `shiftRanges[].lowerRpm`, float `currentRpm`/`lastUpdateRpm` | 2 | Same offsets (the boundaries fixture checked every overlap). The header is deleted. |
| VehicleSpeedState.h | `TickGearTimer` | `EngineGearbox::TickShiftTimer` | 2 | The inline shift-timer countdown in Vehicle slot 49. |
| GameplayDefaults.cpp | `VehicleSpeedState::~VehicleSpeedState` | `EngineGearbox::~EngineGearbox` | 2 | The 1-byte ret at 0x00464e90, called on `engineState` as above. It is shared with `~MovingPart`, so the address alone names neither class. |
| Tire.h | `TireAux* engine` | `EngineGearbox* engine` | 2 | Bike's loader passes `engineState` to AddWheel for driven wheels; KrustyBike and Vehicle call `EngineGearbox::DriveForce` on it. |

The `reinterpret_cast<EngineGearbox*>` casts on `engineState` and `Tire::engine`
are gone. `VehicleWheelAux` (VehicleWheel+0x2a8) stays a view. Retyping it
removes the `struct VehicleWheelAux;` forward declaration from VehicleCore.h,
and that declaration-count shift moves BikeRace::CreateRacers from 13400 to
13394. Adding an unrelated declaration back would only pad the count, so the
view and its two casts in Bike.cpp and Vehicle.cpp remain.

## CollisionVec3 fold measured, not applied (2026-11-30)

CollisionVec3 (CollisionTypes.h; PlacementQueries.cpp's member-only copy
is gone since 2026-12-07) has Vec3's layout, but two traits differ: its
three-float constructor is declared only, so every construction calls
0x00404e60 out of line, and its `-`, `+` and `* s` operators store the
members into a local instead of returning through the constructor.

Each variant was scored over the whole build with `tools/linked_accuracy.py`
(2837 bound functions) and compared with 6e20a994:

| Variant | Functions down / up | Exact bytes (aligned) |
| --- | --- | --- |
| Baseline 6e20a994 | - | 885820 |
| Full fold: `CollisionVec3` -> `Vec3`, Vec3Ops.h operators, link aliases retargeted | 14 / 0 | 868067 |
| A: CollisionVec3 kept, constructor made inline | 8 / 0 | 869618 |
| B: CollisionVec3 kept, operators return through the constructor | 12 / 0 | 879959 |

- **A** loses UpdateRelativeMotion (0x0043a640, 1.000 -> 0.792), which calls
  0x00404e60 directly in retail. It also loses Render3D, HullVsHullSwept,
  HullVsModel, three Tire functions and CreateRacers, which moves 6 bytes
  through the declaration window.
- **B** loses HullVsSphere, HullVsCapsule, ModelVsSphere, ModelVsCapsule,
  CapsuleTouchesObject, CollisionRejectFrom, ApplyDrive, both
  SoultreeRefresh/MergeContacts and three others. These functions inline the
  member-store bodies with no constructor call.
- The full fold's six extra losses come from B's operator shape (UpdateModelBounds,
  ApplyContactImpulse and others).

The retail bytes need both traits, and Vec3's own users need the opposite
operator shape (Vec3Ops.h). So the type stays separate, and the shared
0x00404e60 body still does not identify it with the other `*Vec3Call` views
(BOUNDINGBOXTREE.md#out-of-line-vector-constructors). Whether the original source had one vector type
with different headers is unproven (tier 3).

Reproduce: `git apply` the fold, fix `config/game_build.json` link aliases
(`UCollisionVec3@@` -> `UVec3@@`; `??0CollisionVec3@@QAE@MMM@Z` targets become
`??0CollisionVec3Call@@QAE@MMM@Z`), drop the `??0CollisionVec3` bindings, run
`tools/build_game.py`, then `tools/linked_accuracy.py --build <dir> --retail
"$MCM2_EXE" --out <dir>` and compare `report.json` scores by `retail_va`.

## Vehicle shock views retired (2026-11-30)

Vehicle.h's VehicleShock, VehicleInlineShock and VehicleRotatingShock views
are gone. Bike, Vehicle and VehicleWheelAttachment now use Suspension.h's
Shock, InlineShock and RotatingShock. The whole-build `linked_accuracy`
scores, aligned and strict, are unchanged (885820 / 849393 exact bytes).

- VehicleWheel `primaryAux` (+0x2b0) / `secondaryAux` (+0x2ac) become
  `InlineShock* inlineShock` / `RotatingShock* rotatingShock`, Tire.h's names
  for the same offsets (tier 2).
- The Shock, InlineShock and RotatingShock constructors take
  `const char* name, SoultreeObject* root`, the types they forward to
  MovingPart. `Shock::ApplyDamping`'s fourth parameter is `float* speedOut`
  (Vehicle passes a pointer; the body never reads it). Only manglings
  change; six link aliases are gone.
- RotatingShock `maxAngle` (+0xc0) replaces the view's `swingAngle` in Bike's
  loader.
- PlaceWheels calls `Shock::ClearForces()` qualified, as Shock.cpp already
  does (retail calls 0x004f9c70 directly).

Two places keep a narrower form, both measured:

- `Vehicle::AddWheel` keeps `int` shock parameters. Typing them needs two
  forward declarations in VehicleCore.h, and BikeRace::CreateRacers drops
  13400 -> 13394 strict bytes (the declaration-count window).
- `Vehicle::ApplyShockForces` reads `spring`, `displacement` and
  `impulseScale` through a file-local plain struct, ShockForceView. Through
  InlineShock/RotatingShock, through `Shock*`, or with `(const Vec3&)` casts,
  the body calls VehVec3EqualInline out of line instead of expanding it
  (1415 strict bytes -> 121 or 612).

ShockVec3 -> Vec3 fold, measured and not applied: it needs a member
`Vec3::LengthSquared()` (RotatingShock::SolveContact loses 6 bytes with a
free function). The member shifts CreateRacers (aligned 1.000 -> 0.999) and
ProCircuitProcs AddCircuitRow (strict 1.000 -> 0.996) through the window, and it
does not make ApplyShockForces exact without the view.

## VehicleWheel engine and wheelCenter (2026-12-01)

VehicleWheel now uses Tire.h's names for two more offsets (tier 2, same
offset and same use in both declarations):

- `aux` (+0x2a8) -> `EngineGearbox* engine`. The VehicleWheelAux view
  struct and the `reinterpret_cast` before `DriveForce` are gone. Only the
  opaque `struct VehicleWheelAux;` forward declaration stays in
  VehicleCore.h, as AddWheel's parameter type: removing it costs
  CreateRacers 6 bytes (see above).
- `nodePosition` (+0x200) -> `wheelCenter`.
- Vehicle `auxWheelCount` (+0x56c) -> `drivenWheelCount`: AddWheel counts
  the wheels added with an engine, and VehicleCamera's slot 35 uses it to
  pick the first driven wheel.

Whole-build `linked_accuracy` is unchanged (885820 / 849393). The remaining
VehicleWheel/Tire names differ only where VehicleWheel has a pad. Retiring
VehicleWheel for Tire is blocked by the vector types: Tire's fields are
CollisionVec3, which does not fold into Vec3 ("CollisionVec3 fold
measured"), and Vehicle.cpp would need casts like the ones that cost
ApplyShockForces its inline expansion.

## Name evidence from source comments

Naming evidence that sat in source comments and that no row above records
([SOURCE_STYLE.md](SOURCE_STYLE.md#where-the-evidence-goes)).

| Owner | Name | Tier | Evidence |
| --- | --- | --- | --- |
| TrackGame.h | `DebugSocket`, `g_DebugSocket` | 3 | A WinSock client ([NET](NET.md)) held in a global that TrackGame's destructor deletes. CreateGameObjects connects it to the `debugIP`/`debugPort` registry settings, and SendDebugMessage sends through it. |
| CollisionObject.h | `boundCenter`, `boundRadius` | 3 | SetTransform `0x00435830` writes them (the radius with `fstp [this+0x4c]`) and BoundingSpheresOverlap `0x0043a270` reads them as a sphere. They belong to CollisionObject, not to a base. |
| CollisionObject.h | `hasContact` | 3 | ResetHitState `0x00434a10` and QueryCollisions `0x00438e70` clear it on entry; it is set to 1 right after a successful TestAgainst (`0x00438f6d`) and QueryCollisions returns it. ObjectPlacement and ConstraintMethodCollisionModel slot 11 test it. |
| CollisionObject.h | `contactRecord` | 3 | ResetHitState allocates it on first use (0x2c bytes for hulls and models, 0x14 for meshes) and installs it as the box tests' result record; the constraint solver reads it as a CollisionSweepQuery (BikeKindInfo `fraction` above). |
| CollisionObject.h | `ownerObject` | 2 | The SoulTreePhysics slot 40 loaders store their `this` there and ConstraintMethodCollisionModel stores itself; SetOwner `0x004394d0` stores it with `ownerType`. |
| CollisionObject.h | `ownerType` | 3 | The tag SetOwner stores beside the owner; 0x3ea (1002) marks an owner with a body at +0xc4 (the other tags are in the ApplyCollisionEvent rows above). |
| CollisionObject.h | `ignoreVegetation` | 3 | QueryCollisions takes the branch for a candidate whose objectTypeId is Vegetation's only when it is 0 (`0x00438fef`). The ObjectPlacement temporary object and the tire collision character set it to 1. |
| CollisionObject.h | `useBroadphase`, `collisionEnabled`, `collidable` | 3 | Configure `0x004320f0` stores its second, third and fourth arguments in them. UpdatePlacement `0x00435fb0` (through UpdateQuadtreeCell `0x00436080`) and QueryCollisions touch the global quadtree only when useBroadphase is set; otherwise QueryCollisions walks the game objects. With collisionEnabled 0 QueryCollisions clears hasContact and returns 0 without a query (`0x00438e8b`). TestAgainst `0x00436430` rejects `other` when other's collidable is 0. The constructor sets the last two to 1. |
| CollisionObject.h | `ignoreListMode`, `ignoreList`, `ignoreCount` | 3 | TestAgainst searches the pointer array (`ignoreCount` entries): with a listed partner mode 1 rejects, with an unlisted one mode 0 rejects, so the list either excludes or includes. SetIgnoreListMode `0x00439400` writes the mode (the constructor sets 1). AddIgnoredOwner `0x00439410` returns if the owner is present, else reuses a null slot or grows the array through DebugRealloc `0x004a2ec0` (line 0x843) and appends; RemoveIgnoredOwner `0x00439490` nulls the owner's slot. |
| CollisionObject.h | `quadtreeCell` | 3 | UpdateQuadtreeCell computes a cell code from the world bounds (`0x004dc8c0`); when it differs from this field the object is removed from the old cell (`0x004dcf20`) and inserted again (`0x004dcac0`), then the code is stored. The constructor sets 15. |
| CollisionObject.h | `onHitCallback`, `onHitByCallback`, `CollisionCallback` | 3 | Code pointers: `0x0043b9a0` stores ConstraintContactCallback `0x0043b800` and the empty function `0x00464e90` there (tier 1). ReportHit calls the first with (this, hitObject) and the hit object's second with (hitObject, this). The argument list comes from the one known target, `0x0043b800` (cdecl). |
| CollisionObject.h | `debugTreeDepth`, `debugDrawMode` | 3 | OnControlPress (slot 23, `0x00434970`) steps the depth down (not below 0) on key 10 (DIK_9) and up on key 11 (DIK_0), and the mode up on key 0x2e (DIK_C), back to 0 above 7. Render3D (slot 14, `0x00434540`) passes them as the depth and mode arguments of DrawHull `0x00432d30` and DrawModel `0x00432b30`, and the depth to DrawBoxTree. |
| CollisionObject.h | `queryTouched` | 3 | QueryCollisions sets it on this object and on each broad-phase candidate, and the BikeAI obstacle query on each object it visits; the constructor and Render3D (after the debug draw) clear it. No reader is decoded. |
| CollisionObject.h | `hitObject`, `hitPoint`, `hitNormal` | 3 | QueryCollisions stores each candidate in hitObject before TestAgainst and passes it to the callbacks. StoreHitResult `0x00434bb0` fills hitPoint from the contact record (+0x18) and hitNormal from the normalised sum of the scratch points; QueryCollisions copies both into the hit object (+0xa0, +0xac). SoultreePhysics slots 28 and 38 read them as the contact point and normal. |
| CollisionObject.h | `SetTransform` | 3 | `0x00435830` (thiscall, ret 4; body tier 1) switches on shapeType (0 to 4, jump table `0x00435ea8`), copies the 16 floats of `*m` into the payload and derives the world transforms and bounds from them. Callers: FindObjectPlacement `0x004b0df0` and Tire `0x00514550`. |
| CollisionObject.h | `UpdateModelBounds` | 3 | `0x00434eb0` (thiscall, no arguments), called by SetTransform's model case: refits the model's center and halfExtents around the enabled elements in the model frame (the inverse of bodyTransform), after saving the old bounds in prevCenter and prevHalfExtents. |
| CollisionObject.h | `Configure`, `SetUseBroadphase`, `SetOwner` | 3 | Bodies tier 1. Configure `0x004320f0` (ret 0x10) stores the three flags and calls GameObject::SetRenderContext `0x004692f0` on the GraphicsTest base with the context pointer. SetUseBroadphase `0x00432120` inserts the object into the quadtree or removes it. SetOwner `0x004394d0` (ret 8) stores ownerObject and ownerType. |
| CollisionObject.h | `ResetHitState`, `StoreHitResult`, `StoreHitNormal`, `ReportHit` | 3 | Bodies tier 1 (`0x00434a10`, `0x00434bb0`, `0x00434cf0`): the first clears the hit state and readies the contact record, the second publishes hitPoint and hitNormal after a hull or model test, the third is its record-only form. ReportHit is the bookkeeping QueryCollisions inlines three times after a successful TestAgainst. |
| CollisionObject.h | the shape setters and readers | 3 | Each frees the old shape (FreeShape `0x00432430`), stores the shape type its comment gives and allocates the payload with CollisionObject.cpp's `__FILE__`. LoadShape `0x00432800` opens the path "rb" and calls ReadShape `0x00439e10`, which reads the type and then ReadHullShape `0x00439ed0` or ReadModelShape `0x0043a050`. |
| CollisionObject.h | the shape tests and their dispatchers | 3 | Named from the dispatch: [COLLISIONOBJECT.md](COLLISIONOBJECT.md#how-a-query-runs-tier-3). |
| CollisionObject.h, CollisionObject.cpp | the debug draws, `CollisionTreeNode` and its members | 3 | Layout tier 1: [COLLISIONOBJECT.md](COLLISIONOBJECT.md#debug-drawing). |
| CollisionObject.cpp | `g_CollisionScratchHits` | 3 | `0x00579060`: ResetHitState clears it; StoreHitResult sums the scratch normals from it up to the scratch count and then sets it to the count, so each hit sums only the normals its own test added. |
| CollisionObject.cpp | `CollisionSourceNode` | 3 | The scene node (the SoultreeObject the other areas model) as the model setup and reader see it, with only the member they use: the parent at +0x13c, which ReadModelShape climbs to the root before it collects the nodes. |
| CollisionObject.cpp | `CollisionVegetationGrid`, `cellSize` | 3 | The object at `*0x0059aebc` (g_EcoSystem) as QueryCollisions reads it: the float at +0x5a8 scales a vegetation patch's cell coordinates to world units. |
| CollisionObject.cpp | `CollisionMatrixMultiply` operands `a`, `b` | 3 | `0x00436500` (cdecl) computes out = b * a for row vectors (tier 1 body); which operand carries which name is not evidenced. |
| CollisionTransforms.h | `MoveBox` | 3 | `0x00428db0` (cdecl, three arguments) moves a box (centre, half extents) by a matrix in place. DrawTreeMotion calls it with the motion matrix between two DrawBox calls. |
| VehicleCore.h | `GetDriveShareScale` | 3 | Pure virtual in Vehicle. Bike's override `0x0040cbb0` is `ret 4` and returns a float (tier 1 by its byte match), it returns 1.05 - 0.25 * controlInput.y, and Tire::UpdateDriveShare `0x00513f90` multiplies its drive share by it. The argument is that Tire, not a float ([Remaining views](#remaining-views-w6-t4)). |
| VehicleCore.h | `SimulateFrame` parameter `float dt` | 2 | `0x0052a940` forwards its argument unchanged to ComputeFrameSteps (float dt), ApplyPendingRespawn, UpdateControlInput and ApplyLaunchImpulse (slots 9, 39, 64 and 65), so it and they take the float time step. |
| VehicleCore.h | `UpdateControlInput`, `ReadControlAxes` returning `void` | 2 | `0x00528e50` leaves eax as whatever the last store used (no return value is materialised) and its only caller, SimulateFrame, ignores eax; it is exact as void. ReadControlAxes sets eax on no path either, and KrustyBike's override only calls through. |
| VehicleCore.h | `ApplyLaunchImpulse`, `IsRiderPoseLocked` | 3 | Bike's ApplyLaunchImpulse (slot 65) sets the shock impulse scale when the pitch input is pulled back under a vertical acceleration above 5. Bike's IsRiderPoseLocked (slot 66) is crashState or motionActive (KrustyBike adds hasFinished 1..2), and only SelectRiderPose (slot 89) reads it. |
| VehicleCore.h | `GetTurnRadius` `const` parameters | 3 | The arguments are only read (Bike `0x00406090`). |
| VehicleCore.h | `ComputeDriveTorque` returning `Vec3` | 2 | `ret 0xc`: a hidden result pointer and two arguments. KrustyBike `0x00491ca0` byte-matches as a by-value Vec3 return: tier 1 for the ABI shape, tier 2 for the Vec3 pointers. |
| VehicleCore.h | `IsClutchRequested` | 3 | Its answer sets driveDisengaged (no engine torque). The key is left Ctrl (0x1d), KrustyBike's control 12; MCM2HELP indexes the clutch. |
| VehicleCore.h | `QueryControlInput` returning `int` | 2 | KrustyBike `0x00491630` uses the result; the Vehicle body `0x00529250` leaves the input map's answer in eax. |
| VehicleCore.h | `ApplyCrashedControl`, `SelectRiderPose`, `ClampSubStepsOnCrash`, `ApplyAirControl` | 3 | ApplyCrashedControl (slot 87) is named by its call site only: SimulateFrame calls it each step while crashed, in place of ApplyAirControl and the ground handling. SelectRiderPose (89) runs Bike's rider pose state machine unless IsRiderPoseLocked holds. ClampSubStepsOnCrash (90) runs each sub-step; on a crash it forces a single remaining step and clears stepRemainder, and it calls SelectRiderPose on the last step. ApplyAirControl (91) runs while airborne (lean and steer rotation, gyro, wobble). |
| VehicleCore.h | `SelectRiderPose(float)` returning `void` | 2 | Bike `0x0040ae50` passes a float. Bike `0x00406ae0` and KrustyBike `0x0048e3e0` never materialise a result (the locked early exit keeps IsRiderPoseLocked's eax), and its only callers, the void ClampSubStepsOnCrash bodies of Vehicle and Bike, ignore eax. Vehicle's 11-byte tail call is exact either way. |
| VehicleCore.h | `CheckCrash` | 3 | `0x00526830`, next to IsSpeedGainBelowLimit (slot 70): stores DetectCrash's answer in crashState and, on a crash, stops the motion and records the heading; returns the answer. |
| VehicleCore.h | `LoadVehicle` parameters | 3 | The parameters named after SoultreePhysicsCharacter slot 40's are forwarded to it (context is its renderContext; textures is Bike's texture context); the others configure the vehicle ([MATCHING](MATCHING.md#vehicle-and-bike-round-out)). |
| VehicleCore.h | `forwardSpeed` | 3 | The velocity along bodyForward (BikeAI's dot product; UpdateContactPatch's out parameter). KrustyBike compares it with 60 mph in ft/s. |
| VehicleCore.h | `referenceSpeed` | 2 | LoadVehicle sets 180. Bike's GetMaxSteerAngle (slot 59) scales the steer limit by prevSpeed / referenceSpeed, and the bike cameras use it in place of 180. |
| VehicleCore.h | `turnAngle`, `turnRate` | 3 | turnAngle is DeflectVelocity's signed deflection angle of the velocity. ComputeGroundNormalAndTurn sets turnRate = turnAngle * invStepTime, the angle per second, and resets both to 0 when no wheel drives them. |
| VehicleCore.h | `movingForward` | 3 | UpdateWheelRolls passes +dt to every wheel when it is set and -dt when it is clear; DeflectVelocity flips the sign of its answer on it; ResetDynamicState resets it to 1. |
| VehicleCore.h | `crashState` | 3 | Nonzero disables the input (CanCrash, ClassifyGroundContact, UpdateControlInput and ComputeSteerRate test it == 0) and switches the contact solver's vectors (shapeInvInertia, the 0.1 scale, the (1, 1, 1) mask). Bike's EvaluateCrash (slot 99) writes it, and the crash timer runs while it is set. |
| VehicleCore.h | `crashDirection`, `crashReason` | 3 | Bike's EvaluateCrash (`0x00409b30`) stores small codes (1 to 5) in crashDirection and reason codes (2, 4, 6, 7, 8, 10, 11 and 13) in crashReason. |
| VehicleCore.h | `impactAccelLimit` | 2 | LoadVehicle sets 200; Bike's EvaluateCrash reports a crash when impulse * invMass > dt * impactAccelLimit. |
| VehicleCore.h | `crashTimer`, `crashTimerReload` | 2 | Bike's ApplyPendingRespawn (slot 39, `0x0040a1f0`) decrements crashTimer by the frame time while crashed and compares it with 0, -0.1 and -2.0, so both are floats. ResetCrashTimer (slot 69) copies crashTimerReload into it; ResetDynamicState and ClearCrashState clear it. |
| VehicleCore.h | `crashYaw`, `crashedUpsideDown`, `crashHeading` | 3 | CheckCrash stores savedYaw, savedUp.y < 0 and the horizontal forward (x, 0, z) on a crash. VehicleCamera's slot 39 returns crashYaw and turns the camera by pi when crashedUpsideDown is set. Bike's UpdateCrashState (slot 100) and the Bike and KrustyBike loaders store crashHeading too; no reader of it is decoded. |
| VehicleCore.h | `inputMap` | 3 | An object whose virtual slots 2 and 3 are queried with the action ids 0x0e, 0x1d, 0x1f, 0x2d, 0xc8 and 0xd0 (Vehicle's slots 77 to 84); ApplyPendingRespawn (slot 39) also uses its key table. |
| VehicleCore.h | `throttleOn` | 3 | racesnd.cpp's throttle-on flag (RaceView +0x478); Bike's gas gyro acts only while it is set. |
| VehicleCore.h | `driveDisengaged` | 2 | SimulateFrame sets it to no crash and (backingUp or IsClutchRequested). It is passed as the gearbox's driveCut, so DriveForce gives no engine torque; Bike's gas gyro and racesnd.cpp's engine channel test it. |
| VehicleCore.h | `backingUp` | 2 | SimulateFrame stores IsReverseRequested's answer truncated to a byte (KrustyBike's: forwardSpeed < 6 and the back-up input). DriveForce pushes backwards while it is set, and KrustyBike's UpdateWheelDriveForces (slot 86) ramps that push off the BackUpBottom pose phase (+0x664). |
| VehicleCore.h | `steerState` | 3 | A node plus the steer angle; ApplySteerRate, ComputeSteerRate, GetTurnRadius and ResetBodyOrientation (slots 53, 60, 73 and 36) use it. |
| VehicleCore.h | `outOfRace` | 3 | RemoveFromRace (slot 44) sets it to 1; EventManager counts the racer done, and KrustyBike's nearest-bike search skips it. |
| VehicleCore.h | `driveForceScale` | 3 | The constructor sets 1.0; UpdateWheelDriveForces (and KrustyBike's) passes it as the gearbox's DriveForce scale. |
| VehicleCore.h | `leanAngle`, `leanCos` | 3 | UpdateLeanFromNormal stores the asin of the ground normal against the forward axis and its cosine; GetLeanAngle returns leanAngle, and Bike rotates the body by it. |
| VehicleCore.h | `wheelForwardAlignment` | 2 | SimulateFrame stores ComputeWheelForwardAlignment's answer, abs(dot(mean roll direction, savedForward)) (1 with no wheels). Bike's EvaluateCrash (the nose-over test) and ApplyLeanCorrection (the lean target) use it. |
| VehicleCore.h | `suspensionWeightScale` | 3 | LoadVehicle's float argument after the weight (Bike passes 0.9); UpdateMass multiplies baseWeight by it. |
| VehicleCore.h | `suspensionMass` | 2 | UpdateMass sets (suspensionWeightScale * baseWeight + extraWeight) / 32.2, the weight in slugs. ApplyShockDamping passes it to Shock::ApplyDamping as the mass factor of the critical damping. |
| VehicleCore.h | `targetLeanAngle`, `maxLeanAngle`, `maxLeanRate`, `leanError` | 3 | Bike clamps targetLeanAngle to +-maxLeanAngle and subtracts it from the current lean (GetLeanAngle), and limits the lean error's change to maxLeanRate * dt. Bike's ApplyLeanCorrection (slot 92, `0x0040ba30`) calls _finite and fabs on leanError, so it is a float (tier 2). |
| VehicleCore.h | `wheelBase` | 3 | GetTurnRadius returns wheelBase / sin(steer angle), the bicycle-model turn radius. |
| VehicleCore.h | `spawnProtected` | 3 | SetSpawnProtection (slot 50) stores its protect argument there and IsSpawnProtected (slot 51) returns it; ResetToPlacement (slot 33, the respawn) sets it with GetSpawnProtectionDuration's 3.0. |
| VehicleCore.h | `spawnProtectTimer` | 2 | A countdown: SimulateFrame tests it > 0 and subtracts stepTime, and SetSpawnProtection stores its duration there. |
| VehicleCore.h | `forceFeedbackGain` | 3 | InitForceFeedback (slot 93) sets 0.5. KrustyBike's sets FeedbackSlider (TrackGame +0xffc) / 25.0f, and its UpdateForceFeedback (slot 94) scales the pad force smoothedForwardAccel * gain * 180. |
| VehicleCore.h | `steerPoseState` | 3 | Bike sets 1 to 5 from controlInput.x (abs(x) > 0.9 hard, < 0.032 centre, else partial, by side); Bike's SelectRiderPose (slot 89) runs its five-state pose machine on it. |
| VehicleCore.h | `controlResponse` | 3 | KrustyBike's InitControlResponses (slot 96) maps the response sliders into it (pct * 0.4 + 0.8; [0] steering pct * 0.2 + 0.575): [0] Steering, [1] Pitch, [2] PressThrottle, [3] ReleaseThrottle, [4] PressBrakes, [5] ReleaseBrakes; [2] and [3] are the gearbox's rise and fall rates. |
| VehicleCore.h | `primaryWheel`, `secondaryWheel`, `ownedWheelsInContact` | 3 | PlaceWheels sets the first two wheels in contact and counts those whose ownerRef is set (no reader of the count is decoded). DistributeContactForce (single contact) and SettleBodyToWheels (single wheel) use primaryWheel as the lead wheel; ComputeRotationPivot pairs the two. |
| VehicleCore.h | `sparkEmitter` | 3 | The SparkParticleEmitter LoadVehicle builds (Vehicle.cpp line 0x1dc); the impact handlers cast it to VehicleImpactSink. |
| VehicleCore.h | `prevThrottleFraction` | 3 | UpdateAttachmentEffects (slot 21) copies engineState's throttleFraction there; KrustyBike's tests compare it with the current throttle fraction (rising or falling). |
| Vehicle.h | `VehicleInputMap`, `valueSource`, `keyTable` | 2 | The vehicle's inputMap is the game's ControlInterface: BikeRace::CreateRacers passes a ControlInterface* to KrustyBike::Load (`0x0048fc80`) in that argument's place, and +0x0c and +0x34 are its activeJoystick and keyboard. The three views take their method and argument names from ControlInterface, JoystickDevice and KeyboardDevice. |
| Vehicle.h | `VehContactsA`, `VehContactsB` parameters | 3 | The two are SoultreeRefreshContacts `0x0043ad80` and SoultreeMergeContacts `0x0043aa30`; the parameters take those declarations' names. |
| Vehicle.h | `VehicleMaterialSet`, `environment` | 2 | The vehicle's track is the Scene (SceneManager.h). Scene+0xa4 is environment, the "Environment" section (SceneEnvironment), whose generateDust (+0x400) and generateDirt (+0x408) bytes UpdateContactEffect and UpdateSlideEffect index by surface material. |
| Vehicle.h | `VehicleWheel` members | 2 | The wheel is a Tire: Bike's loader allocates 0x2c0 bytes with `new(__FILE__, 0x6b8)` and calls Tire::Tire `0x00512f10` (`ret 0x3c`). The CollisionPoint base sits at +0xb8, so relativePosition, frictionDirection, rotationalVelocity, normalLoadVector, normalLoad (the base's frictionCoefficient, +0x74), frictionForce, frictionMagnitude, tangentSpeed, spinSpeed, penetration, pointInContact (the base's inContact, +0xa4; Tire's own inContact is at +0x260) and contactState are the base's members from +0x38 to +0xb4. sceneNode and ownerRef are the MovingPart base's node (+0x40) and ownerRef (+0x44). The other named members and UpdateShock take Tire.h's names. |
| BikeCore.h | `RiderPose` | 1 | LoadBike fills riderPoseHandles from FindMotion with the rider clip named like each enumerator, "LeanR01" to "BackUpBottom"; index 9 is never loaded. bikePoseHandles takes the bike's own clips at the same indices. |
| BikeCore.h | `crossoverPose` | 2 | SelectRiderPose (slot 89) sets it in the air with both wheels clear and then picks RiderPose_CrosOv1 to RiderPose_CrosOv3 (the "CrosOv1" to "CrosOv3" clips); outside that branch it calls EndMotion (slot 41), which clears it, as ResetDynamicState does. |
| BikeCore.h | `IsWrecking` | 3 | Named from its body `0x0040cdc0`: crashState and the wrecker's wreckState both set. No callers found: the two vtables (slot 98) hold its only references, and no `call [reg+0x188]` exists. |
| BikeCore.h | `SwitchToBikeCollision` | 3 | Pure in Bike: slot 101 of the primary table `0x00550900` holds `_purecall` `0x00534cfe`. KrustyBike's override `0x00496d10` tail-jumps to UseBikeCollision, which swaps collisionObject from the "BikeAndRider.col" object to the "Bike.col" one; KrustyBike's StartWreck (slot 27) calls it when a wreck starts. |
| Motnctrl.cpp | `Character::LoadVut`, `Character::LoadMir` | 3 | `0x004a62d0` and `0x004a6500` open the files that LoadFromSlt reads from the .slt keys VUTFilename and MIRFilename, in the content directory: the node table (read once; vutLoaded) and the node pairs of the mirror map. |
| D3DIMSoultreeCharacter.h | `MotionPoseList`, `frameIndex`, `poses`, `count` | 3 | The pose list Character keeps as its rest pose (`poseList`) and a Motion keeps per frame (the elements of `Motion::frames`). LoadMot `0x004a5c30` stores each frame's index in frameIndex; AdvanceLooping `0x004a56d0` and AdvanceClamped `0x004a5750` step from it, and AdvanceMotion `0x004a6bb0` returns it. |
| D3DIMSoultreeCharacter.h, D3DIMSoultreeMotnctrl.cpp | `NodeNameEntry`, `name`, `node`, `applyTranslation`, `applyRotation`, `FillNodeNames` | 3 | FillNodeNames `0x00445460` (cdecl, recursive) writes one 0x40-byte row per node of the model tree: the node, its name in upper case (at most 0x31 characters) and both flags cleared; it returns the next free row. LoadVut sets applyRotation for each node the .VUT file lists and applyTranslation for those flagged 'T'. ApplyPose `0x00446210` and ApplyMirroredPose `0x00446300` set the node's axes only under applyRotation and its position only under applyTranslation. |
| D3DIMSoultreeCharacter.h | `Character::SetCharacterRenderContext` | 2 | `0x004a6910` (ret 8) calls GameObject's SetRenderContext body `0x004692f0`, which stores its argument in renderContext, with its first argument; the second is unused. LoadCharacter passes its context and unused arguments. |
| D3DIMSoultreeCharacter.h | `Character::SortPoseList` | 3 | `0x004a6b10` (ret 4) qsorts (`0x00534426`) the records of the pose list it is given with ComparePoses; CaptureRestPose passes poseList. |
| D3DIMSoultreeCharacter.h | `motionCount`, `currentMotion`, `currentFrame`, `blendFromMotion`, `lastFrame`, `lastFrameTime`, `blendFromTime`, `blendDuration`, `blendActive`, `chr_field_0x38` | 3 | LoadFromSlt `0x004a6930` reads motionCount from "NumberOfMotions"; LoadMotions and the destructor loop to it. SetMotion `0x004a8b40` stores the motion and its first frame in currentMotion and currentFrame and clears motionStopped and blendActive. BlendToMotion `0x004a8b80` saves currentMotion in blendFromMotion and motionTime in blendFromTime, stores its time argument in blendDuration and sets blendActive. AdvanceMotion stores the frame it applies in lastFrame and motionTime in lastFrameTime; a blend interpolates from that frame. The constructor clears chr_field_0x38; CopyStateFrom `0x004a98b0` copies it and the others but blendFromMotion and lastFrameTime. |
| D3DIMSoultreeCharacter.h | `sltPath`, `contentDirectory`, `keepMotions`, `motions`, `nodeCount`, `nodeNames`, `mirrorMap`, `poseList`, `vutLoaded` | 3 | LoadCharacter `0x00445680` copies its resource name into sltPath; LoadFromSlt reads contentDirectory from "ContentDirectory", the folder of the motion, .VUT and .MIR files. The constructor sets keepMotions, and LoadMotions allocates and fills motions only when it is set; the destructor releases them. BuildModel sizes nodeNames from nodeCount, DumpNodeTransforms loops to it and CaptureRestPose sizes poseList from it. ApplyMirroredPose maps a pose's node through mirrorMap. LoadVut reads the table only while vutLoaded is 0; CopyStateFrom sets it and copies poseList with its poses; ApplyRestPose `0x004a8b00` applies poseList through ApplyFullPose. |
| D3DIMSoultreeCharacter.h | `sltFileName`, `loadTextures` | 3 | LoadCharacter reads "SLTFile" from the .slt's General info section into sltFileName; BuildModel appends it to contentDirectory to load the character model, CopyStateFrom copies it, and Scene's FindEntryByFileName `0x004eaec0` compares it up to its '.'. When LoadCharacter is given a texture context it keeps a DebugMalloc copy in loadTextures, which BuildModel passes to both model loads and the destructor frees. |
| Terrain.h | `Terrain::QueryGround`, `flatShaded` | 3 | `0x00507c10` (thiscall, ret 0x10; 58 callers) sets pos->y to the height field's surface under (pos->x, pos->z) and, when asked, writes the normal and the surface byte of the nearest corner. The third argument is 0 at every caller but one (`0x004b1567` passes 1); when it is set the normal is the triangle's face normal instead of the blend of its corner normals. |
| Terrain.h | `Terrain::CastSegment` | 3 | `0x00506e90` (thiscall, ret 0x18) scales the segment into grid space (1 / gridCellSize), clips it to the grid box and hands it to the height field's IntersectSegment (slot 1); on a hit it returns 1 and the world-space point in *out. outNode, outX and outZ pass through to IntersectSegment, each optional. |
| Terrain.h | `Terrain::Load`, `loadChildren` | 3 | `0x005059d0` (thiscall, ret 0x20), called by QuarryStuntEvent, reads the "TRN" version 5 file and returns this, or 0 after Release on a bad header or a failed palette. Its third argument goes to the height field's constructor `0x0047c880` as the second argument, which ReadNode tests before it reads the child nodes; the quarry loader passes 1. |
| Terrain.h | `Terrain::ComputeRatios` | 3 | `0x00507bb0` (thiscall, no arguments) derives the four floats at 0x74..0x80 from appliedDrawDistance (a) and cameraFocalLength (b): a / b, (a * a) / (b * b), and the inverses of those two. |
| Terrain.h, Terrain.cpp | `Terrain::RetireOwnedObject`, `ownedObjectArray`, `ownedObjectArrayCount`, `createdSurfaceCount` | 3 | RetireOwnedObject `0x005057d0` (ret 4) swaps its object with the last live entry of ownedObjectArray, shrinks the live count and parks the object just behind it. AcquireOwnedObject `0x00505600` takes the parked entry at the live count, or creates a 256x256 surface and counts it in createdSurfaceCount. Grid1.cpp takes and returns the node textures through them. |
| Terrain.h | `TerrainTriangleNormal` `planeD` | 3 | `0x004a11e0` (cdecl) writes the triangle's unit normal; when the fifth argument is not null the tail stores `-dot(n, a)` through it, the plane offset. |
| FollowCamera.h | `ComputeLookAheadPoint` | 3 | Slot 35, pure in FollowCamera. VehicleCamera's override (`0x0052c510`) returns the target point plus the turned followHeading scaled by the distance and lookAheadDistance; SelectFollowPoint takes it while following. |
| FollowCamera.h | `HideSubject`, `ShowSubject` | 3 | Slots 53 and 54, empty in FollowCamera. BikeCamera's overrides (`0x004172e0`, `0x00417310`) hide and show the bike and rider models; Tick hides them in the rider view (state 3). |
| FollowCamera.h | `ApplyReverseViewPreset` | 3 | Slot 67: Tick applies it on entering state 6 (left Alt held, IsLookBackHeld); it turns the yaw to pi. MCM2HELP indexes a reverse cam. |
| FollowCamera.h | `IsSubjectCrashed`, `ShouldFollowSubject` | 3 | Slots 74 and 75. VehicleCamera's slot 74 is vehicleMode && crashState (Tick then sets isCrashView, the crash view); slot 75 gives Tick's `following` flag, which it passes to SelectFollowPoint and ComputeCameraPosition. |
| BikeRace.h | TagBallState `roll`, `pitch`, `yaw`, `angularVelocity` | 3 | Record kind 0x10's deltas add `angles[0..2]` and `angularVelocity` at pi/64 per unit, as KrustyBike::ApplyStateDelta (`0x004933e0`) adds message 13's to the racer's deltaBaseRoll, deltaBasePitch, deltaBaseYaw and deltaBaseAngularVelocity. The record holds roll, pitch and yaw at +0x10..+0x18 and angularVelocity at +0x1c. |
| BikeRace.h | TagBall `roll`, `pitch`, `yaw`, `angularVelocity` | 3 | The ball's copies of the TagBallState fields of those names: its +0x5f8..+0x600 and +0x5ec mirror the record's +0x10..+0x18 and +0x1c. |
| GameUi.h | `UIControl::UpdateHoverAt` | 3 | `0x00472480` hit-tests `position` through the sibling and child controls first, then hovers this control if it is hit and interactive; the name describes that body. |
| GameUi.h | UIListBox `partialRows` | 3 | 0 after the constructor. When it is set, Draw draws a clipped last row, and CountVisibleRows counts 1 when no whole row fits. SelectGamePicProcs.cpp sets it through SetPartialRows (`0x00477e60`). |
| GameUi.h | UIListBoxRow `text` | 2 | +0x14 of the 0x38-byte row is its text: GlobalSettingsDlg::HandleEvent (OptionProcs.cpp, `0x004b4e70`) copies the selected "LstProfiles" row's +0x14 string into the profile name. |
| CollisionShapeBodies.h | CollisionHullBody `motionTransform`, `worldTransform`, `localTransform`, `bodyTransform`, `prevBodyTransform`, `relativeFrame` | 3 | SetTransform `0x00435830` copies its matrix into bodyTransform (+0xc8) after moving the old one to prevBodyTransform (+0x108, `rep movsd`), multiplies localTransform (+0x88) by it into worldTransform (+0x48: the 3x3 product plus the translation), and builds motionTransform (+0x08) from the current and previous body matrices with CollisionRelativeTransform `0x00432180`. Every hull test takes worldTransform as its frame (TreeTreeQuery, SphereTreeQuery `0x00429570`, CapsuleTreeQueryWithVertices `0x00429890`), the swept tests bodyTransform as the current frame. HullVsHullSwept writes relativeFrame (+0x148, the output of CollisionRelativeFrame `0x00432260`). DrawTreeMotion and DrawPointTree draw with motionTransform and relativeFrame. |
| CollisionShapeBodies.h | CollisionHullBody `sceneNode`, `triangleTree`, `pointTree`, `vertices` | 3 | The tests read the scene node's world position (GetPositionIn `0x004fc9a0`). DrawHull draws triangleTree (+0x188) with the vertices (+0x190) through DrawTree; the tree's root carries the hull's bounds, read through CollisionBoxBounds. pointTree is the convex geometry handed to the box test TreeTreeQuery `0x00428950`; CapsuleTreeQueryWithVertices `0x00429890` takes the vertices. |
| CollisionShapeBodies.h | CollisionModelBody `prevCenter`, `prevHalfExtents`, `prevBodyTransform`, `motionTransform`, `sweptCenter`, `sweptHalfExtents` | 3 | UpdateModelBounds saves center and halfExtents in the first two before it refits them, and the swept tests grow prevHalfExtents by motionTransform (ModelVsHullSwept `0x00437ef0`). SetTransform keeps the previous bodyTransform, stores the new one and computes motionTransform with CollisionRelativeTransform, the role of a hull's +0x08. ModelVsHullSwept writes sweptCenter and sweptHalfExtents, the outputs of GrowBoxByTransformedBox; the second is box A's half extents for the box test `0x00424730`. |
| CollisionShapeTests.h | CollisionBoxResult `fraction`, `point`, `normal` | 3 | The record of the last box test, behind the global pointer `0x00579058`. SegmentTouchesObject `0x00439820` starts fraction at 1.0 and point at 0; the mesh tests read the vector at +8 and turn it into world space (QueryHit::normal). |
| CollisionShapeTests.h | CollisionSweepQuery `contactOffset`, `contactNormal`, `fraction` | 3 | HullVsHull `0x00436720` turns the first two into the other hull's frame as directions (each rotation row dotted with the vector). ConstraintContactCallback `0x0043b800` passes the record's +0, +0xc and +0x24 as ApplyContactImpulse's offset, normal and t (between the previous velocity and the velocity). |
| PhysicsBody.h | `SyncActiveWithEnabled` | 3 | Slot 35 `0x004cc110` sets `active` from GameObject::isEnabled (bit 0 of +0x25) and ignores its argument (ret 4). Named from the body alone: no caller is known. |
| Tire.h | `rollFriction`, `sideFriction`, `rollFrictionScale`, `sideFrictionScale` | 3 | Constructor arguments a3, a4, a8 and a9. ComputeFrictionForce (`0x00515b50`, CollisionPoint slot 1) takes rollFriction times rollFrictionScale in the cosine term of the tangent angle and sideFriction times sideFrictionScale in the sine term: the rolling and the sideways grip. |
| Tire.h | UpdateShock `dt`, `pointsTouching`, `crashed`, `offset`, `velocity`, `axisB` | 3 | Its only caller, Vehicle.cpp `0x00529ad4`, passes +0x1e8, the byte +0x1d0, +0x444, +0xbc, &+0x64 and &+0xa0. pointsTouching and offset are not read. |
| BikeAI.cpp | `IntersectLines` | 3 | `0x0047b800` (cdecl) lies in the code after gameui.cpp's. What it computes (the crossing of two lines in x and z, s and u written, 0 when they do not cross) is tier 2, read from its callers PathSteeringDirection and QuerySegmentObstacles. |
| D3DIMSoultreeShadow.cpp | `g_d3dimShadowIndexTable` | 3 | 3000 shorts the constructor fills with their own index; Render3D passes them as the index list of DrawIndexedPrimitive ([D3DIMSOULTREESHADOW.md](D3DIMSOULTREESHADOW.md#data)). |
| D3DIMSoultreeShadow.cpp | `g_d3dimShadowVertices` | 3 | The 3000 lit vertices BuildShadowVertices fills and Render3D draws (the role is tier 2: the draw call and the extent). |
| D3DIMSoultreeShadow.cpp | `s_shadowPoints`, `s_shadowPointCapacity`, `g_d3dimShadowOutcodes` | 3 | BuildShadowVertices' scratch: the light-space positions it projects each mesh into, grown to the mesh's vertex count, and one clip outcode per position (the roles are tier 2, from the code). |
| SoultreePhysicsContact.h | `SoultreeContact` members | 3 | The view names a member after CollisionPoint's where it has one ([SOULTREEPHYSICS](SOULTREEPHYSICS.md#contact-and-attachment-views)). leverArm: UpdateContactStates passes it to UpdateRelativeMotion `0x0043a640`, which sets it relative to centerOfMass; AccumulateContactForces adds cross(leverArm, frictionForce) to the torque. loadShare, forceShare: DistributeContactForce gives each touching point 1 - dist/total of the force (all of it to a lone point, none to a point not touching). normalForce, normalForceMagnitude: AccumulateContactForces projects the point's share onto contactNormal and keeps the part pushing into the ground, before ComputeFrictionForce reads it. touching: DistributeContactForce and UpdateContactEffect use only points with it set; the Vehicle contact query sets it. effectSpawned: UpdateContactEffect sets it where it places the dust and skips points already set; ClearContactEffectFlags clears it every step. contactState: UpdateContactStates stores 0 or 1 and keeps 2, which Bike sets on a driven wheel or bar contact; AccumulateContactForces skips 0 and for 2 scales the torque by torqueScale once. materialId: UpdateContactEffect indexes the scene environment's generateDust flags with it, zero-extended. |
| SoultreePhysicsContact.h | `SoultreeAttachment` members, `SoultreeAttachedObject`, `SoultreeAttachTarget` | 3 | AddAttachment `0x00502a40` stores the target by type ([PARTICLES](PARTICLES.md#soultree-attachment-emitter-connections)): type 1 is the dust emitter, type 4 the steam emitter with its body-frame offset. UpdateAttachmentEffects hands slideEmitter to UpdateSlideEffect and scrapeEmitter to UpdateScrapeEffect (Vehicle reads them as VehicleImpactEvent::slideSink and scrapeSink) and moves the type-4 emitter to the world point of localOffset every frame. AverageAttachmentPosition averages the anchors' anchorPosition for the shadow probe. resetTrail: UpdateAttachmentEffects ORs justReset into it; while it is set, UpdateContactEffect and UpdateAttachmentEffects copy the emitter's currentPosition over previousPosition and clear it. activeThisFrame: UpdateAttachmentEffects clears it every frame and UpdateContactEffect sets it when it places the emitter. particleFlags is DustParticleEmitter's, passed to each new particle; UpdateAttachmentEffects toggles its 0x800 bit with the shadow. |
| SoultreePhysicsCharacterCore.h | `EndMotion`, `CheckMotionComplete` | 3 | EndMotion `0x00504360` clears motionActive, applies the rest pose and derives the orientation again; Bike, BikeAI and KrustyBike call it on a crash and before a new motion. When CheckMotionComplete `0x00504470` returns nonzero, Tick clears motionActive and sets motionCompleted. |
| SoultreePhysicsCharacterCore.h | `poseNode`, `motionActive`, `motionCompleted`, `motionJustStarted`, `motionIndex` | 3 | poseNode: LoadPhysicsModel sets it to the model node, like sceneNode; Bike sets its "Bike" node and reads the body axes and centre of mass through it. motionActive: KrustyBike sets it when a motion starts (SetMotion `0x0048d910`, `0x0048d990`, `0x0048e280`); EndMotion clears it with the rest pose. motionCompleted: Tick sets it when CheckMotionComplete reports the motion done; KrustyBike's UpdateAirborneState arms the landing timer on it. motionJustStarted: set with motionActive by `0x0048d910` and the head turn; KrustyBike's trick-clip tick clears it and restarts both characters at time 0 (their slot 7 with dt 0). motionIndex: signed; the trick index, +0x10 for a chained trick, -1 for the head turn; the network message's motion is index + 1, 17 when negative. ResetDynamicState clears all four bytes. |
| SoultreePhysicsBaseObjectCore.h | `ShouldRefreshContacts`, `StartWreck` | 3 | ShouldRefreshContacts' answer is the contact refresh's enabled argument: Tick asks with 1, each sub-step with 0; the base answers value == 0 and Bike adds its roll and pitch limits. StartWreck, empty here, is named from KrustyBike, its only override (strong inference). |
| SoultreePhysicsBaseObjectCore.h | `sceneNode`, `position`, `centerOfMass`, `localCenterOfMass`, `rotationPivot`, `centerNode` | 3 | sceneNode receives every placement call (SetPosition, GetPosition, the direction and point transforms). position: InitializePhysics and ResetToPlacement call SetPosition and then GetPosition(&position); ResolveSubstepCollisions subtracts the collision push-out (the contact record's first vector) and writes it back; ApplyPendingRespawn restores it from respawnPosition; Vehicle's SimulateFrame writes it to the node every step. centerOfMass is the world position of centerNode, or of the node, and the contact arms start from it; UpdateLocalCenterOfMass stores node->WorldToLocalPoint(centerOfMass) in localCenterOfMass and rotationPivot. RunSteps, Vehicle and Bike rotate the node about rotationPivot (RotateAboutPoint); ResetDynamicState clears it. centerNode is the child InitializePhysics creates for createCenterNode (AddChild, SetPosition at the bounds centre). |
| SoultreePhysicsBaseObjectCore.h | `bodyRoll` .. `bodyCosPitch`, `savedRoll` .. `savedCosPitch`, `bodyForward`, `bodyUp`, `savedForward`, `savedUp` | 3 | OrientationAnglesFromVectors `0x004b5a60` fills the body angles from bodyForward and bodyUp (its yaw, pitch, roll, sinRoll, cosRoll, sinPitch and cosPitch outputs) in InitializePhysics, RunSteps, EndMotion and Vehicle's SimulateFrame; ResetDynamicState and ResetBodyOrientation set the sines to 0 and the cosines to 1. SaveBodyOrientation copies the set into the saved one at the end of every step, as do ResetDynamicState, InitializePhysics and ResetBodyOrientation; Bike fills savedRoll from savedForward and savedUp while the rider node is tracked, and Vehicle's SnapshotRespawnPose derives respawnHeading from savedForward. LoadBodyAxes reads bodyForward and bodyUp as the node's world z and y axes (GetAxesIn), StoreBodyAxes writes them back (SetAxesIn); ResetBodyOrientation sets bodyUp to the global up vector. |
| SoultreePhysicsBaseObjectCore.h | `velocity`, `acceleration`, `prevVelocity`, `prevSpeed`, `linearSpeed`, `angularAcceleration`, `angularVelocity`, `worldAngularVelocity` | 3 | IntegrateMotion: acceleration = force * invMass, velocity += acceleration * stepTime, angularVelocity += angularAcceleration * stepTime (damped by 0.999), linearSpeed = \|velocity\|; LocalTorqueToAngularAcceleration and ApplyWorldTorque derive angularAcceleration from the torques. angularVelocity is in the body's frame (the impulse solvers take it with the body-frame inverse inertia); worldAngularVelocity = sceneNode->LocalToWorldDirection(angularVelocity) after every solve, and UpdateRelativeMotion takes it with a point's lever arm for the point's velocity. RunSteps and Vehicle's SimulateFrame set prevSpeed = linearSpeed at the start of each sub-step and prevVelocity = velocity at its end; ApplyDrag acts only when prevSpeed > 0.001, and the rest tests stop a body whose prevSpeed and linearSpeed are both tiny. |
| SoultreePhysicsBaseObjectCore.h | `invMass`, `baseWeight`, `totalWeight`, `bodyMass`, `loadWeight`, `weightForce`, `invInertia`, `shapeInvInertia`, `collisionRadius`, `collisionShape` | 3 | UpdateMass: totalWeight = load + baseWeight, weightForce.y = -totalWeight, bodyMass = totalWeight * 0.0310559 (1/32.2 ft/s^2), invMass = 1/bodyMass; Vehicle derives its masses with the same factor. EffectiveLoadWeight answers loadWeight (0 while IsAtBaseWeight), which RunSteps hands through ResetToPlacement and ResetDynamicState to UpdateMass. RunSteps and Vehicle's SimulateFrame start each sub-step's force from weightForce. InitializePhysics derives shapeInvInertia from the shape (collisionShape 1: a sphere of collisionRadius, 1/(0.4 m r^2); otherwise a box from the node's extents, m/12 (h^2 + d^2) per axis) and copies it to invInertia; LocalTorqueToAngularAcceleration and ApplyWorldTorque use shapeInvInertia while IsAtBaseWeight and invInertia otherwise, and the impulse solvers take invInertia. collisionRadius and collisionShape also go to the Vehicle contact query. |
| SoultreePhysicsBaseObjectCore.h | `airborne`, `asleep`, `respawnPending`, `respawnPosition`, `respawnHeading`, `wreckPending`, `lastCollisionType`, `restContactThreshold`, `restTimer` | 3 | airborne: Vehicle's SimulateFrame sets it when no wheel and no body point touches (RunSteps: no point); ShouldEmitMovingEffects requires it clear; ResetDynamicState clears it. It is unsigned because InstrumentOverlay::Render3D `0x00518940` zero-extends it. asleep: UpdateRestState sets it when it stops the body, Tick skips the body while it is set, and a body-to-body hit (ApplyCollisionEvent, for the other body) and SetFollowedRacer clear it. respawnPending: while it is set, ApplyPendingRespawn moves the body to respawnPosition and FindPlacement searches around respawnHeading; InitializePhysics and ResetToPlacement clear it. InitializePhysics stores the start position and forward in respawnPosition and respawnHeading; Vehicle's SnapshotRespawnPose stores position and the level, normalised savedForward. wreckPending: set on a crash (Bike::UpdateCrashState, Vehicle::CheckCrash); ResolveSubstepCollisions (the base's and Vehicle's) then calls StartWreck once and clears it; ResetDynamicState clears it. lastCollisionType: the collision callbacks store the other object's ownerType (0x68 another physics body) before they call ApplyCollisionEvent. UpdateRestState runs restTimer by stepTime with at least restContactThreshold - 1 touching points and puts the body to sleep at restContactThreshold points or after 0.5 s; past 3 s it damps harder. The constructor's threshold is 1. |
| SoultreePhysicsBaseObjectCore.h | `stepTime`, `invStepTime`, `frameTime`, `stepRemainder`, `fixedStepTime`, `lastStepTime`, `maxStepsPerFrame`, `dragCoefficient`, `restitution` | 3 | ComputeFrameSteps: frameTime = dt + stepRemainder, cut into steps of fixedStepTime (at most maxStepsPerFrame) with the rest carried in stepRemainder; stepTime is the step length used and invStepTime its reciprocal. IntegrateMotion integrates over stepTime; RunSteps and Vehicle's SimulateFrame set lastStepTime = stepTime after each sub-step. ApplyDrag's force is velocity * -(dragCoefficient * linearSpeed); restitution is the impulse solvers' first argument (they use restitution + 1). InitializePhysics stores its fixedStep, maxSteps, drag and elasticity there. |
| SoultreePhysicsBaseObjectCore.h | `collisionObject`, `collisionPointCount`, `collisionPointCapacity`, `touchingPointCount`, `pointsTouching`, `particleManager`, `track`, `terrain`, `terrainScale`, `scratchVector`, `scratchVector2` | 3 | collisionObject: the CollisionObject InitializePhysics creates; ResolveSubstepCollisions runs its query and pushes the body out by the contact record, ApplyCollisionEvent reads its hitPoint and hitNormal, InstallCollisionCallbacks sets its callbacks. InitializePhysics allocates collisionPointCapacity entries and zeroes them; collisionPointCount bounds the loops. touchingPointCount is the touching-point count the contact refresh `0x0043ad80` and the Vehicle contact query write; pointsTouching = touchingPointCount > 0; AccumulateContactForces returns at once while it is 0, and UpdateRestState compares it with restContactThreshold. particleManager: InitializePhysics's linkedObject, the ParticleManager the Bike and Vehicle emitters attach to (their slot 27) and Bike hands to its Wrecker; UpdateAttachmentEffects and the emitters test its isEnabled (strong inference). track: InitializePhysics's trackObject, the event's Scene; UpdateContactEffect reads its environment's generateDust by the point's material. terrain: InitializePhysics's terrainProbe; UpdateAttachmentEffects casts the shadow probe on it (Terrain::CastSegment) and FindPlacement hands it to FindObjectPlacement; QuarryStuntEvent's loader stores its event's Terrain there. terrainScale: InitializePhysics copies the terrain's gridCellSize into it, and KrustyBike's ClassifyOutOfBounds `0x0048de20` multiplies by it (confirmed). scratchVector and scratchVector2 are member temporaries for unrelated vectors: the drag force in ApplyDrag, cross products in ApplyCollisionEvent, the steam emitter's world point in UpdateAttachmentEffects and many Vehicle and Bike temporaries. |
| SoultreePhysicsBaseObjectCore.h | `inShadow`, `shadowLight`, `staggerPhase`, `staggerCounter`, `attachmentResetPending`, `justReset`, `groundProbeMask` | 3 | UpdateAttachmentEffects picks shadowLight (kind 2 or 4) from the model's lights and, when ShouldUpdateShadowLight answers staggerCounter == staggerPhase, probes from the anchors' mean (1.5 up) toward it; when the result differs from inShadow it retints the dust and steam emitters (0x40 and 0x80 blocked, 0xff clear), toggles the dust's 0x800 flag and stores the result. staggerPhase takes g_SoultreeInstanceCounter `0x00689f14`, which cycles 0..5 from body to body, and staggerCounter counts 0..5 every frame, so each body probes every sixth frame, staggered. InitializePhysics and ResetToPlacement set attachmentResetPending and justReset; UpdateAttachmentEffects then stops every emitter once and clears the first, ORs the second into each record's resetTrail and leaves the steam where it is while it is set; Tick and Vehicle's step clear justReset. groundProbeMask: InitializePhysics's probeMask, which FindPlacement passes to FindObjectPlacement as the probe-result mask (ObjectPlacement.cpp's parameter j). |
| GameObject.h | the virtual slots `Disable` to `MarkPendingRelease` | 2 | Named from their callers; the slot numbers and bodies are retail's (vtable `0x00552a2c`). DisableByClassName and EnableByClassName call Disable and Enable (slots 4 and 5), which clear or set isEnabled and receivesNetworkMessages and then call OnDisable and OnEnable (6 and 7), the walks they end in. SetRenderContext (8) stores renderContext and returns this; callers pass the render target and append the result (Game::CreateObjects). Game::Tick `0x004685d0` calls the root's Tick (10) with the clamped frame time and times it as "Tick" on the profile page. Game::RenderFrame times the root's PrepareGeometry, RenderPre3D and RenderPost3D (12, 13 and 15) under those profile labels, and calls Render3D (14) between BeginScene and EndScene, timed as `render3D` between the RenderPre3D and RenderPost3D passes. Step (11): Wrecker's Tick calls the Step of its gravity model, rigid body and collision model with the sub-step length, and the physics models' Tick overrides call their own Step with the frame time. Game::SetInputSuspended passes its flag to SetPaused (16), which stores isPaused; SoundGroup's override pauses its members. PCGame::OnDeactivate and OnActivate call the root's 17 and 18, and PCGame::OnChar and OnKeyDown its 20 and 21; Game slots 13 and 14 call OnControlRelease and OnControlPress (22 and 23), and Game::OnNetworkMessage (slot 17), which NetworkInterface::DispatchMessages `0x004aced0` feeds, calls OnNetworkMessage (24). Game::AttachRenderTarget hands the root the render target through AttachRenderContext (25), which passes it to every child and then sets renderContext. MarkPendingRelease (26) sets pendingRelease on the subtree. PreTick (9) and OnInputEvent (19) have their own rows (Waves 23 and 22). |
| Math3D.h | `MatrixZero`, `MatrixInverse`, `QuatFromMatrix`, `QuatToMatrix`, `QuatNormalize`, `QuatDerivative`, `IntegrateAdamsBashforth2`, `RotateVector`, `Vec3Normalize`, `MatrixMultiply`, `OrientationAnglesFromVectors` | 3 | Named from their decoded bodies. MatrixZero returns an all-zero matrix, not an identity (tier 1 body). MatrixInverse's "inverse", QuatFromMatrix's trace and largest-diagonal (Shepperd) method (constants 1.0f and 0.25f), QuatToMatrix, QuatNormalize and QuatDerivative are tier 2, from the decoded arithmetic. IntegrateAdamsBashforth2's arithmetic is tier 1 and RotateVector's shape tier 2. Vec3Normalize's arithmetic is tier 1; the name was chosen not to collide with the local helpers of other areas. MatrixMultiply writes through an out parameter because SoultreeObject `0x004fc050` passes &localMatrix as the destination and copies nothing afterwards (tier 2); which operand is `a` is tier 3. OrientationAnglesFromVectors' control flow is tier 1. |
| ParticleManager.h | `Particle` members and `Particle::Flags` (`IntegratePosition`, `Grow`, `ApplyGravity`) | 3 | The members are named from AddParticle `0x004baa50`, which stores its arguments in them, Tick (ages and moves the particle) and Render3D (projects it). The flag names come from Tick's three independent tests: 4 adds velocity * dt to the position, 8 adds growth * dt to the size, 0x10 adds gravity * dt to the velocity (the tests themselves are tier 1). |
| ParticleManager.h | `ParticleComObject` (`QueryInterface`, `AddRef`, `Release`) | 2 | The destructor releases the vertex buffers through slot 2 with `this` pushed on the stack (`mov ecx,[eax]; push eax; call [ecx+8]`): a __stdcall IUnknown::Release, so the first three slots are IUnknown's. |
| VisibilityQuadTree.h | `VisibilityQuadTreeNode::Traverse`, `DebugDraw`, `DrawBox`; `VisibilityQuadTree::Query` | 3 | Named from what they do. Traverse (`0x0052d610`) walks the four children recursively, the farthest quadrant first, and appends the nodes inside the frustum to the result list; DebugDraw (`0x0052e450`) is the same walk drawing each visible node's box; DrawBox (`0x0052e1f0`) draws a 16-vertex line strip through the camera's render target; Query (`0x0052d560`) starts the walk from the camera's ground position. |
| VisibilityQuadTree.cpp | `g_visibilityDebugDraw`, `g_visibilityFreeze`, `g_visibilityQueryTicks`, `g_collisionQuadTree` | 3 | OnControlPress flips the first on F10 (Render3D draws only while it is set) and the second on F11 (PrepareGeometry then queries through g_frozenCamera); PrepareGeometry stores the clock difference around Query in the third ([VISIBILITYQUADTREE.md](VISIBILITYQUADTREE.md#visibility-control-storage)). The constructor installs the tree in the fourth and the destructor clears it; CollisionObject adds and removes itself in that tree, and BikeAI searches it. |
| VisibilityQuadTree.cpp | `VisibilityClipper` and its methods `TransformVectors`, `TestDot`, `ProjectVertices`, `ProjectPoint`, `CullQuad`, `TestBox`, `CullPolygon`, `SphereInFrustum` | 3 | Named from the decoded arithmetic; every caller loads the receiver from `0x00575a98` ([VISIBILITYQUADTREE.md](VISIBILITYQUADTREE.md#visibility-call-connections)). |
| BoundingBoxTreeQuery.h | `QueryTreeNode`, `QueryTriangle`, `QueryTriangleLeaf`, `QueryPointLeaf`, `QuerySegmentLeaf` and their members; the query functions and helpers | 3 | Named for what the decoded code does. The unit has no `__FILE__` string and no RTTI, so none of its names is attested ([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#unit)). |
| BoundingBoxTree.cpp | MatrixMultiply's parameters `a` and `b` | 3 | The index pattern, out[i][j] = sum_k a[k][j] * b[i][k], is decoded (tier 1); the parameter names are ours. |
| KrustyBikeCore.h | Load `kind` and the parameter types | 3 | kind -1 marks a ghost bike: BikeRace's ghost passes -1, and its sign-extended pushes of the AI index need a signed char. Load keeps the raw value in loaderKind and sets isGhost for -1, aiKind otherwise. The parameter types are those BikeRace::CreateRacers declares for the values it passes (the skill is a float, never read in Load); where Bike::LoadBike or the class's members view an argument through another type, Load casts at the use. a16 goes to LoadBike's unused a19. |
| KrustyBikeCore.h | `isRemote`, `fourStroke`, `engineSize`, `engineClass`, `plateNumber` | 3 | isRemote is Load's `remote`: BikeRace's loader passes 1 for network racers and 0 for the local player, and RaceStatus skips its gate test for a remote bike. engineSize and fourStroke are the set-up's first two fields (250 and 0 without a set-up); the loader sorts engineSize into engineClass (0 for 125 or less, 1 below 500, else 2), which indexes BikeAI's speed table `0x00566f74`. racesnd.cpp plays engine 0 below 250 and picks engine 2 over 1 by fourStroke (its view's +0x737). The constructor sets plateNumber to 0x65, and BikeRace paints the number on the bike. |
| KrustyBikeCore.h | `tagRun`, `lapStartTime`, `forceGatePass`, `prevLapCount` | 3 | RaceView reads tagRun (+0x75c) as the followed racer's current run in tag (mode 4); EventManager banks it into bestTagRun and totalTagRun. CountLap `0x004e58c0` subtracts lapStartTime (+0x774) with `fsub dword`. RaceStatus passes forceGatePass as CountLap's and AdvanceGate's `forced`: for a remote bike the gate or lap counts only when it is set. SimulateFrame (slot 49) copies lapCount to prevLapCount at the end of the frame, and the two are compared for the first-lap check. |
| KrustyBikeCore.h | `spawnProtectEndPending`, `spawnProtectForced`, `stallHoldTimer` | 3 | The forced path of SetSpawnProtection (slot 50) sets and clears spawnProtectForced, and unforced calls return early while it is set. A forced off request while spawnProtected sets spawnProtectEndPending: Tick ends the protection and the collision ignores once no other bike overlaps this one, and InterpolateNetworkState restores the collisions (ApplySpawnCollisionIgnores with 0) and clears it after applying a received state. InterpolateNetworkState also sets stallHoldTimer to g_kbStallHoldSec and calls SetSpawnProtection with 1 when stateIntervalElapsed reaches g_kbStallThreshold, then counts the timer down by frameTime. |
| KrustyBikeCore.h | `airCrashTimerReload`, `trickLandTimer`, `debugPage`, `bikeAndRiderCollision`, `bikeCollision` | 3 | The loader sets airCrashTimerReload to 3.5; ResetCrashTimer (slot 69) reloads crashTimer from it for crashDirection 2 (input action 8 with both wheels more than 3.5 off the ground). UpdateAirborneState (slot 71) sets trickLandTimer to 0.3 on a landing with a trick pending, and SaveBodyOrientation (slot 29) calls AwardTrickScore `0x00495ff0` when it runs out. The constructor sets debugPage to -1, and Tick `0x004977a0` takes the next debug overlay line for its "KrustyBike" page. Load creates two CollisionObject(1)s: "BikeAndRider.col", the default collisionObject, which UseBikeAndRiderCollision swaps back to, and "Bike.col", disabled at load, which UseBikeCollision swaps in. |
| KrustyBikeCore.h | `aiAccelScale1`..`aiAccelScale3`, `trickDelay1`..`trickDelay3`, `trickTimer`, `aiStuntChance`, `aiTrickId` | 3 | The loader sets the scales to 1.1, 1.3 and 1.5 and the delays to 25, 15 and 5 seconds. BikeAI copies the scale for the game difficulty (the third by default) to aiPath.accelLimitScale and waits that difficulty's delay between AI tricks: it adds dt to trickTimer, clears it on a trick and rolls for one once it reaches the delay. The roll succeeds when rand * 100 <= aiStuntChance, which Load takes from BikeRace's aiSettings[8..10] by difficulty for an AI bike (2.0 outside event type 0). UpdateAIRacingLine `0x00414370` stores PickTrick's choice in aiTrickId and passes it to StartTrick. |
| KrustyBikeCore.h | `aiThrottleRequest`, `aiBrakeRequest`, `startRunUpTime`, `contactTime`, `roamTarget`, `aiLineOffset`, `avoidNearOnly`, `aiOffTrackTime`, `probeSegment` | 3 | UpdateAIRacingLine `0x00414370` sets aiThrottleRequest to 1 on the ground below the racing line's speed and aiBrakeRequest to 1 when 20 over it (else 0); IsThrottleRequested (slot 80) and IsBrakeRequested (slot 83) report them while above 0. It counts the start-gate run-up in startRunUpTime, and SimulateAIFrame `0x00413200` counts contactTime while the collision object is in contact. roamTarget is the free-ride target: x and z 3000 from the loader for an AI bike, picked again at random once the bike is within 50 units of it (y 0), and copied whole into the racing line. aiLineOffset is random in [-7, 7) ([-3, 3) in event types 1 and 5) and is the look-ahead's sideways shift from the AI path (PathSteeringDirection `0x0040e510` `side`). avoidNearOnly is the last argument of the look-ahead `0x0040eca0`, which forwards it to the obstacle query: when it is set only hits within 10 count. aiOffTrackTime counts while an AI bike is off the track (onTrack clear) in practice (raceMode 0); at 5 the bike is put back. probeSegment is the AI bike's vertical probe segment, (0, 4, 0) to (0, -1, 0). |
| KrustyBikeCore.h | `lookAheadFrontVelocity`, `lookAheadRearVelocity`, `lookAheadFrontTravel`, `lookAheadRearTravel`, `predictedLandingNormal`, `predictedLandingTime` | 3 | The wheel point velocities (the front one at centre + forward * 3.5) that SimulateAIFrame `0x00413200` passes to and gets back from the look-ahead SimulateLookAhead `0x0040eca0`, and the two suspension travels of that model. The landing members are the ground normal under the landing and the time to it that PredictLanding `0x0040e370` predicts. |
| KrustyBikeCore.h | `hasFullState`, `deltaBaseTime`, `netState`, `shortMessageTimer`, `pingTimer` | 3 | BikeRace sets the racer's hasFullState (+0x11b8) when a message 1 state arrives, and message 13 deltas wait for it. deltaBaseTime is the delta base's ms time (message 1 +0x4c). SendStateDelta `0x00492ad0` keeps the last state sent in netState and times the short messages with shortMessageTimer, which starts at shortNetPacketIntervalSeconds; SendFullState `0x00492670` sends message 10 (KbBikePing) when pingTimer runs out, every 2 s. |
| KrustyBikeCore.h | `stateIntervalElapsed`, `stateIntervalLength`, `firstPacketLatch`, `lastTimeReceived`, `interpTarget`, `interpSource`, `clockOffset` | 3 | InterpolateNetworkState `0x00493660` keeps them: the time into the current state interval and its length, the first-packet latch (1 from the loader), the timeReceived of the newest state it has seen, and the two states it interpolates between. Without UseTimeReceived it takes clockOffset, the racer's lowest message delay that BikeRace stores, off the newest state's time. |
| KrustyBikeCore.h | `poseParamLatched`, `poseLeanBlendLatched`, `latchedPoseParam`, `latchedPoseLeanBlend` | 3 | InterpolateNetworkState sets poseParamLatched when the received poseParam jumps by 0x40..0x7c and holds the byte in latchedPoseParam until the target is near 0 or the centre; poseLeanBlendLatched is the same latch for poseLeanBlend. The lean latch's store and read are a retail quirk ([KRUSTYBIKE.md](KRUSTYBIKE.md#interpolatenetworkstate)). |
| KrustyBikeCore.h | `riderAltTrickMotions`, `bikeAltTrickMotions`, `trickClipTime`, `chainedTrickTime`, `trickHoldTime`, `aiTrickHoldLeft`, `trickPoints`, `trickMultiplier`, `trickCount`, `trickPoseHeld`, `trickPoseHeldPrev`, `trickChained` | 3 | Load fills the Alt arrays from FindMotion with "BarKneelAlt", "HeelClickerAlt" ... and the "b" clips (0 where a trick has no Alt clip); StartAltTrick plays them. UpdateRiderPose (slot 102) adds dt to trickClipTime up to s_kbTrickLength[trick]; StartAltTrick `0x0048d990` banks the clip time in chainedTrickTime and sets trickChained; trickHoldTime counts the seconds the player holds the pose in the s_kbTrickFrame window. CheckMotionComplete (slot 42) adds the three to totalTrickTime, adds 2500 per second to trickPoints, increments trickCount and sets trickMultiplier to it; AwardTrickScore `0x00495ff0` rounds trickPoints to 100 and adds 0.5 to the multiplier for a chain. aiTrickHoldLeft is an AI rider's time left in the pose: PickTrick sets it, the clip tick counts it down in the window and releases trickPoseHeld at 0, and ResetDynamicState (slot 1) clears it. trickPoseHeld is set while the pose is held in the window and travels in the messages' trickPoseHeld bit; SimulateFrame (slot 49) keeps the previous frame's in trickPoseHeldPrev. |
| KrustyBikeCore.h | `lastFramePosition`, `drawnAtLastPosition`, `headTurningToRival`, `headTurningBack`, `rivalBearing`, `rivalBearingScaled`, `headTurnAngle`, `nearestRival`, `ghostMod` | 3 | SimulateFrame (slot 49) copies the position into lastFramePosition at the end of the frame; in the rider's-eye camera (state 3) it draws the bike there and sets drawnAtLastPosition. LookBackAtNearestRival `0x0048e280` stores FindNearestRival's result (the closest other bike of the race) in nearestRival, the wrapped bearing to it from the heading, clamped to +-2.7, in rivalBearing and a clamped, scaled copy in rivalBearingScaled; it sets headTurningToRival and clears headTurnAngle. UpdateRiderPose (slot 102) turns headTurnAngle toward the rival and clears the flag on arrival; headTurningBack is set when the hold runs out and cleared back at 0. ghostMod is the GhostMod1 the loader creates for a ghost (isGhost). |
| KrustyBikeTypes.h | `KbNetBike` | 3 | A view of any bike for the id at +0x11bc, KrustyBike::netId (decoded loads confirm the offset). SendFollowedRacer reads it from the followed racer and from itself. Retired in W6 T4: the racer is a KrustyBike, and the method reads `netId` directly. |
| KrustyBikeTypes.h | `OrientationAxesFromAngles` parameters | 3 | `0x004b5d00` (cdecl) builds the forward and up axes from three angles; InterpolateNetworkState `0x00493660` pushes the message's +0x14 angle (roll) last. |
| KrustyBikeRecords.h | `BikeAIRacingLine` members | 3 | The offsets are read from PathSteeringDirection `0x0040e510` and UpdateAIRacingLine `0x00414370` (tier 1); the member names are inferred. KrustyBike's aiPath holds one, which UpdateAIRacingLine rebuilds every frame. |
| CollisionPoint.h | `ownerNode`, `localPosition`, `worldPosition`, `surfacePosition`, `surfaceNormal`, `surfaceType`, `surfaceGrip`, `surfaceOwner` | 3 | AddCollisionPoint `0x0043a330` stores its owner and position arguments in ownerNode and localPosition, and the constructor stores its owner argument (AddCollisionPoint's surfaceOwner) in surfaceOwner. SoultreeRefreshContacts `0x0043ad80` writes ownerNode->LocalToWorldPoint `0x004fd660` of localPosition to worldPosition and surfacePosition (a single contact in mode 1: offset - k * normal) and hands surfacePosition and surfaceNormal to Terrain::QueryGround `0x00507c10`, which moves the first onto the ground and writes the normal (its second argument) and a flag byte; `&= 7` keeps the low three bits in surfaceType. surfaceGrip is then the surface table entry for surfaceType through surfaceOwner (owner +0xa4, +0x3a0), or 1.0f without one; ComputeFrictionForce multiplies it in. |
| CollisionPoint.h | `penetration`, `penetrationThreshold`, `inContact` | 3 | SoultreeRefreshContacts: penetration = (surfacePosition.y - worldPosition.y) * surfaceNormal.y, and inContact = penetration >= penetrationThreshold, stored as the integer 1 or 0 (`mov eax, 1` / `xor eax, eax`), so an int, and counted; Tire's UpdateShock `0x00513c70` stores it the same way, and SoultreeMergeContacts `0x0043aa30` merges only points with it set. AddCollisionPoint sets penetrationThreshold from its threshold and penetration to threshold - 999. |
| CollisionPoint.h | `relativePosition`, `frictionDirection`, `tangentSpeed`, `spinSpeed`, `frictionForce`, `frictionMagnitude` | 3 | UpdateRelativeMotion `0x0043a640`: relativePosition = worldPosition - center (Tire computes the same); tangentSpeed = the velocity's component along the surface; spinSpeed = \|cross(n (n . angularVelocity), leverArm)\|, the contact speed from rotation about the normal; frictionDirection their normalised sum. ComputeFrictionForce `0x0043b240`: frictionMagnitude = -normalForce * surfaceGrip * frictionCoefficient, made non-negative after frictionForce = frictionDirection * frictionMagnitude; both are zero when tangentSpeed and spinSpeed are at most 0.001. |
| CollisionPoint.h | `frictionCoefficient`, `normalForce` | 3 | The two names hold each other's roles; renaming them is left to a naming wave. normalForce is the constructor's force argument: SceneManager's loader passes its `FrictionCoefficient%d` parameter (default 0.6) as AddCollisionPoint's normalForce, Bike passes 0.6 and Tire its side friction, and the base ComputeFrictionForce scales by its negative. frictionCoefficient's offset holds the size of the normal load: AccumulateContactForces stores it there (SoultreeContact's normalForceMagnitude, VehicleWheel's normalLoad), and Tire's ComputeFrictionForce multiplies it by its roll and side coefficients. The old reading "normalForce holds a negative load" does not hold. |
| CollisionPoint.h | `appliedShare`, `blendWeight` | 3 | The vehicle views' names (VehicleContact; VehicleWheel +0xfc and +0x158, its CollisionPoint at +0xb8): Bike::DistributeContactForce sets blendWeight to the point's weight and appliedShare to force * weight. The constructor zeroes appliedShare and sets blendWeight to 0.5; Tire's constructor passes its own (argument a14). |
| CollisionPoint.h | `CollisionContactOwner` | 3 | The type of ownerNode. The one method the points use is `0x004fd660` (thiscall, `ret 8`), SoultreeObject's LocalToWorldPoint, and Bike passes its model nodes to AddCollisionPoint, so it stands for the scene node. |
| KrustyBikeRecords.h | KbBikeMessage `finishPosition`, `lapCount`, `gatesPassed`, `lastLapTime`, `fastestLap`, `timeBehindLeader`, `lapGate`, `loaderKind` | 2 | SendFullState copies each from the KrustyBike member of that name: finishPosition +0x784 (`0x0049276c`), lapCount +0x7a0 (`0x004926f5`), gatesPassed +0x790 (`0x00492700`), lastLapTime +0x74c (`0x00492746`), fastestLap +0x750 (`0x00492719`), timeBehindLeader +0x770 (`0x00492737`), lapGate +0x7b8 (`0x00492892`; lapCount, +0x7a0, in the Nationals and Supercross events) and loaderKind +0x11c0 (`0x00492723`). |
| InputModifier.h | `InputModifier` values | 2 | The bits are the keys PCKeyboardDevice::RefreshModifierState (`0x004c4830`) tests (DIK_LSHIFT .. DIK_RMENU, DIK_GRAVE); the special values (`kModifierAny`, `kModifierExact`, `kModifierDebug`, `kModifierNone`) are KeyboardDevice::ModifierHolds' (`0x0048a240`) own tests. The names are the reconstruction's. |
| PCControl.cpp | The DirectInput result macros | 1 | Each name is the first one ReportDirectInputError (`0x004bf6a0`) prints for its value; every value is that of VC98 DINPUT.H. |
| CarProcedural.h | `skipSmoothing` | 3 | While it is set Tick takes the raw back direction and ground normal in place of their blends with the previous frame's. The constructor sets it; Scene::RestartEntry `0x004eb040` sets it to 1 when it restarts the car past the path's start (and runs Tick once), and to 0 when the restart time is clamped to the start. |
| CarProcedural.h | CarProceduralBody `swept`, `position` | 2 | The body collider's hull payload. +0x00 is CollisionShapeTests.h's `swept`: HullVsHull forwards to HullVsHullSwept while it is nonzero. +0xf8 is the translation row of the hull's current transform, which CollisionObject::GetShapePosition `0x00436000` reads; Tick pushes it out by the contact offset. |
| CarProcedural.h | CarProceduralContact `contactOffset`, `contactNormal`, `contactPoint` | 3 | The collider's contactRecord, at CollisionSweepQuery's contactOffset (+0x00), contactNormal (+0x0c) and contact (+0x18). Tick subtracts the body collider's contactOffset (times 1.005) from the hull's position and copies its contactPoint and contactNormal into `bodyContactPoint` and `bodyContactNormal`, which this unit does not read. |
| BaseObject.h | `refCount` | 3 | The constructor sets it to 1, AddRef and Release step it and Release deletes the object at 0; GetRefCount returns it. Its offset and width are confirmed; the original member name is not known. |
| TypeRegistry.h | `FindTypeId`, `count`, `names` | 3 | The method name follows the krusty2 CollisionObject declaration of the call that asks for "CollisionObject" and "Vegetation"; the field names are provisional. |
| uiinfo.cpp | `ResetInterfaceOptions`, `ResetSoundOptions` | 3 | Each writes the defaults of one option block, the interface options (overlay, name tags, intro movie) and the sound options (sound on, volume 100, 8-bit sound), and ResetDefaults calls them first. The blocks' type names have their own rows above. |
| WinIme.cpp | `SPI_GETSHOWIMEUI`, `SPI_SETSHOWIMEUI` | 1 | The SystemParametersInfoA actions the two helpers pass, 0x6e and 0x6f, are these in VC98's WINUSER.H (110 and 111), which defines them only when `_WIN32_WINNT >= 0x0400` or `_WIN32_WINDOWS > 0x0400`; SdkCompat.h defines them when they are missing (its own `#ifndef SPI_GETSHOWIMEUI` block). |
| BaseQuarryEvent.h | `CreateEventCollision`, `CreateRacer3DObjects`, `PrepareEvent3DObjects` (slots 31, 33 and 35) | 3 | Named by call-site role only; the base bodies are shared stubs (`return 1` at `0x00467ae0` for slot 31). LoadEventObjects calls slot 35 under the MemTag "3DObjects" before creating BikeRace, slot 31 under "Collision" and slot 33 with the local racer; a 0 from slot 31 or 35 aborts the load. Slot 32 is OnRaceViewAttached (row above). |
| LightEmitter.h | `d3dLightType` to `spotOuterAngle` | 2 | The 0x68 bytes from d3dLightType on have D3DLIGHT7's layout. Create's switch maps emitter types 1, 5, 4 and 2 to light types 1 to 4, and the constructor's default is 3 (directional); SetColor copies the diffuse colour into the next two colours; the constructor's 1, 1, 0, 0 and pi / 4, pi / 2 are D3D's falloff, attenuation and spot-cone values. |
| SceneArchiveFinder.h | the members | 3 | Layout from the constructor's stores (`0x004e99d0`); the array lengths are inferred from the gaps between them and from the 0x103-byte copy into sceneDirectory. |
| ObjectPlacement.h, ObjectPlacement.cpp | FindObjectPlacement's parameters and its contact record | 3 | The roles come from the call sites, SoultreePhysicsBaseObject::FindPlacement (slot 11, `0x00501da0`) and KrustyBike's overrides (calls at `0x004920bb` and `0x004921b9`), beyond the decoded data flow. Tier 1: groundMask is an unsigned char, as the base caller zero-extends it with `mov al`; referenceDir and targetPoint may be null (`0x004b17f1` and `0x004b1c72` dereference targetPoint). The contact record holds the fraction first and the contact normal 8 bytes in. |
| TextureMap.h | slots 4-20, `CreateSurface` to `DumpAllLevels` | 3 | Pure in TextureMap and named after PCTextureMap's overrides, from their DirectDraw and Direct3D calls (PCTexMap.cpp). TerrainSurfaceBase (Terrain.h) declares slots 4-11 under the same names. |
| TextureMap.h | `averageColor` | 3 | CreateSurface stores Pixtrans's AverageColor of the converted top level there. Terrain.h's TerrainSurfaceBase view gives the field the name; Terrain's Load derives the unlit colours from it. |
| GhostMod.h | `timeRemaining`, `totalDuration` | 3 | Ours; only the class name is retail's (RTTI). StartFade sets both to `duration` (FLT_MAX for none); Tick counts timeRemaining down by the game's frame time, and ModifyMesh sets the vertex alpha from their ratio. |
| TransparencyMod.h | `appliedState`, `isTransparent`, `alpha`, `surfacesDrawn` | 3 | Ours; only the class name is retail's (RTTI). ModifyMesh latches isTransparent into appliedState after a whole level of detail, counting the surfaces drawn meanwhile, and writes `alpha` into the vertex colours while isTransparent is set; ArcadeObject's loader stores its own `alpha` there. |
| Quantize.h | ColorMapper's members | 3 | Ours; only the class name is retail's (RTTI). The `TextureColorMapperView` rows above give the getters' offsets. |
| BoundingBoxTreeBuild.h, BoundingBoxTreeBuild.cpp | `TreeVec3`, `TreeMatrix4`, the node, leaf, build-record and render-model types and their members; the builder's functions; `kVec3Zero`, `kVec3XAxis`, `kVec3YAxis`, `kVec3ZAxis` | 3 | Named for what the decoded code does. The unit has its `__FILE__` string but no RTTI, so no other name is attested ([BOUNDINGBOXTREE.md](BOUNDINGBOXTREE.md#box-tree-builder-evidence-and-layouts)). The render-model types are views of D3DIMSoultreeObject and its surfaces ([Wave 27](#wave-27-fields-named-by-the-view-they-share-and-the-held-back-comment-edits)). |
| Quadtree.cpp, QuadTreeDeclarations.h | the QuadTree and QuadTreeNode methods and members, `QuadTreeItemLink`, `QuadTreeResultLink`, `g_quadTreeInvScale` | 3 | Named for what the decoded code does ([QUADTREE.md](QUADTREE.md#fields)). RTTI names QuadTree, QuadTreeNode and QuadTreeObject and none of their members; AppendItemsBackToFront and GatherNodesBackToFront are the node's slots 1 and 2. |
| SelectiveGravityModel.h, SelectiveGravityModel.cpp | `GravityBody` and its `mass`; `gravity`, `bodies`, `bodyCount`, `manualStep`, `AddBody`, `SetGravity` | 3 | Named for what the decoded code does ([SELECTIVEGRAVITYMODEL.md](SELECTIVEGRAVITYMODEL.md#header)); RTTI names only SelectiveGravityModel. `gravity` starts at 32.2, g in feet per second squared, and Step pulls each body by `mass * gravity`; the wrecker sets `manualStep` and steps the model itself, as it does with ConstraintMethodCollisionModel's. |
| TerrainShadow.h | `TerrainShadowVertex`; `caster`, `vertexCount`, `minX` .. `maxZ`, `screenMinX` .. `screenMaxY`, `cellCount`, `cellKeys`, `texelSize` | 3 | Named for what the decoded code does ([TERRAINSHADOW.md](TERRAINSHADOW.md)). The vertex has D3DLVERTEX's layout because Render3D draws the array with D3DFVF_LVERTEX (tier 2, from the draw call); `texelSize` plays the part of D3DIMSoultreeShadow's `g_d3dimShadowTexel`. |
| CollisionCharacter.h | `collisionObject`, `sceneNode`, `lastNodePosition`, `nodeVelocity`, `contactPoint`, `contactNormal`; `Load` and its argument roles | 3 | From what the code does ([COLLISIONCHARACTER.md](COLLISIONCHARACTER.md)): Load allocates the 0xb8-byte CollisionObject; Tick follows the model node's first child, keeps its last position and (position - last position) / dt, and copies the contact record's vectors at +0x18 and +0x0c. |
| FastMath.h, FastMath.cpp | `FastSqrt`, `FastInvSqrt`, `FastInvSqrtEstimate`, `InitFastMath`, `InitFastSqrtTable`, `InitFastInvSqrtTable`, `InitTrigTables` and the tables | 3 | Named for the decoded bit arithmetic (tier 2): a halved exponent and a mantissa table; a 128-entry estimate, with and without two Newton steps; 65536-entry sine, cosine and tangent tables. The square root is a published method ([EVIDENCE.md](EVIDENCE.md#published-sources)). |
| NormalDistribution.h | `NormalDistribution`, `Lookup`, `table`, `count`, `g_SharedNormalDistribution` | 3 | The unit's `__FILE__` string is NormalDistribution.cpp ([UNITS.md](UNITS.md#physics-unit-evidence)); the class has no vtable, so no RTTI names it. It is named for the unit and for its table: the bell-curve polynomial over 0..3 sigma that Lookup indexes by \|value - mean\| / sigma. EcoSystem's generator reads it through the pointer ([ECOSYSTEM.md](ECOSYSTEM.md#evidence-notes)). |
| Bike.h | `BikeA644::Reset` and its `rise` and `fall` parameters | 3 | One inline, from the identical expansion in ResetDynamicState (`0x00407649`), SelectRiderPose (`0x00406bcb`) and KrustyBike's SelectRiderPose (`0x0048e65b`); the shape is tier 2 ([BIKE.md](BIKE.md#selectriderpose)). Every caller passes 1.0 and -1.0, the limits the constructor also takes. |
| Motnctrl.h | `MotionManager`, `g_pMotionManager`; `count`, `totalBytes`, `keepLoaded`, `motions`; `Load`, `LoadMot`, `LoadVue`, `Find`, `Release` | 3 | Named for what the decoded code does ([MOTNCTRL.md](MOTNCTRL.md)): Load returns the cached motion of a character's .slt section by name, else reads it from its .VUE or .MOT file and adds it; Release drops a reference and frees the motion with the last one unless keepLoaded is set; totalBytes grows by each Motion's size. The game has one manager, behind the global pointer. |
| ContainerList.h | `ContainerList`; `m_count`, `m_data`, `m_growBy`, `m_capacity`, `m_allocated` and the methods | 3 | The class takes the name of its header, whose `__FILE__` literal Reserve and the inlined Init push (lines 71 and 59; [INPUT_DEVICES.md](INPUT_DEVICES.md#containerlisth)). The members and methods are named for what the decoded code does with them. |
| EArray.h | `EArray`; `m_data`, `m_base`, `m_count`, `Count` | 3 | The class takes the name of its header, whose `__FILE__` literal the inlined constructor pushes (line 53) in FontTexture.cpp and TextService.cpp ([TEXTSERVICE.md](TEXTSERVICE.md#textservicecpp)). The members are named for their use: the elements, the base index they are numbered from, and the count. |

## TrackGame options named after their dialog controls (2026-12-07)

The option pages bind each check box to its field by the control's retail name
(`FindControl(name, ...)->BindValue(&field)` in OptionProcs.cpp). Three fields
had names their controls and their readers contradict. Each is declared twice
in TrackGame.h: in its option page struct and in `TrackGame::mode`.

| Old name | Name | Tier | Evidence |
| --- | --- | --- | --- |
| `showNameTags` | `showOverview` | 1 | Bound to `"OverviewCheckBox"` (game page). F6 flips it and enables or disables the `RadarOverlay` class with it (`ShowOnOffMessage(0x1441, ...)`, QuarryStuntEvent.cpp); `RadarOverlay::Render3D` draws only while it is set. |
| `positionSounds` | `waypointChime` | 1 | Bound to `"ChkWaypointChime"` (sound page). racesnd.cpp plays `waypointSound` when the listener passes a new gate or lap, only while it is set. |
| `joystickOn` | `forceFeedback` | 1 | Bound to `"ForceFeedCheck"` (control page). BikeRace's `SetAutoCenter`, `InitForceFeedback`, `PauseForceFeedback` and `UpdateForceFeedback` calls run only while it is set. |

## Names from retail strings (2026-12-07)

ROADMAP W5 S6. ReceiveMessages (`0x004af8e0`, NetThread.cpp) checks the game's
network interface and its DirectPlay object before it reads messages, and its
two error messages name what they check. The planning pass found no other
retail string that spells an identifier of the game's own code. The `Lp`
prefix is the Windows long-pointer convention; nothing in retail shows how far
the developers used it, so every other name stays ours.

| Old name | Name | Tier | Evidence |
| --- | --- | --- | --- |
| `g_TrackGame` (`0x0056e26c`) | `LpGame` | 1 | `"LpGame->LpNetworkInterface invalid = 0x%x \n"` (`0x0056ecb4`, pushed at `0x004af909`), formatted over the global's network interface pointer. |
| `Game::network` (+8) | `LpNetworkInterface` | 1 | The same message. |
| `NetworkInterface::directPlay` | `LpDirectPlayX` | 1 | `"LpDirectPlayX invalid = 0x%x\n"` (`0x0056ec94`, pushed at `0x004af916`), printed when the interface's DirectPlay pointer is null. A local of the same name in EnumConnectionsCallback and `MSZoneInterfaceBase::directPlay` are other objects and keep their names. |

## DirectX interfaces under their SDK names (2026-12-08)

ROADMAP W6 T2. The game calls DirectX 7 and DirectShow interfaces that only
the DirectX 7 SDK's headers declare, so its developers built against them.
Each interface now has one declaration under the SDK's name, in the header
of the units that call it, with the SDK's slot order and method names up to
the last slot a unit calls ([UNITS](UNITS.md#directx-interfaces)).
Five typedef aliases give way to the class they named. Only mangled names
change: every object is IDENTICAL, NAME-ONLY or COMDAT-ORDER, and bindings,
calibration cases, fixtures and pins were rekeyed. The copies and aliases
that stay, and why, are in UNITS.

| Old name | Name | Tier | Evidence |
| --- | --- | --- | --- |
| `DirectDraw` | `IDirectDraw7` | 1 | IID_IDirectDraw7 (`0x005560b0`) with the `DirectDrawCreateEx` import. |
| `DirectDrawSurface`, `GuiDirectDrawSurface` (GUIManager.h's 29-slot copy, deleted) | `IDirectDrawSurface7` | 2 | Created by IDirectDraw7::CreateSurface; the slot indices and argument counts of its earlier row. |
| `DirectDrawClipper` | `IDirectDrawClipper` | 2 | Created by IDirectDraw7::CreateClipper (slot 4). |
| `DirectDrawPalette` | `IDirectDrawPalette` | 2 | Created by IDirectDraw7::CreatePalette (slot 5). |
| `DirectDrawGammaControl` | `IDirectDrawGammaControl` | 1 | IID_IDirectDrawGammaControl (`0x00556140`). |
| `Direct3D` | `IDirect3D7` | 1 | IID_IDirect3D7 (`0x00556180`), queried from IDirectDraw7. |
| `Direct3DDevice` | `IDirect3DDevice7` | 2 | Created by IDirect3D7::CreateDevice (slot 4). |
| `TerrainDevice::SlotN` (Terrain.cpp's copy) | IDirect3DDevice7's method names, `QueryInterface` (0) to `ValidateDevice` (38) | 2 | The copy's slots are IDirect3DDevice7's in SDK order; Render3D calls SetTexture and ValidateDevice with their arguments. |
| `ParticleVertexBuffer` | `IDirect3DVertexBuffer7` | 2 | Created by IDirect3D7::CreateVertexBuffer (slot 5); Render3D calls ProcessVertices (slot 5). |
| `DirectSound` | `IDirectSound` | 2 | The result of the `DirectSoundCreate` import. |
| `DirectSoundBuffer` | `IDirectSoundBuffer` | 2 | Created by IDirectSound::CreateSoundBuffer (slot 3). |
| `DirectSound3DListener` | `IDirectSound3DListener` | 1 | IID_IDirectSound3DListener (`0x00556c90`). |
| `DirectSound3DBuffer` | `IDirectSound3DBuffer` | 1 | IID_IDirectSound3DBuffer (`0x00556ca0`). |
| `DirectSoundNotify` | `IDirectSoundNotify` | 1 | IID_IDirectSoundNotify (`0x00556cd0`). |
| `KsPropertySet` | `IKsPropertySet` | 1 | IID_IKsPropertySet (`0x00556ce0`). |
| `AMMultiMediaStream` | `IAMMultiMediaStream` | 1 | IID_IAMMultiMediaStream (`0x00558ed0`) with CLSID_AMMultiMediaStream. |
| `DirectDrawMediaStream` | `IDirectDrawMediaStream` | 1 | IID_IDirectDrawMediaStream (`0x00558e90`). |
| `DirectDrawStreamSample` | `IDirectDrawStreamSample` | 2 | Created by IDirectDrawMediaStream::CreateSample (slot 13). |
| `DirectInput7` | `IDirectInput7A` | 1 | IID_IDirectInput7A (`0x005569e0`), passed to `DirectInputCreateEx`. |
| `DirectInputDevice` | `IDirectInputDevice7A` | 1 | IID_IDirectInputDevice7A (`0x00556a50`). |
| `DirectInputEffect` | `IDirectInputEffect` | 2 | Created by IDirectInputDevice7A::CreateEffect (slot 18). |
| `DirectPlay4A` | `IDirectPlay4A` | 1 | IID_IDirectPlay4A (`0x005567b0`). |
| `DirectPlayLobby3A` | `IDirectPlayLobby3A` | 1 | IID_IDirectPlayLobby3A (`0x00556870`). |
| `SceneItem` (D3DIMSoultreeMotnctrl.cpp) | `SoultreeMaterial` | 1 | The class's RTTI name; the typedef only renamed it. |
| `MorphBastardNode` (MorphBastardModifier.h) | `SoultreeObject` | 1 | The class's RTTI name. |
| `CollisionFileStream` | `FileStream` | 2 | The class it aliased. |
| `TerrainPeakHold` | `PeakHold` | 2 | The class it aliased. |
| `VehicleSteerState` | `SteeringControl` | 2 | The class it aliased. |

## Collision shape types

ROADMAP W6 T5. `CollisionObject::shapeType` selects the payload behind
`shape`; its values are now the enumerators of `CollisionShapeType`
(CollisionObject.h). The field stays an `int`, because ReadShape reads it from
a `.col` file with a 4-byte `Read`. Only spellings change: every object the
change reaches is IDENTICAL but bikerace.cpp, which is COMDAT-ORDER.

| Old value | Name | Tier | Evidence |
| --- | --- | --- | --- |
| 0 | `kShapeHull` | 2 | Stored by SetHullShape (`0x00432720`) and SetTriangleMeshHullShape (`0x004328b0`) with a 0x198-byte hull payload; ReadShape (`0x00439e10`) reads a hull for it. |
| 1 | `kShapeModel` | 2 | Stored by SetModelShape (`0x004324b0`) with a 0x120-byte array of hulls; ReadShape reads a model for it. |
| 2 | `kShapeStaticMesh` | 2 | Stored by SetMeshShape (`0x00432ab0`) with a box tree over a point list; the hull and model tests have no case for it. |
| 3 | `kShapeCapsule` | 2 | Stored by SetCapsuleShape (`0x00432a20`) with two end points and a radius. |
| 4 | `kShapeSphere` | 2 | Stored by SetSphereShape (`0x004329a0`) with a centre and a radius. |

## Placeholder pass (W6 T7)

ROADMAP W6 T7 (2026-12-13). Every remaining placeholder was checked for a
use that fixes its meaning. Names were given only where the code says what
the thing is.

| Old | New | Evidence |
| --- | --- | --- |
| `UNKNOWN_GARAGE_SETTINGS`, `UNKNOWN_APPLY_BIKE_CLASS` (DialogProc.h) | `GARAGE_SETTINGS`, `APPLY_BIKE_CLASS` | The macros' own bodies: the game mode's garage options as TrackGameGarageOptions, and the bike class's garage defaults loaded into them. |
| `UNKNOWN_BIG_ENDIAN_WORD`, `UNKNOWN_SWAP_BYTES` (BitString.cpp) | `BIG_ENDIAN_WORD`, `SWAP_BYTES` | Bodies: four bytes read most significant first; a 32-bit byte reversal. |
| `UNKNOWN_DEGREES_TO_RADIANS`, `UNKNOWN_PLACE_CUE` (Krusty3DObjects.cpp) | `DEGREES_TO_RADIANS`, `PLACE_CUE` | `* 0.01745329f`; the cue placement block its comment describes. |
| `UNKNOWN_SETTING_PATH` (PCGame.cpp) | `BUILD_SETTING_PATH` | Builds the registry key path of a `Sub\\Value` setting name. |
| `UNKNOWN_EXPAND_555`, `UNKNOWN_EXPAND_565` (PCVideoCard.cpp), `UNKNOWN_ARGB` (Pixtrans.cpp) | `EXPAND_555`, `EXPAND_565`, `MAKE_ARGB` | Bodies: 555 and 565 pixels widened to 888; four channels packed a, r, g, b. |
| `UNKNOWN_RANDOM_UNIT` (Powertrain, ProCircuit, RaceStatus) | `RANDOM_UNIT` | `rand()` scaled to [0, 1), the name wrecker.cpp's copy already has. |
| `UNKNOWN_COPY_TEXT` (ProCircuit.cpp), `UNKNOWN_COPY_SIZED` (krustyui.cpp) | `COPY_FITTED_TEXT`, `COPY_SIZED` | Bodies: a terminated copy cut to the destination's size, and one cut to a given size. `COPY_TEXT` is already the three-argument copy in bikerace, dlgprocs and SelectGamePicProcs. |
| `UNKNOWN_ABS` (cursor.cpp), `UNKNOWN_MIN`, `UNKNOWN_MAX` (gameui.cpp) | `BRANCHING_ABS`, `MIN_OF`, `MAX_OF` | Bodies; the abs is the branching form its tag documents. |
| `UNKNOWN_HELP_DIRECTORY`, `UNKNOWN_SET_DIRECTORY`, `UNKNOWN_LOAD_NAME` (uiinfo.cpp) | `HELP_DIRECTORY`, `SET_SERIES_DIRECTORY`, `LOAD_RESOURCE_NAME` | Bodies: the empty help path, a series' track directory cut at 255, a resource string cut at 127. |
| KrustyUI::BuildGarageScene's `s488`, `s408`, `s468`, `s478`, `s448`, `s438` | `keyLightPosition`, `keyLightDirection`, `shadowLightPosition`, `shadowLightDirection`, `mirroredLightPosition`, `mirroredLightDirection` | The first pair is the point light's position and direction (`emitter->Create(..., 1, 0x8c8c8c, &keyLightPosition, &keyLightDirection, ...)`) and the shadow's SetLight arguments; the second is set beside the shadow; the third is the key light moved 24 along x ([KRUSTYUI](KRUSTYUI.md#krustyuibuildgaragescene)). A local static's decorated name holds its name, so the six reorder within krustyui.obj's `.bss` (748 bytes before and after); every byte of code is the same. |

The macro renames leave every object IDENTICAL or COMDAT-ORDER: a macro's
name never reaches the object.

Left, because no use fixes a meaning:

- `field_0x` members: 179 names, of which 151 are only declared or stored
  (constructor zeroing, file reads into fields nothing reads). The 28 with
  another use are freed-only pointers (VfwDecompressor +0x00, +0x10, +0x14;
  MediaControl +0x4c; TrackGameMode +0x25e8, a CombinedDirectoryList made
  beside the track list and only deleted), arguments to a parameter the
  callee ignores (UIDialog +0x180, PlayControlSound's second argument),
  RacerStanding's two tie-breakers (CompareStandings reads them but the
  standings code never writes them), and file fields read and never used
  (cube faces, the scene material +0xb8, Griddraw +0x2b). Terrain +0xbe8
  changes behaviour only when it equals 1, and every shipped terrain has 3.
  Griddraw's +0xc9c and +0xca0 lie in the GridTerrain view.
- The `Unknown*` types, `UnknownVirtualSlotN` slots and the statics that
  earlier waves left, with the reasons recorded at
  [destructor slots](#destructor-slots-the-quadtree-head-and-the-font-cache-2026-11-28) and in the wave tables
  above; T7 found no new use for any of them.

## Vector folds

ROADMAP W6 T6 (2026-12-13). The local three-float vector types that had no
`//! codegen` row were scored as folds into Vec3 (Vec3.h, free operators in
Vec3Ops.h), each proved with objproof over every unit that sees it. The call
views (`*Call`, `Vec3AddAssignCall`, `BikeVec3ScaleAssign`) derive from Vec3
already and stand for out-of-line copies retail calls; they keep their tags.

| Type | Result | Evidence |
| --- | --- | --- |
| `VisibilityBoxVec` (VisibilityQuadTree.h) | folded | Constructor-free `x, y, z`; the clipper's methods take Vec3s. Seven units NAME-ONLY. The callers' casts stay: they convert Vector3s. |
| `LzwConstVec3`, `GridConstVec3`, `NetConstVec3`, `SphereConstVec3`, `EmitterConstVec3` | folded | Each unit's four vector constants, copy-initialised; Vec3's constructor gives the same temporary and copy. All five units IDENTICAL. |
| `ShadowMatrixIdentity` (ProjectedShadow.h) | folded | A declaration-only alias of IdentityMatrix (`0x004a1410`); ProjectedShadow calls IdentityMatrix, and the link alias goes. |
| `TerrainShadowVec` (TerrainShadow.cpp) | kept, `//! codegen` | Vec3 in its place, with or without Vec3Ops.h, reshapes TerrainShadow::IsShadowVisible, a near miss: 2749 to 2751 strict bytes, but 810 to 808 aligned instructions of 824. |
| `ShadowVec3` (ProjectedShadow.h), `ShadowConstVec3` | kept, `//! codegen` | Vec3 in their place changes D3DIMSoultreeShadow::IsShadowVisible (8 bytes), NeedsShadowRender (92) and Scene::ReadLight (35). |
| `ParticleVec3` (ParticleManager.h) | kept, `//! codegen` | Its operators are members and scale as `x * s`; with Vec3 and Vec3Ops.h (and a free LengthSquared) the exact Ticks of DustParticleEmitter, DirtChunkParticleEmitter, DirtSprayParticleEmitter and SparkParticleEmitter differ by 2, 16, 16 and 17 bytes. |
| `ShockVec3` (Suspension.h) | kept, `//! codegen` | Re-measured: Vec3 with a free LengthSquared changes InlineShock::SolveContact 6 bytes at +0x2cb; a member LengthSquared on Vec3 moves BikeRace::CreateRacers and AddCircuitRow (2026-11-30). |
| `CollisionVec3` (CollisionTypes.h) | kept, `//! codegen` | Member-wise operators and an out-of-line constructor ([measured](#collisionvec3-fold-measured-not-applied-2026-11-30)). |
| `Vector3` (MatrixUtil.h) | kept, `//! codegen` | Scored 2026-12-13. Its member scale's operand order does not matter (written `scale * x`: 108 units IDENTICAL, 8 COMDAT-ORDER). As `typedef Vec3 Vector3` with Vec3Ops.h, SoultreeObject's paired Vector3 spellings of LocalToWorldPoint and SetPositionVec3 removed, and the 24 file-local operators that repeat Vec3Ops.h's (or Vec3's member `*=`) deleted, 127 of 135 units compile and three functions change: VehicleCamera::LookAtTargetPoint (4 bytes at +0x221, from the typedef alone), D3DIMSoultreeObject::DrawCurrentLod (22 bytes at +0x1b95) and VisualCue::Tick (2800 to 2832 bytes). Eight units still define operators of their own that differ in form (SceneManager's named temporary, Track's MakeVec3, LightEmitter's out-of-line negation, wrecker's `/`, CarProcedural's `+`) or clash with Vec3's member `-=` (FollowCam, RaceStatus, bikerace), and D3DIMPositionValue.cpp's SetPositionVec3 would become a second definition of soultree.cpp's. |

## Matrix folds

ROADMAP W6 T6 (2026-12-13). Seven local 4x4 matrix types were scored as folds
into Matrix4 (Matrix4.h), one at a time, each proved with objproof over every
unit that sees it.

| Type | Result | Evidence |
| --- | --- | --- |
| `D3DIMShadowMatrix4` (D3DIMSoultreeShadow.cpp) | folded | Matrix4's own definition copied into the unit; IDENTICAL. |
| `SoultreeD3DMatrix` (D3DIMSoulTree.cpp) | folded | D3DMATRIX element names over `m[4][4]`; IDENTICAL. |
| `VisibilityMatrix` (VisibilityQuadTree.h) | folded | `m[4][4]`; every caller cast a camera's Matrix4 to it. Six units NAME-ONLY (the clipper's four methods rekeyed). |
| `ShadowMatrix` (ProjectedShadow.h) | folded | `m[4][4]`; the shadow code cast camera and model Matrix4s to it. ProjectedShadow and TerrainShadow NAME-ONLY. |
| `TreeMatrix4` (BoundingBoxTreeBuild.h) | folded | D3DMATRIX element names; CollisionObject cast its hull frames to it. BoundingBoxTreeBuild NAME-ONLY, CollisionObject COMDAT-ORDER. |
| `TerrainMatrix` (Terrain.h) | kept, `//! codegen` | Alone it folds (24 units IDENTICAL or COMDAT-ORDER). With ShadowMatrix folded as well, the two headers' lost declarations move BikeRace::CreateRacers 6 bytes at +0x21a; either fold alone leaves it IDENTICAL. ShadowMatrix (31 uses) went in, TerrainMatrix (2) stayed. |
| `CollisionMatrix4` (CollisionTypes.h) | kept, `//! codegen` | A `float m[16]` with no constructor. Matrix4's empty constructor makes Tire::UpdateSuspensionProbe's local `frame` cost 8 bytes (2566 to 2558 of 4258); adding the same constructor to CollisionMatrix4 alone gives the same 2558, so the constructor is the cause. |

## Remaining views (W6 T4)

ROADMAP W6 T4 (2026-12-13). Every view that had no `//! codegen` row was
tried as a retirement into the class it stands for and proved with objproof
over every unit that sees it; the set that landed (ShadowSettings,
TireVehicle, SceneTextureRecord) leaves 106 units IDENTICAL, NAME-ONLY (Bike,
KrustyBike, SceneManager, Tire) or COMDAT-ORDER (SoulTreePhysics, bikerace,
krustyui). The views that stay carry a tag that links here.

| View | Result | Evidence |
| --- | --- | --- |
| `ShadowSettings` (ProjectedShadow.h) | retired | Its slot 22 is Game's `GetRegistryFlag`; ProjectedShadow calls `LpGame->GetRegistryFlag(name, 0)`. The 22 filler slots go with it. |
| `TireVehicle` (Tire.h) | retired | Vehicle passes itself to `Tire::UpdateDriveShare(Vehicle*)`, which reads Vehicle's `crashState`, `savedForward.y`, `savedCosPitch`, `invMass` and `acceleration` (one `(const CollisionVec3&)` cast for TireLength). Slot 47 is `GetDriveShareScale(Tire* wheel)`: Tire passes `this` (`0x00513f90`); Bike's override ignores it and pops 4 bytes, so `float` was a guess. Two symbols rekeyed. |
| `SceneTextureRecord` (SceneManager.h) | retired | CountTexture `0x004f00e0` takes the SoultreeMaterial both callers already hold and reads its `textureName` (+0x2c). One symbol rekeyed. |
| `GravityBody` (SelectiveGravityModel.h) | kept | With the three above, PhysicsBody in its place changes Scene::ReadLight (35 bytes at +0x598); alone it moves BikeRace::CreateRacers. Its filler slots 27-36 take PhysicsBody's names. |
| `BikeBodyObj` (Bike.cpp) | kept | A PhysicsRigidBody (ConstraintMethodCollisionModel +0xc4; every offset matches VC6's layout: `velocity` +0x154, `invInertia` +0x1d0, `centerOfMass` +0x228, `dPosition[0]` +0x23c). The real class's by-value `GetWorldAngularVelocity` reshapes Bike::ApplyCollisionEvent (935 bytes from +0x2; 919 through the existing temporary). Its 43 filler slots take PhysicsRigidBody's names. |
| `Grid1Terrain` (Grid1.h) | kept | Terrain in its place needs `nodeTextureFormat` (+0xc24, inside `surfaceDesc`) named in TerrainSurfaceDesc, which changes BikeAI's QuerySegmentObstacles (3850 bytes from +0x64b), and GameObject's `renderContext` is protected. |
| `GridTerrain` (Griddraw.h) | kept | Terrain declares the same offsets with other types: +0xc34 a byte here, an int `hasLightManager` there; +0xc40 `LightManager*` against `int`; +0xc8c `Camera*` against `int`; +0xc9c/+0xca0 floats against the unsigned unlit colours; +0x2c the GroundFogableObject base against a `GroundFog*`. |
| `TerrainSurfaceBase`, `TerrainSurface` (Terrain.h) | kept | TextureMap in their place (Terrain.h forward-declares it) moves BikeRace::CreateRacers 6 bytes at +0x21a. |
| `TerrainShadowCaster` (TerrainShadow.cpp) | kept | Terrain::CastSegment takes Vec3s; the caster's are TerrainShadowVecs, which do not fold ([Vector folds](#vector-folds)). |
| `ShockNode` (Suspension.h) | kept | Its calls take ShockVec3s, which do not fold. |
| `TreeModelSource` (BoundingBoxTreeBuild.h) | kept | Its LODs are the builder's TreeModelLod and TreeModelMesh records, whose vertices are TreeVec3s (tagged); D3DIMSoultreeObject's are SoultreeLod and SoultreeSurface. |
| `VehicleWheel`, `VehicleContactPoint` (Vehicle.h), `BikeQuadTreeHead`, `BikeTireObject` (Bike.cpp) | kept | Tire's vectors are CollisionVec3s ([VehicleWheel engine and wheelCenter](#vehiclewheel-engine-and-wheelcenter-2026-12-01)); the other three are VehicleWheel's parts or its upcast. |
| `VehicleContact` (Vehicle.h), `SoultreeContact` (SoultreePhysicsContact.h) | kept | CollisionPoint's vectors are CollisionVec3s (19 in CollisionPoint.h); these views read them as Vec3s. |
| `TrackGameViewOwner` (TrackGame.h) | kept | One view of BaseQuarryEvent, NationalRace and the Baja/Enduro event; dropping declarations from TrackGame.h reorders CreateRacers ([TRACKGAME.md](TRACKGAME.md#header-shapes)). |
| `RaceGateEvent` (RaceGateEvent.h) | kept, `retail-quirk` | It views the Baja and Enduro event: gateCount +0xac lies past BaseQuarryEvent's end, and retail has no other BaseQuarryEvent class than NationalRace. `bajaEnduroEvent` is only ever cleared (trkgame.cpp, EventManager.cpp), so the code that reads it does not run. |
| `VehicleImpactSink` (Vehicle.h) | kept | It stands for DustParticleEmitter and SparkParticleEmitter, whose position setters it declares side by side. |
| `HitOwner` (Vehicle.cpp) | kept | No class: its slots 38 and 52 take (int) and (int, CollisionObject*), unlike Vehicle's. |

## Collision owner types

ROADMAP W6 T5 (2026-12-13). `CollisionObject::ownerType` names the owner's
kind; the source now spells its values as the enumerators of
`CollisionOwnerType` (CollisionOwnerType.h). The values are decimal series
(100-106, 1000-1002, 10001), so the enum gives them in decimal. Every object
the change reaches is IDENTICAL, except VisibilityQuadTree.cpp and
bikerace.cpp, which are COMDAT-ORDER. bikerace.cpp keeps its two `0x6a`
literals ([COLLISIONOBJECT.md](COLLISIONOBJECT.md#owner-types)).

| Value | Name | Tier | Evidence |
| --- | --- | --- | --- |
| 100 | `kOwnerBike` | 2 | KrustyBike's Load stores it in both its collision objects; the hit callbacks treat the other party as a bike. |
| 101 | `kOwnerWrecker` | 2 | Bike's wrecker setup stores it (`0x004094f6`); the bikes ignore it while spawn-protected and the tire callback reads the wrecker's velocity. |
| 102 | `kOwnerUnknown102` | 3 | Nothing in retail sets it. Every switch handles it with 106 (Bike, Vehicle and SoultreePhysicsBaseObject contacts, the spawn-protection tests). |
| 103 | `kOwnerGround` | 2 | No object carries it: Vehicle and SoultreePhysicsBaseObject's frame steps pass it to ApplyStaticContactImpulse for the merged ground contacts, and the impulse code skips the world spin refresh and KrustyBike's sound for it. |
| 104 | `kOwnerPhysicsBody` | 2 | QuarryStuntEvent calls SetOwner(physicsObject, 104) on its casters; the physics hit callback answers only that kind. |
| 105 | `kOwnerCar` | 2 | QuarryStuntEvent calls SetOwner(car, 105) on the car's body collider; Bike and Vehicle read the car's path velocity for it. |
| 106 | `kOwnerCourseObject` | 2 | BikeRace's Create passes it to ArcadeObject::BuildCollision for its arches and boxes (`0x0041881c`, `0x00418d15`). |
| 1000 | `kOwnerVegetation` | 2 | EcoSystem stores it in every vegetation collision object (`0x00457ff3`); spheres and capsules keep it. A bike does not crash on it. |
| 1001 | `kOwnerVegetationHull` | 2 | EcoSystem overwrites 1000 with it for the mesh and cylinder hulls (`0x00458017`, `0x004580e4`, `0x004581f8`). |
| 1002 | `kOwnerConstraintModel` | 3 | Nothing in retail sets it. ConstraintContactCallback treats the other object as a ConstraintMethodCollisionModel and takes its body. |
| 10001 | `kOwnerCharacter` | 2 | CollisionCharacter calls SetOwner(this, 10001). |

## Pixel formats

ROADMAP W6 T5 (2026-12-13). The texture code names a pixel format by its
channel layout written as a decimal number, and most of the source already
spelled it that way (`loaded == 555 || loaded == 565 || loaded == 888 ||
loaded == 1555`, `format == 4444 || format == 8888`). The 57 sites that wrote
the same values in hex now use the decimal spelling; every object is IDENTICAL
or COMDAT-ORDER.

| Hex | Decimal | Layout | Tier | Evidence |
| --- | --- | --- | --- | --- |
| `0x22b` | 555 | RGB 5:5:5, 16-bit | 2 | 16-bit TGA and BMP sources (Texmap.cpp, cursor.cpp, gameui.cpp); GUIManager's 555 mask `0x7bde` |
| `0x235` | 565 | RGB 5:6:5, 16-bit | 2 | gameui.cpp's texture test beside 555; PCRenderTarget treats 555 and 565 as the 16-bit surfaces |
| `0x378` | 888 | RGB 8:8:8, 24-bit | 2 | 24-bit TGA sources (Texmap.cpp, PCVideoCard.cpp); RenderInterfaces.h's 24-bit RGB rows |
| `0x613` | 1555 | ARGB 1:5:5:5 | 2 | ColorBlend's BlendFontTexel1555 path; the shadows' stippled-alpha format |
| `0x115c` | 4444 | ARGB 4:4:4:4 | 2 | ColorBlend's BlendFontTexel4444 path; Game's `textureAlphaFormat`, the alpha texture format |
| `0x22b8` | 8888 | ARGB 8:8:8:8, 32-bit | 2 | 32-bit TGA sources; IsFormat4444Or8888 |

The values stay plain numbers. An enum was not tried: each enumerator is a
declaration in every unit that includes its header, and bikerace.cpp's
BikeRace::CreateRacers moved with every such header change tried in W6 T4
(the owner types above needed a header of their own for the same reason).
The emulator cases in `tools/emu_cases` and the test fixtures keep the hex
values they feed the code.

## Unnamed virtual slots

2026-12-19. `tools/slot_callers.py N` lists every retail `call [reg + 4*N]`
with the bound function around it. A call through the offset only shows that
some class with a slot there is called, so a slot is named from its callers
only when the call site's object type is known.

- Vehicle slots 78 and 79 (`0x00492220`, `0x00492270`): button 3 or 4 of
  input device 2 (unless the hat is pressed), else `DIK_S` or `DIK_X`. Vehicle,
  Bike and KrustyBike share both bodies, and no retail code calls through
  offset `0x138` or `0x13c` (the loads at those offsets are field reads, such
  as the vector copy at `0x00414d9b`). Nothing fixes their meaning, so they
  keep their placeholder names.
- BaseQuarryEvent 28 and 34, PhysicsBody 31 and 32, UIDialog 30 and
  ConstraintMethodCollisionModel 2: retail calls through those offsets from
  many unrelated classes (14 to 51 sites each), and none of the sites seen so
  far is typed as one of these classes. They keep their names.

## Names from retail accesses (2026-12-19)

`tools/name_evidence.py` ([EVIDENCE](EVIDENCE.md#generated-evidence)) lists
every retail instruction that reads, writes or takes the address of a global
or a member, in all 4,656 functions of `.text`, not only the bound ones. It
was run over the 57 `Unknown` data symbols the bindings name and over the 318
(class, member) pairs of the 184 distinct `field_0x` names in the VC6 layout
(`tools/layout_report.py`, rebuilt for this pass). A name was given only where
the accesses fix one meaning. Every function cited below is an exact match
(strict census score 1.0), so its source reads as retail does.

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| Rectangle2DState.cpp (.bss 0x0057972c) | `g_UnknownGlobal57972c` | `g_rectX1Index` | 2 | Zero-initialised. Its only access in retail is FontTexture::Load's load at 0x00467547 (`0x004673d0`), which indexes the four rectangle floats a font cell file holds and passes the float as Rectangle2D's x1 (the constructor, `0x004e8ad0`, called at 0x0046755b). No store, no other reference. |
| Rectangle2DState.cpp (.data 0x00568468) | `g_UnknownGlobal568468` | `g_rectY1Index` | 2 | Holds 1; the same function's only load (0x00467540) gives the y1 argument. |
| Rectangle2DState.cpp (.data 0x0056846c) | `g_UnknownGlobal56846c` | `g_rectX2Index` | 2 | Holds 2; the load at 0x00467532 gives x2. |
| Rectangle2DState.cpp (.data 0x00568470) | `g_UnknownGlobal568470` | `g_rectY2Index` | 2 | Holds 3; the load at 0x0046752c, the first pushed, gives y2. |
| SelectGamePicProcs.cpp (.data 0x00573c0c) | `s_UnknownStatic573c0c` | `s_settingsSendCounter` | 2 | Holds 2. MultiPlayerDlg::SendSettings (`0x004f2b90`) increments it (0x004f2c89) and sends `kNetLobbySettings` only when it reaches 2, then clears it (0x004f2ea0, after NetworkInterface::Send). MultiPlayerDlg::HandleEvent (`0x004f4520`) sets it to 2 as it resets the network race (0x004f486d), so the next call sends. Nothing else touches it. |
| PCInputDeviceType.cpp (.bss 0x00689958) | `s_UnknownEffectCount` | `s_effectCount` | 2 | PCJoystickDevice::EnumEffects (`0x004c4190`, "JoystickDevice::EnumEffects ('%s')") clears it before IDirectInputDevice7A::EnumEffects and returns it through `count`; EnumEffectsCallback (`0x004c4260`) stores each effect at that index, increments it and stops at 32. |
| overlay.cpp (.bss 0x00689110) | `g_UnknownOverlayTexture689110` | `s_sharedOverlayTexture` | 2 | Overlay::Attach (`0x004b5f50`) creates it once as a 256x256 PCTextureMap, clears it and stores it in `sharedTexture`; later overlays take it with AddRef. ~Overlay (`0x004b5ec0`) clears it when the last Release returns 0. A file static (no external symbol), so `s_`. |

PCInputDeviceType.obj, overlay.obj and Rectangle2DState.obj each hold one
`.bss` symbol, so the renames cannot reorder it: objproof finds the five
objects NAME-ONLY and every other object IDENTICAL. The bindings were rekeyed
and `tests/test_graphics_state.py` names the new symbols.

### Fixed by retail but kept: `.bss` order

These statics have a role the accesses fix, but each object holds other
`.bss` symbols. VC6 places an object's `.bss` symbols in an order that
depends on their names but is not alphabetical: every object with the
Math3D.h set lays out `kVec3Zero`, `kVec3ZAxis`, `kVec3XAxis`, `kVec3YAxis`
in that order, and AuralScape puts ListenerPositions before
ListenerDistances. The order is a walk over the compiler's symbol table by
a hash of the identifier, measured in
[DATA_ORDER](compiler/DATA_ORDER.md) (`tools/data_order.py`). The
renames were applied, made AuralScape, EcoSystem, TrackOverlay and bikerace
BSS-ORDER in objproof, and were reverted; choosing names for the order they
hash to would be naming for the compiler, not from evidence ([the 2026-11-29 note](#kept-placeholders)). The roles stay in
the declarations' comments:

| Static | Role | Accesses |
| --- | --- | --- |
| `s_UnknownListenerPositions5776f8` (AuralScape.cpp) | each listener's position (its distance is now `s_listenerDistances`, [below](#placeholder-globals-rechecked-2026-12-19)) | PickEmittersToPlay only |
| `s_UnknownEmitterCount577734` (AuralScape.cpp) | the next SoundEmitter serial number | the SoundEmitter constructor's `serialNumber = s++` |
| `s_UnknownStatic578e8c` (bikerace.cpp) | the replay recorder's last tick time | BikeRace::RecordFrame (`0x00421d50`) only: 4 stores, 7 reads |
| `g_UnknownGlobal59aefc`, `59af00`, `59af0c`, `59af10`, `59af14` (EcoSystem.cpp) | textures preloaded; the view matrix; geometry blocks alive; textures preloaded (count); the active detail table | as the comments say; `59af10` is also read by BaseQuarryEvent::LoadEventObjects |
| `s_UnknownGlobal68a448` (TrackOverlay.cpp) | the speedometer value held while airborne | InstrumentOverlay::Render3D (`0x00518940`, unbound) only |

### Left, with the reason

- `g_UnknownGlobal59ae88` (dlgprocs), `g_UnknownGlobal689e04`
  (SelectGamePicProcs), `s_UnknownGlobal57ee98` and the `s_UnknownVector*`
  statics other than TrackOverlay's `68a410` and TypeRegistry's `68a480`:
  only stored (the vectors by their initialisers).
- `s_UnknownGlobal57ee94` (cubedraw): read and freed by ~DrawableCube only;
  nothing allocates it. `s_UnknownFile65b4ac` (Game): the constructor stores
  NULL and the destructor closes it if set; nothing opens it.
- `s_UnknownGlobal68a440`, `s_UnknownGlobal68a444` (TrackOverlay): read
  as flags, never set ([rechecked](#placeholder-globals-rechecked-2026-12-19);
  NetThread's flag is now `s_filterDuplicates`).
- `UnknownZoneLobbyGuid0`..`3`, `UnknownZoneScoreGuid`: no code or data
  reference, and the VC6 headers do not hold their values. `GUID_Unknown` is
  DirectInput's own name.
- `UnknownKrustyUIVector`, `UnknownSoultreeStaticVector` and
  `UnknownFilterKeys` are the types of named `.bss` statics. A static's
  decorated name spells its type, so a type rename changes the names VC6's
  `.bss` order depends on, as a static's rename does (not tried here). `g_FilterKeys` is only cleared and given
  its size, 24, by the PCGame constructor (0x004bfbd9, 0x004bfbe5); nothing
  passes it to SystemParametersInfo.
- `kOwnerUnknown102`, the `UnknownVirtualSlotN` slots and the `Unknown*`
  view types are not data; the reasons earlier waves recorded stand.
- Members: of the 318 pairs, 159 have no access through a typed register,
  112 are only written, 15 share their storage with named members (union
  arms and bitfields) and are read, and 32 have a read or an address use.
  Those 32 are the cases [W6 T7](#placeholder-pass-w6-t7) and the
  [2026-11-29 pass](#kept-placeholders) already explain (freed-only
  pointers, a function pointer and a profile field nothing reads, a camera
  file's last value per record, a SoundGroup pointer only cleared, an unused
  TextureMapList, constructor-only vectors and an identity matrix copied in
  with `rep movsd`, the views' blobs), so none is renamed. ParticleManager's
  `field_0x34` hit is `particles[i - 1]` (`[ecx + eax*4 + 0x3c]`): an indexed
  access only overlaps the pad. The union arms stay by policy
  ([Wave 20](#wave-20-comparators-race-result-records-lobby-messages-and-read-backed-fields)).
  Of the bitfields, VideoCard's `field_0x70_bit1` and `_bits` have no
  access that touches their bits; SoundEmitter's `field_0x1a0_bit2` is set by
  Create when the emitter is not 3D, has flag 4 or is 2D, and its readers
  (CompareWaitingEmitters, the waiting count) compare it with the free 3D
  buffers, so no single reading fits both and it stays.
- Coverage: 31 of the 90 classes with a silent member are never reached
  through a typed register (SDK structures on the stack, network and replay
  records passed as `void*`, the views), so for them "no access" means the
  tool cannot see one, not that retail has none; `--any-base` lists
  candidate accesses by offset for such a class.

`Terrain::SetField0xbec` (`0x00507930`) is `SetDrawDistance` (tier 2, from
its body): it clamps its argument at 0, stores it in `drawDistance` and sets
`drawDistanceDirty` when the value changes; SelectQuality passes it the
quality table's `drawDistanceSetting`. objproof NAME-ONLY.

DrawableGridNode's `WalkSlot4FromRoot`, `WalkSlot4Quadrants` and
`WalkSlot4Block` (`0x00481170`, `0x00481180`, `0x00481300`) were named after
the slot they call. They are the terrain's texture-request pass, which
Terrain::PrepareGeometry runs after the visibility walk: the quadrant walk
calls RequestTextureSize(-1) for a node with geometry, and the block walk asks
for each 4-cell block's texture size when TestBlockFrustum accepts it. They
are now `RequestTexturesFromRoot`, `RequestQuadrantTextures` and
`RequestBlockTextures` (tier 2, from their bodies). objproof: 35 units
IDENTICAL, Griddraw and Terrain NAME-ONLY.

## Records nothing types, and write-only values (2026-12-19)

The [previous pass](#names-from-retail-accesses-2026-12-19) left two groups:
the 31 classes whose silent members no typed register reaches (SDK
structures on the stack, records passed as `void*`, views), and the members
retail only writes. `tools/name_evidence.py` now reaches more of them
([EVIDENCE](EVIDENCE.md#generated-evidence)). A register loaded from a
parameter's stack slot takes the class the function's decorated name
declares (`param`). An element of a `Class**` member or parameter is a
`Class*`. A write reports where its value comes from, and a value pushed
before a call reports which argument of which callee it is. VC6's
`((new ^ old) & mask) ^ old` byte merge narrows a bitfield access to its mask,
and `--within` limits `--any-base` to the functions that handle a record.
The signature parser was checked against retail: for 2,538 bound
`__stdcall`/`__thiscall` functions (of 2,555 with a complete list) the
argument bytes it gives equal the `ret N`. The 17 that differ are virtual-base constructors, whose hidden flag
argument comes after the declared ones, and destructors whose recovered
extent runs into the next function.

With that, 13 of the 31 classes are reached: CollisionHullBody,
CollisionHullShape, DDSurfaceDesc2, DIDeviceObjectInstance, GravityBody,
MorphBastardChannel, RaceGateEvent, ShockCarrier, SoultreeContact,
TagBallState, TrackListItem, TrackRecordRow and TreeBuildTriangle. Their
placeholders stay silent except SoultreeContact's `field_0x08` and
`field_0x9c` and TrackRecordRow's `field_0x04`. For the 18 classes still not
reached, the functions that receive each record were read by hand.

Examined: 165 members. These are the 45 placeholders of the 31 classes and
the 122 members that retail only writes, counted with the new typing, which
reaches members it did not reach before. SoultreeContact `field_0x9c` and
TrackRecordRow `field_0x04` are in both groups.
Renamed: 1. Fixed by retail but kept for the COMDAT order: 3. Left: 161.

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| SoultreeContact (SoultreePhysicsContact.h) | `char field_0x9c[4]` | `float penetrationThreshold` | 2 | VehAddContact (`0x0043a570`, the same code as AddExistingCollisionPoint) stores its third argument, Vehicle::AddWheel's `contactThreshold`, at +0x9c (0x0043a5cc). It stores that argument minus 999 at +0x98, `penetration` (0x0043a59d, 0x0043a5b8). CollisionPoint, the class this view describes, declares +0x9c `penetrationThreshold`. |

objproof: SoulTreePhysics, SoultreeDrag, SoultreePhysicsMethods, KrustyBike
and the other affected units IDENTICAL (12 units).

### Fixed by retail but kept: the COMDAT order

Each rename below gave the right name and changed no code. It did change the
order in which VC6 emits COMDATs in an object whose include closure reaches
the header. So these placeholders stay, as the earlier
[RacerStateMessage case](#held-back-racerstatemessage-field_0x50) did, and
choosing a name that keeps the order would be naming for the compiler.
[COMDAT_ORDER](compiler/COMDAT_ORDER.md#the-three-kept-placeholders) gives
the mechanism. The order is keyed by the addresses of class records in the
compiler's memory, so any change before a class can move it, and so can the
build's paths. It explains each move and says nothing about the original
names.

| Member | Role | Evidence | What moved |
| --- | --- | --- | --- |
| RecorderRecordHeader (Recorder.h) `field_0x04` | the replay tick number (`tickCount`) | BikeRace::Tick queues the type -1 record as `QueueRecord(-1, 0, &recordTickTime, 0xc)` (0x0041d548..0x0041d54e): recordTickTime, recordTickCount and recordTickRecordCount (+0x1ac..+0x1b4). It increments recordTickCount just before (0x0041d533). VCRInterface::Tick reads the header only after `recordType == -1` (0x004e812a), taking +0 (0x004e814f) and +8 (0x004e816d). | bikerace.cpp: the RTTI COMDATs of VCRInterface, KrustyVCR, DemoDlg and VCRDlg, the swap that put DemoDlg before VCRDlg in the linked exe |
| GameObject `field_0x24` | a TypeRegistry type id (`typeId`) | The GameObject constructor stores 0xff (0x00468cef). The SoultreeObject constructor stores the result of `FindTypeId("SoultreeObject")` (call 0x004fb3da), the value it also stores in QuadTreeObject's `objectTypeId` (0x004fb3e3, 0x004fb3e6). Nothing reads it. | bikerace.cpp, dlgprocs.cpp and krustyui.cpp: their dialog RTTI COMDATs |

Recorder.h carries the role in a comment with a `//! codegen:` tag.

SoultreeContact `field_0x08` is now `localPosition` (tier 2, still
`char[12]`): VehAddContact copies `kCollisionPointZero` (0x005797f0..f8)
into +0x08..+0x10 (0x0043a5a6..0x0043a5be), as AddExistingCollisionPoint
resets CollisionPoint's `localPosition`. Its earlier COMDAT-ORDER verdict
did not hold on the current tree: re-measured at four root lengths no pair
crosses ([COMDAT_ORDER](compiler/COMDAT_ORDER.md#the-three-kept-placeholders)),
and objproof gives the 39 units that include the header IDENTICAL
(2026-12-19).

### Left, with the reason

- No access even with the new typing, so the pads stay as they are:
  CollisionHullBody `field_0x194`, CollisionHullShape `field_0x08`/`field_0x88`,
  CollisionModelShapeData `field_0x0c`, GravityBody `field_0x2c`,
  MorphBastardChannel `field_0x5c` (only the loader's -1), RaceGateEvent
  `field_0x000`/`field_0x0b8`, ShockCarrier `field_0x00`, TagBallState
  `field_0x38`, TreeBuildTriangle `field_0x24` (DebugMalloc'd and never
  written), SoultreeContact `field_0x50`, `field_0x84` and `field_0xb8`
  (CollisionPoint's `field_0xb8` is itself only set to 1.0).
- Read but never written: RacerStanding `field_0x04`/`field_0x08`. These are
  CompareStandings' tie-breakers, and EndRace's `standings[11]` never fills
  them. KbBikeMessage/RacerStateMessage +0x24 is not stored by the send code
  (KrustyBike.cpp's message fill), so the wire carries stack bytes.
- Only a constant is stored: TrackRecordRow `field_0x04` (0, 0x0052027f),
  MorphBastardChannel `field_0x5c` (-1) and most of the 122 write-only members.
  A constructor's 0, 1.0 or small integer does not fix a role.
  Examples: Terrain `field_0xc94`/`field_0xc98` (5, 6),
  TrackGameSoundOptions `field_0x0c`/`field_0x24` (1, 100), DebugSocket
  `field_0x08` (1000), EngineGearbox `field_0x80` (3000.0) and
  `field_0x14c` (10000.0 or rpmHigh).
- The value comes from somewhere that is not decoded:
  - Tire `field_0x298`: Bike's loader passes `kind5[i]`, {0, 1} for the
    front and rear wheel. `driven[i]` holds the same values, so the role is
    not fixed.
  - EngineGearbox `field_0x1d8`: the constructor's `arg6`, Vehicle's
    `gearArg` passed on as its bits.
  - PhysicsBody `field_0x180`: virtual slot 31 (`0x004cc0a0`, unbound) sets
    it from its argument, and retail has no direct caller.
  - CarProcedural `field_0x178`..`field_0x180`: Create's arguments, and the
    only caller passes 0.
- SDK structures: the DDBLTFX, DDSURFACEDESC(2), DIDEVCAPS and
  DIDEVICEOBJECTINSTANCEA pads would need declaration splits, which the
  [2026-11-28 recheck](#sdk-pads-and-write-only-leftovers-rechecked-2026-11-28)
  tried and reverted.
- View pads that cover several members of the class they view, which would
  need declaration splits: RaceGateObject, RaceGateMarker, RacerDeltaMessage,
  SoultreeAttachTarget, SoultreeAttachedObject, CarProceduralBody,
  CollisionSourceNode, TreeModelVertex, VisibilityClipPoint and
  VisibilityVertex. RaceGateMarker `field_0x44` is the one scalar.
  SelectLapGates sets it to 1 on the old lap gates and 0 on the new ones.
  Its reader would be in the marker object's own class, which is not
  identified.
- `--any-base --within` was run for each class over the units that name it.
  For most classes the hits at a pad's offsets go through other records:
  vtable calls, indexed arrays and other dialogs' members. Three are leads
  for a split pass, because a split would be needed to name them:
  - VisibilityClipPoint `field_0x10`: one function reads +0x10..+0x1c as four
    floats and multiplies them, as for a plane.
  - TreeModelVertex `field_0x0c`: the tree loader reads +0x0c..+0x18 with
    FileStream::Read and passes +0x1c to ReadTriangleNode.
  - VisibilityVertex `field_0x0c`: dword reads at +0x0c..+0x14 in 24
    functions.

Gates: tools/sentinels.py 7/7 unchanged, tools/audit_bindings.py 14,490
bindings and 0 findings on the linked build, tools/static_check.py and
tools/doc_lint.py pass.

## Placeholder globals rechecked (2026-12-19)

`tools/name_evidence.py` with its value and argument reports (`value`,
`passed`) was run again over every placeholder global, static and data type
left in `src/krusty2`, and `tools/slot_callers.py` over the unnamed slots.
Each name below was tried alone with `tools/objproof.py --infer-map`, and the
names of one object were also tried together.

Examined: 65. These are 42 data symbols (19 scalars and arrays, 16 constant
vectors, the 2 visibility and 5 BikeAI empty statics), 6 types of statics or
views, `UnknownZoneScoreGuid`, `kOwnerUnknown102`, the 9 `UnknownMethodN` of
ZoneScoreInterface and 6 virtual slots. Renamed: 2. Fixed by retail but kept
for the `.bss` order: 27. Left: 36.

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| AuralScape.cpp (.bss 0x0057772c) | `s_UnknownListenerDistances57772c` | `s_listenerDistances` | 2 | PickEmittersToPlay (`0x00403150`) is the only function that touches it. For each listener it stores `FastSqrt(dx * dx + dz * dz)`, the listener's distance to the emitter's `soundParameters.position` (pointer set at 0x004035b0). It then takes the nearest of them (0x00403630, 0x00403663). The positions come from AuralScapeListener::GetPosition, whose argument 0 is the array at 0x005776f8 (0x004035b5). |
| NetThread.cpp (.bss 0x006886e4) | `g_UnknownGlobal6886e4` | `s_filterDuplicates` | 2 | Its only access is in HandleReceivedMessage (`0x004afa90`). It is tested (0x004afb38) after IsSameMessage finds that the message repeats the last one. When it is set, `s_DuplicateToggle` flips and every other copy is dropped. Nothing writes it, so retail never drops a message. A file static (`_g_...`, no external symbol), so `s_`. |

objproof: AuralScape and NetThread NAME-ONLY, the only affected units. The
binding keys and `tools/emu_cases/net_handle_received_message.py` were
rekeyed.

### Fixed by retail but kept: `.bss` order (2026-12-19)

Each name below has a role that retail fixes. objproof found every one
BSS-ORDER, both alone and with the other names of its object, so they keep
their placeholders. A different name chosen to keep the order would be naming
for the compiler ([the earlier table](#fixed-by-retail-but-kept-bss-order)).
EcoSystem's `g_detailLevels` is reported as CHANGED: the move hides the rename
from `--infer-map`, and only `.bss` symbol values (`s_geometryRenderTicks`
100 to 96, `s_billboardsDrawn` 96 to 92) and the symbol name differ.

The measured rule ([DATA_ORDER](compiler/DATA_ORDER.md#the-kept-placeholders-2026-12-19))
accounts for all 27 moves. Checked against retail's order of the same
objects, most of these names conflict with a neighbour. A conflict means
the two names are not both original; a symbol at an object's end escapes
one only if it was a zero constant. `kVec3ZAxis` and `kVec3Zero` conflict in
every retail set; `kVec3XAxis` and `kVec3YAxis` fit. This is evidence about
the original names, not a reason to pick others.

| Static | Name the evidence gives | Tier | Evidence |
| --- | --- | --- | --- |
| `s_UnknownListenerPositions5776f8` (AuralScape) | `s_listenerPositions` | 2 | arg 0 of AuralScapeListener::GetPosition for each listener (0x004035b5); its x and z give `s_listenerDistances` |
| `s_UnknownEmitterCount577734` (AuralScape) | `s_nextEmitterSerial` | 2 | the SoundEmitter constructor (`0x004020e0`) copies it to `serialNumber` and stores it plus one (0x004021b0..0x004021bf); no other access |
| `s_UnknownStatic578e8c` (bikerace) | `s_lastTickTime` | 2 | BikeRace::RecordFrame (`0x00421d50`) stores the tick record's time (`[esi]`, 0x004220f9, 0x0042211d, 0x0042215b, 0x0042216f), compares it with the replay time (0x00422136) and stamps the racer and ball states with it times 1000 (0x0042225d and five more `__ftol`s) |
| `g_UnknownGlobal59aefc` (EcoSystem) | `s_texturesPreloaded` | 2 | PreloadEcosystem stores 1 at its end (0x0045c675) and ~EcoSystem 0 (0x0045745a). ~VegetationDefinition gives each texture its second Release only when it is set (0x00455e92, 0x00455eb5). |
| `g_UnknownGlobal59af00` (EcoSystem) | `s_viewMatrix` | 2 | EcoSystem::PrepareGeometry stores `&currentCamera->viewMatrix` (`add edx, 0xac`, 0x0045ab63); Vegetation::ComputeSortKey reads it (0x004566a4) |
| `g_UnknownGlobal59af0c` (EcoSystem) | `s_geometryBlockCount` | 2 | Vegetation::SetBillboard increments it when it DebugMallocs a `geometryBlock` and registers it with the AgeManager (0x00456b03), and decrements it when a block it had is dropped (0x00456a5d) |
| `g_UnknownGlobal59af10` (EcoSystem) | `g_preloadedTextureCount` | 2 | PreloadEcosystem clears it (0x0045c097) and adds one per TerrainLoadTexture (0x0045c435, 0x0045c5e3); BaseQuarryEvent::LoadEventObjects weighs it at 0x2aaaa bytes each (0x004de8cc) |
| `g_UnknownGlobal59af14` (EcoSystem) | `g_detailLevels` | 2 | EcoSystem::Create stores one of the two detail-level tables (0x0056a600 or 0x0056a740, 0x00459503/0x00459511); TestDistance, SetRenderStates and Render3D index it by `detailLevel` |
| `s_UnknownGlobal68a448` (TrackOverlay) | `s_airborneSpeed` | 2 | InstrumentOverlay::Render3D (`0x00518940`) only: the take-off speed, less 0.5 a frame and clamped at 0, shown while airborne (0x00518b5a..0x00518b83) |
| `s_UnknownGlobal68a440` (TrackOverlay) | `s_showEndTimer` | 2 | never written; when set, StatsOverlay's DrawViewModePanel and DrawRacePanel (0x0051a047, 0x0051a6b5) print the `"End Timer"` row with `"%s %s %d"` |
| `s_UnknownGlobal68a444` (TrackOverlay) | `g_showDriveForceScale` | 3 | never written; when set, ChatOverlay::DrawNameTag prints each racer's `driveForceScale` with `"%.3f"` (0x0051e542), and the chat render redraws all name tags (0x0051e272). The name says only the first effect. |
| `s_UnknownVector68a410`, `68a420`, `68a430`, `68a400` (TrackOverlay), `689bd0`, `689be0`, `689bf0`, `689bc0` (racesnd), `689ca8`, `689cb8`, `689cc8`, `689c98` (SceneManager), `68a460`, `68a470`, `68a480`, `68a450` (TypeRegistry) | `kVec3Zero`, `kVec3XAxis`, `kVec3YAxis`, `kVec3ZAxis` | 3 | Their initializers build (0,0,0), (1,0,0), (0,1,0) and (0,0,1) (TrackOverlay's at 0x0051dbb0 and 0x0051dbf0, for example). bikerace.cpp, EcoSystem.cpp and LightEmitter.cpp declare the same `Vector3` set under these names ([the vector constants](MECHANICS.md#the-vector-constants)). Each of the 16 alone was BSS-ORDER. |

### Left, with the reason (2026-12-19)

- Only a constant is stored, and nothing reads it:
  - `g_UnknownGlobal59ae88` (dlgprocs): 0 at 0x00451245 in
    LoadingDlg::HandleEvent, beside `g_LoadingTimerTicks = 0`.
  - `g_UnknownGlobal689e04` (SelectGamePicProcs): MultiPlayerDlg::HandleEvent
    stores 2, then 0 for a tag event (which also sets practice mode) or 2
    (0x004f48ae, 0x004f48ca, 0x004f48d8).
  - `s_UnknownGlobal57ee98` (cubedraw): 0, in ~DrawableCube.
- `s_UnknownGlobal57ee94` (cubedraw): ~DrawableCube frees and clears it, and
  nothing allocates it. `s_UnknownFile65b4ac` (Game): the constructor stores
  NULL (0x00467a05) and ~Game passes it to fclose (0x00468a16); nothing
  opens it.
- No access but their empty initializers: `s_BikeAIUnknownStatic_0`..`4`,
  `s_visibilityUnknownStatic0`/`1` and their type `UnknownVisibilityStatic`.
- `g_FilterKeys`, of type `UnknownFilterKeys`: its address is taken once,
  for the clear (0x004bfbd9), and its size is stored once (0x18,
  0x004bfbe5). No `passed` report shows it reaching an import.
- `UnknownLightEmitterTarget`: LightEmitter's `linkedTarget` is written only
  by the constructor (0x0049df2a) and read by SetColor and SetPosition.
- `UnknownKrustyUIVector`, `UnknownSoultreeStaticVector`,
  `UnknownEventPlayerMessage`, `UnknownZoneScoreGuid`, `kOwnerUnknown102`:
  no new access; the [reasons above](#left-with-the-reason) stand.
- ZoneScoreInterface `UnknownMethod5` and `7`..`14`: retail calls none of
  them, and the Zone SDK is not among the VC6 or DirectX headers.
- Virtual slots: every vptr load through a typed register (`Class+0x0` in
  name_evidence) was paired with the slot calls slot_callers lists within 40
  bytes after it. Only BaseQuarryEvent 28 has such a call:
  LoadEventObjects' own call (0x004dff1b), between appending the particle
  manager and AttachOverlays. Its body is the shared empty function
  `0x00464e90`, and NationalRace keeps it. Slot 34 (`0x004de580`), PhysicsBody 31 and 32
  (`0x004cc0a0`, `0x004cc0b0`), UIDialog 30 and
  ConstraintMethodCollisionModel 2 have no typed caller. No derived class
  overrides any of them.

Gates: tools/build_game.py links (193/193 units), tools/sentinels.py 7/7
unchanged, tools/audit_bindings.py 14,490 bindings and 0 findings,
tools/static_check.py, tools/doc_lint.py and tools/style_lint.py pass, and
the test modules for the touched files pass.

## Placeholder ledger pass, engine (2026-12-20)

This pass took the 206 [ledger](#placeholder-ledger) keys of the engine
files (render, terrain, grid, cube, particles, physics, vehicle, bike,
collision, camera, scene, ecosystem and textures). `tools/name_evidence.py`
was run over all 172 `field_0x` keys of those files (with `--any-base
--within` for Camera), and the retail bodies were read where the scan
loses the type (Cube::Reset's face loop, for example). `tools/data_order.py --names` predicted the `.bss`
place of each natural name for the statics. Renamed: 1. Left: 205, each
with its reason in the ledger and in the lists below.

### Engine rename (2026-12-20)

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| SoultreePhysicsBaseObject (SoultreePhysicsBaseObjectCore.h) | `Vec3 field_0xfc` | `riderInvInertia` | 2 | Bike::LoadBike (`0x004079c0`) stores 1 / (riderMass / 12 * (a^2 + b^2)) per axis from the rider's bounding box (0x00408e19, 0x00408e2d, 0x00408e43), the rider's share beside the body's `invInertia`, which it computes the same way from the bike's box. Nothing reads it. |

The [2026-11-28 recheck](#tried-and-reverted) found that this name moved
bikerace.cpp's RTTI COMDATs. On the current tree objproof gives all 31
units that include the header IDENTICAL, bikerace.cpp among them, at this
worktree's objproof roots of 116, 119 and 148 characters, and all 52 changed
units IDENTICAL at the main checkout's 54-character root, where COMDAT order
was measured to differ ([COMDAT_ORDER](compiler/COMDAT_ORDER.md#the-rule)).

### Engine statics fixed by the `.bss` order (2026-12-20)

The five EcoSystem statics and the four SceneManager vectors keep the
placeholders the [2026-12-19 table](#fixed-by-retail-but-kept-bss-order-2026-12-19)
gives a role. Each must keep its bucket between its neighbours in the
object's walk ([DATA_ORDER](compiler/DATA_ORDER.md#the-rule)). EcoSystem's
current walk puts `59aefc` (bucket 591) between `g_EcoSystem` (437) and
`59af0c` (644), `59af0c` before `kVec3XAxis` (689), `59af00` (881),
`59af10` (885) and `59af14` (889) between `s_prepareGeometryPeak` (767) and
`s_billboardsDrawn` (891). The names tried, with their buckets, all fall
outside:

- `g_UnknownGlobal59aefc`: `s_texturesPreloaded` 357, `s_ecoTexturesPreloaded` 933, `s_preloaded` 179.
- `g_UnknownGlobal59af00`: `s_viewMatrix` 59, `s_cameraViewMatrix` 305, `s_view` 426.
- `g_UnknownGlobal59af0c`: `s_geometryBlockCount` 1012, `s_geometryBlocksAlive` 1013, `s_liveGeometryBlocks` 75.
- `g_UnknownGlobal59af10`: `g_preloadedTextureCount` 564, `g_texturesPreloaded` 264, `g_ecoTexturesLoaded` 792.
- `g_UnknownGlobal59af14`: `g_detailLevels` 87, `g_ecoDetailLevels` 82, `g_detailLevelTable` 625.
- SceneManager's vectors walk as the x axis (`689cb8`, 593), the y axis
  (`689cc8`, 597), zero (`689ca8`, 605) and the z axis (`689c98`, 763).
  Each set of four names tried orders them differently: `kVec3Zero`,
  `kVec3XAxis`, `kVec3YAxis`, `kVec3ZAxis` give 40, 689, 953, 146;
  `s_zeroVector`, `s_xAxis`, `s_yAxis`, `s_zAxis` give 911, 902, 158, 406;
  `kZeroVector`, `kXAxis`, `kYAxis`, `kZAxis` give 887, 531, 795, 48.
- `UnknownSoultreeStaticVector`, the type of DrawCurrentLod's three local
  statics, is spelt in their decorated names, which are what the walk
  hashes. `viewPosition`, `viewDirection` and `eye` sit at 314, 491 and 657,
  between the `$S1` guard (272) and `kVec3XAxis` (689). `SoultreeStaticVector`
  gives 742, 473, 948 and `StaticVector3` 321, 610, 972, so both move them.
  Beyond that, the type only adds an empty destructor to Vector3
  ([D3DIMSOULTREE](D3DIMSOULTREE.md#unknownsoultreestaticvector)).

### Engine members only written (2026-12-20)

Each is stored and never read. The value is a constant, a cleared state or
an argument nothing else uses, so it does not fix a role
([2026-12-19](#left-with-the-reason-1)).

- Constructor stores of 0 unless given:
  - ArcadeObject `field_0x6c` (0x00401290) and `field_0x8c` (0x00401296).
  - ArrowManager `field_0x414` (0x004019e3) and `field_0x418`, 1.0 (0x004019ed).
  - NullManager `field_0x414` (0x004b0173), SphereManager `field_0x414` (0x005049d3).
  - Camera `field_0x1e8`..`field_0x1fc` (0x0042e398..0x0042e470).
  - CarProcedural `field_0x58` (0x0042f3b1) and `field_0x68` (0x0042f3ba);
    `field_0x1b8` and `field_0x1e8` get a copy of `kVec3Zero` (0x0042f441, 0x0042f4f5).
  - ConstraintMethodCollisionModel `field_0xbc`, 0.9 (0x0043b92d).
  - D3DIMSoultreeShadow `field_0x3c` (0x00446861) and `field_0x40` (0x00446864).
  - DrawableCube `field_0x40` (0x0043d936).
  - EcoSystem `field_0x598`, 0xcd (0x004572d4).
  - LightManager `field_0x104`, `field_0x108`, `field_0x10c` (0x0049e3c0..0x0049e3cc).
  - MotionManager `field_0x08` (0x004a584c) and `field_0x0c` (0x004a584f).
  - MovingPart `field_0x48` (0x004a23c0).
  - ParameterBlock `field_0x004` (0x004b7136) and `field_0x114` (0x004b7181);
    `field_0x00c` and `field_0x534` also from Attach (0x004b77ca, 0x004b77c4);
    `field_0x010`, a 0x104-byte buffer, has only its first byte cleared (0x004b7187).
  - ParticleManager `field_0x1f90`, 1, also from Create (0x004ba3e6, 0x004ba660).
  - PhysicsBody `field_0x34`, from the PhysicsRigidBody constructor (0x004cc14d).
  - ProjectedShadow `field_0x50` (0x004da5ca).
  - SoultreeQuadTreeRenderer `field_0x40` (0x005044c9).
  - Terrain `field_0xbf8`, `field_0xc08`, `field_0xc0c` (0x005058ed, 0x0050590b, 0x00505911).
  - TextureMap `field_0x40` (0x0050a547), TextureMapManager `field_0x78` (0x00510c3d).
  - The particle emitters: `field_0x38` is 6.0 in DirtChunk and DirtSpray
    (0x004b8e26, 0x004b9350), 0 in Spark (0x004b9866) and 3.0 in Steam
    (0x004b9f79). `field_0x68` of Dust, DirtChunk and DirtSpray and Spark's
    `field_0x6c` are 0 in the constructor and set to 0 again by Tick while
    the emitter is inactive, or for Spark while no burst is pending
    (0x004b8ad8, 0x004b8f8d, 0x004b94ad, 0x004b99f9).
- Reset and load stores:
  - Bike `field_0x634` and `field_0x638`: ResetDynamicState stores 0 (0x0040768b, 0x00407691).
  - Bike `field_0x70c`: LoadBike stores 0.85 (0x00407b9a).
  - KrustyBike `field_0x1534` and `field_0x15e5`: ResetTrickState stores 0
    (0x0048d8ec, 0x0048d8fe). `field_0x794` and `field_0x798`:
    SnapshotRespawnPose stores 0 (0x0048df5c, 0x0048df62). `field_0x15cc`:
    Load stores 0 (0x00490a32). `field_0x810`: Load stores 1 for an AI bike
    and 0 otherwise (0x00490bbc, 0x00490deb), the same test that sets `aiTricksEnabled`.
  - QuadTree `field_0x860` and `field_0x868`: Reset stores 0 (0x004dc647, 0x004dc659).
  - GridVertexCache `field_0x2d54`: GetVertex stores the vertex count, 0
    then, when it starts a node (0x0047df22).
  - Terrain `field_0x94`: the constructor (0x0050588d) and PrepareGeometry
    (0x00507742) clear it with the frame counters; nothing increments it.
    Terrain `field_0xc94` and `field_0xc98`: Load stores 5 and 6 (0x00505bd2, 0x00505bda).
  - Cube::Reset (`0x0043d110`) is the only access to CubeFace `field_0x06`,
    `field_0xa8` (-1 in each of 16), `field_0xec`, `field_0xf0` and `field_0xf4`.
  - Tire `field_0x254` (the VehicleWheel constructor, 0x0051323e) and
    VehicleWheel `field_0x254` (ResetWheelContacts, 0x00525b14) get a copy
    of `kVec3Zero`.
  - CollisionPoint `field_0xb8`: AddCollisionPoint (0x0043a480) and the
    VehicleWheel constructor (0x005130c0) store 1.0.
  - SoultreePhysicsBaseObject `field_0x164`: InitializePhysics copies a 3x3
    identity into it (0x00500f98).
  - ManagedTextureGroup `field_0x64`: a TextureMapList that the constructor
    builds (0x0050bf10) and the destructor destroys (0x0050c458); nothing
    adds to it.
- Stores of a value nothing decodes:
  - CacheTexture `field_0x188`: 0 from the constructor (0x0050f7f1), 1 from
    CopyMipLevels when the display has no partial texture blits; the
    [2026-11-28 recheck](#write-only-or-unproven-left-as-placeholders) kept it.
  - CarProcedural `field_0x178`, `field_0x17c`, `field_0x180`: Create stores
    its last three float arguments (0x0042f9d9, 0x0042f9d3, 0x0042f9df), and
    the only caller passes 0.
  - EngineGearbox `field_0x74` (0, 0x004d2a0e), `field_0x80` (3000.0,
    0x004d2ee7), `field_0x14c` (rpmHigh, or 10000.0; 0x004d2a16, 0x004d2a29)
    and `field_0x1d8` (the constructor's `arg6`, 0x004d296f).
  - GR_BitString `field_0x0c`, `field_0x10`, `field_0x14`: the constructor
    stores the buffer, 0x80 and 0 (0x00423d7b, 0x00423d7e, 0x00423d82); see
    [Proposed and not kept](#proposed-and-not-kept).
  - MorphBastardChannel `field_0x5c`: only the loader's -1.
  - PhysicsBody `field_0x180` and `field_0x184`: the constructor (0x004cbd1f,
    0x004cbd50) and slots 31 and 32 (`0x004cc0a0`, `0x004cc0b0`) store them,
    and nothing calls those slots ([Unnamed virtual slots](#unnamed-virtual-slots)).
  - Tire `field_0x298`: the constructor stores its fifth argument
    (0x0051328a); Bike's loader passes 0 and 1 for the front and rear
    wheel, the values `driven[i]` also holds. The constructor parameters
    `field_0x298_` (Tire.h, Tire.cpp) and VehicleWheel's (Vehicle.h) carry
    the member's name.

### Engine members read from a file or passed on, never used (2026-12-20)

- Cube `field_0x12`: Reset stores 0xffff (0x0043d12b) and Load reads it
  from the cube header (0x0043d282). `field_0x20`, `field_0x2c`: Reset
  clears them, Load reads them (0x0043d2fc, 0x0043d313) and SetVectors
  copies its second and third arguments, which SkyCube, its only caller,
  passes as null. CubeFace `field_0x48` and `field_0x88`: Reset clears
  them and Load reads them when the header flags have bit 0 or bit 2
  (0x0043d360, 0x0043d332). No other function reads any of them.
- GridNode `field_0x2b`: ReadNode reads one byte of the node record into
  it (0x0047e8ef) and nothing reads it.
- FollowCamera `field_0x33c`: LoadCameraFile allocates one float per
  `CAMERA` record (0x0046521a) and `sscanf` fills it with the record's
  tenth number; nothing reads it.
- SoultreeMaterial `field_0xb8`: the constructor stores 1 (0x004ff077),
  ReadSaved reads it from a saved material (0x004ff520) and CopyFrom copies
  it (0x005001e1); nothing tests it.
- D3DIMSoultreeObject `field_0x2a8`: ClearScreenRects clears it
  (0x004444fa..0x0044450c) and CopySubtree copies it with `screenRect`;
  nothing reads a member of it ([D3DIMSOULTREE](D3DIMSOULTREE.md#field-names)).
  `field_0x260`: the constructor clears it (0x0043f23d) and PrepareGeometry
  passes its address as VisibilityClipper::TestBox's last argument, which
  TestBox never uses.
- Terrain `field_0xbe8`: Load reads it from the file header (0x00505d9f).
  Bike slot 100 (`0x0040a090`) and FollowCamera slots 43 and 44
  (`0x00464ee0`, `0x00464f70`) only compare it with 1, which picks two
  unrelated tunings, and every shipped terrain stores 3
  ([wave 31](#left-for-wave-31)).

### Engine members with no access (2026-12-20)

The access scan finds no read, write or address use. Where a class is
reached only through untyped registers this means none was found.

- Pads between named members: ArrowManager, NullManager and SphereManager
  `field_0x2c` (the 1000 bytes before +0x414); CollisionCharacter
  `field_0x230` and `field_0x260`; ColorMapper `field_0x18710` (the
  allocation's tail); ConstraintMethodCollisionModel `field_0xd8`,
  `field_0xdc`, `field_0xe0` (the scan's hits there go through `this - 0xc`,
  [held-back edits](#held-back-comment-edits)); CubeFace `field_0xea`
  (Reset leaves it); DrawableCube `field_0x38` and `field_0x3c`; EcoSystem
  `field_0x588`; ManagedTexture `field_0xb4`; QuadTree `field_0x58`;
  SparkParticleEmitter `field_0x4e8`; SurfaceMap `field_0x50`;
  TextureMapManager `field_0x6c`; PCRenderTarget `field_0x64` (the 256
  bytes before the device description).
- ParticleManager `field_0x34`: the only hit is `particles[i - 1]`, an
  indexed access below the array ([2026-12-19](#left-with-the-reason)).
- GridBaseCell `field_0x7_b1`: no access touches the seven bits above
  `flipDiagonal`.
- The bytes between a one-byte member and the next four-aligned one:
  Scene `field_0x89` and `field_0x6a1`, SceneAnimation, SceneRandomSet and
  SceneStaticModel `field_0x01`, SceneLight `field_0x42`.
- The records of the [2026-12-19 pass](#left-with-the-reason-1):
  CollisionHullBody `field_0x194`, CollisionHullShape `field_0x08` and
  `field_0x88`, CollisionModelShapeData `field_0x0c`, TreeBuildTriangle
  `field_0x24`, SoultreeContact `field_0x50`, `field_0x84`, `field_0xb8`.
- UnknownLightEmitterTarget `field_0x00` and `field_0xc4`: no object of the
  type is seen, since LightEmitter's `linkedTarget` is only ever 0 (below).

### Engine view and SDK pads (2026-12-20)

Each covers several members of the class or SDK structure it stands for, or
copies a placeholder of that class. Naming them needs a declaration split
or the view's retirement, which the [view table](#remaining-views-w6-t4)
and the [SDK recheck](#tried-and-reverted) measured.

- GridTerrain (Griddraw.h), Terrain's view: `field_0x000` and `field_0x01c`
  (GameObject's head), `field_0xc35` (beside the byte Terrain declares as
  the int `hasLightManager`), and the copies of Terrain's placeholders
  `field_0x94`, `field_0xbe8`, `field_0xbf8`, `field_0xc08` (Terrain's
  `field_0xc08` and `field_0xc0c`) and `field_0xc94` (`field_0xc94` and
  `field_0xc98`). `field_0xc9c` and `field_0xca0` are the float arms of the
  unions with `unlitColor` and `unlitSpecular`, and union arms stay
  ([Wave 20](#wave-20-comparators-race-result-records-lobby-messages-and-read-backed-fields)).
- Grid1Terrain (Grid1.h), Terrain's view: `field_0x000`, `field_0x01c`,
  `field_0x074`, `field_0xbec` and `field_0xc28` span Terrain's members. The
  reads at +0x30, +0x34, +0x38 and +0xc18 in AcquireOwnedObject
  (`0x00505600`) fall inside them.
- GravityBody `field_0x2c` (PhysicsBody's members after GameObject),
  ShockCarrier `field_0x00` (the wheel before `leanCos`), CarProceduralBody
  `field_0x04`, CollisionSourceNode `field_0x00`, EcoHullShape,
  EcoCapsuleShape and EcoSphereShape `field_0x00`, SoultreeAttachTarget
  `field_0x00`, SoultreeAttachedObject `field_0x00` and `field_0x64`,
  TreeModelVertex `field_0x0c`, VisibilityClipPoint `field_0x10` and
  VisibilityVertex `field_0x0c`
  ([2026-12-19](#left-with-the-reason-1)).
- SDK layouts: BltFillEffects `field_0x04` and `field_0x54` (DDBLTFX),
  DDSurfaceDesc2 `field_0x1c` and `field_0x28`, PCRenderTarget
  `field_0x168` and `field_0x1cc` (D3DDEVICEDESC7's line caps and its
  tail).

### Engine slots, types and statics (2026-12-20)

- PhysicsBody `UnknownVirtualSlot31` and `32` (`0x004cc0a0`, `0x004cc0b0`)
  have no typed caller ([Unnamed virtual slots](#unnamed-virtual-slots)).
  BikeBodyObj (Bike.cpp) and GravityBody (SelectiveGravityModel.h) repeat
  the same two slots of PhysicsRigidBody and PhysicsBody by name only.
- ConstraintMethodCollisionModel `UnknownVirtualSlot2` (the shared bare
  `ret` 0x0044d710) and Vehicle `UnknownVirtualSlot78` and `79` have no
  retail caller ([Unnamed virtual slots](#unnamed-virtual-slots)).
- `UnknownLightEmitterTarget`: LightEmitter's `linkedTarget`, which only the
  constructor writes, with 0 (0x0049df2a); SetColor and SetPosition forward
  to it when it is set.
- `kOwnerUnknown102`: nothing in retail sets owner type 102
  ([Collision owner types](#collision-owner-types)).
- `UnknownVisibilityStatic`, `s_visibilityUnknownStatic0` and `1`, and
  `s_BikeAIUnknownStatic_0`..`4`: no access but their empty initializers
  ([VISIBILITYQUADTREE](VISIBILITYQUADTREE.md#the-file-statics),
  [BIKEAI](BIKEAI.md#file-statics)).
- cubedraw's `s_UnknownGlobal57ee94` is freed and cleared by ~DrawableCube,
  and nothing allocates it; `s_UnknownGlobal57ee98` is only cleared there
  ([CUBE](CUBE.md#data)).

Gates for the rename: tools/build_game.py links (193/193 units),
tools/sentinels.py 7/7 unchanged, objproof 31 units IDENTICAL.

## Placeholder ledger pass, game and UI (2026-12-20)

The [ledger](#placeholder-ledger) keys of the game, UI, race, sound and
video files (TrackGame.h, GameUi.h, UIDialog.h, RaceSound.h, BikeRace.h,
BikeRaceCore.h, Game.h, EventManager.h, KrustyUI.h, DlgProcs.h,
OptionProcs.h, GUIManager*.h, the video-card, recorder and input headers
and their units): 184 keys. Each member was queried with
`tools/name_evidence.py`, and each owner class as one `Class+0x0:SIZE`
range, which shows whether any typed register reaches the record at all.
For the records it reaches weakly (TrackNode, TrackListItem) the pad
offsets were also searched with `--any-base` inside the owner's unit. A
reason already written in an earlier section was checked against the new
reports and cited from the ledger; the rest are below.

Renamed: 2. Held back by the COMDAT order: 11. Left: 171.

| Owner | Old | New | Tier | Evidence |
| --- | --- | --- | --- | --- |
| EventManager.cpp | `UnknownEventPlayerMessage` | `PlayerIdMessage` | 2 | The view OnNetworkMessage reads a player id from: +0x08 for DPSYS_DESTROYPLAYERORGROUP (DPMSG_DESTROYPLAYERORGROUP's dpId), +0x04 for message types 0xcc and 0x8e. A local struct with no symbol. |
| PCGame.cpp | `UnknownFilterKeys` | `FilterKeys` | 2 | The type of `g_FilterKeys`: six dwords, 24 bytes, whose first word the PCGame constructor sets to its size after clearing it (0x004bfbd9, 0x004bfbe5), the cbSize idiom of the Win32 FILTERKEYS it lays out. A global's `.bss` bucket hashes its identifier only ([DATA_ORDER](compiler/DATA_ORDER.md#the-rule)), so the type rename does not move it. The binding key was rekeyed. |

### Held back by the COMDAT order (2026-12-20)

TrackNode and TrackListItem (Track.h) `field_0x01[3]` are alignment
padding: a byte `flags` at +0x00 and a 4-aligned member at +0x04, and no
access, typed or `--any-base` inside Track.cpp (0x00515dc0..0x00518700).
Renamed to `pad_0x01`, the two together move bikerace.cpp's RTTI COMDAT
order at the 54-character root, and each alone moves bikerace, dlgprocs and
krustyui. `pad_0x01` is a new identifier where `field_0x01` already exists
in SceneManager.h, so the rename adds to the arena as `tickCount` does in
[COMDAT_ORDER](compiler/COMDAT_ORDER.md#the-three-kept-placeholders). They
keep their placeholders.

Nine more were renamed and measured, then reverted. Eight are alignment
pads with no access in retail, which would take the `pad_0xNN` form the
[2026-11-28 pass](#placeholder-members-of-the-race-track-and-sound-headers-2026-11-28)
gave such gaps: BikeRace (BikeRaceCore.h) `field_0x035`, `field_0x0b1` and
`field_0x191` (after the bytes `debugDraw`, `targetKind` and `chatOpen`),
FileStream `field_0x019` (after `headerByte3`), RacerResult `field_0x31`
(after `aiIndex`), RaceSettings `field_0x2e` (after `gateCount`), Game
`field_0x02d6` (after the flag byte +0x2d5) and VideoCard `field_0x71`
(after the flag byte +0x70). The ninth is OptionsBikeRecord (OptionProcs.h)
`field_0x90[4]`: OptionsDlg's view of KrustyUI's bike records, whose
+0x90 KrustyUIBikeRecord declares `fourStroke` ("BikeFourStroke_%02d"), so
`fourStroke` is its name (tier 2).

objproof run on copies of the tree at roots of 54, 78, 96 and 120
characters found every object IDENTICAL or NAME-ONLY at 54, and
COMDAT-ORDER objects at the others (SoulTreePhysics and VisibilityQuadTree
at 78, bikerace at 96, krustyui at 120; `fourStroke` alone moves
SelectGamePicProcs at 78). In the game build itself
(`tools/build_game.py`, whose object root differs from the checkout's), the
set reverses bikerace.obj's `??_R0`/`??_R3`/`??_R4` order to KrustyVCR,
DemoDlg, VCRDlg, and `tools/comdat_order.py --exe` then finds one adjacent
pair fewer in retail's order (347 of 412, from 348). So they keep their
placeholders, as `tickCount` does
([COMDAT_ORDER](compiler/COMDAT_ORDER.md#the-three-kept-placeholders)).
The two type renames above (`PlayerIdMessage`, `FilterKeys`) are IDENTICAL
or NAME-ONLY at all four roots and leave the game build's COMDAT order
unchanged.

### Left, with the reason (2026-12-20)

Reasons not already given in an earlier section:

- No access in retail, although typed registers reach the class's other
  members: BackgroundImage `field_0x54`, DebugOverlay `field_0xb0`,
  EventManager `field_0x3fc` (24 bytes) and `field_0x43c`, GUIManager
  `field_0x300`, KbBikeState `field_0x30`, MainDlg `field_0x7f5c`,
  OverlayIconService `field_0x04`, PCVideoCard `field_0x9f4` (0x7c bytes
  after `isAGP`), RaceSettings `field_0x56` (0xe2 bytes after
  `trackName`), VCRInterface `field_0x8c`, VfwDecompressor `field_0x04` and
  GroundFog `field_0x3c`.
- Only written, with a constant and no reader:
  - the constructor's 0: GUIManager `field_0x304` (0x00485222), KrustyUI
    `field_0x49c` and `field_0x4a0` (0x0049886c, 0x00498866), NameOverlay
    `field_0x170` (0x00518dc1), NetPendingMessage `field_0x900`
    (0x004aada6), UIControl `field_0x1c8` (0x004702cb), VideoCard
    `field_0x68`, `field_0x88` and `field_0x8c` (0x0052d1b3, 0x0052d1c0,
    0x0052d1dd);
  - BackgroundImage `field_0x44`: SetRenderContext's 0 (0x00403fc8);
  - KrustyUI `field_0x4a4`: 0 from the constructor and from slot function
    0x00499a40; `field_0x4ac`: 0 from the constructor and BuildGarageScene
    (0x00498dde), 1 from LeaveMenusForRace (0x00453718);
  - Game `field_0x2e4`, `field_0x2e8`, `field_0x2ec`: the constructor's
    1.0, 0 and 0.05 (0x00467a5c..0x00467a68);
  - Game `field_0x40`: the constructor's empty string (its address at
    0x004679fc) is the only access; VideoCard `field_0x90[64]`: the
    constructor's clear (0x0052d1a7) is.
- Unused bits: Game `field_0x2d5_bits` and PCVideoCard `field_0xb74_bits`,
  the high nibbles of flag bytes. Every retail access to +0x2d5 tests or
  changes bits 0x01, 0x02 or 0x04 (OnControlPress and Release, ~UIDialog,
  LoadEventObjects' `and 0xfb`/`or 4`); at +0xb74 the constructor's
  `and cl, 0xf0` (0x004c97e0) and LoadDisplayProfile's `or` keep the
  nibble, and LimitDisplayModes tests bit 0x02. Sound `field_0x1f4_bit2`:
  the constructor (0x004bbb1a) and UpdateFade (0x004bcf2d, `and bl, 0xdf`)
  store the flag byte whole, and nothing tests bit 2.
- View pads over several members: GroundFog `field_0x00` and `field_0x1c`
  (the GameObject base's links and flags; FogVertices, 0x00484f10, is the
  only function that reaches the view), OptionsBikeRecord `field_0x00`
  (KrustyUIBikeRecord's manufacturer, displayName, texture and
  engineSizeSelectable), and PCVideoCard `field_0x1f4` and `field_0x334`
  (the rest of the hardware DDCAPS and the emulation DDCAPS; no access).
  Naming them needs declaration splits, which the
  [SDK split](#tried-and-reverted) and the
  [shared-layout splits](#tried-and-reverted-1) found to move RTTI COMDATs.
- `UnknownKrustyUIVector`: a local static's `.bss` bucket hashes its
  decorated name, which spells its type. The six garage-scene statics sit in
  buckets 57, 567, 755, 802, 849 and 929 among krustyui.obj's 18 `.bss`
  symbols; `GarageSceneVector`, `GarageVector` and `GarageLightVector` put
  them at other buckets (253..1004, 136..912, 159..678) and so reorder the
  walk (`tools/data_order.py`'s hash). It keeps its placeholder.

## Naming pass, placeholders (2026-12-20, second)

This pass looked for evidence that the two
[ledger passes](#placeholder-ledger-pass-engine-2026-12-20) missed. It did not
re-derive their reasons. `tools/name_evidence.py` was run over the 318
`field_0x` keys, first typed and then with `--any-base`, using `--within`
the unit span from `config/units.json` (`0xLO-0xHI`). The span matters:
`--within STEM` also matches any decorated name that contains the stem, so
`Bike` takes in BikeRace and KrustyBike. Each untyped read at an offset of
0x40 or more was traced back to its base register. The globals, the slots
and the generic parameters were checked against their callers. Renamed: 0.

### Rejected (2026-12-20, second)

- GUIUser `field_0x1dc`. UpdatePointerHover clears it (0x0046f172) just
  before it calls UIControl::UpdateHoverAt (`0x00472480`), and
  UpdateHoverAt never writes +0x1dc. So the only reader, OnControlPress's
  `cmp [eax+0x1dc], esi` (0x004720b8, the DIK_M `moveable` test), always
  sees 0.
- UIDialog `field_0x180`. The vtables of UIControl and its 16 derived classes
  point at the same body, PlayControlSound (`0x00472670`), and it ignores
  its second argument.
- HiResMeter `field_0x38`. Game.cpp's RegisterHiResTimer stores the index
  of the timer it finds or adds, and the resets store 0. It has no reader.
- DirectoryEntry `field_0x108`. CombinedDirectoryList::Scan's last loop
  passes it to `Set` as the new entry's `attributes`. The only tests of
  `attributes` are for FILE_ATTRIBUTE_DIRECTORY (0x10), which neither 3
  nor 5 sets, so no reader gives the values a meaning.
- Vehicle `UnknownVirtualSlot78` and `79`. A linear sweep of `.text`
  finds no `call dword ptr [reg+0x138]` or `[reg+0x13c]`.
- Untyped reads that point at another record:
  - KbBikeState `field_0x30`: the reads at 0x004944a3 and 0x004944db in
    InterpolateNetworkState go through KrustyBike +0x11c8 and +0x11cc,
    which are `states[0]` and `states[1]` (KbBikeNetState*).
  - QuadTree `field_0x58`: CollisionObject::Render3D's
    `fadd [eax+0x58]` (0x0043473e) is a row of the matrix loaded from
    `[esi+0x48]`.
  - RaceSound `field_0x4a0`: UpdateRacerSounds's `cmp [eax+0x4a0], ebx`
    (0x004e39d0) goes through `engineChannels[i].channelRacer` (this+0x98,
    stride 0x54), a KrustyBike.
  - TrackGameGraphicsOptions and TrackGameSoundOptions `field_0x0c`, `0x14`
    and `0x24`: the hits in OptGraphicsDlg::HandleEvent (0x004b24e8,
    0x004b2502) read the display-mode rows (`%d X %d`), and the hits in
    TrackGame::SetMenuOpen are vtable calls and bit tests on other
    objects.
- Generic parameters. The `p0`/`p1`, `v0`/`v1`, `s0`/`s1` and `x0`/`x1`
  names in EventManager, DebugOverlay, Quadtree, BoundingBoxTree and
  Griddraw are coordinate pairs, glyph texture rows and segment ends. They
  stay. CarProcedural::Create's `a11` and `a13`..`a15` get the scene
  loader's constants `1.0f, 0, 0, 0` (SceneManager.cpp, the call after
  `new(__FILE__, 2305) CarProcedural(1)`), and no keyword string names
  them. `a13`..`a15` go only to the write-only `field_0x178`..`field_0x180`.
  LightEmitter's `a8`, Bike's `a19`, KrustyBike's `a16` and Powertrain's `arg6` keep the
  reasons [Wave 21](#wave-21-score-interface-slots-the-race-view-hook-and-generic-parameters)
  and [Wave 22](#wave-22-krusty2-slots-the-vehicle-helpers-and-the-motion-parameters)
  give.
- The `g_`/`s_Unknown*` globals: name_evidence finds only the accesses the
  ledger already gives (LoadingDlg's store at 0x00451245, MultiPlayerDlg's
  three stores at 0x004f48ae..0x004f48d8, Game's file handle and
  ~DrawableCube's frees). The rest are fixed by the `.bss` order.

## Naming audit (2026-12-20)

This pass audited existing names against retail rather than naming
placeholders. It covered three sources: `tools/check_signatures.py`,
identifiers built from an offset or an address that `config/placeholders.json`
does not list, and tier-3 rows whose evidence has since grown. A name was
replaced only where the decoded body and its callers show it is wrong or
says nothing.

`check_signatures.py` finds no `const` pointer parameter stored through
(636 functions). Its 9 stack-byte rows are the virtual-base constructors'
hidden most-derived flag (Bike, CollisionCharacter, D3DIMSoultreeCharacter,
KrustyBike, Character, the three SoultreePhysics classes and Vehicle), which
`tests/test_check_signatures.py` accounts for. Its `--all` rows (written
non-`const` pointers) were mapped to their source parameter names. Every
input-like name there (`source`, `from`, `pos`, `a`/`b` and so on) is an
in-out value, a handle output or a taint false positive: the Pixtrans
converters and CountLap never store through `source` or `from`. The one
exception is `ReadSceneName`, [below](#renames-2026-12-20).

Byte checks for each batch: `tools/build_game.py` links,
`tools/sentinels.py` reports 7 unchanged, objproof finds every unit
IDENTICAL or NAME-ONLY, and `tools/comdat_order.py --exe` on the game build
still reports 76 of 93 runs and 346 of 412 adjacent pairs. Those counts
depend on the build's object root
([Placeholder ledger pass, game and UI](#placeholder-ledger-pass-game-and-ui-2026-12-20)),
so 76/346 is this worktree's baseline at the base revision, rebuilt twice. In the main checkout the same check gives 73 of 93 runs and 348 of
412 adjacent pairs at the base revision; the renames applied there keep 348,
and the shock renames [held back](#held-back-the-bytes-moved-2026-12-20)
bring it to 347.

### Renames (2026-12-20)

| Old | New | Tier | Evidence |
| --- | --- | --- | --- |
| `BikeScale92` (Bike.cpp, static inline) | `BikeScaleByValue` | 2 | The body returns `v * k` component by component, by value; ApplyLeanCorrection's two scales use it. `92` was Bike's slot 92, the helper's only user when it was named (commit d87057006); that slot is now ApplyLeanCorrection, so the number no longer says anything. objproof: Bike.cpp IDENTICAL (inlined, no symbol). |
| `g_BikeAISpeedTable_00566f74` (BikeAI.cpp, `.data` 0x00566f74) | `g_BikeAISpeedTable` | 2 | The name already gave the role (the racing line's target speeds, 3 engine classes x 200, passed to SimulateLookAhead's `speedTable`); the suffix only repeated the binding's VA. objproof: BikeAI.cpp NAME-ONLY; its three object and function pins repinned (sha256 only). |
| `g_VehZeroVec3_005778c8` (Vehicle.h) | `g_VehYAxisVec3_005778c8` | 2 | 0x005778c8 is bound as Bike.obj's `kVec3YAxis` (Bike and VehicleReset bindings), and the declaration's own comment calls it the Y axis, so "Zero" misled. Nothing uses the declaration, and the comment that said "nothing reads" the two vectors now names them. objproof: the four Vehicle.h units IDENTICAL. |
| `SoultreeObject::TranslateIn(SoultreeObject*, Vec3)` (0x004fc690) | `SetPositionIn`, parameter `delta` -> `position` | 2 | The two names were swapped. 0x004fc690 converts the point given in `frame` space (LocalToWorldPoint, then the parent's WorldToLocalPoint; a null frame keeps it unchanged) and calls SetPosition; only `frame == this` adds it to the local translation. Its 7 callers place nodes: the motion pose writer (0x004462f0, 0x004463e7, 0x0044646a, 0x0044650e, `pose->position` in the model frame), BonusObjectManager::Tick (0x0048ce24, the frame above the racer), KrustyBike (0x00491061, the rider back to the origin) and the wrecker (0x0053021f, the rider at y = 120). Retail's order fits: SetPosition(x, y, z) 0x004fc630, SetPosition(const Vec3&) 0x004fc660, this function, SetPositionInFrame 0x004fc740, Translate 0x004fc850, then 0x004fc890. |
| `SoultreeObject::SetPositionIn(SoultreeObject*, const Vec3*)` (0x004fc890) | `TranslateIn`, parameter `p` -> `delta` | 2 | Every path ends in Translate (adds to the local translation): the offset goes through the frame's LocalToWorldDirection and the parent's WorldToLocalDirection, or the parent's WorldToLocalPoint for a null frame. The header comment began "Despite the name this TRANSLATES", and [BUILDING](BUILDING.md) records the bug the old name caused (a forwarder that called it to set a position). Its two callers pass deltas: PhysicsRigidBody (0x004cca2a, the body's position minus its centre-of-mass point) and the wrecker (0x0053170e, `delta = old - new`). objproof: D3DIMSoultreeMotnctrl, Krusty3DObjects, KrustyBike, PhysicsRigidBody, soultree and wrecker NAME-ONLY (the inferred map is exactly the two swapped symbols), the rest IDENTICAL; COMDAT order unchanged. |
| `SceneArchiveFinder::ReadSceneName` parameters `a`, `b` (0x004ea010) | `fileTime`, `fileSize` | 2 | It clears both, then passes them unchanged to FileStream::GetFileTimes(time, size), which stores `_fstat`'s `st_mtime` and `st_size`. SelectGamePicProcs passes the two results to KrustyUI::AddEntry's `fileTime` and `fileSize`. |

### Held back: the bytes moved (2026-12-20)

These have the evidence for a name, but the rename changed the game build:

- `Vehicle::RunTickers` (0x00525c60) is `ResetShocks`, and the ticker
  adders, arrays and counts are the vehicle's shocks: RunTickers calls slot 0,
  Shock::Reset (0x004f9ba0), on every entry of both arrays, early first; its
  three callers are reset paths (Bike::ResetToPlacement 0x00406a57,
  ResetDynamicState 0x005256b3, SettleBodyToWheels 0x005289d6); the arrays
  are `Shock**`, filled only by Bike's loader (0x00408242 AddLateTicker with
  the RotatingShock, 0x004082ce AddEarlyTicker with the InlineShock), and
  read only by RunTickers. VehicleCore.h is in bikerace.cpp's include
  closure: in the main checkout the renames move bikerace.obj's COMDAT
  order (348 to 347 pairs), so the ticker names stay. An independent review
  confirmed the evidence.
- `SoultreeObject::SetFlag14c` / `ClearFlag14c` (0x004fdb40 / 0x004fdb50)
  are `Hide` / `Show`. They store 1 / 0 in `hidden` (+0x14c), which
  D3DIMSoultreeShadow's IsShadowVisible (0x0044690a) and NeedsShadowRender
  (0x00446c43) test before drawing, and BonusObjectManager::Tick
  (0x0048d18c) copies inverted into `subtreeDirty`.
  D3DIMSoultreeObject::Enable calls ClearFlag14c, Disable reaches
  SetFlag14c through ClearScreenRects, and BikeCamera's ShowSubject calls
  ClearFlag14c. The rename reorders bikerace.obj's `??_R0`/`??_R3`/`??_R4`
  (DemoDlg and VCRDlg swap) and dlgprocs.obj's (ChooseTCPMethodDlg and
  TrackRecordDlg swap), and the pair count moves from 346 to 350.
- Terrain's `g_terrainToggle314` is the F9 freeze of the visibility camera
  (OnControlPress 0x0050887b flips it and copies the current camera into
  `g_terrainSharedState`; PrepareGeometry 0x00507706 then uses that copy).
  `g_terrainToggle718` is the "2" key's terrain switch (Render3D 0x00506220
  and PrepareGeometry 0x00507616 return at once while it is 0). Load's
  parameter `field0xc40` is the `lightManager` argument: it sets
  `hasLightManager` and is stored in `lightManager` (+0xc40, 0x00505ac1).
  Renaming the parameter alone flips bikerace.obj's RTTI order through
  Terrain.h (346 to 350). Renaming the `.bss` global also moves Terrain.obj's
  `.bss` (size 820 to 824), the effect [measured before](#fixed-by-retail-but-kept-bss-order).
- `g_BikeAIFilter_00577ac0` eases the AI's lean toward +1 or -1 in the air
  (SimulateAIFrame), but it is a `.bss` object beside BikeAI.obj's
  `g_ObstacleDebug*` statics, and any rename moves them (their offsets
  72 -> 48 and so on).

### Looked at and kept (2026-12-20)

- `BikeA644` (Bike.h) and `KbObj128` (KrustyBikeTypes.h): view types, not
  names to fix by renaming. BikeA644 is the bike's `poseSmoother` view, and
  KbObj128 is an empty struct the bike keeps a GhostMod1 through. Retiring
  them is a type fold. Both are forward-declared in headers that bikerace.cpp
  includes (BikeCore.h, KrustyBikeCore.h).
- `chr_field_0x38` (Character +0x38) and `d3d_field_0x1f4`
  (D3DIMSoultreeCharacter +0x1f4, `int[4]`): only written. Character's
  constructor (0x004a68b7) stores 0, and CopyStateFrom (0x004a98f6) copies
  it from the other character. The D3DIMSoultreeCharacter constructor
  stores the four ints (0x0044563e..0x00445650). Their prefixes keep them
  out of the ledger's `field_0x` scan.
- `s_gridCounter68a088` (Terrain.cpp): only written, by PrepareGeometry's
  per-frame clear (0x00507736). `g_unknown579668` (BoundingBoxTree.cpp):
  read by SegmentTriangleQuery, never written (the read-as-flag,
  never-set case kept [before](#left-with-the-reason)).
  `g_CollisionVec3_5797b0` (CollisionTypes.h) and `g_VehZeroVec3_005778a8`
  (Vehicle.h): unused declarations whose names are right. The first is
  CollisionObject.obj's `kVec3Zero` (`.bss` 0x005797b0), the second
  Bike.obj's.
- `kMenu88e` and the numbered `kMenu*` ids (MenuId.h): the file keeps the
  number for ids that share a dialog, and 0x88e has none of its own.
  KrustyUI::OpenMenu opens PCLastRaceDlg or PCCentralDlg with a pro circuit,
  else SinglePlayerDlg or MultiPlayerDlg. EventManager leaves a one-player
  race for it (0x88e, else `kMenuMultiPlayer868`).
- The Pixtrans `Convert*` / `Halve*` / `Downsample*` and `Pack555`-style
  names: the digits are pixel formats, not addresses. The same goes for
  `curve125cc` and the other engine sizes, and for `Pc98` (the NEC
  keyboard).
- Wave 12's single-site members `layOutOnRender`, `keepAnimationPhase`,
  `drawnBefore` and `trackRecordReturnMenu`: `tools/name_evidence.py` finds
  only the constructor write and the one reader each name cites.
- Local `x`, `y` in SelectGamePicProcs.cpp (ReadSceneName's outputs, passed
  to AddEntry): SelectGamePicProcs is one of the units whose RTTI COMDAT
  order moves with identifier changes, so they were not tried.

## Naming session 1 (runtime watch, 2026-12-20)

The first [naming session](../runtime/README.md#naming-session): 50,920
frames of the retail demo (hash-verified) with the 562-entry watch list
`tools/runtime_watchlist.py` wrote, driven through SendInput and marked 45
times with Scroll Lock. It covered every Options tab and the Advanced
dialog, a Voodoo Basin Nationals practice (cameras, crashes, stunts, pause,
restart, quit), a Donner Pass Stunt Quarry and a second Nationals on Easy
with vegetation collision off, then the profile screen and the quit. The
log, the marks and the `tools/watchlog_report.py` output stay in
`work/runtime-watch/session1/`. Runtime values alone are at most tier 3
evidence; they were used to confirm or reject roles that retail's code
gives.

267 watch entries (128 keys) changed. 212 of them moved only between `-`
and one value: the object came and went with its menu or race, so the
change says nothing about writes (the 82 keys that only did that). Of the
46 keys with more than one value, 18 are real writes and 28 are artefacts
of the chain. Applied: 0. Held back: 1 new rename (1 key), and 9 earlier
held-back names the session confirms (14 keys). Rejected: 113 keys, the 82
and 31 of the 46.

### What the real writes show (session 1)

Each of these confirms a role the earlier passes derived from retail and
could not apply:

- `s_UnknownGlobal68a448` (TrackOverlay, [`s_airborneSpeed`](#fixed-by-retail-but-kept-bss-order-2026-12-19)):
  a float, not an integer. In the air it jumps to the take-off speed (about
  50 to 66) and falls by exactly 0.5 a frame, clamped at 0; it changes only
  in a race (frames 25934 to 48000).
- `g_UnknownGlobal59af0c` (EcoSystem, `s_geometryBlockCount`): rises and
  falls while riding (0 to 2311). It is not cleared when a race ends: the
  second race starts from the first race's count, so the blocks freed at
  teardown are not counted down (the only decrement is in
  Vegetation::SetBillboard).
- `g_UnknownGlobal59aefc` (`s_texturesPreloaded`) and `g_UnknownGlobal59af10`
  (`g_preloadedTextureCount`): 1 and 5 from each race load to the race's
  end, 0 between; the restart keeps them.
- `g_UnknownGlobal59af14` (`g_detailLevels`): 0x0056a740,
  `s_hardwareDetailLevels`, from the first race load on.
  `g_UnknownGlobal59af00` (`s_viewMatrix`): a new heap address at each race
  start, never cleared.
- `s_UnknownEmitterCount577734` (AuralScape, `s_nextEmitterSerial`): 0, 1,
  16, 17. Each Nationals load creates one SoundEmitter and the Stunt Quarry
  load 15. The count is never reset.
- `UnknownKrustyUIVector`'s six garage-scene statics: initialised once, at
  frames 19 and 23, to (-12, -8, 0), (12, 8, 0), (12, -8, 0), (-12, 8, 0),
  (-15, -40, 0) and (15, 40, 0).

All of these stay as placeholders for the `.bss` order, as before.
`tools/data_order.py --names` still puts `s_airborneSpeed` at bucket 611,
ahead of `s_UnknownGlobal68a440` (742), where retail's walk has it last.

### Held back: the bytes moved (session 1)

| Old | New | Tier | Evidence |
| --- | --- | --- | --- |
| KrustyUI `field_0x4ac` (KrustyUI.h) | `leftMenusForRace` | 2 | Only three retail stores: the constructor (0x00498854) and BuildGarageScene (0x00498dde) store 0, and LeaveMenusForRace (0x00453718) stores 1. `tools/name_evidence.py`, typed and `--any-base`, finds no read. In the session it went 0 to 1 at each of the three race loads (frames 24267, 38533, 44974), stayed 1 through the restart, and went back to 0 as the menus returned (frames 34730, 43746, 48280). |

The rename built 193 of 193 units, and `tools/sentinels.py` reported 7
unchanged. objproof found CollisionObject, SoulTreePhysics, dlgprocs and
krustyui COMDAT-ORDER. In the game build, `tools/comdat_order.py --exe`
went from 346 to 349 of 412 adjacent pairs at this worktree's root (76 of
93 runs both times). The order depends on the identifiers in the arena
([COMDAT_ORDER](compiler/COMDAT_ORDER.md#the-rule)), not on whether a name
is right, so more pairs in retail's order are not evidence either way, and
the rename was reverted like the [earlier ones](#held-back-the-bytes-moved-2026-12-20).
The name still needs a reader to say what the flag is for.

Already held back, and confirmed by the session:

- TrackGameInterfaceOptions `field_0x48`: opening Options copied
  `"_Donner Pass - Trial Version"` into `g_EditedGameSettings` at +0x48,
  the first entry of the `trackNames[6][0x80]` that the
  [tried split](#tried-and-reverted-1) names after TrackGameMode +0x6f4.
  That split still changes objects through the declaration count.

### Rejected (session 1)

Artefacts of the chain, not writes:

- UIDialog `field_0xc0`, `0x180`, `0x184`, `0x188` and `0x7f14` read through
  `g_SortingDialog`. That pointer is assigned only by UIListBox::Sort and
  never cleared, so in the race and pause states it points at
  freed memory, and the values (floats such as 1153403032) belong to
  whatever reused it. Through `parentDialog` and `progressDialog` the same
  members stay 7 and 0, as the ledger says.
- ParameterBlock `field_0x004`, `0x00c`, `0x010`, `0x114` and `0x534`
  read through D3DIMSoultreeCharacter `sltFile`. LoadCharacter deletes the
  block when the file is read and leaves the pointer
  (D3DIMSoultreeMotnctrl.cpp, `delete sltFile`). The values go from leftover
  heap bytes (only the first byte of +0x10 is cleared) to 0x80808080 fill,
  then to other objects' text and floats. Through `eventScene.parameters`
  they are the constants the ledger gives.
- TrackGameViewOwner `field_0xb8` and `field_0xe0`, and TagBall's spans,
  read through `nationalEvent`. NationalRace is 0xb0 bytes, so these chains
  read the next heap block (its `0xc1`/`0x21` size words lead each value).
- FileStream `field_0x019`, BikeRace `field_0x035`/`0x0b1` and the other
  alignment pads: different streams and race views carry different stale
  bytes. TrackGameViewOwner `field_0x40`, `0x78` and `0xa0`, RaceSound's
  spans, FollowCamera `field_0x33c` (the per-race `new float[]`), RaceSound
  `field_0x48`, GridTerrain `field_0x000` and `0x01c` (the GameObject head
  of each terrain), D3DIMSoultreeObject `field_0x2a8` and UIListBox
  `field_0x218` changed only because each race or dialog made a new object.
  UIListBox `field_0x218` is always the list's own address, the `selfList`
  arm of its union, which stays by the union-arm policy.
- GridNode `field_0x2b` (3232 changes) and UIControl `field_0x1c8` through
  `hoverControl` and `focusControl` (300): the chain lands on a different
  node or control nearly every frame. The value is always 21 or 0.
- GridTerrain `field_0xc9c`/`0xca0`: read as floats they give NaN and
  -1.78e38, which are 0xff-alpha colours, so the int arms
  (`unlitColor`, `unlitSpecular`) are the live ones.

Values that give no name:

- TrackGameSoundOptions `field_0x0c` (1) and `field_0x24` (100) were copied
  in when Options opened. The sound tab's toggles and both volume sliders
  (mark 6) left them unchanged, so no control binds them. The defaults pair
  them with `soundOn` and `soundVolume` (ResetSoundOptions), but no reader
  says what they control. TrackGameMode `field_0x25e8` was set once, at
  frame 14 (CreateDirectoryLists), and nothing else happened to it.
- D3DIMSoultreeObject `field_0x2a8`, a SoultreeScreenRect: zero on the
  Nationals podium model, but four heap-like words (0x1307ae30 down to
  0x1307ace0, 0x70 apart) on the Stunt Quarry's. The constructor does not
  clear it, and that model never reached ClearScreenRects.
- Write-only constants: the "only written" keys of the
  [engine](#engine-members-only-written-2026-12-20) and
  [game and UI](#left-with-the-reason-2026-12-20) lists held the value
  their one store gives (Bike `field_0x70c` 0.85, EcoSystem `field_0x598`
  0xcd, Terrain `field_0xc94`/`0xc98` 5 and 6, TextService `field_0x08`
  0.2, ParticleManager `field_0x1f90` 1, and so on) for the whole session.
- Read members whose values do not settle their meaning: Terrain
  `field_0xbe8` is 3 on both demo terrains (only 1 changes the behaviour);
  DirectoryEntry `field_0x108` is the constructor's 3; SoundEmitter
  `field_0x1a0_bit2` is clear on the one Stunt Quarry emitter seen (its byte
  is 8, `forced2D` alone); RaceSound `field_0x40` stays null through every
  race, as "never assigned" says; UIDialog `field_0x180` is always 7.

### For a second session (write breakpoints)

`tools/runtime_watchlist.py ... --break NAME` marks a watch entry `break`
(write). For a read check change the mark to `breakrw` by hand.

1. KrustyUI `field_0x4ac`, `breakrw`, from the menus into a race and back.
   One read would show what `leftMenusForRace` is for, the evidence the
   held-back name lacks.
2. TrackGameMode `field_0xa44` (the live sound block's +0x24, the 100
   above), `breakrw`, across a race load and the Options sound tab. A
   reader that the static scan misses (an untyped base) would name it and
   its partner +0xa2c.
3. D3DIMSoultreeObject `field_0x2a8` (`#2`..`#4`, the score board's
   models), `break`, in a Stunt Quarry. A writer other than ClearScreenRects
   and CopySubtree would explain the quarry podium's words; no hit makes
   them uninitialised memory.
4. RaceSound `field_0x48`, `breakrw`, through a race with crashes and the
   pause. It shows whether anything plays through the fourth SoundGroup,
   in which no Sound is created.

### Session 2: no new names

18,068 frames of the retail demo with these breakpoints (the Options sound
tab, a Voodoo Basin race, a clean quit). Leaving out the watcher's own
reads, the only accesses were:

- KrustyUI `field_0x4ac`: the two known stores, in BuildGarageScene
  (0x00498dde) and LeaveMenusForRace. No read, so `leftMenusForRace` stays
  held back.
- TrackGameMode `field_0xa44`: a library block copy (0x0053b113), as part of
  the whole settings block. No code reads it alone.
- RaceSound `field_0x48`: nothing.
- D3DIMSoultreeObject `field_0x2a8`: not tested. Its pointer never became
  readable, so the breakpoint was never set; it needs a Stunt Quarry podium.
