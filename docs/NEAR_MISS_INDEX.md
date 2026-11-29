# Near-miss index
Every near miss kept in the repository (`samples/**/*NearMisses*.cpp`, the
`"expect": "partial"` entries of every `targets.json`, and unregistered
functions of `src/` files whose VA is bound), compiled with the calibrated
VC6 profile and compared with retail through `tools/frame_layout.py`
(docs/VC6_FRAME_LAYOUT.md). Classes:

- **a**: the instruction stream is retail's once frame displacements are
  masked; only the assignment or sharing of stack slots differs.
- **b**: slot differences plus other differences (register choice,
  scheduling, operand order, block layout, missing or extra code).
- **c**: no slot differences; the code itself differs.

Score is strict (relocations resolved) matching bytes over compared bytes;
"masked" means the sample has no complete bindings, so relocation bytes are
ignored. "what differs" is the first difference the scan found, not a full
diagnosis; the sample headers hold the forms already tried. Regenerate with
the scan described at the end.

The score column was re-measured on 2026-11-28 with tools/match_one.py
(strict; retail extent from the registration or the status comment). Where a
later change moved the score, the "what differs" note can describe the
earlier build; the status comment next to the definition and the unit doc
are current.

Counts: a 2, b 94, c 69, total 165. The three class (a) functions of the
first scan (Cube `0x0043d230`, GUIManager::SetUp `0x004853b0`,
VisibilityClipper::SphereInFrustum `0x0052fbb0`) are exact: their slots were
homes in dead argument slots, which VC6 hands out in the order of the
arguments' first use in the source (docs/VC6_FRAME_LAYOUT.md, fact 9).
Game `0x00467b70` (class a, 761/775) is exact too: retail's compare reads
`type` (`type == REG_DWORD`) where the candidate read `size`, so the
"use-count change" `tools/frame_layout.py` proposed was a different variable
in the same instruction, not an extra reference. Check what retail's
instruction addresses before adding uses.
FileStream open `0x00460f50` (class c, 284/957) is exact too: each branch
declares its own message buffer. With one function-wide buffer VC6
cross-jumps error blocks of one branch into identical tails of the other;
retail keeps them apart. When retail repeats a tail that VC6 merges across
branches, try locals declared in the branches.
TrackOverlay `0x005194b0` (class b, 246/844 masked) is exact too: retail
computes the LOGFONT face-name address in both branches of the face test,
and that second use raises the LOGFONT's uses per byte above the two
rectangles', so it sits below them as in retail. A slot order that the
scan calls "differs" can come from a reference VC6 duplicates into branches.
MoveBox `0x00428db0` (class c, 773/789) is exact too: passing the point to the
inline transform through a local pointer (`const Vec3* point = center`) makes its
components newer leaves than the matrix elements, so the z row loads them first as
retail does; grouping the x row's first two products does the same for that row.
SoultreePhysicsBaseObject::RunSteps `0x00502f60` (class c, 1804/1930) is exact
too: declaring the merge output `mergedNormal` at loop scope instead of in the
touching block lets the respawn block's `placedForward`/`placedUp` pair with
`mergedArm`/`mergedVelocity` and frees `placedPosition` for the integration
temporary. When only displacement sizes differ, read the
`/FAs` symbol table for which sibling-block locals share a slot.
SoultreeObject::GetWorldBounds `0x004fe8a0` (class b, 606/618) is exact too, in
soultree.cpp: the centre's x row written flat (`c.x * _11 + c.y * _21 + c.z * _31 + _41`)
with the y and z rows still grouping their last two products moves `pop esi` before the
a[2][2] store. Grouping all three rows alike had been tried; a per-row sweep of the
twelve sum shapes (orders x groupings) found it.
Vehicle slot 74 `0x005281b0` (class c, 528/539) is exact too, in Vehicle.cpp: the product is
stored straight into `field_0x4e8` and the abs test reads the member (`k` is copied from it
inside the branch), so VC6 stores the member before the `fcom` as retail does. A local `k`
stored to the member, or copied from it before the test, leaves the compare ahead of the store.
SoultreeObject::SetAxesIn `0x004fc050` (class b, 1137/1171, same instructions) is exact too:
one `Vec3 x` at the block's scope holds the orthogonalising cross product and later row 0,
where the candidate had a separate `normal` in the orthogonalize block. Retail kept the two in
one 12-byte slot and every call result in another; blocks, inline helpers and scope changes
cannot make VC6 colour two locals that way, a reused variable does. When /FAs shows two named
vectors with disjoint lives in one slot and the temporaries apart, try one variable.
BikeAI PathSteeringDirection `0x0040e510` (class b, 1884/1936) is exact over its 1935 code bytes
(the 1936th is the nop aligning `0x0040eca0`) by the same lever plus two leaf-order forms: the
single-point tail's flattened direction is the function-scope `seg` reused, not a separate vector
(retail keeps both in one slot; the extra references also restore the use-density order of the
two 12-byte slots, 1925), the walk length sums `((x*x) + (y*y)) + z*z` (y product first, 1933),
and `seg.y = 0.0f` follows each neighbour-segment difference (a dead flattening store that makes
seg.y's x87 leaf older than `t`'s, so the step's y product loads `t` first, 1935). A named local
that VC6 packs into a dead argument slot while retail has it in a frame slot is a sign of a reused
variable.
SoultreeRefreshContacts `0x0043ad80` (class c, 604/615) is exact too, in CollisionPoint.cpp:
the single contact's `offset - k * normal` is summed through InlineSum (returned through the
three-float constructor), which stores the copy's y after the `fstp` of z as retail does; the
member-store `operator+` stored it before. The owner transform is the canonical
`SoultreeObject::LocalToWorldPoint` with its returned temporary bound to a const reference.
Track::IsInsideStrip `0x00516ef0` (class c, 1032/1042) is exact too, in Track.cpp: each
edge test is a macro over the edge pointers (an inline helper's parameter copies made the
second product's factor order a symbol tie-break), and the two centre points are local
pointers, which makes `b.z - a.z` the first factor loaded on the edge to the centre as in
MoveBox `0x00428db0` ([VC6_OPERAND_ORDER](VC6_OPERAND_ORDER.md)).
TrackRecordDlg::ListHighScoreTracks `0x0051ffe0` (class c, 926/932) is exact too, in
TrackRecord.cpp: the scan result held in a `more` local that the loop condition reads
again (`int more = CurrentName(found); if (more) {...} while (more) {... more =
NextName(found); if (more) {...}}`) makes VC6 compare it with the ebx zero
(`cmp eax, ebx`) as retail does. `if (CurrentName(found))`, an `ok` local tested once,
`!= 0` and `> 0` give `test eax, eax` ([VC6_ZERO_REGISTER](VC6_ZERO_REGISTER.md)).
DrawableGridNode::DrawVisibleBlock `0x00480ad0` (class b, 395/438) is exact too, in
Griddraw.cpp: each arm assigns all four range values and the counts are differences of
the range records (`ranges[block].end - ranges[block - 1].end`), the form the sibling
block walk `0x00481300` uses, not `- vertexStart`. That gives retail's eax zero and its
esi/edi roles; about 90 placements of the zero initialisers had not.
That block walk, DrawableGridNode::WalkSlot4Block `0x00481300` (class c, 121/216), is exact
too, in Griddraw.cpp: the outer loop steps a row counter and names the row offset
(`int j = row * 16;`), which keeps `i + j` grouped (`lea ecx, [edi + ebp] ; add ecx,
table[quad]`). The `j += 16` loop its siblings `0x0047ef80` and `0x00480ad0` use, every
order and bracketing of the three index terms and an inline `row * 16` all compile VC6's
`mov edx, table[quad] ; add edx, edi ; add edx, ebp`; a `row << 4` local is worse.
SoultreeObject::WorldToLocalDirection `0x004fd710` (class c, 203/205 masked) is exact too,
in soultree.cpp: the copy is inverted with the same `InvertRigid` as its sibling
WorldToLocalPoint, not transposed. VC6 drops the translation row that nothing reads, but
its products were turned into IL first, so `m._11` gets its leaf before `v` is copied and
the x row loads `v.x` first. The y row is then `v.z * m._32 + (v.x * m._12 + v.y * m._22)`
(best of the twelve sum shapes). Optimised-away code still ages leaves: when retail's order
needs an operand to be older, look for the computation a sibling performs and discards.
TireBuildFrame `0x00515880` (class c, 699/703) is exact too, in src/krusty2/tire/Tire.cpp:
y's components are read into scalars (`float yx = y.x, yy = y.y, yz = y.z;`) before the
cross c = y x z, so all six c products load their z operand first as retail does. A dead
read of `y.z` alone does the same; the operand orders and groupings tried before could not
make the y leaves older than the z leaves.
SoultreeMergeContacts `0x0043aa30` (class c, 838/845) is exact too, in CollisionPoint.cpp:
the loop adds the contact's y into the sum through a pointer to it
(`CollisionVec3* total = &sum; ... total->y += ...`), x and z directly. sum.y is then never
stored directly, so `sum * (1/merged)` multiplies it component-first (`fld sum.y; fmul st(1)`)
and x and z scalar-first, as retail does (rule 6 of
[VC6_PATTERN_CORPUS](VC6_PATTERN_CORPUS.md)). All three through the pointer makes all three
component-first; CollisionObject's mean idiom is inert. When one component of a
stack aggregate takes the other x87 form, look for how that component alone was stored.
SoultreePhysicsBaseObject slot 6 `0x0040b410` (class c, 426/432) is exact too, in
src/reconstructed/SoultreeDrag.cpp: the scaled branch builds its product in a named
temporary (`Vec3 scaled = scratchVector * (limit / length); *speedBudget -= charge;
drag = scaled;`), so the budget `fsub` comes before the copy's z load as in retail.
Subtracting before the product is worse (164/434).
BonusObjectManager::Tick `0x0048ccc0` (class c, 1299/1308) is exact too, in
src/reconstructed/Krusty3DObjects.cpp: the size numerator is computed into a named local
before the length is stored (`float width = distance * targetScreenWidth; cameraDistance =
distance; sizeFactor = width / (CameraZoom(camera) * frameWidth);`), so the camera load
precedes `fst [esi + 0x1ec]` as in retail. VC6 does not move a load above an earlier
store; when retail loads before a store, the load must already come first in the source.
KrustyUI `0x004988a0` was already exact in src/reconstructed/KrustyUI.cpp (stale row).
Camera::UpdateMatrices `0x0042ee30` (class c, 487/492) is exact too, in
src/reconstructed/Camera.cpp: the radian field of view passed to ProjectionMatrix carries
a `(float)` cast, as the half angle of the focal length already does. The cast emits
nothing but is one more IL unit before the first MatrixMult, which moves its
`sub esp, 0x40` into the slot after `mov edi, esp` as in retail. The probe-store ruler
(k dead stores to an extern int array: one store anywhere between the ProjectionMatrix call and
the product gives retail's order, two do not) sized the gap at exactly one unit; when a
scheduling-only row needs k units, look for no-op casts and conversions first.
PCCentralBikeRiderDlg::Tick `0x004d72c0` (class b, 1237/1291) is exact by the same idiom, in
src/reconstructed/ProCircuitProcs.cpp: each D3DRMVectorRotate angle carries a `(float)` cast
(`(float)(dx * 0.015707964f)`, `(float)(frameTime * 0.39269909f)`), which places the
`mov edi, esp` of the by-value LookAt copy after the loads as in retail; one cast fixes one
arm. The two casts also make DlgProcs `0x0044fae0` and SelectGamePicProcs `0x004f8820`
exact (1235/1235, 1268/1268) with the same two casts.
Two broad scans on 2026-11-11 closed no row. Dead initialised `int` locals (0..40) at
function top, over about 45 rows: no row improved. Single extra compiler flags on top of
`vc6_o2_mt`, over about 57 rows with gaps up to 15 bytes: `/Z7` dropped or replaced by
`/Zi`/`/Zd`, `/J`, `/Zp1`-`/Zp16`, `/Gy`, `/GF`, `/Gf`, `/Oy-`, `/Op`, `/Oa`, `/Ow`, `/GB`,
`/G4`-`/G6`, `/Gs`, `/GZ`, `/Za`, `/Ob1`, `/Ob2`, `/Oi-`, `/QIfist`, `/Ge`, `/Ox`, `/Ot`, `/Os`,
`/MD`, `/ML`, `/GX-`, `/GR-`, `/Gi`, `/Gm`, `/Gd`, `/O1`, `/Og-`. A few partial rows gained a
few bytes (ResourceManager `0x004e9030` `/Oa`, EcoSystem `0x00457480` `/Ow`, Terrain
`0x005059d0` `/G6`, GR_BitString `0x00423b70` `/Ge`), but none closed and nothing else
supports those flags for their units.
GridNode::FindLeaf `0x00484d70` (class c, 81/90) is exact too, in
src/reconstructed/GridNode.cpp: written as a tail call into the child (as GetCellCorners
in the same unit is), through an index local with the child slot read twice
(`if (!children[index]) return 0; return children[index]->FindLeaf(x, z);`). VC6
eliminates the tail call into retail's loop with the index in eax and gridX/gridZ
compared through ecx/edx. A child local makes VC6 reload `children` (20/93), and the
~110 explicit walks stayed at 81. When retail loops where a sibling recursion was
eliminated, try the recursive form with the sibling's spelling.
DrawableGridNode::ReadNode `0x0047e600` (class c, 1605/1617) is exact in
src/reconstructed/Griddraw.cpp: the two minimums are copied into float locals just
before the extent products (`float minX = data->gridMinX; ... cell * minX`), so they
are the newer leaves and load first; the copies fold away. MultiPlayerDlg::AddChatLine
`0x004f3720` (class b, 92/380) is exact in src/reconstructed/SelectGamePicProcs.cpp:
the name lookup is its own early return ahead of the system/player split, which gives
VC6 retail's flow graph before jump threading. PoseRotation `0x004a7fd0` (class c, 1097/1121) is exact
in its sample through the function-local definition count (docs/VC6_OPERAND_ORDER.md 2.4).
FileStream::Write `0x004618e0` and CheckHeader `0x00460db0` are exact in
src/reconstructed/FileStream.cpp: the file handle is read into a `FILE* file` local and
passed to the calls, which shifts VC6's scratch-register rotation to retail's.
ToolTip::ShowControlToolTip `0x00486b10` is exact in src/reconstructed/GUIManager.cpp
through a POINT copy then `position.y += 16` in the pointer branch.
EventManager::LeaveRaceForMenu `0x0045e710` (inline `EnableToolTips` setter) and
HandleReceivedMessage `0x004afa90` (a `sender` local before the SendRaw arguments and
a `message` pointer held across EnterCriticalSection) are exact by the same rotation lever.
CollisionObject::HullVsHull `0x00436720` (class c, 936/962) is exact in
src/krusty2/collision/CollisionObject.cpp: the contact normal is copied by value into a
`normal` local and all three rotations go through the one inline helper, which changes
leaf age and the register base. A sweep of initialised-local counts (k = 0..15) across
about 90 physics, race and camera rows is flat for most; where it varies it is mostly
period 8 and never fixes scheduling (push order, `sub esp`, store placement).
ChatOverlay::CollectRacers `0x0051d730` (class b, 214/510 masked) is exact in
TrackOverlay.cpp: both `NameOverlay::Create` calls read the render context in place
(`(RenderTarget*)renderContext`). An inline accessor in an argument list is loaded ahead
of the other arguments; the member read gives the natural right-to-left interleaving.
The same session took UIDropDownList::LayoutParts `0x0047a400` to 887/962 (use the shared
value first, then `scroll.bottom = list.bottom - 2`) and UIListBox::ButtonDown
`0x00477e90` to 320/342 (`rect.bottom = rect.top + GetRowHeight(row)` with no height local).
Vehicle::ApplyBodyContactImpulse `0x005265d0` (class b, 405/555) is exact in
src/krusty2/vehicle/Vehicle.cpp: the solver call is written once per `crashState` arm, as in
the sibling ApplyStaticContactImpulse. A `c ? &a : &b` argument is evaluated whole ahead of the
pushes; retail tests first and picks the address with `lea/jne/lea` in place. A
`ProCircuit* circuit` local inside the pro-circuit block takes CreatePodiumScene `0x0045d480`
to 4167/4247, and a 0-based `slot` place loop with `position` declared at the top of the body
to 4198/4247.
Compiler flags (s21, `MCM2_EXTRA_FLAGS` of `tools/rank_near_misses.py`): EcoSystem `0x00456890` and `0x00457ed0`,
Griddraw `0x0047e600`, CacheTexture `0x005102d0`, ResourceManager `0x004e9030`,
TextService `0x0050ba00` and the FollowCamera constructor `0x00462ee0` are unchanged
with `/G3`, `/G4`, `/G5`, `/Ox` or `/Ob2`, and unchanged or worse with `/Oy-`, `/Op`,
`/QIfist`, `/Oa` or `/Ow`; `/G6` is worse (`0x00456890` 356 -> 260). In Git Bash set
`MSYS_NO_PATHCONV=1`, or the `/` flags are rewritten into paths and silently ignored.
`/Oa` and `/Ow` cut the instruction diffs of GR_BitString `0x00423b70` and FileStream Seek
`0x00461340`. They are not per-unit flags. Both break exact functions of the same unit,
and `0x00423b70` reloads a mask after a pointer store, a load both flags drop. See
[per-unit optimisation flags](VC6_MATCHING.md#per-unit-optimisation-flags).
KrustyBike's constructor `0x0048fa60` (class c, 472/532) is exact too, in
src/krusty2/vehicle/KrustyBike.cpp: VC6 fills the load delay of a struct copy with the two
stores that sit a fixed number of statements before the end of the block, not the next
two. Writing the two stores retail hoists (+0x11b8/+0x604) at that position (after
nextLapGate) reproduces retail; the earlier attempts kept them next to the copy.
Re-measured 2026-11-14 for this constructor, and the claim holds here: with the pair at
ten other places in the block VC6 always hoists the two statements that have 31 and 30
statements after them, whatever they are; removing one statement after that position
(an int, byte or float store, or a whole Vec3 copy, each counts one) moves the pick one
statement down, and removing one between the copy and the pair does not move it.
Vehicle's constructor `0x005257a0` (693 to 734/745 with the same move) does not follow
the rule: there the pair lands in the copy from 66 different positions (see the comment
above it in Vehicle.cpp). So measure before relying on the count: move the pair, or drop
a late statement, and look at which two stores sit inside the copy.

DrawableCube::LoadTexturesAndCoords `0x0043e0b0` (class c, 30/352) is exact too, in
CubeDraw.cpp: a per-face running cell index (`int index = 0` per face, `index++` with
the column) and direct `s_cellVertices[face][index][k]` stores give retail's row-exit
pointer; every cell-pointer form folded the row away. The same counters take
BuildFaceGeometry `0x0043dc60` from 121/1064 to 1100/1104.
BuildFaceGeometry `0x0043dc60` (class c, 1100/1104) is exact too, in
CubeDraw.cpp: the column coordinate is one named local,
`int x = column * 128 - 256;` at the top of the loop body, and the two faces that need
the mirrored value use `-x`. VC6 still strength-reduces `x` and `-x` into two induction
variables, but spills `-x`'s first, as retail does; every spelling of the two expressions
written out per case gives the other order. Naming the mirrored value instead, both
values, or the row coordinate too is equal or worse. When two induction-variable spills
of mirrored expressions swap, name one of them and negate it for the other.
Scene::ReadStaticModels `0x004ecd60` (class c, 4534/4536) is exact too, in
src/reconstructed/SceneManager.cpp: `count` is declared at function scope and
cleared (`count = 0;`) with the other counters at the top, so its leaf is older than the
element offset's and the name terminator adds it last (`add edx, ebx` then the count).
A block-local `int count = ...` at its first use, an uninitialised function-scope
declaration, or clearing `length` instead do not. The same early clear (`remap = 0;`)
fixes the reload order in GatherModelTriangles `0x0042c260`. When an integer
`[base + index]` or add has its operands the other way round, give the younger local an
early assignment at the top of the function (docs/VC6_OPERAND_ORDER.md 1.2).
ChatOverlay::DrawNameTag `0x0051e3f0` (class b, 966/974) is exact too, in
TrackOverlay.cpp: the growing arm of the width test ends with its own
`SelectObject(dc, font); return;` and the clamp store follows the `if`. VC6 tail-merges
the duplicated epilogue, so that branch's bytes do not change, but the arm is no longer
the last block in source order before the next branch, and the scratch-register rotation
(eax, ecx, edx in turn per temporary) enters that branch one register later. The
positions block also reads `racers[index]->position` without a block-local pointer. When
every register after an if/else is one rotation step off, change which arm comes last.
BikeRace::AimCamera `0x0041eb20` (class c, 1699/1710) is exact too (in BikeRace.cpp): the camera view's inline
`TargetShadowCaster` (BikeRace.h) stores `shadowCaster = caster` before
`isSettled = 0`, as its two siblings store their target first. VC6 emits the 0x274 store
ahead of the 0x38c one for both orders, so the arm that calls the inline matched either
way; the difference showed only in the next arm, whose temporaries start one rotation step
later when the argument's store is the inline's first statement. When an arm is one step
off and nothing in it moves, look at the statement order of an inline expanded in the arm
before it, even if that arm already matches.
TextService::LayoutText `0x0050ba00` (class b, 770/802) is exact too, in TextService.cpp:
the glyph cell's extents go through file-local inline helpers (`RectWidth(cell) * 255.0f`),
not `(cell.bottomRight.x - cell.topLeft.x) * 255.0f`. Two vertex stores slipped one place
in VC6's scheduling window; a dead-store ruler showed retail's block holds one more IL
tuple ahead of the vertex stores, and the inlined accessor supplies it without code (the
helpers declared but unused change nothing). As Rectangle2D members the function is exact
too, but the header's two extra declarations move BikeRace::CreateRacers. When a long
store run is scheduled one slot off and the ruler says one tuple is missing, look for an
accessor the original probably called.
Wrecker slot 10 `0x005306e0` (class c, 4174/4178) is exact too, in wrecker.cpp: the
carry-over's rigid inverse (`WreckerInvertRigid`) reads the translation into scalars
(`float x = m->_41, y = m->_42, z = m->_43;`) before the negated dots, as soultree.cpp's
InvertRigid does. The copies emit nothing; they are three more local symbols ahead of the
first product, and VC6 orders the equal-cost terms of `relative._23` by that count (two
dead ints in the helper, or one pointer copy per WreckerStep expansion, do the same; two
to seven dead ints in the body of Tick give the term order but move the hitCenter loop).
Locals of an inline helper and locals of the caller body do not count alike here: when a
count lever works only as dead locals, try the helper forms the codebase already uses.
DebugOverlay::LoadFont `0x00447a00` (class b, 463/980 in the unit) is exact too: the
`goto failed` label moved into the last failure arm (docs/DEBUGOVERLAY.md). When retail's
shared epilogue follows the success return and an early failure has its own `xor`, put the
goto target inside the final failure arm.

| TU | VA | score | class | what differs |
|---|---|---|---|---|
| audio/PCAudio | `0x004bdc00` | 91/483 | b | retail extent 483; `while (1)` gives retail's top-tested queue loop (155 insns); left: retail ebp=audio, ebx=&cs then loaded, edi=&sound cs, ready/bytes spilled (frame 0xc vs 8) |
| audio/PCAudio | `0x004be910` | 108/158 | c | 6 code diffs: retail adds `mov [esp + N], edx`; retail adds `mov [esp + N], edx` |
| camera/FollowCamera | `0x00462ee0` | 100/564 (511 with the plain store list) | c | constructor: the canonical source keeps volatile accesses that model retail's write order before a guarded destination faults (FollowCamera.cpp status comment); the post-call copies match; VC6 fills the +0x29c vector copy's load-delay slot with the +0x274/+0x2dc zero stores where retail uses +0x2e4/+0x276 (28 positions of the pair and 29 of the copy tried) |
| camera/FollowCamera | `0x00463a30` | 927/4058 | b | slot 45 (keyboard/joystick controls), 138 code diffs; aligned instruction ratio 0.937 (src/reconstructed/FollowCamera.cpp) |
| camera/FollowCamera | `0x004650e0` | 429/1014 | b | frame 0x18c as retail (second cross product normalised straight from the call); retail keeps the first product's components in memory temporaries and reads them for the second; branch targets of the two `je` tests. Ruled out (2026-11-11): every inline side-cross spelling (Vec3 constructor, member stores, named float temporaries, operator[], by-value or out-reference helper) keeps the components in x87 registers (514-518); /Op reaches 553 but the sibling FollowCamera::Tick drops 3659 -> 293 under it, so it is not the original flag |
| camera/FollowCamera | `0x00465c20` | 3659/3672 | b | 4 code diffs: retail adds `lea ecx, [esp + N]`; retail lacks `lea ecx, [esp + N]`; slots differ |
| camera/KrustyBikeCamera | `0x00497e20` | 337/376 | c | 10 code diffs: `mov ecx, [A]` vs `mov edx, [A]`; retail lacks `lea eax, [esp + N] ; mov edx, [ecx + 0x~` |
| ecosystem/EcoSystem | `0x00456890` | 356/369 | c | 2 code diffs: retail lacks `fmul [eax + 0x5a8]`; retail adds `fmul [eax + 0x5a8]`; redundant parentheses on the differences, products and detail-band casts (225 combinations) do not move it |
| ecosystem/EcoSystem | `0x004570a0` | 103/386 | b | retail keeps the definition-table entry in `edi` across the position conversions (`mov edi, [eax + ecx*4 + 0x58]`); register choice in the shape store blocks |
| ecosystem/EcoSystem | `0x00457480` | 561/2629 (in the unit) | c | 3 code diffs: `mov edi, 1 ; mov [esi + 0x30], edi` vs `mov dword ptr [esi + 0x30], 1`; `mov [esp + N], edi` vs `mov dword ptr [esp + N], 1` (the constant 1 of `method = 1` / `i = 1` kept in `edi`); VC6 over-caches: two counted stores with `edi` already pushed for the string expansions, reproduced by a probe ([VC6_ZERO_REGISTER](VC6_ZERO_REGISTER.md)) |
| ecosystem/EcoSystem | `0x00457ed0` | 1105/1153 | b | retail reads the cylinder height right after the fild, before the `j` spill store; paren sweeps (216), statement orders and split cos/sin locals do not move it. Evidence only (2026-11-14): an int-typed height temporary read first in the body plus 2..7 more function-scope local definitions is byte exact, so the missing piece is an integer temporary and a definition count; no readable form gives the integer temporary (float local, reference, Vector3 member: x87 carry) |
| ecosystem/EcoSystem | `0x00458da0` | 457/461 | c | four SIB operands `[esi + eax]` for `[eax + esi]`; the `name[length] = 0` byte store flips the later array-base/induction order (without it the loop has retail's order; each further variable-index byte store toggles it); no code-neutral form found (~60 forms incl. paren sweeps, zero-store spellings, loop shapes, 0..40 typedef shift). Round 10: the toggle is a late-folded test, not the byte access: any test of a non-const local with a known value before the loop (`int flag = 1; if (!flag) return;`, `fopen(name, flag ? "a" : "w")`, ...) gives 461/461 with no extra instruction; front-end-folded tests (literals, const/enum, repeated `if (!file)`) stay 457. Not applied: no evidence for which test retail had (forms in the sample header) |
| ecosystem/EcoSystem | `0x00459ce0` | 508/3257 | b | aligned 741 of 904; the cluster test branches in place in each TGA format as retail (72 conditional jumps); left: scalar slot order, register choice, VC6 threads the `mode == 5/6` arms past `if (mode)` (retail repeats the test), cluster loop rotation |
| ecosystem/EcoSystem | `0x0045b060` | 3714/3967 | c | same size and frame (1024/1045 aligned): the first loop guard compares `remaining` with the zero register before the offset stores, x87 scheduling in the lit-face block (+0x8d4..+0x931) and the alpha/leftColor load order at +0xc1c; the uScale quotient was inverted (logic fix) |
| game/BikeRace | `0x00417ed0` | 2805/6756 | c | Create, in src/reconstructed/BikeRace.cpp: retail stores `z*z` of each vector length to a stack temporary (`fstp [t]; faddp; fadd [t]`); the girl block's temporaries sit 4 to 12 bytes apart |
| game/BikeRace | `0x00419970` | 13400/13428 | b | CreateRacers, in the unit: every scalar slot is retail's (XOR EDI/MOV EBX at +538 depend on a TU-wide declaration count, currently in retail's order, BIKE_RACE_STATE_CONNECTIONS.md) and one function-scope recorded bike/rider pair serves both replay blocks; left are a prologue store slot, two early register choices, one load/store order, one SIB order and the own-texture 0x40-byte pair swapped (a use-count tie) |
| game/BikeRace | `0x0041f1d0` | 313/887 | c | NextCameraTarget, in the unit: retail keeps 0 in edx from the first instruction (`cmp [edi + 0x3430], edx`, `xor edx, edx` after calls) and has three 0x0041eb20 call copies; the objects scan's found path calls and returns (second copy) and the racer-slot helper re-reads the player count (887 bytes, linked 0.829) |
| game/BikeRace | `0x004210f0` | 466/2981 | b | WriteRelativePositions, in the unit: retail's call sequence through the out-of-line Vector3 constructor (0x00404e60), dot (0x0040ae30), scale (0x005015b0) and operator+/- (0x00421cb0/0x00421d00); register choice and scheduling differ (2960 bytes, linked 0.981) |
| game/DeviceSetup | `0x00448560` | 170/1011 | b | 35 code diffs: retail adds `push edi`; `push edi ; xor ebp, ebp` vs `xor edi, edi`; frame 0x11c vs 0x118 |
| game/EventManager | `0x0045d480` | 4198/4247 | b | frame size 0x460 and extent match; the squared lengths square each component as retail with `xx`/`yy` locals, but retail spills the z square to [esp+0x1c] (so the +0x1c/+0x20 homes swap); that swap is the only diff left |
| game/PCGame | `0x004c0d10` | 1776/1790 | c | retail stores the surface description's size right after the memset, VC6 after pushing the 0x005119c0 arguments ; helpers, a derived-struct constructor, pointer/format locals and sizeof spellings do not move it (retail stores it after the pushes in the matched 0x004c5950) |
| game/QuarryStuntEvent | `0x004de590` | 2044/7951 | b | the loader, in src/reconstructed/QuarryStuntEvent.cpp: 2206/2208 insns, linked 0.986, frame 0x650 equal; slots below 0x1c, register choices in the budget tree and fog/sky block, the collision loop head and the racer loop's esi/edi left (docs/QUARRYSTUNTEVENT.md) |
| game/QuarryStuntEvent | `0x004e14a0` | 166/1756 | b | 9 code diffs: `mov edx, [A] ; test edx, edx` vs `mov ecx, [A] ; test ecx, ecx`; `mov eax, [ecx + 0x26c0] ; lea edx, [eax~` vs `mov eax, [eax + 0x38] ; mov ecx, [eax +~`; slots differ |
| game/UiInfo | `0x00522440` | 383/427 | c | 2 diffs: retail schedules the +0x2828 store after `mov edx, 2` and places the second 0x1ec-byte rep movsd after the +0x196c store; ~21,000 store-order/copy-form/zeroing variants swept |
| game/UiInfo | `0x005238f0` | 190/357 | c | block layout and the single `return 0` tail are retail's; retail keeps fopen's result in eax until the found block (`mov edx, eax` there), VC6 here gives `file` edx after each fopen |
| gameui/MediaControl | `0x004a2560` | 53/656 | b | 29 code diffs: retail adds `push ebp`; slots differ |
| inputdevice/PCJoystickDevice | `0x004c3100` | 699/1528 | b | 1657 B at retail size, counts equal since FilterAxisSpike returns the spike value from inside the filter test (`return (...) ? current : value;`; was 102/1449 masked with an extra `push ebp`/`xor ebp, ebp`); left: the `mov reg, [edi]` load order in axis cases 0/1 and the frame-local order (axis/count/i/events). Before: Linked 0.915. Retail's arm-local spike temporaries (ebx/ebp, a separate `mov eax, [edi]` on the unfiltered path) leave no register for VC6's zero; FilterAxisSpike taking `const unsigned long&` gives aligned 314 of 416 (from 356) |
| inputdevice/PCJoystickDevice | `0x004c3790` | 453/454 | b | one instruction: retail pushes the zero register (`push ebp`) for the release arm's QueueEvent argument, the candidate pushes eax; `int pressed = buttonStates[i].state = state.buttons[i] >> 7;` took it from 373 (src/reconstructed/PCJoystickDevice.cpp). The scratch rotation runs on from the axis block: retail's release arm starts one turn later than any form found (round 9 list in JoystickImmediateState.cpp) |
| io/FileStream | `0x00461340` | 644/702 | c | inline `FileOf(FileStream*)` accessor at the three ReadXorDecoded calls and the tail as a nested `if`; left: origin/offset in ebx/ebp swapped, plus the scratch rotation of the fseek/fclose arguments |
| io/FileStream | `0x00461640` | 545/663 | c | `FileOf` at the four fread calls and `if (!...) return count - 1; return count;` for the empty-buffer decoded read: every instruction is retail's, but one cross-jump keeps the other copy (36 return spellings and all 127 `FileOf` subsets tried) |
| io/FileStream | `0x00461b90` | 255/282 | c | 3 code diffs: retail stores the 0xfa seed inside the inlined strcat and sets up the name pointer right after strlen |
| krusty2/broadphase/Quadtree | `0x004dcac0` | 620/627 | a | x and z spill slots swapped (0x2c/0x30) |
| krusty2/broadphase/Quadtree | `0x004dcf20` | 182/331 | b | i and cell cached in edi/edx where retail reads their slots; z in esi; slot order differs |
| krusty2/broadphase/Terrain | `0x00507c10` | linked 0.899 (was 0.864) | b | differential emulation fixed two behaviour bugs (the smooth (0,1,3) normal blends corners 0, 1, 2; heights add `(base + slope_x) + slope_z`), bit-identical in 6000 cases; retail's dead smooth-normal store in the even (0,1,3) flat-shaded branch is reproduced; the rest is out of reach under the rules: retail inlines an `__asm` float-to-int helper (`fld [ebp-0x30] ; mov eax, [ebp-0x2c] ; fistp dword ptr [eax]`), which forces the EBP frame; candidate 3544 B (995 insns) vs 2963 B (970) |
| krusty2/broadphase/Terrain | `0x005059d0` | 894/2117 | c | TRN loader, 28 differing instructions (2117 B): VC6 caches 3 in ebx where retail caches -1 after the palette branch (about 80 forms tried, dead end); the ownedObjects slot pointer is set before the loop guard; one colour-key move order |
| krusty2/collision/CollisionObject | `0x00432260` | 441/458 | b | 2 code diffs: retail adds `mov [esp + N], eax`; retail lacks `mov [esp + N], eax`; slots differ |
| krusty2/collision/CollisionObject | `0x00436af0` | 844/852 | c | HullVsHullSwept: same size, frame and registers. contactCount is cleared before the relative-frame call, and the negated-rotation rows are grouped `(a + b) + c`, so the store sits between the pushes and the call as in retail. Left: one store of the zero temporary (zero.z) is scheduled one x87 instruction earlier than retail |
| krusty2/collision/CollisionObject | `0x00436e50` | 2109/2205 | b | HullVsModel: same instructions as retail; the x87 tail of the inlined product (rel._43/_44) is scheduled after the first SweptBoxOverlap pushes. 2026-11-14 probe: the interleave shifts with the number of instructions in the block before the tail, period 80; retail behaves as if the block held 2..6 fewer before scheduling. Helper spellings, statement positions and debug flags tried (source header) do not remove any |
| krusty2/collision/CollisionObject | `0x004376f0` | 695/707 | c | HullVsModelSwept: mean as ModelVsHull; the enabled test nests outside the element-pointer local and call, which fixes the loop's loads and the mean copy registers. Left: the schedule of the first by-value box copy (`mov edx, esp` placement); locals for the box pointer or copies of its vectors do not move it. 2026-11-28: as ModelVsHull, exactly 4 dead probe stores at the function start align the schedule (pdiff 0) |
| krusty2/collision/CollisionObject | `0x00437c20` | 712/716 | c | ModelVsHull: frame and slots match; mean written per component with `s` assigned inside the x product; the enabled test nests outside the element-pointer local and call (fixes the second push schedule and the mean copy registers). Left: one push schedule before 0x424730 (`push ecx` before `add eax, 4`); a box-pointer local or a half-extents pointer local does not move it; nor does reshaping the CollisionInvertRigid inline (float temporaries 183, row struct assignment 244, three row locals 220, unused locals unchanged); 2026-11-28: dead probe stores after the rel MatrixMultiply, k = 1..12, never align (pdiff 2..8), so the push order is not a block-count effect there. Exactly 4 dead probe stores at the start of the body block (after the swept forward, before the inline inverse) do align it (pdiff 0; k = 1..30 otherwise 2..44); inside the inverse they do not, and dead statements there (`;`, `(void)a;`, `{}`, `if (0) {}`, a dead pointer local) are inert. No code-free form found that does the same (inverse paren/cast/temporary/reference/in-place variants, xfA or rel pointer locals: 712 or worse) |
| krusty2/collision/CollisionObject | `0x00437ef0` | 857/906 | c | ModelVsHullSwept: frame 0x7c matches; mean and nested enabled test as ModelVsHull. Left: scheduling of the two box copies and one push; assignment after declaration, component-wise copies and the reversed declaration order do not move it |
| krusty2/collision/CollisionObject | `0x00438280` | 705/710 | c | ModelVsModel: as ModelVsHull, with the same per-component mean; an element-pointer local before the call fixes the mean copy registers. Left: one by-value copy schedule (`sub esp, 0xc` placement); 2026-11-28: dead probe stores at three anchors give no k with an aligned schedule |
| krusty2/collision/CollisionObject | `0x00438550` | 734/783 | c | ModelVsModelSwept keeps the last contact (no averaging); an element-pointer local before the call fixes the loop registers. Left: scheduling of the two box copies (as 0x00437ef0); assignment after declaration, component-wise copies and the reversed declaration order do not move it |
| krusty2/collision/CollisionObject | `0x00434eb0` | 1666/1885 | b | UpdateModelBounds: call pattern, size and frame match (named `lo`, `continue`, inverse pointer, guarded do-while); retail clears i before the guard, ax/az slots swapped, minBound/maxBound among the temporaries |
| krusty2/collision/CollisionObject | `0x00435830` | 890/1684 | b | SetTransform: per-element term order of the hull case's inline 4x4 product (retail 3,2,1,4 / 1,3,4,2 / ...; arena ordering, see VC6_OPERAND_ORDER.md 3.2; ~40 element-pointer, reference and bracketing forms recorded at the helper); frame 0x30 both |
| krusty2/collision/CollisionObject | `0x00439820` | 1309/1493 | b | SegmentTouchesObject: same instructions as retail; some temporaries in other frame slots, one `add esp` scheduled late; a struct copy of the inverse's translation moves p into retail's d slot (and fixes i/scaled) but reschedules the stores |
| krusty2/soultree/SoulTreePhysics | `0x00500220` | 578/639 | b | size exact (SoultreeDot for the denominator, member-wise `scaled`, the y/z-parenthesised Vec3-constructor cross SoultreeCrossCtorYZ for the axis); left: retail swaps the WorldToLocal result and `scaled` slots (and the impulse temporaries that share them), and the axis cross loads the other operand first in two products; declaration orders and operand orders are inert |
| krusty2/soultree/SoulTreePhysics | `0x00501e90` | 456/483 | c | size exact (dword-wise SoultreeCopyBits for both normalForce copies, Math3D CrossProduct to WorldToLocalDirection, dot product kept in the member with no local: 450 -> 456); left: normalForceMagnitude = 0 scheduled after the zero copy, and the y/z cross terms that use frictionForce.x load the leverArm component first (before the member form it was the leverArm.x terms; operand order, `a[2] * b[0]` spelling, local pointer/reference aliases, constructor-return cross and row order inert or worse) |
| krusty2/vehicle/Bike | `0x00405190` | 1758/2874 | b | 2865 B, the k ladder's 30-degree bound is the literal 0.5236f; aligned 710/742, frame 0xac: function-scope `r`, named copy `prev`, `tmp` reused for the angular copy and the slot 3 argument, uninitialised `otherVel` (provisional) with a statement-form `l14`, len2 as `z*z + (x*x + y*y)`; velA/blend/0x3ea temporary slot offsets |
| krusty2/vehicle/Bike | `0x004060c0` | 1677/1678 | c | second contact loop loads `[eax + ecx]` where retail has `[ecx + eax]` (Vehicle slot 7's identical loop gets retail's order). Removing both `BikeWheelDistance` calls of the `mode > 1` branch flips it; one call, helper reshapes, named lenSq/sum/reference locals, dead int locals (0-11), declaration order, `i[arr]`, pointer arithmetic, a `pts` alias in the loop (before it: worse), a split declaration, a bracketed divide, a nested test, a named element pointer, a while or `continue` loop, a separate `int j` and `active--` first do not |
| krusty2/vehicle/Bike | `0x00406ae0` | 107/2436 | b | retail has three bare `fistp` (inline `__asm`, docs/REBUILD_GAPS.md), hence its ebp frame; nested by-value clamp helpers give retail's memory temps; retail also repeats each leaf's clamp per branch; 118 code diffs: `push ecx` vs `push ebp ; mov ebp, esp ; sub esp, 8`; `jne @16 ; mov [esp + N], 0 ; jmp @20` vs `jne @18 ; mov [ebp - N], 0 ; jmp @22`; frame 0x0 vs 0x8 |
| krusty2/vehicle/Bike | `0x004079c0` | 6428/6745 | b | wheel kind via an early-return lookup (esi), three named squares in the shock-arm distance, AddWheel as two merged calls, the wheel mass factor as a repeated subexpression; left: spill homes of the loop values, store scheduling of the local string tables and Vec3 constants, x87 stack homes of the rider/wheel inertia squares (operand orders, a box-gains helper and reusing the length square are inert or worse; see PHYSICS_VALIDATION.md) |
| krusty2/vehicle/Bike | `0x00407440` | 188/485 | c | clamps are BikeMin(BikeMaxF(t,.25),.75) and BikeMaxF(BikeMin(a,32.2),-32.2), constants bound; left: retail's dead `cnt+=2` store (to the shared [esp+0x10] slot, tail-merged: the `idx > 2, idx != 10` arm also jumps into `add ecx, 2`), idx/next/step/cnt register roles swapped (declaration order of the four locals and `cnt += 2` placements in both arms are insensitive: VC6 drops the dead update), 0.0310559 read from the 0x550790 copy (binding gives 0x550ad0) |
| krusty2/vehicle/Bike | `0x0040a520` | 2084/2272 | b | the left-bar arms store `offset` and dot `base` as retail (a behaviour fix found by `tools/emu_cases/bike_steer_torque.py`; it cost 28 positions from 2112); axis references and zero-first `if (d >= 0)` arms, the steerTorque update (gain float locals, named delta) and the angle product match; left: the operator return temporary and base swap slots, cross products load the first-stored multiplicand (spin.x, push.x) first where retail loads it second (operand order inert), the airborne `test al, al` is scheduled earlier |
| krusty2/vehicle/Bike | `0x0040c000` | 154/1069 | b | retail has a bare `fistp` (inline `__asm`, docs/REBUILD_GAPS.md), hence its ebp frame; 60 code diffs: retail adds `push ebp ; mov ebp, esp`; retail lacks `fld [A]`; slot order differs |
| krusty2/vehicle/Vehicle | `0x005257a0` | 734/745 | b | leanCos/wheelForwardAlignment written where VC6 picks the hoisted pair (after throttleAxis), so 0x4b0/0x4b4 go into the weightForce copy as in retail; left: the `mov eax, 0x3ccccccd` (0.025f) load is one store early (before leanAxis' 0x4fc store). The load is not distance-limited: it always follows the last remaining 1.0f store from eax (driveForceScale), whatever stores are added or removed around it, and the pair goes into the copy from any place between throttleAxis and stepTime; retail keeps the load below leanAxis' store. leanAxis before driveForceScale puts the load right but swaps those two stores (741, a different pair) |
| krusty2/vehicle/Vehicle | `0x00527a20` | 840/870 | c | `normalLoad = 0` scheduled after the dword-wise zero copy (retail: between its second and third temporary loads); round 10: the store as a constructor argument of the zero vector and `Vec3(0.0f)` do not move it (837-841); round 15: the dot product kept in the member (SoulTreePhysics `0x00501e90` form) is 840-841, and a ruler shows the store's place is a block-distance effect, not statement order |
| krusty2/vehicle/Vehicle | `0x005286a0` | 762/784 | c | slot 56: two side-cross products load their multiplicands in the other order (retail side.y*a.z, a.x*side.z); source operand order has no effect; four named intermediates (facing, root, sine, cosine) give 762 |
| krusty2/vehicle/Vehicle | `0x0052a940` | 3229/3254 | b | 40 differing instructions (3257 B; backingUp and DriveForce's reversing are char). The lift tilt-axis arm is laid out after the Rotate(k) arm (30 control-flow forms, dead end); prevSpeed is loaded before the wheel-count store; some local slots differ |
| net/Net | `0x004aced0` | 361/370 | c | ring slot addressed through a byte-offset helper (fixes every SIB order); retail loads `from` before `lea ebx, [edx + edi]` for the system-message pointer, VC6 forms the pointer first (`mov ebx, edi ; add ebx, ecx`) and pushes system[2] from edx instead of eax |
| net/NetThread | `0x004af8e0` | 274/339 | c | a reassigned `unsigned char* buffer = s_ReceiveBuffer;` local gives retail's registers; one instruction left |
| physics/bikeai/BikeAI | `0x00415640` | 6063/6112 | b | schedule and frame size match (squared distance and k dot grouped `z + ((x) + y)`, start-up zero vectors cleared with a chained assignment so they store z-first like retail); the one-use temporaries above +0x100 sit in other slots (retail orders the block locals tmp, v, v, p, the candidate p, v, v, tmp; hoisting any single block local is inert or worse); the retail extent includes one nop of padding (candidate 6111 bytes) |
| physics/bikeai/BikeAI | `0x0040eca0` | 1479/17585 | b | 2026-11-28: the unit form (1479) now has retail's 132 calls and frame 0x938 vs 0x93c with `vF += shared - fwd * aF`; reads the complete TrackGame (`g_TrackGame->mode.raceSettings.eventType`, `childRoot`, ...) with no cast: aligned 3731 of 3966, frame 0x968 vs 0x93c; dir2's double cross in the parenthesised Vec3-constructor form gives 1479 and aligned 3740, the y + z grouped penetration dots 1542 and aligned 3739 (candidate 17382 bytes). With the cast views of the shared pointer it was 1218 and aligned 3402; a pointer declared with the view type gave the 1561/3760 state below. Before that: aligned 3760 of 3966 instructions (206 diffs); `right` built in a named copy; prologue matches (frame/flag initialisations before the dt clamp); frame 0x968 vs retail 0x93c (re-read with the fixed frame_layout; function-scope ground/normal vectors reach 0x938 with retail's temporary regions but move the inline switch-over, a bare post-loop block reaches 0x92c/0x938 with identical code and no strict gain); the ~60 two-use operator temporaries are the same set in a different quicksort-tie order. Retail keeps `up` (not address-taken) and the loop-head drag (`rf.x - 0.0`, `-32 - drag.y`) in memory; every drag spelling tried (7 drag x 3 force forms, address-taken/tracked padding, `v*0.0f`) is folded by VC6. Retail selects `side` by pointer and copies it to sideV and sideF at the merge (declaring sideF there: strict 1520 but aligned 3737 -> 3703, not kept) |
| physics/bikeai/BikeAI | `0x00413200` | 2153/4112 | b | KrustyBike member (rear look-ahead cross as the unparenthesised Vec3-constructor helper): frame 0x74 and most slots exact; first three locals at other offsets (`a` needs disp32; retail: c 0x5c, b 0x50, a 0x44 shared with `start`, steps 0, the WorldToLocalDirection/negated-cross temp alone at 0x68 -- moving a/b into the hit block gives retail's a/b/c offsets but merges the temps and shrinks the frame to 0x68; no a/b/c placement x start form beats 2026); operand order of the second lever cross product; ground-branch lean clamp keeps the value on the FPU stack; smoother target kept in a register |
| physics/bikeai/BikeAI | `0x00414370` | 782/4802 | b | KrustyBike member (candidate 4765 B, aligned 1188 of 1302; linked masked 0.951, strict 0.921): the point loops are `for (t = T0, i = 0; t <= T1; t += 0.1f)` with a leading `if (i >= aiPath.count) break;` (count test heads the loop, `t <= T1` is the back edge as retail; the former `while (1)` with a bottom `t > T1` break 589 masked / 1092 aligned, the `for` 679 / 1157); the finished bike's off-track exit is the else of `if (onTrack)` that frees the list and returns 1, which VC6 defers past the next jump as retail does (1159 -> 1181 aligned; `if (!onTrack) goto done` 1159, if/else with the goto 1162); difficulty and the uninitialised trick delay are separate locals sharing one slot (`fld [esp+0x20]`, as the former union, +7 masked); kinds 1/5 store the point count through `path = &aiPath`, so statusNode is reloaded after it and the points[1] copy cross-jumps into the single-point arm as in retail (1181 -> 1188 aligned, linked strict 0.914 -> 0.921, linked masked 0.962 -> 0.951; memset through path inert, path-> counts elsewhere inert or worse, path->points 1091..1132); ruled out: per-use `statusNode->nextGate` in the gate-distance tail as retail reloads it (1151 aligned, difficulty moves into ebp), do/while point loops (1078 aligned), gate-tail dot helper swaps (inert or worse), declaration order (inert); left: retail keeps difficulty in memory with ebp zero, holds count 1 in ebp and 40.0f in ebx in the kind 2/3 off-track path, reloads statusNode after the 3-point line's points[0] store (the candidate keeps it in edx), scales the random roam target through a stored temporary, and swaps the gate dot's x operands; roamTarget is a Vec3 copied whole; the roam offset is the function-scope `dir` (address-taken slot) |
| physics/bvh/BoundingBoxTreeBuild | `0x0042c260` | 1626/1627 | c | one SIB byte: the remap pass reads `keep[corners[k]]` as `[offset + keep]` where retail has `[keep + offset]`. `remap = 0;` at the top of the function gave retail's reload order (numCorners before remap, was 1622); no second cleared local, loop variable or test spelling moves the last byte |
| physics/bvh/BoundingBoxTreeQuery | `0x00425900` | 2450/4321 | b | aligned 1283/1300: corner distances as float locals squared through QuerySquares, corner signs through an if/return QuerySigned, one componentwise axis normalised in place with a named result, each axis test as named `dist`/`ra` (QueryDot projections) plus the z-first half-segment dot, box tests reading a named extent first; left: retail also calls DotProduct in the seventh normalisation, two fxch, c1z's slot and a permuted frame (ruled-out forms in the sample header) |
| physics/bvh/BoundingBoxTreeQuery | `0x00426be0` | 1542/2576 | b | cross products match; min/max of the projections (retail keeps p2 on the x87 stack and stores p1 twice), one operand pair of a vertex transform and the frame (0x160 vs 0x164) |
| physics/bvh/BoundingBoxTreeQuery | `0x00427c10` | 943/1101 | b | natural operator form: retail's helper call sequence; one shared `return 1` and a `found` flag give retail's ebp constant and loop exit; the entry copy of segment[1] is scheduled differently |
| physics/bvh/BoundingBoxTreeQuery | `0x004280e0` | 450/2228 | b | inline BoxOverlap copy: one constructor still expanded and the recursion tails cross-jumped differently (retail's leaf arms jump into the box branch's b-children tail; `else if` and an early `return 0` leaf layout ruled out) |
| physics/bvh/BoundingBoxTreeQuery | `0x0042a640` | 73/1471 | b | retail homes floats in the dead d0/d1 argument slots (frame 0x60 vs 0x80); cross-product operand order of the x term |
| physics/constraint/ConstraintMethodCollisionModel | `0x0043bdb0` | 2515/2619 | c | ApplyContactImpulse, frame 0xb8, slot order and size match; termB's dot (ConDotGroupedY), vA's cross and rl x nl go through the fully parenthesised ConCrossParen; left: scheduling of the LocalToWorldPoint and rl struct copies, one dword move, the `test edi` of `if (other)` and one fld/fmul order in termB's cross |
| physics/contact/ContactImpulse | `0x005004a0` | 940/1062 | b | size and frame 0x60 exact (torque blocks at function scope, `(y*y') + x*x'`, torque B and uB via parenthesised Vec3-constructor crosses); temporaries in other frame slots; torque cross loads r before n (leaf age; n aliases inert), one tail mov/push schedule |
| krusty2/core/GraphicsTest | `0x0047bd10` | 836/917 | c | DrawCircle: five x87 operand orders (first inline cross product's x, the transform's x row, the x centre sum); storing x, z, y and passing `points[i]` by value gave +18 |
| physics/helpers/SoultreeBounds | `0x004fd340` | 618/630 | c | rows _11.._13 written k = 1,3,2,4 and _14 k = 3,1,2,4; the s13 product of _11.._14 loads its operands the other way (retail m3j first) and two _44 products differ (samples/physics/helpers/SoultreeBounds.cpp) |
| physics/helpers/SoultreeMatrix | `0x004fb8c0` | 1075/1096 | c | 1 code diff: `lea ecx, [esp + N] ; push ecx` scheduled before the delta.y store where retail has it before the delta.z store. Same size, frame 0x90, calls and slot order since delta is built with the Vec3 constructor (both transposes call 0x004fefb0); the three component stores gave 262/1096 class b
| krusty2/vehicle/KrustyBike | `0x0048eea0` | 609/2952 | c | slot 102, frame 0x50 exact, aligned 740 of 753 (was 732); the crash clamp is Bike's min(max(t, 0.25), 0.75) through the inline helpers, which spills t to the dt slot as retail does; left: VC6 cross-jumps the head-turn arms differently (retail keeps the + side hold block and the - side retarget tail), `jne call ; jmp skip` vs retail `je skip ; jmp call` in the trick-chain switch, the `+0x153c = 0` else block before the shared advance |
| krusty2/vehicle/KrustyBike | `0x004919a0` | 151/230 | c | 8 code diffs: retail adds `mov edx, [edx + 0x60c] ; fsub [ecx + 0x~`; retail lacks `fsub [ecx + 0xb8]` |
| krusty2/vehicle/KrustyBike | `0x00491d10` | 548/1296 | b | every game read through g_TrackGame (retail reloads it after case 4's `*a3` store; aligned 275 -> 309); prologue, frame 0x20 and lim in ebp match (if/else flag/lim, mode 2/3 copy path breaks); the 2/3 normalise join sits after the invsqrt arm (retail after the zero arm), its query call is not cross-jumped into the shared call, and retail homes the case 0/4 call in case 4 (candidate in case 0); candidate 1288 bytes |
| krusty2/vehicle/KrustyBike | `0x00492ad0` | 192/2315 | c | 10 code diffs (frame 0x34 exact): record-interval branch `je @end ; jmp @deltas` vs retail `jne @deltas ; jmp @end`, network branch conditional jump vs retail `push 0 ; jmp @end+1`, and the register choice it drags along |
| krusty2/vehicle/KrustyBike | `0x00493660` | 2305/8558 | c | aligned 2183, 77 differing (frame 0x58 and slots exact); the lerps subtract the member read, which recomputes `c - b` and gives retail's 1-in-ebp/0-in-edi constant registers; left: `c` widened through its stack home (12 of the 13 extra bytes; the no-local form fixes it but returns the old allocation); retail stores `(len+50)*(len+50)` before the AllowWarping test; velocity y/z `fld s ; fmul` order; pose bytes in 0x492670/0x492ad0 scale by 255.0f (0x551420), and 100.0f is 0x5505ec |
| physics/motion/Motnctrl | `0x004a5e40` | 505/1090 | b | register permutation: retail file in ebx, poses and the zero constant in ebp, path in esi; the candidate swaps ebx/ebp and esi/edi |
| physics/motion/Motnctrl | `0x004a70c0` | 307/3333 | b | aligned 693/958 (was 342): two blend inlines (3 and 5 unused poses) give retail's 2/4 CharacterPose ctor calls, the playback extrapolation is an inline helper with retail's call order; left: `this` in edi vs esi, the blend loop's unused sums/extrapolation (retail calls operator-/*/*/+), the frame |
| physics/motion/Motnctrl | `0x004a7dc0` | 476/523 | b | 4 code diffs: `fld [esi + 0x20]` vs `mov [esp + N], ecx`; retail lacks `mov [esp + N], ecx`; slots differ |
| physics/shadow/D3DIMSoultreeShadow | `0x00446c30` | 739/771 | c | x87 term order of the inlined 4x4 product: one term pair in each of _11, _21, _31, _41 (retail's sum orders differ from slot 27's with the same helper) (samples/physics/shadow/D3DIMSoultreeShadowNearMisses.cpp); 739 with a `host` cast-pointer local; 748/771 with 1, 2, 9, 10, 18, 25, 26, 33 or 34 locals at the top; exact only with 5-6 locals inside the shared helper, which break the exact slot 27 |
| physics/shadow/D3DIMSoultreeShadow | `0x00446f40` | 122/1533 | b | retail's inline __asm fld/fistp rounding helper forces an ebp frame (0xe4 locals), which a `#pragma optimize("y", off)` region keeps (docs/GAME_BUILD.md#frame-pointer-units); linked with /QIfist through FistpFloatToInt (masked 0.862, 0.891 with the frame); ruled out: ProjectedShadow's range-checked `__int64` cast (0.807), a plain cast without the binary32 memcpy (0.870 but skips the argument's float rounding) |
| physics/shadow/ProjectedShadow | `0x004da7b0` | 153/777 (masked) | b | block layout, both release-and-return blocks and the clip rectangle match (841/842 B); register choice in the sprintf/QueryFlag set-up and the saved render-target fields |
| physics/shadow/ProjectedShadow | `0x004db0d0` | 211/2020 | b | frame now 0xc0 as retail: the product matrix lives in an inline helper (`ShadowMatrixProduct`), so VC6 overlays it with other temporaries; left are slot order (45 displacement bytes) and one load schedule. Earlier: 1913 B, one product buffer `t` for both modes: retail copies the GetBounds extents into three float slots before the products and VC6 propagates that copy; the frames differ (0xf4 vs 0xc0: retail has no 64-byte buffer beside m) and every slot shifts |
| physics/shadow/ProjectedShadow | `0x004db8c0` | 35/1204 | b | 51 code diffs: retail adds `push ebp ; mov ebp, esp`; `mov [esp + N], ebx` vs `mov [ebp - N], ebx`; slot order differs; inline-asm `fistp` exclusion |
| physics/shadow/ProjectedShadow | `0x004dbd30` | 282/1432 | b | per-format row loops and the three Duff's-device fills as retail; register assignment of the clip fields and the format-9 constants (retail uses byte ops on field_0x94's low byte) |
| physics/shadow/ProjectedShadow | `0x004dc2b0` | 101/403 | b | 29 code diffs: retail adds `push ebp ; mov ebp, esp`; retail lacks `push ebp`; frame 0x24 vs 0x34, slot order differs; inline-asm `fistp` exclusion |
| physics/shadow/TerrainShadow | `0x00508bc0` | 2749/3092 | b | slot 27 footprint: frame and slots match (lensScale read once into a local; TerrainShadowCross parenthesises the x term's second and both y products); 18 differing instructions: mode 1 right/up copy scheduling, push order around ProjectVertices; the inline budget needs the per-mode accumulate/finish text repeated (macros) |
| physics/shadow/TerrainShadow | `0x00509aa0` | 660/1788 | b | out of reach under the rules: retail converts clipped points with an inlined `__asm` fistp helper (`fld ; mov eax, [ptr] ; fistp dword ptr [eax]`), which forces its EBP frame, kept by a `#pragma optimize("y", off)` region (docs/GAME_BUILD.md#frame-pointer-units); linked with /QIfist through FistpFloatToInt (masked 0.718, 0.736 with the frame, 0.875 with per-use reloads instead of cached mesh/vertex/index locals; header lists the ruled-out forms); ruled out: the software nearest-even TerrainShadowFloatToInt (46 strict, 2330 B) and the range-checked `__int64` cast |
| physics/tire/Tire | `0x005135f0` | 1630/1664 | c | UpdateContactPatch: Math3D Vec3 constructor crosses and a named projection give retail's frame slots; left: the lever `lea edi`/first load scheduled after the z product, second TireDot push earlier |
| physics/tire/Tire | `0x00514550` | 2566/4258 | b | aligned 1176, frame 0xc0 matches (function-scope `rolled`); 0x53304c is stdcall D3DRMVectorRotate; the score as a statement before the n3 test gives retail's `fcom`; retail keeps four call/ctor temporaries in rolled's slot (disp32 leas, the whole 12-byte size gap; rolled is already first assigned at its single use, so this is slot order among tied 12-byte symbols, not liveness; block-scoping the frame matrix, moving rolled's declaration, copying through it or block-scoping it are inert or worse); left: owner branch loads the side pointer late (the reference forms that fix it commute the lateral cross instead), the lateral x products load b first, a few copy-store orders |
| race/CarProcedural | `0x0042fd80` | 604/2909 | b | slot 10, linked by the game: axisA at function scope gives retail's 0xdc frame (221 -> 580; the slot groups still differ in places), the hull correction through one `body` pointer (aligned 713 -> 719 of 782, candidate 2880 B); left: the steering clamp's memory local, component/scalar load order in the `back` normalisation and blend, argument-push scheduling |
| race/CarProcedural | `0x00430b10` | 299/843 | b | 45 code diffs: retail adds `mov esi, ecx`; `mov edi, ecx ; mov esi, [edi + 0x6c] ; ~` vs `mov edi, [esi + 0x6c] ; mov ebp, [esi +~`; slots differ |
| race/Krusty3DObjects | `0x0048b100` | 390/2816 | b | the field-of-view conversion keeps retail's two multiplies (0.5 then 0.01745329) through a parenthesised macro; one function-scope `direction` reused by the placement block and every mode gives retail's integer-move copy of the camera column; explicit hide returns cache 0 in ebx (retail edi, `finished` tested through cl) and still share one return where retail gives the two early ones their own epilogues |
| race/RaceSound | `0x004e4d10` | 806/2038 | c | two blocks: retail reloads the remainder for the first half's `field_0x18 = rest` (cross-jumped); the second half's looping path keeps half in ebp and the remainder in edx |
| race/RaceStatus | `0x004e5d00` | 168/519 | c | 29 code diffs: retail adds `mov ebp, [esp + N]`; retail adds `test ebp, ebp` |
| race/Recorder | `0x004e6f80` | 2100/2148 | c | case 1 `goto opened` reproduces retail's jmp into case 2's tail; left: case 2's `[0xc8]=1; Leave` suffix still cross-jumps into case 4 (retail keeps it), and `name`/`headerSize` slots swap (0x08/0x10); real extent 2148 |
| race/Recorder | `0x004e7d60` | 276/2448 | b | 99 code diffs: `jne @767 ; mov eax, [esi + 0x88] ; test~` vs `jne @761 ; mov ecx, [esi + 0x88] ; xor ~`; slot order differs |
| race/Wrecker | `0x005329e0` | 1200/1312 (inside wrecker.cpp) | a | every instruction equal; slot order only (retail keeps `push` nearest esp, then the y/x extent copies, `p`) |
| render/BackgroundImage | `0x004049d0` | 115/678 | c | block layout as retail; VC6 caches 0 in edi (`xor edi, edi`, `mov [esp + N], edi`) where retail stores immediates, which moves the region loop's registers; two counted zero stores (`surface`'s home, `copyDcNext`) with `edi` already pushed meet the cache threshold ([VC6_ZERO_REGISTER](VC6_ZERO_REGISTER.md)) |
| render/CacheTexture | `0x005102d0` | 337/569 | b | 5 differing instructions (569 bytes; the extra spill shifts the rest); both failures as one `if (result) return 0;` after the loops place the shared `return 0` after the second loop as retail does (`jle; jmp top`); VC6 keeps `result` in a frame slot and tests it again at the loop's normal exit |
| render/D3DIMSoulTree | `0x00440f30` | 751/7856 | b | DrawCurrentLod: all relocations bound and linked from the same body (Group5 bring-up, Vector3Call aliased to Vec3Call); every float-constant operation in retail's order (mode 2 half as two float locals, the scroll step added after lastScrollPosition is stored, mode 3 light position copied by value); 317 differing insns in the linked metric (was 342); frame (0x9b4 vs 0x9e8), `this` in ebx for esi, x87-held vector temporaries (retail pops 21 stack values, here 11) and register allocation left |
| render/D3DIMSoulTree | `0x00443aa0` | 802/832 | c | 11 code diffs: retail lacks `fmul [eax + 0x10] ; fld [esp + N]`; retail lacks `faddp st(1)` |
| render/GR_BitString | `0x004239c0` | 343/420 | c | `this` and `count` swap ebx/ebp (retail: this in ebp, count in ebx) and VC6 computes `32 - count` later; re-reading `data` for `src` fixes the allocation but adds a load (148/423, 7 differing instructions) (src/reconstructed/GR_BitString.cpp) |
| render/GR_BitString | `0x00423b70` | 387/442 | c | same size and block layout; `dst` and `src` swap esi/edx (retail keeps `src` in esi) and two swap-macro ORs end in the other register (src/reconstructed/GR_BitString.cpp) |
| render/Grid1 | `0x0047caa0` | 213/1728 | b | slot 3 texture stage switch; with the terrain/extra casts 63 instructions differ, mostly after the stage ladder, whose fourth compare VC6 folds (20 bytes short) |
| render/Grid1 | `0x0047d470` | 313/786 | b | `rest` before `line`; line pointer still spilled (frame 0x838 vs 0x834), first/row in ebx/edx where retail has edx/eax |
| render/Grid1 | `0x0047d780` | 228/1010 | b | 50 code diffs: `je @321 ; mov esi, [esp + N]` vs `je @315`; `mov eax, [esi]` vs `mov edi, [esp + N]`; slot order differs |
| render/GridNode | `0x00483d40` | 68/4396 | b | slot 1: ebp frame and four bare `fistp [eax]` from an `__asm` rounding helper (`__ftol` still used elsewhere), so unreachable under the no-inline-asm rule; strict bytes fell after the session-25 logic fixes (`\|\|` merge dedupe, `<=` leaf tests, NaN-safe GridMax) and shape changes, which raised the linked masked score 0.602 -> 0.812 |
| render/Griddraw | `0x0047de90` | 1069/1194 | c | 30 code diffs: retail lacks `mov esi, [esp + N]`; `mov edi, [ebp*N + N]` vs `mov edi, [esp + N]` |
| render/Griddraw | `0x0047f210` | 426/1586 | b | 29 code diffs: retail adds `xor esi, esi`; retail lacks `xor edi, edi`; slot order differs |
| render/Griddraw | `0x004815e0` | 64/1083 | b | retail keeps both axis deltas on the x87 stack across the near/far branch (`fcom`, spilled in the arms) and pushes edi after the coarse return; VC6 stores them, which shifts the frame (the 65535 clamps now branch as retail) |
| render/Griddraw | `0x00481de0` | 73/1750 | b | register allocation (retail keeps `coarse` in ebx) and slots differ; session 25 set `coarse = 1` on the size-16 `b0` path and split the depth switch out of the visible branch (linked masked 0.663 -> 0.711) |
| render/ManagedTextureGroup | `0x0050c960` | 136/3754 | c | 5 code diffs: `sub esp, 0x80` vs `sub esp, 0x78`; `je @167` vs `je A` |
| render/ManagedTextureGroup | `0x0050dad0` | 4913/5020 | b | repack with partial blits: two of the 9-entry arrays are swapped and a few overlay rows load in another order (src/reconstructed/ManagedTextureGroup.cpp) |
| render/MatrixUtil | `0x004a1a50` | 171/175 | c | 1 code diffs: `fld [ecx + 4] ; fmul [eax + 0x28]` vs `fld [eax + 0x28] ; fmul [ecx + 4]` ; operator()/operator[] accessors give no gain either |
| render/MorphBastardModifier | `0x004a33b0` | 1950/2046 | b | spill homes of the loop scalars and the two inverse temporaries; store scheduling at the end of the object's inverse; operand order of the m[3][0] products in the channel inverse |
| render/MorphBastardModifier | `0x004a3c80` | 570/3878 | b | retail extent is 3878 bytes; separate from/to/cross/axis locals per axis block take the frame from 0x1b4 to 0x1f0 (retail 0x1fc) and put `channel` in ebx; left is retail keeping the x block's `to` copy alive. Earlier: 4 code diffs: `push ebp` vs `mov ebx, [esp + N]`; `mov ecx, [esp + N]` vs `mov ecx, [ebx + 0x44]`; frame 0x1b4 vs 0x1fc |
| render/MorphBastardModifier | `0x004a4c60` | 185/1571 | c | object/channel loop registers: retail keeps the object offset in esi, reloads the index from +0x28 and keeps the channel in ebp |
| render/Overlay | `0x004b6710` | 105/365 | b | retail keeps `whole` and the byte count on the stack (6 slots), the destination in ebp and the row count in eax; VC6 keeps `whole` in edi, the byte count in ebp and the destination and row count on the stack |
| render/PCTextureMap | `0x004c69c0` | 518/2033 | c | 31 code diffs: `jne @390` vs `jne A`; `jne @120` vs `jne @116 ; lea edx, [esp + N]` |
| render/PCTextureMap | `0x004c71c0` | 333/600 | c | retail extent 600 (538 is the masked comparable count), candidate 590; 43 code diffs, all in the 8-bit colour-key block: retail builds the key in edx with ebx as the byte scratch and loads the vtable late; the ebx/ebp swap of the cached 1 and the pointer |
| render/PCTextureMap | `0x004c7b40` | 364/775 | b | rect read in retail order; the row pointers swap esi/ecx in the loop nest |
| render/ModeSurfaces | `0x004ca520` | 26/116 (candidate 124) | c | Complete native-reviewed candidate; register allocation and load scheduling differ. See DISPLAY_SURFACE_HELPERS.md. |
| render/NonLocalTextureMemory | `0x004ca5a0` | 66/486 (candidate 490) | c | Corrected full RET extent; complete native-reviewed candidate. See NONLOCAL_TEXTURE_MEMORY.md. |
| render/PartialTextureUploads | `0x004cab00` | 425/1129 (candidate 1120) | b | Complete native-reviewed standalone candidate; 425 since `expected = 0` precedes `rendered = 0` (prologue store order, 2026-11-28). See PARTIAL_TEXTURE_UPLOADS.md. Linked 0.826 (was 0.786): `int` return (single epilogue), created target assigned straight to `render` (esi shared with the mode index) and the cleanup after `if (render)` match retail to 0x4cac5c. Left: `this`/texture frame slots swapped, the first texture cached in ebx instead of the zero register, CreateTextureSurface success arm after the `ret`. Swapped arms 150, one FreeFile 397 |
| render/TextureChannelDifference | `0x004cb330` | 35/629 (candidate 620) | b | Corrected full cold-tail extent; complete native-reviewed candidate. See DISPLAY_SURFACE_HELPERS.md. |
| render/Pixtrans | `0x004cdf10` | 110/636 (candidate 628) | b | 182/203 aligned with `top = sourceRow + x * 2`; VC6 forms the lower row as `top + sourceStride` in edx where retail biases it to the alpha byte (+3) and spills it |
| render/Pixtrans | `0x004ce420` | 280/458 | b | frame 0x10 and the x loop match; VC6 loads `source` into ebp at entry (ebp pushed before the height guard) and forms the next source row in ebp where retail uses eax and copies it at the row head; first pixel's zero extension in ecx (retail edi) |
| render/Pixtrans | `0x004cee30` | 1129/1133 | b | after the keyed x loop retail reloads the source stride before the width |
| render/Pixtrans | `0x004cf2a0` | 276/1759 (candidate 1745) | b | 534/566 aligned; abs() intrinsic, out-parameter quantize and y-derived row pointers; ebp push placement, y loop pointer setup order and the rotated loop entry differ |
| render/ResourceManager | `0x004e9030` | 120/804 | b | 5 code diffs, all from retail homing `archive` in the `new` temporary's slot: `mov [esp+0x14], ebx` after the EH state reset and `mov eax, [esp+0x14]` for the success return (the 6 missing bytes) |
| render/TextService | `0x0050b080` | 530/890 | b | 30 differing instructions: w and v trade esi and a stack slot; row offsets in other registers |
| render/TextService | `0x0050b400` | 398/758 | b | 31 differing instructions: w and v trade esi and a stack slot; row offsets in other registers |
| render/TextService | `0x0050b700` | 398/758 | b | 31 differing instructions: w and v trade esi and a stack slot; row offsets in other registers |
| render/Tgafile | `0x00512990` | 418/1083 | c | 49 code diffs |
| track/SceneManager | `0x004edfe0` | 5289/5335 | b | instruction stream aligned, frame 0xcfc as retail (sound scalars local to the sound block, `automatic` local to the keyFramed block); left: the low scalar slots 4..0x20 (retail puts the random-set spill in fps's home at 8 and keeps i alone at 0x10; here the spill shares i's home at 4 and fps sits at 0x1c) and the [base + index] order of the two motionCount reads at the motions allocation |
| track/Track | `0x00517340` | 102/1533 | b | 44 code diffs: retail lacks `mov [esp + N], 0`; `add esp, 0x24` vs `add esp, 0x20`; frame 0x24 vs 0x20 |
| track/TrackOverlay | `0x00519a20` | 605/1004 | c | 31 code diffs: retail lacks `mov ebp, ecx`; retail adds `push edi ; mov edi, ecx ; xor ebx, ebx` |
| track/TrackOverlay | `0x0051bed0` | 1129/1160 | b | 3 code diffs: retail lacks `add edx, 0x5e0 ; push edx ; push ecx`; retail adds `add edx, 0x5e0`; slots differ |
| track/TrackOverlay | `0x0051c4f0` | 404/560 | b | 13 code diffs: `mov ecx, [esp + N]` vs `mov eax, [esp + N]`; retail adds `fld [esp + N] ; faddp st(2)`; slots differ |
| track/TrackOverlay | `0x0051c720` | 254/1016 | b | 10 code diffs: `mov [ebp + N], ecx ; fstp [ebx + 0x1dc]~` vs `mov [ebx + 0x1bc], ecx`; retail adds `fstp [esi] ; fild [esp + N]`; frame 0x74 vs 0x8c, slot order differs |
| ui/DlgProcs | `0x0044b200` | 962/5292 | b | references match retail since ButModem returns from its loop (three array destructor calls); left: frame 0xc64 vs 0x6c4 (the two ConnectionInfoType[5] arrays get separate slots) and retail's `edi = 1` in the MenuMulti block |
| ui/DlgProcs | `0x004507a0` | 589/1668 | c | 32 code diffs: retail computes `lea eax,[TrackGame+0x570]` in each loop test and reloads eventManager through it at the body top; VC6 here reuses the loaded pointer; a reference-returning accessor, `++i`, a reversed test, `(&em)[0]` and `field_0x50 + i` all compile the same; so do (2026-11-11, in the Group2 bring-up) inline `EventManager*&`/by-value manager, entry and count helpers in the test, the body or both, and a `while` loop |
| ui/DlgProcs | `0x004513a0` | 595/2004 | c | first loop: retail reloads EventManager for the +0x04 sprintf arg, VC6 here reuses it; `continue`, `EventManager* const&` alias, entry reference/pointer, TrackGame local, `(int)` cast and `(field_0x50 + i)->` all give 595 |
| ui/GUIManager | `0x00486170` | 284/896 | b | 52 code diffs: retail lacks `xor ebx, ebx`; `cmp ecx, ebx` vs `xor ebx, ebx`; frame 0xa4 vs 0xb0, slot order differs |
| ui/GUIManager | `0x00488120` | 46/52 | c | retail materialises `device ? owner : 0` before the zero test, VC6 threads the ternary's null arm (src/reconstructed/GUIManager.cpp; docs/GUI_POINTER_HELPERS.md lists the forms tried) |
| ui/GameUi | `0x0046a920` | 1615/16130 | b | 17 code diffs: `mov eax, 0x64` vs `mov ecx, 0x64 ; mov eax, 1 ; mov [esp +~`; `mov eax, 1` vs `mov [esp + N], eax`; frame 0x9bf4 vs 0x9c74, slot order differs |
| ui/GameUi | `0x004734c0` | 256/354 | c | retail's `opaque` is an address-exposed int with a separate result copy; two probe forms give 354/354 (a never-executed call taking `&opaque`, or a struct with the RECT) but need a redundant `else opaque = 0`, so they are recorded above the body in GameUi.cpp and not applied |
| ui/GameUi | `0x004738a0` | 76/973 | b | one `redrawFrames = redraw` after the texture block (linked 0.873, aligned 215/310; the per-arm stores gave 206/975 strict but 0.830 linked); retail keeps the width and the redraw count in memory; the caret store now writes the member (the old 440 stored through a self-initialised pointer) |
| ui/GameUi | `0x00474150` | 1018/1044 | c | Backspace: retail gives the cursor eax, VC6 here edx; retail's cursor read is an in-arm read hoisted between the test and the branch (as the 1004 form has it), but that form builds the count before loading the text. Enter's eventCode register follows the Backspace form (eax only with the 339 form). One local (1004 length / 351 cursor), no locals (339), call as condition and swapped decrements (1002) are worse; every local placement, accessor and helper form lands on one of those four |
| ui/GameUi (ListBoxButtonDown) | `0x00477e90` | 320/342 | c | explicit y-before-x reads correct the old 322-position candidate's invalid-point fault order; full extent remains 342 bytes; see [behavior proof](LIST_BOX_BUTTON_DOWN.md) |
| ui/GameUi | `0x00478570` | 139/682 | b | 32 code diffs: `lea eax, [esi + 0x1bc] ; mov [esp + N],~` vs `mov eax, [esi + 0x1bc] ; lea ebx, [esi ~`; retail adds `mov [esp + N], ebx`; slot order differs |
| ui/GameUi | `0x00478e10` | 231/329 | c | frame and head are retail's (the area is tested in place, no RECT copy); the opaque-result tail differs as in UIButton slot 28 `0x004734c0`; the same exposed-flag probe gives 318/329 (flag and format stores swapped), not applied |
| ui/GameUi | `0x0047a400` | 887/962 | c | the area bottom written from the list gives retail's store order; VC6 forms it with `lea edx, [edi + edx - 2]` (retail adds the scroll bottom's `sub eax, 2` value) and swaps ebx/edi, shifting later scratch registers |
| ui/GameUi | `0x0047b490` | 120/220 | c | the key pixel kept in the red term's variable stays in a register and the row counter spills into the key's slot as retail; VC6 ORs green and blue first where retail ORs red and green first, saves edi in the prologue (retail inside the row loop) and steps the row with one lea |
| ui/ProCircuitProcs | `0x004d8c40` | 427/886 | c | 15 code diffs: retail lacks `mov edx, [esi + 8]`; retail lacks `mov ebx, [esi + 0x14]` |
| ui/ProCircuitProcs | `0x004d8fc0` | 836/882 | c | 12 instruction diffs: retail loads the message kind into ecx before the circuit (VC6 here: circuit first, kind in eax) and stores the fee member first with other registers |
| ui/ProCircuitProcs | `0x004d9860` | 1068/1122 | c | 13 instruction diffs: the prologue and init-store differences of `0x004d8fc0` |
| ui/SelectGamePicProcs | `0x004f2340` | 934/2148 | b | retail keeps the racer total in memory and bikes/riders/names in edi/ebx/ebp, and tests `start` through the ax of the message.start store; `if (message.start)` and `!= 0` are inert |
| ui/SelectGamePicProcs | `0x004f8220` | 110/840 | b | 57 code diffs: `xor ebp, ebp` vs `xor edi, edi`; `mov [esp + N], ebp ; mov [esp + N], ebp` vs `mov [esp + N], edi ; mov [esp + N], edi`; slot order differs |

## Declaration-shift scan of class (c)

The class (c) near misses above whose files compile standalone with the
default include paths (81 functions in 78 files) were also compiled with
0..63 unrelated typedefs prepended to the file (`tools/decl_shift_scan.py`,
one full period of VC6's symbol-arena tie-break, docs/VC6_OPERAND_ORDER.md).
None changes score at any count, and of the 1356 other bound functions in
those files only BikeRace `0x00419970` (itself a partial) moves. The header
sensitivity of
TrackGame slot 1 is therefore not what keeps these functions from matching;
their differences (x87 load order, `[base+index]` order, register choice)
follow the deterministic leaf-age rule of that document and are source-form
differences.

## Measuring inside the canonical unit

A sample compiled with only the headers can differ from the same body
compiled inside its unit (`#include "../../src/reconstructed/X.cpp"` at the
top of the sample); the cause is not isolated, the differences show in tail
merging, block placement and epilogue copies. Game `0x00467b70` (406 -> 761, now exact),
Wrecker `0x005329e0` (763 -> 1200, with the unit's own vector operators
instead of copies) and PCControlInterface slot 3 `0x004bf4f0` (43 -> 76 inside
ControlInterface.cpp, now exact in PCControl.cpp) were measured that way. Every other sample that did not include its unit was
also compiled inside it (2026-10-12 scan, duplicate statics and helpers
removed): no other function's bytes changed except PCAudio `0x004bc6b0` (now
exact in PCAudio.cpp), EcoSystem `0x00457480` (its row is already measured in
the unit) and
CarProcedural slot 10 `0x0042fd80` (221 -> 211, worse); those samples keep
their header includes.

## Reproduction

For one function: compile its file with `tools/compile.py --compiler vc6`
(physics files need `--include src/krusty2`) and run
`python3 tools/frame_layout.py OBJ SYMBOL --va 0xVA --exe "$MCM2_EXE"`.
The classification masks frame displacements, relocation immediates and
branch targets (as instruction indices) in both streams; a function is
**a** when the masked streams are identical and the candidate-to-retail
slot map is a permutation (retail may merge two candidate slots into one),
**b** when the streams differ and the frame size, slot order or mapped
slots differ too, **c** otherwise. Operand swaps between two frame slots
inside one instruction pair (`fld [a]; fadd [b]` against `fld [b]; fadd
[a]`) are operand order, not slots, and stay in **c**.
