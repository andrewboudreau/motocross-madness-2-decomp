# Scene reader callbacks

`src/krusty2/SceneManager.cpp` defines the six logging calls the Scene readers
make. Every definition is an ordinary empty C++ body compiled with authentic
VC6 SP3 and the normal `vc6_o2_mt` profile. Each emitted function matches its
complete three-byte retail body, including stack cleanup. The bodies have no
imports, runtime data, initializers, or code/data relocations.

| Existing declaration | Retail entry | Complete behavior | Direct calls |
| --- | --- | --- | ---: |
| `LogParameter(const char*, const char*, const char*)` | `0x004de580` | `ret 12` | 25 |
| `LogParameter(const char*, const char*, float)` | `0x004de580` | `ret 12` | 12 |
| `LogParameter(const char*, const char*, int)` | `0x004de580` | `ret 12` | 9 |
| `LogParameter(const char*, const char*, const Vector3*)` | `0x004de580` | `ret 12` | 1 |
| `LogDefaultParameter(const char*, const char*, const char*)` | `0x004de580` | `ret 12` | 2 |
| `LogMessage(const char*)` | `0x00464e80` | `ret 4` | 29 |

Each return is followed by thirteen NOPs before the next entry. There are no
receiver or argument reads, logging calls, output writes, or returned-value
assignments. The reconstructed definitions therefore add no such effects.
They remain separate functions: the shared retail return address does not prove
that the original methods were identical. Names (tier 3), overload grouping
and the `LogDefaultParameter` distinction remain provisional.

## Owner

`SceneCallbacks.cpp` defined the six alone until W4 U5 (2026-12-08) merged it
into SceneManager.cpp, which defines them ahead of Scene's constructor with
`//! order` tags. Both retail bodies are identical-code folds that place no
owner: `0x004de580` sits in QuarryStuntEvent.cpp's code and `0x00464e80`
inside FollowCam.cpp's span, and many classes' empty methods share them.
The evidence is the class's unit (provisional): SceneManager.cpp defines
Scene's constructor and its other methods, the eleven readers that make
these calls among them. Scene's vtable does not hold the six (they are not
virtual). The objects' code is unchanged: SceneManager.obj gains the six
COMDATs and nothing else.

## LogDefaultParameter

ReadEnvironment (`0x004ebfc0`) reports a texture name it read with
LogParameter and one it fell back on with LogDefaultParameter. Both bind to
the empty body `0x004de580`. Were both calls to one function, VC6 would
cross-jump them; retail keeps them apart, as calls to two functions the
linker folded would be ([SCENEMANAGER.md](SCENEMANAGER.md#views-declared-in-scenemanagerh)).
SceneManager.cpp tags the definition `//! codegen`.

## Receiver and call evidence

Scene's primary vtable is `0x0055786c`, with COL `0x0055ecc8`, object offset zero,
and literal RTTI name `.?AVScene@@`. Parsed Scene, GameObject, and BaseObject
relations all have PMD `(0, -1, 0)`. The complete 338-byte Scene constructor at
`0x004ea660` preserves its incoming ECX in ESI, calls GameObject on that same
pointer, writes the Scene vtable to `[esi]` at `0x004ea6f7`, and returns ESI.
The native fixture also checks Scene's `0x8cc` size and zero-offset GameObject
conversion.

The regression checks all 78 actual COFF call relocations against decoded retail
destinations in eleven complete readers: ReadVector, ReadColor, ReadLight, ReadFog,
ReadEnvironment, OpenResourceFiles, ReadStaticModels, ReadSounds, Load, CountObjects,
and CountTextures. Each saves the incoming primary Scene pointer and restores it to
ECX at these direct call boundaries. All 52 registered SceneManager bodies,
including its constructor and these eleven readers, remain full strict matches.

Six representative instruction sequences independently check the argument
shapes. The callers push section/key/value or one formatted-message pointer;
the float occupies one four-byte stack slot, the integer example is a masked
flag, and the vector example passes the pointer loaded from the scene-light
record. No float-to-double promotion or secondary-object adjustment is added.
For example, ReadLight calls the string form at `0x004eb623`, vector form at
`0x004eb6c7`, integer form at `0x004eb70d`, float form at `0x004eb961`, and
message form at `0x004ebb76`; ReadEnvironment calls the separately declared
folded form at `0x004ec3c3`.

## Native validation

`tests/test_scene_callbacks.py` compiles SceneManager.cpp, and a copy of the
six definitions taken from its text after the class header, which it links
with `tests/fixtures/scene_callbacks.cpp`. It verifies the six strict bodies
in the unit and in the copy, the unit's 54 other cases, the 78 call
boundaries, and **36,864 native calls**: 256 storage patterns, eight argument
patterns, three receiver arrangements, and six methods. Every call checks the
complete prepared Scene-sized storage and adjacent guards. Receiver arrangements
are prepared raw storage, a no-access page, and null; arguments include null,
prepared storage, and unreadable pointers. Unexpected memory access is a test
failure. The eight float arguments are finite bit patterns; this is not a
floating-point exception-context test.

These are deliberately bounded tests of the emitted no-access bodies, not
constructed C++ Scene lifetimes, an executed scene loader, or a working game.
The full retail matches establish each return instruction's behavior; native
execution checks the actual source-defined calling boundaries. Other unresolved
scene/game dependencies remain outside this slice.

Before the game linked, the isolated real build `build-l12kgew3` compiled 240
translation units and removed exactly these six unresolved names, **290 to
284**, with none added.

```powershell
$env:PYTHONPATH = '.;tests'
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest test_scene_callbacks -v
```
