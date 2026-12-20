# Input devices and ContainerList

RTTI: `InputDevice` → `PCInputDevice` → `JoystickDevice` / `KeyboardDevice` /
`MouseDevice` → `PCJoystickDevice` / `PCKeyboardDevice` / `PCMouseDevice`.
Canonical source is InputDevice, PCInputDevice, ControlInterface,
KeyboardDevice, MouseDevice and JoystickDevice in `src/krusty2/`
(`.h`/`.cpp` and bindings), the headers `PCJoystickDevice.h`,
`PCKeyboardDevice.h` and `PCMouseDevice.h`, and the template header
`ContainerList.h`. The three PC device classes are one retail unit,
`PCInputDeviceType.cpp` (`src/krusty2/PCInputDeviceType.cpp`): the joystick,
keyboard and mouse readers load its `__FILE__`, and its code runs joystick,
keyboard, mouse (`0x004c2770..0x004c4ed8`). Of the other units only
ContainerList.h is named by retail, through `__FILE__`. Names are provisional.
All functions listed are strict exact under the default profile, except the
two joystick readers `ReadBufferedState` `0x004c3100` and `ReadImmediateState`
`0x004c3790`, near misses tagged `//! nonmatching`.

## Readable member names

The matched source uses semantic names where decoded behavior establishes the
role without claiming an original identifier: device capability counts and
kind, DirectInput device/info pointers, key/button timestamps, modifier state,
axis values and binding lists, and the ControlInterface device/event members.
DirectInput-style virtual calls are named for the independently decoded method
slots (for example `Acquire`, `GetDeviceData`, and `CreateDeviceEx`). Remaining
uncertain virtuals and force-feedback fields retain slot/address names. These
are reconstruction names, not recovered retail symbols.

The PC layer also names its acquisition/property helpers (`SetAcquired`,
`SetDwordProperty`, `SetDevicesAcquired`), joystick readers and axis helpers
(`ReadBufferedState`, `ReadImmediateState`, `UpdateAxisRepeat`,
`ApplyAxisDeadZone`), and keyboard modifier refresh (`RefreshModifierState`).
DirectInput properties, cooperative flags, HRESULTs and modifier key codes
use their SDK spellings without changing the decoded values. The macros among
them come from `src/sdk/SdkCompat.h`, except the three that stay in
`PCInputDevice.h` ([GET_DIDEVICE_SUBTYPE](#get_didevice_subtype)); the enums
there are declarations and stay too. The units write data offsets,
enumeration results and the buffer-peek count by name as well (`DIJOFS_*`,
`DIMOFS_BUTTON0`..`3`, `DIENUM_*`, `INFINITE`). The joystick's
effect, axis-range, dead-zone and POV members are named; their offsets are
in the tables below.

## Classes

`ControlInterface::NextBindingId` (`0x0043ce90`, 12 bytes) now has its actual
member provider in `ControlInterface.cpp`. DeviceSetup, GUIManager and
ObjectPicker call it with the control interface in `ecx`; the decoded body
does not read `this`. It increments the shared word at `0x0057985c` and returns
the new value. That word lies wholly in the writable, loader-zeroed tail of
retail `.data`; the source supplies four writable uninitialized bytes as
`g_LastBindingId`. Original names and translation unit ownership remain
provisional.

The former free-function sample has been removed and its physics check now
uses the canonical member. The calibration target compares all 12 bytes with
both global relocations resolved. `tests/test_controlinterface_provider.py`
independently checks the counter's retail section bounds and compiled
zero-initialized storage.

- **InputDevice:** slot 0 is `_purecall` and slot 1 its destructor, so a pure
  virtual precedes the destructor (InputDevice.h tags it `//! codegen`). Its
  code sits near ContainerList.h references; its unit is not established. Its constructor (`0x00489780`) takes an id,
  sets +0x10 to -1 and clears a six-bit bitfield at +0x14. The helper
  `0x004897e0` tests +0x10.
- **PCInputDevice** (`0x004c25f0`, destructor `0x004c2650`): clears a
  0x244-byte device description at +0x18. Its size and the offsets used (type
  at +0x24, product name at +0x12c) match DIDEVICEINSTANCEA. It owns a
  COM-style device at +0x25c that the destructor shuts down with method 8 then
  a guarded release, consistent with IDirectInputDevice Unacquire/Release.
  `0x004c26d0` calls method 7 or 8 (Acquire/Unacquire). `0x004c2710` sets a
  one-value property through method 6 with a DIPROPDWORD-shaped block.
- **KeyboardDevice** (`0x00489e30`): `PCInputDevice(0)`, 256 20-byte input
  entries stamped from cdecl `0x004bfa80`, six binding lists
  `ContainerList<ControlBinding*>` at +0x1660 (each `Init(1, 1)`),
  and a modifier state at +0x16d8. Its other functions:
  - Slot 0 (`0x0048a030`) drops bindings by id, like the joystick's.
  - `0x0048a0c0` steps bindings while their keys are held, using float
    repeat timers in the binding and the global frame time at +0x2f0.
  - `0x0048a240` tests a modifier state. 0x3f always holds and 0x80000000
    means none; bit 7 needs bit 2 of the global's +0x2d4 (0x80 also holds
    while DIK_GRAVE (0x29) is down); bit 6 asks for an exact match.

  PCKeyboardDevice slot 2 (`0x004c4460`) creates the device and releases it
  on failure. Slot 6 (`0x004c45e0`) reads the keyboard:
  - NumLock (0x45) comes from the immediate state.
  - Other keys come from up to 16 buffered events, which are queued on the
    ControlInterface. A lost device is re-acquired, with errors reported at
    lines 1090, 1096 and 1113.
  - Then the key repeat runs and `0x004c4830` rebuilds the modifier mask:
    Shift bits 0 and 1, Ctrl 2 and 3, Alt 4 and 5, the grave key 7. PCKeyboardDevice slot 4 (`0x004c4520`) maps a control to a key and asks
  slot 5. Slot 5 (`0x004c4570`) tests a key with a modifier and copies its
  entry; it matches only as one `&&` condition sharing the failure return.
  Slot 5 returns `int`: KeyboardDevice tests the full eax. FollowCamera
  slots 55 and 56 (0x00464ea0, 0x00464ec0) return it with no conversion
  code, so they are declared with a one-byte non-`bool` return (`unsigned
  char`; a `bool` return would add neg/sbb/neg), and KrustyBikeCamera's
  overrides follow. FollowCamera calls the keyboard through
  ControlInterface's `KeyboardDevice*` directly.
- **MouseDevice** (`0x0048a2d0`): `PCInputDevice(1)`, two binding lists at
  +0x2b0 and four button entries at +0x260. Slot 0 (`0x0048a4c0`) drops
  bindings by id. PCMouseDevice implements the rest:

  | Slot | VA | Behaviour |
  |---|---|---|
  | 2 | `0x004c4970` | Creates the device and records the axis and button counts |
  | 3 | `0x004c4a50` | Maps subtypes 3–5 to modes 0–2 |
  | 4 | `0x004c4b10` | Control query: movement directions (beyond ±30), double clicks (presses under 175 apart), directions with button 0 down, else the mapping table |
  | 5 | `0x004c4a90` | Button state |
  | 6 | `0x004c4cf0` | Reads buffered button events (offsets 12–15), then the movement; x and y feed the bindings through MouseDevice `0x0048a550`, scaled by maximum / 375 |
- **JoystickDevice** (`0x00489800`): `PCInputDevice(2)` and the index at
  +0x260, 32 button entries at +0x264, six axis values (floats) at +0x4e4,
  six binding lists `ContainerList<ControlBinding*>` at +0x4fc, and
  bit 0 of +0x574 from the global object's virtual slot 22 with
  `"JoyDirectionFlipped"`. Its other functions:
  - Slot 0 (`0x00489b70`) drops bindings by id.
  - `0x00489a20` attaches a binding to its axis list. Axis n reports controls
    -(2n + 2) and -(2n + 3).
  - `0x00489c00` feeds an axis value to that axis's bindings.
  - `0x00489c60` answers a control query. Controls -2 to -13 are axis
    directions: below 16384 or above 49152, for axes enabled by the six bits
    at +0x14. Other controls go through the mapping table to slot 2.
  - `0x00489e20` returns an axis value (+0x4e4 + 4 * axis); OptionProcs.cpp's
    controls dialog calls it out of line.

  Slot 2 (`0x00489980`) is the button query.

- **PCKeyboardDevice** (`0x004c43c0`) has an empty constructor body.
  **PCMouseDevice** (`0x004c48c0`) clears four ints at +0x2d8 with `memset`.
  Both destructors (`0x004c4400`, `0x004c4910`) are compiler-generated.
  PCKeyboardDevice's slot 3 (DetectSubtype) is the one-byte empty body
  `0x00464e90` that several classes share through identical-code folding.
  It is defined out of line: retail calls that copy directly, and LINK folds
  an out-of-line body only with out-of-line ones
  ([REBUILD_GAPS](REBUILD_GAPS.md#linked-data-accuracy)).
- **PCJoystickDevice** (`0x004c2770`) repeats JoystickDevice's
  initialisation, including the `"JoyDirectionFlipped"` read. Its own fields
  are interleaved with it:
  - five effect objects at +0x578;
  - six-int arrays at +0x58c and +0x5a4;
  - four POV values at +0x5d8, set to -1 (only a loop matches);
  - the POV count at +0x5e8;
  - bits at +0x5d4.

  Its destructor (`0x004c28d0`) calls slots 15 and 16. Every slot it
  defines (3–20) is strict exact.

  | Slot | VA | Behaviour |
  |---|---|---|
  | 3 | `0x004c3b20` | POV value (hundredths of a degree) in radians; -1 when centred |
  | 4 | `0x004c3ba0` | Slot 3's angle as a sine/cosine direction |
  | 5 | `0x004c3c10` | Property 9 (consistent with DIPROP_AUTOCENTER) |
  | 6 | `0x004c3c40` | Creates a constant-force effect (device method 18, DIEFFECT-shaped block) |
  | 7, 8 | `0x004c3d20`, `0x004c3db0` | Set an effect's magnitude and direction (effect method 6) |
  | 9 | `0x004c3e40` | Constant force with an envelope and an optional trigger button |
  | 10 | `0x004c3f70` | Square wave with an envelope and an optional trigger button |
  | 11–13 | | Stop, start and playing status of an effect (effect methods 8, 7, 9) |
  | 14 | `0x004c4190` | Enumerates effects through method 19 with the static callback `0x004c4260`; the callback copies 0x124-byte (DIEFFECTINFOA-shaped) entries, counting in `.bss` `0x00689958` |
  | 15 | | Releases the effects |
  | 16–18 | | Send force-feedback commands 1, 4 and 8 through method 22 |
  | 19 | `0x004c3af0` | Records joystick subtypes 4–7 from bits 8–15 of the device type |
  | 20 | `0x004c3960` | Polls (method 25), re-acquiring after input-lost/not-acquired errors, then runs the buffered (`0x004c3100`) or immediate (`0x004c3790`) reader |

  The effect GUIDs are named by the literals that `0x004beef0` reports for
  them: `GUID_ConstantForce` (`0x00556b90`) and `GUID_Square`
  (`0x00556bb0`). Slot 20 and `0x004c3a10` pass the literal `__FILE__`
  `PCInputDeviceType.cpp` (lines 540, 544 and 590), so at least they were
  compiled in that TU. In slot 20 the poll check is an inline member
  ([CheckPollResult](#pcjoystickdevicecheckpollresult)). `0x004c3a10`
  (switch buffered input) matches with
  `goto failed`. `0x004c3790`, the immediate reader, is a near miss. It
  reads a DIJOYSTATE-shaped state, feeds axes through `0x00489c00`, queues
  button changes on the ControlInterface, and keeps the POV values. The complete
  retail extent is 454 bytes; the earlier 452-byte extent cut the final return.
  The standalone candidate emits 454 bytes with 453 matching positions.
  Its [functional review](#functional-build-review-2)
  uses the actual strict binding/queue helpers and a scripted COM boundary.

  Device setup and helpers:
  - `0x004c2930` opens a device from its description. It reads the
    capabilities (force feedback makes the device type 3), enumerates the
    axes through the static callback `0x004c2cb0` (GUID_XAxis–GUID_RzAxis),
    and reads each axis range into +0x58c, with the 5% dead-zone scale in
    +0x5bc.
  - `0x004c3090` applies that scale around 32768 and clamps to 0–65535.
  - `0x004c2d90` is the gamepad's axis-driven key repeat.
  - `0x004c2ef0` maps state offsets 0x30–0x4f to button indices.
  - The buffered reader `0x004c3100` remains nonexact: the unchanged candidate
    emits 1,641 bytes with 128 matching positions against the full 1,665-byte
    extent. The former 1,652-byte extent omitted the final 13-byte POV remap.
    Its [functional review](#functional-build-review-1)
    uses actual strict input helpers and a bounded COM fixture. It filters
    spikes over 10000 and applies the dead zone to X and Y only.
  - Slot 20 uses the "BufferedJoystick" setting through `0x004c3a10`.

  Effect-related slots act only for device type 3 (+0x0c). Slot 19 reads the
  subtype through [GET_DIDEVICE_SUBTYPE](#get_didevice_subtype). The two `sprintf`
  lines of the effect enumeration are not used
  ([EnumEffectsCallback](#enumeffectscallback)).

Only JoystickDevice stores its vptr in its destructor (`0x00489920`). The
keyboard and mouse destructors (`0x00489f20`, `0x0048a3c0`) are
compiler-generated, so their classes declare none. Each has a scalar
deleting wrapper (`0x00489900`, `0x00489f00`, `0x0048a3a0`).

## Source shapes

Several functions match only in a specific source shape:

- **Device creation** (PCMouseDevice and PCKeyboardDevice slot 2, and
  PCJoystickDevice `0x004c3a10`) needs `goto failed` with one failure block
  placed before the final `return 1`. Early returns, nested ifs and result
  variables all lay the blocks out differently, or fold the last test into
  `setge`.
- **Button queries** need a single `&&`/`||` condition so that every failure
  shares one `return 0`.

The device-creation calls use GUIDs that decode to GUID_SysMouse,
GUID_SysKeyboard and IID_IDirectInputDevice7A, and data formats with the
layout of c_dfDIMouse and c_dfDIKeyboard. The DirectInput object is at
ControlInterface +0xcc0.

## PCInputDeviceType.cpp

The `//!` tags in `PCInputDeviceType.cpp` and the PC device headers point at
the entries below; the two nonmatching joystick readers have docs of their
own ([INPUT_DEVICES.md](#buffered-joystick-state),
[INPUT_DEVICES.md](#immediate-joystick-state)).

`PCInputDevice.h` declares DirectInput's interfaces as the code calls them,
under the SDK's names. IDirectInputDevice7A (the interface CreateDeviceEx
asks for) is the device at PCInputDevice +0x25c: method 8 runs before
Release when a device is destroyed, like IDirectInputDevice::Unacquire, and
PCJoystickDevice calls method 22 like
IDirectInputDevice2::SendForceFeedbackCommand. IDirectInput7A is the object at
ControlInterface +0xcc0, whose method 9 creates the devices like
IDirectInput7::CreateDeviceEx. `PCJoystickDevice.h`'s IDirectInputEffect is
an effect at PCJoystickDevice +0x578, whose methods 7-9 are used like
IDirectInputEffect::Start, Stop and GetEffectStatus. These identities are
inference; the methods nothing calls carry the IDirectInputDevice2A,
IDirectInput7 and IDirectInputEffect names for their places. The joystick data format has the layout of c_dfDIJoystick (44
objects, 80 bytes). PCInputDevice's own functions (`0x004c25f0`..`0x004c2710`)
come just before the unit; PCInputDeviceType.cpp is the nearest source
reference, but their unit is not established.

### GET_DIDEVICE_SUBTYPE

DirectInput's macro for bits 8-15 of a device type, defined in
`PCInputDevice.h` with windef.h's `HIBYTE` written out (dinput.h defines it as
`HIBYTE(dwDevType)`). PCJoystickDevice's DetectSubtype (slot 19, `0x004c3af0`)
matches only with that `HIBYTE` cast chain: it is what produces retail's byte
load followed by a redundant `and eax, 0xff`. PCMouseDevice's DetectSubtype
reads the subtype through the same macro.

The macro stays in `PCInputDevice.h`, with `DIERR_INPUTLOST` and
`DIERR_NOTACQUIRED`, rather than in `src/sdk/SdkCompat.h`: taking it out of
the header changes the order of the RTTI COMDATs in KrustyUI.obj and
BikeRace.obj, and taking the two results out changes KrustyUI.obj's (objproof
COMDAT-ORDER). Under its SDK name in this header, every includer's object is
unchanged.

### PCJoystickDevice::ApplyAxisDeadZone

AxisMax and AxisMin, the clamp's two-value helpers, are inline functions: so
written, VC6 keeps their operands on the FPU stack, as retail does.

### PCJoystickDevice::CheckPollResult

Update (slot 20, `0x004c3960`) matches only with the poll check as an inline
member; written in place, VC6 merges the null-device return with the error
returns. Retail has no body of its own for it.

### EnumEffectsCallback

`0x004c4260`, after EnumEffects. Both format a line with `sprintf`
(`0x00534aaf` is the CRT's) and never use it again, so the output is
presumably a compiled-out debug print. The callback's buffer is 528 bytes,
the size its frame in retail has room for.

## ControlInterface

RTTI ControlInterface is a root class with PCControlInterface derived from
it. Slot 0 is the deleting destructor (`0x0043ce40`) and slots 1–4 are
`_purecall`. The global object at `0x0056e26c` holds one at +0x14; the
evidence is the members the constructor (`0x0043ce00`) initialises and the
input code uses. Its layout:

| Offset | Member |
|---|---|
| +0x10 | Eight joysticks (ControlInterface `0x0043cf00` calls their slot 20) |
| +0x30 | Mouse |
| +0x34 | Keyboard (FollowCamera queries left Alt and left Shift, 0x38 and 0x2a, through its slot 5) |
| +0x38 | Event count |
| +0x3c | 160 queued 20-byte events, added by `QueueEvent` (`0x0043cea0`) |
| +0xcbc | Mapping table, set by `SetMapping` (`0x0043ce70`) |

Its update, `0x0043cf00` (380 bytes with its jump table, exact), has every
device read, then hands each queued event, with the keyboard's modifier
mask and the device's entry, to the global object's slot 13 (release) or
slot 14 (press). Retail stores the null keyboard pointer itself as the
modifier state when there is no keyboard: the only source shape VC6 turns
into that code tests the pointer as the int that then receives the state.
Ternary, if/else, zero-initialised local and inline-helper forms all emit a
separate `xor eax, eax`.

The mapping table (`0x0043cae0`–`0x0043cc10`) holds, for each of 50
controls, a keyboard key, a button for each of 8 joysticks and a mouse
button (-1 when unmapped). It is cleared by the constructor, with
range-checked setters and getters. `0x0043caa0` matches an event against a
control and device kind (with a keyboard modifier test), and `0x0043d080`
(`DecodeTextureSize`, used by cube.cpp and cubedraw.cpp) maps a 2-bit field
to a texture size of 0x200/0x40/0x80/0x100. All of these are strict exact.

The 0x3c-byte, non-polymorphic `ControlBinding` helpers sit just
before it (`0x0043cc40`–`0x0043cde0`). They cover the default and full
constructors, reset, and a value mapper with a dead zone and min/max clamp.
The clamp matches only as inline helper functions, and the mapper unbinds
through the device's slot 0. All 12 are strict exact. The TU is not
established. JoystickDevice's AttachAxisBinding (`0x00489a20`) stores the
device in a binding's `owner` (+0x00). ControlInterface.cpp tags the two
clamp helpers and the update `//! codegen`.

## PCControlInterface (PCControl.cpp)

RTTI PCControlInterface : ControlInterface. Its functions pass the literal
`__FILE__` `PCControl.cpp`, so the TU is named, and canonical source is
`src/krusty2/PCControl.cpp`. It adds the DirectInput object at
+0xcc0 (`DirectInputCreateEx`, `DIRECTINPUT_VERSION` 0x0700, IID_IDirectInput7A) and an
acquired flag at +0xcc4.

| VA | Function |
|---|---|
| `0x004bf240` | Slot 1: creates DirectInput, the keyboard (`new` at line 107) and the mouse (line 114), then enumerates attached joysticks through `0x004bf3c0` (line 73, up to 8). Without any joystick it creates one anyway (line 125). The first joystick becomes the active one (+0x0c). |
| `0x004bf560` | Slot 2: control state on the keyboard, the active joystick, then the mouse |
| `0x004bf5e0` | Slot 4: modifier test |
| `0x004bf490` | (Un)acquires every device |
| `0x004bf600` | Destructor: deletes the devices, releases DirectInput |
| `0x004beef0` | Names one of the twelve effect GUIDs (GUID_ConstantForce … GUID_CustomForce); placed in PCControl.cpp by address only |
| `0x004bf6a0` | The DirectInput error reporter: names a result code and formats it with the caller's `__FILE__`/`__LINE__` (the text is not used further); placed in PCControl.cpp by address only |

The reporter's 34 case values, traced from retail's decision tree, are the
DIERR/DI codes named by its own strings (978 bytes with the jump tables).
The 33-case version lacked `case 2` (DI_POLLEDDEVICE, string `0x0056fd04`).
That one missing case shifted VC6's eax/ecx/edx rotation for the
`lea r, [esp]` of each case, so VC6 cross-jumped the eax cases into the
shared sprintf tail where retail cross-jumps the ecx ones.

The reporter's format string is at `0x0056fc84`; PCControl.cpp tags the
reporter `//! retail-quirk`, as the text is never output.

All are strict exact, including the **slot 3** device query at `0x004bf4f0`
(104 bytes with its switch table, in PCControl.cpp). Its
[functional review](#functional-build-review) uses the
actual strict device-query/modifier helpers.

## ContainerList.h

A growable array template. Its layout:

| Offset | Member |
|---|---|
| +0x00 | Count |
| +0x04 | Data pointer |
| +0x08 | Grow step |
| +0x0c | Capacity |
| +0x10 | Allocated bit |

The out-of-line members are shared by every instantiation through
identical-code folding:

- **Default constructor:** `0x005109c0`.
- **Destructor:** `0x00402040`, which deletes the data.
- **`Reserve`:** `0x005109e0`, which allocates at ContainerList.h line 71 and
  copies with `memcpy`. The 109-byte out-of-line pointer specialization now
  matches strictly under VC6 SP3 with its file literal, debug `operator new`,
  and delete relocations resolved. Its inlined copy also matches inside
  JoystickDevice `0x00489a20`. Both show the new buffer is stored before the
  old one is deleted.

`Get`, `Add` and `Remove` (swap with last) are inlined into the joystick
binding functions.

`Init(capacity, growBy)` is inlined into its callers and allocates at line
59. Its statements must run data, grow step, capacity, then allocated bit;
other orders change how VC6 addresses the array elements in the device
constructors.

Arrays of lists are built with the `/GX` vector constructor and destructor
iterators (`0x00536234`, `0x00536140`). Because a device's object file now
holds two `__FILE__` literals (its own and ContainerList.h's), the matcher
keys path literals as `__FILE__:<basename>`, falling back to plain
`__FILE__`.

## Input and named race-child connections

CollisionObject, Terrain, VisibilityQuadTree and SoultreeQuadTreeRenderer now
use ControlInterface's existing `TestInputEvent` declaration. Their nine
calls pass the same event pointer and four cdecl arguments. This removes the
integer-event and void-pointer declarations of `CheckKey`, and the separate
integer-event declaration of `TestInputEvent`.

| Complete caller | Retail VA | Bytes | Predicate calls |
| --- | --- | --- | --- |
| CollisionObject::OnControlPress | `0x00434970` | 153 | 3 |
| Terrain::OnControlPress | `0x00508850` | 276 | 3 |
| VisibilityQuadTree::OnControlPress | `0x0052eec0` | 135 | 2 |
| SoultreeQuadTreeRenderer::OnControlPress | `0x005048d0` | 101 | 1 |

The predicate at `0x0043caa0` has a complete strict 63-byte body; its keyboard
modifier provider at `0x0048a240` has a complete strict 139-byte body. Event
control and device-kind comparisons short-circuit before the global game is
read. Matching events accept a missing keyboard, or ask the keyboard whether
the requested modifier holds. The event pointer is passed directly, with no
integer conversion or new wrapper. Names remain reconstructed semantics.

`tests/test_ui_connections.py` checks all six complete strict
bodies and the nine decoded retail call destinations. Its native fixture
executes 6,720 event/modifier scenarios, including absent keyboards, debug-key
gating, exact modifier masks, no-modifier masks and mismatched events. Both
complete ordinary C++ provider bodies are extracted for the fixture and
independently compared strictly alongside the production objects. Retail's
two functions and their direct call remain unpatched. Full game, control and
keyboard storage is checked for writes; independent ordinary expectations
also test short-circuiting with a null global game. Actual DirectInput device
creation, event dispatch and the complete debug handlers are not exercised.

The isolated real build `build-86pxtd8a` compiles 209/209 units and removes
exactly three names, **461 → 458**, without adding unresolved names. All 209
objects preserve 10,427 complete nondebug sections and 45,122 relocations
under those substitutions. Private evidence is
`work/game-build/input-round22-all-objects.json`.

### Named descendant switches

BikeRace's tick now calls `GameObject::DisableByClassName` and
`GameObject::EnableByClassName` through the actual `Game::childRoot` pointer.
The obsolete `UnknownBikeRaceRoot` view is removed. A friend declaration
allows BikeRace to use the existing protected methods without changing their
access or mangled names. The original access policy is not established.

Both providers have complete strict 308-byte bodies at `0x00468dd0` and
`0x00468f10`. The complete 5,980-byte tick, including its trailing table data,
also stays strict. Each provider has nine decoded direct calls in that tick;
each loads the primary root pointer at Game offset `0x34` without adjustment.
The providers traverse descendants, skip pending-release children, and match
the stored class-name list or RTTI name before invoking slots 4 or 5.

`tests/test_race_connections.py` checks the full caller/providers and all
18 call routes. The native GameObject link fixture executes the actual
providers with nested children, nonmatching siblings, missing names,
pending-release children and stored class-name aliases. It does not execute
the complete BikeRace tick or actual sound/particle/shadow subclasses.

After the [Bike contact connections](COLLISIONPOINT.md#bike-contact-list-connections), real build
`build-5u6vd8ni` removes the two old root-method names, **456 → 454**, with no
new unresolved names. All 209 objects again preserve the same complete
sections and relocations under only those two substitutions. Evidence is in
`work/game-build/race-tree-round22-all-objects.json`.

Shared declarations change Terrain Load's compiler-local EH label to
`$L6028`, still section 29 offset 182. The named fingerprint is refreshed only
after the complete object audit proves unchanged bytes and destination.
The nonexact Load and QueryGround bodies remain partial reconstructions.

## Vehicle input subtype connection

Vehicle's steering binding now calls the existing `InputDevice::IsDeviceSubtype(int)` declaration. The obsolete `VehicleAxisSource::Method_004897E0` declaration is removed; the provisional prefix, fields, null guard and steering arithmetic remain unchanged. This connects one existing method and adds no provider, storage or initialization.

The canonical getter at `0x4897e0` is the complete 17-byte method: compare the DWORD at receiver +0x10 with the integer argument, return 0 or 1, and pop four argument bytes. The complete 209-byte Vehicle slot63 at `0x528d70` calls it at `0x528de3` with argument 4. Both caller and provider remain strict matches. The declared prefix at +0x0c is not enlarged to pretend that every VehicleAxisSource is a fully recovered InputDevice.

### Receiver evidence

Actual ControlInterface bindings contain an `InputDevice* owner` at +0 and a current value at +0x24. The complete joystick, keyboard and mouse binding producers store their receiver into that owner at `0x489a34`, `0x489f95` and `0x48a429`. The retained test decodes those stores and DeviceSetup::BindAxis's device loads and actual calls. Raw primary COLs, decorated type names and nonvirtual InputDevice base descriptors establish offset zero for all seven inspected input classes; this is not an inference from a shared method address.

TrackGame embeds steering, lean and throttle bindings at +0x3344, +0x3380 and +0x33bc. Their addresses propagate through KrustyBike::Load, Bike::LoadBike and Vehicle::LoadVehicle. The retained test checks the actual outgoing argument order, incoming stack slots after prologue adjustments, and stores into Vehicle +0x4f8, +0x4fc and +0x500. Slot63 follows the steering binding's owner pointer and passes 4 without adjusting the primary receiver. Real header layout assertions independently check the binding, interface and vehicle offsets.

### Preservation

The reviewed connection preserves all ten affected canonical and aggregate objects: 1,083 nondebug sections and 5,239 relocation records under exactly one external-name substitution:

```
?Method_004897E0@VehicleAxisSource@@QAEHH@Z
?IsDeviceSubtype@InputDevice@@QAEHH@Z
```

Same-path comparison excludes no filename sections. Separate fresh actual-root and mirror compilations validate the retained pins' explicit filename normalization. All 233 retained full-body strict checks pass. The complete existing LoadBike and KrustyBike loader bodies are covered by object equality, without claiming that their pre-existing partial retail matches are strict.

Three existing Vehicle whole-object pins (gameplay defaults, particle emitters and vector add-assign) change only through that external name. Each old pin was reproduced before deriving its replacement; all other records are unchanged. Six existing Vehicle gearbox partial fingerprints were independently rechecked and remain unchanged. The legacy vector add-assign serializer retains a public filename symbol spelling; its proof explicitly uses the independently compiled actual-root filename identity, and the retained test passes in the actual checkout.

### Native evidence and limits

`test_vehicle_input_subtype.py` links the actual complete InputDevice source object and executes its getter against the complete mapped retail getter. The retail image is hash-pinned and receives no patches or redirected helpers. The fixture verifies the four-byte member-pointer representation, return value, completion or exact read-fault address/type, and every byte of the prepared 4 KiB page after each call.

The finite matrix contains 11,264 cases: 8,192 successful calls and 3,072 independently modeled access faults. It varies 256 raw subtype values and four arguments, read-only/writable storage, an ordinary receiver, a final readable DWORD, an inaccessible unused receiver prefix, and a non-straddling unaligned DWORD. Fault cases cover null and subtype addresses immediately before or after the readable page. Every successful result independently equals the raw DWORD comparison; every fault leaves the return sentinel and whole page unchanged.

These are prepared raw-storage VC6 observations, not constructed input-device lifetimes or portable out-of-object pointer arithmetic. The fixture does not execute full Vehicle input polling, setup cleanup or gameplay, and does not claim split-access fault behavior. Those boundaries are instead supported by strict complete methods, raw producer tracing and unchanged full objects.

Reproduce on Windows with authentic VC6 SP3 and the private retail image:

```
python -m unittest tests.test_vehicle_input_subtype -v
```

Set `VC6_ROOT` and `MCM2_EXE` as described in BUILDING.md. Before the game linked, the actual source build compiled 270/270 translation units and removed exactly this missing name (203 to 202), with none added. All 270 prior objects preserved 10,816 nondebug sections and 46,075 relocations under the one name, without filename exclusions. Calibration remained 3,023/3,034 strict and physics 1,086/1,162 strict, with every prior full extent and score unchanged. Six affected regression tests passed. Evidence is in `work/game-build/round59-input-link-proof.json`, `connections-round59-preservation.json` and `round59-input-retained-final.log`. This does not establish startup, integrated menus or racing.

## Per-device button query

### Identity and complete extent

`PCControlInterface::IsDeviceButtonDown(int,int,int,int)` is the missing
primary slot 3 of the PCControlInterface vtable at `0x00555e2c`. Retail RTTI
identifies the class and its zero-offset, nonvirtual ControlInterface base.
The actual compiled PCControl object references the candidate's named symbol
in that slot. Callers include Game hotkeys, Camera and BikeRace, and the
reviewed FollowCamera tick/control sources.

The retail body at `0x004bf4f0` occupies **104 bytes**: 85 bytes of instructions,
three alignment bytes, then four switch-table DWORDs at `0x004bf548..0x004bf557`.
The table targets are `0x004bf500`, `0x004bf51b`, `0x004bf520`, `0x004bf520`.
All direct branches land within the decoded code; `ret 16` occurs at
`0x004bf518`, `0x004bf53d` and `0x004bf542`. Eight NOPs follow the table.
There is no EH registration, direct helper call, allocation or global access.

Kind 0 reads the keyboard pointer at +0x34; kind 1 reads the mouse at +0x30.
Both invoke device slot 5. Kinds 2 and 3 index the eight joystick pointers at
+0x10 and invoke device slot 2. The call passes the original control and
modifier values plus a null entry-output pointer, and forwards the complete
integer result. Null selected devices return zero. Other kinds return zero
before accessing the receiver. No joystick-index bounds check is present.

These target roles are independently checked against RTTI-bound primary tables:
PCKeyboardDevice `0x00555f58` slot 5, PCMouseDevice `0x00555f78` slot 5,
JoystickDevice `0x005541fc` slot 2 and PCJoystickDevice `0x00555ef8` slot 2.
The canonical source vtables select the same existing query implementations.

### Source and strict match

The body lives in canonical [PCControl.cpp](../src/krusty2/PCControl.cpp)
between `SetDevicesAcquired` (`0x004bf490`) and `IsControlDown` (`0x004bf560`),
the gap its address occupies among that unit's other PCControlInterface
methods; the placement is by address. Compiled there under authentic VC6 SP3
`vc6_o2_mt`, it emits the complete **104-byte extent strictly exact** with
resolved relocations, including the switch table. Every other function in
PCControl.cpp keeps its bytes.

Each case returns its own zero. A `break` to a shared `return 0` places the
mouse load after the keyboard load (76 positions), where retail places it after
the keyboard tail's `ret` and jumps back into the shared call. The keyboard
and mouse calls share one tail only when the body is compiled inside
PCControl.cpp; alone, with only the headers, the same source keeps both tails
(108 bytes). The cause of that context difference is not isolated.

### Functional build review

[The retained test](../tests/test_device_button_query_behavior.py) compiles
PCControl.cpp and requires the strict match, then links the canonical body,
extracted alone, with the private fixture under authentic VC6. It pins the
retail SHA-256, checks the complete extent/table and both indirect call sites, and verifies the primary vtable identities and actual
source layouts. Production contains no retail mapping or dispatch.

**45,489 native source/reference scenarios pass.** The private reference body
is executed without call-site patches. Both sides use prepared device vtables
for the observed calls. The fixture compares the complete control, keyboard,
mouse, eight joystick and game storage, global-pointer identity, callback
arguments and before/after state, return value, exception code and access-
violation kind/address. Qualified source calls invoke the whole candidate;
the reference executes the complete retail entry.

Scripted cases cover all eight valid joystick indices, all 1,024 device-presence
masks with varied indices, invalid kind extremes, null selected devices,
signed control/modifier/result extremes, aliased devices, callback mutations
and callback exceptions. The callback must receive the selected receiver,
correct slot, unchanged integer arguments and null output pointer. Independent
assertions verify exact dispatch, arbitrary integer return forwarding, zero
returns on missing devices and unchanged whole storage when callbacks do not
mutate it. Invalid receiver/device/vtable pointers compare fault ordering;
invalid kinds also verify the early zero return with a null or invalid receiver.

The integration cases execute unchanged source bodies of the actual providers,
not simulated key or modifier results:

| Provider | Retail VA | Complete strict bytes |
| --- | --- | --- |
| PCKeyboardDevice::IsButtonDown | 0x004c4570 | 110 |
| PCMouseDevice::IsButtonDown | 0x004c4a90 | 125 |
| JoystickDevice::IsButtonDown | 0x00489980 | 145 |
| KeyboardDevice::ModifierHolds | 0x0048a240 | 139 |

Each canonical body and its separately compiled validation body matches its
complete retail extent strictly, with resolved relocations. The three private
query methods have distinct nonvirtual names solely for direct invocation by
the observing callback; the production definitions are unchanged. Integration
cases cover key/button states 0, 1 and 2, all 256 modifier-state bytes, thirteen
requested modifier masks, debug-key conditions, and keyboard-present/absent
rules. Independent expected modifier results supplement full state comparison.
The dispatcher always supplies a null entry, so the providers' optional entry-
copy branches are outside this integration path; their bytes remain covered by
strict comparison.

The normal joystick-index contract is bounded to 0..7 and real helper button
indices stay within their allocated device storage. No index clamping is added,
and this does not validate arbitrary out-of-bounds array access. Prepared raw
storage and scripted vtables do not establish a constructed-device lifecycle,
real DirectInput polling, concurrent callbacks or working gameplay. No cleanup
is invented for thrown callbacks or faults. The game itself still needs
runtime validation.

The game build compiles the body as part of PCControl.cpp.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_device_button_query_behavior.py -v
```

## Buffered joystick state

### Identity and complete extent

`PCJoystickDevice::Update` at `0x004c3960` calls the buffered reader at
`0x004c39d2`. The constructor and the `BufferedJoystick` registry setting both
default to buffered mode. The primary receiver has the zero-offset,
nonvirtual PCJoystickDevice/JoystickDevice/PCInputDevice/InputDevice base
relations independently present in retail RTTI.

The complete retail function at `0x004c3100` occupies **1,665 bytes**, including
its referenced switch data. Executable instructions end with `ret 4` at
`0x004c36f2..0x004c36f4`. The other returns begin at `0x004c311c`, `0x004c317d`
and `0x004c31ad`. All direct branches stay inside the decoded instruction range;
three indirect branches use the following tables:

| Dispatch | Pointer table | Byte remap | Bound |
| --- | --- | --- | --- |
| Gamepad axis | 0x004c36f8, 7 DWORDs | 0x004c3714, 21 bytes | offset <= 20 |
| Other axis | 0x004c372c, 7 DWORDs | 0x004c3748, 21 bytes | offset <= 20 |
| POV | 0x004c3760, 5 DWORDs | 0x004c3774, 13 bytes | offset - 32 <= 12 |

The final remap ends at `0x004c3780`; fifteen NOPs follow before the immediate
reader at `0x004c3790`. The former **1,652-byte** extent stopped at
`0x004c3773`, omitting that entire final remap. The corrected extent is derived
from the decoded bounds and table references, not from candidate length.
There is no SEH registration, owned allocation or cleanup funclet.

The reader (with its `AxisAbs` and inline `FilterAxisSpike` helpers) sits in
[PCInputDeviceType.cpp](../src/krusty2/PCInputDeviceType.cpp) after
`ApplyAxisDeadZone` `0x004c3090`, in retail order. It loads
`D:\aardvark\VC\krusty2\PCInputDeviceType.cpp` as its `__FILE__`, so that file is
retail's `PCInputDeviceType.cpp` ([UNITS.md](UNITS.md)). It
emits **1,657 bytes with 754 matching positions against 1,665 retail bytes**
under authentic VC6 SP3 `vc6_o2_mt`. Comparing against the former truncated
1,652-byte range also gave 128 positions; that old result is not a complete
function comparison. It is not exact.

FilterAxisSpike returns the spike-filtered value from inside its
`joystickFilter` test (`return (AxisAbs(current - value) > 10000 && previous ==
current) ? current : value;`, then `return value;`). Assigning the result back to
`value` made VC6 keep a zero in ebp, push ebp and
skip the tail merge, which is the 1,641-byte/128-position form and one extra
FeedAxis call; returning it gives retail's call count and 754 positions. Forms
that score the same: if/else returns, `!cond` returning `value` first, an early
return with the ternary. Worse (84 strict): a result local, and
`if (!joystickFilter) return value;` before the test. No change: the dead-zone call as a separate statement,
`(unsigned long)` casts, reading `events[i].data` into `value` first, an `int`
value local. What is left is the place of the `mov reg, [edi]` load in axis
cases 0 and 1 (retail loads after the `fld`, and its unfiltered arm reloads
`[edi]`) and the order of the frame locals. `tools/emu_diff.py
joystick_read_buffered_state` runs 800 cases with 0 mismatches.

2026-12-20 (census 0.979): retail's axis cases 2 to 5 load `events[i].data`
once above the joystickFilter test (`mov ebp, [edi]` at 0x004c349a), as ours
does in every case; only cases 0 and 1, whose result goes to
ApplyAxisDeadZone, read it inside each arm. A probe with FilterAxisSpike
taking `const unsigned long&` gives cases 0 and 1 retail's in-arm reads
(strict 754 -> 827 of 1665 in `tools/match_one.py`), but cases 2 to 5 lose the
hoisted load (aligned 461 -> 417, 1697 bytes); one helper cannot give both
shapes and the bytes do not single out a reference parameter, so it is not
kept. `tools/decl_shift_scan.py` 754 at every k; `tools/shift_score.py` 0.982.

### Behavior and dependency closure

The reader requests up to sixteen 16-byte records using COM slot 10,
`GetDeviceData`, with flags zero. On either input-lost/not-acquired HRESULT
(`0x8007001e` or `0x8007000c`), it calls slot 7, `Acquire`, then retries once
on success. It reuses the first call's count without resetting it. A failed
Acquire reports the **original GetDeviceData HRESULT**, diagnostic source file
and line 317, then returns zero. Other negative results also return zero;
nonnegative results process a positive count and return one.

Every button record queues an event, including repeated unchanged states.
The previous press/release timestamp receives the old corresponding timestamp
before the new record timestamp is stored. Gamepad subtype 4 stores unsigned
DWORD axis values as floats. Other subtypes optionally reject spikes greater
than 10,000 when the previous raw value converts to the current filtered value.
X/Y then use the dead-zone helper; all six axes feed bindings with the existing
Y-option/Z-always direction rules. Raw and filtered values remain separate.
POV records copy their DWORD payload, and unrecognized offsets are ignored.

All imported game providers already exist; the retained test proves their
complete canonical and validation-helper bodies independently:

| Provider | Retail VA | Strict bytes |
| --- | --- | --- |
| ButtonIndexFromOffset | 0x004c2ef0 | 412 |
| ApplyAxisDeadZone | 0x004c3090 | 102 |
| ReportDirectInputError | 0x004bf6a0 | 978 |
| JoystickDevice::FeedAxis | 0x00489c00 | 84 |
| ControlBinding::SetFromAxis | 0x0043cd20 | 104 |
| ControlInterface::QueueEvent | 0x0043cea0 | 82 |
| PCJoystickDevice::Update caller | 0x004c3960 | 172 |

The remaining imports are existing `LpGame` and CRT `__ftol`/`__fltused`.
The fixture compares all **39 bytes** of its linked VC6 `__ftol` with the pinned
retail body at `0x00534a88..0x00534aae` before executing scenarios. Both sides
then execute that actual CRT implementation, including its rounding-control
save/restore and integer conversion. The candidate adds no initializer or EH
section and no extra game-owned dependency.

### Functional build review

[The retained native test](../tests/test_joystick_buffered_behavior.py) passes
**4,520 scenarios**. It compiles the complete standalone candidate separately
with authentic VC6 and proves its full bytes and relocation destinations equal
to the aggregate version. It pins the private image SHA-256, checks all nineteen
direct call sites, three COM sites, three indirect jumps and complete switch
maps, and independently verifies the actual Update caller and source layouts.

Both sides execute the real six game-helper bodies listed above. Observing
wrappers record arguments and whole state, inject callback changes or exceptions,
then call separately compiled unchanged helper source; those helper bodies are
strictly checked, rather than replaced by arithmetic or queue simulations.
Only the private retail reference's audited E8 operands are redirected to these
wrappers or the proven CRT conversion. Production source contains no retail
mapping or dispatch.

The fixture compares complete joystick, game/control, binding/list and scripted
record storage, current global identity, ordered boundary arguments, return
value, FP status and exception/fault state. Initialized local records and count
are compared while their stack lifetime is active, never after return or unwind.
Cases cover counts -2 through 16, success/positive/error HRESULTs, both retry
errors and failed acquisition, all low-byte offsets plus extreme unknown
offsets, repeated button records, timestamps near the DWORD limit, unsigned axis precision edges,
spike thresholds 9,999/10,000/10,001, current/previous equality, four rounding
modes, zero/negative/infinite/NaN scales and maxima, aliased bindings and bounded
queue occupancy. Callback changes include the device, global game/control,
index, subtype, later records and timestamps, count, axis settings and bindings.
Every reached boundary in normal, gamepad, successful-retry and failed-Acquire
paths is tested with a thrown exception. Invalid receiver dependencies also
compare access-violation kind and address. There is no invented cleanup.

Independent assertions check normal axis/binding/POV values, ordered queued
records and both timestamp pairs, unsigned gamepad conversion, sixteen repeated
presses, spike acceptance versus rejection, ignored offsets, and exact
retry/report order and original HRESULT. These supplement source/reference
comparison so identical fixture behavior cannot alone establish the result.

The COM contract is finite: successful calls initialize every returned record;
returned positive counts never exceed sixteen or the supplied capacity. The
script clamps a configured success count to the caller's reduced capacity.
Negative counts exercise the finite zero-iteration branch, with no record reads.
The fixture does not validate oversized counts, success with unwritten records,
queue overflow, physical DirectInput devices, real acquisition or concurrent
scheduling. Callback changes establish sequencing at explicit boundaries only.

The diagnostic filename differs intentionally. Retail passes
`D:\aardvark\VC\krusty2\PCInputDeviceType.cpp`; the test's validation unit
(`tools/unit_source.py`) passes its temporary build path. The fixture validates
each complete expected path before normalizing that one argument in the
transcript, then executes the real reporter, which formats a local diagnostic
buffer. It does not claim that those diagnostic strings are byte-identical.

### Aggregate preservation and reproduction

The test builds a validation unit holding only `AxisAbs`, `FilterAxisSpike`
and the reader, and requires its body and named relocations to equal the
whole unit's compile; only the `__FILE__` literal's mangled name differs.
The extraction history below predates the move into the unit.

Private `work/joystick31/check_extraction.py` and `extraction-proof.json`
compare against commit `6503e588`: both complete aggregate functions (immediate
453 bytes, buffered 1,641 bytes) and all three other nondebug COFF sections retain
their bytes, characteristics and named relocation destinations/addends. Local
compiler label spellings are normalized by section and offset. Only explicitly
recognized `__FILE__` string storage is excluded: the temporary baseline path
ends in `_JoystickBufferedBaseline.cpp`, while the extracted body now names
`JoystickBufferedState.cpp`. Unlike the prior immediate-reader extraction,
this extraction changes the buffered body's diagnostic filename as described
above. No other data, switch table or code section is omitted.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_joystick_buffered_behavior.py -v
```

This is a bounded review of the buffered input operation. It does not establish
complete controller startup, a linked game or a tested race.

Before the game linked, the real build
`work/game-build/build-1vwzypi6/report.json` compiled all 224 translation units.
Adding the reader removed exactly its missing definition, **347 → 346**
unresolved names, without adding any new ones. This does not establish startup,
menus or racing.

## Immediate joystick state

### Identity and complete extent

`PCJoystickDevice::ReadImmediateState` is called at `0x004c39d9` by the
independently strict 172-byte `PCJoystickDevice::Update` at `0x004c3960`.
The retail reader occupies **454 bytes**, `0x004c3790` through `0x004c3955`.
Its three `ret 4` instructions begin at `0x004c37aa`, `0x004c37c5` and
`0x004c3953`; ten following NOPs precede Update. The former 452-byte sample
extent cut the last return instruction. Complete decoding finds only internal
branch destinations, seven direct calls and one indirect COM call, with no
SEH registration or cleanup funclet. No registered calibration target used the
old extent.

Retail RTTI records PCJoystickDevice, JoystickDevice, PCInputDevice and
InputDevice with zero-offset, nonvirtual PMDs. The source's inherited helper
calls therefore use the same primary pointer. This does not establish original
translation-unit ownership.

The reader sits in [PCInputDeviceType.cpp](../src/krusty2/PCInputDeviceType.cpp)
after the buffered reader, in retail order (retail `PCInputDeviceType.cpp`).
Authentic VC6 SP3 `vc6_o2_mt` emits **454 bytes, 453 matching positions**
against the complete 454-byte reference; it is not exact. The forms tried
are listed under [Forms tried](#forms-tried).

The one differing instruction is the release block's `pressed` argument:
retail pushes the zero register (`push ebp`), the candidate pushes eax. The
candidate assigns and copies the new state in one statement
(`int pressed = buttonStates[i].state = state.buttons[i] >> 7;`) and passes
that copy in the release block. The copy stays in eax while the arguments are
loaded, so the release block loads `joystickIndex` and `LpGame` into
ecx/edx as retail does, and the press block and the POV copy follow in
retail's eax, ecx, edx cycle. With `pressed` stored by its own statement VC6
replaces it by 0 after the `== 0` test, whether the argument is written
`pressed` or `0`; eax is then free, every later scratch register is one step
behind and the function is one byte short (453 bytes, 373 matching). Retail
shows both effects at once, the propagated zero and the busy eax; no form
tried gives both.

Before the chained copy, none of these forms moved the register cycle:
- **Pressed value:** `/128`; an unsigned type; casts to uchar, int and uint;
  `(x & 0x80) >> 7`; and a `& 0x80` test (worse, 321).
- **Branches:** `if (pressed)` with the arms swapped (356); `!pressed`; one
  QueueEvent call taking `pressed ? 1 : 0` (341).
- **Previous state:** reading it before `pressed`; dropping the `previous`
  local (368); copying it from the member (369).
- **Stores:** chained timestamp zero stores in either order (369).
- **Locals:** `joystickIndex` and ControlInterface* locals.
- **Loop counters:** one shared `i` for both loops; `i`/`j` declared at the
  top.
- **Probes:** dead int locals at the loop head, in the release block or before
  the loop.
- **POV copy:** a struct copy (371) or unrolled assignments (460 bytes).
- **Axes:** chained axis assignments, for each axis and for all of them;
  unchaining axis 1 (109) or writing it in member form (116) is much worse.
- **With the chained copy:** the release or changed test on
  `buttonStates[i].state`; `!pressed`, `pressed < 1`, `pressed != 1`, a
  `switch`, `if (previous)`, `continue` on no change, a `changed` local; the
  argument as `pressed != 0`, `pressed ? 1 : 0`, `!!pressed`, `pressed & 1`
  (457 bytes), `pressed == 1` (461 bytes) or `buttonStates[i].state`; the press
  block passing `pressed` (433 bytes, one merged call); zero stores from an
  `int time = 0` local, chained, or storing `pressed` (452 matching); a
  ControlInterface* local at loop, changed-block or arm scope.

2026-12-20: `tools/decl_shift_scan.py` 453 of 454 at every k = 0..63;
`tools/register_web.py` one point swap (eax for retail's ebp at +0x164);
`tools/shift_score.py` 0.998. Stays R.

### Forms tried

453 of 454 (454 bytes): the new state is assigned and copied in one
statement (`int pressed = buttonStates[i].state = ...`) and the release
arm passes that copy, which keeps eax busy while the arguments are
loaded and gives retail's ecx/edx, eax/ecx rotation through the loop and
the POV copy. Left: retail pushes the zero register (`push ebp`) for that
argument where this pushes eax. A plain `pressed` local stored by its own
statement is replaced by 0 after the `== 0` test, so eax is free again
(373, whether the argument is `pressed` or 0); the chained copy is not.
Unchanged or worse (2026-11-13): a result local, a subtype local, the
previous/pressed order and either inlined, an unsigned char pressed
(309), joystick index and ControlInterface locals (function, loop or
arm scope), explicit POV stores (460 bytes), a shared loop index,
chained zero stores (369), swapped branches (356), `!pressed` and a
button pointer; and with the chained copy: the release test or the
changed test on `buttonStates[i].state`, `!pressed`, `pressed < 1`,
`pressed != 1`, a `switch`, `if (previous)`, `continue` on no change, a
`changed` local (`!=` or `^`), the argument as `pressed != 0`,
`pressed ? 1 : 0`, `!!pressed`, `pressed & 1` (457), `pressed == 1`
(461) or `buttonStates[i].state`, the press arm passing `pressed` (433,
one merged call), zero stores from an `int time = 0` local, chained, or
storing `pressed` (452).
Round 9 (2026-11-14): the scratch rotation runs on from the axis block
(its last temporary is edx) into the loop. Retail's release arm loads its
arguments into ecx, edx and the press arm into eax, ecx; with a literal 0
VC6 gives eax, ecx and edx, eax, one turn early (373). So retail spends
one more turn before the release arm, and the chained copy only imitates
that. All 373 or worse: the chained copy with a literal 0, the assignment
inside the condition, store then test the member, an empty else, the
subtype test inverted (`== 4`) or a goto around the axis block, `i` or
`axis` at function scope, static inline QueueButton helpers (three
shapes), inline ButtonDown helpers, a `continue` loop body, re-testing
`(state.buttons[i] >> 7) == 0` or `& 0x80` (321-326), a `changed` local
first (328), `if (previous)` (370), pressed before previous (372) and
the member as the argument (348).
Round 15, all 453 or worse (retail's rotation is ecx, edx in the release
arm, eax, ecx in the press arm and edx, eax, ecx, edx for the POV copies):
dead statements take no turn (dead int, member, global or parameter reads
before the loop, in it or in the release arm: 373); the axis block and/or
the button loop as static inline helpers 373; the tail duplicated with a
return in the subtype arm 16 (602 bytes); the two release-time stores
chained, the stored zero as the argument (`releaseTime = 0` or an `int
time` chain) and the times stored from `pressed` 371-372 (451 with
`pressed` as the argument); `pressed` spelled `(b & 0x80) >> 7`, `/ 128`,
through casts or a byte/unsigned/int temporary, reassigned, declared
before `previous` or with the declaration split 373; `previous != pressed`
372, xor/sub compares 332, a `changed` local 328; argument expressions on
the chained copy: `-pressed` 354, `<< 1`/`* 2` 348, `pressed | 0`/`+ 0`
453, `pressed - pressed`, `^` or a comparison 373; release tests `<= 0`
372/452, `< 1` 400/337, `0 == pressed`, `!(pressed != 0)`, `== false`
373/453, `(pressed & 1) == 0` 371/451.
2026-11-28, all 453 unless noted: `const int pressed` on the chained copy
(373 with the store as its own statement, `pressed` or `0` passed), an
`int&` alias of the member in the chain and an `(unsigned char)` cast on
the button byte; one to three dead global probe stores after the release
or press arm's time stores or at the loop head do not move the push
(1-5 differing instructions with the probe stores stripped).

### Behavior and existing providers

A null device returns zero. COM slot 9 receives the device pointer, size 80
and a local DIJOYSTATE-shaped output buffer. A negative HRESULT returns zero;
any nonnegative HRESULT consumes that complete output. The reader does not
initialize the output before the call.

Except for subtype 4, the reader converts six signed axes to floats, stores
the unflipped values at +0x4e4 and feeds the binding lists. Axis 1 is optionally
flipped around its maximum; axis 2 is always flipped. The button loop stores
each high-bit state before comparing its previous value, clears the matching
press or release timestamp pair, and queues changes in ascending button order.
Each event reloads the current global game/control pointer. Four POV DWORDs
are copied without interpretation. The argument is unused.

| Dependency | Retail VA | Complete strict extent |
| --- | --- | --- |
| JoystickDevice::FeedAxis | 0x00489c00 | 84 bytes |
| ControlBinding::SetFromAxis | 0x0043cd20 | 104 bytes |
| ControlInterface::QueueEvent | 0x0043cea0 | 82 bytes |
| PCJoystickDevice::Update caller | 0x004c3960 | 172 bytes |

The native test independently proves these canonical bodies with relocations
resolved. The separately compiled candidate imports only FeedAxis, QueueEvent,
the existing `LpGame` pointer and CRT `__fltused`; it has no static
initializer or EH data. SetFromAxis is a transitive dependency of FeedAxis.
The test also proves the exact retail Update-to-reader call site. No new
provider or alias is needed for these dependencies.

### Functional build review

[The retained test](../tests/test_joystick_immediate_behavior.py) compiles the
whole standalone candidate, the original aggregate and a private native
fixture with authentic VC6. It pins the retail image SHA-256, decodes the
complete extent and checks all seven direct sites plus the slot-9 COM site.
The candidate and aggregate reader have identical complete bytes and named
relocations. Layout probes use the actual headers: device +0x25c, index +0x260,
32 button records +0x264, axis values +0x4e4, binding lists +0x4fc, maxima +0x58c,
POV +0x5d8, total object size 0x5ec, and game control pointer +0x14.

**5,014 native source/reference scenarios pass.** Both sides execute the real
strict FeedAxis, SetFromAxis and QueueEvent source bodies. Observing wrappers
record entry/exit state and permit callback mutations or exceptions; their
compiled helper bodies are separately checked against their complete retail
extents. Only the private reference's seven verified E8 call operands are
redirected to these wrappers. COM uses a scripted device vtable on both sides.
No retail image or dispatch is used by production source.

Comparisons cover the complete joystick, two game/control objects, binding
objects/lists, input bytes, global pointer identity, ordered event arguments,
return value, FP status and failure state at every scripted boundary and exit.
Cases exercise all subtype bytes, positive and negative HRESULTs, all button
byte values across previous states, signed-axis precision boundaries, four
rounding modes, zero/negative/infinite/NaN maxima, optional direction flips,
aliased bindings, nonpositive list counts, arbitrary POV bit patterns and
bounded queue occupancy. Callbacks change the current game, control pointer,
index, subtype, flip bit, later maxima, later buttons, binding lists or queue
count. Every reached boundary is tested with an exception; invalid pointers
also compare AV read/write kind and address. Independent assertions check
axis/binding results, all 32 ordered events and timestamp pairs, gamepad bypass,
unchanged-button suppression, ignored argument, flipped-axis storage, null
device and failed-COM short circuits even with a null game pointer.

The COM contract is deliberately bounded: on success it writes all 80 output
bytes, and on failure it leaves them untouched and unobserved. Success with an
unwritten or partially initialized output is not validated. Queue occupancy
stays within the declared 160-event storage, and positive binding counts stay
within allocated lists. The test does not assert out-of-bounds queue behavior,
real DirectInput acquisition, physical controller behavior or concurrent
mutation. Callback mutation/fault cases establish observable sequencing at the
scripted boundaries, not actual device scheduling. No exception cleanup is
invented; this function has no owned resources or EH registration.

The constructor and registry lookup default `BufferedJoystick` to 1. The
separate [buffered reader](#buffered-joystick-state) has its own reviewed
nonexact implementation. This review establishes only the immediate-input
operation; complete device startup remains unverified.

Before the game linked, the real build
`work/game-build/build-x_vk5ibp/report.json` compiled all 222 translation units.
Adding this reader removed exactly its missing definition, reducing unresolved
symbols from 359 to 358 without adding any. This does not establish startup,
menus or racing.

### Extraction preservation and reproduction

Private `work/joystick30/check_extraction.py` and `extraction-proof.json`
compare the aggregate against commit `ffc9f7e5`: both complete functions
(immediate 453 bytes at that commit and buffered 1,641 bytes) and all three remaining nondebug
COFF sections retain their full bytes, characteristics and named relocations.
The one excluded string section on each side is explicitly identified as the
compiler's absolute `__FILE__` path: `_JoystickImmediateBaseline.cpp` versus
`PCJoystickDeviceNearMisses.cpp`. That difference arises solely from compiling
the private baseline under a different filename; production keeps the original
buffered reader's diagnostic path. No EH, initializer or other data section is
dropped from the comparison.

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_joystick_immediate_behavior.py -v
```
