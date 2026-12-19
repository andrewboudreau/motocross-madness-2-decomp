# VC6 SP3 data order within an object

VC6 places an object's uninitialised and dynamically initialised data in
the order of a walk over its global symbol table, not in declaration order
and not alphabetically.
The bucket comes from a hash of the identifier. A rename can therefore move
a static even when no code changes (objproof's BSS-ORDER). Initialised data
keeps definition order.

Measured on 2026-12-19 with `vc6_o2_mt` (`tools/compile.py --profile
vc6_o2_mt`) on about 400 synthetic objects of 2 to 1500 symbols, read from
the COFF symbol tables. The hash was then found in the compiler's lexer.
[tests/fixtures/vc6_data_order.cpp](../../tests/fixtures/vc6_data_order.cpp)
holds a probe of each `.bss` and `.data` row, and
`tests/test_vc6_data_order.py` compiles it and checks the layout.
`tools/data_order.py` predicts an object's `.bss` order from its symbol
names (`tests/test_data_order.py`). The other probes were scratch units and
are not committed. The order of RTTI, vtable and thunk COMDATs is a different
mechanism, keyed by addresses in the compiler's memory rather than by a name
hash: [COMDAT_ORDER](COMDAT_ORDER.md).

## The rule

| Data | Section and order | Probes |
|---|---|---|
| No initialiser, or a dynamic one (a constructor, a call): file statics, globals, `extern "C"`, class statics, local statics and their `$S` guards | `.bss`, in walk order: buckets ascending; within one bucket, the symbol declared last first | random sets of 10 to 1487 names, exact; a mixed 240-symbol object, exact |
| A constant initialiser that is all zero (`= 0`, `= NULL`, `= 0.0f`, `= {0}`, `= false`, `= 1 - 1`, even `= -0.0f`) | `.bss`, after all walked data, in definition order | 200 statics, 30 to 40% of them zero, with and without functions between them |
| Any other constant initialiser | `.data`, in definition order, whatever the linkage or scope | 300 statics; 130 globals, statics, class and local statics |
| An uninitialised global in a C file | a COMDEF (section 0, value = size): the linker places it, not the object | |

What is hashed:

| Symbol | Hashed text | Table |
|---|---|---|
| File static `_x`, global `?x@@3HA`, `extern "C"` `_x`, C static | the identifier `x` | global, 1024 buckets |
| Class static member `?x@C@@2HA` (access codes 0 to 2) | the decorated name | global, 1024 buckets |
| Local static `_?x@?1??f@@YAHXZ@4HA`, guard `_?$S1@...` | the decorated name without the leading `_` | global, 1024 buckets |
| Namespace variable `?x@N@@3HA` | the namespace's name in the global table, then `x` in the namespace's table | 256 buckets |

A namespace's variables are emitted as one block, where the namespace's own
name falls in the walk, in the order of the namespace's table. The type,
size, storage class (static or extern) and declaration order do not move a
symbol between buckets. Because a local static's decorated name contains its
type, renaming the pointee type moves the static; this is the KrustyUI
`shadow` move in [NAMING](../NAMING.md).

The bucket is the lexer's identifier hash folded to 16 bits:

```python
h = 0
for c in text.encode():                  # unsigned 32-bit arithmetic
    h = ((h << 2) + (h >> 4) + c) & 0xffffffff
bucket = ((h >> 16) ^ (h & 0xffff)) & 0x3ff   # & 0xff in a namespace table
```

The tie order: the symbol entered in the table later comes first. A symbol
is entered at its first declaration, so an `extern int b;` before
`int a; int b;` makes `a` the later one. A class static is entered at its
declaration in the class body, and a local static where it is defined.

Alignment in `.bss` and `.data`: scalars take their natural alignment (char
1, short 2, int and float 4, double and `__int64` 8). Arrays take at least 4
(`char b[1]` is 4-aligned), and 8 when their elements take 8. A struct of 8
bytes or more is 8-aligned, of 4 to 7 bytes 4-aligned. A 2-byte struct is
2-aligned, and 1- and 3-byte structs are 1-aligned. So a 12-byte `Vector3`
takes 16 bytes in a run of them.

## Evidence

Confirmed, by measurement:

- **The bucket and walk.** 1910 neighbour comparisons over 39 sets of 50
  random identifiers of 1 to 24 characters. Every neighbour pair that VC6
  put in one bucket has equal computed buckets, and every other pair is in
  ascending bucket order. A pair shares a bucket when its order flips with
  its declaration order. Ten random sets of 10 to 1487 names (ties
  included) are predicted exactly, symbol for symbol.
- **The key.** Static and extern globals, C and C++, and int, float,
  double, char, arrays and structs give the same order for the same names.
  Class statics, local statics and namespace members fit only the keys in
  the table above.
- **Real objects.** All 93 `.bss` sections with two or more symbols in the
  193 objects of `tools/build_game.py` are in walk order. All 22 `.data`
  sections whose symbols could be found in their unit's `.cpp` are in
  definition order.
- **LIBCMT.** 23 `.bss` sections in VC6's LIBCMT.LIB hold two or more
  symbols. 4 are in plain walk order. In 17 the walked statics, if any, are
  followed by constants that VC98/CRT/SRC defines as zero (`= NULL`, `= 0`,
  `SIG_DFL`, `= { 0 }`), in definition order. getqloc.c's
  `pfnGetLocaleInfoA = NULL` follows eight walked statics, for example, and
  winsig.c's five `SIG_DFL` and `0` statics keep source order. Five of the 17
  (wcrt0, wincrt0, wwincrt0, wtmpfile, crtmbox) were read by hand: the first
  four include crt0.c or tmpfile.c. 2 (undname, fpinit) have no source on
  the disc.

Confirmed, by reading the compiler (C1XX.DLL; C1.DLL has the same loops):

- The identifier loops (0x1040d7ab, 0x1040d81d, 0x10430565 and others)
  compute `h = (h >> 4) + h * 4 + c` (`shr ecx, 4; lea esi, [ecx + esi*4];
  add esi, edx`).
- The identifier lookup (0x1040c59c) uses `h & 0x7ff` for its own
  2048-bucket table, and stores `(h >> 16) ^ (h & 0xffff)` in the record's
  low word.

Inferred: the code that keeps the 1024- and 256-bucket tables and walks
them was not located. The table sizes and the walk come from the
measurements alone. That a namespace is entered at its first opening was
measured for a namespace opened before its members' other definitions only.

Ruled out: alphabetical order; declaration order (it only breaks ties);
size, type and linkage; the decorated name for globals; the base-4
polynomial `h * 4 + c` modulo a bucket count. That polynomial puts `ae` and
`ba` in one bucket, as VC6 does, but also `jy` and `pa`, which VC6 keeps
apart (the `h >> 4` term). No modulus up to 100000 fits it to 300
three-letter names. The full hash without the fold, `h & 0x3ff`, fits names
of up to five characters only.

Precompiled headers: a `/Yu` user lays out header statics in reverse
registration order instead
([PRECOMPILED_HEADERS](PRECOMPILED_HEADERS.md#rules-vc6-sp3-o2-measured)).
Creators and plain compiles follow this rule.

## Retail

`tools/linked_data_accuracy.py` gives retail VAs for the bound `.bss`
symbols of 90 objects with two or more of them. Retail's order is the walk
order of the original names (or ends in a tail of zero constants), so it
tests names, not the rule. No retail object has names known to be
original, so the rule itself is checked on VC6 and LIBCMT only. With the
current names, 7 of the 90 objects are
in retail's order. Six of them have two symbols; the seventh is cursor.obj,
with five. Over the pairs of named symbols (vectors and placeholders left
out), 518 agree with retail and 490 do not, about what invented names give.
The current names carry almost no information about the original ones.

Every retail Math3D set is laid out ZAxis, Zero, XAxis, YAxis
([PRECOMPILED_HEADERS](PRECOMPILED_HEADERS.md#conclusion)). The vectors have
`$E` initialisers in `.CRT$XCU`, so they are walked and cannot be part of a
zero tail. So the
original names satisfy bucket(Z) <= bucket(Zero) <= bucket(X) <= bucket(Y),
equal only in reverse declaration order. The source names give Zero 40, ZAxis
146, XAxis 689 and YAxis 953, so `kVec3ZAxis` and `kVec3Zero` cannot both be
original (bikerace.cpp, EcoSystem.cpp and LightEmitter.cpp use them too).
XAxis and YAxis fit.

### The kept placeholders (2026-12-19)

The 27 names that [NAMING](../NAMING.md#fixed-by-retail-but-kept-bss-order-2026-12-19)
keeps as placeholders are checked here against retail's order of their
objects. A name conflicts with a neighbour when their buckets are in the
other order. Neither name of a conflicting pair need be original, so a
conflict says only that the two cannot both be. A symbol at the end can
also escape a conflict if it was a zero constant: from the first such
symbol on, retail keeps definition order. This is evidence about the
original names, not a lever for choosing new ones
([MATCHING](../MATCHING.md)).

| Object, retail order | Name the evidence gives (bucket) | Conflicts in retail's order |
|---|---|---|
| AuralScape: ZAxis, Zero, ListenerPositions, XAxis, YAxis, `s_listenerDistances`, EmitterCount | `s_listenerPositions` (768) | `kVec3XAxis` (689), which is walked, so no tail removes it; also `s_listenerDistances` (278) and `s_nextEmitterSerial` (99), unless they are zero constants |
| | `s_nextEmitterSerial` (99) | every other name before it; it fits only as a zero constant (`= 0`) |
| bikerace: ZAxis, Zero, XAxis, YAxis, Static578e8c | `s_lastTickTime` (926) | `kVec3YAxis` (953) only, unless it is a zero constant |
| EcoSystem: ZAxis, Zero, XAxis, `g_EcoSystem`, `s_geometryRenderTicks`, `s_renderPeak`, YAxis, `s_renderTicks`, `s_prepareGeometryTicks`, `s_prepareGeometryPeak`, 59aefc, 59af00, `s_geometryDrawn`, `s_billboardsDrawn`, 59af0c, 59af10, 59af14 | `s_texturesPreloaded` (357) | kVec3XAxis, kVec3YAxis, 4 named statics before it, and the candidates `s_viewMatrix` and `g_detailLevels` |
| | `s_viewMatrix` (59) | kVec3ZAxis, XAxis and YAxis, 5 named statics, `s_texturesPreloaded` |
| | `s_geometryBlockCount` (1012) | the candidates `g_preloadedTextureCount` and `g_detailLevels` only |
| | `g_preloadedTextureCount` (564) | kVec3XAxis, kVec3YAxis, 5 named statics, `s_geometryBlockCount`, `g_detailLevels` |
| | `g_detailLevels` (87) | the three vectors, 6 named statics, 3 candidates |
| TrackOverlay: ZAxis, Zero, XAxis, YAxis, 68a440, 68a444, 68a448 | `s_showEndTimer` (974) | `g_showDriveForceScale` and `s_airborneSpeed` after it; fits the vectors |
| | `g_showDriveForceScale` (576) | `s_showEndTimer`, kVec3XAxis, kVec3YAxis |
| | `s_airborneSpeed` (611) | the same three |
| TrackOverlay, racesnd, SceneManager, TypeRegistry: the four vectors | `kVec3ZAxis` (146), `kVec3Zero` (40) | each other, in all four objects |
| | `kVec3XAxis` (689), `kVec3YAxis` (953) | none among the vectors. In TypeRegistry `g_TypeRegistryInstance` (603, a constructed object, so walked) follows them; in TrackOverlay the two candidates above do |

The candidates of one object cannot all be original under the walk alone.
EcoSystem's five come out 357, 59, 1012, 564, 87; they could all be zero
constants, since a tail may begin anywhere after YAxis. TrackOverlay's three
come out 974, 576, 611. That set fits if `g_showDriveForceScale` and
`s_airborneSpeed` are zero constants, which nothing here tests.

The placeholders' own positions follow the rule. All 27 sit in the build
where their placeholder names put them (93 of 93 sections). Each candidate
moves its symbol under the rule, so the rule accounts for all 27 BSS-ORDER
verdicts. EcoSystem's `g_detailLevels` is reported as CHANGED only because the
move shifts the offsets of the other symbols. The placeholders spell retail
addresses, not the original names, so their buckets match retail's order
only by chance. That happens in bikerace, in TrackOverlay's three flags (742,
762, 766) and for AuralScape's ListenerPositions. It does not happen for the
EcoSystem placeholders or for any object's vector placeholders.

## Reproduce

```bash
export PYTHONPATH="$PWD" VC6_ROOT=...            # Windows: native VC6
python -m pytest tests/test_vc6_data_order.py tests/test_data_order.py
python tools/build_game.py -j 6                   # objects and mcm2.exe in work/game-build/build-*/
python tools/data_order.py $(find work/game-build/build-XXXX/objects -name '*.obj')
python tools/linked_data_accuracy.py --build work/game-build/build-XXXX --retail "$MCM2_EXE" --out work/linked-data
python tools/data_order.py --retail work/linked-data/report.json -v --object TrackOverlay.obj
python tools/data_order.py --retail work/linked-data/report.json --object bikerace.obj \
    --rename s_UnknownStatic578e8c=s_lastTickTime
python tools/data_order.py --names kVec3Zero kVec3XAxis kVec3YAxis kVec3ZAxis
```
