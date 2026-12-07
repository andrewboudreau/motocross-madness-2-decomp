# Nonexact behaviour proof

`tools/nonexact_proof.py` checks the behaviour proof that an accepted near miss
needs ([ROADMAP.md](ROADMAP.md), "Accepted near miss", item 4): the body's emu
case passes at fpcw 0x27f and 0x7f with at least 800 cases, every probe
address is reached, and a planted mutation is caught. It runs every case that
covers a nonexact linked body with `tools/emu_diff.py`'s machinery and writes
`work/nonexact-proof/report.{json,md}` (ignored).

```bash
export VC6_ROOT=... MCM2_EXE=... PYTHONPATH=.      # Git Bash: also MSYS_NO_PATHCONV=1
python tools/build_game.py -j 3
python tools/linked_accuracy.py --retail "$MCM2_EXE" --build work/game-build/build-XXXX --strict --out work/la
python tools/nonexact_proof.py --report work/la/report.json --build work/game-build/build-XXXX -j 4
python tools/nonexact_proof.py --only 0x00461e60 -n 100 --min-cases 100   # one row, quick
```

Without `--report` the tool scores the build itself (`linked_accuracy`'s
`score_build`, strict). The candidates are always the build's objects
(`objects/<case SOURCE>.obj`), so the proof tests what the census scored. The
exit code is 0 only when every row with a case has a proof; rows without a
case fail the run unless `--allow-missing` is given. `--mutants 0` skips the
mutation step (the rows then fail that check).

## Rows

A row is a census body with a strict score below 1.0 and a retail extent of at
least `--min-size` bytes (32, as the census). The census names one linked
symbol per retail VA; when it followed a forwarder (`via`), the scored body is
the last `via` symbol.

## Which case covers a row

A case module in `tools/emu_cases` covers a row when:

1. **entry**: its `RETAIL_VA` is the row's VA. The candidate run starts in the
   body.
2. **callee**: the row's symbol, or another name the linker put at the same
   address (the map's aliases), is in its `PREFER_OBJECT`. The candidate run
   calls the object's copy of the body and the retail run calls retail's. The
   LightManager workers (0x0049e6b0, 0x0049f1c0, 0x0049f8d0) are covered this
   way by `grid_light_vertices`.
3. **override**: `config/nonexact_proof.json` lists it for the row.

A case whose `PROBES` name the body but which calls it through a binding does
not cover it: both runs execute retail's copy there (`character_slot7` probes
RotatePose 0x004a7dc0 that way; `rotate_pose` is RotatePose's case).

The optional config file holds row overrides and case attributes:

```json
{
  "rows": {"0x004a7dc0": {"cases": [{"case": "name", "symbol": "?Body@@...", "note": "why"}],
                          "exclude": ["stale_case"], "note": "why"}},
  "cases": {"segment_triangle_query": {"attributes": {"SET_FLAG": true}, "note": "why"}}
}
```

Attributes are set on the loaded module before it runs, as
`tests/test_emu_diff.py` does for its clean configurations; the report lists
them in the row's notes.

Before running, the tool checks that the case tests the census's body:

- the case's `SOURCE` object has the row's object name (the map's object for
  the scored symbol);
- the body symbol the case runs (`SYMBOL`, or the `PREFER_OBJECT` name) sits at
  the row's linked address in the build's map. BoxCapsuleOverlap's `Vec3` and
  `CollisionVec3` names are both linked at one address, so either name is the
  body;
- the symbol is placed from the object, not resolved to a retail VA through a
  binding (that would compare retail with retail);
- the candidate's copy of the body executes in the traced runs, and a callee
  row's retail entry is reached in a retail run.

## Runs

Each case runs as `emu_diff.run_diff` runs it: `cases(random.Random(seed), n)`,
per-run seed `(seed, index)`, the case's stubs, replay settings and
`FLOAT_ULPS` tolerance, at every control word the case declares (`FPCWS`,
default 0x27f and 0x7f; extra control words are run and must agree too).
`-n 800` is passed and at least `--min-cases` (800) cases are required at 0x27f
and 0x7f. The result reproduces with
`python tools/emu_diff.py CASE -n 800 --object OBJ`.

A case that leaves out 0x27f or 0x7f is respected and recorded. The gap passes
only when neither the retail body nor any code the candidate placed from its
object has an x87 instruction: retail callees run in both runs, so only the
body and the object's own helpers can make the control word matter. The
integer-only cases (`FPCWS = (0x027f,)   # integer only`) pass that way.

Every declared `PROBES` address must be reached by at least one retail run (all
control words together). Retail runs that fault or hit the instruction limit
are reported as notes: a fault that both bodies reproduce counts as agreement
in emu_diff, and usually means the inputs were incomplete.

**Faults at another frame depth.** When both bodies fault on an input, the
registers emu_diff records at the fault still depend on the frame layout: ESP,
and EAX or EDX when they hold an address in the frame, sit lower in the body
with more locals. If the entry prologues reserve different locals (`sub esp, N`
after an optional `push ebp; mov ebp, esp`, `mov eax, N; call __chkstk`, or
`push ecx` for four bytes), such a run counts as agreement (`ff` in the table,
with a note "agrees; both fault, frame-relative registers differ by the frame
delta") only when all of these hold:

- both runs fault with the same fault;
- the call log, the written memory, the saved registers and the x87 top are
  equal;
- ESP differs by exactly the locals delta (candidate minus retail);
- EAX and EDX are equal or differ by that same delta.

Anything else stays a mismatch: a run that returns, another fault or side
effect, or a register difference that is not the frame delta. Track::PlaceNear
is the example ([FAR_MISS_TRIAGE.md](FAR_MISS_TRIAGE.md)): on the links input
`[[1],[2,2],[]]` with `fail_at=8` both bodies fault after the same calls and
writes, and ESP and EAX differ by 4, the candidate's 0x24 bytes of locals
against retail's 0x20. Only the entry body's prologue is read: when the frames
also differ elsewhere (a callee row's body, a register save), the ESP
difference is not the locals delta and the run stays a mismatch.

**Runs past the instruction limit.** When an input keeps both bodies running
past the case's instruction limit (`MAX_INSNS`, 20M by default), each stops at
another point of its loop, because the two compilations take different numbers
of instructions per iteration. Such a run counts as agreement (`lp`, with a
note) when both runs stop at the limit and the shorter call log, which must be
nonempty, is a prefix of the longer one: the same calls with the same arguments
and pointees, up to the cut-off. Registers and written memory at the cut-off
are not compared, so a difference that never reaches a call goes unseen on
that input. A body that returns where the other runs on, or calls that diverge
before the cut-off, stay a mismatch. SimulateLookAhead is the example: one
input at 0x27f (kb_look_ahead case 482) keeps both bodies looping. At 20M
instructions retail has made 48713 calls and the candidate 48753; at 200M,
488027 and 488389. Each time retail's log is a prefix of the candidate's.
DrawText4444 and DrawText1555 have two inputs (cases 112 and 512 of
overlay_draw_text_4444/_1555) that stop at the cases' 60M limit with
identical call logs. Given 600M instructions they return, with outcomes
identical to retail's (4444 case 512 and 1555 case 112, checked at 0x27f). A
larger `MAX_INSNS` in those cases would compare them in full.

`tools/emu_diff.py` itself still reports both kinds of run as differences.

## WriteListing and ReadAnimations

`eco_write_listing` covers EcoSystem::WriteListing 0x00458da0. fopen,
FilePrintf and fclose are stubs: FilePrintf notes its raw argument words and
formats `%i` and `%f` into a sink (a model after the MSVC CRT source), and
fclose notes the sink, so the listing is compared byte for byte. strncpy,
strrchr and the definitions' RadiusForParameter and HeightForParameter run
natively. The inputs have short names and names the body cuts at 0x103
characters (the last dot inside or past the cut), failed opens, 0, negative
or up to 12 objects with 16-bit coordinate extremes and parameter bytes
either side of 0x80, and g_EcoSystem's unitsPerCoordinate from the same
object or another. The row is a proof: none of the 800 cases differs at
either control word, the 5 probes are reached and the first mutant (an
inverted branch) is caught.

`scene_read_animations` covers Scene::ReadAnimations 0x004edfe0 in replay
mode. The scene's ParameterBlock is a model of the section-table lookups over
the case's sections (a failed SelectSection keeps the lines it had). sprintf,
new, LogParameter and LogMessage are modelled and noted; strtok, atoi, atof,
_stricmp and _strnicmp are modelled; strcspn, strncpy, strrchr and strstr run
natively, and ReadVector and ReadSoundSettings run as part of the body. The
constructors, Load, CarProcedural::Create, CreateFollowing, OpenArchiveFile,
ResolveSltPath and the model-node calls are replayed with the models the case
describes. 45% of the cases plant one failure. The 52 probes, all reached,
mark the failure exits, the procedural and key-framed paths, motions and
sequences, sounds and random sets. The case lists the inputs it leaves out and
the branches no single instruction marks.

ReadAnimations differs from retail. For a procedural entry whose SLT value
keeps L >= 0x100 characters (GetString keeps at most 0x104),
`sprintf(sltPath, "%s\\%s", "Res", file)` (retail 0x004ee4b3) writes
4 + L + 1 bytes into the 0x104-byte sltPath. Retail's frame holds vuePath
next (esp+0xaf4 and esp+0xbf8 after `sub esp, 0xcfc`), so CarProcedural's
Create (vtable slot 27, called at 0x004ee7f9) is handed characters 0x100 to
L - 1 of the name as the VUE file, "" for L = 0x100. The candidate's frame
holds list there (sltPath esp+0xa70, list esp+0xb74, vuePath esp+0xbf8);
list is written before it is read, and the candidate's Create is handed the
opened VUE name. With seed 1, 75 of the 800 cases differ at each control
word, each first at that Create; the probes are reached and the first mutant
is caught, so the row fails only on the difference. With the case attribute
`LONG_SLT = False` (no SLT name near 0x100 characters), which
`config/nonexact_proof.json` sets with that reason, the row passes every
check: none of the 800 cases differs at either control word. The difference
is the frame-slot order of a near miss (diagnosis R), seen only through
retail's own overflow. `tests/test_emu_diff.py` runs the case that way and
checks that the long names still differ, so it fails once the frames agree.

## Planted mutation

The mutation shows that the case can see a wrong answer from this body: its
inputs reach the mutated code, and the comparison sees the effect. It is
generic and deterministic, needs no source edit and tests the linked object's
code itself.

**Operators.** A mutant changes one instruction of the candidate's placed copy
of the body (never a relocated field), in place and at the same length:

| class | change | encoding |
|---|---|---|
| `branch2`, `branch1` | a conditional jump inverted (`je` to `jne`, `jl` to `jge`, ...) | opcode bit 0 (short `7x`, near `0F 8x`) |
| `x87` | `fadd` to `fmul`, `fsub` to `fsubr`, `fdiv` to `fdivr` (and back) | ModRM bit 3 of `D8`/`DC`/`DE` and memory `DA` with reg 0, 1, 4-7 |
| `int` | integer `add` to `sub` (and back) | `00`-`05` to `28`-`2D`; `80`/`81`/`83` reg 0 to 5 |
| `cmp` | a compare immediate's low bit flipped (`cmp eax, 5` to `cmp eax, 4`) | last immediate byte |
| `store` | a store immediate's low bit flipped (`mov [esi+4], 1` to `0`) | last immediate byte |
| `disp` | a memory operand moved one dword field (`[esi+0x20]` to `[esi+0x24]`) | 8-bit displacement, bit 2 |

Instructions that use esp (stack adjustment) and, in an ebp-framed body, ebp
are left alone, as are stores to the frame and stack-slot operands. `disp`
comes last; it is there for bodies that only move data and call helpers
(RotatePose 0x004a7dc0 has no site of the other classes).

**Sites.** The unmutated candidate runs the first `--trace-cases` (32) cases at
the case's first control word with a block hook over the body and a code hook
on each conditional jump, which records the direction from EFLAGS. Only
executed sites are eligible; a site that never runs cannot be caught and would
only measure dead code. A branch seen both taken and not taken is `branch2`
(an input-dependent decision), one seen one way is `branch1`. The plan takes
the middle site (by address) of each class in the order `branch2`, `x87`,
`int`, `cmp`, `branch1`, `store`, `disp`, then further sites round robin, up
to `--mutants` (3) attempts.

**Catching.** A mutant replays the proof's inputs in the proof's order and
stops at the first input whose outcome differs from retail under the case's
own rules (status, EAX/ST0, ESP, saved registers, call log, written memory,
`FLOAT_ULPS`). Inputs where the unmutated candidate already differs are
skipped. Retail outcomes are kept as digests from the proof runs and rerun
only to describe or tolerance-check a difference. A mutant that loops runs
into the case's instruction limit, which is a difference too.

**Limits.**

- Equivalent mutants exist. ShadowFillTriangle's span fill tests the pointer's
  alignment (`test dl, 2; je`) to write the first pixel alone; inverted, the
  pixel goes out inside a dword and the buffer is the same. The ladder then
  tries the next class (there, `add eax, edi` to `sub`, caught on the 7th
  input). A row fails the check only when every attempt is equivalent or
  invisible to the case.
- A caught mutant shows that the inputs reach one site and that its effect is
  compared. It does not measure how much of the input space the case covers;
  the probes and the 800 cases at both control words do that part.
- Sites come from the traced cases only, so code that only later inputs reach
  is not mutated.
- The x87 operators can be equivalent on special values (`2 + 2` and `2 * 2`);
  the inputs decide.

## Report

`work/nonexact-proof/report.json` holds, per nonexact row: VA, symbol, object,
retail size, strict score, and per covering case: how it covers the row, runs
and mismatches per control word, retail faults, probes declared/reached and
the unreached ones, the retail entry hits, x87 counts, the trace (runs,
executed instructions, branches seen both ways), the mutation attempts (site,
operator, caught at which input, runs) and the verdict with its reasons and
notes. A row is **proof** when one covering case passes every check and no
covering case sees a difference, **fails** otherwise, and **no case** when
nothing covers it. `work/nonexact-proof/report.md` is the same as a table with
the failures, notes and uncovered rows listed after it.
