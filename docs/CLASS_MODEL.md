# Class and source evidence

The known retail build has 252 RTTI descriptors, 249 logical class hierarchies
and 271 vtables, including 22 secondary tables. A type can have several Complete
Object Locators. Always use `object_offset`; virtual-base `pdisp`/`vdisp` values
and adjustor thunks are part of the layout.

| Class | Known base/subobject evidence |
|---|---|
| CollisionObject | QuadTreeObject, GraphicsTest; tables at +0, +12 |
| SoultreeObject | QuadTreeObject, GameObject; tables at +0, +12 |
| Tire | CollisionObject, MovingPart, CollisionPoint; +0, +12, +184 |
| Vehicle | Tables at +0, +540, +1472; virtual-base evidence also present |
| Bike | Tables at +0, +540, +1848; virtual-base evidence also present |

## Generated evidence

`make analyze` or the [native setup commands](TOOLCHAIN.md) produce:

| File under `analysis/` | Use |
|---|---|
| `rtti_classes.json`, `vtables.json` | Identities, bases and subobject tables |
| `vtable_overrides.json` | Inherited/overridden/introduced primary slots |
| `class_layout_hints.json` | Observed member offsets and widths |
| `deleting_destructors.json` | 145 recognized wrappers and destructor targets |
| `vtable_thunks.json` | 28 recognized this-adjustments |
| `vtable_write_xrefs.json` | 492 decoded vptr writes; ctor/dtor leads |
| `source_manifest.json`, `source_xrefs.json` | Literal source names and reference candidates |
| `class_dossiers.json`, `analysis/CLASS_DOSSIERS.md` | Joined evidence and source hints |
| `function_manifest.json`, `work_queue.json`, `analysis/WORK_QUEUE.md` | Candidate inventory and priority |

Dossiers/rankings are convenience views. Trace claims back to instructions,
RTTI or strings. The legacy queue's clang validation labels do not include the
VC6 matrix; see [matching status](VC6_MATCHING.md).

## Reconstruction rules

- Primary override comparisons do not establish secondary-table ownership.
- A vptr write can occur in construction, destruction or a member subobject.
  Pair it with wrapper/core evidence before naming a special member.
- A dword load proves width, not int/pointer/handle/enum identity or signedness.
- Shared tiny addresses can reflect inheritance or linker folding.
- A slot holding a 5-byte `jmp` to the base's function is an override that
  only calls the base, folded with identical ones of other classes.
  `tools/audit_game_vtables.py` follows the jump and reads the slot as the
  base's, so only `tools/linked_data_accuracy.py` shows such an override
  missing ([REBUILD_GAPS.md](REBUILD_GAPS.md#linked-data-accuracy)).
- The 107 observed cpp and four header names are embedded-name evidence, not
  a complete original project. Nearby source references do not prove TU ranges.

BaseObject's matched declaration is under `src/krusty2/`. UIControl,
UIMultiState, physics and camera candidates retain offset-based names in
`samples/` until stronger type/ownership evidence exists. Filename skeletons
are generated under `generated/`, never counted as completed source.

```bash
python3 tools/find_class.py UIControl
python3 tools/discover_easy_targets.py --class UIControl
python3 tools/nearest_source.py 0x4703c0
make class-evidence msvc-artifacts manifest
```

## Type census

`tools/type_census.py` counts the descriptors in
`analysis/rtti_type_descriptors.json` and finds their definitions in `src/`.
It sorts every other class, struct or union by shape and evidence, not by
name; the first rule that applies wins:

| Category | Rule |
|---|---|
| com | at least half of its virtuals are `__stdcall`, or a COM type is a base |
| matrix | sixteen floats (`float[4][4]`, `float[16]` or a union of them) |
| vector | three floats, or an empty type derived from a vector |
| view | evidence ties it to an RTTI class, it or a base has virtuals, or its first field is a vptr |
| plain | anything else |

View evidence names the class: an RTTI base (`rtti_base`), virtuals named
like that class's slots at the same indices (`slot_names`), a member bound at
one of its slot functions (`slot_va`), a key bound at the same address as its
member, or naming the type where the other key names the class (`same_code`),
the same in a `link_aliases` pair (`link_alias`), or a pointer cast from it
(`cast`). Functions of 16 bytes or less and addresses shared by several
classes are skipped as linker folds. A tie is strong inference at best: the
type stands for that class (or a base of it), not member by member.

Current counts: 252 descriptors, 249 with a complete object locator
(GR_PixelString, GroundFogableObject and MovingPart only as bases). 247 are
defined in `src/`, each once, NullManager and SphereManager only in a
`.cpp`. The five CRT classes (`type_info`, `exception`, `bad_cast`,
`bad_typeid`, `__non_rtti_object`) are not. The 496 other names, each
defined once, are 22 views (21 tied to 14 RTTI classes; HitOwner to none:
[NAMING.md](NAMING.md#remaining-views-w6-t4) gives each one's reason), 30 COM (22 under
the DirectX 7 SDK's interface names, the Zone's ZoneScoreInterface, and
the units' own copies GuiDirectDraw, GuiDirectDrawClipper,
TerrainComObject, TerrainDirectDraw, TerrainDevice, ParticleDirect3D and
ParticleComObject: [ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#directx-interfaces)),
35 vector, 4 matrix and 405 plain records. Eleven plain records are named or commented
like views: a hint only.

```bash
PYTHONPATH=. python tools/type_census.py [--json work/inventory/types.json]
```
