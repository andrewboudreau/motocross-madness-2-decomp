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
  Its [functional review](JOYSTICK_IMMEDIATE_STATE.md#functional-build-review)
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
    Its [functional review](JOYSTICK_BUFFERED_STATE.md#functional-build-review)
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
own ([JOYSTICK_BUFFERED_STATE.md](JOYSTICK_BUFFERED_STATE.md),
[JOYSTICK_IMMEDIATE_STATE.md](JOYSTICK_IMMEDIATE_STATE.md)).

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
[functional review](DEVICE_BUTTON_QUERY.md#functional-build-review) uses the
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

`tests/test_input_provider_connections.py` checks all six complete strict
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

`tests/test_race_tree_connections.py` checks the full caller/providers and all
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
