# VC6 operand order and equal-cost register choice

What VC6 SP3 (the calibrated `/O2` profile of `tools/compile.py`) does with
the two operands of a commutative operation when both cost the same, and
why the result sometimes moves when unrelated declarations are added to a
header. Measured with small probe translation units (reproduction at the
end); every statement below is backed by a probe unless marked as open.

Two separate mechanisms are involved:

1. **Operand order** (`fld a; fmul b` versus `fld b; fmul a`, `[base+index]`
   versus `[index+base]`, which operand is the destination of `add r, r`)
   is deterministic. It follows the *age of the operand's leaf node* in the
   function's intermediate code, not the written order, not identifier
   names, not declaration order.
2. **Load scheduling and register assignment** of two independent
   equal-priority loads is a tie-break that depends on where the function's
   nodes land in the compiler's symbol arena. That position moves with the
   number (not the names) of symbols declared earlier in the translation
   unit, with a period of 32 units (64 typedefs). This is the header
   sensitivity seen in TrackGame slot 1. It changes which register gets
   which value, not the operand order, and it is rare: a scan of every class
   (c) near miss and of 971 registered functions found two sensitive
   functions.

## 1. Operand order

### 1.1 Written order and reassociation

- `a * b` and `b * a` compile identically in every probe; so do `*a + *b`
  and `*b + *a`, `p[i]` with the parameters swapped, and so on.
- Chains are reassociated: `x * y * z`, `x * (y * z)` and
  `v->x*w->x + v->y*w->y + v->z*w->z` are all flattened, and the flattened
  terms are emitted in reverse source order (`z, y, x`). Explicit
  parentheses are honoured: `zz + (xx + yy)` keeps `(xx + yy)` as a unit and
  emits `yy, xx, zz`. This is why squared lengths need
  `z*z + (x*x + y*y)` to reproduce some retail orders.

### 1.2 The leaf-age rule

For a two-operand commutative operation whose operands are both leaves (a
memory operand or a value already on the x87 stack), VC6 loads first the
operand whose leaf node is **newer**. Leaves are created in the order the
intermediate code is generated:

| operand kind | when its leaf is created |
|---|---|
| parameter, `this` member | at function entry, so always oldest; among parameters the *first* parameter counts as the newest (`v->y * w->z` loads `v->y`; `*a * *b` loads `*a`) |
| local variable (`float a;`, `V v;`, `V* p;`) | at its first reference in the body: a store, an address-of (`fill(&a)`) or a read. The declaration itself does not count (`float b, a;` versus `float a, b;` changes nothing) |
| global, member through a pointer, array element | at its first *arithmetic* use in dominating order. Passing it as a call argument (`ext(v->y)`) or taking its address (`fill(&v->y)`) does not create the leaf; a use inside a branch that does not dominate the operation does not count either |
| member of the same base, both new | the larger displacement first (`v->y * v->z` loads `z`; `a[1] * a[2]` loads `a[2]`; `far` members beyond 127 bytes before near ones; declaration order and names irrelevant, measured with unions) |

Probe evidence (operand loaded first is listed):

| probe | result |
|---|---|
| `float a, b; fill(&a); fill(&b); return a * b;` | `b` (newer); with the fills swapped `a`; with only the declarations swapped still `b` |
| `a = ext(1); b = ext(2); ... a = b + a` in a later block | `b`; with the stores swapped `a` |
| `float t = v->z; fill(&t); return v->y * v->z;` | `v->y` (z already has a leaf); with `t = v->y` first, `v->z` |
| `t = w->y; ... u = v->y; ... v->y * w->y` | `v->y` (referenced later); reversed, `w->y` |
| `t = w->far1; u = v->y; v->y * w->far1` | `v->y`: reference order overrides the displacement class |
| `if (c) { t = v->z; } u = v->y; v->y * v->z` | `v->z` (the branch does not dominate) |
| `ext(v->y)` or `fill(&v->y)` before `v->y * v->z` | `v->z` (no leaf was created) |
| `x * q` in a member (`x` this member, `q` parameter) | `q`; `y * v->y` loads `v->y`; after `t = v->y` it loads `y` |
| `a * g` (local, global) | `g` (created at the product); `g * q` loads `g`; `v.z * q` loads `v.z` |
| `V* a = get(1); V* b = get(2); a->y * b->z` | `b->z` (assigned later), independent of declaration order |
| `v->next->y * w->z`, `a[i] * a[0]` | the operand that needs an address computation (`v->next`, `a[i]`) |

Retail use (MoveBox `0x00428db0`, exact): a pointer argument copied into a local
pointer (`const Vec3* point = center;`) before an inline transform makes its members
newer leaves than matrix elements already used by earlier rotations, so each product
loads the point component first.

Register-sized integers follow the same order: `*a + *b` loads `*a` into the
destination register first; for `s.availPhys + s.availPageFile` the member
with the larger displacement is the destination (`add <pageFile>, <phys>`)
in every state of the tie-break of section 2.

### 1.3 A scalar on the x87 stack times a vector

`out->x = v.x * s; out->y = v.y * s; out->z = v.z * s;` with `s` the result
of a call (in `st(0)`):

- `fld v.x; fmul st(1)` (component first) when the components were not
  referenced before, or only as call arguments, or only inside an inlined
  helper that received the vector by value or by reference (`lensq(v)`):
  their leaves are created at the products, after the call.
- `fld st(0); fmul v.x` (scalar first) for every component that was used
  earlier in an arithmetic expression of the same function body
  (`l = v.x*v.x + v.y*v.y + v.z*v.z`, `l = v.x + v.y + v.z`, `l = v.x * 2.0f`
  only for `x`), i.e. whose leaf is older than the call. In this form the
  last product of the group consumes the scalar (`fmul v.z`).
- A scalar stored to memory first (`fillf(&s)`) is the newest leaf and loads
  first (`fld s; fmul v.x`) for all three components.
- The converse for one component: copying it into a local after the call
  (`float nx = n.x; n.x = nx * inv;`) makes that local the newer leaf, so it
  loads first (`fld nx; fmul st(1)`) while the other components keep the
  scalar-first form. This made Tire `0x00515c90` exact; the spellings
  `n.x * inv`, `inv * n.x`, `c.x * inv` and inline float helpers did not.
  In a loop the same works with a vector copy made in the body after the
  scalar's leaf (`ParticleVec3 g(step.x, step.y, step.z);` before
  `v + (n - i) * g`): the DirtChunk, DirtSpray and Spark emitters' slot 10
  (`0x004b8f40`, `0x004b9460`, `0x004b99a0`) became exact with it.
  The copies work inside an inline helper too: Tire's UpdateContactPatch
  (`0x005135f0`) scales its slip vector through a helper that copies `v.x`
  and `v.y` into locals (`fld mem; fmul st(1)` for both, `fmul v.z` last);
  copying all three components or none gives the scalar-first form.
  ManagedTextureGroup `0x0050ef70` needs a local for each member that must
  load first: `u` for `width * u` and a per-axis `uScale` copy for
  `(uScale + pageOffsetU) * width` (one shared `scale` local is CSEd and
  breaks the frame).
  A freshly computed scalar is the newest leaf and is duplicated for the first
  product (`fld st(0); fmul v.x`): Tire's ApplyDrive (`0x00514170`, 560 to
  565) writes `r.x = a / b * v.x;` and then multiplies copies of `v.y` and
  `v.z` by a named `a / b` (`fld mem; fmul st(1)`), as retail does; the
  quotient as an expression in all three products gives the duplicate form
  for all of them.
- Storing the result vector: when an inline helper writes `r.x = v.x * s;`
  .. and returns `r` into a member, VC6 stores x and y before spilling the z
  product (`mov [edx+4]; fstp tmp`). Computing the three products into
  locals first and then filling `r` gives retail's order (`fstp tmp; mov
  [edx+4]`): Tire slot 1 (`0x00515b50`, 305 to 312) and UpdateContactPatch
  (with the same form for `a + b`). The converse holds for products stored
  straight into memory: TireBuildFrame (`0x00515880`, 522 to 622) wrote row
  0 as three float locals stored into the matrix; computing them into a
  CollisionVec3 local first makes VC6 spill the z product through the stack
  and store x and y last, as retail does.

So "a scalar is loaded first when it is a local of the inlined helper"
(docs/PHYSICS_VALIDATION.md) is the same rule: the helper's `k` is the newest
leaf. Bike slot 76 (`v.x *= (s = ...)`) makes `s` newer than `v.x`; a named
`s` first makes `v.x` the newer one.

### 1.4 What the rule does and does not explain

- Track `0x005179f0` (`length = fromStart + length`): retail loads `fromStart`
  first. A dead `float length = 0.0f;` at the top of the function gives `length`
  its leaf before `fromStart` is computed, so `fromStart` is the newer leaf and VC6
  emits `fld fromStart; fadd length`; the function is exact with it (927/929
  without). The init is inferred from the order, not seen in the bytes. Moving the
  `length = toEnd` store up instead folds `toEnd` away and changes the frame.
- Code that the optimiser removes still creates leaves: SoultreeObject
  WorldToLocalDirection `0x004fd710` inverts its matrix copy with the rigid
  inverse of WorldToLocalPoint. Nothing reads the translation row, so VC6
  emits only the transpose, but the row's products read `m._11` before `v` is
  copied, and retail's `fld v.x; fmul m._11` follows. A bare transpose leaves
  `m._11` untouched and loads it first.
- MatrixUtil `0x004a1a50`, Bike slot 54 and the
  particle emitters' normalisations (`fld st(0); fmul` on the first
  component only) are not reproduced by any reference-order change tried
  (loop update order, `for` forms, term order, by-value helpers, helper
  copies). Their retail order needs a leaf history the candidates do not
  produce; the inlining of copies is the likely missing piece (an inlined
  by-value parameter is a fresh set of leaves).

## 2. Scheduling tie-break and the declaration count

### 2.1 Reproduction on TrackGame slot 1

`TrackGame::Startup` (`0x00520ab0`, slot 1) adds
`status.availPhys + status.availPageFile`. Retail and the registered source
give

```
mov edx, [esp+0x24]   ; availPageFile
mov eax, [esp+0x1c]   ; availPhys
add edx, eax
```

Prepending unrelated declarations to trkgame.cpp (before its includes)
gives, for some counts,

```
mov edx, [esp+0x1c]
mov eax, [esp+0x24]
add eax, edx
```

The destination is still the register holding `availPageFile`: the operand
order is unchanged, the two loads are issued in the other order and the
first-issued load takes the first free register. Which counts flip it:

| prepended declaration | flips at n = | weight (units) |
|---|---|---|
| `int f(int);` | 3..6 and 35..38 | 1 |
| `int f(int, int, int);` | 2, 3 and 18, 19 | 2 |
| `void f();`, `typedef int T;`, `extern int v;`, `int v;`, `static int v;`, `typedef int* T;`, `struct S;` | 5..12 | 0.5 |
| `enum { E = n };` | 3..6 | 1 |
| `struct S { int a; };` | 1, 8, 15 | about 4.5 |
| `struct S { int a, b, c, d; };`, `class C { public: int m(int); };`, `typedef struct { int a; } T;` | 1, 6/7, 14, 17/20 | 5 to 6 |
| comments, `#define`s | never | 0 |
| a function *definition* before the file | always (its symbol, parameter and locals count; the body's size does not) | |

So the quantity is a count of symbol-table entries: half a unit per symbol
(typedef, variable, function, parameter, enumerator, member), about four
units per class type, and the pattern repeats every 32 units. Identifier
names and their lengths do not matter (`z0`, `dummy0` and 80-character
names behave alike). The flip window is four units wide, which is the
distance between the two nodes whose relative position the tie-break
compares; a window appears wherever a pool boundary falls between them.
Removing the tail of the function (everything after the memory check)
leaves the flipped form at every count, and keeping only the tail moves the
window and makes a third form (`ecx` instead of `edx`), so the default state
is set by the rest of the function and the arena only perturbs it.

The same shift does not move the small two-operand probes of section 1 at
any count (0..70 typedefs), nor the x87 operand order of the near misses
below.

### 2.2 How rare it is

`tools/decl_shift_scan.py` compiles a file with 0..63 prepended typedefs
(0..31.5 units, one full period) and reports each bound function's strict
score at every count. Run over the near misses of class (c)
([VC6_FRAME_LAYOUT](VC6_FRAME_LAYOUT.md#applied-to-the-scan-of-every-near-miss))
whose files compiled standalone with the default include paths (81 functions
in 78 files) and every other bound function of those files (1356 functions,
1252 of them exact at every count):

- no near miss becomes exact at any count; every one keeps the same score
  at all 64 positions;
- one function changes score: BikeRace `0x00419970` (a partial, 1376 and
  1382 of 13322 bytes);
- TrackGame slot 1 is the only known exact function that flips (exact at
  0..4 and 13..63 typedefs, flipped at 5..12).

Header sensitivity is therefore not the cause of the class (c) near misses;
they are source-form differences under the deterministic rules of section 1.

### 2.3 Practical consequences

- After editing a shared header, re-run the calibration; if a function
  regresses with a register swap of two equal loads, scan it with
  `tools/decl_shift_scan.py` to see its windows, and prefer declaring new
  types in the file that uses them (as EventManager.cpp does).
- Adding or removing declarations to move a near miss into a window is not a
  fix: the scan shows no near miss that has one.
- Terrain slot 14 (`0x00506220`) is a second exact function in this class.
  Defining MemTagStack once for both header trees added about 11 units
  before it and swapped its two tick loads (3171 of 3173 bytes). The windows
  were `(0, 21)` and `(51, 63)` typedefs before the change and `(29, 63)`
  after it. Function definitions count too, so moving `Terrain::~Terrain`
  (`0x005079f0`) from before slot 14 to its retail position after
  SelectQuality (`0x00507960`) restored it with no other source change. The
  new windows were `(62, 63)`, `(0, 1)` and `(4, 38)`. At 28aaba41 (NAMING.md
  Wave 18) the whole Terrain object is unchanged only at 63, 0, 6, 7, 15..18,
  20, 21, 26 and 27 typedefs, so a header edit that moves its count by +1
  (one member) or by -16 (an eight-member struct) swaps the loads. Function order that follows retail addresses is the defensible lever
  here; padding declarations are not.
  Including D3DConstants.h in Terrain.cpp (to spell its render-state
  arguments) swaps the loads again (3171 of 3173). Adding the
  `D3DTSS_TEXCOORDINDEX` enumerator the calls pass restores them, but an
  enumerator picked because it lands the count in the window is the
  padding this section rules out, so Terrain.cpp keeps its numeric
  Direct3D arguments (deferred 2026-11-28; the other six units that took
  the include are neutral without it).
- ManagedTextureGroup::DrawSelection (`0x0050ef70`) worked the same way. Before
  the shared GUI declaration consolidation, removing EventManager.h from
  TrackGame.h produced 1838 bytes, with windows `(17, 25)`, `(29, 39)` and
  `(44, 53)`. Moving FitTexturesToBudget (`0x0050d800`) and its inline helper
  before the comparators restored it in that composition, with windows
  `(58, 63)`, `(0, 4)`, `(9, 18)` and `(46, 54)`.
  The composed GUI declarations changed this again. The current consumer
  includes Game.h and TrackGameGlobal.h: it only uses Game's testKey and
  display fields, so it does not need derived TrackGame or GUI declarations.
  TrackGame RTTI COL `0x0055f8e0` proves its nonvirtual Game base has offset
  zero. Explicit casts preserve each read of the existing singleton pointer.
  With that narrower dependency, retaining the earlier helper placement after
  DrawSelection restores all 15 strict cases, including its full 1834 bytes.
  This uses no padding declarations and leaves control flow, type layouts
  and compiler flags unchanged.
- The number of files a unit includes is an input too. `src/krusty2/core/`
  holds three headers that duplicate canonical ones: its `GameObject.h` and
  `MemTag.h` only include the canonical header, and its `DebugAlloc.h`
  repeats the canonical one without `DebugCalloc`. Spelling the canonical
  headers directly instead (the same declarations) swaps two stack loads in
  PCStartupDlg::AddCircuitRow (`0x004d59a0`, 747 of 756) and changes three
  test fixtures; done one header at a time, each change also moves
  BikeRace::CreateRacers (`0x00419970`). The
  preprocessed text differs only by the forwarder's own lines and file
  markers. Adding one empty header to ProCircuitProcs.cpp restores
  AddCircuitRow; two or three empty headers do not. Dropping `DebugCalloc`
  from the canonical header instead fails to compile the nine units that
  call it, so the three headers stay (W4 U2).
- A unit's RTTI COMDAT order (`??_R0` to `??_R4`) also follows the build
  environment. ProCircuitProcs.cpp from an unchanged tree reorders them
  when the tree's root path is longer, or when one empty `/I` folder is
  added, while its code stays identical. objproof reports COMDAT-ORDER. The
  linked accuracy reports skip RTTI, so their counts do not move. Some
  `??_R0` descriptors and the data after them in the same object move by a
  few bytes in the linked `.data`.

### 2.4 Function-local definitions and x87 term order (period 32)

A second count, separate from the file-level count above, moves the x87 term
order of a reassociated sum. This was a controlled probe of D3DIMSoultreeShadow
slot 27's shape (2026-10-20):

```cpp
struct M { M() {} float _11, ..., _44; };   // 16 floats
struct Cam { char pad[0xec]; M matrix; };
void GetMatrix(M* out); int Test(const float* m);
static inline void Product(M* out, const M& a, const M& b)
{ out->_11 = a._11 * b._11 + a._12 * b._21 + a._13 * b._31 + a._14 * b._41; /* 16 rows */ }
int Slot(Cam* cam)
{
    /* k dummies here */
    M local; M m; GetMatrix(&local);
    const M& view = cam->matrix;
    Product(&m, local, view);
    return Test(&m._11);
}
```

The probe records the sequence of `fld`/`fmul` operands for k = 0..135 dummies.

- **Initialised dummies change the order.** `int dN = N;`, `float dN = 0.0f;`
  and `const M& dN = cam->matrix;` all change it, and so does
  `int dN; dN = N;`. All of them are dead and emit no code. Each one is one
  unit. The int and float dummies give identical orders at every count; the
  reference dummies differ at a few counts.
- **The period is exactly 32 from k = 22 to k = 96.** Every k in that range
  gives the same order as k + 32. Below 22 some counts differ from their
  k + 32 partner (1-4, 7, 9 and 15-21); from k = 97 the k + 32 partner
  differs again. 70 counts give 22 distinct orders.
- **Only dummies placed before `M local` count.** `local` is the aggregate
  that holds the `a` leaves. Dummies have no effect anywhere else: between
  `M local` and `M m`, after the declarations and before the call, between
  the call and the product, or after the product.
- **Some forms have no effect at any count.** These are uninitialised
  declarations (`int dN;`), file-scope typedefs placed before the file
  (section 2.1's arena count), and the same probe without the call/local
  structure (a plain `out = a * b` over pointer parameters).
- **Live global stores (`g[N] = 0;`) are not periodic.** They move the order
  in steps of 3 to 5 stores, because they add code and tuples.
- **Dummies inside the inline helper are inconclusive.** They change the order
  up to k = 34 and then stop (the expansion budget changes), so the probe
  does not settle that case.

The model this supports is strong inference: the age of a local aggregate's
field leaves depends on that local's definition index modulo 32. This is
consistent with leaves being ranked by a bit position in 32-bit set words.
Uninitialised and unused locals seem to be dropped before that numbering;
dead initialised ones are not. Consequences:

- This is a real source lever, but not a readable one. A near miss whose
  term order depends on it needs a different number of real initialised
  locals before the operand aggregate. Unused dummies are not a fix. Two
  near misses depend on it: D3DIMSoultreeShadow slot 29 `0x00446c30` and
  SoultreeBounds `0x004fd340`. In both, the count windows (0..31 at the top
  of the function, plus helper counts) reach neither exact form, so neither
  is unlocked: their remaining pairs need another lever.
- Two exact counts that differ by 32 are the same state, so searching
  k = 0..31 (plus the transient below 22) covers every reachable order.
- The k + 32 transient below 22 and the break at 97 are not explained. The
  break may be a 128-entry limit, since the function has about 30 other
  definitions.

**PoseRotation `0x004a7fd0` (2026-11-13): used locals count too.** This
Motnctrl near miss (samples/physics/motion) is the first row the
local-definition count has made exact with no dead code:

- Extra initialised locals 0..7 before the axisZ block give 1089, 1089,
  1087, 1097, 1113, 1121, 1113, 1097 of 1121. Here the period is 8, not 32.
- Used locals count the same as dead ones, so the exact form uses five named
  constants for the function's own literals: `minCosine` and `maxCosine` for
  both `ClampFloat` calls, and `identityX/Y/Z` for the identity vector.
- Initialised int, float, pointer and `const float` locals count. These do
  not: uninitialised locals, static locals, local typedefs, empty blocks,
  locals of inline helpers, prototypes, and file-scope typedefs (flat over
  k = 0..17).
- A local counts only if it is defined before the expression it influences.
  Five locals after the `from`/`to` references give 1105.
- Reference aliases (`const Vec3& from = a->axisZ;`) are path-specific: they
  fix the axisZ cross but cost the axisY path.

The bytes prove the count (five, mod 8), not which locals retail had. Other
five-local sets match equally, so the named constants are provisional. Where
a dead-local scan of another row reaches exact, try naming that function's
literals, or other values it really uses, before ruling the row out.

**Broad scans that closed no row.** Dead initialised `int` locals (0..40) at
function top, over about 45 near-miss rows (2026-11-11): no row improved. A
sweep of initialised-local counts k = 0..15 across about 90 physics, race and
camera rows is flat for most; where it varies it is mostly period 8, and it
never fixed scheduling (push order, `sub esp`, store placement).

## 3. Redundant parentheses around a product

VC6 keeps a redundant pair of parentheses as a node of its own, and that
node changes the x87 schedule (and sometimes the operand order) of the
operation that consumes it. Writing `(a * b) - c * d` instead of
`a * b - c * d` is therefore a source-form difference, not a cosmetic one.

### 3.1 The cross-product copy

Probe (vc6_o2_ml, `static Vec3 s_axes[15]`, Math3D.h's Vec3):

```cpp
inline Vec3 C(const Vec3& a, const Vec3& b)
{ Vec3 r; r.x = a.y * b.z - a.z * b.y; r.y = a.z * b.x - a.x * b.z;
  r.z = a.x * b.y - a.y * b.x; return r; }
void f() { s_axes[6] = C(s_axes[0], s_axes[3]); }
```

Each component is stored to a temporary (`fstp [tmp.x]`) and copied with
integer moves while the next component is computed. Without parentheses
VC6 fills the slot after the second `fmul` with the whole copy:

```
fld; fmul; fld; fmul; mov ecx, [tmp.x]; mov [dst.x], ecx; fsubp st(1)
```

With the first product parenthesised (`(a.y * b.z) - a.z * b.y`, or both
products) the `fsubp` comes between the copy's load and store:

```
fld; fmul; fld; fmul; mov ecx, [tmp.x]; fsubp st(1); mov [dst.x], ecx
```

Parentheses around the second product only, around the whole difference,
a constructor-built result, member/`operator[]` access, an out pointer,
by-value parameters, a separate assignment and D3DVECTOR from the VC6
headers all give the first form; /G3, /G4, /G5, /GB, /Op, /Oa, /Ow, /QIfdiv
and the data alignment of the vectors do not move it (/G6 gives a third
schedule).

Retail has the second form at 82 sites of this shape in .text and the
first at 3 (none of them a cross-product copy); with `faddp` instead of
`fsubp` the counts are 0 and 25, the unparenthesised form, which matches
the dot products being written without parentheses. Functions that became
strict exact with the parenthesised form: BoxOverlap `0x00424ab0`,
SetAxesPtr `0x004fbd70`, RotatingShock::SolveContact `0x004fac60`,
SoultreePhysics slot 4 `0x005013d0`, Vehicle slot 35 `0x0040c540` and
FollowCamera slot 46 `0x004654e0`; Wrecker `0x00532580` gained 21 bytes.

### 3.2 Effects on operand order and other instructions

- The parenthesised product can also change the leaf order of the
  surrounding terms: SoultreePhysics slot 4's cross products (constructor
  form) load `a3` first in every term only with `(a.y * b.z) - a.z * b.y`;
  with both products parenthesised 15 bytes differ.
- Math3D.h's CrossProduct needs both products parenthesised for
  PhysicsRigidBody slot 11 `0x004cc630`: the second pair places the
  `lea edx, [esp+0x3c]` of an argument before the torque term's `fsubr`.
  The first-only form leaves that one instruction four places later; every
  other function using CrossProduct scores the same with either form.
- A sum is affected the same way: QueryDot written
  `a.z * b.z + (a.x * b.x + (a.y * b.y))` moves the store of a copied
  component after the inner `faddp` (`mov eax, [tmp]; faddp; fld; fmul;
  mov [dst], eax`), which makes PointInTriangle `0x004278d0` exact; the
  functions that need the `(y + x) + z` grouping keep their bytes.
- Parentheses do not fix the operand-order near misses whose leaves come
  from earlier statements: Camera slot 29 `0x0042eb10` (64 per-component
  placements), Vehicle slot 34 `0x0040c4c0` (256 placement and operand-order
  forms of the y and z terms; slot 35, same helper, is exact) and Wrecker
  `0x00532580` (16 forms applied to all three components).
- The node is not limited to products: `x -= ((float)fmod(x, 100.0));`
  issues an unrelated byte load (`mov al, [esi + 0x153f]`, the next
  statement's test) before the `fsubr`, as retail does; without the extra
  pair the load follows it. KrustyBike `0x00495ff0` became exact with it.
- 4x4 product term order is not a parenthesisation effect. Wrecker slot 10
  `0x005306e0` (one term pair of `_23`): every permutation and bracketing
  of `_23` (528 forms) and of each other single element (11 bracketings
  each) scores at most the plain sum; uniform bracketings of all 16
  elements lose 30 to 700 bytes and the heavier ones exceed the inline
  budget. D3DIMSoultreeShadow slots 27/29 (`0x004468f0`, `0x00446c30`):
  no uniform form of the 16 sums (24 term orders x 11 bracketings x
  product parentheses) beats the plain one; slot 27 alone is reached with
  a non-natural term order in `_21` plus a bracketed `_23`, but slot 29,
  which inlines the same helper, then differs in four rows, so no single
  helper text serves both.
- A greedy search that wraps one product or `(float)` cast at a time in
  redundant parentheses, run over every physics near miss up to 2600
  bytes (111 functions), found no other exact function; gains elsewhere
  were a few bytes and not kept.

### 3.3 Search over the non-physics near misses

Every render, track, camera, race, game, UI and net near miss whose
difference is term order or instruction placement in arithmetic was
recompiled over the parenthesisations of the differing expression (all
bracketings, term orders and parenthesised products; coordinate descent
where the product of the choices is large).

- Exact: TriangleNormal `0x004a11e0` (the squared length in NormalizeVector
  written `z*z + ((x*x) + (y*y))` makes the offset dot load `normal` first;
  of the 64 placements in the constructor-built cross product, exactly those
  with four parenthesised products match, so the count of nodes acts like
  the arena tie-break), ViewMatrix `0x004a1500` (member-stored cross product
  with both products of each component parenthesised places the integer
  column copies, 646 -> 740; the row-3 dots then need `z + (x + (y))`) and
  RadarOverlay slot 23 `0x0051bb60` (`(mapRadius / 180.0f) / zoom` moves the
  fld/fmul/fidiv before a dead test: division nodes behave like products).
- Improved: VehicleCamera `0x0052c030` 1221 -> 1233 (same NormalizeVector
  form), `0x0052c510` 813 -> 817 (`(x*x) + y*y + z*z`), Track `0x00516ef0`
  1023 -> 1032 (a doubly parenthesised factor `((b->x - a->x))` reorders one
  of six inlined edges), TrackOverlay `0x0051c4f0` 321 -> 334 (masked),
  Wrecker `0x00531740` 768 -> 772, BikeRace `0x00417ed0` 2800 -> 2804.
  BikeAI `0x0040e510` 1846 -> 1865: the walk's segment lengths through the
  `((x*x) + y*y) + z*z` helper already needed by `0x0040d200` move the named
  segment copy's z store from before the first faddp to after the z*z product;
  `(y*y)` gives the same, `(z*z)`, a flat sum and z- or y-first sums do not.
- No change: Camera slot 29 `0x0042eb10`, MatrixUtil `0x004a1a50` (6208
  forms), Wrecker `0x00531da0`, `0x00532580` and slot 10 `0x005306e0`,
  FollowCamera `0x00465720` and `0x004650e0`, Griddraw `0x0047e600`
  (exact since with the leaf-age rule of 1.2: the two minimums copied
  into locals before the extent products),
  EventManager `0x0045d480` and MorphBastardModifier `0x004a33b0`
  (D3DIMSoulTree `0x00444140`, also unmoved by them, is exact with the
  centre sum written per component). D3DIMSoulTree slot 12 `0x00443aa0` reaches
  826/832 only with a different bracketing per matrix element.
- Integer and address arithmetic never changed: Griddraw `0x00481300`
  (exact only through a named `j = row * 16` row offset, not by any
  operand order) and `0x0047e430` (`a + (b + c)`, `(a + b) + c`,
  parenthesised terms),
  PCTextureMap `0x004c8550` (the imul order, 432 forms) and D3DIMSoulTree
  `0x00440d40` (`&p->groups[j]`, `p->groups + j`, `(p->groups) + j`). The
  parenthesis node matters for the x87 expressions only.

## Reproduction

Probes (compile with `tools/compile.py --compiler vc6`, disassemble the
object with capstone; `tools/disasm_fn.py` or the scratch `probe.py` of the
session):

```cpp
struct V { float x, y, z; float pad[100]; float far1; };
void fillf(float*); float ext(int); int cond(int);
float a_yz(V* v)            { return v->y * v->z; }                       // fld [v+8]
float m_y_far(V* v, V* w)   { return v->y * w->far1; }                    // fld [w+0x19c]
float r1(V* v)              { float t = v->z; fillf(&t); return v->y * v->z; }   // fld [v+4]
float s3(V* v, V* w)        { float t = w->y; fillf(&t); float u = v->y; fillf(&u);
                              return v->y * w->y; }                        // fld [v+4]
float u3(V* v)              { if (cond(1)) { float t = v->z; fillf(&t); }
                              float u = v->y; fillf(&u); return v->y * v->z; }   // fld [v+8]
float dl1()                 { float a, b; fillf(&a); fillf(&b); return a * b; }  // fld b
float dl3()                 { float a, b; fillf(&b); fillf(&a); return a * b; }  // fld a
float t4(V* v, V* w)        { return v->x*w->x + v->y*w->y + v->z*w->z; } // z, y, x
float t5(V* v, V* w)        { return v->z*w->z + (v->x*w->x + v->y*w->y); } // y, x, z
```

TrackGame slot 1 window (needs `$VC6_ROOT`, `$MCM2_EXE`):

```bash
python3 tools/decl_shift_scan.py src/krusty2/trkgame.cpp \
    src/krusty2/trkgame.bindings.json --include src/krusty2 \
    --fn 0x520ab0:Startup@TrackGame --kmax 63
# 0x520ab0 ...: exact only at some k (scheduling tie-break); scores [245, 584]; exact windows [(0, 4), (13, 63)]
```

A near miss (no window, same score at every k):

```bash
python3 tools/decl_shift_scan.py src/krusty2/MatrixUtil.cpp \
    src/krusty2/MatrixUtil.bindings.json --include src/krusty2 \
    --fn 0x4a1a50:ProjectPoints
```

## Remaining uncertainty

- The leaf-age rule is an empirical description of the backend's value
  numbering; the exact pass (local CSE with dominance, or a per-block leaf
  table re-created at joins) is not identified. The "branch does not count"
  observation rests on one probe shape.
- Parameters count as newest-first among themselves (the first parameter
  loads first) while locals count newest-last; a by-value struct parameter's
  members behaved like locals in one probe (`v.x * q` loads `v.x`) and like
  parameters in another (`v.z * w.x` loads `w.x`). Inlined helpers with
  by-value parameters create fresh leaves for the copy; how their age
  compares with the caller's leaves was not measured.
- The arena model (half a unit per symbol entry, four units per class, a
  32-unit period) is inferred from flip windows only; the unit's size in
  bytes and the data structure doing the pointer comparison are unknown.
- The flattened-chain emission order (reverse source order) was measured for
  three-term chains of leaf products; longer chains and mixed chains were
  not.

## Integer index order in strength-reduced loops (Griddraw 0x0047e430, 0x00482b40)

`g_gridEdges[g_gridRow17[z] + x]` with `x` the inner loop variable compiles to
`mov edx, esi; add edx, [ebp]` (x first), retail's `mov edx, [ebp]; add edx, esi`
(row offset first) needs the inner loop to run on a copy of the starting x
(`for (int n = x; n <= 16; n += step)`). In `0x00482b40` the row also goes
through a pointer (`int* r = &g_gridRow17[z]; i = *r + n`) and `z` is
initialised before `zEnd` (the scheduler then emits `zEnd` first). Worth
trying on other `[base+index]` / `add r, r` order near misses.

## Control-flow source shapes (measured while matching PCAudio, Net, Pixtrans and BackgroundImage)

- Retail's unrotated loop exit (`jge exit; jmp top`, with the return block between the
  loop and the following code) comes only from a guarded do-while:
  `int i = 0; if (n > 0) do { ... } while (++i < n);`. `for` and `while` loops, with or
  without `break`/`goto`, are rotated. (`while (1) { if (done) break; ... }` keeps a
  top-tested loop instead, see FontTexture.)
  A loop with a count test at the head and a different exit test at the bottom
  (`cmp i, count; jge exit` at the top, `fcomp t, limit` as the back edge) is
  `for (t = t0, i = 0; t <= limit; t += step) { if (i >= count) break; ...; i++; }`
  (KrustyBike `0x00414370`: aligned 1092 -> 1157 of 1302 against the
  `while (1) { ...; i++; t += step; if (t > limit) break; }` spelling, which keeps
  the heads but not retail's `t <= limit` back edge); `for (i = 0; i < count && ...; i++)`
  rotates it.
- A trailing `return X;` after an if-block merges with an earlier identical return, so
  failure paths jump back to it; `goto failed` or an early return emits a second copy.
- An error check folded into a later combined test (`if (r < 0 && r != E)` covering two
  calls) sends its failure through that test's blocks; giving each call its own early
  failure test and `goto failed` reproduces retail's separate error blocks and its zero
  register compares (NetworkInterface::ConnectUsingLobby `0x004ab960`, 146 -> exact).
- `if (!Play()) return 0;` in one branch and `else if (!Play()) goto failed;` in the other
  are cross-jumped into one tail. Writing both as `goto failed` keeps them apart: the first
  keeps its own epilogue and returns Play's zero from eax without `xor eax, eax`, and the
  second falls into the shared `failed` block (Sound::PlayWithOptions `0x004bc6b0`, 238 ->
  exact, measured inside PCAudio.cpp).
- In a switch whose cases differ only in a string pushed for one call, VC6 hands each case's
  `lea r, [esp]` the next of eax, ecx and edx. Cases whose register matches the final
  block's are cross-jumped into the shared tail (`push string; jmp`). If the wrong cases
  are merged, check the case count against retail's decision tree before trying other
  forms: a missing `case 2` shifted that rotation in the DirectInput error reporter
  `0x004bf6a0` (518 -> exact).
- A helper written as a macro reproduces retail's address recomputation where the same
  helper as an inline function keeps the destination in a register (PCAudio's sound
  name copy).
- `new` of a class whose constructor is defined earlier in the same unit and cannot throw
  needs no EH frame, so such a function only gets retail's frameless prologue when
  compiled inside its own unit.


## Source shapes measured on the physics class (c) near misses

- A vector normalised or scaled through an inline helper loads every component first
  (`fld v.x; fmul st(1)`) only when the argument is an operator temporary
  (`Normalized(a - b)`, `Normalized((a + b) * 0.5f)`); a named local built component by
  component (`Vec3 d; d.x = a.x - b.x; ...` or `Vec3 m(s.x * 0.5f, ...)`) keeps `x`
  scalar-first (`fld st(0); fmul [x]`). Bike slots 54/55.
- A switch whose cases each assign their own source (`dst = a; break;` per case) is
  tail-merged into one copy with the source in a scratch register; selecting a source
  pointer in the cases and copying once after the switch gives a different register plan
  and late callee-saved pushes. Tire `0x512e80`.
- A value read into a local before an if/else stays in its own register; the same member
  expression written inside both branches is CSEd into a register freed by the branch
  test. D3DIMSoultreeCharacter slot 4.
- `switch (n) { case 0: case 1: break; case 2: ...; default: ... }` lets VC6 send `n < 0`
  straight to the default block; the equivalent `if (n < 0 || n > 1) { if (n == 2) ...`
  re-tests `n == 2`. QuadTree `0x4dd600`.
- `while (1) { p = member; if (!p) return 0; ... member = member->next; ...;
  if (!member) return 0; }` gives retail's bottom `je exit; jmp top` whose target reloads
  the member; a guarded do-while on a local cursor jumps past the reload. QuadTree
  `0x4dd600`.
- A scan written as a guarded do-while with the found action inside (`if (cond) { ...;
  return; }`) places the action after the unrotated back edge; the same scan as a `for`
  loop with the action inside gives the rotated `jl top` form. Retail uses both in
  neighbouring functions (Vehicle slots 18/19 versus 20).
- A clamp through a by-value inline helper (`min(v.x, 15.0f)`) keeps the value on the x87
  stack across the compare (`fld; fcom; jne; fstp st(0); fld c`); the in-place forms
  `if (!(v.x < c)) v.x = c` and `v.x = v.x < c ? v.x : c` reload or spill it. Vehicle
  slot 19.
- A two-sided clamp written as two one-sided by-value helpers, `AtMost(AtLeast(x, lo), hi)`,
  homes the intermediate in a frame slot (`fst [m]; fcomp lo; ...; fld [m]; fld [m]; fcomp
  hi`), and a limit read from memory (`AtLeast(d, q->maxFall)`) is first copied to a frame
  temp with integer moves (`mov eax, [ecx + 0x10]; mov [t], eax; fcom [t]`). One helper
  with both compares keeps the value on the x87 stack. Bike slot 89 `0x406ae0`.
- Identical tails written out in each branch (`case 9: ...; tail; break; case 10: ...;
  tail; break;`) are cross-jumped: the fall-through branch keeps its copy and its own
  epilogue, the other branch jumps into it. A shared `goto` label or a tail after the
  switch places one copy after both branches instead. UIScrollCtl slots 55/60
  (`0x474880`, `0x4749f0`).
- Retail's three separate `EnableImeInput` call sites (one per value) come from
  `if (a && !strcmp(a, s)) f(0); else f(1);`; passing the condition as one argument
  computes it into a register first. GUIUser `0x487870`.
- Two `if (Blt(...)) goto failed;` branches with one `failed: return 0;` keep both tests
  as branches; `if (x) return 0;` followed by `return 1` becomes `neg/sbb/inc`, and two
  identical branch bodies are merged. GameCursor slot 15 `0x43ed40`.
- `if (w >= limit) w = limit;` with `int limit = p->w - 2;` emits `sub reg, 2`; the
  repeated expression `p->w - 2` is CSEd as `add reg, -2`.
- `int count = list->rowCount; int page = list->lastPageRowCount; f(g(count - page))`
  loads the subtrahend into ecx where `int rows = a - b;` (or the inline expression) puts
  it into a callee-saved register. UIDDLScrollBar slot 57 `0x479710`.
- Identical bodies written as separate cases (`case 3: body; break; case 6: body;
  break;`) are merged into one block, but the merge happens after register assignment,
  so later cases keep the alternation of the unmerged form; `case 3: case 6:` shifts it.
  SoultreeMaterial::ApplyRenderStates `0x4ff180`.
- The register that caches a repeated constant follows the constant's first use in the
  source: `field_0x30 = 1;` written first keeps 1 in ecx and places the vptr store
  between the -1 and 1 stores. BackgroundImage constructor `0x403d50`.
- `x*x + y*y + z*z` as one expression squares z first whatever the parenthesisation or
  accessor; retail's x, y, z order comes from accumulating one square per statement
  (`l = x*x; l += y*y; l += z*z;`). MPBikeRiderDlg slot 29 `0x4f78a0`.
- A transformed point goes the other way. CollisionObject::GetWorldBounds `0x436100`
  emits the z, y, x products either way. Only the one-expression form
  `r.x = v.x*m00 + v.y*m10 + v.z*m20 + m30` lets VC6 group the unrelated integer zero
  stores and the `pop edi/esi` where retail has them (727 -> 798 of 804; the Vec3 row
  assignments below made it exact).
  `r.x = v.z*m20; r.x += ...` scatters them. The same holds for a call's argument push:
  SoultreeObject::RotateAboutPoint `0x4fd1f0` became exact (302 -> 334) once its first
  point transform was written `x*m1j + (z*m3j + y*m2j) + m4j` per row instead of
  accumulated, which moves the second SetPosition's `&p` push after the z row's products.
- One `return frameList[currentFrame];` at the end, with each branch only updating the
  index, is copied into every exit and indexes through `mov ecx, eax`; early
  `return frameList[--currentFrame]` forms index with eax. UIAnim::Advance `0x472fe0`.
- `-x < 0 ? 0 : -x` compiles to the branch-free `mov edx, 0; neg; sets; dec; and`;
  `x < 0 ? -x : 0` compiles to branches. UIControl slot 39 `0x470f10`.
- Testing `sum + term > limit` before `sum += term` loads the term into its own
  register; `sum += term; if (sum > limit)` adds straight from memory.
  UIListBox::UpdateScrollBars `0x477bc0`.
- `atan2` of two components of an inlined `Vec3` temporary (`Vec3 d = a - b;`) keeps a dead
  duplicate of the x argument around `fpatan` (`fld st(0); fxch st(2); fxch st(1); fxch st(2);
  fpatan`) only when the call sits in a parenthesised cast or a double expression, and the
  form decides where the duplicate is popped: `(float)(atan2(d.x, d.z)) - yaw` pops it right
  after `fpatan`, before the yaw `fsub` (retail KrustyBike `0x0048e280` and the two head-turn
  sites of slot 102 `0x0048eea0`); `(float)(atan2(d.x, d.z) - yaw)` pops it after the `fsub`;
  `(float)atan2(d.x, d.z) - yaw`, `atan2(...) - yaw` and separate float locals for the two
  components give a plain `fpatan`. `(float)(x)` and `(float)x` differ only here: for `sqrt`,
  plain doubles and products the parentheses change nothing.
- Leaves belong to the variable an expression goes through, so an inline helper's parameter
  hides the caller's earlier references. Bike slot 72 `0x00405db0` normalises `*out` in place
  and then forms `CrossProduct(n, *out)`: written in the body, the normalisation gives `*out`'s
  components old leaves and VC6 loads `out` first in the 2nd/3rd terms; through
  `inline void BikeNormalizeInPlace(Vec3* v)` the cross product creates fresh leaves for
  `out` and `n` in its own order (`n.y < out.z < n.z < out.y < out.x < n.x`), which is retail's.
- The reverse also holds: copying by-value `Vec3` parameters into float locals at the top of
  the function (`float ax = a.x, ...; float bx = b.x, ...;`) makes those leaves older than
  everything computed later, so later locals load first (`fld c; fmul bz`, `fld fz; fmul fz`
  before `ay*ay`). OrientationAngles `0x004b5a60` needs this; scalar parameters, POD/const
  parameter types and inline rotation helpers do not give it.
- Not explained by the leaf-age rule: the term order of inlined 4x4 products (Wrecker slot 10
  `0x005306e0` relative._23, D3DIMSoultreeShadow slots 27/29, SoultreeObject::Scale
  `0x004fd340`). Within one product the order of the four terms changes from element to
  element although the elements share their leaves (Scale row 1 is k = 2, 3, 4, 1 with the
  zero elements of `s` loaded first for k = 2 only; row 2 is k = 4, 3, 1, 2 and row 3 k = 4, 2, 1, 3), so the
  chain is not sorted by any single per-leaf age. A by-value helper copies operands that a
  const-reference helper reads in place (shadow 680/767 with `a` by value); unrelated earlier
  leaves (probe `p2`) and the number of unused locals do not move a chain, but in a loop
  (MatrixUtil `0x004a1a50`) every extra live local (a stride copy, a counter, a matrix
  reference) reorders it, which points at the loop optimiser's renumbering of induction
  addresses rather than at the source text. Wrecker slot 10's `_23` pair is the exception
  found so far: it follows the count of local symbols created before the product, and the
  function is exact with three translation scalars in its inline rigid inverse (below).
- A dead initialiser creates a local's leaf: `float length = 0.0f;` that is never
  read still makes later-computed values newer than `length`. Track `0x5179f0`.
- A vector built by a constructor with by-value parameters and then normalised gives
  x scalar-first and y/z component-first, with a final `fstp st(0)`; per-component
  stores into a named local give all three scalar-first. Track `0x518130`.
- A store through an accessor creates no leaf: after `basis(0, 0) = v.x;` (Matrix4's
  D3DMATRIX `operator()`) a later product loads the element first, after
  `basis._11 = v.x` or `basis.m[0][0] = v.x` the other operand. GraphicsTest::DrawCircle
  `0x0047bd10` (836 to 885, [GRAPHICSTEST](GRAPHICSTEST.md)): retail's transform loads
  every matrix element first and hoists the first above the point's by-value copy.
- A named copy of a vector made in the same block as an earlier inline product is older
  than that product's result, wherever it is declared in the block: `Vec3 n = *axis;`
  then `CrossProduct(n, u)` loads the propagated `u` first. The copy is the newer leaf as
  the inline's by-value parameter or as a local of a nested block opened after the first
  product (DrawCircle, 897 either way, but with two locals' frame slots swapped; open).

## Source-form levers measured on the 2026-10-11 near-miss pass

Each item names the function that became exact (or moved) with it. A form that
fixes one function is a candidate, not a rule: several were tried on siblings
without effect, as noted.

- **Pointer local to an array element.** `Vec3* p = &points[i];` used for the
  stores and for `Transform(p, *p, &m)` fixed x87 operand order and SIB order
  where the element is used across several statements: BoundingBoxTreeBuild
  `0x0042d390` (needed in both vertex loops), GraphicsTest DrawBox `0x0047c270`,
  DrawCircle `0x0047bd10` (+4). It also decides address operand order:
  `T* g = &s->arr[i]` gives `offset + base`, re-indexing `s->arr[i].` at each use
  gives `base + offset` (D3DIMSoulTree `0x004431f0`; not enough for its sibling
  DrawNormals `0x00442fe0`).
- **Byte-offset accessor.** For an array of large structs `messages[index]` gives
  `[edi + eax + N]`; an inline `MessageAt(messages, offset)` with
  `int offset = index * sizeof(NetMessage)` gives `[eax + edi + N]` (Net `0x004aced0`).
- **Reciprocal inside an inline helper.** `inline Vec3 operator/(const Vec3& v,
  float s) { return v * (1.0f / s); }` gives retail's `fld st(0); fmul [x]`; the
  same product in the caller (scale local, per component, `v * (1.0f / s)`) does not
  (Wrecker `0x00531da0`, SoulTreePhysics `0x00502330`).
- **Stores embedded in an expression.** `axis * (1.0f / (axisLength = len))` gives
  `fld st(0); fdivr [1.0]` where a separate store gives `fld [1.0]; fdiv st(1)`
  (Shock `0x004f9f90`). `m.x = v.x * (s = 1.0f / n); m.y = v.y * s; m.z = v.z * s;`
  gives the x-only `fld st(0); fmul v.x` of retail's collision means
  (CollisionObject `0x00437c20`, `0x00438280`, `0x004376f0`, `0x00437ef0`, +4..5 each).
  The same store in the first product of a per-component step,
  `step.x = (t = ahead / len + bestT) * seg.x; step.y = t * seg.y; ...`, gives retail's
  `fst t; fmul seg.x` where a whole-vector `seg * t` keeps the scale in a register
  (BikeAI `0x0040e510`, +4 aligned).
- **Grouped sums through by-reference helpers.** `(a.x*b.x + a.y*b.y) + a.z*b.z` in an
  inline by-reference helper reproduced CollisionObject `0x00439600`; written inline,
  VC6 keeps v.z live. The squared length `v.z*v.z + ((v.x*v.x) + (v.y*v.y))` in an
  inlined helper (any parameter passing) instead of in the body gives `fld x; fmul
  st(1)` in the normalisation (VehicleCamera `0x0052c030`). A flat sum gets VC6's
  term order whatever order it is written in; only explicit grouping forces it.
- **One copy of a repeated sum through a by-reference helper.** When a function
  writes the same `w.x += d.x; w.y += d.y; w.z += d.z;` on two paths and retail's
  second copy loads `w.x` first (the first copy and the y/z adds load `d` first),
  putting only the second copy into `inline void AddIn(Vec3& w, const Vec3& d)`
  gives that order; written in the body both copies load `d.x` first (every add
  form), and the helper on both paths costs the first copy its order
  (Tire::UpdateShock `0x00513c70`, 793 -> 797, exact).
- **Parentheses around call arguments.** In EcoSystem `0x004598d0` the
  `mov ecx, [g_collisionQuadTree]` of a `ComputeCode((x - r), (z - r), (x + r),
  (z + r))` thiscall moves before the last `fsub/fstp` once there are at least three
  redundant parenthesis nodes across the arguments, whichever arguments carry them.
  Parentheses changed nothing in integer-only code (BikeRace `0x0041eb20`, ZoneReport).
- **Mixing statement rows and expression rows.** `+=` statement rows ignore redundant
  parentheses (4096 combinations, SoultreeTransform `0x004fd660`); writing the last
  row as one parenthesised expression moved the result-pointer `mov ecx, eax`
  ahead of the last `faddp`.
- **One more live symbol.** A named result local (`Vec3 side = ...CrossB(up); axis =
  side;`), a pointer local or a `this` copy gave retail's b.x-first cross-product
  order in Vehicle::LoadBodyAxes `0x0040c4c0`; an unused int, braces and declaration shifts
  did not. `const Vec3& rear = ..., & front = ...;` declared rear first fixed Bike
  slot 46's register pair (`0x0040b600`).
- **Components read into scalars first.** `float y = v.y, x = v.x, z = v.z;` before a
  square sum or a matrix row sets the x87 load order (the declaration order) and frees the
  product order: CollisionObject StoreHitResult `0x00434bb0` and StoreHitNormal `0x00434cf0`
  matched with that declaration and `z * z + (x * x + y * y)`; DrawTreeMotion `0x004334c0`
  with `float x = v.x, y = v.y, z = v.z;` and a z row `x * m->_13 + (y * m->_23 + z * m->_33)
  + m->_43`. Reading `v.x` in place with the same bracketing stayed 1-3 products off. It did
  not help SoultreeObject::WorldToLocalDirection `0x004fd710` (207 -> 203).
  TireBuildFrame `0x00515880` (699 to 703) reads only y's components into scalars before
  the cross `c = y x z` (`float yx = y.x, yy = y.y, yz = y.z;`): the y leaves are then
  older than z's, and every c product loads its z operand first, as retail does. A dead
  read of `y.z` alone does the same; operand orders and groupings could not make the y
  leaves older than the z leaves.
- **Written operand order of a product between two struct copies.** For FollowCamera
  slot 47 `0x00465720` `b.m[k][j] * a.m[i][k]` (not `a * b`) gives retail's hoisted
  `a(0,3)` load, and `m[r][c]` access instead of `operator()` lets VC6 interleave the
  dword copies; only row order 2, 1, 3 with x, y, z components matched (36 swept).
  This is an exception to section 1's canonicalised factor order.
- **Constant identity.** `/ 10.0f` becomes a multiply by the reciprocal constant
  `0x005511cc`; `* 0.1f` uses `0x005507d0`. A relocation mismatch between the two
  says which the source used (VehicleCamera `0x0052c030`).
- **Register priority follows reference counts.** Writing the found call out in both
  branches (`Attach(entry->...); return;` twice), which VC6 cross-jumps
  back into one block, adds a source reference to `this` and moves it from ebp to
  ebx (Parameterblocks `0x004b7220`). Copying a member read into a named local before
  a compare inside a loop swaps the esi/edi assignment of loop-invariant parameters
  (UIDialog::EnableGroup `0x0046ea80`).
  Splitting one index variable into two that are joined by a copy
  (`int index = best;` before a second loop that only advances `index`) gives
  each its own priority: in BikeAI PathSteeringDirection `0x0040e510` it moved the
  path pointer to esi and the index to edi like retail (68 -> 17 differing
  instructions, the copy is coalesced and emits nothing).
- **Store order of a local struct.** The order of field stores picks the registers
  of later vtable/address temporaries: UIDialog slot 28 `0x0046e8c0` matched one of
  1680 orders.
- **Bool joins.** `field = false; return false;` stores the immediate; a `bool result`
  assigned on every path with one `return result` gives `xor al, al; mov [m], al` and
  stops VC6 cross-jumping the final `return false` into another tail (FollowCamera
  `0x00465000`, VehicleCamera `0x0052cc80`). A struct copy followed by
  `+=` on one field (`position = device->pointerPosition; position.y += 16;`) expands
  into per-field loads with the add folded in and, unlike component-wise stores, takes
  no turn in the scratch-register rotation (ToolTip `0x00486b10`, 89 to exact).
- **A member passed through a local.** VC6 hands expression temporaries eax, ecx
  and edx in turn; a member read into a named local that is then passed to a call
  (`FILE* file = stream->fileHandle; ftell(file);`) is a variable and takes no turn, so
  every later temporary moves one register along. That is the register permutation
  that starts at one call and runs to the end of the function (FileStream `0x004618e0`,
  136 to exact). It also decides whether two failure tails merge: with different
  registers for the `fclose` argument the first stays inline (FileStream `0x00460db0`,
  27 to exact).
  An inline function's parameter is such a variable too: storing a member through an
  inline setter (`EnableToolTips(tip, g_TrackGame->mode.toolTips)` for
  `tip->enabled = g_TrackGame->mode.toolTips`) keeps the read in the base
  register (`mov ecx, [ecx + N]`) instead of a fresh edx, and the calls after it
  get retail's registers (EventManager `0x0045e710`, 454 to exact). A value local
  for the same read (`int tips = ...; tip->enabled = tips;`) is propagated away
  and changes nothing; with the setter and no local for the receiver the function
  gets shorter and worse.
- **Not moved by any of these:** byte-store parity in EcoSystem `0x00458da0` (each
  variable-index byte store toggles the later SIB order), the `memset` + `.size`
  store placement in PCGame `0x004c0d10`
  and the D3DIMSoultreeCharacter `0x00445fc0` SIB byte. The Track `0x00516ef0` edge
  tie-break resisted ~5,500 helper forms; it is exact with the edge test written as
  a macro over the edge pointers and the two centres held in local pointers (the
  MoveBox `0x00428db0` lever).

## Levers from the second 2026-10-11 pass

These forms made the named functions exact. As above, each one is a candidate to
try on similar code. None is a rule.

- **Partial aliases.** A second name used for only some reads changes the load
  order of those reads. `const Vector3& up = field_0x188;` used for the x/y stores
  and the first Cross argument fixed Camera slot 29 (`0x0042eb10`). The same idea
  fixed VisibilityClipper::ProjectVertices (`0x0052f190`), Wrecker (`0x00532580`),
  D3DIMSoultreeShadow slot 27 (`0x004468f0`, used only in the `_24` row of the
  inlined product) and PCTextureMap::WriteLevel (`0x004c8550`). In WriteLevel the
  alias was used in one branch and changed the operand order in the other branch.
- **Aliases also change address formation.** `T& r = *p;` used for one read
  changes the `offset + base` order of an element address. This fixed
  D3DIMSoulTree ReadLods (`0x00440060`) and TransformVertexGroups (`0x00440d40`).
  A reference to a local struct folds away and has no effect.
- **Local-symbol count orders equal-cost terms (provisional).** In larger
  functions, the order of the equal-cost terms of a 2-, 3- or 4-term sum follows
  how many local symbols were declared before the expression. The period is 32:
  n and n+32 locals give identical code on SoultreeBounds Scale `0x004fd340`.
  Only narrow windows of counts change a given row, and rows that share leaves
  flip together.
  - Each initialised local counts once, whatever its type. A reference counts
    once, for its declaration.
  - Locals in an inline helper add to the caller's count.
  - Uninitialised unused locals, file-scope declarations, extra statements and
    reassignments count zero. A partly stored Vec3 counts several units.
  - Placement does not matter except through the count. The exception is a
    helper shared by two functions: Shadow slot 29 `0x00446c30` becomes exact
    only with locals inside the helper it shares with the exact slot 27, and
    those locals break slot 27, so the change was not adopted.
  - The count does not move differences, cross products, the `fld X; fmul Y`
    operand order inside a product, or store scheduling. A trivial standalone
    function does not respond at all.
  - A named cast pointer in an inline helper that is expanded twice adds two;
    this matches Wrecker slot 10 (`0x005306e0`), but the copy is a dummy local.
    Slot 10 is exact instead with its rigid-inverse helper reading the
    translation into three scalars first (as soultree.cpp's InvertRigid). Dead
    ints in the caller body do not count the same: two give the term order but
    move an earlier loop's store (4167), three or more change the frame.
  - A per-row search over all 24 term orders moved Scale from 596 to 618 bytes.
  - Of 17 term-order near misses swept with 0 to 33 dead locals, only four
    respond: Shadow slot 29, D3DIMSoulTree `0x00443aa0`, SoultreeTransform
    `0x004fd710` and Track `0x00516ef0`. Run that sweep before relying on this
    lever.
- **`||` versus separate `goto` tests.** Writing `if (a) goto failed; if (b) goto
  failed;` with the shared failure block under the last test places that block
  right after the test, so control falls through into it. One `||` condition
  places it elsewhere. This fixed MSZoneInterface `0x004aa360` and `0x004aa4e0`.
  In a switch case, `(A && B) || (C && D)` placed the second arm after the
  following loop, as retail does; if/else forms did not (KrustyUI `0x0049b0d0`).
- **Success in the if-branch.** When retail places the failure block after the
  success path, put the successful call in the if-branch and the failure in the
  else (DlgProcs `0x00452930`).
- **Zero stores can claim a register for the whole function.** Five `= 0` member
  stores made VC6 keep zero in ebx for all of DlgProcs `0x00452930`, which changed
  register choice and tail merging in distant cases. `memset` gives a local `xor`
  instead.
- **One shared return instead of an early return.** Writing the lookup hit and
  the load path as if/else with one `return` stops VC6 delaying the esi/edi saves
  past the early return (FontTexture `0x004673d0`).
- **Duplicate tails and per-branch flags.** Repeating `EndInputWait(); return 1;`
  in one branch adds a use of `this` and swaps ebx and ebp. VC6 still merges the
  duplicate tail, so the bytes match (OptControlsDlg slot 22 `0x004b5600`).
  Setting `kind = 1` in each branch after its code, instead of once at the join,
  fixed MapMovedInput (`0x004b5760`).
- **Naming a pointer local from a field before argument stores.** This makes VC6
  load the argument at function entry instead of hoisting its store above earlier
  byte stores (FileStream ctor `0x00460d10`).
- **Parentheses around a whole initialiser.** `float d = ((float)a - (float)b);`
  changed the order of a `fild` and an unrelated global load (MultiPlayerDlg slot
  24 `0x004f3a70`). Parenthesising only one operand made the result much worse.
- **Exhaustive store-order sweeps.** All 720 orders of six independent stores
  took about 36 s with 12 jobs and found 20 exact orders for UIListBox::AddImageRow
  (`0x004773a0`). An earlier hand-picked set of 40 orders had found none.
- **Check semantics first.** Some diffs that looked like register allocation
  were reconstruction errors:
  - Vehicle `0x005293e0` called a `__thiscall` callee that was declared
    `__stdcall`. The callee's prologue does `mov esi, ecx`.
  - Vehicle slot 55 `0x0052b6d0` wrote to the wrong argument.
  - The loop bound of MultiPlayerDlg slot 24 was one record too small. The
    masked comparison hid this because the end pointer is a relocation, so
    check relocation addends whenever the masked score is full but the strict
    score is not.
- **Not moved:** in PCJoystickDevice `0x004c3790` and FileStream `0x004618e0`,
  retail's eax→ecx→edx scratch-register rotation starts one step later than
  VC6's. No form tried shifted it. In VC6 SP3, two arrays whose element type has
  a destructor never share a stack slot, but retail's 0x0044b200 shares one. (The
  `sub esp` before `rep movsd` in Camera `0x0042ee30` is reproduced by one extra
  IL unit, a `(float)` cast; docs/CAMERA_UPDATE.md.)
- **Assignment inside an x87 compare.** In Griddraw `0x00481b30`,
  `if ((d = a - b) > 0.0f) r = d * d;` compares a copy (`fld st(0) ; fcomp [c]`)
  and keeps `d` on the stack for the product; the same difference written as a
  common subexpression (`if (a - b > 0.0f) r = (a - b) * (a - b);`) or as a local
  assigned before the test compares with `fcom`. Assigning into a local also ends
  single-use forwarding: with `float hi = lo + size;` read once, VC6 folds `hi`
  into `lo + size` (keeping `lo` and `size` on the x87 stack) unless `lo` is
  overwritten first (`(lo = a - lo) < 0.0f`).
- **Result flags threaded into one block.** Setting `notify = 1` in two branches and
  testing it once after the if/else gives one copy of the notified block, with the
  `else if (flag && !changed) return;` test placed after it; gotos into a shared
  block, or the block written in both branches, place that return test inline.
  Griddraw `0x00482dd0`.
- **The scheduler region is the basic block.** Calls do not end it: in
  SPBikeRiderDlg slot 10 (`0x0044fae0`) the by-value Vector3 copy for the
  camera's slot 29 is scheduled together with code before the preceding
  SetFrame call. Adding or removing an instruction anywhere earlier in the same
  block changes the copy's schedule; changes in other blocks do not. A label
  between the two calls (no code) gives retail's schedule exactly; `{}`,
  `if (1)`, `do {} while (0)`, `switch`, an empty inline call and dead copies
  do not split the block. The label is not used in source (it is a
  matching-only form); see the status comment in src/krusty2/dlgprocs.cpp.
- **The matrix operand's spelling sets an inlined rotation's sum order.**
  CollisionObject HullVsHull (`0x00436720`, 66 to 932) and HullVsHullSwept
  (`0x00436af0`, 715 to 809) inline the same `out->x = v.x*m[0][0] + ...` helper
  several times. Passing the matrix as `&b->worldTransform` or through a
  `const Matrix4* xf` local (same register, same code otherwise) changes the
  order the three products are summed in, per call: the first use of `xf`
  sums row x x-first, later uses sum every row x-first, and direct uses keep
  the reverse source order. Term order inside the helper does not move it. A
  sweep over the 2^n direct/`xf` choices per call (n = 8) found both
  functions' best forms. HullVsHull later became exact (962/962) without
  `xf`: the contact normal is copied by value into a `normal` local and all
  three rotations use the one helper; the same form scores 176 in HullVsHullSwept.
- **Grouping parentheses that leave the x87 code unchanged can still move a
  store elsewhere in the block.** HullVsHullSwept (`0x00436af0`, 809 to 844):
  writing the inlined negated rotation's rows as `(a + b) + c` instead of
  `a + b + c` gives the same rotation instructions. With `q->contactCount = 0`
  just before the relative-frame call, it also places the store between that
  call's pushes and the call, as retail does. Without the grouping the store is
  hoisted above the push setup (805). A `(float)` cast or outer parentheses on
  each row work the same way; grouping on only one or two rows does not. So
  these nodes reach the scheduler even though they produce no code (dead
  statements, empty blocks and dead locals do not).

## Levers from session 14

- **Constant registers (0, 1, -1).** Whether VC6 keeps a constant in a register
  depends on how many displaced stores of it there are (offset-0 stores, pushes and
  tests do not count), whether the range spans a call, and whether a callee-saved
  register is already pushed. The measured thresholds (2/3/2/4) and the rows checked
  against them are in [VC6_ZERO_REGISTER](VC6_ZERO_REGISTER.md).
- **A whole-struct copy from a pointer still in use takes a second register.**
  D3DIMSoulTree UpdateMaterialTexelRatios (`0x00440810`): with
  `Vector3 p0 = v[face[0]].position;` and later reads of `v[face[0]].tu`, VC6 copies
  the vertex pointer into another register for the block copy (`mov edx, ecx`). With
  three corners the extra registers push the face offset to the stack. Copying the
  position per component (`p0.x = ...position.x;` and so on) reads the fields through
  the one pointer, as retail does, and the function becomes exact. If the address
  is first used by the `tu` read, the shared register comes back too, but the
  copies then move ahead of the edge.
- **A named result copied after an intervening statement.** Tire ApplyDrive
  (`0x00514170`): `push = TireRatioTimes(...); *speed -= amount;` copies each
  component of the helper's return temporary right after its product; retail
  copies push.y after the speed store. `CollisionVec3 scaled = TireRatioTimes(...);
  *speed -= amount; push = scaled;` gives retail's order (x and z still copied
  early, y in the freed `edx`).
- **Store a result through a local, then read the member back.** Tire
  ComputeFrictionForce (`0x00515b50`): with `tangentSin = sqrt(...)`, or with a
  local `s` used in the later product, VC6 multiplies the memory operands of
  `(-side) * scale * tangentSin * mu` first and the stacked sqrt last. With
  `float s = sqrt(...); tangentSin = s;` and the product still reading `tangentSin`,
  the sqrt register is used in its source position, as in retail.
- **Self-copies of a parameter mean a new local coalesced into its slot.** Bike slot 99
  (`0x00409b30`): retail `mov ecx,[a]; mov [a],ecx` on the pass-through arms of a clamp
  comes from `float step; if (a < k) step = m > a ? m : a; else step = a;` with later
  code reading `step`: VC6 gives step the parameter's slot but keeps the copies.
  Clamping `a` in place, with any if/ternary form, drops them.
- **A branch straight to the epilogue past `xor eax, eax` returns the tested value.**
  Retail `test eax,eax; jne <pop edi>` after `mov eax,[field]` is
  `if (field != 0) return field;`, not `return 0`.
- **Reference binding order and inline accessors set scratch roles.** In
  CubeDraw MarkVisibleCells (`0x0043e330`, 90 to 398 of 398), binding
  `const Vector3& eye` (the camera position) before `const Vector3& center`
  gives retail's load order, and reading the camera through
  `((RenderTarget*)renderContext)` instead of the `Target()` inline accessor
  swaps eax and ecx for the render target and camera loads. The binding order
  alone gives 344; the cast alone does nothing (88); together they are exact.
- **A unit vector written back into its own slot is an in-place normalize at the call
  site.** Bike slot 91 (`0x0040aec0`): retail stores `s * force.x/y/z` into force's
  slot, then loads them into `edx`/`eax`/`ecx` for the by-value argument, and the
  zero path loads the zero vector into the same registers. That is
  `if (lenSq == 0) force = zero; else force *= s;` followed by passing `force`. A
  helper returning the direction, by value or through `Vec3&`, gets a separate temp
  or `eax`/`ecx`/`edx`. Moving the same code into an inline helper taking `Vec3&`
  flips the operand order of an earlier, unrelated dot product.
- **A compound-assignment operator keeps a later member load below the stores.**
  In the same function, `angularVelocity *= 0.9f` (operator*= through `this`) keeps
  the next `wobbleStage` load where the source has it. Three component stores let
  VC6 hoist the load above them.
- **Dead temporary stores in z, y, x order are the single-value constructor.** Vehicle
  slot 7 (`0x00526fa0`): retail zeroes a share temporary z, y, x before copying it;
  `Vec3(0.0f, 0.0f, 0.0f)` stores x first, d3dvec.inl's `Vec3(float f) { x = y = z = f; }`
  (`Vec3(0.0f)`) gives the chained order and every byte.
- **Initialisation order decides which local inherits a dead argument slot.** Vehicle
  slot 72 (`0x00527e30`): with `int mixed = 0, flagged = 0, plain = 0` initialised after
  `Vec3 sum = kVec3Zero; *out = kVec3Zero;`, `mixed` takes the `out` argument slot and
  `len2` a frame slot; initialising the counters first swaps the two homes and gives the
  prologue's esi copy temporary (24 of the 720 orders are exact, all counters first).
- **Sibling `{ }` blocks share frame slots; function-scope names do not.**
  ContactSolveImpulse (`0x005004a0`, 94 to 874 of 1062): the two torque
  computations written as sibling blocks reuse `torque`/`local`/`world` slots
  (frame 0x54); writing them at function scope as `torqueA`/`torqueB` etc. gives
  retail's 0x60 frame. With that frame, `(rel.y * n->y) + rel.x * n->x` loads the
  y product first as retail does and makes the size exact.
- **Int-move copies of a member vector before its arithmetic are a named copy.**
  Bike slot 38 (`0x00405190`, 211 to 274 of 2874): retail copies
  `worldAngularVelocity` and the other body's `previousPoint` into stack
  temporaries with `mov reg, [m]; mov [esp+N], reg` before the cross product and
  the interpolation read them. A block-scoped `Vec3 w = worldAngularVelocity;`
  crossed in place of the member, and `Vec3 prev = previousPoint;` used in
  `(currentPoint - prev) * t + prev`, give those copies. In the same function a case
  block's `Vec3 r` declared at function scope stops sharing its slot and gives
  retail's 0x88 offset.
- **Scaling a named copy in place keeps the products as x87 variables.**
  SoultreePhysicsBaseObject slot 38 (`0x00501600`, 651 -> 925 of 925, exact):
  `Vec3 t = worldAngularVelocity; t.x *= s.x; t.y *= s.y; t.z *= s.z;` before
  `CrossProduct(t, r)` gives retail's int-move copy, `fld t.c; fmul s.c` per component,
  `fld r.c; fmul st(i)` in every cross term (no product consumed in place) and the
  three `fstp st(0)` pops, and also retail's `velocity + scratchVector` load order. A
  by-value `Scale3(v, s)` helper (assigning a fresh `r`, assigning `v` in place, or
  returning a constructor), scalar `tx/ty/tz` locals and explicit cross components all
  consume the products in place (919 bytes).
  In the same TU, ResolveContactImpulse `0x00500220` (286 -> 541 of 639, size exact) needs
  the opposite for a product that is stored and passed by address: member-wise
  `scaled.x = local.x * invInertia->x; ...` instead of `Vec3 scaled(...)` (4 bytes
  shorter), plus `SoultreeDot` (`z + (x + y)`) for a dot that retail sums `(x + y) + z`.
  Its twin Vehicle slot 38 (`0x005268d0`, 394 -> 1578 of 1578, exact) takes the same
  in-place copy in its static-body branch.
- **Source order sets the store schedule in a case block.** Vehicle slot 38 (`0x005268d0`):
  retail's 0x69/0x2711 blocks store the float `l10 = 0` before anything else and the three
  zero vectors in the order v3c, v48, v30. Writing `l10 = 0;` first, ahead of the body
  pointer load, and the zero copies in that order gives both (1515 -> 1577). Writing it
  last, or the ones vector `s = VehOnes()` anywhere but last, moves whole blocks (down
  to 489). Two pointers zeroed at declaration (`Vec3* otherVel = 0; Vehicle* other = 0;`)
  get their `xor` in declaration order.
- **A parameter reused as a local moves an unset variable's home.** Vehicle slot 38
  (`0x005268d0`, 1577 -> 1578): on the paths where `ctx` is never assigned, VC6 reloads it
  from a home slot shared with a parameter. With the `void* c` argument reused for the other
  body's angular-velocity pointer, that home was c's slot; retail's is b's. Giving the
  pointer its own local (`Vec3* otherAngVel;`, which VC6 still packs into c's dead slot)
  moves ctx's home to b's, at any declaration position. Declaration order and type of
  `ctx` itself do not move it. `work/s14/symmap.py` on the `/FAs` listing shows the shared
  homes.
- **One reused function-scope Vec3 packs successive temporaries into one slot.** Bike
  slot 38 (`0x00405190`, frame 0xb8 to 0xac, aligned 683 to 688): retail's copy of
  `worldAngularVelocity`, and the sum it passes by address to slot 3, share the slot of an
  existing function-scope `tmp`. `tmp = w; cross(tmp, rel); tmp = velocity + scratch;
  f(&tmp)` reproduces that. Sibling blocks, a block-scoped `p`, `&(a + b)`, a by-reference
  wrapper and a second reused local `v` do not. Declaring an unused extra Vec3 alone
  costs two aligned instructions.
- **A component-wise cross into a named local, then one whole assignment, is retail's
  copy.** SimulateLookAhead (`0x0040eca0`, aligned 3737 to 3760): writing `right.x/y/z`
  directly keeps the products' stores on `right`; `Vec3 rearCross; rearCross.x = ...;
  right = rearCross;` gives retail's stack result and int-move copy. `right = Vec3(...)`,
  a constructed named copy and a CrossProduct call all lose aligned instructions.
- **One trailing failure after a nested success path keeps an earlier early return apart.**
  ProjectedShadow Init (`0x004da7b0`, 130 to 153 of 777, 844 to 841 bytes): retail has two
  copies of the release-and-return-0 block, one for the surface-format failure and one shared
  by the caps, texture, pixels and camera failures. Four early returns merge differently
  (the format and camera failures share a block placed mid-function). Nesting the texture,
  pixels and camera successes as `if (ok) { ... return this; }` with one trailing
  `Release(); return 0;` (BaseObject slot 2) gives retail's two blocks in retail's order. Nesting
  only the camera test changes nothing.
- **Gotos do not move blocks; the flow graph does.** KrustyBike UpdateAIRacingLine
  (`0x00414370`): retail places a shared tail right after a loop and the other branches
  jump back to it. Rewriting the source with labels so that the tail follows the loop
  textually compiles to the same bytes as the structured if/else. Retail's layout comes
  from a different graph: its loop exit has an extra `xor ebp, ebp` block that restores
  the zero register for a later store.
- **A d3drm import is stdcall: a cdecl declaration merges its cleanup.**
  Tire::UpdateSuspensionProbe (`0x00514550`, 2504 to 2576 of 4258): the import thunk
  `0x0053304c` is D3DRMVectorRotate. Declared cdecl, VC6 defers its 16-byte cleanup
  into a later `add esp, 0x18`, so every esp offset in that branch is 0x10 too high.
  `extern "C" ... __stdcall` (as in FollowCamera.h) removes both effects. Check the
  import table before declaring a callee above 0x530000 cdecl.
- **Parenthesising a dot's last product delays the pending integer copy.** In the
  same function, `a.z * b.z + (a.x * b.x + (a.y * b.y))` keeps the `mov [dst+8], eax`
  copy of the preceding cross's z after the first `faddp`, as retail does at three
  dot tests. The unparenthesised form stores it before the `faddp`.
- **Grouping a dot's y product picks the accumulator register.** ConstraintMethodCollisionModel
  ApplyContactImpulse (`0x0043bdb0`, 1570 to 2471 of 2619): with `(a.x*b.x + (a.y*b.y)) + a.z*b.z`
  over a cross temporary, VC6 sums in the cross's y register (`fld c.y; fmulp st(2)`) as
  retail does and drops a trailing `fstp st(2)` (the 2-byte size gap). The ungrouped dot and
  every operand or term order (session 12) gave the same bytes. Parenthesising the first
  product of each cross row, and the second of the x and y rows, then moves an
  interleaved struct copy ahead of the subtractions (2471 to 2499).
- **A reused member address in a register is a reference local; the branch sense picks the
  fall-through arm.** Bike IntegrateSteerTorque (`0x0040a520`, 447 to 1667 of 2272): retail
  computes `&contact->axis` once into `edi` for both the dot and the scale call. A
  `const Vec3& axis = contact->axis;` gives that; reading the member twice reloads it.
  Retail also falls through into the zero vector after `test ah, 1; jne <scale>`, which
  is `if (d >= 0.0f) push = zero; else push = scale(axis, -d);`; `if (d < 0.0f)` puts the
  scale arm first.
- **Products kept on the x87 stack under a stored scalar are float locals.** Same function
  (1671 to 2080): retail computes `offset.x * gains.x`, then y and z, onto the x87 stack,
  stores `k = result * stepTime`, and builds each constructor argument as `fld k; fmul
  st(1)` followed by `fstp st(0)`. `float gx = ..., gy = ..., gz = ...; float k = ...;
  Vec3 delta = Vec3(gx * k, gy * k, gz * k); steerTorque += delta;` gives that and the copy
  through a temporary before the adds. Writing the products inside the arguments
  (`offset.x * gains.x * k`) keeps nothing on the stack, and an inline helper taking
  the products by value spills two of them. In the same function `(len * stepTime) * sign`
  keeps retail's left-to-right product with len already on the stack, where the
  flattened `len * stepTime * sign` loads sign first.
- **The number of parenthesised products can move an unrelated test.** Same function
  (2499 to 2515): with termA's `rl x nl` through a cross helper whose six products are all
  parenthesised, the `test edi, edi` of the later `if (other)` is scheduled five
  instructions earlier, inside the termA rotation as retail has it (three short). Every
  form with four or six parenthesised products gives the same bytes and every form with
  zero, one, two, three or five gives others: it behaves like the tie-break of section 2
  (a node count), not like an operand-order rule, so treat it as a sweep result.
- **Loop lookups: an early-return helper keeps the result in a register.** Bike LoadBike
  (`0x004079c0`, 2080 to 2584 of 6745): retail zeroes `esi` on the loop's exit and loads the
  match in an out-of-line block that jumps back. `int kind = 0; for (...) if (match) { kind =
  t[k].kind; break; }` spills kind and stores the zero before the loop. An inline
  `return t[k].kind;` ... `return 0;` helper (or the goto equivalent) gives retail's form.
- **Name every square to get retail's spills.** Same function (2584 to 5185): retail stores
  dx*dx and dy*dy and keeps dz*dz on the stack before the sum. With `float dx2, dy2` but
  `dz * dz` inline, VC6 folds dy*dy into the sum. A third local `dz2`, declared after
  the other two, gives the retail sequence. Every grouping of the sum then compiles the same.
- **An argument pushed in both arms is two calls, not a ternary.** Same function (5185 to
  5268): retail `je L; push eax; jmp M; L: push 0; M: <rest of the pushes>; call`. This is
  `if (c) f(..., p); else f(..., 0);` with VC6 merging the common tail. Every ternary form
  computes the value into a register and pushes it once.
- **Inline helper arguments are evaluated last parameter first.** Vehicle slot 49
  `0x0052a940`: retail loads `dt` onto the x87 stack, then computes the smoother target
  and spills it to a temporary before the clamp compare. That is `VehSmooth(s, target,
  dt)` returning the new value. With `(s, dt, target)` the target stays on the stack and
  `dt` is loaded after it (225 to 211 differing instructions).
- **A non-virtual call loads its object last unless it is a local.** VisibilityQuadTree
  Traverse `0x0052d610`: `((Node*)children[i])->Traverse(...)` pushes every argument and
  then loads `ecx`. Retail loads `children[i]` first and interleaves it with the pushes, which
  `Node* child = (Node*)children[i]; return child->Traverse(...);` reproduces (358 to 23
  differing instructions). Virtual calls already load the object first.
- **Two expansions with different out-of-line counts are two inlines.** Character slot 7
  (`0x004a70c0`, aligned 342 to 675 of 958): retail calls a pose's generated constructor
  twice in the first blend expansion and four times in the second. One inline expanded in
  both loops always gives n then n - 1 calls. Two inlines with the same body and three and
  five unused poses give 2/4. A wrapper that adds poses and calls the first inline is
  called out of line instead.
- **Bracketed products of the last statement move the return-value load.** OrientationAxes
  (`0x004b5d00`, 265 to 274 of 274): retail loads `mov eax, 1` before the last `faddp`. With
  `t = c * f->z - (s * f->x); f->x = (c * f->x) + s * f->z;` VC6 schedules it there; unbracketed,
  or with only one of those two products bracketed, it lands between the closing `fstp`s.
- **Dead code ages an untouched operand.** SoultreeObject WorldToLocalDirection
  (`0x004fd710`, 207 to 209 of 209): retail loads `v.x` before `m._11` in the last x
  product, where `m._11` is the only element of the product a transpose does not write. A
  no-op `m._11 = m._11;` probe gave 209/209 but is not source. The source is the sibling's
  rigid inverse (`InvertRigid`, shared with WorldToLocalPoint `0x004fd7f0`): its
  translation row reads `m._11`, and VC6 deletes the row because nothing reads it, after
  the leaf exists. Natural shapes that write the diagonal (a loop over `j <= i`, a SwapF
  helper, a full copy back, a nine-entry transpose into a destination matrix, a by-value
  `Matrix3 Transposed()`) change the code shape. The no-op probe on the matrix operands of
  SoultreeBounds Scale (`0x004fd340`) does not move s13.
- **A guarded pointer-local loop moves the loop counter's home.** SoultreeRefreshContacts
  (`0x0043ad80`, 597 to 604 of 615): `for (; count > 0; count--, points++)` homes the
  counter in a1's dead argument slot; retail uses points' slot and loads points after the
  count test. `if (count > 0) { CollisionPoint** pp = points; for (; count > 0; count--,
  pp++) ... }` gives both. Without the guard, the `pp = points` load moves above the test.
  (The function is now exact: its last store came from the sum's helper shape.)
- **Bracketed products move integer stores past an fsubp.** SoultreeObject SetAxesIn
  (`0x004fc050`, 1073 to 1089 of 1123 comparable): in the inline cross
  `r.y = z.x * y.z - z.z * y.x` VC6 put the next dword copy store before the fsubp; retail
  puts it after. `r.y = (z.x * y.z) - (z.z * y.x)` (any bracketing of the first product of the
  y and z rows) gives retail's order; bracketing only the second products does not.
- **`operator[]` instead of member names ages the offset-0 component of a global.**
  FindObjectPlacement (`0x004b0df0`, 3967 to 3971 of 3971): an inline cross of the two axis
  globals, `CrossProduct(g_Y, g_Z)` with the member-name Math3D.h body, loads `Z.z` and `Z.y`
  before `Y.x` in the y and z rows (as if `Y.x`, the component at displacement 0, were the
  older leaf); retail loads `Y.x` first. The d3dvec.inl spelling
  `r.y = (a[2] * b[0]) - (a[0] * b[2])` (with the parentheses; without them the schedule
  breaks) gives retail's order and the same instructions otherwise. Changing Math3D.h's
  CrossProduct to that spelling loses five exact physics functions, so it is a per-site
  choice (`PlacementCross` in the sample).
- **A factor repeated in several rows becomes one spilled common subexpression.**
  Bike::LoadBike (`0x004079c0`, 5268 to 6224 of 6745): retail computes the wheel mass
  (`baseWeight * 0.05f * 0.0310559f`) into a register, then the diameter square (spilled to
  a frame home), and only then the `* (1.0f / 12.0f)` factor, stored once with `fstp` and
  read by the three gain rows. Writing `(wheelMass * (1.0f / 12.0f))` in every row gives
  that order; a named `wheelMk` computed before or after the diameter does not (VC6
  computes a named factor at its statement, and moves the whole mass product after the
  diameter when the statement follows it). The factor's home also joins the wheelPos/rider
  factor slot, which put the loop spills back into retail's frame order.
- **Assigning a constant vector from a Math3D temporary changes its register allocation.**
  Tire SetRenderContext (`0x00513490`, 199 to 201 of 201): a CollisionVec3 zero filled
  component by component from a float local stays in registers across the loop but gives
  x and z each other's register. `Vec3 zero; zero = Vec3(0.0f, 0.0f, 0.0f);` (the inline
  constructor, then the inline assignment) gives retail's x edi, y edx, z ebx. The
  initialised `Vec3 zero(0.0f, 0.0f, 0.0f)` keeps the old allocation, and the one-argument
  splat constructor is worse. The same form fixed the frame of CollisionObject
  GetWorldBounds (`0x00436100`, 798 to 804 of 804): its diag(half) rows written
  `rows[0] = Vec3(h->x, 0.0f, 0.0f)` (rows a `Vec3*` view of `float hm[3][3]`) give
  retail's zero temporary slots where element-wise stores swap two of them. Inside an
  inline helper the same assignments emit a longer body (861 bytes).
- **A product with a zero float local keeps the subtraction of zero.** BikeAI
  SimulateLookAhead (`0x0040eca0`, 1479 to 1511): `accR -= vR * drag` with
  `float drag = 0.0f` compiles to retail's `fld 0.0 ; fld accR.x ; fsub st(1)` for x and
  an immediate zero stored to a slot and read by `fsub` for y and z. VC6 propagates the
  local's value only after the products exist, so the zero is not folded into the
  subtraction. A literal `vR * 0.0f` or a `Vec3(0, 0, 0)` operand folds the subtraction
  away. Read the retail `fsub` of a zero as such a zero-valued local, not as dead code.
