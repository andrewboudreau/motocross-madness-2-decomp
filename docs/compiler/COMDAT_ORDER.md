# VC6 SP3 COMDAT order within an object

VC6 writes an object's RTTI records (`??_R0`..`??_R4`), vtables (`??_7`) and
vtordisp thunks (`$4` functions) as COMDAT sections. Their order depends on
the order of a sorted array of class records in the front end, C1XX.DLL. The
array's key is the low 14 bits of the class record's **address** in the
compiler's memory, not a hash of a name. So a change anywhere earlier in the
translation unit can reorder the RTTI of classes it never mentions. That
includes a member rename, which appears in no symbol. So can the length of
the source and include paths. The linker keeps each object's order, so
retail's RTTI layout preserves the original unit's order, but it only weakly
constrains the original source.

Measured on 2026-12-19 with `vc6_o2_mt` (`/O2 /GR /GX /MT /Z7`) in three ways:

- by disassembling C1XX.DLL and C2.DLL;
- by reading the front end's keys under a debugger
  ([mcm2tool/vc6_trace.py](../../mcm2tool/vc6_trace.py));
- by checking every object of a `tools/build_game.py` build against the
  traced keys ([tools/comdat_order.py](../../tools/comdat_order.py)).

[tests/fixtures/vc6_comdat_order.cpp](../../tests/fixtures/vc6_comdat_order.cpp)
is the probe. `tests/test_vc6_comdat_order.py` compiles it under the tracer
and checks each part of the rule. `tests/test_comdat_order.py` tests the
checker without VC6. The other probes were scratch units and are not
committed.

The `.bss` walk of [DATA_ORDER](DATA_ORDER.md) is a different mechanism: a
hash of the name decides that walk. Its table and hash play no part here.

## The rule

Confirmed, both from the code and by tracing:

1. **The front end's array.** When a class is defined, C1XX inserts its
   class record into a sorted array, the global `0x104d26c4`. The insert
   function is `0x10422eb4`, which calls `0x10413d09`. The binary search at
   `0x10413c6e` compares `record & 0x3fff` (`and esi, 0x3fff` at
   `0x10413c7c`), unsigned and ascending. A new record goes at the lower
   bound, before the records with an equal key. Among ties, the record
   inserted later therefore comes first.
2. **The front end's vtable walk.** At the end of the unit, the loop at
   `0x10440549` walks the array in index order. For each class with a
   pending vtable it calls `0x1043e7f8` (at `0x10440611`). That writes the
   vtable's initialiser and its RTTI records into the IL in that order. It
   also creates the class's vtordisp thunks. The lists the records go
   through (`0x104d2b18`, `0x104d3ce8`..`0x104d3cf4`, flushed at
   `0x104b59f2`) are append-only, so they keep this order.
3. **The back end.**
   - C2.DLL appends each data initialiser it reads to a FIFO list (head
     `0x1079a1c4`, tail `0x1079a1c8`), so it keeps the front end's order.
   - After each function, the loop at `0x1071e72d` takes the items that
     function made reachable, in arrival order (`call 0x1074ff00` at
     `0x1071e751`).
   - The scheduler at `0x1071db85` visits each unscheduled relocation target
     depth-first, in pre-order. It marks byte `+0x31` with 4 and *prepends*
     a node to the list at `0x107992f8`.
   - The flush at `0x1071e99a` walks that list from its head. So the
     sections come out in the reverse of the visiting order.

What follows from 1 to 3, all checked on objects:

- **Vtables** come out in reverse order of first reference in the code. A
  vtable is written after the first function that references it.
- **RTTI.** The records reached after one function form a group. In it the
  classes appear in **descending key order**, wherever the code uses them.
  Each class's records come as R1 R2 R3 R0 R4, with one R4 per vtable.
  A base class's R0 and R1, if not yet written, come just before the group
  of the class whose visit reached them first, which is the lowest key that
  derives from it.
- **vtordisp thunks** are code that the front end makes in step 2. They
  keep **ascending key order**.

**The key.** The front end allocates from a bump arena in
VirtualAlloc-reserved memory (grow at `0x1040c05f`, committing in
`0x1000`-byte pages). So a class's key is its record's offset modulo
16 KiB, and it depends on every allocation made before the class was
defined. What moves a key:

| Change before the class's definition | Effect on the keys |
|---|---|
| A new identifier | The name is stored inline, in `len + 1` bytes rounded up to 4. Spelling an existing identifier costs nothing. |
| Spelling a member with a new name of another length | Moves the keys of classes defined later by the difference (fixture: `slot` -> `slotslot` +4, -> `slab` 0) |
| Spelling a member with an identifier that already exists | Removes that name's bytes (fixture: `slot` -> `early`, -8) |
| Declarations, globals, includes | Their nodes and names. In a small probe, k extra globals before the classes reordered them at k = 7, 12 and 28. Globals after the classes did nothing. |
| The source file's path and the include paths | Their lengths. The fixture's keys move between scratch folders whose names differ in length, and the game units' keys with the tree's root. That the front end stores each opened path in the arena is inferred. |
| The `/Fo` path, the order of use, the length of a class name | Nothing measured. Class names of up to 60 characters kept the order, while a 100-character name moved it. Order of use and `/Fo` changed no key (tests). |

A class's own record comes before its members, so renaming a member
moves only the classes defined after it.

In real units the shifts are not uniform. In bikerace.cpp, `tickCount` for
Recorder.h's `field_0x04` moved KrustyVCR by +12, exactly the new name's
bytes. It moved DemoDlg by +3204 and other classes by +124, -4096, +17672
and -2380. VCRDlg, defined before Recorder.h, stayed. The likely cause is
allocations crossing arena block boundaries, but it is inferred and was not
traced allocation by allocation. In the fixture, which has no headers, each
shift is exactly the name's bytes.

## Evidence

**Fixture** (`tests/test_vc6_comdat_order.py`, 8 tests):

- The traced front end emits in ascending key order.
- The group of six classes after MakeShape runs in descending key order.
- Every ??_R record is where the rule puts it (4 of 4 batches).
- The six vtables come out in reverse case order.
- The thunks are in ascending key order.
- Reversing the cases changes no key and no RTTI order.
- Each member respelling moves the later keys by the amount given above
  and leaves Shape's key alone.
- A longer source folder moves the keys. An output path elsewhere does
  not.

Across source folders 0 to 120 characters longer, the respelling
deltas were the same.

**The game build** (`python tools/comdat_order.py --build BUILD --jobs 6`)
recompiles each of the 193 units with the build's own command line under
the tracer. Results:

- 210 of 210 RTTI groups are in descending traced-key order. 19 of them
  have two or more classes, among them bikerace's three, dlgprocs' ten and
  krustyui's eighteen.
- 210 of 210 batches have every `??_R0`..`??_R4` record where the rule
  puts it, base records and multiple-vtable classes (CollisionObject,
  SoultreePhysicsObject) included.
- The one object with vtordisp thunks of several classes, SoulTreePhysics,
  has them in ascending key order.
- The 193 traced objects have the same COMDAT order as the build's objects,
  so the debugger does not change the result.

The rule needs the traced keys. It does not predict an order from the
source text alone.

**The path matters.** The keys move with the length of the tree's root
path. The same tree was compiled from roots of 54, 78, 96 and 120
characters; 54 is the main checkout's length, 96 this worktree's. Compared
with the 54-character root:

| Root length | Objects whose RTTI or thunk order differs (of 193) |
|---|---|
| 78 | 8: CollisionObject, OptionProcs, ProCircuitProcs, SelectGamePicProcs, SoulTreePhysics, bikerace, dlgprocs, krustyui |
| 96 | 7: OptionProcs, SelectGamePicProcs, SoulTreePhysics, VisibilityQuadTree, bikerace, dlgprocs, krustyui |
| 120 | 6: OptionProcs, ProCircuitProcs, SelectGamePicProcs, dlgprocs, krustyui, soultree |

Only 10 objects have a group of two or more classes, and SoulTreePhysics
has thunks. Of these 11, only Tire never moved. In bikerace the keys are VCRDlg `0x001c`, KrustyVCR
`0x2210` and DemoDlg `0x3e64` at 96 characters, which gives DemoDlg,
KrustyVCR, VCRDlg. At 54 characters they are VCRDlg `0x101c`, DemoDlg
`0x0998` and KrustyVCR `0x0074`, which gives VCRDlg, DemoDlg, KrustyVCR.
`objproof` COMDAT-ORDER verdicts therefore hold only for the tree they
were measured in.

## What reaches the exe

`python tools/comdat_order.py --exe BUILD` reads the build's map and
`analysis/rtti_classes.json`:

- **The linker keeps the object order.** That holds in 342 of 342
  (object, kind) runs of `??_R0` (in `.data`) and `??_R3`/`??_R4` (in
  `.rdata$r`).
- **Retail and the build agree** in 76 of 93 runs with two or more retail
  records, and in 349 of 412 adjacent pairs. The disagreements are in
  CollisionObject, OptionProcs, ProCircuitProcs, bikerace, dlgprocs and
  krustyui. For example, retail's bikerace locators run BikeRace,
  KrustyVCR, VCRDlg, DemoDlg; this worktree's build runs BikeRace,
  DemoDlg, KrustyVCR, VCRDlg.
- **Retail follows the rule.** Five batches have two or more classes whose
  locators retail binds: bikerace's, and dlgprocs' four. The check takes
  the classes in retail's order and places the base records by the rule.
  All 5 then agree with retail's ??_R0 addresses and with its ??_R3/??_R4
  addresses. The other objects' locators are not all bound.

Retail's `__FILE__` strings give its source folder,
`D:\aardvark\VC\krusty2\` (`0x1665c0` on). Its include paths and its
headers are not known.

## The three kept placeholders

[NAMING](../NAMING.md#fixed-by-retail-but-kept-the-comdat-order) kept
three placeholders because their renames changed COMDAT order. Measured
again on the current tree from copies at the four root lengths:

| Rename | 54 | 78 | 96 | 120 | Why |
|---|---|---|---|---|---|
| RecorderRecordHeader `field_0x04` -> `tickCount` | bikerace | - | bikerace | - | At Recorder.h, `tickCount` is a new identifier; BikeRace.h declares it later. `field_0x04` already exists. So 12 bytes are added to the arena where Recorder.h is read, and every class defined after it moves. At 54 characters DemoDlg moves from `0x0998` to `0x161c`, past VCRDlg's unmoved `0x101c`. That is the swap NAMING records: DemoDlg before VCRDlg in the RTTI. At 96 characters KrustyVCR passes DemoDlg instead. |
| SoultreeContact `field_0x08` -> `localPosition` | - | - | - | - | The keys move: at 54 characters SoultreePhysicsObject +68 and CollisionPoint -224; at 96 characters SoultreePhysicsObject +16. No pair crosses. The thunk order (Object, Character, BaseObject at 96) is kept. The reorder NAMING recorded happened in an earlier tree, or at the root length of the tree it was measured in; the rename is now applied (39 units IDENTICAL). |
| GameObject `field_0x24` -> `typeId` | bikerace | bikerace | - | bikerace | GameObject.h comes early in nearly every unit, so the shift reaches every class after it. The dialog units' groups pack 10 to 54 keys into 16 KiB, so almost any shift makes a pair cross. dlgprocs and krustyui change at all four lengths. |

**What this says about the original names: nothing.** A key is a 16 KiB
residue of the bytes the compiler had allocated when it reached the class.
That count depends on all of the following:

- every identifier before the class, and whether it was new;
- every declaration, header and SDK header before it;
- the paths of all of these.

Our headers differ from the original ones in many identifiers, and our
include structure and build paths differ too. Retail's order does
constrain the original keys, through the descending-key rule that the five
retail batches satisfy. But the keys come from the whole original text and
environment, not from one name. For a pair of dialog classes, a rename
flips the order or keeps it with no relation to whether the name is
original. In bikerace, the 54-character root happens to give retail's
VCRDlg-before-DemoDlg pair and the 96-character root does not, with the
same names. Choosing names, paths or declarations to steer the keys would
be naming for the compiler ([MATCHING](../MATCHING.md)). The three
placeholders stay for the policy reason NAMING gives. This rule explains
why their renames moved the order. It does not decide the names.

## Not established

- Inline functions and other `.text` COMDATs: their order was not
  measured. The rule covers RTTI, vtables and vtordisp thunks.
- Arena block boundaries as the cause of the non-uniform shifts are
  inferred.
- The order among records with equal keys is read from the code. One tie
  was seen, OptGameSettingsDlg and ExitDlg at `0x1cf8` in bikerace. The
  later record, at the higher address, came first, but the two classes are
  not in one RTTI group.
- Whether a fixed build root, chosen to match retail, would reproduce more
  of retail's order. It is not proposed: it would tune the environment to
  the target, not reconstruct the source.

## Reproduce

```bash
export PYTHONPATH="$PWD" VC6_ROOT=...            # Windows: native VC6
python -m pytest tests/test_vc6_comdat_order.py tests/test_comdat_order.py
python tools/build_game.py -j 6                   # objects, mcm2.exe and mcm2.map in work/game-build/build-*/
python tools/comdat_order.py --build work/game-build/build-XXXX --jobs 6 -v
python tools/comdat_order.py --keys work/game-build/build-XXXX bikerace
python tools/comdat_order.py --exe work/game-build/build-XXXX -v
```

`mcm2tool/vc6_trace.py` checks the bytes at the three hook addresses in
C1XX.DLL before it traces. It refuses another compiler build.
