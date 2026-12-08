# Character primary virtual defaults

`src/krusty2/Motnctrl.cpp` defines five individually identified default
methods as ordinary empty C++ definitions, after Character's destructor. They
reproduce complete retail bodies under authentic VC6 SP3, with no imports, data,
initializers, assembly or retail dispatch. The unused argument types remain
unproven. Shared return instructions alone do not establish method identity.

The unit is provisional (the class's unit). All five bodies are identical-code
folds at `0x00464e80`/`0x00464e90`, inside FollowCam.cpp's span, so their
addresses carry no ownership and their place in the file is unknown (each
group keeps an `//! order` tag). Motnctrl.cpp holds every other out-of-line
Character method, the constructor `0x004a6780` that stores the primary table,
and the primary table itself (`??_7Character@@6B0@@`). Until W4 U5 the five
were defined in a file of their own, `CharacterDefaults.cpp`.

| Primary slot | Existing source method | Retail VA | Complete bytes |
| --- | --- | --- | --- |
| 0 | `BuildModel()` | 0x00464e90 | 1, `ret` |
| 2 | `CaptureRestPose()` | 0x00464e90 | 1, `ret` |
| 3 | `CaptureFramePoses(MotionPoseList*)` | 0x00464e80 | 3, `ret 4` |
| 9 | `CopyModelFrom(int)` | 0x00464e80 | 3, `ret 4` |
| 10 | `DumpNodeTransforms()` | 0x00464e90 | 1, `ret` |

The one-word cleanup is decoded evidence; `int` remains the existing provisional
argument type. No argument or receiver memory is accessed. Existing slots 4, 5
and 6 already have separate source definitions and are unchanged.

## Individual identity and call boundaries

The raw retail primary table at 0x00555318 has COL 0x0055d7d8, literal RTTI name
`.?AVCharacter@@`, and object offset zero. Its five entries identify these
defaults separately. The actual Motnctrl object emits those same five decorated
method references in `??_7Character@@6B0@@`. Character's GameObject virtual-base
table is distinct, at 0x005552a8 with object offset 416. Raw base descriptors
record Character's PMD as `(0,-1,0)` and GameObject's as `(0,4,4)`.

The complete strict 335-byte Character constructor at 0x004a6780 writes the
primary table through `[ebx]` at 0x004a67af. Its `ret 8` includes the existing
hidden most-derived flag; that constructor interface is not the callbacks'
interface. The complete strict 145-byte slot 1 at 0x004a6930 calls primary slots
0 and 2 during motion setup, through `[edx]` and `[eax+8]` respectively.

D3DIMSoultreeCharacter's primary table at 0x00551530 has its own literal RTTI
and zero-offset COL. It overrides all five entries with 0x00445a70, 0x00445fc0,
0x00446110, 0x00445ec0 and 0x00446520. Its GameObject virtual-base table is at
0x005514c0, object offset 532. The retained test checks these raw identities and
the distinct emitted derived primary references. No inheritance, vtable or class
declaration changes are needed for the new definitions.

## Validation and source linking

`tests/test_character_defaults.py` passes **76 strict checks**: the five
complete bodies and every registered strict body in Motnctrl and
D3DIMSoultreeMotnctrl. COFF auxiliary extents independently report 1 or 3 bytes;
the bodies have no relocations, so none reads a vptr, a virtual-base table, an
argument or storage. The test also checks the retail padding after each full
return body, four raw tables, the two actual primary tables and the
constructor/motion-setup instructions above. It does not construct a
Character, execute its full lifecycle or test racing. (While the five had a
file of their own, a native fixture linked that object and called each one
4,902 times on prepared storage; Motnctrl.obj does not link on its own, and
the bytes settle the same question.)

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_character_defaults.py -v
```
