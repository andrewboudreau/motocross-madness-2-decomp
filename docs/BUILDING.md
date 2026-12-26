# Building

Use Python 3.10+ and authentic VC6 SP3. Native Windows and x86-64 Linux/wibo
execution are verified. Linux setup installs the pinned wibo runner. Wine remains
an alternative on hosts that support 32-bit Linux executables. GNU `objdump` is
needed for disassembly tools. Clang is optional for bootstrap comparisons; a
native C++ compiler enables behavior-model tests.

Optional Python packages: `capstone` (disassembly in several tools and tests) and
`unicorn` (`pip install unicorn`, verified with 2.1.4) for the differential
emulator `tools/emu_diff.py`, which runs a retail function and a compiled
candidate on the same inputs (cases in `tools/emu_cases/`;
`python tools/emu_diff.py visibility_testbox --compile`). `tests/test_emu_diff.py`
skips its differential tests when unicorn, `VC6_ROOT` or `MCM2_EXE` is missing.
Unicorn honours x87 precision and rounding control but not unmasked x87
exceptions (it stores the integer indefinite where hardware raises #MF), so
compare only masked control words.

## Private bundle

Archive, EXE and component hashes are pinned in `config/private_bundle_expected.json`
and `config/vc6_sp3_expected.json`. Installation checks archive membership, all
1,463 payload hashes and the EXE, and rejects path traversal/symlinks. The bundle
contains an installed VC98 tree plus the target EXE, so no full installer is needed.
The bundle keeps six standard C++ headers under their 8.3 CD names (`XCEPTION`,
`ALGRITHM`, `FCTIONAL`, `STDXCEPT`, `STREAMBF`, `STRSTREM`). VC6 setup installs
them as `exception`, `algorithm`, etc., which `<typeinfo.h>` and the STL
include, so the installer (and `tools/cloud_setup.sh`, for older installs)
adds byte-identical long-name copies next to the verified files.

Windows:

```powershell
$env:PYTHONPATH = '.'
$env:MCM2_PRIVATE_ROOT = Join-Path $env:LOCALAPPDATA 'mcm2-private'
powershell -ExecutionPolicy Bypass -File tools/setup_vc6_windows.ps1 -Archive C:\private\mcm2-vc6sp3-private-inputs.zip
$env:VC6_ROOT = Join-Path $env:MCM2_PRIVATE_ROOT 'toolchains/vc6sp3'
$env:MCM2_EXE = Join-Path $env:MCM2_PRIVATE_ROOT 'work/game/mcm2.exe'
python tools/analyze.py $env:MCM2_EXE
python tools/build_class_evidence.py
python tools/analyze_msvc_artifacts.py
python tools/find_vtable_writes.py
python tools/build_function_manifest.py
python tools/build_class_dossiers.py
python tools/build_work_queue.py
python tools/vc6_gate.py --exe $env:MCM2_EXE --vc6-root $env:VC6_ROOT
```

Linux, with `MCM2_PRIVATE_BUNDLE_URL` in the setup environment:

```bash
bash tools/setup_vc6_linux.sh
make vc6-private-gate
```

For a local archive: `make private-install PRIVATE_BUNDLE=/private/inputs.zip`.
Linux defaults to `~/.cache/mcm2-private`; use `MCM2_PRIVATE_ROOT` or `--root`
to select another cache. The wrapper supplies EXE, compiler and Wine paths to
child processes. Never store signed URLs/tokens in tracked files or logs.

Readiness requires authenticated SP3 components and a real compiler process
producing nonempty i386 COFF. `--full-gate` additionally propagates byte-gate
failure. Source mismatch and environment failure are separate; no clang fallback
is allowed when VC6 acceptance fails.

## Cloud and containers

### Codex Cloud

Create an environment for this GitHub repository on `main`. Use an x86-64 Ubuntu
worker with Python 3.10+ and root/sudo package-install access. Keep the environment
private: its prepared filesystem includes the game EXE and Microsoft toolchain.

| Setting | Value |
|---|---|
| Install script | `bash tools/cloud_setup.sh --strict` |
| Start skill instructions | Run `bash tools/cloud_setup.sh --strict --no-apt`, then `python3 tools/with_private_env.py -- make status` from the repository root. |
| Direct environment variable | `MCM2_PRIVATE_BUNDLE_URL`: the private ZIP download URL |
| Network | Allow Ubuntu package repositories, PyPI, GitHub release downloads and the ZIP host during installation. |

The current [Codex Cloud interface](https://learn.chatgpt.com/docs/environments/cloud-environments)
uses **Install script** and **Start skill**. Configure the full signed URL as a
direct variable (optionally from Personal vault); the downloader must read a real
URL, not a network-secret placeholder. This value is accessible to environment
processes. The setup script does not print it or save it in its generated exports.
Review the setup results and publish the prepared environment. After changing
installed dependencies, edit and republish it for new tasks.

If your interface instead shows the [legacy setup/maintenance fields](https://learn.chatgpt.com/docs/environments/cloud-environment),
put `bash tools/cloud_setup.sh --strict` in **Setup script**,
`bash tools/cloud_setup.sh --strict --no-apt` in **Maintenance script**, and the
URL in a **Secret** named `MCM2_PRIVATE_BUNDLE_URL`. A cached startup uses installed
inputs without requiring the download secret again.

Setup installs x86-64 wibo, Clang, GNU disassembly/build tools, Capstone and a native
C++ compiler; verifies and installs the pinned private bundle; runs a real VC6
readiness compile; and generates analysis. `--strict` returns failure when a
required step fails. Logs are `work/vc6-acceptance.log` and
`work/cloud-analyze.log`; compiler details are in `work/vc6-acceptance.json`.
Readiness does not claim every reconstructed function matches. For byte checks:

```bash
python3 tools/with_private_env.py -- make vc6-gate
make static-check test
```

Setup exports do not carry into a separate task shell. Use the wrapper above,
or `source work/cloud-env.sh` in each shell before direct `make` commands. The
default cache is `~/.cache/mcm2-private`; set `MCM2_PRIVATE_ROOT` in environment
settings if a different persistent location is needed. Startup regenerates
analysis instead of trusting reports from the previously checked-out revision.

The Claude remote-session hook uses the same script in best-effort mode. Its
completion alone is not readiness; inspect the acceptance report. Linux setup
through `tools/setup_vc6_linux.sh` delegates to strict mode.

### Runner compatibility

If an older setup reports `/usr/lib/wine/wine: Exec format error`, update to
current `main` and reset the environment cache, then rerun the same setup script.
That failure occurs while launching the 32-bit Linux Wine executable, before
CL.EXE runs. Setup now uses [wibo 1.2.0](https://github.com/decompals/wibo/releases/tag/1.2.0),
an x86-64 host runner for the authentic 32-bit Windows compiler. Its download
hash is pinned in `tools/cloud_setup.sh`. Allow `github.com` and
`release-assets.githubusercontent.com` if setup networking is restricted.
`VC6_RUNNER=wine` retains the Wine route on compatible hosts; set it in environment
settings if needed. No clang fallback is used for VC6 checks.

### Docker

Docker accepts an owned installer and a mounted compiler tree:

```bash
docker compose build decomp
VC6_ROOT_HOST=/private/vc6sp3 docker compose run --rm decomp
VC6_ROOT_HOST=/private/vc6sp3 docker compose run --rm decomp make vc6-gate VC6_ROOT=/toolchains/vc6sp3
```

Its default command reads `input/MCM2PCG.exe`; override it for an extracted EXE.
Workers/caches containing private inputs must remain private.

## Existing installations and toolchain identity

`tools/import_vc6.py /path/to/VC98 --out toolchains/vc6sp3` accepts an installed
tree or archive. On Linux use `tools/init_wine_prefix.py`; inspect components
with `tools/probe_vc6.py --vc6-root ...`.

`python tools/bootstrap.py /path/to/MCM2PCG.exe` extracts game files as data and
runs analysis. Filename skeletons go to `generated/krusty2-skeletons/`, not `src/`.
Clang comparisons run only when available.

Retail Rich records include `Utc12_CPP / 8447 / 197` and `Linker600 / 8447 / 2`.
The supplied SP3 frontend is build 8472; backend and linker are build 8447.
The CL driver banner alone is insufficient. On the SP3 disc, the full backend
is `os/system/msvcep.dll` (original filename C2.DLL); `msse.dll` and `intro.dll`
are different edition variants.

[CRT object matching](compiler/CRT_ATLAS.md) corroborates toolchain family and linked
runtime. [Function matching](MATCHING.md) constrains compiler profiles;
original per-file switches are not established by a matching banner.

## Pre-push checks

`make prepush` (`PYTHONPATH=. python tools/prepush.py`) runs the pre-push
routine in order and stops at the first failure, with one PASS, FAIL or SKIP
line per step: `tools/static_check.py`, which includes the
[style ratchet](SOURCE_STYLE.md#style-lint-and-its-ratchet), the [doc ratchet](#doc-lint) and the
[function registry](#function-registry) check; the progress
check; build and link (`tools/build_game.py -j 3`, which must print
`Linked`); the strict linked census of that build (about 10 seconds) and the
registry's comparison with it; the binding audit, which must report 0 findings;
the sentinels; and the unit tests with `VC6_ROOT` and `MCM2_EXE` removed, as CI
runs them. A step that needs `VC6_ROOT` or `MCM2_EXE` is skipped when it is unset.
`--list` prints the steps, `--from STEP` resumes at one and `--verbose` streams
each step's output; a failure prints the end of the step's output and the
command that reruns it.

## Doc lint

`tools/doc_lint.py` finds references in the tracked Markdown to files and
headings that do not exist: relative links and images, with their `#anchor`
when the target is Markdown, and code spans that are repository paths (a path
under a tracked top-level folder, or a bare `<NAME>.md`). It skips fenced code,
URLs, ignored locations such as `work/` and `analysis/`, globs and
placeholders; its docstring has the rules. Paths compare with the tracked
names case-sensitively, as GitHub links do. `config/doc_lint_baseline.json`
holds the allowed count of dead paths and dead anchors per file, and
`tools/static_check.py` fails when one rises, naming the new references.

```bash
PYTHONPATH=. python tools/doc_lint.py --list      # every dead reference, with its likely new path
PYTHONPATH=. python tools/doc_lint.py --update    # lock lower counts in after a fix
```

## Pin registry

Tests pin what VC6 compiles: whole objects (section and relocation counts and a
sha256 of every nondebug byte, flag and relocation target) and nonexact
functions (size, strict score, digests). Every pinned value lives in
`tests/pins.json` under a key `group:item`: the item is the source path for an
object, `path:0xVA` for a function, `#name` for a derived variant. An entry
lists the sources it covers and the test modules that check it; each group
says how its values are computed. Tests compare with
`mcm2tool.pin_registry.check_pin(self, key, value)`, whose failure names the
key and the command that repins it.

The registry also holds the other measurements of our build that tests used to
write as literals, so a matching round repins them instead of editing tests:
near-miss scores (`score`: candidate size, strict matching positions, mismatch
offsets), a near miss's validation-object sections (`candidate_sections`), how
many cases a module checks (`case_count`), relocation sites inside our
functions (`inventory`) and a module's object section and relocation totals
(`object_totals`). Retail facts (addresses, extents, instruction text, RTTI,
vtables, the executable's hash) and exactness claims stay literal in the tests.

```bash
PYTHONPATH=. python tools/pins.py --list --for src/krusty2/SceneManager.h  # keys a change reaches
PYTHONPATH=. python tools/pins.py --check --for src/krusty2/SceneManager.cpp
PYTHONPATH=. python tools/pins.py --update --for src/krusty2/SceneManager.cpp  # key: old -> new
PYTHONPATH=. python tools/pins.py --update 'resolved:src/krusty2/Bike.cpp:*'
```

`--for` follows includes, so a header selects its includers' pins. `--check`
and `--update` need `VC6_ROOT`, and most modules also `MCM2_EXE` (a skipped
module's keys are reported MISSING with the skip reason). They run the owning
test modules, three at a time, with `MCM2_PIN_RECORD` set: `check_pin` then
records each value instead of comparing it, so one run reports every changed
key. `--update` refuses a key two modules compute differently (CONFLICT) and
one whose value differs in a copy of the tree at another root (PATH); a key
the registry lacks is added only for a module named with `--test`.

Values do not depend on the checkout path: the views name the checkout's
`__FILE__` literals by repository path and compare everything else. A worktree
can therefore repin for main, and `--update`'s second root proves it for each
value. `tools/tests_for.py` selects the tests of the pins whose covered sources
a change reaches, and for an edit of `tests/pins.json` the tests of the keys
it changes.

## Function registry

`config/functions.json` has a row per retail VA that a person decides about or
the strict linked census measures; `tools/function_registry.py` checks, updates
and imports it and writes its page, [NONEXACT.md](NONEXACT.md). A row's hand
fields are what a person decides:

- `unit`: the repository path of the unit that links the body;
- `diagnosis`: `"R"`, `"S"` or null, not yet diagnosed
  ([accepted near miss](ROADMAP.md#accepted-near-miss)), and `reason`, one line
  saying why;
- `doc`: the search record, a doc and heading relative to `docs/`, such as
  `BIKE.md#applycollisionevent`;
- `note`: a line on what differs (the first notes came from the near-miss
  index, deleted on 2026-12-07), kept until a diagnosis replaces it;
- `extent`: `{"end", "docs"}`, a retail range from the row's VA that docs
  quote, with the headings that quote it.

`measured` is what the census gives: the linked `symbol` and `object`, the
strict `score`, the retail `size` in bytes, `first_divergence` and `shape`
([below](#diagnoses-and-the-measured-shape)). The census
scores a body by aligning its normalised instructions with retail's (call and
jump targets read `X`, absolute addresses `G`); `first_divergence` is where
that alignment first leaves equal instructions: the retail byte offset from the
function start and the first instruction of each side's unequal run, `null` for
a side whose run is empty. It costs nothing beyond the census and names the
place `tools/match_one.py` shows first. A row with `measured` is a nonexact
body; a row without it only records an extent, and may start at a VA no binding
names (a unit's first byte). `census` names the build the measured fields come
from, and `lanes` gives each unit the lane (render, shell, rider or body) that
the ranking tools group and filter by. `--update` writes only `measured` and
`census`, `--import-legacy` only hand fields that are null, so neither
overwrites a person's edit.

```bash
PYTHONPATH=. python tools/function_registry.py --check            # static_check runs it
PYTHONPATH=. python tools/linked_accuracy.py --retail "$MCM2_EXE" --strict
PYTHONPATH=. python tools/function_registry.py --check-census work/linked-accuracy/report.json
PYTHONPATH=. python tools/function_registry.py --update work/linked-accuracy/report.json
PYTHONPATH=. python tools/function_registry.py --import-legacy --dry-run
PYTHONPATH=. python tools/function_registry.py --fill-r --dry-run
PYTHONPATH=. python tools/function_registry.py --page             # docs/NONEXACT.md
```

`--check` needs no private inputs. Rows must be well formed; every nonexact VA
bound by a `*.bindings.json` under `src/` or `samples/`, by a calibration
case, or by a manifest entry's `candidate_symbol_contains` (the census's ways
to bind a body; the check names the rows a manifest entry binds); every unit
present; every `doc` and extent citation a
tracked doc and one of its headings, with the anchors of
[doc lint](#doc-lint); every diagnosis what its measured shape allows (below);
every "Extent: `a..b`" a doc quotes (but REBUILD_GAPS.md) a row's extent, with
that doc's heading among its citations, since the registry is the extents'
source; and the page what `--page` writes.
`tools/linked_accuracy.py` writes `census.json` beside its report (the build,
its source revision and the settings). `--check-census` refuses a masked census
and reports a nonexact body without a row (`missing`), measured fields that
differ (`changed`), a row whose body is exact (`exact`) or no longer listed
(`absent`), and a unit that does not link the body (`unit`); prepush runs it
after its census. `--update` refreshes the measured fields, adds a row with
null hand fields for each new nonexact body and drops a row whose body became
exact (an extent stays), printing each change. `--import-legacy` fills null
hand fields from the `//! nonmatching -> DOC.md#anchor` tags in `src/` (placed
through the definition after the tag and the unit's bindings, or the census
symbol of a nonexact body the unit links) and the census objects (`unit`);
an extent is written in the registry by hand, never imported. The notes
and the lanes came from the near-miss index (deleted on 2026-12-07), which
the import reads only where a checkout still has it. It prints what it could not place
and every set field its source now contradicts; a second run changes nothing.

`tools/rank_near_misses.py` and `tools/reference_diff.py` rank the registry's
nonexact rows (`--registry`, default `config/functions.json`), and
`tools/rebuild_coverage.py` takes its near misses and the quoted extents from
it.

### Diagnoses and the measured shape

`shape` is the census's masked comparison of the body with retail's
(`shape()` in `tools/rank_near_misses.py`): its `kind`, the built and retail
instruction counts (`insns`), the differing instructions of the aligned diff
as is and with frame displacements, registers or both masked (`diffs`),
whether the body calls retail's functions in retail's order (`calls`), and the
operands that read other values than retail's (`misreads`, below).
Trailing filler (`nop`, `int3`, the `lea ecx, [ecx]` before a cut jump table)
is left out of both sides. A frame displacement is one off esp, and one off
ebp only in a body that sets up an ebp frame (`mov ebp, esp` in its first
eight instructions): elsewhere VC6 /O2 allocates ebp as one more register, and
`[ebp + 4]` is a field of what it points at, masked as a register. The kind
is `identical`, `frame-only`, `reg-only` or `frame+reg` when that mask leaves
no difference; `scheduling` when each basic block holds retail's masked
instructions in another order, its x87 instructions in retail's order (the
stack makes their order the data flow: `fld a; fld b; fsubp` is not
`fld b; fld a; fsubp`); `spill` when the body differs from retail only by the
spills of another register allocation (below); `structural` otherwise.
Blocks split at every jump target, the case labels of a switch included (the
census reads them from the jump tables), and every kind but `structural`
needs the same calls and each jump entering the same block, which the masks
alone miss because they mask jump targets.

The masks equate any two registers and any two frame slots, so they do not
tell a renaming from an exchange: `fld [esp + 0x20]; fmul [esp + 0x34]` masks
like `fld [esp + 0x34]; fmul [esp + 0x20]`. For a body whose blocks pass,
`misreads()` follows each value from the instruction that wrote it to the
operands that read it, through the copies that move it (`mov` between
registers and frame slots, `push`, `pop`, `xchg`, and `rep movsd` or
`rep stosd` of a known count into the frame), pairs each instruction with its
retail counterpart and counts the operands that read other values than the
counterpart's. Any count above zero makes the body `structural`; `misreads` is
null where the blocks differ, spills aside. An argument's slot is the
caller's, so reading another argument counts too. A constant is one value
whichever instruction wrote it (`xor eax, eax` and `mov ecx, 0` both hold 0),
and past `cmp eax, esi; je` with esi 0 eax holds 0 too; an address is no
such constant, as the two images place it apart. Where it cannot follow
a value it lets the operands match: a call ends what is known of the frame,
and a callee-saved register's entry value is unknown.

A spill is a dword move between a register and a frame slot or between two
registers, a push or pop of a callee-saved register, or a reload jump: an
unconditional `jmp L` whose only effect is to skip moves into registers up to
L (a loop entered past the reload at its top). A body is `spill` when, with
its and retail's reload jumps left out, it has retail's blocks (each entered
alike, its x87 instructions in retail's order, ending in the same jump to the
same block), every instruction of either side that pairs with none of the
other's in its block is a spill, and the paired instructions read retail's
values (`misreads` 0, counted over them). Other code that another register
allocation brings is no spill: a constant kept in a register (`cmp eax, edi`
where edi holds 0), an operand read from its frame slot rather than a register
(`imul edx, [esp + 0x34]`), `lea` where retail moves and adds, or another frame
size; such a body stays structural.

Those six kinds are the R diagnosis, so no one types an R reason. `--fill-r`
gives each row of an R shape whose diagnosis and reason are null the diagnosis
`R` and the shape's clause as its reason, such as `registers only: 6 of 121
instructions differ, none once registers are masked`, printing each row; it is
the only mode that writes a diagnosis, and never an S row or a set reason. A
reason may say more after the clause. `--check` holds every diagnosis to the
stored shape: an R row's shape is an R shape and its reason contains the
clause, an S row's shape is `structural`, and a diagnosis has a reason and a
reason a diagnosis. A build that moves a row shows at prepush:
`--check-census` names the changed measurement and the diagnosis the new shape
contradicts (`diagnosis`), `--update` repeats it, and `--check` fails until
the row is diagnosed again (for an R shape: set both fields null, run
`--fill-r`). An S reason names the structural difference in one line, with
offsets where they help; the census cannot check its words, only that the
body still differs structurally. [NONEXACT.md](NONEXACT.md) gives a row's note
in the reason column until it has a reason, and the totals of R, S and not
yet.

## Mutation search

`tools/mutation_search.py` turns one nonexact function into a
`tools/sweep_variants.py` template whose choice points are edits a developer
plausibly writes either way, and sweeps it with authentic VC6 within a variant
budget. It takes the function's unit from its `config/functions.json` row (else
the bindings that name it), parses the body with a small C++ statement and
expression parser (types from the unit, the parameters and the base object's
CodeView locals and class layouts), and finds these sites, each kind tested in
`tests/test_mutation_search.py`:

- `commute`: the operands of a commutative `+ * == != & | ^`, never a call's
  arguments, an operand with a side effect, a call against a memory read or a
  pointer sum;
- `swap`: two adjacent statements of a block with no dependency (reads,
  writes, calls); a jump, a label, an `__asm` block or an unparsed statement
  is a barrier;
- `fold` and `introduce`: a named temporary folded into its one use, or one
  introduced for a subexpression evaluated once (not out of a conditional
  operand, not as a copy into a local, not past a label);
- `loop`: a `for` as a `while` or a guarded do-while (`i = 0; if (i < n) do
  ... while (i < n)`), a `while` as a guarded do-while, `while (1)` and
  `for (;;)`; no loop with `continue`;
- `invert`: `if (a) {X} else {Y}` as `if (!a) {Y} else {X}` (a float compare
  negated as `!(a < b)`);
- `compound`, `incdec`, `nullcmp`: `x = x op y` and `x op= y`, `++i` and
  `i++` as a statement, `!p` and `p == NULL` (`== 0` for an integer);
- `declplace`: a local declared at the function top or in the block of its
  first use, there merged with its first assignment;
- `accessor`: a call of a one-line inline accessor of the unit or of a
  header it includes (`return EXPR;`, no calls or stores, not virtual) read
  in place, or a read an accessor spells (`stream->fileHandle`, a member's
  `(T*)field`) written through it; one site per accessor and direction, at
  every use or at one use alone, never evaluating an argument other than
  once. VC6 gives an inline accessor's result no turn in its scratch-register
  rotation ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md));
- `tail`: copies of the function's closing two or three statements at the
  end of other blocks (`Release(); return NULL;`) replaced by a `goto` to one
  labelled copy, and the `goto`s to a short labelled tail replaced by copies
  of it (braced in an unbraced arm). Both directions are ordinary C, and VC6
  cross-jumps equal tails, but the copy's position in the flow graph changes
  register choice (ProjectedShadow::Init, ProbeNonLocalTextureMemory).

Nothing else is generated: no dummy statement, `volatile`, cast that does
nothing, `#pragma` or dead code (AGENTS.md: a form is kept when a person
plausibly wrote it and the bytes single it out). Sites are ranked by the kinds
the row's S reason, measured shape and first divergence steer to, then by
their distance in lines from the first divergence (the base object's /Z7 line
table). The search compiles every site alone, then a greedy accumulation and
the pairs of the edits that raise the score, then random combinations of the
edits that moved the body, until the budget is spent; equal texts compile
once. Each variant is scored like the strict census: strict bytes in place,
the census score (the strict instruction similarity of
`tools/linked_accuracy.py`), aligned instructions and the shape kind, with
every other function of the object whose code changed or whose score fell.
Each variant also carries the shape's differing-instruction counts (as is,
frame slots masked, registers masked, both masked). A variant that raises
the frame-masked or the both-masked count is flagged `structure_worse` and
ranks below every sound one: its census gain comes from slot numbers or
registers lining up by chance, not from retail's form.
A result is a lead: a form taken into the source still needs objproof, the
build, the strict census and its unit doc entry. When many unrelated edits
give the same small gain, the bytes do not single any of them out.

A lead must also hold at retail's bytes, because the scores align
instruction shapes: they cannot see which value an x87 `st(n)` operand or a
renamed register holds, nor which loop a guard belongs to, so a form can
line up more instructions while doing its work in another order than
retail. `tools/variant_checks.py` checks every compiled variant at retail's
bytes, and a variant either check contradicts ranks below every sound one,
as a `structure_worse` one does. Both read the operations that identify a
value: a field by its displacement off a pointer register, a global by its
address, a call by its target or vtable slot, a constant stored into a
register or frame slot, and a frame slot (named as the base names it through
the instructions the masked alignment pairs outside the edited lines, and
as retail names it through the base's pairs). An x87 stack operand or a
register move identifies nothing. Each operation goes to the statement
whose source expects it (a field by the CodeView layouts, a call or global
by the relocation that names it; a written field as a store, a read one as
a load), else to the statement of its /Z7 line. VC6 gives a store it sinks
past later statements their line: in the same block, up to four lines on,
the statement that expects it still owns it (Track::PlaceNear's candidate
fields). Retail's counterpart is the aligned instruction, else the one
occurrence in both listings, else the same occurrence in the aligned spans.

- Order check (`swap`, `fold`, `introduce`, and a `declplace` that moves an
  initializer past other statements): for each operation of the moved
  statements and each of the statements they move past, which one runs
  first on a path from the entry (jumps and fall-throughs without the
  loops' back edges, so an arm laid out at the end of the body still runs
  before the code after its if) in the base, the variant and retail.
  Stores and calls are one class, loads another. `supported`: retail runs
  them in the variant's order; `contradicted`: in the base's; `mixed`: the
  classes disagree (LoaderThreadProc's bitfield bytes: retail loads byte
  0x1f5 first and stores 0x1f4 first); `inert`: the variant compiled them
  in the base's order; `unanchored`: no operation is found in all three
  (a register copy such as PrepareGeometry's `last = now`). Each result
  carries the retail offsets and retail's own order of the two groups.
- Shape check (`loop`, `invert`): each loop is the smallest back edge whose
  range holds most of the operations its statements own (a block that ends
  in a `break`, `return` or `goto` is laid out after the loop and does not
  count). Per loop: the guard (the jump before the preheader that skips the
  loop), the back edge (`jl back`, `jge out; jmp back`, `jne back`), what
  follows a conditional back edge (`jmp out` or falling out) and the
  counter (`dec`, `inc; cmp reg`); the constants it reads from registers
  loaded before it, and the prologue, are reported beside them without
  marking. Per if/else: which arm follows the test and whether the other
  comes right after it. A feature the edit changes to something retail
  does not have contradicts the variant. The check reports; the person
  decides.

Of the first sweep's eight gains (2026-12-07), the checks contradict
ComputeViewerDetail's `az` swap (retail loads `[ecx+0x68]` and
`[edx+0x168]` at +0x9d after the x branch's loads), LoaderThreadProc's
`loaded = 1` after the Play test (`mov ebx, 1` +0x152 before the call
+0x171), RestoreRect's three swaps, and WalkVisibilityQuadrants'
guarded do-while (`jl back` against retail's `dec; jne`) and `!visible`
(retail lays the then arm first). ProbeNonLocalTextureMemory's guarded
do-while (taken) kept a contradicted loop bottom (`jge out; jmp back`
against retail's `jl back; jmp out`) beside retail's prologue; the `for`
had the bottom without retail's registers until a later `tail` edit gave
the failed initialisation its own copy of the failure tail, which made
the `for` exact (2026-12-19,
[PCVIDEOCARD.md](PCVIDEOCARD.md#pcvideocardprobenonlocaltexturememory)).
Strict bytes in place, which alignment cannot fake,
fell in five of the six not taken and rose in both taken (66 -> 430 and
962 -> 972): a census gain with fewer strict bytes is suspect.

The `accessor` and `tail` kinds over every registry row (2026-12-19,
`--kinds accessor,tail --budget 40`): 55 of the 158 rows have a site
(BoxCapsuleOverlap's row still names the `CollisionVec3` symbol, so it ran
by its `Vec3` symbol; the parser finds no definition for ProjectPoints,
Halve1555 and GR_BitString::ShiftBitsTowardFront). None reaches exact.
The sound gains are CreateSurface's 4444 `return 0` (455 -> 505 strict,
census 0.952 -> 0.970, not retail's code:
[PCTEXTUREMAP.md](PCTEXTUREMAP.md#createsurface)), WriteTga's copied
`fclose; return 0` (census 0.820 -> 0.854 with 7 fewer strict bytes,
already in [TGAFILE.md](TGAFILE.md#writetga)), one GateCenter read in
place in UpdateAIRacingLine (census 0.9225 -> 0.924, strict unchanged)
and LightingPackOpaque in place in LightAny and LightOne (census 0.553 ->
0.569 and 0.477 -> 0.486, with fewer strict bytes); ReadDialogResource's
`buttonPart` read through GetButtonPart at one of seven uses gains strict
bytes (1614 -> 1886) at an unchanged census. None is taken: the accessor
gains are each one use of several, which the bytes do not single out.
Every other change is flagged `structure_worse` or leaves the scores as
they were.

Every kind over the 47 rows at 0.95 or more that no search had covered
(2026-12-19, `--budget 120`), then 39 of them again with `--max-sites 400
--budget 400`: one exact, BikeRace::Create's bracketed width ratio (a
`commute` of `(ratio) * 1.111f`, [BIKERACE.md](BIKERACE.md#create)). The
other gains are not taken, since any of several unrelated edits gives the
same bytes or the census does not move: a named local in
ApplyContactImpulse (2515 -> 2518) and AddArchive (120 -> 124), in
BuildShadowVertices (1781 -> 1785, as do a commuted product and two other
locals) and LoadBike (6428 -> 6459, any of five locals), and
CreateSurface's copied tail (already recorded). The parser finds no
definition for ProjectPoints. The rest are flat.

A scratch sweep that puts one product or partial sum in parentheses at a
time ([OPERAND_ORDER](compiler/OPERAND_ORDER.md#3-redundant-parentheses-around-a-product)),
over 39 rows' bodies and then the inline helpers of their units that they
call, found three improvements, each in an x87 term order. Only
CarProcedural::Tick 2840 -> 2893 is applied, where every product of its
dot product is bracketed
([CARPROCEDURAL.md](CARPROCEDURAL.md#carproceduraltick)). PrepareGeometry
802 -> 806 ([D3DIMSOULTREE.md](D3DIMSOULTREE.md#preparegeometry)) and
NeedsShadowRender 739 -> 758
([D3DIMSOULTREESHADOW.md](D3DIMSOULTREESHADOW.md#needsshadowrender)) need
one bracket on a single term, which is recorded, not applied. In the bodies,
FollowCamera::Tick's and DrawRacers' `(dx * dx)` add strict bytes but
lower the census; ApplyContactImpulse's helpers give at most 2533
([CONSTRAINTMETHODCOLLISIONMODEL.md](CONSTRAINTMETHODCOLLISIONMODEL.md#applycontactimpulse)),
HullVsModel's MatrixMultiplyInline one byte; none is taken.

Every kind over the 35 rows below 0.80 that no search had covered
(2026-12-19, `--budget 300`): one taken, RenderShadow clearing
`clipRect.right` before `left`, a swap the order check supports (0.447 ->
0.516, [PROJECTEDSHADOW.md](PROJECTEDSHADOW.md#rendershadow)). Not taken:
ShiftBitsTowardBack's swap of `src++` above the first store (0.741 ->
0.946), which folds away an instruction retail has
([BITSTRING.md](BITSTRING.md#shiftbitstowardback)), and, as the bytes do
not anchor them, Present's five introduced locals and two swaps (0.438 ->
0.449), declaration swaps in ScoreGroundPlacement and FillBikeRiderLists
(census unchanged), extra locals in ParticleManager::Render3D (0.774 ->
0.775) and RenderShadow's `v1` before `v0` (+0.003). The search finds no
symbol for BoxCapsuleOverlap (`0x00425900`) and no definition for
Halve1555 (`0x004ce420`). The other 28 are flat.

```bash
PYTHONPATH=. python tools/mutation_search.py 0x004ca5a0 --budget 48 -j 2
PYTHONPATH=. python tools/mutation_search.py 0x004ca5a0 --dry-run      # base, ranked sites, template
PYTHONPATH=. python tools/mutation_search.py 0x004ca5a0 --sites-only   # sites, without VC6's types
PYTHONPATH=. python tools/mutation_search.py 0x004ca5a0 --kinds loop,invert
PYTHONPATH=. python tools/mutation_search.py 0x004bdc00 --try SWAP12   # one edit, scored and checked
PYTHONPATH=. python tools/mutation_search.py 0x00481de0 --try LOOP109=2,INVE116
PYTHONPATH=. python tools/mutation_search.py 0x004ca5a0 --no-checks    # rank by the scores alone
PYTHONPATH=. python tools/variant_checks.py 0x004ca5a0                 # loops and if/else against retail
PYTHONPATH=. python tools/variant_checks.py 0x004ca5a0 --source FILE   # another spelling of the unit
```

`--try` takes the site names a `--dry-run` with the same `--kinds` lists
(`--sites-only` has no CodeView types, so its `introduce` sites, and the
numbers after them, can differ), writes `try.cpp`, `try.diff` and
`try.json` and prints each check's evidence. `tests/test_variant_checks.py`
checks both on synthetic listings and, with VC6_ROOT and MCM2_EXE, the
first sweep's contradicted edits above.

Output goes to `work/mutation-search/<VA>/`: the template, `results.jsonl`
(every variant's edits and scores), `report.json` (with the
`tools/sweep_variants.py` command that sweeps the same template) and the best
five as `best_<n>.cpp` and `best_<n>.diff`.

## Frame search, register webs and the shift-normalised score

Three diagnoses of the registry's near misses (ROADMAP W7). Each reads the
/Z7 objects that `tools/layout_report.py` keeps in `work/layout/objects/`
(run it first) and retail, and writes its Markdown and JSON reports under
`work/frame_search/`, `work/register_web/` and `work/shift_score/`.

```bash
PYTHONPATH=. python tools/frame_search.py [--va 0xVA ...] [--budget 4]
PYTHONPATH=. python tools/register_web.py [--va 0xVA ...] [--all-r]
PYTHONPATH=. python tools/shift_score.py [--va 0xVA ...]
```

- `frame_search.py` runs VC6's slot rule ([FRAME_LAYOUT.md](compiler/FRAME_LAYOUT.md))
  backwards: the smallest set of edits (one more or one fewer use of a
  local, a last use moved past another local's) that gives retail's slot
  order. The disassembly's reference counts are a proxy for VC6's use
  counts, so when the rule does not give the candidate's own order the tool
  first searches the smallest correction that does, and starts from there.
  Verdicts: found, none (within the budget), in-order (the mapped locals
  already sit in retail's order; the difference is a gap or the frame size)
  and model-gap (no correction reproduces the candidate's order).
- `register_web.py` aligns the two listings with registers masked and maps
  each candidate register to the retail registers in the same operand
  positions. A register whose other partners only appear in runs of one or
  two operands has point swaps: a short-lived value took another scratch
  register at that site. A longer run is a web swap: a value kept across
  instructions lives elsewhere. S_REGISTER records name the locals VC6 kept
  in a register for the whole function.
- `shift_score.py` counts the retail bytes of the aligned instructions whose
  text is equal (registers and frame offsets kept, addresses masked, the
  candidate's relocated fields masked like retail's) and, for relative
  jumps, whose target is the instruction aligned with retail's. One extra
  instruction early in a function therefore costs its own bytes, not every
  byte after it, as the strict bytes in place do. The switch tables after
  the code are left out.

Results, 2026-12-14:

| Tool | Rows | Outcome |
| --- | --- | --- |
| frame_search | the 6 frame-shaped R rows | QuadTree::Insert: one edit after a three-use calibration, the cz-before-cx form its doc already measured (worse); Halve8: in order (two gaps differ); BoxTriangleQuery: none within 4; QuerySegmentObstacles, Scene::ReadAnimations and Terrain::QueryGround: model gaps |
| register_web | the 57 R rows | 24 with every register on its own partner (their difference is order or frame), 18 point swaps only (every reg-only and frame+reg row), 15 with web swaps (11 scheduling, 4 spill rows) |
| shift_score | 160 of the 161 rows (BoxCapsuleOverlap's symbol is not in its /Z7 object) | No row is hidden by a code shift: the largest rise over the census score is +0.019 (GridVertexCache::GetVertex). The census score already aligns instructions, and it gives partial credit where the shift score gives none, so 84 rows score lower here |

None of the three changes a diagnosis: the R rows stay R (their webs are
point swaps or the scheduling they already cite) and no S row moves.

## Lever scan

`tools/lever_scan.py` carries levers that closed past rows to the open S rows
with the same first divergence. A closed case is a body that was a measured
near miss and is exact in the census given (`--census`; by default every bound
VA without a measured row). The table is generated into
`work/lever-scan/closed_cases.json`, never kept by hand, from the first-parent
history of `config/functions.json` (a measured row dropped while its body is
exact) and of the near-miss index that the registry replaced on 2026-12-07,
read from history only (a row deleted for good while its body is exact; its
"what differs" note gives the signature). A case's signature is the first
differing instruction pair, normalised (size prefixes dropped, frame
displacements `N`, branch targets `@`, addresses `G`), the shape kind or index
class and its families; its lever is what the closing commit added to the
docs about the VA (for a merge, the side commit that dropped the row), then
today's source-shape levers of [MATCHING.md](MATCHING.md), the VC6_*
rule docs and the unit docs that name it, then the closing commit's message.
The source-shape levers and the first paragraph of each rule-doc section are
also matched as rule levers, by family and quoted instructions.

Each S row of `config/functions.json` (the rows [NONEXACT.md](NONEXACT.md)
lists) is matched by its measured first divergence at four levels (as
written, registers abstracted, operand kinds, mnemonics; a key few cases share
counts more), by its families (from the instructions, the reason's category
and the shape's masked counts, rarer ones weighted up) and by the rare words
its reason shares with a case's lever. The scan writes each row's best cases
and rule levers, and the mutation_search kinds its families point at, to
`work/lever-scan/scan.json` and `work/lever-scan/scan.md`. `tests/test_lever_scan.py` checks
it on synthetic signatures, histories, diffs and docs.

```bash
PYTHONPATH=. python tools/lever_scan.py                    # every S row
PYTHONPATH=. python tools/lever_scan.py --va 0x004ca520 --top 8
PYTHONPATH=. python tools/lever_scan.py --census work/linked-accuracy/report.json --rebuild
```

## Building the game from C++

`python tools/build_game.py` compiles all C++ files under `src/` plus the
individual reviewed candidates in `config/game_build.json`, then links their
objects with VC6 SP3 and the Windows/DirectX import libraries. The configuration
also records include paths, libraries and each candidate's evidence and
nonexact status. There is no blanket inclusion of `samples/`; uncertain source
stays there until it meets canonical-source acceptance.

```powershell
python tools/build_game.py --vc6-root work/vc6sp3-disc -j 4
python tools/build_game.py --vc6-root work/vc6sp3-disc --compile-only
```

The compiler root defaults to `$VC6_ROOT`, then `work/vc6sp3-disc`. The
compiler, linker and CRT hashes must match the private-input pins. On Linux,
use the installed private environment:

```bash
python3 tools/with_private_env.py -- python3 tools/build_game.py
```

Every invocation creates a fresh output directory under `work/game-build/`.
`latest.json` points to that run through its `build_directory` field and
records source/header hashes, the compiler profile and per-source results.
The header inventory conservatively covers both `src/` and `samples/`,
including helpers used by individually admitted candidates.
Each object has an adjacent compiler log. Import-library and linker logs
are in the build directory. Failed compilation or linking returns nonzero;
an old executable cannot satisfy a subsequent build.

The default profile is `vc6_o2_mt`. A reviewed candidate may explicitly request
`/QIfist` and `/Op` through `extra_flags`; no unit does. A bring-up unit could
take `/QIfist` (and no other flag) through a `bringup_flags` entry with a
reason; the list is empty, and the last bring-up unit went on 2026-12-07
([Bring-up fistp units](#bring-up-fistp-units)). Retail's fistp sites and
their EBP frames come from the reconstructed inline-asm helper
`src/krusty2/FloatToIntFistp.h`, not a flag
([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)), and no unit keeps
`/QIfist` or a frame pragma for it ([Frame-pointer units](#frame-pointer-units)).
Every actual per-source command is recorded in the report. Other source
files retain the default flags. Objects are ordered by source basename,
then path. This is a reproducible working order, not proof that reconstructed
files recover original translation units. Ordinary import libraries supply
external DLL functions; the build never resolves game functions to retail
addresses and never forces unresolved references into an executable.

### Current state

Measured on 2026-12-07 (build
`build-6q2ln9sb`; the gates and
how to reproduce them are in [HANDOFF.md](HANDOFF.md)):

- All 193 translation units compile and link, all from `src/krusty2`.
  No sample is linked.
- The linked census (`tools/linked_accuracy.py --strict`) scores every bound
  function of the build; its counts are on the [progress page](STATUS.md#current-indicators), and the functions
  that differ are listed in [NONEXACT.md](NONEXACT.md).
- Still open ([ROADMAP.md](ROADMAP.md) W3): 71 link aliases and 358 static
  initializers (`.CRT$XCU` entries) against retail's 352
  ([the count against retail](UNITS.md#count-against-retail)).
- With a game copy to take the icon from, the build links retail's resources;
  the `.rsrc` section equals retail's apart from its address
  ([Resources](#resources)).
- A source build last ran live on 2026-12-22, beside retail
  ([Source-built run status](#source-built-run-status)).

A link proves that every symbol has a definition, not that the game behaves
like retail. Behaviour is checked per function by the emulation cases and
reviews below, and as a whole only by live runs.

### Resources

`src/krusty2/mcm2.rc` holds retail's resources: the application icon, group
32512 (`IDI_APPLICATION`, which `Main.cpp` loads for its window class), and
the version information. The icon file is not committed. When a game copy is
given (`--retail`, else `$MCM2_EXE`, else `work/game/mcm2.exe`),
`tools/build_game.py` rebuilds `mcm2.ico` from its RT_GROUP_ICON 32512 and
RT_ICON 1-4 in `<build>/resources`, compiles the script there with VC6's RC
5.00.1641 (`/l 0x409 /d NDEBUG`, VC6's headers only) and links the `.res`
after the objects; LINK converts it with CVTRES 5.00.1736. Without a game copy,
or with `--no-resources`, the game links without resources and the build says
so. The report's `resources` row holds the comparison below.

Measured on 2026-12-07 (build `build-68cu5n9h`):

- The linked `.rsrc` equals retail's in all 12,288 bytes (virtual size 0x2240,
  raw 0x3000) with the six data-entry RVAs taken relative to the section:
  directory tables (ids, language 1033, timestamps and versions 0), data
  entries (code page 0), data placement, padding and file alignment.
- As linked, 12,282 bytes are equal. The section starts at 0x68c000, a page
  before retail's 0x68d000, because the build's `.data` is 0x800 bytes shorter
  in memory (0x125ca0 against 0x1264a0), so each data RVA is 0x1000 lower.
  `SizeOfImage` differs for the same reason.
- The Rich header gains Cvtres500 build 1735, count 1, as retail's has.
- `.text`, `.rdata` and `.data` are byte-identical to the build without
  resources, and the linked census and data census are the same with and
  without them.

Each spelling was tested by compiling a variant with RC, linking its `.res`
and comparing the `.rsrc` with retail's:

- Decided by the bytes: the `ICON` statement comes before `VERSIONINFO`. CVTRES
  lays the data out in `.res` order, so version-first places the version block
  first, and 4,828 of the 12,288 bytes match. The three (R) signs and the (C)
  sign must reach RC as code page 1252 bytes; under code page 850 those four
  bytes differ (12,284 match). The script is CP-1252 and says
  `#pragma code_page(1252)`, so the machine's ANSI code page does not matter
  (it is 1252 here, so a script without the pragma matches too).
- Not decided by the bytes (12,288 either way): the `\0` terminators (RC 5.00
  ends a string with one NUL either way and stores an empty value as no
  characters), `DISCARDABLE` (memory flags stay in the `.res`),
  `IDI_APPLICATION` against `32512`, and the `LANGUAGE` statement (the build's
  `/l 0x409` gives 1033 too). The icon file name, `afxres.h` and the `_DEBUG`
  branch of `FILEFLAGS` leave nothing in the output at all.
- Strong inference: the VC6 resource editor wrote the original script. The
  version block has the editor's twelve keys in its alphabetical order, the
  empty ones included, its defaults (`FILEFLAGSMASK 0x3f`, `FILEOS 0x40004`,
  `FILETYPE 1`) and an escaped `\r\n`. The reconstruction follows the editor's
  layout. The editor's bookkeeping (a `resource.h` of `_APS_NEXT_*` values and
  the `TEXTINCLUDE` blocks) leaves no trace in the binary and is not
  reconstructed. The script name is provisional.

On Windows 11 the Program Compatibility Assistant opens a dialog for every run
of `RC.EXE` in the IDE's `Common/MSDev98/Bin` (beside `MSDEV.EXE`) and for
none of the same file elsewhere, so the build runs a copy of `RC.EXE` and
`RCDLL.DLL` from `<build>/resources/rc`.

```bash
PYTHONPATH=. python tools/build_game.py --vc6-root "$VC6_ROOT"   # prints the .rsrc comparison
PYTHONPATH=. python -m unittest discover -s tests -p test_game_resources.py
```

The test rebuilds the icon from synthetic resources without private inputs.
With `MCM2_EXE` and `VC6_ROOT` set, it compiles the script, links the `.res`
into a resource-only DLL and requires all 12,288 bytes of `.rsrc` to equal
retail's.

### Best-guess admissions

Before the game linked, near-miss bodies from `samples/` that had no
differential test were admitted with status `best-guess-unreviewed` (distinct
from `reviewed-nonexact`) to lower the unresolved count. None was a strict match
or replaced a `src/` definition. A greedy link-only search chose 13 files, which
took the count from 175 to 152; whole near-miss files that duplicated `src/`
functions needed function-level extraction instead. All of them have since been
reviewed (see [Best-guess review](#best-guess-review)).

### Best-guess review

On 2026-11-16 every `best-guess-unreviewed` candidate source was reviewed and
is now `reviewed-nonexact`; `config/game_build.json` has no best-guess entries
left. Each entry's `reason` names its cases and runs.

- **Differential.** 17 files define 35 linked near-miss bodies, each with a
  `tools/emu_cases` case (`halve8` is new: keyed and plain palettes, a NULL
  palette). The cases were re-run in the `CLEAN_CASES` sizes of
  `tests/test_emu_diff.py`, compiled with each candidate's configured flags:
  0 of 8392 runs differ, no retail fault, and every probe is reached. Functions the
  files take from an included canonical source are strict exact and need no
  case.
- **Promoted.** `DrawableCube::BuildFaceGeometry` (0x0043dc60) had been strict
  exact (1104 of 1104 bytes with its switch table) since its shape was found.
  It moved into `src/krusty2/cubedraw.cpp` with a calibration case;
  `CubeDrawNearMisses.cpp` is gone.
- **Instruction review.** `BaseQuarryEvent::PrepareGeometry` (0x004e14a0, the
  debug Atmosphere page) has no case. Decoded against retail, 506 of 529
  normalised instructions align. The rest is behaviour-neutral:
  - register choice in the page prologue: retail rereads `TrackGame+0x38`,
    and nothing stores between the two loads;
  - one independent `mov edi, eax` moved past a load after the first
    ControlInterface call;
  - jump-table entries shifted by the 2-byte prologue difference.

Not covered: integrated behaviour (callers, real assets, long play). These are
per-function checks on random and edge inputs.

| File | Case | Retail | Runs |
|---|---|---|---:|
| `Net.cpp` | `net_dispatch_messages` | 0x4aced0 | 120 |
| `NetThread.cpp` | `net_receive_messages` | 0x4af8e0 | 200 |
| `KrustyBike.cpp` | `krusty_trick_pick` | 0x48d780 | 800 |
| `BoundingBoxTree.cpp` | `segment_segment_distance` | 0x42a640 | 200 |
| `BoundingBoxTree.cpp` | `segment_triangle_query` | 0x427c10 | 600 |
| `BoundingBoxTree.cpp` | `box_capsule_overlap` | 0x425900 | 88 |
| `BoundingBoxTree.cpp` | `box_triangle_query` | 0x426be0 | 180 |
| `BoundingBoxTree.cpp` | `tree_tree_query` | 0x4280e0 | 150 |
| `BoundingBoxTree.cpp` | `box_overlap` | 0x424ab0 | 94 |
| `ConstraintMethodCollisionModel.cpp` | `constraint_contact_impulse` | 0x43bdb0 | 120 |
| `SoulTreePhysics.cpp` | `contact_solve_impulse` | 0x5004a0 | 120 |
| `GraphicsTest.cpp` | `graphics_test_draw_circle` | 0x47bd10 | 120 |
| `D3DIMSoultreeShadow.cpp` | `d3dim_shadow_slot30` | 0x446f40 | 400 |
| `D3DIMSoultreeShadow.cpp` | `d3dim_shadow_slot29` | 0x446c30 | 200 |
| `ProjectedShadow.cpp` | `projected_shadow_render` | 0x4db8c0 | 400 |
| `ProjectedShadow.cpp` | `projected_shadow_tint` | 0x4dc2b0 | 400 |
| `ProjectedShadow.cpp` | `projected_shadow_bounds` | 0x4db0d0 | 120 |
| `ProjectedShadow.cpp` | `projected_shadow_init` | 0x4da7b0 | 200 |
| `ProjectedShadow.cpp` | `projected_shadow_present` | 0x4dbd30 | 200 |
| `TerrainShadow.cpp` | `terrain_shadow_slot30` | 0x509aa0 | 400 |
| `TerrainShadow.cpp` | `terrain_shadow_slot28` | 0x5097d0 | 200 |
| `TerrainShadow.cpp` | `terrain_shadow_slot27` | 0x508bc0 | 200 |
| `VisibilityQuadTree.cpp` | `visibility_traverse` | 0x52d610 | 300 |
| `DebugOverlay.cpp` | `overlay_load_font` | 0x447a00 | 200 |
| `Griddraw.cpp` | `grid_viewer_detail` | 0x4815e0 | 200 |
| `Griddraw.cpp` | `grid_walk_visibility` | 0x481de0 | 80 |
| `Griddraw.cpp` | `grid_vertex_cache_get_vertex` | 0x47de90 | 300 |
| `Griddraw.cpp` | `grid_rebuild_block_buffers` | 0x47f210 | 120 |
| `Pixtrans.cpp` | `halve8888` | 0x4cdf10 | 60 |
| `Pixtrans.cpp` | `halve1555` | 0x4ce420 | 60 |
| `Pixtrans.cpp` | `halve8` | 0x4cee30 | 100 |
| `Pixtrans.cpp` | `dither_convert` | 0x4cf2a0 | 60 |
| `Tgafile.cpp` | `tga_write` | 0x512990 | 200 |
| `TrackOverlay.cpp` | `drop_text_setup` | 0x51af00 | 800 |
| `Track.cpp` | `track_place_near` | 0x517340 | 400 |

### Collision and contact near-miss bodies

Seven collision and contact functions had been linked from bring-up
stand-ins. These were inline-arithmetic rewrites that compiled, but their
linked bodies scored poorly against retail. The game build now links the
near-miss bodies from `samples/` instead:

- `src/krusty2/BoundingBoxTree.cpp` holds the five BVH near-miss bodies in
  retail order, next to the file statics they read (the vertex array, relative frames,
  motion matrix and axis scratch) and the never-written 0x00579668 flag. The bring-up
  copy `Group0_BvhQuery.cpp` was deleted.
- ContactSolveImpulse (0x005004a0) moved from its sample into its retail
  position in `src/krusty2/SoulTreePhysics.cpp`. ApplyContactImpulse, once a second candidate, now sits in its retail
  position in `src/krusty2/ConstraintMethodCollisionModel.cpp`.
- `Group0_ContactImpulse.cpp` and `Group3_ConstraintCollision.cpp` were
  deleted.
- The bodies call retail's out-of-line vector helpers under view-specific
  names. `link_aliases` binds each name to the exact provider at the same
  retail address:

  | Address | Provider |
  |---|---|
  | 0x0040ae30 | `Vec3DotCall` |
  | 0x00421d00 | `Vec3SubtractCall` |
  | 0x00421cb0 | `Vec3AddCall` |
  | 0x005015b0 | `Vec3ScaleCall` |
  | 0x00428090 | `Vec3ScaleLeft` |
  | 0x00428060 | `Vec3AddAssignCall` |
  | 0x00404e60 | `CollisionVec3` constructor |
  | 0x00435ec0 | `CollisionLength` |
  | 0x005299e0 | `VehVec3Equal` |
  | 0x0043c890 | `CollisionDivide` |
  | 0x0043ca20 | `CollisionRotateVector` |
  | 0x00515600 | `CrossProductCall` |
  | 0x005087b0 | `Vec3Normalize` |

  The `SoultreeObject` methods `LocalToWorldPoint`, `WorldToLocalDirection`
  and `GetPositionIn` are bound the same way. `CollisionObject.cpp` uses a
  `CollisionVec3` overload of `BoxCapsuleOverlap`, which is aliased to the
  `Vec3` definition.
- `included_sources` validation now resolves a quoted include against the
  owner's directory and then the configured include paths, as CL.EXE does.

The table gives each linked-body score (`work/s20/linked_vs_sample.py`
metric) before and after the change. The extent runs to the next map
symbol with a higher address.

| VA | Function | Stand-in | Now linked | Sample object |
|---|---|---|---|---|
| 0x00426be0 | `BoxTriangleQuery` | 0.157 | 0.960 | 0.967 |
| 0x004280e0 | `TreeTreeQueryNodes` | 0.165 | 0.902 | 0.916 |
| 0x0042a640 | `SegmentSegmentDistance` | 0.432 | 0.943 | 0.943 |
| 0x00427c10 | `SegmentTriangleQuery` | 0.697 | 0.946 | 0.946 |
| 0x00425900 | `BoxCapsuleOverlap` | 0.697 | 0.821 | 0.821 |
| 0x0043bdb0 | `ApplyContactImpulse` | 0.497 | 0.984 | 0.984 |
| 0x005004a0 | `ContactSolveImpulse` | 0.584 | 0.960 | 0.960 |

`BoxTriangleQuery` and `TreeTreeQueryNodes` score a little lower linked than
as an object. Their switch jump tables sit inside the linked extent and decode
as unmatched instructions. The link still covers every translation unit with
no unresolved symbols. The vtable audit is unchanged (extra_override 2,
ok 7315).

How the new bodies behave differently from the stand-ins (from reading the
source; not differentially tested):

- `ContactSolveImpulse` and `ApplyContactImpulse` use the same formulas and
  update order. They now call retail's out-of-line helpers instead of inline
  arithmetic, so only x87 rounding can differ.
- The `BoxTriangleQuery` stand-in could not reach the shared vertex array, so
  it tested only the triangle face axis. It over-reported overlap, which
  weakened pruning but did not change collision results, because
  `LeafPairQuery` still decided each hit. The new body runs the full 13-axis
  separating-axis test: the same hits with fewer leaf queries.
- The `TreeTreeQueryNodes` stand-in probed through `LeafNodeQuery`,
  `MoveBox` and `BoxOverlap`. `MoveBox` builds the same swept union as
  `SweptBoxOverlap`, so the stand-in was equivalent apart from rounding. The
  new body calls `SweptBoxOverlap` or the inline box-overlap test directly on
  the relative frame and motion statics.
- `SegmentTriangleQuery`, `SegmentSegmentDistance` and `BoxCapsuleOverlap`
  differ only in floating-point summation order. For example, the push dot
  product now adds z first, and the length is taken through 0x00435ec0.
  Duplicate points are still removed by exact equality, now through
  `VehVec3Equal`.

The existing native tests (`test_collision_connections`,
`test_collision_connections`, `test_collision_connections`,
`test_collision_helper_providers`) compile and check the unchanged sample and
`src/` objects. No test runs the game-linked bodies.

### Near-miss bodies replacing bring-up copies

Many bring-up files carried copies of sample near
misses. The copies were edited to reach their callees through forwarders or
private reimplementations. Each such edit changed the linked body, so the
copies scored below their samples. For every near miss in the near-miss
index of that time and every non-exact `targets.json` entry, the linked
body and the sample object were scored against retail. Where the sample was
clearly more faithful, the game now links the sample's text:

- Scene::ReadStaticModels and ReadAnimations, first linked from their
  near-miss sample, now sit in their retail positions in
  `src/krusty2/SceneManager.cpp`. Grid1's three now sit in their retail positions in
  `src/krusty2/Grid1.cpp`. The two Wrecker near misses that were
  linked the same way now sit in their
  retail positions in `src/krusty2/wrecker.cpp`, and VisualCue::Tick in
  `src/krusty2/Krusty3DObjects.cpp` (docs/UNITS.md).
- The following bring-up files were deleted:
  - `Group4_SceneRead.cpp`, `Group4_SceneBridges.cpp` and
    `Group4_SceneEmitters.cpp`
  - `Group0_BonusObjectManager.cpp` and `Group1_VisualCueTick.cpp`
  - `Group3_GridShared.cpp`
  - `Group1_WreckerContacts.cpp`
  - `Group6_KrustyBikeCtor.cpp`
  - `Group3_KrustyUIShadow.cpp`
  - `Group0_SoultreeBridge.cpp` and `Group0_SoultreeBridge.h`
  - `Group5_D3DIMForwarders.cpp`, `Group5_GridManagedTexture.cpp`,
    `Group5_LightManagerLightVertices.cpp`, `Group1_SoultreeProbe.cpp`,
    `Group1_TerrainSharedState.cpp` and `Group6_TerrainShadow.cpp`
    (2026-11-28): their views are the real `D3DIMSoultreeObject`,
    `ManagedTexture`, `LightManager`, `Terrain` and `PCCamera`, and the
    shadow forwarders are link aliases (the `link_aliases` table below).
    `Group5_ShadowBridges.cpp` kept only `ShadowFillTriangle` 0x00461e60
    and its edge set-up until 2026-12-07; both are in
    `src/krusty2/FillTriangle.cpp` now.
  - `Group3_FollowedRacer.cpp` (`SetFollowedRacer` is in `MPFollow.cpp`)
  - `Group2_UIDialogResource.cpp` (`ReadDialogResource` and `LayoutParts`
    are in `gameui.cpp`)
  - `Group2_GridVisibilityTestBox.cpp` (Griddraw calls
    `VisibilityClipper::TestBox` itself)
  - `Group1_Globals.cpp`. Its storage moved to the units that use it:
    `Grid1.cpp` (texture use tables), `Griddraw.cpp` (`g_gridBoxTests`),
    `Particles.cpp` (`g_particleCellUVs`) and `VisibilityQuadTree.cpp`
    (`g_visibilityClipper` and `g_visibilityBoxVertices`).
  - `Group2_VehicleWheel.cpp`, `Group4_VehicleShock.cpp` and
    `Group0_ContactArrays.cpp` (2026-11-28): every body in them forwarded to
    Tire.cpp, Shock.cpp, CollisionPoint.cpp, soultree.cpp or a vector call.
    Vehicle.cpp now calls the two Tire near misses (`UpdateContactPatch`
    0x005135f0, `UpdateSuspensionProbe` 0x00514550) on the real `Tire`, and
    the other views are link aliases of strict-exact providers (the
    `link_aliases` table below).
  - The eight `/QIfist` bring-up files (2026-11-28) are now candidate
    samples, because no canonical unit defines their bodies and each body
    needs the flag ([Bring-up fistp units](#bring-up-fistp-units)):
    `Group1_ParticleRender.cpp` (now in `src/krusty2/Particles.cpp`),
    `Group3_TerrainPrepareGeometry.cpp`
    (now in `src/krusty2/Terrain.cpp`),
    `Group4_GridLighting.cpp` and `Group4_GridLightColor.cpp`
    (now in LightEmitter.cpp),
    `Group4_DropTextOverlayTick.cpp` (now in TrackOverlay.cpp),
    `Group4_SceneTick.cpp` (now in SceneManager.cpp),
    `Group4_ScoreBoard.cpp` (now in Krusty3DObjects.cpp)
    and `Group4_Visibility.cpp`
    (now in VisibilityQuadTree.cpp). The function
    bytes are the same as before. Render3D reaches `Game::renderTarget`,
    `Game::bladeRenderer`, `ParticleCornerVertex` and the new
    `IDirect3DVertexBuffer7::ProcessVertices` and `ParticleScreenRect`
    (ParticleManager.h) in place of its views. PrepareGeometry casts its
    render context to `RenderTarget` for `currentCamera`.
- `Group4_EcoBridges.cpp` lost its five forwarders, then its shared
  normal-distribution pointer, which `NormalDistribution.cpp` now defines.
- The BikeRace near misses (`Create`, `CreateRacers`, `AimCamera`,
  `NextCameraTarget`, `WriteRelativePositions`) are in `bikerace.cpp`. Their
  bring-up copies and the BikeRaceNearMisses aggregate sample were removed.
- The exact `OrientationAxesFromAngles` (0x004b5d00) is now
  `src/krusty2/OrientationAxes.cpp`; the Scene readers and `KrustyBike`
  link it in place of private copies. Which unit owns it is still unsettled
  (tier 3); the file is named for the function.
- `Character::ApplyFourMotionBlendAtPhase`, the four-pose blend that `UpdateRiderPose`
  calls on the rider and the bike, is a candidate sample
  ([below](#four-pose-motion-blend)); the bring-up reimplementation was
  removed.
- The sample bodies call retail's callees under view names. `link_aliases`
  binds each view name to the provider at the same retail address. Each pair
  was checked for the following:
  - the allocation size pushed to `operator new`, for constructors;
  - the pushed argument count and by-value vector size;
  - the absence of a `this` adjustment.

  | Retail | View name | Provider |
  |---|---|---|
  | 0x00505600 | `Grid1Terrain::AcquireOwnedObject` | `Terrain::AcquireOwnedObject` |
  | 0x00404e60, 0x0040ae30, 0x00421cb0, 0x005015b0 | Wrecker and shadow vector call views | `Vec3Call`, `Vec3DotCall`, `Vec3AddCall`, `Vec3ScaleCall` |
  | 0x004a1860 | `ShadowMatrixMultiplyInto` | `MatrixMult` |

  Each alias was checked against both `*.bindings.json` files. The view's
  address must equal the provider's. That check found one bug that predates
  this work. `GatherModelTriangles` calls 0x004fc740, which sets the
  position, but the former forwarder called 0x004fc890 (then named
  `SoultreeObject::SetPositionIn`, now `TranslateIn`), which translates by the vector. So the model was never moved
  to the origin before its triangles were gathered. The masked score cannot
  see a wrong call target.

  The full list is in `config/game_build.json`. The Scene readers also
  depend on the emitter, physics object, collision point, character, motion
  and LOD-object constructors and methods.

Linked scores before and after, from the `linked_accuracy.py` masked score.
The sample column is the standalone object's score.

| VA | Function | Before | After | Sample | Unit today |
|---|---|---|---|---|---|
| 0x004ecd60 | `Scene::ReadStaticModels` | 0.940 | 1.000 | 1.000 | SceneManager.cpp |
| 0x004edfe0 | `Scene::ReadAnimations` | 0.955 | 0.998 | 0.998 | SceneManager.cpp |
| 0x00419970 | `BikeRace::CreateRacers` | 0.963 | 1.000 | 0.999 | bikerace.cpp |
| 0x0042c260 | `GatherModelTriangles` | 0.985 | 1.000 | 1.000 | BoundingBoxTreeBuild.cpp |
| 0x0048ccc0 | `BonusObjectManager::Tick` | 0.952 | 1.000 | 1.000 | Krusty3DObjects.cpp |
| 0x0048b100 | `VisualCue::Tick` | 0.932 | 0.932 | 0.932 | Krusty3DObjects.cpp |
| 0x0047caa0 | `DrawableGridNodeSharedTextures::SelectTexture` | 0.967 | 0.981 | 0.981 | Grid1.cpp |
| 0x005329e0 | `Wrecker::PushProbesOutOfBox` | 0.922 | 1.000 | 1.000 | wrecker.cpp |
| 0x00531740 | `Wrecker::SprayContactParticles` | 0.923 | 0.995 | 0.995 | wrecker.cpp |
| 0x00457ed0 | `EcoSystem::BuildCollisionObjects` | 0.888 | 0.994 | 0.994 | EcoSystem.cpp |
| 0x00459ce0 | `EcoSystem::GenerateObjects` | 0.899 | 0.918 | 0.918 | EcoSystem.cpp |
| 0x00456890 | `Vegetation::TestDistance` | 0.953 | 0.991 | 0.991 | EcoSystem.cpp |
| 0x00497e20 | `KrustyBikeCamera::Tick` | 0.938 | 0.979 | 0.979 | KrustyBikeCamera.cpp |
| 0x0048eea0 | `KrustyBike::UpdateRiderPose` | 0.958 | 0.971 | 0.971 | KrustyBike.cpp |
| 0x00493660 | `KrustyBike::InterpolateNetworkState` | 0.987 | 0.989 | 0.989 | KrustyBike.cpp |
| 0x004da7b0 | `ProjectedShadow::Init` | 0.892 | 0.992 | 0.992 | ProjectedShadow.cpp |
| 0x004db0d0 | `ProjectedShadow::ComputeBounds` | 0.924 | 0.985 | 0.985 | ProjectedShadow.cpp |

Bytes at masked score 1.000 rose from 772244 to 795446. About 2300 of the
increase is not from switched bodies:

- exact providers such as the `CollisionObject` shapes and the
  `KrustyBike` constructor (then reached through an alias; bikerace.cpp calls
  it directly now) are bound, because their names appear in the map;
- `OrientationAxesFromAngles` (274 bytes) is newly linked.

The link covers every translation unit with no unresolved symbols.

Not switched, and why:

- `D3DIMSoultreeShadow` slot 30 (0x00446f40) is now linked from its unit;
  see [Shadow slot 30 rounding](#shadow-slot-30-rounding).
- ProjectedShadow is now linked from its unit with the near misses; see
  [ProjectedShadow near-miss bodies](#projectedshadow-near-miss-bodies).
- `KrustyBikeCamera::Tick` now sits in `src/krusty2/KrustyBikeCamera.cpp`
  and passes the unit's own y axis (0x0067c3e8) to slot 46; the bring-up copy
  and the sample are gone.
- The Recorder worker (0x004e6f80): the sample scores below the linked body.
- `FollowCamera`'s constructor (0x00462ee0, 0.932 against 0.955): the
  linked body is a reviewed candidate that corrects observable behaviour,
  and it is kept. `ProbePartialTextureUploads` (0x004cab00) was listed here
  at 0.786 against 0.801; its linked body now scores 0.826.
- Owned by other work and left alone: `CarProcedural::Tick` and
  `BaseQuarryEvent::LoadEventObjects`.

None of the new bodies has been differentially tested. The switched bodies
make the same calls in the same order as the copies they replace. The
differences are:

- the vector helpers (the Wrecker dot product now sums in retail's order);
- the debug tag strings, because `__FILE__` is now the build path;
- `Vegetation::TestDistance`, which reads the shared detail band pointer
  that `EcoSystem.cpp` sets instead of recomputing it.

### Bring-up bodies at masked 1.000

Every linked body that a bring-up object provided and that scored at
least 0.99 masked was checked for a strict match and for a registration
(calibration case or any `targets.json`) at its VA. No strict-exact bring-up
body was unregistered:

- Most masked-1.000 rows (the Track, soultree, PCAudio and
  similar views) are forwarders. `linked_accuracy.py` follows them to a
  canonical provider that is already registered exact.
- `CreateRacers` (0x00419970), `GatherModelTriangles` (0x0042c260),
  `EcoSystem::WriteListing` (0x00458da0) and `ChatOverlay::Setup`
  (0x0051cf80) score 1.000 masked but only 0.964-0.996 strict. Their
  registers or frame offsets differ, so they remain near-miss work. Every
  unregistered body between 0.99 and 1.000 masked is likewise below 1 strict.
- Bring-up bodies that duplicated a strict-exact canonical body now link the
  canonical one, through `link_aliases`:

  | Retail | View name | Provider | Retired stand-in |
  |---|---|---|---|
  | 0x004b8d90 | `VehicleImpactSink::SetPosition(Vec3, float)` | `DustParticleEmitter::SetPosition` | body in `Group3_VehicleStubs.cpp` |
  | 0x004b9dc0 | `VehicleImpactSink::SetPosition(Vec3)` | `SparkParticleEmitter::SetPosition` | body in `Group3_VehicleStubs.cpp` |
  | 0x005087b0 | `Vec3Normalize(CollisionVec3*, const CollisionVec3*)` | `Vec3Normalize(const Vec3&)` (Mechanics.cpp) | body in `Group0_Math.cpp` |
  | 0x004fd660 | `SoultreeObject::LocalToWorldPoint(const Vector3&)` | `SoultreeObject::LocalToWorldPoint(const Vec3&)` (soultree.cpp) | `Group4_SoultreeBridge.cpp`, `Group4_SoultreeReal.cpp` |
  | 0x004a1410 | `TerrainMatrixIdentityInto(Matrix4*)` (TerrainShadow.cpp) | `IdentityMatrix()` (MatrixUtil.cpp, 71/71) | forwarders in `Group5_ShadowBridges.cpp`, `Group6_TerrainShadow.cpp` |
  | 0x004a1860 | `TerrainMatrixMultiplyInto(Matrix4*, Matrix4, Matrix4)` (TerrainShadow.cpp) | `MatrixMult(Matrix4, Matrix4)` (MatrixUtil.cpp, 123/123) | forwarder in `Group6_TerrainShadow.cpp` |
  | 0x00421cb0 / 0x00421d00 | `TerrainShadowSum` / `TerrainShadowDifference` (TerrainShadow.cpp) | `Vec3AddCall` / `Vec3SubtractCall` (VectorCalls.cpp, 69/69 each) | forwarders in `Group6_TerrainShadow.cpp` |
  | 0x00404e60 | `TerrainShadowVecCall::TerrainShadowVecCall(float, float, float)` (TerrainShadow.cpp) | `Vec3Call::Vec3Call` (BoundingBoxTree.cpp, 25/25) | body in `Group6_TerrainShadow.cpp` |
  | 0x00506e90 | `TerrainShadowCaster::CastSegment` (TerrainShadow.cpp) | `Terrain::CastSegment` (Terrain.cpp, 1654/1654) | forwarder in `Group6_TerrainShadow.cpp` |
  | 0x0040ae30, 0x00515600, 0x0042a510, 0x0042a580 | `TireDot`, `TireCross`, `TireTransformPoint`, `TireTransformDirection` (Tire.cpp) | `Vec3DotCall`, `CrossProductCall`, `Vec3TransformPoint`, `TransformPointPtr` | forwarders in `Group2_VehicleWheel.cpp` |
  | 0x004fd5c0 | `TireNode::LocalToWorldDirection` (Tire.h; result-pointer spelling) | `SoultreeObject::LocalToWorldDirection` (soultree.cpp) | forwarder in `Group2_VehicleWheel.cpp` (Tire.cpp calls the node's other members on SoultreeObject directly) |
  | 0x00512f10, 0x005143d0, 0x00513c70, 0x00513f90, 0x00514170 | `VehicleWheel` constructor, `UpdateRoll`, `UpdateShock`, `UpdateDriveShare`, `ApplyDrive` (Vehicle.h) | the `Tire` members (Tire.cpp) | forwarders in `Group2_VehicleWheel.cpp` |
  | 0x004fc630, 0x004fc660, 0x004fc9a0, 0x004fca30, 0x004fceb0 | `ShockNode` members (Suspension.h) | `SoultreeObject::SetPosition` (both overloads), `GetPositionIn`, `SetLocalMatrix`, `Rotate` | forwarders in `Group4_VehicleShock.cpp` |
  | 0x0040ae30, 0x005015b0, 0x00421cb0, 0x00435ec0 | `ShockDotCall`, `ShockScaleCall`, `ShockAddCall`, `ShockLength` (Shock.cpp) | `Vec3DotCall`, `Vec3ScaleCall`, `Vec3AddCall`, `CollisionLength` | forwarders in `Group4_VehicleShock.cpp` |
  | 0x0043ad80, 0x0043aa30, 0x0043a570 | `SoultreeRefreshContacts`/`VehContactsA`, `SoultreeMergeContacts`/`VehContactsB`, `VehAddContact` (contact-array views) | `SoultreeRefreshContacts`, `SoultreeMergeContacts`, `AddExistingCollisionPoint` (CollisionPoint.cpp) | forwarders in `Group0_ContactArrays.cpp` |

  (wrecker.cpp now calls `ParticleManager::AddParticle` 0x004baa50 itself,
  so its `WreckerParticleManagerView` alias is gone.) The two
  `VehicleImpactSink` stand-ins' bytes equalled the provider's apart from
  relocations, and the linker already folded each pair (`/OPT:ICF`). The `Vec3Normalize` stand-in was a
  paraphrase; its provider is strict exact at 0x005087b0 and takes the same cdecl dwords
  (hidden result pointer first, returned in eax), and `tools/emu_cases/collision_vec3_normalize.py`
  agrees with retail in 800 runs. The `Vector3` `LocalToWorldPoint` stand-in forwarded to the
  strict-exact `Vec3` body (168/168) and copied the result back; both are thiscall with a hidden
  result pointer and one reference to a 12-byte vector. The argument dwords and
  the `ret` count agree, and neither side adjusts `this`. Every linked score
  is unchanged. The 2026-11-28 shadow rows are the same shape: each view
  forwarded to (or, for the constructor, restated) its strict-exact provider,
  with the same cdecl or thiscall argument dwords, hidden result pointer
  returned in eax and `ret` count. The sample's views stay so its near misses
  keep their bytes. An alias binds a call to the code at one retail address. It
  does not prove that the receivers have the same class: the `Vec3` setter
  receiver is still unresolved
  ([particle emitters](PARTICLES.md#excluded-mixed-receiver)).
- The other bring-up bodies that match a registered exact body (masked) are
  left in place:
  - the compiler-generated `??_GInfoType` (0x0044d720);
  - stubs of 13 bytes or fewer, where a shared address alone does not prove
    identity: 0x00464e90, 0x00478fe0, 0x004624d0, 0x004de270, 0x004500d0,
    0x00499ae0 and 0x00523c80;
  - bodies in files covered by other work:
    - `TextureCache.cpp` (`ContainerList::Reserve`; its histories
      are `PeakHold` since 2026-11-28 and call PeakHold.cpp directly);
    - the `Vec3` call views of `src/krusty2/BikeAI.cpp` (linked to the
      Math3D definitions through aliases).

### Low-scoring linked bodies audited against retail

Each body was checked against the full retail extent. The scores are linked
masked scores from `linked_accuracy.py`, before and after.

| VA | Function | Provider | Before | After | Built/retail insns |
|---|---|---|---|---|---|
| 0x00481de0 | `DrawableGridNode::WalkVisibilityQuadrants` | Griddraw | 0.725 | 0.733 | 499/500 |
| 0x004a9e80 | `TrackGameViewOwner::SetFollowedRacer` | FollowRacer | 0.735 | 0.987 | 78/78 |
| 0x004d0d40 | `Convert555To8Fast` | Group0_Pixtrans | 0.369 | 0.418 | 51/83 |
| 0x0043dc60 | `DrawableCube::BuildFaceGeometry` | CubeDrawNearMisses | 0.622 | 0.622 | 240/252 |
| 0x004f3720 | `MultiPlayerDlg::AddChatLine` | SelectGamePicProcs | 0.804 | 1.000 | 114/114 |

- **Behaviour fix, WalkVisibilityQuadrants.** After the four quadrant calls
  the count test compared `depth + 1 == 8`. Retail reloads `esi` from the
  halved `size` slot at 0x4820fe and tests `cmp esi, 8` at 0x482370, so the
  condition is `size == 8 || size == 16`. Child blocks are walked with size
  16 at depth 0, so the old test skipped the first subdivision, the halved
  size 8. There, an empty count did not clear the mask, and a new count did
  not set `changed`.
- **SetFollowedRacer.** The race view at +0x34 is reread at every use, as retail
  does, and the best run is compared through locals. Only the known
  `fstp` scheduling difference is left. The body is in src/krusty2/MPFollow.cpp; the forms tried are listed in docs/FOLLOWRACER.md.
- **Convert555To8Fast.** No behaviour difference was found. The source reads
  two pixels per dword, as retail does. ReadBits and TransformPoints, audited
  here at 0.505 and 0.336, are now strict exact as inline assembly
  ([INLINE_ASM.md](compiler/INLINE_ASM.md)).
- **BuildFaceGeometry.** Every switch case, call, string and format was
  checked; they agree with retail. It has since become strict exact and moved
  into cubedraw.cpp.
- **AddChatLine** is now strict exact in `src/krusty2/SelectGamePicProcs.cpp`:
  the name lookup is its own early return ahead of the system/player split,
  which gives VC6 retail's flow graph before jump threading.
- **Halve555/Halve565** (0.715/0.709) were not changed. An earlier audit
  found no behaviour difference; the gap is the packed path.

### ProjectedShadow near-miss bodies

A bring-up file used to provide ComputeBounds, RenderShadow,
Present and TintCasterVertices. It rounded with `X87FloatToInt` and called
helpers that the game build already provides, because the sample could not
link or round like retail:

- The sample calls declared-only views (`ShadowMatrixMultiplyInto`,
  `ShadowVec3Call`, `ShadowTexture`, `ShadowCameraProxy`,
  `ShadowRenderTarget::SetOwner`) that had no definitions in the game build.
- Retail rounds with inline asm (`fstp [t]; fld [t]; mov eax, out;
  fistp dword ptr [eax]` in an ebp frame). Without `/QIfist`, a cast goes
  through `__ftol` and truncates.

The near-miss bodies were a reviewed candidate sample that included the
canonical unit; they now sit in retail order in
`src/krusty2/ProjectedShadow.cpp`, which the game build compiles
itself, and the bring-up file was deleted. The unit also provides
`ProjectedShadow::Init` (0x004da7b0), which KrustyUI's garage and
QuarryStuntEvent call.

The bodies now round with the inline-asm helper `FloatToIntFistp`
([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)) and the sample no longer
takes `/QIfist`. The former stand-in, recorded here: `ProjectedShadowFloatToInt`
copied its argument through `memcpy`. That makes
VC6 store and reload it as binary32, as retail's helper does. It then casts to
`__int64`, which `/QIfist` compiles as a 64-bit `fistp` under the current
rounding mode. Any result outside `int` becomes `0x80000000`, which is the
32-bit store's integer indefinite. Exception flags are not reproduced.
Without `/QIfist` (calibration and the physics runner, which score shape
only), the cast truncates through `__ftol`.

`link_aliases` binds each view to the exact provider at the same retail
address:

| Address | View | Provider |
|---|---|---|
| 0x004a1860 | `ShadowMatrixMultiplyInto` | `MatrixMult` |
| 0x00404e60 | `ShadowVec3Call` constructor | `Vec3Call` constructor |

Linked-body scores (`tools/linked_accuracy.py`, masked):

| VA | Function | Bring-up | Now linked |
|---|---|---|---|
| 0x004db0d0 | `ComputeBounds` | 0.924 | 0.985 |
| 0x004db8c0 | `RenderShadow` | 0.545 | 0.738 |
| 0x004dbd30 | `Present` | 0.837 | 0.837 |
| 0x004dc2b0 | `TintCasterVertices` | 0.511 | 0.759 |

RenderShadow and TintCasterVertices are capped mainly by retail's ebp frame,
which comes from the inline asm and changes register allocation. The
[frame pragma](#frame-pointer-units) gives TintCasterVertices the frame (0.774); it lowers
RenderShadow (0.733), which stays frameless. Present
differs in how retail loads the 16-bit colour key and shadow pixel, and in
the byte operations it uses to derive the format-9 nibbles. The canonical
exact functions are unchanged, and the bytes at score 1.000 are unchanged
(772631).

Behaviour was checked against the retail disassembly and differentially
([below](#bring-up-fistp-units)). The checks covered GetPart argument order, the transform choice
(mode 3 uses 0x004a1b00), the area cull at `<= 0`, the `1 < p < size - 1`
bounds, the clip min/max, minDepth, and the ReleaseParts guard on
`+0x27c != -1`. In TintCasterVertices they covered the inclusive size bounds
and the signed height compared with the zero-extended key. In Present they
covered the format-9 sums and outputs, the row tail and the clear loops. No
behaviour bug was found. The rounding now follows the control word, whereas
`X87FloatToInt` and the sample's old helper both assumed round-to-nearest-even.

### Shadow slot 30 rounding

`D3DIMSoultreeShadow` slot 30 (0x00446f40) and `TerrainShadow` slot 30
(0x00509aa0) round the six clipped corner coordinates with retail's inline
fistp helper (`fstp [t]; fld [t]; mov eax, out; fistp dword ptr [eax]` at
0x00447301 and 0x00509eef). Both round with `FloatToIntFistp` in their units
(D3DIMSoultreeShadow.cpp and TerrainShadow.cpp). Before that inline-asm helper
([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)), both were
`candidate_sources` samples compiled with `/QIfist` that called the stand-in
`FistpFloatToInt`. That stand-in stored and reloaded the argument as binary32
through `memcpy`, then cast; `/QIfist` made the cast a `fistp qword` under the
current rounding mode. The 64-bit store equals retail's 32-bit store for every
result inside `int`. ClipPolygon leaves every corner inside the clip
rectangle, so the values stay in range.

The sample replaced a bring-up copy of slots 29 and 30. Before linking, two
sample bugs were fixed:

- `(int)(v - 0.5f)` truncated through `__ftol`, so a corner with a fraction
  below one half landed one pixel low where retail's `fistp` gives `floor(v)`.
- The outcode array was a one-entry placeholder. Retail's 0x0057efd8 array is
  indexed up to the 3000-vertex limit and runs to the vertex array at
  0x00581eb8 (0x2ee4 bytes). It is now `int[3000]`; the extent is inferred
  from the neighbouring symbol, since nothing else in retail references it.

TerrainShadow's old `TerrainShadowFloatToInt` corrected the `__ftol`
truncation to round-to-nearest-even in software. That equals retail in the
default rounding mode, so its behaviour does not change; the shape does
(683 instructions against retail's 518, now 491).

| VA | Function | Before | Now linked |
|---|---|---|---|
| 0x00446c30 | `D3DIMSoultreeShadow` slot 29 | 0.945 | 0.958 (sum-order fix, coverage sweep) |
| 0x00446f40 | `D3DIMSoultreeShadow` slot 30 | 0.571 | 0.862 |
| 0x00509aa0 | `TerrainShadow` slot 30 | 0.595 | 0.718 |

Ruled out for the helper (D3DIM slot 30, masked, `/QIfist`): the
range-checked `__int64` cast of `ProjectedShadowFloatToInt` (0.807), and a
plain cast without the `memcpy` (0.870, but it skips the binary32 rounding of
the argument). Behaviour was checked against the retail disassembly and
differentially ([below](#bring-up-fistp-units)): the clip rectangle set order, colour, outcode senses,
mode 3 transform 0x004a1b00, the cull at `<= 0`, the minDepth test, the
ShadowFillTriangle arguments, vertex store order, the 3000 limit and the loop
bounds.

### Inline fistp rounding samples

Two more bring-up bodies that rounded with `X87FloatToInt` moved into
`/QIfist` candidate samples that call `FistpFloatToInt`, as in
[Shadow slot 30 rounding](#shadow-slot-30-rounding):

| VA | Function | Unit today | Before | Then linked |
|---|---|---|---|---|
| 0x0048d780 | `KrustyBike::PickTrick` (AI trick pick) | `src/krusty2/KrustyBike.cpp` | 0.474 | 0.773 |
| 0x0051af00 | `DropTextOverlay::Setup` | `src/krusty2/TrackOverlay.cpp` | 0.501 | 0.632 |

The bodies came from two bring-up files. `DropTextOverlay::Tick` (0x0051b070)
stayed a bring-up body at first, because `dropSeconds` near zero could push its
drop outside `int`, where the 64-bit store would differ from retail's. It
rounded through the range-checked helper ([below](#bring-up-fistp-units)) and
is in `src/krusty2/TrackOverlay.cpp` today
([Frame-pointer units](#frame-pointer-units)).

Both were checked against the retail disassembly. The trick pick keeps the
row search (`t > minTime`), the group switch and second-group fallback, the
aiKind byte, the `slack < 0.1` failure and the tables at
0x0056cc60..0x0056d060. Its index lies in [-0.5, 15.5). Named `pick` and
`hold` locals keep retail's product order (rand times 1/32768 first). As one
expression, VC6 folds 1/32768 * 0.8 into a single constant, so the old body's
hold time could differ from retail's in its last bit; that was the only
behaviour difference found. Setup's offsets, scale constants, LOGFONT bytes,
face and weight choice and failure path agree; reading
`LpGame->ui->gui` at each use follows retail's reload. The differential
run then found Setup's text position one pixel off under 24-bit precision
(VC6 reassociated `targetWidth * (1/640) * x`); explicit parentheses fixed it
([below](#bring-up-fistp-units)).

Ruled out (masked): `rand() / 32768.0f` and an inline `Random01` helper
compile like the single expression (0.757); a `gui` local in Setup scores
0.613. Retail's ebp frame, its shared failure epilogue and the inline
helper's pointer spill come from the inline asm. The
[frame pragma](#frame-pointer-units) now supplies the frame (Setup 0.853, the
trick pick 0.804); the epilogue and the spill remain.

### Bring-up fistp units

Superseded on 2026-11-28/29: every unit below now rounds with the inline-asm
helper `FloatToIntFistp` ([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)),
and `/QIfist` is gone from their `config/game_build.json` entries.
LightVertices (0x0049e4a0) was the last; it is now strict exact.
The `/QIfist` stand-ins `FistpFloatToInt` and `FistpFloatToIntChecked` had no
caller left and were deleted; `X87FloatToInt` has no game-build caller.
The text and table below record the `/QIfist` stage.

The bodies below were bring-up units compiled with `/QIfist` through
`bringup_flags` in `config/game_build.json`. On 2026-11-28 they moved to
`/QIfist` candidate samples (`candidate_sources`, status reviewed-nonexact,
the reason citing each emu case); none of the canonical units defines them.
Each sample compiles to the same function bytes as its former bring-up
object, and its emu case differs in as many runs as before. `bringup_flags`
remains for `src/bringup/*.cpp` files: each entry names one existing file,
gives `/QIfist`, and has a reason; `tools/build_game.py` rejects anything
else. The list is empty. The bring-up rounding header `X87FloatToInt.h` had no
caller left and was deleted with its FISTP oracle test on 2026-12-07.

`/QIfist` applies to a whole translation unit, so each flagged unit was
compiled without the flag and its `__ftol` calls were listed. In the flagged
files, every `__ftol` call comes from a fistp site. Retail-truncating casts
were moved out, not converted:

- The `LightManager` workers' light colours (`(int)(colour * 255)`, retail
  `__ftol` at 0x0049e7b1 and the other worker sites) live in
  `LightingColorByte`, an out-of-line helper next to the workers in
  `src/krusty2/LightEmitter.cpp` (both came from samples).
  They were already called out of line before the split.
- `Character::ApplyFourMotionBlendAtPhase` left the KrustyBike bring-up (it is now a
  near miss in `src/krusty2/Motnctrl.cpp`, described under [Four-pose motion blend](#four-pose-motion-blend)).
  The 15 and 3 `__ftol` truncations of 0x00492ad0 and 0x00493660, which retail also
  makes, are now in `src/krusty2/KrustyBike.cpp`, compiled without the flag.

`/QIfist` stores 64 bits, so a site is safe when its value stays inside `int`
or when only its low bits are kept. `FistpFloatToIntChecked` casts to
`__int64` and stores 0x80000000 (the 32-bit integer indefinite) outside
`int`. It is used where no range argument holds. The range arguments
(inference from the data flow) are written in each file's header comment.

| VA | Function | File | Helper and range | Before | Now linked |
|---|---|---|---|---|---|
| 0x0048d1e0 | `BonusObjectManager::ShowValue` | `src/krusty2/Krusty3DObjects.cpp` (was a sample) | plain; small scores | 0.485 | 0.681 |
| 0x0049e4a0 | `LightManager::LightVertices` | `src/krusty2/LightEmitter.cpp` (was a sample) | plain; colour bytes times facing values | 0.458 | 0.745 |
| 0x0049e6b0 | `LightAny` worker | same | same | 0.209 | 0.774 |
| 0x0049f1c0 | `LightOne` worker | same | same | 0.168 | 0.705 |
| 0x0049f8d0 | `LightAmbientPlusOne` worker | same | same | 0.206 | 0.714 |
| 0x004a9050 | `Character::ApplyFourMotionBlendAtPhase` | `src/krusty2/Motnctrl.cpp` (was a sample) | plain; frame index | 0.103 | 0.727 |
| 0x004bac60 | `ParticleManager::Render3D` | `src/krusty2/Particles.cpp` (was a sample) | plain; only the low byte is kept | 0.608 | 0.675 |
| 0x004eab00 | `Scene::Tick` | `src/krusty2/SceneManager.cpp` (was a sample) | plain; [-0.5, count - 0.5) | 0.637 | 0.686 |
| 0x00507610 | `Terrain::PrepareGeometry` | `src/krusty2/Terrain.cpp` (was a sample) | plain; focal length in pixels | 0.781 | 0.929 |
| 0x0051b070 | `DropTextOverlay::Tick` | `src/krusty2/TrackOverlay.cpp` (was a sample) | checked; `dropSeconds` may be near zero | 0.315 | 0.607 |
| 0x0052f570 | `VisibilityClipper::TestBox` | `src/krusty2/VisibilityQuadTree.cpp` (was a sample) | checked; a corner near the eye plane | 0.485 | 0.689 |

Scores are masked linked-body scores with `/QIfist` alone; the
[Frame-pointer units](#frame-pointer-units) table gives them with the frame
pragma.
Bound functions come from
`tools/linked_accuracy.py`. The unbound workers, Render3D, PrepareGeometry
and DropTextOverlay::Tick were scored the same way against their retail VAs.

The 0x004a9050 gain is mostly from writing the motion sampling inline, once
per motion, as retail's 677-instruction body implies (the sample replaced the
bring-up's out-of-line sampling helper; with the old emulation, inlined, it
was 0.269). No other bound score
changed.

Left alone:

- `NameOverlay::Tick` (0x00518f30) is in canonical `TrackOverlay.cpp`. That
  file has 18 truncating `__ftol` casts in other functions, and calibration
  compiles it without `/QIfist`. Its `fadeTime` could be zero, so it would
  need the checked helper. It kept `X87FloatToInt` (now FloatToIntFistp).
- `GridNode::IntersectSegment` (0x00483d40, `GridNode.cpp`) calls
  `__ftol` four times next to its four fistp sites, as retail does. The
  sample would need the rounding moved to another unit, for little gain
  (0.832). It kept `X87FloatToInt` (now FloatToIntFistp); differential emulation later found it
  behaves as retail (see
  [bodies checked by emulation](#collision-and-terrain-bodies-checked-by-emulation)).
- `KrustyBike::SelectRiderPose` (0x0048e3e0) was left here at first. It has
  since moved to a candidate sample; see
  [Rider pose selection rounding](#rider-pose-selection-rounding).

Behaviour: each site now rounds under the current x87 control word, as
retail's helper does. `X87FloatToInt` read the same mode through `_control87`,
so the rounding itself is unchanged for values inside `int`. The old helper's
`_control87` call also forced the converted value and any live float
temporaries out to memory, though. Without that call VC6 may keep an
intermediate in an 80-bit register, or reassociate a sum or product, where
retail rounds each step to binary32.

Every linked fistp body was therefore run against retail with
`tools/emu_diff.py` (unicorn; cases in `tools/emu_cases/`). Each case runs the
retail function and the compiled candidate on the same random and edge inputs
(fractions near .5, zero, negative and boundary values) and compares the
return value, every byte written and every logged call. Each input runs under
precision control 53 bits (0x027f, which the CRT start-up sets through
`_controlfp(_PC_53, _MCW_PC)`) and 24 bits (0x007f). Inference from DirectX
semantics: the game creates DirectDraw with `DDSCL_FPUSETUP`
(`PCVideoCard.cpp`), so gameplay most likely runs at 24 bits.

| VA | Function | Runs | Differed before | Fix | Now linked |
|---|---|---|---|---|---|
| 0x0048d1e0 | `BonusObjectManager::ShowValue` | 6000 | 18 of 2000 (53-bit) | eye vector built in a local, then copied | 0.681 |
| 0x0048d780 | trick pick (sample) | 6000 | 0 | none | 0.773 |
| 0x004a8bf0 | `Character::ApplyMotionAtPhase` (motion start) | 6000 | 0 | none | unchanged |
| 0x004a8c50 | `Character::ApplyMotionBlendAtPhase` (motion blend) | 3000 | 0 | none | unchanged |
| 0x004a9050 | four-pose blend (sample, `/Op`) | 600 | 0 (204 of 600 without `/Op`) | none here | 0.727 |
| 0x004bac60 | `ParticleManager::Render3D` | 1000 | 234 of 300 (53-bit), 63 of 300 (24-bit) | light-frame grouping (cross, normalize, length) | 0.675 |
| 0x004db8c0 | ProjectedShadow `RenderShadow` | 3000 | 0 | none | 0.738 |
| 0x004dc2b0 | ProjectedShadow `TintCasterVertices` | 4000 | 0 | none | 0.759 |
| 0x00446f40 | `D3DIMSoultreeShadow` slot 30 | 3000 | 0 | none | 0.862 |
| 0x00509aa0 | `TerrainShadow` slot 30 | 3000 | 0 | none | 0.718 |
| 0x004eab00 | `Scene::Tick` | 4000 | 0 | none | 0.686 |
| 0x00507610 | `Terrain::PrepareGeometry` | 2000 | 28 of 1000 per word, all out of `int` | none (see below) | 0.929 |
| 0x0051af00 | `DropTextOverlay::Setup` (sample) | 4000 | 96 of 2000 (24-bit) | parenthesised scale | 0.632 |
| 0x0051b070 | `DropTextOverlay::Tick` | 6000 | 0 | none | 0.607 |
| 0x0052f570 | `VisibilityClipper::TestBox` | 6000 | 333 of 2000 (24-bit) | split product arrays, parenthesised x scale | 0.689 |

"Runs" counts both control words after the fix; every listed site now
differs in none of them. Render3D's differences were in the light frame and
`lengthSquared`, not in its fistp results. In-range fistp results never
differed at any site; the negative controls (the trick pick, the drop tick,
`Scene::Tick` and the shadows without `/QIfist`, the four-pose blend without
`/Op`) all differ, so the cases see the rounding. `/Op` was tried at each
differing site and was not needed (it lowers Render3D to 0.590), so
`bringup_flags` does not admit it.

PrepareGeometry's 28 differences are focal lengths outside `int`, which the
plain helper stores as 64 bits where retail stores the indefinite. The
checked helper would cost 0.929 to about 0.88; the plain helper stays on the
inference that focal lengths in pixels stay inside `int`. The ScoreBoard case
also drops out-of-`int` scores (retail then indexes its digit tables out of
range). Unicorn honours precision and rounding control but not unmasked x87
exceptions, so only masked control words were compared.
`tests/test_emu_diff.py` repeats the clean runs and the negative controls when
unicorn, `VC6_ROOT` and `MCM2_EXE` are available.

##### Second sweep: non-exact linked bodies

The same harness was then pointed at linked bodies that are not byte-exact
(physics-runner rows whose linked source is the sample or `src` body, and
linked calibration near misses), with pure computation first. Retail helpers
run as retail code; only calls with side effects outside the function
(rendering, `rand`, allocation) are stubbed. These differed from retail:

| VA | Function | Runs | Differed before | Cause and fix | Now linked |
|---|---|---|---|---|---|
| 0x0051c4f0 | `RadarOverlay::IntersectLineCircle` | 800 | 131 of 800 | the two-hit choice measured against the output buffer (uninitialised in `DrawTrackOutline`) instead of the fourth argument | 1.000 (strict exact) |
| 0x0040a520 | `Bike::IntegrateSteerTorque` (steer torque) | 600 | 140 of 600 | both left-bar arms stored the subtraction into `torque` and dotted it, where retail stores `offset` and dots `base` | 0.989 |
| 0x00436720 | `CollisionObject::HullVsHull` | 600 | 29 of 600 (24-bit) | second contact-normal rotation grouped `(y + z) + x` in place as retail | 0.978 |
| 0x00427c10 | `SegmentTriangleQuery` (sample) | 800 | 32 of 800 | end point's y row grouped `(y + z) + x` (`TransformPointYZX`) | 0.955 |
| 0x00517340 | `Track::PlaceNear` (Track.cpp, called by BikeAI) | 600 | 44 of 600 | path loop's second `DistanceAlong` took (candidate, start); retail passes (start, from) | 0.842 (0.868 before) |
| 0x00491d10 | `KrustyBike::FindPlacement` | 600 | 112 of 600 | stored-vector path returned the pointer; retail leaves the bits of `outPosition->z` in eax | 0.947 |
| 0x00414370 | `KrustyBike::UpdateAIRacingLine` (AI racing line) | 1000 | 114 of 1000 | outside free roam retail reads the trick delay from the difficulty's frame slot (an uninitialised local that VC6 gives that slot). Later source shapes, 0 of 1000 at both control words after each: `for (t = T0, i = 0; t <= T1; t += 0.1f)` point loops with a leading count break, the finished bike's off-track exit as an else that frees the list and returns, and the kinds 1/5 count stores through an `&aiPath` pointer (aligned 1092 -> 1188 of 1302) | 0.899 -> 0.951 (strict 0.805 -> 0.921) |
| 0x0048eea0 | `KrustyBike::UpdateRiderPose` | 1500 | 28 of 1500 | retail indexes the 16-entry `s_kbTrickFrame` (0x0056d060) with chained tricks (16..31) too and reads the next 16 words of `.data`; KrustyBike.cpp's table now has 32 entries holding those words ([below](#chained-trick-frame-overread)) | 0.955 |
| 0x005097d0 | `TerrainShadow` slot 28 | 600 | 0 | latent: the orthographic scale read an unset `fov` that VC6 happened to place in `extent`'s slot; it now reads `extent` (retail `fmul [esp+0x4c]` at 0x00509949) | 0.986 |
| 0x00426be0 | `BoxTriangleQuery` (sample) | 4500 | 2 of 2250 at 53-bit (0 at 24-bit) | retail keeps `p2 = p0 - Dot(e1)` on the x87 stack (`fsubr ; fst`) and compares p1 against it unrounded; the named `float p2` was stored and rounded to binary32. `QueryMinBFirst`/`QueryMaxBFirst` on `(p0 - d2, p0 - d1)` evaluate and compare in retail's order | 1.000 (0.979 before) |

These agreed with retail in every run at both control words (runs in
brackets): `SegmentSegmentDistance` 0x0042a640, `BoxCapsuleOverlap`
0x00425900 (888), `TreeTreeQueryNodes` 0x004280e0 (504), `QuadTree::Insert`
0x004dcac0 and `Remove` 0x004dcf20 (800 each),
`VisibilityQuadTreeNode::Traverse` 0x0052d610 (1200), the CollisionObject
hull/model pairs and their swept forms 0x00436af0..0x00438550,
`CollisionRelativeFrame` 0x00432260, `UpdateModelBounds` 0x00434eb0 and
`SegmentTouchesObject` 0x00439820 (600 each), the vehicle constructor
0x005257a0, wheel impulse 0x00527a20, lean 0x005286a0 and body contact impulse
0x005265d0, `ResolveContactImpulse` 0x00500220, `ContactSolveImpulse`
0x005004a0, `ConstraintMethodCollisionModel::ApplyContactImpulse` 0x0043bdb0,
`SoultreeObject::SetMatrixIn`/`SetAxesIn` 0x004fb8c0/0x004fc050 (600 each),
`RotatePose` 0x004a7dc0, `PoseRotation` 0x004a7fd0, Character slot 7
0x004a70c0, `TransformPoints` 0x004a1b00, `Halve555`/`Halve565`/`Halve8888`,
`Convert555To8Fast` 0x004d0d40, `GR_BitString::ReadBits` and both shifts,
`MeanTextureChannelDifference` 0x004cb330 (600), `TextureHasColor` 0x0047b490
(400), `ShadowFillTriangle` 0x00461e60 (400), `CarProcedural::PositionAtTime`
0x00430b10 (800), `DrawableGridNode::ComputeViewerDetail` 0x004815e0 (1000),
`UIButton`/`UIMultiState::ContainsPoint` 0x004734c0/0x00478e10 (600 each),
`SoultreeObject::Scale` 0x004fd340 (800),
`ProjectedShadow::ComputeBounds` 0x004db0d0 (600),
`KrustyBike::IsSpeedGainBelowLimit` 0x004919a0, `SendStateDelta` and `Vegetation::GetCollisionObject` 0x004570a0
(1000 each).

`BoxTriangleQuery` 0x00426be0 differed only at 53-bit precision, and only in
boundary cases (the old shape needs about `-n 600` to show it). Retail at
0x00427505..0x00427561 computes p2 first, `fst`s it to a spare slot and keeps
it on the x87 stack, so the inner min/max compares p1 against the unrounded p2
(`fcomp st(1)`). Without that extra precision the two shapes agree, which
matches 0 differences at 24-bit. The fix keeps every instruction aligned with
retail and the 0x164 frame; only stack-slot assignment differs (linked strict
0.676 -> 0.709). The ruled-out source forms are in the sample's header.

Negative controls: the pre-fix shapes of the radar, `PlaceNear`, `FindPlacement`,
`HullVsHull` (29 of 600), `SegmentTriangleQuery` (20 of 600) and the bike
steer (50 of 200) all differ; so do a `ModelVsModel` reciprocal for its divide
(13 of 600), `>=` and dropped-clear variants of the quadtree and visibility
traversal, and `extentX` in TerrainShadow slot 28 (8 of 200).

`ProjectedShadow::Present` is now emulated with its Direct3D calls as stubs
(`projected_shadow_present`, see the coverage sweep below).
`MorphBastardModifier::ControllerAngles` has its own case (`morph_controller_angles`).

##### Call-record/replay cases

The large orchestration bodies run in the replay mode of `tools/emu_diff.py`
(a case declares `REPLAY`). Every call that leaves the body, direct or
virtual, is logged with its target, ECX, stack words and const pointees,
then skipped. The callee result and out-parameter writes are synthetic and
seeded from (seed, target, occurrence), so both bodies see the same callee
behaviour. The comparison checks the call sequence, the body's writes and its
return. Callee behaviour the body depends on is declared per case, for example
`PredictLanding`'s landing time and `SimulateLookAhead`'s airborne flag and
suspension travel. Agreement here says the body's own logic matches; it says
nothing about the callees.

| VA | Function | Case | Cases per control word | Differ |
|---|---|---|---|---|
| 0x0052a940 | `Vehicle::SimulateFrame` (slot 49) | `vehicle_simulate_frame` | 100 | 0 |
| 0x00413200 | `KrustyBike::SimulateAIFrame` (AI physics step) | `kb_ai_step` | 300 | 0 after the fix below (20 of 100 at 53-bit before) |
| 0x00493660 | `KrustyBike::InterpolateNetworkState` (remote state interpolation) | `kb_net_interpolate` | 200 | 0 |
| 0x004685d0 | `Game::Tick` (src/krusty2/Game.cpp, strict exact) | `game_tick` | 400 | 0 |
| 0x0040eca0 | `SimulateLookAhead` (AI two-wheel look-ahead) | `kb_look_ahead` | 200 | 0, exact at both control words after the fixes below (139 of 200 at 24-bit before) |
| 0x004a3c80 | `MorphBastardModifier::ControllerAngles` | `morph_controller_angles` | 500 | 0 after the two fixes below (1 and 8 of 40 at 53/24-bit before) |
| 0x004a4c60 | `MorphBastardModifier::ModifyMesh` (slot 27) | `morph_modify_mesh` | 200 | 0 |

`SimulateAIFrame` smoothed the forward acceleration with `(dt, target)` and
kept the target in an 80-bit register. Retail loads `dt` first and spills the
target to a float slot, so at 53-bit precision the target is rounded to binary32.
The old shape put `smoothedForwardAccel` (bike+0x590) and the smoother's
value 1 ulp off. `BikeAISmoothValue` now takes `(target, dt)` and returns the
smoother's store, as `VehSmooth` does. This also raised the
`match_one` score (masked 1862 to 1971 of 3744, aligned 1097 to 1102 of 1120).
The pre-fix shape is kept as a negative control in `tests/test_emu_diff.py`.

`kb_look_ahead` is the replay counterpart of the third sweep's
`kb_simulate_look_ahead` ([below](#third-sweep)), which runs the callees as
retail code and so only compares at 53-bit. Here every callee except the
vector math is replayed. That isolates the body at 24-bit too, and it reaches
what the other case cannot steer: a failed `PredictPathMotion`, path braking
to a stop and both steering signs. It found the same default side axis and
final rear ground sample as the third sweep, whose fixes are the ones in the
source. All three pre-fix shapes differ here at n = 30: the side axis in 6 of
30 runs per control word, the ground sample in 27 of 30, and the lean blend
(0x00412aa1) in 13 of 30 at 53-bit only.

At 24-bit every add rounds, so the grouping of a sum shows. Two groupings
differed, and both are fixed without a tolerance:
- Retail sums every three-term dot as `(x + y) + z`, for example the side dot
  at 0x0040fc3f, the penetration at 0x0040fcf0 and `vn` at 0x0040fd22. Math3D's
  flat `DotProduct` comes out `(x + z) + y`, and the former `BikeAIDotYZ` came
  out `x + (y + z)`. Every site now calls `BikeAILookDot`
  (`a.z*b.z + (a.x*b.x + a.y*b.y)`). This took the 24-bit result from 139 of
  200 differing runs to 10. Its out-of-line COMDAT is byte-identical to
  retail's dot 0x0040ae30, which retail also calls eight times from this
  body.
- `lateralAccel` (0x0041116c..0x004111ad) adds the rear dot as one finished
  term. VC6 merges an inlined dot's top-level add into the outer sum, so the
  call site parenthesises it. This took the remaining 10 runs to 0.

The case no longer declares `FLOAT_ULPS`/`FLOAT_ABS`. It runs 0 of 1000
differing at both control words (seed 7), and both pre-fix shapes are
negative controls in `tests/test_emu_diff.py`. The linked masked score rose
from 0.954 to 0.957 (3931 of 3966 instructions).

Replay extensions used here (generic, unit-tested):
- `inout` lists pointees that are logged on entry and left out of the
  synthetic out-writes, so an effect sees what the body passed. The terrain
  query keeps x and z and writes y.
- A `pointees` entry may be `(index, bytes)`.
- `FLOAT_ULPS` is an int or a `{fpcw: ulps}` dict, and `--ulps N` overrides it.

`ControllerAngles` replays only `SoultreeObject::GetMatrixIn` 0x004fca80,
which writes the controller's world matrix. The vector and matrix helpers and
the angle helper 0x004a3be0 (acos) run as retail code. The inputs cover random
and skewed rotations, half turns, small angles and the identity. They also
cover exact rotations about one principal axis with an identity rest pose,
which reach every block's zero-cross fallback axis. Two rounding differences
in the linked Group 3 copy were found and fixed:
- **Controller product.** Retail sums each element of `world * inverse` from
  the last column (0x004a3cde: `w03*i30 + w02*i20` first). VC6 canonicalises a
  flat four-term sum to start from `w00*i00`, whatever order the terms are
  written in, so the source now groups each sum from the right:
  `a + (b + (c + d))`. Reverting element (0, 0) alone differs in 4 of 60 runs
  at 24-bit.
- **x block rotation.** Retail computes `t*y` and `t*z` once, stores them as
  binary32 and builds the rows from them (0x004a4395, 0x004a43c0). The out-of-line
  `AxisAngleMatrix` 0x0042de90 instead shares `t*x`, so its text inlined does
  not reproduce the block. The source now names `ty` and `tz`. VC6 still
  multiplies the first use of each by the unrounded product (`fst` and
  continue), which no run has told apart. Reverting this alone differs in 2 of
  60 runs per control word.

With both fixes `morph_controller_angles` agrees in 1000 of 1000 runs. Both
pre-fix shapes are negative controls in `tests/test_emu_diff.py`. The
`match_one` alignment drops from 812 to 803 of 896, with 84 to 93 differing
instructions; the function was not exact before. The unit
(`src/krusty2/MorphBastardModifier.cpp`) now carries both fixes.

`ModifyMesh` replays CopyMesh 0x004a5290, whose effect allocates the copy
with its own vertices, and UpdateChannels 0x004a4bb0, so the channel values
are inputs. It also replays the empty stub 0x00464e80 and `operator new`
0x004a3010. That last call is noted by size and line rather than logged,
because its `__FILE__` pointer is the bring-up file's own. The inputs cover:
- values at or below the first target, at or above the last, between two
  targets and on a target;
- targets with no deltas, and a group that does not start at vertex 0;
- an existing mesh copy and existing delta arrays;
- the draw-unchanged return.

ModifyMesh agrees in all 200 runs. Scaling the blend weight's `upper` by
1.0001 differs in 16 of 30.

Three bodies were reviewed without a replay case:
- `PredictLanding` 0x0040e370 and `BikeRace::CreateRacers` 0x00419970 have a
  linked masked score of 1.000.
- `BaseQuarryEvent::LoadEventObjects` 0x004de590 (`match_one` 1961 of 2209
  aligned) makes 229 calls and reads half a dozen globals, which is too much
  setup for a replay case. A reading of the full `match_one` diff found only:
  - register and stack-slot allocation;
  - load scheduling around calls;
  - an integer budget sum added in another order;
  - an `add` whose flags replace a `test`;
  - the racer-ignore loop rotated, with the same five `AddIgnoredOwner`
    calls in the same order.
  It found no change to a branch condition, a call argument or the one float
  expression (shadow grey, `ambientRGBA[1] * 255`).

  This reading is not an emulation result.

`Game::Tick` is strict exact, with retail's RDTSC as inline assembly. Unicorn's
RDTSC returns host time, so the case leaves the counter-derived timer words out
of the write comparison.

Perturbation controls all differ:
- a `SimulateFrame` constant 0.85 to 0.86 (22 of 120);
- the `InterpolateNetworkState` replay lag 0.27 to 0.28 (4 of 400);
- the `SimulateAIFrame` steer division turned into a multiplication (12);
- the `Game::Tick` frame clamp 0.2 to 0.25 (96).

The candidate-sample twins follow the linked fixes where the score allows:
`src/krusty2/BikeAI.cpp` (formerly the BikeAI sample) took the trick-delay union
(588 -> 589 bytes; it now uses two plain locals, [BIKEAI.md](BIKEAI.md)), and `src/krusty2/KrustyBike.cpp` (formerly the
KrustyBike sample and bring-up) takes `FindPlacement`'s explicit
`return *(int*)&outPosition->z` (548 of 1296 strict; the sample's
fall-off-the-end copy path scored 526 and leaves other bits in eax).

##### Chained-trick frame overread

`UpdateRiderPose` 0x0048eea0 reads `s_kbTrickFrame` as
`mov ecx, [ecx*4 + 0x0056d060]` from the sign-extended `+0x433` byte, in the
hold-window arm, which only checks `motionIndex >= 0` (the clip-length clamp
above it checks `< 16`). Writers of `+0x433` (confirmed by decoding): 0 and -1
(head turn), `StartTrick(idx)` with idx 0..15 (0 or 8 plus
`ClassifyInputDirection()`, 0..7, at 0x0048e584, message code - 1 for codes 1..16 at
0x00495276/0x004955f8), and `StartAltTrick(idx)`, which stores `idx + 16`. Its
callers pass `motionIndex` when it is below 16, `motionIndex - 16` when it is
above 15, or (0x0049562c) `motionIndex` when it equals message code - 17;
senders encode `motionIndex + 1`, and the head turn as 17 (0x004927b9,
0x004930f1). So retail peers
keep the index in 0..31, and chained tricks 16..31 read the 64 bytes at
0x0056d0a0..0x0056d0e0 (tier 1 bytes; owners tier 2):

| Index | VA | Word | Owner |
|---|---|---|---|
| 16 | 0x0056d0a0 | 1 | `s_kbTimeTo60Armed` (KrustyBike Tick, xrefs 0x00497b59/9f/bf) |
| 17 | 0x0056d0a4 | 0 | no code reference; probably alignment before the TypeDescriptor |
| 18-23 | 0x0056d0a8 | 0x00558f4c, 0, ".?AVKrustyBike@@" | KrustyBike TypeDescriptor (`rtti_classes.json`) |
| 24 | 0x0056d0c0 | 0 | name NUL and pad |
| 25-28 | 0x0056d0c4 | "RiderMorph.mfb" | `??_C` literal (xref 0x00491109) |
| 29-31 | 0x0056d0d4 | "Interpolate" (first 12 bytes) | `??_C` literal (xref 0x00490b57) |

The window `frame > t && frame < t + 3` therefore opens for chained tricks 0
(frames 2-3), 1, 3 and 8 (frames 1-2) and never for the others. The table
before it is the trick pick's (clip lengths 0x0056cc60 and 12 rows of 0x50
bytes 0x0056cca0..0x0056d060), not a second frame group, and the word after it
is a variable that `Tick` writes, so the original is most plausibly a 16-entry
table read out of bounds (inference). KrustyBike.cpp's `s_kbTrickFrame` has
32 entries, the last 16 being those retail words; its 128 bytes equal retail's
0x0056d060..0x0056d0e0 and occur once in the linked image. Only the debug overlay's TimeTo60
stopwatch clears `s_kbTimeTo60Armed`, which would move chained trick 0's
window to frames 1-2 in retail; the copy keeps the initial 1.
`tools/emu_cases/kb_update_rider_pose.py` now draws indices 0..31 and forces
the hold window for chained tricks in about 30 % of trick cases: 0 of 1500
differ at both control words; the 16-entry object differs in 28 of 1500.

No other KrustyBike table is indexed this way: the clip-length clamp is
bounded, the trick pick's row and trick indices stay inside its rows by
construction, and the member handle tables `riderTrickMotions`, `bikeTrickMotions`, `riderAltTrickMotions` and
`bikeAltTrickMotions` (+0x1420..+0x1520,
16 each) see only 0..15 under the invariants above. A peer that sent a code
above 32 could push `motionIndex` past 31 and `riderAltTrickMotions`/`bikeAltTrickMotions` out of
bounds; retail peers do not. Chained trick 0 is sent as code 17, the head-turn
code, so receivers never chain it (their chain test needs a code above 17), a
retail protocol quirk.

##### Third sweep

The third pass took the remaining bound linked bodies below a masked score of
1.0, ranked by size times the missing score and weighted toward gameplay. It
left out pure Direct3D bodies and the orchestration bodies that the
call-record/replay cases cover. Each case is in
`tools/emu_cases/` and runs at both control words unless noted; runs count
both control words. These agreed with retail in every run (runs in brackets):

- Physics and collision: `Tire::UpdateContactPatch` 0x005135f0 (600),
  `Tire::UpdateSuspensionProbe` 0x00514550, `RotatingShock::SolveContact`
  0x004fac60, `Wrecker::PushProbesOutOfBox` 0x005329e0 and
  `SprayContactParticles` 0x00531740 (120 each), `BoxOverlap` 0x00424ab0 (80),
  `CollisionObject::TestHullAgainst` 0x00438b90, `TestModelAgainst` 0x00438c10
  and `FreeShape` 0x00432430 (200 each), `GatherModelTriangles` 0x0042c260,
  `Vegetation::TestDistance` 0x00456890, `KrustyBike::SimulateFrame`
  0x00496790 and `EcoSystem::BuildCollisionObjects` 0x00457ed0 (120 each).
- AI and race: `PathSteeringDirection` 0x0040e510, `QuerySegmentObstacles`
  0x00415640, `BuildStatusList` 0x004e5d00, `PCLastRaceDlg::PayOutRace`
  0x004d8c40, `TrackGameViewOwner::PickFollowedRacer` 0x004a9d20 and
  `KrustyBike::SelectRiderPose` 0x0048e3e0 (600 each),
  `TrackGameMode::ResetDefaults` 0x00522440 (200), `TrackGameViewOwner::SetFollowedRacer`
  0x004a9e80 (100).
- Cameras and input: `Camera::UpdateMatrices` 0x0042ee30 (120),
  `FollowCamera::Tick` 0x00465c20 (160), `ProcessCameraInput` 0x00463a30
  (200), the constructor 0x00462ee0 (40) and `LoadCameraFile` 0x004650e0
  (160), `KrustyBikeCamera::Tick` 0x00497e20 (100),
  `PCJoystickDevice::ReadBufferedState` 0x004c3100 (160) and
  `ReadImmediateState` 0x004c3790 (100), `VCRInterface::Tick` 0x004e7d60
  (200).
- Terrain, shadows and grid: `ProjectPoints` 0x004a1a50,
  `GridNode::FindLeaf` 0x00484d70, `GridVertexCache::GetVertex`
  0x0047de90, `D3DIMSoultreeObject::GetVertexCount` 0x00444fe0 (600 each),
  `DrawableGridNode::WalkVisibilityQuadrants` 0x00481de0 (400),
  `LightManager::LightVertices` 0x0049e4a0 with its three workers linked
  (600).
- Network and overlays: `ReceiveMessages` 0x004af8e0 and
  `HandleReceivedMessage` 0x004afa90 (600 each),
  `NetworkInterface::DispatchMessages` 0x004aced0 (400),
  `RadarOverlay::DrawRacers` 0x0051bed0 and `StatsOverlay::DrawStandings`
  0x00519a20 (600 each; GDI, the surface calls and `sprintf` are stubbed).

Every case has at least one negative control that differs, for example: the
contact-patch dot regrouped `x+y+z` (8 of 200), the tire and shock cross
products' arguments swapped (36 and 26 of 120), `TestModelAgainst` with
`case 5` (18 of 120), `KrustyBike::SimulateFrame` with the frame limit 0x1488
(4 of 120), `PathSteeringDirection` without its `fabs` (16 of 200),
`PayOutRace` capped by the repair percentage (52 of 120), `GridNode::FindLeaf`'s z
compared as `unsigned short` (16 of 200), the projective y divided by `1/w`
(46 of 120), `LightVertices`' rounding offset `+0.5` (8 of 300),
`ReceiveMessages` with `size > 4` (38 of 120), `DispatchMessages` with
`type >= 0x40` (96 of 120) and `DrawStandings` capped at five rows (14 of 120).
A few controls were equivalent rewrites and gave 0, for example
`DrawStandings`' `own > shown`.

Open: the follow-camera constructor copies axes from `.bss` that both images
leave zero, so its case cannot tell a swapped axis component.

Not emulated: `EventManager::LeaveRaceForMenu` 0x0045e710 (masked 1.0; every
call is GUI, sound, display or allocation, so a case would test only its
stubs).

Bodies that the replay cases also cover were checked here first. These
differed from retail and are fixed:

| VA | Function | Runs | Differed before -> after | Cause and fix | Masked |
|---|---|---|---|---|---|
| 0x004210f0 | `BikeRace::WriteRelativePositions` | 300 | 22 -> 11 (53-bit), 11 -> 0 (24-bit) | the grid-step normalisation summed the square `x+y+z` and scaled inline; retail calls `Vec3Dot` (0x0040ae30, `(y+x)+z`) and `Vec3Scale` (0x005015b0) | 0.958 -> 0.981 |
| 0x004210f0 | (same) | 300 | 11 -> 0 (53-bit) | grid-slot sums and scales stayed on the x87 stack through inline operators; retail rounds each scaled vector to binary32 in the out-of-line constructor (0x00404e60) or calls the cdecl add and subtract helpers 0x00421cb0/0x00421d00. Per-site call views (`Vector3Call`, `BikeRaceAddCall`, `BikeRaceSubtractCall`, link-aliased) say so | (same) |
| 0x0040eca0 | `SimulateLookAhead` | 100 (53-bit) | 77 -> 0 | three causes: with no side axis retail crosses the up-cross with `fwd` again before `SafeNormalize` (0x0040ee7c); the final rear ground query starts from the last step's point and keeps the last step's normals, where the source read an unset local; the lean blend scales each component by the unrounded reciprocal (0x00412aa1) | 0.954 -> 0.954 |

`SimulateLookAhead`'s `match_one` alignment fell from 3739 to 3672 of 3966
instructions with these fixes. Since the dot grouping fix
([above](#call-recordreplay-cases)) the case runs at both control words; 41 of 60
runs differed at 24-bit before it.

One generated input (index 130) does not return at 53-bit in either image, and
the clean count stays below it. This is retail's own loop, not the harness. At
0x00412b79 the time step is `t + dt` in a register. The register value is
stored to the float `t`, but the loop test (0x00412bf3) and `remaining =
maxTime - t` use the unrounded register value. With `maxTime` 0.17011885 the
sixth step leaves the float `t` one ulp below `maxTime` and `dt` 7.45e-9, which
is half an ulp. Each later step's sum is the exact midpoint. It compares below
`maxTime`, rounds back to the same even `t` and leaves `dt` unchanged, so the
loop never ends: 311 identical steps in 3M instructions. At 24-bit the sum
rounds before the test and the input returns. The game probably runs at
Direct3D's default 24-bit control word, where this cannot happen; that is
inference, not checked in a trace. `BikeRace::AimCamera` 0x0041eb20 and `NextCameraTarget`
0x0041f1d0 (200 each), `VisualCue::Tick` 0x0048b100 (600) and
`EcoSystem::GenerateObjects` 0x00459ce0 (30) agreed in every run.

`EcoSystem::GenerateObjects` weighted a definition's texture channel as
`(channel / 255) * probability`; retail multiplies `(channel * probability)`
first and then scales by 1/255. The two agree at 53-bit; at 24-bit 20333 of the
65025 channel and probability pairs differ by one ulp (exhaustive check), which
can flip a draw that lands on the threshold. The source now uses retail's order
(`SampleEcoProbabilityTgaWeighted`; `fild; fmul weight; fmul 1/255` as at retail
0x0045a7e9), accepting VC6's different register allocation of the body.

A gameplay sweep added replay cases for linked bodies below 1.000 masked that no
case covered: `net_create_address` (`NetworkInterface::CreateAddress`
0x004abf10), `race_sound_refill_stream` (`RaceSound::RefillStream` 0x004e4d10),
`sound_set_primary_format` (`PCSoundInterface::SetPrimaryFormat` 0x004be910),
`recorder_thread` (the VCR worker 0x004e6f80, all eleven events),
`bailout_dlg_handle_event` and `bunny_dlg_handle_event` (the career bail-out and
loan dialogs 0x004d8fc0 and 0x004d9860) and `sp_race_info_handle_event`
(`SPRaceInfoDlg::HandleEvent` 0x004507a0, results lists and replay tape load).
Each agrees in 400 runs at both precisions, and edited negative controls differ.
One bug: in the modem branch, `CreateAddress` tagged the modem name as
`DPAID_Phone` and the phone number as `DPAID_Modem`. The bindings had swapped the
two GUIDs as well (0x00556900 holds DPAID_Phone and 0x00556920 holds DPAID_Modem),
so neither the case nor the masked score could see the swap. With both fixed,
the modem name is tagged `DPAID_Modem` and the number `DPAID_Phone`, as in retail,
so a dial-up session gets the right modem and number. `tools/audit_bindings.py`
([REBUILD_GAPS.md](REBUILD_GAPS.md#binding-audit)) now checks every binding's
retail bytes; it found `LoadBike`'s wheel-name compare bound to `_stricmp` as
`strcmp`. The following bodies were reviewed by disassembly and showed register
or scheduling differences only:
`LoadBike`, `SetRenderContext`, `SetPointerDevice`, the KrustyBike deleting
destructor, `QuarryOverlayHooks`, `LoadEventObjects`, `SendStartMessage`, the
audio loader thread 0x004bdc00, `LoadVue`, `CheckHeader`, TerrainShadow slot 27
and `MainDlg::HandleEvent`. A scan of the linked bodies' float constants found no
wrong values. The vector lengths in `CreatePodiumScene` 0x0045d480 and
`BikeRace::Create` 0x00417ed0 summed the squares in the wrong order: podium
(x*x + z*z) + y*y, flag girl x*x + (y*y + z*z). Retail adds z*z last as
(x*x + y*y) + z*z, with z*z rounded to a float temporary. Both helpers now sum in
retail's order.
- `BikeRace::Create` is `float zz = v.z * v.z;` then `v.x * v.x + v.y * v.y + zz`.
  It is 1,736/1,819 aligned, up from 1,734.
- The podium is named `xx`/`yy`/`zz` with `zz + (xx + yy)`. It keeps retail's
  4,247-byte extent and its masked 3,587/3,691, at 1,009/1,067 aligned, down from
  1,011. The `BikeRace` shape shrank it by 8 bytes.

The two now agree at 24-bit precision, the game's D3D setting. At 53-bit, z*z
stays unrounded, an ulp-level difference. Only a `volatile` local rounds it.

The `bike_race_create` case now exercises the lengths. LoadTrack writes the full
0x3c-byte probes with a finish width, the objects 0x00401310 creates carry a model
width, and kVec3YAxis is (0, 1, 0). Before, the girl's vectors were around 1e9
and rotated about a zero axis. The case is exact at both precisions over 1,000
runs. The old flag-girl shape differs at 24-bit in 3 of 1,000, and
`PRE_FIX_SHAPES` keeps it at 400 runs. No case covers the podium; its order was
checked by disassembly.

A loader sweep fed synthetic file contents to the linked file loaders and parsers below 1.000
that no case covered (empty and over-long strings, unknown tokens, negative and huge numbers,
truncated streams, NULL results): `eco_read_est` (`EcoSystem::ReadEst` 0x00457480), `tga_write`
(`WriteTga` 0x00512990), `grid_read_node` (`DrawableGridNode::ReadNode` 0x0047e600),
`morph_load_parameter_file` (0x004a33b0), `bike_load_bike` (`Bike::LoadBike`
0x004079c0), `overlay_load_font` (0x00447a00), `mp_fill_bike_rider_lists` (0x004f8220),
`dlg_read_resource` (`UIDialog::ReadDialogResource` 0x0046a920, every control type),
`projected_shadow_init` (0x004da7b0), `terrain_load` (`Terrain::Load` 0x005059d0) and
`bike_race_create` (0x00417ed0). Each now agrees at both precisions. Three bugs were fixed:
- **ReadDialogResource** read a `Set_Default` section's `FontName` into the control's own
  name. Retail (0x0046d77e..0x0046d79c) reads it into the dialog default, so controls without
  their own font drew in the dialog font instead (0.959 to 0.967 masked).
- **Terrain::Load** gave the height field constructor (0x0047c880) its `host` pointer where
  retail passes the third argument, the load-children flag that `ReadNode` tests (0x0050614c).
  This was latent, because the only caller passes 1.
- **LoadParameterFile's channel inverse** summed the y translation's x product first. Retail
  (0x004a3846..0x004a3859) sums it last, which differs by 1 or 2 ulp at 24-bit only.

`Scene::ReadAnimations` and `LoadEventObjects` were reviewed by disassembly, which showed register
and scheduling differences only. `GetDXVersion` is covered by `test_device_setup_behavior.py`.
`bike_race_create` reaches the flag-girl placement but does not show the open z*z rounding above.
Its arch model width is a synthetic arena value, so the offsets it measures are likely degenerate.
Every string and format constant the linked bodies reference equals retail's. The only differing
data references are the units' own `__FILE__` tags and vtable or loop-end addresses.

A render, texture, text and UI sweep covered the linked bodies below 1.000 that no case covered.
It fed synthetic surfaces and buffers with packed, padded and odd pitches, 1x1 and odd sizes, and
empty and wrapping text. New cases, each agreeing at its control words:
- Pixel conversion: `halve1555` (0x004ce420) and `dither_convert` (`DitherConvert` 0x004cf2a0).
  The dither case covers all three source formats, every output mix, the palette snap and the
  error-row grow path.
- Grid texture building: `grid_build_node_texture` (0x0047d470), `grid_build_block_texture`
  (0x0047d780) and `grid_rebuild_block_buffers` (0x0047f210).
- Text: `overlay_draw_text` (`DrawTextInto` 0x0050b080, which blends the texels natively),
  `overlay_draw_text_1555`/`_4444` (0x0050b700/0x0050b400) and `overlay_layout_text` (0x0050ba00).
- UI and debug drawing: `dropdown_layout_parts` (0x0047a400) and `graphics_test_draw_circle`
  (0x0047bd10).
- Scene: `eco_render3d` (`EcoSystem::Render3D` 0x0045b060) and `soultree_prepare_geometry`
  (0x00443aa0).

Each case's source mutations (a wrap test, a rounding bias, a pitch factor, an index count)
differ from retail.

One bug was fixed. `D3DIMSoultreeObject::PrepareGeometry` summed row 1 of the world * camera
product left to right. Retail (0x00443bac..0x00443c3a) groups `_21`, `_23` and `_24` differently.
At 24-bit precision the matrix handed to the clipper's box test differed by an ulp in those
elements, which can flip tree culling at the view edge. The bracketed source raises the body from
0.941 to 0.988 masked.

Bodies with existing native retail differential tests compiled from the linked source; each test
passes:
- `PCTextureMap::CreateSurface`, `CopyRectTo` and `Clone`.
- `CacheTexture::CopyMipLevels`.
- `UIEditBox::Draw` and `OnChar`, `UIMultiState::Draw` and `UIListBox::ButtonDown`.
- `BackgroundImage::GetDc`, `MediaControl::Open`, `ResourceManager::AddArchive` and
  `PCVideoCard::ProbeNonLocalTextureMemory`.

Bodies reviewed by disassembly, showing register, frame-slot, block-order or scheduling
differences only:
- `ManagedTextureGroup::RepackWholePages` and `RepackWithPartialBlits`.
- `BaseQuarryEvent::PrepareGeometry`.
- The three bike-rider dialog `Tick` bodies.
- `PCVideoCard::CreateModeSurfaces`, which keeps retail's signed vidmem comparison.
- `CopyMipLevels`, which re-tests the loop result where retail jumps straight on.

##### Coverage sweep

This sweep covered linked bodies below 1.000 that had no case and no native retail test. The
table shows the run counts from the sweep, at both control words (0x027f and 0x007f).
`CLEAN_CASES` keeps each case at 60 or 100 runs.

| VA | Function | Case | Mode | Runs | Differed |
|---|---|---|---|---|---|
| 0x004dbd30 | `ProjectedShadow::Present` | `projected_shadow_present` | integer | 300 | 0 |
| 0x00446c30 | `D3DIMSoultreeShadow` slot 29 | `d3dim_shadow_slot29` | replay | 200 | 83 -> 0 (24-bit) |
| 0x00508bc0 | `TerrainShadow` slot 27 | `terrain_shadow_slot27` | replay | 200 | 0 |
| 0x0047caa0 | `SelectTexture` | `grid_select_texture` | replay | 300 | 0 |
| 0x0045d480 | `CreatePodiumScene` | `podium_create_scene` | replay | 150 | 0 |
| 0x004de590 | `BaseQuarryEvent::LoadEventObjects` | `quarry_load_event_objects` | replay | 300 | 0 |
| 0x004f3720 | `MultiPlayerDlg::AddChatLine` | `mp_add_chat_line` | replay | 200 | 0 |
| 0x004f2340 | `MultiPlayerDlg::SendStartMessage` | `mp_send_start_message` | integer | 300 | 0 |
| 0x0051d730 | `ChatOverlay::CollectRacers` | `chat_overlay_collect_racers` | replay | 200 | 0 |
| 0x00460db0 | `FileStream::CheckHeader` | `texture_stream_check_header` | integer | 300 | 0 |
| 0x004618e0 | `FileStream::Write` | `texture_stream_write` | integer | 300 | 0 |
| 0x00461b90 | `FileStream::WriteHeader` | `texture_stream_write_header` | integer | 200 | 0 |
| 0x005238f0 | `TrackGameMode::FindDataFile` | `find_data_file` | integer | 300 | 0 |
| 0x004a5e40 | `MotionManager::LoadVue` | `motion_load_vue` | integer | 200 | 0 |
| 0x004bdc00 | audio loader thread | `audio_loader_thread` | integer | 200 | 0 |

These cases replace the earlier disassembly-only reviews of `LoadEventObjects`, `SendStartMessage`,
the audio loader thread, `LoadVue`, `CheckHeader` and TerrainShadow slot 27. Unbound in-unit
definitions would run the candidate's own copy, so the quarry case binds `FogOn::Create`
(0x00486a10) to retail; it also binds `VisibilityQuadTree::Setup` (0x0052d460).

Each control below is a one-line change to the source. Each changed result differs from retail:
- `LoadEventObjects` without `!shadowLight &&`: 2 of 120.
- `AddChatLine` with `rows` for `(short)rows`: 46.
- `SendStartMessage` reading `results[i+1]`: 58.
- `CollectRacers` with `.left` for `.right`: 80.
- `CheckHeader` without the `fileEncoded` restore: 66.
- `WriteHeader` without its `strcat`: 84.
- `FindDataFile` without `skip &&`: 22.
- `LoadVue` with position y and z swapped: 64.
- The loader thread with `isStopped` inverted: 102 of 200.
- The loader thread with the buffer unlock moved after `if (loaded)`: 120.
- The loader thread stopping on any non-zero wait result: 88.

One bug was fixed. `D3DIMShadowMatrixProduct`, used by slot 29, summed `_22` and `_23` of the
shadow matrix left to right. Retail (0x00446d43..0x00446d8f) groups them as
`((a._24*b._42 + a._23*b._32) + a._22*b._22) + a._21*b._12` and
`((a._22*b._23 + a._21*b._13) + a._24*b._43) + a._23*b._33`. At 24-bit precision, the game's D3D
setting, the projected shadow matrix differed by an ulp in those elements in 83 of 200 runs.
The body rose from 0.945 to 0.958 masked. `PRE_FIX_SHAPES` keeps the flat shape at 30 runs, where
it differs in 10.

Reviewed by disassembly only:
- `HiResMeter::SetRenderContext` 0x00488440 is strict exact, with its two RDTSC reads as
  inline assembly. Unicorn's RDTSC is host time, so it has no emu case;
  `tests/test_game_tick_behavior.py` scripts the counter natively.
- `GetDXVersion` 0x00448560 was skipped: `test_device_setup_behavior.py` already runs it against
  retail.

##### x87 sum-order sweep

The game runs the x87 at 24-bit precision (control word 0x007f, set by D3D), where float sums are
not associative. VC6 /O2 regroups flat sums, so a body can take retail's instructions but add in
another order. The sweep combined three checks:
- every case that only ran at 0x027f was run at 0x007f too;
- all float cases were run at 0x007f, 300 runs, seed 7;
- a throwaway scanner (`work/fp/fpscan.py`, not kept) ran the x87 stack symbolically over each
  linked body and its retail body. It compared each stored or compared expression twice: once
  exactly, and once flattened through `+` and `*`. A tree that matched only when flattened was a
  candidate.

Emulation alone misses one class. A case binds out-of-line helpers such as `?DotProduct` to
retail's body, so it cannot see a linked COMDAT copy that rounds differently. Each linked COMDAT
was therefore also compared with its bound retail body.

Fixes, each with retail's order:

| VA | Function | Retail order | Result |
|---|---|---|---|
| 0x00427c10 | `SegmentTriangleQuery`, set-flag arm | dot summed (x + y) + z, z product kept on the stack (`QueryDotZKept`) | strict 374 -> 424, linked 0.955 -> 0.959; `PRE_FIX_SHAPES`: 5 of 600 differ |
| 0x0042a640 | `SegmentSegmentDistance` | t1 numerator (off + xy) + z (0x0042a8ed..0x0042a914); t0 denominator (x + y) + z (0x0042a7db..0x0042a7f2) | strict 48 -> 73, aligned 432 -> 434, linked 0.943 -> 0.948; 1 of 4000 runs differed, 0 of 8000 after |
| 0x004280e0 | `TreeTreeQueryNodes`, inline box test | A's radius \|a2\| + \|a1\| first (0x004287c1..0x004287cb) | scores unchanged; 2 of 371 differed at seed 7, 0 after; `PRE_FIX_SHAPES` at seed 7 |
| 0x004a3c80 | `ControllerAngles`, x-axis sign test | (cy\*ty + cx\*tx) + cz\*tz (0x004a4573..0x004a4596) | masked 241 -> 252 (the named partial sum also gives retail's product operands), linked 0.914 unchanged |
| 0x004a3c80 | `ControllerAngles`, controller product | MatrixMultiply 0x0042a1a0's by-value text, inlined (rows 0-2 and (3, 0)/(3, 3) in retail's order without hand grouping) | strict 600 -> 624 at the time; row 3 is not read afterwards |

`ControllerAngles` has no failing case before the sign-test fix (0 of 2000 runs). The sign only
flips when the product is within rounding of zero. Retail's disassembly is the evidence.

The `DotProduct` COMDAT was a separate bug:
- Math3D.h's inline `DotProduct` left one out-of-line COMDAT copy in the game. It sums
  (z + y) + x. Retail's out-of-line dot, 0x0040ae30, sums (y + x) + z.
- Five linked bodies called the copy: `BoxOverlap` (7 calls), `BoxCapsuleOverlap` (6),
  `BoxTriangleQuery` (7), `TreeTreeQueryNodes` (7) and `PoseRotation` (7).
- Each called dot now reaches `Vec3DotCall` (VectorCalls.cpp, retail-identical). `BoxOverlap`
  calls it directly. `PoseRotation` calls it through an inline `PoseDot` that takes references.
  The bvh sample uses the `Vec3Dot(const Vec3&, const Vec3&)` view, which `link_aliases` points
  at `Vec3DotCall`. The linked game now has no `?DotProduct` copy.
- The object fixtures for `BoundingBoxTree.cpp`, the bvh sample and `Motnctrl.cpp` were
  repinned, along with the five bvh partials in `collision_query_partials.json`.
  `test_krustybike_collision_overlay` now links VectorCalls.cpp in place of the old copy.
- `BoxCapsuleOverlap`'s last normalisation keeps the inline `DotProduct`. Its x is 0, so the
  expanded sum equals retail's call. Routing it through `Vec3Dot` as well would leave
  `v * inv` inline (2432 strict instead of 2450). At 53-bit precision that differs in 6 of 500
  runs.
- All scores are unchanged, and `BoxOverlap` is still exact.

Checked and found clean:
- `EcoSystem::GenerateObjects` 0x00459ce0. The scanner still flags its 8 regroupings, but
  they only scale by powers of two, which is exact.
- The `Vec3NormalizeInline` copy bound to 0x005087b0. It differs only in scheduling: the same
  sum, kept on the stack.
- The other 18 bound COMDATs are byte-identical to retail.
- The 0x007f sweep found only retail faults and `terrain_prepare_geometry`, the documented
  `EXTREME_EVERY` fistp case, which differs at both control words.

The scanner could not pair the trees of bodies where retail calls a helper the build expands
inline, or the reverse. Those were then checked by hand: every sum of products, retail against
the source, including inline header helpers and the bound COMDATs. All are clean and none
needed a fix. The emu counts below are at 0x007f with seed 11.
- Forwarders to the soultree.obj transforms, which are strict-exact: 0x004fd5c0 and
  0x004fd710 (CarProcedural and KrustyBike::ApplyWorldTorque now call them on SoultreeObject directly), 0x004fd660 (the constraint unit now calls it on SoultreeObject directly), SoultreeObject 0x004fd7f0. The forwarders are
  `TireNode::LocalToWorldDirection` and, until they were retired, the drawing function's
  `DrawSoultreeObjectView` forwarders (D3DIMSoulTree.cpp now calls SoultreeObject directly) and
  Group4_SoultreeBridge (now a link alias). They call those bodies and copy the result back,
  with no arithmetic of their own.
- `Camera::SetFrame` 0x0042e9b0 (ProjectedShadow now calls it on its `ShadowCamera`). The inline normalise
  at 0x0042e9e1..0x0042ea03 sums (x\*x + y\*y) + z\*z and compares the unrounded sum with 1.0,
  as src/krusty2/Camera.cpp writes it. `FastInvSqrt` is bound to 0x00460c00. Case
  `shadow_camera_set_look_at`: 0 of 1500 differ. A reassociated x\*x + (y\*y + z\*z) differs in
  112 of 1500, so the case sees the order.
- `TransformPoints` 0x004a1b00: every row is ((x + y) + z) + t (0x004a1b43..0x004a1bb0).
  The shadow passes call it for orthographic shadows. `transform_points`: 0 of 1500 differ.
- `ComputeViewerDetail` 0x004815e0: the same near/far sums and ratio, with `FastSqrt` bound to
  0x00460b50. `grid_viewer_detail`: 0 of 1500 differ.
- `PositionAtTime` 0x00430b10: the Hermite sum has the same association, with operands only
  commuted. `HermiteWeights` is bound to 0x00430e60. `car_position_at_time`: 0 of 1500 differ.
- `SelectRiderPose` 0x0048e3e0: it has no sum of three or more terms, and its two callees are
  exact. `kb_select_rider_pose`: 0 of 1500 differ.
- `BonusObjectManager::Tick` 0x0048ccc0: strict-exact. Its position read forwards to
  `SoultreeObject::GetPosition`.
- `Terrain::QueryGround` 0x00507c10: CollisionPoint, Tire, the constraint collision model and
  CarProcedural call it on the real Terrain.
  - The height interpolations match.
  - The `operator/`, `operator*` and `operator+` COMDATs are byte-identical to retail's
    0x0043c890, 0x005015b0 and 0x00421cb0.
  - `TerrainNormalize` calls `Vec3Dot`, which sums (y + x) + z. Retail 0x005087b0 inlines
    (x + y) + z. The two orders are the same association with the first two operands swapped,
    so they round identically.
  - `terrain_query_ground`: 0 of 1500 differ.
- `SimulateLookAhead` 0x0040eca0.
  - Both bodies call the same bound helpers in the same order.
  - The `CrossProduct` COMDAT is byte-identical to retail 0x00515600.
  - Every three-term dot groups (a + b) + c in both bodies. The trace counts 42 in retail and
    44 in the build, because the build's stack reuse makes the tracer read two dots twice.
  - The remaining trace differences are scheduling only: retail reloads values that the build
    keeps on the stack, in the 0.65/0.35 blend projections and in the clamped
    `halfDtSq = dt * dt * 0.5f`.
  - `kb_simulate_look_ahead`: 0 of 300 differ.

#### Grid lighting workers

The three workers in `src/krusty2/LightEmitter.cpp` (a sample and a
bring-up file before) were rewritten from the
retail disassembly on 2026-11-11 (masked linked scores 0.236, 0.240 and
0.213 before; the table gives the scores after). They are unbound, so they
were scored against their retail VAs as above.

- Retail's out-of-line calls are kept: `Vec3TransformNormal` (0x0042a450)
  and the unary minus (0x0049f180) for directional lights in `LightAny` and
  `LightOne`; `Vec3Dot` (0x0040ae30), `FastInvSqrt` (0x00460c00) and
  `Vec3Scale` (0x005015b0) or the `Vector3` constructor (0x00404e60) for the
  normalisations. The workers take `const Matrix4*`, and a link alias maps the
  `Vector3` view of `Vec3TransformNormal` to the canonical `Vec3` symbol.
- The inverse translation, point transform, rotation and dot products use
  retail's fadd groupings, which differ per worker. They are written with
  parentheses in the source. These sums round differently in the last bit;
  at Direct3D's 24-bit precision that can move a colour byte.
- `LightAmbientPlusOne` has one vertex loop per light type and takes both
  lights' colours where the search finds the ambient light, as retail does.
- The facing value is stored as binary32 before the colour multiplies
  (`LightingBinary32`). Retail's inline-asm helper forces that value to
  memory (`fst [facing]`); under `/QIfist` VC6 would keep the unrounded
  register value. That changes exact ties by one, for example a 0.6/0.8 axis
  normal at 53-bit precision.
- `LightingDot` and `LightingTransformPointAny` are `__forceinline`.
  `LightAny` expands them at every site, but its later sites fall outside
  VC6's inline budget.

Differential check: the scratch emulator ran the linked objects and retail's
bytes for `LightVertices` on random scenes. The scenes covered 0 to 5 lights
of each type, rigid and non-rigid matrices, axis normals, strides 0xc, 0x10
and 0x20, and both the colour-array and no-colour-array paths. Each scene ran
at control words 0x27f and 0x7f.

| Variant | Runs | Colour mismatches |
|---|---:|---:|
| Committed source | 6000 | 0 |
| Without the binary32 store | 3000 | 12 |
| With `/Op` | not counted | 253 |

`tools/emu_cases/grid_light_vertices.py` now runs the committed source the
same way (third sweep).

The binary32 store fixed the ties. `/Op` is therefore not needed. It rounds
the intermediates of `LightVertices`' modulation, which retail keeps in
registers.

Much of the remaining codegen gap was the frame. Retail's asm blocks force an
EBP frame, and `/QIfist` code uses ESP addressing. Keeping the frame pointer,
`match_one` aligned instructions for `LightAny`, `LightOne`,
`LightAmbientPlusOne` and `LightVertices` rise from 252, 166, 188 and 80 to
512, 368, 405 and 113 (of 728, 581, 697 and 167). All four are framed in
retail and they are the unit's only functions, so one frame pragma region
covers all four ([Frame-pointer units](#frame-pointer-units)).

### Frame-pointer units

Superseded on 2026-11-28 for every function in the table that contains the
fistp helper: the asm block of `FloatToIntFistp` gives the frame by itself,
so their pragmas are removed ([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)).
LightVertices 0x0049e4a0 in `LightManagerLighting.cpp` (now LightEmitter.cpp), the last region, went
on 2026-11-29. The rule and table below record the pragma stage.

Retail's inline-asm fistp helper gives every function that contains it an EBP
frame (`push ebp; mov ebp, esp`). This is inference from VC6's handling of
`__asm`, consistent with the retail prologues below: the helper's callers are
framed, their neighbours are not. Plain C++ under `/QIfist` addresses locals
through ESP. The source keeps the frame pointer for those functions alone:

```cpp
// Retail's inline-asm fistp helper gives this function an EBP frame; the
// pragma keeps the frame pointer for it alone (docs/BUILDING.md#frame-pointer-units).
#pragma optimize("y", off)
int DropTextOverlay::Tick(float frameTime) { ... }
#pragma optimize("", on)
```

With authentic VC6 SP3 the pragma applies per function: functions outside the
region compile to the same bytes as without it. That includes the Math3D.h
`$E` initializers, which blocked unit-wide `/Oy-` for the units that include
the header. A function takes the pragma when:

1. it is framed at its retail VA and contains the fistp helper (a static
   helper with no retail body, which retail expands inside such a function,
   may share the region);
2. a COFF comparison with and without the pragma shows that no other function
   in the object changes (relocations masked, `$L` labels normalized);
3. its masked and strict linked scores (`tools/linked_accuracy.py`; unbound
   bodies scored the same way at their retail VAs) do not drop, and its
   `tools/emu_diff.py` case, where there is one, differs in no more runs.

Start the region at the function, after the inline helpers it calls: a static
inline helper takes the optimization state of its definition. With the region
starting before `KbAtLeast`/`KbAtMost`/`KbRange`, `SelectRiderPose` scores
0.725 / 0.682 (as with `/Oy-`); starting at the function, 0.729 / 0.686.
`tools/build_game.py` still accepts `/Oy-` next to `/QIfist`, but no unit
uses it: the eight units that took it give the same bytes with the pragma.

Scores are masked / strict, before (`/QIfist` alone) and after the pragma.
Emu counts the `tools/emu_diff.py -n 1000` runs that differ (control words
0x027f and 0x007f; the four-pose case runs 3000), each case compiled with the
configured flags.

| Unit | Function (retail VA) | Decision | Masked | Strict | Emu |
|---|---|---|---|---|---|
| `ParticleRender.cpp` (sample, now Particles.cpp) | Render3D 0x004bac60 | pragma (was `/Oy-`, same bytes) | 0.675 -> 0.712 | 0.413 -> 0.446 | 0 / 2000 |
| `TerrainPrepareGeometry.cpp` (sample, now Terrain.cpp) | PrepareGeometry 0x00507610 | pragma (was `/Oy-`) | 0.929 -> 0.979 | 0.777 -> 0.925 | 56 / 2000, all out of `int` (below) |
| `LightManagerLighting.cpp` (sample, now LightEmitter.cpp) | LightVertices 0x0049e4a0, LightAny 0x0049e6b0, LightOne 0x0049f1c0, LightAmbientPlusOne 0x0049f8d0 (one region) | pragma (was `/Oy-`) | 0.745 -> 0.752 -> 0.754, 0.774 -> 0.823, 0.705 -> 0.719, 0.714 -> 0.718 | 0.497 -> 0.639 -> 0.677, 0.345 -> 0.590, 0.302 -> 0.367, 0.293 -> 0.353 | 0 / 600 (third sweep) |
| `DropTextOverlayTick.cpp` (sample, now TrackOverlay.cpp) | DropTextOverlay::Tick 0x0051b070 | pragma (was `/Oy-`) | 0.607 -> 0.674 | 0.517 -> 0.587 | 0 / 2000 |
| `BonusObjectManagerShowValue.cpp` (sample, now Krusty3DObjects.cpp) | ShowValue 0x0048d1e0, with `ShowBonusModel` (no retail body) | pragma (was `/Oy-`); then the show helper inline by reference and Normalize's length order | 0.681 -> 0.715 -> 0.867 | 0.334 -> 0.455 -> 0.608 | 0 / 4000 |
| `VisibilityTestBox.cpp` (sample, now VisibilityQuadTree.cpp) | TestBox 0x0052f570 | pragma (was `/Oy-`); then the outcode in the corner loop and per-use corner/viewport reads | 0.689 -> 0.697 -> 0.796 | 0.342 -> 0.443 -> 0.669 | 0 / 2000 |
| `DropTextOverlaySetup.cpp` (sample, now TrackOverlay.cpp) | Setup 0x0051af00 | pragma (was `/Oy-`) | 0.632 -> 0.853 | 0.272 -> 0.701 | 0 / 2000 |
| `CharacterMotionFourPose.cpp` (sample, now Motnctrl.cpp) | ApplyFourMotionBlendAtPhase | pragma (was `/Oy-`) | 0.727 -> 0.758 | 0.168 -> 0.414 | 0 / 3000 |
| `SceneTick.cpp` (sample, now SceneManager.cpp) | Scene::Tick 0x004eab00 | pragma; then per-use entry reads and the advance written out | 0.686 -> 0.701 -> 0.941 | 0.334 -> 0.363 -> 0.725 | 0 / 2000 |
| `KrustyBikeTrickPick.cpp` (sample, now KrustyBike.cpp) | PickTrick 0x0048d780 | pragma | 0.773 -> 0.804 | 0.599 -> 0.776 | 0 / 2000 |
| `KrustyBikeSelectRiderPose.cpp` (sample, now KrustyBike.cpp) | SelectRiderPose 0x0048e3e0 | pragma; then clamp polarity, folded product, per-arm stores | 0.682 -> 0.729 -> 0.789 | 0.652 -> 0.686 -> 0.744 | 0 / 600 (third sweep) |
| `CharacterMotionStart.cpp` (sample, now Motnctrl.cpp) | ApplyMotionAtPhase | pragma | 0.633 -> 0.667 | 0.200 -> 0.381 | 0 / 2000 |
| `CharacterMotionBlend.cpp` (sample, now Motnctrl.cpp) | ApplyMotionBlendAtPhase | pragma | 0.793 -> 0.879 | 0.348 -> 0.618 | 0 / 2000 |
| `TerrainShadow.cpp` (sample, now src/krusty2/TerrainShadow.cpp) | slot 30 0x00509aa0 | pragma; then per-use reloads instead of cached locals | 0.718 -> 0.736 -> 0.875 | 0.442 -> 0.450 -> 0.702 | 0 / 2000 |
| `D3DIMSoultreeShadowNearMisses.cpp` (sample, now D3DIMSoultreeShadow.cpp) | slot 30 0x00446f40 | pragma | 0.862 -> 0.891 | 0.598 -> 0.665 | 0 / 2000 |
| `ProjectedShadowNearMisses.cpp` (sample, now ProjectedShadow.cpp) | TintCasterVertices 0x004dc2b0 | pragma | 0.759 -> 0.774 | 0.330 -> 0.346 | 0 / 2000 |
| `GridNode.cpp` (was `GridNodeNearMisses.cpp`) | GridNode::IntersectSegment 0x00483d40 (no `/QIfist`: retail keeps four truncating `__ftol` casts) | pragma; then the leaf cell as an index and out->y stored before out->z | 0.832 -> 0.903 -> 0.916 | 0.449 -> 0.493 -> 0.520 | 0 / 3000 (three round-to-nearest control words; at -n 2000 one input faults in both bodies, as before) |
| `ProjectedShadowNearMisses.cpp` (sample, now ProjectedShadow.cpp) | RenderShadow 0x004db8c0 (framed in retail) | none: the pragma lowers both scores | 0.738 (0.733 with it) | 0.452 (0.340 with it) | 0 / 2000 |
| `TrackOverlay.cpp` (was `Group4_Overlay.cpp`) | ChatOverlay::Setup 0x0051cf80 (frameless) | no flags, no pragma; then the panel bottom as `source.top + height` | 1.000 | 0.964 -> 1.000 | n/a |

The third column of masked/strict scores comes from source shapes, not flags.
Retail re-reads `obj->array[i].field` after every store, because a char store may
alias, so writing each access per use gives its reloads where a cached pointer
local does not (TerrainShadow, Scene::Tick, TestBox). Helpers that retail
expands must be written in place or marked `inline`: under /Ob1 a plain `static`
stays out of line. A reference parameter (`D3DIMSoultreeObject*&`) reproduces
ShowValue's "slot address once, value reloaded after each call". Per-use member
reads let VC6 reassociate `a * b * c`, so parenthesise retail's order where
precision matters: TestBox's y scale differed in 86 of 1000 runs at 24 bits
until it was written as `(h * y) * inverse`. Each unit's header lists the
forms that were ruled out.

The functions of these units that are frameless in retail keep their bytes,
for example `TerrainShadow` slots 27 and 28 (0.984 / 0.979, 0.986 / 0.950),
`D3DIMSoultreeShadow` slot 29 (0.945 / 0.936) and ProjectedShadow `Present`,
`ComputeBounds` and `Init` (0.837 / 0.438, 0.985 / 0.689, 0.992 / 0.841).
`DropTextOverlay::Tick` was split from `Group4_Overlay.cpp` for its unit-wide
flags. ChatOverlay::Setup, the other function in that unit, now matches in
`src/krusty2/TrackOverlay.cpp`, so the unit was removed.

terrain_prepare_geometry differs in 0 runs with in-range focal lengths only.
With its out-of-`int` values (every 25th case) it differs in 56 of 2000 runs,
the same 56 as with `/QIfist` alone (see above).

### Rider pose selection rounding

`KrustyBike::SelectRiderPose` (0x0048e3e0, slot 89, 2744 bytes including its
two jump tables) was the last linked body that called `__ftol` (0x00534a88)
where retail does not. Retail rounds the pose index three times with its
inline fistp helper (0x0048e61f, 0x0048e6f0, 0x0048e7c5). The canonical body
emulated that with `KbFloatToInt`, a round-to-nearest-even built on `__ftol`.

Canonical `src/krusty2/KrustyBike.cpp` cannot take `/QIfist`. It
truncates through `__ftol` in five other functions, as retail does:
0x00492670 (3 casts), 0x00495c00 (4), 0x00495ff0 (2), InitForceFeedback (1)
and UpdateForceFeedback (1). So the body was a sample compiled with
`/QIfist` for a while. It is back in `src/krusty2/KrustyBike.cpp`, in retail
order, since it rounds with the inline-asm helper `FloatToIntFistp`
(retail's own `fld; fistp`, [INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)),
which needs no flag. The argument is
`(0.75 - steerAxis->smoothedValue) * 3.99 - 0.5`, and no range argument bounds
`steerAxis->smoothedValue`, so out-of-`int` values must store 0x80000000 as retail's 32-bit
fistp does.

The full extent was checked against the retail disassembly. This includes the
4-entry table at 0x0048ee74 (crossover cases 1-4) and the 5-entry table at
0x0048ee84 (cases 1-5). Thresholds, comparison senses, stored fields, pose
indices and calls agree with the source. Rounding was the only behavioural
difference.

The old and new bodies were compared with retail by unicorn emulation: the
compiled object was placed in the retail image and run over 3000 random
states for each of six x87 control words. The trick paths (0x0048d910,
0x0048e280) were included. The old body differed in 3334 of 18000 cases:

| Control word | Old body mismatches (of 3000) |
|---|---:|
| 0x007f (24-bit, nearest) | 308 |
| 0x027f (53-bit, nearest) | 454 |
| 0x037f (64-bit, nearest) | 454 |
| 0x0e7f (53-bit, truncate) | 533 |
| 0x047f (24-bit, down) | 778 |
| 0x087f (24-bit, up) | 807 |

There were three causes:

- **Out-of-range values.** Infinities, NaN and very large steer values gave a
  wrong index where retail stores 0x80000000 and adds the pose base. This
  accounts for the 308 cases in every mode.
- **Precision.** At 53- and 64-bit precision the argument was not rounded to
  binary32 first. There were 146 more cases at 0x027f; in 91 of them
  |steer| <= 2, and the pose index moved by one at a boundary (two through
  the pose state).
- **Rounding mode.** The old body ignored the rounding mode, which caused the
  extra cases in the directed modes.

The `/QIfist` sample matches retail bit for bit in all 18000 cases. **`/Op` is
not needed**: the helper's binary32 store already rounds the argument. With
`/QIfist /Op` the candidate grows to 2768 bytes without any behaviour change.

Cast audit of the sample unit:

- Without `/QIfist`: three `__ftol` relocations, all of them the fistp sites
  in SelectRiderPose.
- With `/QIfist`: none. The unit's `_$E` initializers have no casts.

The other functions in the canonical unit compile to the same bytes as
before; only internal `$L` label numbers changed.

Linked masked score: 0.650 -> 0.682 (637 instructions against retail's 703;
the old body had 715). `tools/linked_accuracy.py` now lists no body that calls
a function retail's body does not call.

Code shape (`tools/match_one.py`):

| Variant | Strict | Aligned | Candidate bytes |
|---|---:|---:|---:|
| Old canonical | 138/2744 | 439/718 | 2708 |
| Checked helper, `/QIfist` (linked) | 152/2744 | 442/718 | 2552 |
| Plain `FistpFloatToInt` | | 450/718 | 2452 |
| `FloatToIntFistp`, clamps take their expressions straight, function-scope `idx` (2026-11-29) | 2715/2744 | | 2744 |
| the same with `(lead * 3.99f) - idx` (2026-11-29) | 2729/2744 | 717/718 | 2744 |

The plain helper keeps the low dword outside `int`, so it was not adopted.
The rest of the gap is retail's ebp frame from the inline asm, which also
moves the shared clamp exits. The [frame pragma](#frame-pointer-units) now supplies the frame
(0.729 masked, 0.686 strict, linked). An `int` return with `return 0` was ruled out:
about 101 strict masked, 2880 bytes, `xor eax,eax` on every exit, and the
0x5b8 branch no longer shares the switch tails.

The physics runner compiles the sample without `/QIfist`, so it scores only
shape there (`expect: partial`).

### Four-pose motion blend

`Character::ApplyFourMotionBlendAtPhase` (thiscall, `ret 0x1c`, 2138 bytes) is the
blend that `KrustyBike::UpdateRiderPose` (0x0048eea0) calls on the rider and
on the bike. It sits in `src/krusty2/Motnctrl.cpp` after
ApplyMotionBlendAtPhase (moved from its sample; not exact), and rounds with
the inline-asm `FloatToIntFistp` helper. The bring-up reimplementation was
removed.

What it does (decoded from the retail instructions):

- Each of the four motions is sampled at the same phase. `position =
  (frameCount - 1) * phase` is stored as binary32. `frameIndex =
  fistp(position - 0.5f)` uses the current rounding mode, `fraction =
  position - frameIndex`, and `next` is the frame itself on the last frame.
- The first motion and its sampled frame become `currentMotion` (+0x18) and
  `currentFrame` (+0x1c).
- For each pose of `currentMotion` (`+0xac`, reloaded every iteration):
  - motions a and b go through the clamped interpolation that 0x004a8c50
    also expands;
  - c and d go through `InterpolatePose` (0x004a8470);
  - the results are mixed `(a, b)` and `(c, d)` by `1 - weight`, then by
    `1 - lean`;
  - the result goes to vtable +0x10 with a second argument of 0.

Flags:

- `/QIfist` makes `FistpFloatToInt` a `fistp`.
- `/Op` stores `position` as binary32, as retail's asm helper does. Without
  it, VC6 keeps the product in an x87 register, and the poses differ from
  retail in their last bits. This sample without `/Op`, and a bring-up body
  that inlined the sampling under `/QIfist` alone, each differed in about a
  third of the emulated runs (204 of 600 for the bring-up body).

The old bring-up body got the same rounding by accident: its `X87FloatToInt`
calls `_control87`, which spills `position`.

A differential run under unicorn found no behaviour difference. It ran retail
0x004a9050 and the relocated candidate object inside the retail image, using
retail's helpers, a stub vtable slot and random motions, with 1 to 61 frames,
1 to 5 poses, edge phases and weights outside [0, 1]. It covered:

- 3400 runs for the candidate, at 53-bit and 24-bit precision control;
- 1000 runs for the old bring-up body.

Both matched retail bit for bit: the recorded poses and the `currentMotion`
and `currentFrame` fields.

| VA | Function | Bring-up | Now linked |
|---|---|---|---|
| 0x004a9050 | `Character::ApplyFourMotionBlendAtPhase` | 0.103 | 0.727 |

Retail's ebp frame and pointer `fistp` come from the inline asm; the
[frame pragma](#frame-pointer-units) supplies the frame (0.758). The other known differences
are dead code:

- Retail calls CharacterPose's generated constructor (0x004a8930) three
  times in the first interpolation expansion and four times in the second.
- Only the second expansion stores its unused weighted sums.

Strong inference: the inline declares four pose locals, and the first
expansion inlined its first constructor.

Ruled-out forms are listed in `samples/physics/motion/targets.json`.

### Collision and terrain bodies checked by emulation

Three gameplay-critical linked bodies were run against retail under unicorn.
Each harness places the compiled candidate function in the retail image,
binds its calls to retail's helpers and runs both bodies on the same random
inputs. The fast-math tables (.bss) come from retail's own initializers. The
first runs used ad hoc harnesses. They are now `tools/emu_diff.py` cases:
`terrain_query_ground`, `collision_set_transform` and
`gridnode_intersect_segment`. `tests/test_emu_diff.py` runs them with small
counts.

Each case catches a known-bad object with the default seed:

- QueryGround: the pre-d3c99491 `Terrain.cpp`.
- SetTransform: one reassociated transform-point row.
- IntersectSegment: round-half-up at the midpoint ties.

```bash
python tools/emu_diff.py terrain_query_ground --compile -n 500
python tools/emu_diff.py terrain_query_ground --object OLD_TERRAIN.obj -n 40
```

The tables below come from the first runs. The cases compare status, EAX,
ESP, callee-saved registers, the x87 stack top, calls and every byte written.
Unlike the first harnesses, they do not compare the x87 status flags or the
control word.

| VA | Function | Cases | Behavior found | Linked before | After | Built/retail insns |
|---|---|---|---|---|---|---|
| 0x00507c10 | `Terrain::QueryGround` (called from Tire) | 6000 | two bugs, fixed | 0.864 | 0.899 | 1009 → 995 / 970 |
| 0x00435830 | `CollisionObject::SetTransform` | 3000 | none | 0.833 | 0.833 | 513 / 512 |
| 0x00483d40 | `GridNode::IntersectSegment` | 6000 | none | 0.832 | 0.832 (0.916 with the [frame pragma](#frame-pointer-units)) | 1349 / 1387 (now 1369) |

Coverage and results:

- **QueryGround.** GetCellCorners (0x00483910) is the same deterministic
  stub in both runs. Inputs: cell ties, diagonals, huge, NaN and infinite
  coordinates, optional outputs, and every x87 rounding and precision mode.
  The first harness never reached the NaN, infinity and int-edge inputs,
  because a later branch overwrote them. The committed case does reach them,
  and they agree (500 seeds in each of six modes). `kVec3YAxis` is a file
  static with a constructor, so the case binds it to retail's 0x0068a058.
  The [two repairs](TERRAIN.md#terrain-cell-conversion) are the corner set of the
  smooth (0, 1, 3) normal and the height addition order. 431 cases differed
  before them and none after. That includes the x87 status flags, control
  word and callee-saved registers.
- **SetTransform.** All five shape types run. The hull, model and mesh
  payloads are random, and model elements number 0 to 5, some disabled. The
  shape's scene-node `GetMatrixIn` (0x004fca80) is a deterministic stub.
  Everything the call writes into the object and shape memory matched,
  bit for bit. The decoded addition order of the hull product, recorded in
  the source, is right.

  The codegen gap is the operand order inside each product (`fld a ; fmul b`
  against `fld b ; fmul a`). VC6 picks that order itself. Swapping the
  operands in the source, reordering the sum terms or swapping the inline
  helper's parameters changed no byte.
- **IntersectSegment.** Inputs are random 1- to 3-level grid trees, with
  child pointers both shared and null. Segments are lattice, tie and
  axis-aligned, and run in every x87 rounding and precision mode. Children
  recurse through a stub vtable slot back into the body under test. The
  return value, out point, node, rounded hit and x87 status all match.

  Under directed rounding, the midpoint `fistp` can round a cell index out of
  range. Retail faults at the child and cell reads it indexes (0x004844ef,
  0x004844ff, 0x004846a6). Both bodies then index before the row tables and fault on the
  same inputs; none fault under round-to-nearest. The case binds the
  file-static row tables to retail's copies (0x0056c2ac, 0x0056c2f0), so both
  bodies see the same memory past them. With that binding, status, calls and
  writes agree in every run (500 seeds in each directed mode). Only EAX/ESP
  at the fault differ. The case therefore compares only round-to-nearest by
  default. The sample is now `reviewed-nonexact`.

  The codegen gap is retail's EBP frame and its four inline `fistp`
  sequences. Both come from the inline-asm helper, which the rules exclude.
  Moving `GridRoundToInt` into a `/QIfist` unit would leave the call in
  this body unchanged.

### Game and race bodies checked against retail

These linked bodies were compared with retail over their full extents. The
scores are masked `linked_accuracy.py` scores. No source changed, so each
score is the same before and after. "Static" means every differing
instruction was classified by hand: calls, call arguments, constants,
branches, field offsets and every x87 store that rounds. "Emulation" means
the body was run with `tools/emu_diff.py` under control words 0x027f and
0x007f.

| VA | Function | Method | Behaviour difference | Linked score |
|---|---|---|---|---|
| 0x0041f1d0 | `BikeRace::NextCameraTarget` | static, all paths | none | 0.829 |
| 0x004650e0 | `FollowCamera::LoadCameraFile` | static (see FOLLOW_CAMERA.md#followcamera-camera-file-loader) | none | 0.842 |
| 0x00459ce0 | `EcoSystem::GenerateObjects` | static | none | 0.918 |
| 0x0048b100 | `VisualCue::Tick` | static | none | 0.932 |
| 0x0042fd80 | `CarProcedural::Tick` | emulation, 400 cases (`car_procedural_tick`) | none | 0.941 |
| 0x004cab00 | `PCVideoCard::ProbePartialTextureUploads` | static | none | 0.786 (0.826 with the single epilogue below) |

- **CarProcedural::Tick.** Retail rounds the steering angle to a float slot
  (`fst [esp+0x28]`) and then compares that copy with ±π/6. The candidate
  compares the unrounded x87 value. Both bounds are floats and rounding is
  monotonic, so the stored angle is the same either way. Emulation agrees:
  0 of 800 runs differ, with the clamp reached in 176 runs and the low
  clamp in 80.

  Every stub sink logs the exact bits it receives: the sensor frame, the
  wheel and body axes, the placement and the push-out. Changing the upper
  clamp bound by one ulp made 34 of 400 runs differ.

  The code-shape gaps are the clamp spill and the order of the inline axis
  cross. Its operands are the constant axes, so every product is exact. A
  `const float&` clamp parameter gives the spill on the member rather than a
  local. That raises `match_one.py` from 506 to 573 of 2599 masked bytes,
  but it is not adopted because it is still not retail's shape. Six other
  spellings, using a float local, a chained assignment or `const&` bounds,
  changed no byte.
- **VisualCue::Tick.** `0.5f - screenY` is computed as `fld y; fsubr 0.5`
  rather than `fld 0.5; fsub y`, which is the same value. The z component of
  each placement is accumulated on the x87 stack in both bodies. The x and
  y products are rounded through the same stack slots in both.
- **ProbePartialTextureUploads.** Retail shares one release-and-delete tail
  between the success path and the failure paths. The audited candidate
  duplicated the epilogue; the body returns `result` (as retail's eax
  does) and has retail's single epilogue. The release order (image, rendered, expected),
  the `-2`/`-3`/`-4` results and the `CreateSurface` arguments agree.
- **Track::PlaceNear** (0x00517340) was dropped from this pass. Another
  audit found and fixed its second `DistanceAlong` argument order by
  emulation. A static diff hides an argument swap like that one when the
  pushes come from equal-looking stack slots, so such bodies need emulation.

### Loading dialog close path

A live run of the source build on 2026-10-30 showed the following. The loading
dialog's timer fired, and `EndDialog` ran after about 1.2 s
(`g_LoadingTimerTicks` reached 11). Even so, the loading backdrop stayed on
screen behind the live race HUD for minutes. The close path was traced in
retail and in the build. No step of it differs.

- **Timer.** `LoadingDlg::HandleEvent` 0x00451020 handles kind 7 (the timer).
  Once the tick count reaches 10, it calls `EndDialog` on the event's dialog
  (+0xc), at 0x00451078 and 0x004510ac. `UIDialog::Tick` 0x0046ef00 builds
  that event with +0xc set to the dialog. It stops raising timer events once
  isClosing (+0x7f50) is set (0x0046ef79).
- **EndDialog.** `EndDialog` 0x0046ff30 stores the result (+0x17c), sets
  isClosing and copies the render context's (+0x18) frameCount (+0x1c) into
  closeFrame (+0x7f54).
- **Marking.** `UIDialog::RenderPost3D` 0x0046f320 calls slot 26 (+0x68)
  once closeFrame differs from frameCount (0x0046f38d-0x0046f3a9). Slot 26
  is `MarkPendingRelease` 0x004692c0, which sets bit 3 of +0x25 on the
  dialog and all its children.
- **Removal.** `Game::Tick` calls the root's (+0x2f4) `ReleaseDetached` at
  0x0046883c. `ReleaseDetached` 0x00469c80 unlinks each marked child
  (`Unlink` 0x004691f0) and releases it through slot 2.
- **Frame counter.** Right after the removal, `Game::Tick` calls
  `RenderTarget::AdvanceFrame` 0x004e8cc0 on its render target (+0x10), at
  0x00468844. `AdvanceFrame` always increments frameCount. Its other retail
  callers, 0x00486202, 0x00486535 and 0x004cb62d, are linked too.

What was ruled out:

- **Linked bodies.** Every body above scores 1.000 masked in the current
  build. `Game::Tick` is strict exact. The same holds for the 2026-10-30 tree (7d8fe635), rebuilt and scored with
  today's tools. Its `UIDialog::Tick` scored 0.865 and differed only in
  block layout.
- **Vtables.** The vtable audit is `ok` for `LoadingDlg` and `UIDialog` in
  both builds.
- **Emulation.** These cases agree with retail:
  - `ui_dialog_end_dialog`
  - `ui_dialog_render_post3d`
  - `game_object_mark_pending_release`
  - `game_object_release_detached` (real `Unlink`, a recursive self-call
    and the iterator lock)
  - `render_target_advance_frame`
  - `loading_dlg_handle_event`

  All are integer bodies run at 0x027f. They do see a bug in this path.
  Each of three source mutations differs from retail:

  | Mutation | Differing runs |
  |---|---|
  | `closeFrame ==` in place of `!=` | 44 of 60 |
  | closeFrame + 1 | 29 of 60 |
  | `Unlink` in place of `Release` | 28 of 60 |

Next suspect: the backdrop is a stale colour buffer, not a live dialog
(inference, not confirmed).

- **No colour clear.** The race loaders set
  `clearTarget = !(skyCube && skyCubeOn)`, in QuarryStuntEvent.cpp (the loader
  0x004de590 and 0x004e0ce0). During a race with the sky on,
  `PCRenderTarget::Clear` 0x004c5510 therefore clears only Z. The last 2D
  loading frame stays in the flip chain wherever the 3D scene draws nothing.
- **3D gaps in the 2026-10-30 build.** The vtable audit of that tree finds
  render slots falling back to `GameObject`'s empty ones:
  - D3DIMSoultreeObject (+12) and SoultreePhysicsObject (+552), slots 12,
    14 and 25 (`PrepareGeometry`, `Render3D` and `AttachRenderContext`).
    36ac96be fixed this.
  - 21 other missing overrides.

  The terrain visibility walk was fixed later, in 943ffd05 and 56d9ba86.

To check this, run the current build live. Turn the sky cube off, or force
`clearTarget`. If the backdrop is then cleared, the cause is the uncleared
buffer under an incomplete 3D scene. It is not the dialog close.

### Retail's source path

Retail compiled every unit as `D:\aardvark\VC\krusty2\<unit>`, and `__FILE__`
keeps that path in the exe. A junction gives `src/krusty2` the same name
(PowerShell; the drive must exist):

```powershell
New-Item -ItemType Directory D:\aardvark\VC
New-Item -ItemType Junction D:\aardvark\VC\krusty2 -Target "$PWD\src\krusty2"
python tools/build_game.py --source-dir D:\aardvark\VC\krusty2
```

On 2026-12-25 (build `build-_lh0hru1`) 110 of retail's 111 path strings were
equal; the other is `BikeRace.h`, which retail's includes spell `bikerace.h`.
Every linked function scored as in the default build, which stays the default:
the option needs Windows and the junction. A folder that is not `src/krusty2`
itself is refused, so a stale copy cannot be built.

The junction is the live source folder. Remove it with
`cmd /c rmdir D:\aardvark\VC\krusty2`, never with a recursive delete that
might follow it.

### Source-built run status

All 193 translation units link (2026-12-19). A source build last ran live on
2026-12-22, on a console session beside retail, each in its own folder with
the same runtime DLLs (exe `72304ee8...`, build `build-zquicnml`, `src/` as
of `9a5d84447`). Both builds were driven through the same steps:

| Check | Result |
|---|---|
| Boot, menus, race, pause, Quit Event, exit (Voodoo Basin Nationals and Donner Pass Stunt Quarry) | both builds, no error log |
| Options > Graphics | the 12 modes of the runtime's fixed table |
| Race and return at 1920x1080 and 2048x1536 (#36) | source build: 4 and 2 round trips, no failed `CreateDevice` |
| Race-to-menu soak | source build: 20 of 20 round trips at 1920x1080 |
| Scripted riding under the fixed clock | the source build agrees with retail for as long as retail agrees with itself (below) |

Retail does not repeat itself under the fixed clock, so identical logs cannot
be the test. Four retail and three source runs of the six-rider Nationals, and
three and two of the quarry, split into a few branches, some of which start with a
last-bit difference (racer 5's vy 12.7133732 or 12.7133722 at race frame
1813). The large split is one both builds make: at race frame 971 the first
racer stands at x 1878.69 or 1819.29, and each build does both. One source run
also took a last-bit variant (racer 3's vy, frame 1180) that none of the four
retail runs showed, which so few runs cannot settle. One retail and one source run
of the quarry agree in all 4,330 race frames, and a retail and a source run of
the Nationals in 2,048, more than any two retail runs (1,813). What makes
retail branch is not known.

On 2026-12-25 a person rode the same executable: a solo Voodoo Basin Nationals
at 640x480, four laps in 5:15.0 with crashes, then the podium scene, the menu
after a race (0x88e), the main menu and a clean exit, with no error log. That
was the second launch. In the first the main menu drew but the cursor stayed in
the bottom right corner and ignored mouse movement, with no DirectInput
error in the log; a restart cleared it. The cause is not known, nor whether
retail does it too. That run's first ten logged movements were all large and
all right and down (about 600-800 by 160-235 a poll, against about 12 in the
good run), but the log kept only those ten, so it cannot tell a device that
kept pushing the cursor from Windows no longer delivering movement. The
runtime now logs a `mouse:` summary every five seconds and every Acquire and
Unacquire ([runtime/README.md](../runtime/README.md)), which separates the two
if it happens again.

Not covered: a finished race against AI riders, multiplayer and the replays.

Which executable last ran is recorded, not remembered: `python
tools/record_run.py` writes `work/run/srcbuild/run_record.json` (ignored) with
the executable's SHA-256, the build directory whose link hash it equals, that
build's commit and dirty flag (`build_game.py` records them in `report.json`),
and the last session in `mcm2_runtime.log`: date, hooks, how it ended, the
frames written since and whether `errorlog.txt` changed. The last recorded run
is 2026-11-05 20:55, exe `090daf45...`, build `build-__uzihse`, 24 frames,
hooks on, clean exit, no new error-log entry. That build predates the commit
field; HEAD at its build time was `92ecebd7` (S: the tree may have differed).

Two environment details matter for the source build:

- The generated import libraries (`config/game-imports/*.def`) import
  `blade.dll`/`DINPUT.dll` by undecorated name with retail's hints, as the
  DirectX SDK libraries do (`build_game.py` sets the name type VC6 LIB cannot
  write from a `.def`). Builds before that imported these three by ordinal, so
  the runtime's import hooks match them by name or ordinal, which is what lets
  its 16-bit display-mode emulation apply (otherwise
  `PCVideoCard::SetDisplayMode(640, 480, 16)` finds no mode and
  `PCGame::StartUp` exits silently).
- The EULA dialog (`EBUEula.dll`) is shown by the game itself and must be
  accepted by the user.

## From the source build to a running race

Static audit of what stands between `python tools/build_game.py` and a race
that loads and runs. Audited at `4dd41c93` on 2026-11-15. No executable was
launched for this audit; the live evidence is an earlier run (see Status).
Status rows that name 2026-12-07 were re-measured then; everything else
describes the audit build. Since the audit the bring-up code is gone
(2026-12-07).

Evidence tiers follow `AGENTS.md`: **C** confirmed (tool output, bytes, logs),
**S** strong inference, **P** provisional.

```bash
export VC6_ROOT="$(pwd -W)/work/vc6sp3-disc" MCM2_EXE="$(pwd -W)/work/game/mcm2.exe" PYTHONPATH=.
python tools/build_game.py --vc6-root "$VC6_ROOT"   # work/game-build/build-*/mcm2.exe, mcm2.map
python tools/linked_accuracy.py                     # work/linked-accuracy/report.{md,json}
python tools/audit_bindings.py                      # work/binding-audit/report.md
python tools/stale_bindings.py --retail "$MCM2_EXE" # keys no built object names, classified
python tools/audit_game_vtables.py                  # work/vtable-audit/report.md
python tools/linked_data_accuracy.py                # work/linked-data/report.md
python tools/emu_diff.py <case> -n 30               # one case at a time
```

### Status

| Claim | Tier | Evidence |
|---|---|---|
| The build compiles 202/202 units and links with no unresolved externals (2026-12-08). | C | all 202 units in `src/krusty2`, no bring-up unit or sample; build `build-pa_55aud` ([ROADMAP.md](ROADMAP.md)). The audit build `build-dms49u5e` had 380 units. |
| Every retail function has a linked body. | S | every bound function scored ([progress page](STATUS.md#current-indicators)); vtable audit 7,315 slots ok, no missing override, purecall or stub; the 7 non-vtable call targets my scan could not bind are present in source. |
| No linked body calls a function retail does not call. | C | `linked_accuracy.py`: 0. |
| Most bound functions are strict exact in the linked exe; the [progress page](STATUS.md#current-indicators) has the counts. | C | `linked_accuracy.py --strict`; [NONEXACT.md](NONEXACT.md) lists the bodies that differ. At the audit, 803,572 of 1,129,714 scored bytes were masked-identical and 189 bodies (326,142 B) were not. |
| Initialised game data, strings, reals and GUIDs equal retail where a symbol is bound. | C | `linked_data_accuracy.py`: 0 different. 479 nonzero retail runs (7,686 B, 198 code-referenced) are covered by no bound symbol. |
| Bindings are consistent. | C | `audit_bindings.py` on 2026-12-07: 227 files, 14,394 bindings, 0 findings, after 55 keys that no built object names were removed; `stale_bindings.py` lists none now. At the audit: 19,383 bindings, 0 findings; 0 link aliases bound to a different VA. |
| Imports equal retail (244 functions, 15 DLLs), names and hints included. | C | Build `build-qz1cs5ms` against `work/game/mcm2.exe` with `pefile`. `blade.dll` and `DINPUT.dll` are imported by undecorated name with retail's hints (2, 3 and 1): `build_game.py` turns VC6 LIB's ordinal entries from `config/game-imports/*.def` into SDK-style imports by name. |
| Given a game copy, the build links retail's resources; its `.rsrc` equals retail's (2026-12-07). | C | Build `build-68cu5n9h`: `src/krusty2/mcm2.rc` compiled by VC6 RC with the icon rebuilt from `$MCM2_EXE`; 12,288 of 12,288 bytes equal with data RVAs taken relative to the section, which starts a page lower ([BUILDING.md](#resources)). Retail carries 4 icons, a group icon and a version block (8,768 B), no dialogs or strings. A build without a game copy has no `.rsrc`. |
| A source build booted to title, loaded a track, rendered a race and returned to the menu. | C | Run of 2026-11-05 20:55 in `work/run/srcbuild` (exe `090daf45...`), `MCM2_AUTORACE`: the Donner Pass stunt quarry (`Quarry01`) at 640x480x16 on the HAL device under the runtime shim; 24 frames, clean `ExitProcess` after 4 minutes. |
| The loading backdrop no longer stays behind the HUD. | C | Absent in the race frames of that run and of the 2026-12-22 runs. |
| The current build boots and races. | C | Both trial tracks, 2026-12-22 ([Source-built run status](#source-built-run-status)). |
| Gameplay equals retail. | P | `build_game.py` itself reports `linked_runtime_unverified`. Nothing compares a source-build race with a retail race. |

Section sizes (C): `.text` 1,387,797 against 1,368,518 (+19,279), `.rdata`
89,612 against 89,490, `.data` 1,203,616 against 1,205,408 (-1,792). Same
subsystem, characteristics, stack and `SizeOfImage`. Addresses differ from
retail everywhere, so crash EIPs map through the build's own `mcm2.map`.

CRT start-up (S): the `/MT` CRT comes from the VC6 libraries; the `__xc_a..z`
table is emulated by `tools/static_initializers.py`; every initializer runs
in both images, the game object's (retail 0x4aa7b0) with fixed import answers.

### Boot path

Score is the masked linked score from `linked_accuracy.py`. "Emu" means a
`tools/emu_cases` differential case exists.

| Step | Retail VA | State | Notes |
|---|---|---|---|
| CRT entry, static initializers | 0x5380a5 | library; emulated | All initializers run in both images (`static_initializers.py`). |
| `WinMain`, `WinMainBody`, window, `MainWindowProc` | 0x4a0bc0, 0x4a0680, 0x4a0c50, 0x4a0d50 | exact | The icon comes from the linked `.rsrc`; a build without a game copy has none, and the icon load returns NULL (cosmetic). |
| `GetDXVersion` | 0x448560 | exact | 720-scenario native differential test, no emu case. |
| `FindDataDirectory` | 0x523c90 | exact | Needs the registry values the shim writes. |
| `PCGame::StartUp` | 0x4bfc50 | exact | |
| Enumerate, choose display, joystick, load profile | 0x4c9600, 0x4ccd60, 0x4cd610, 0x4c16f0 | exact | |
| `ProfileDisplays` | 0x4c0d10 | exact | Emu case `pcgame_profile_displays` (replay mode, fake PCGame registry, display and DirectDraw vtables) agrees in 600 of 600 runs, all 12 probes reached. |
| `CreateModeSurfaces` | 0x4ca520 | near miss 0.774 (116 B) | Emu case `pcvideocard_create_mode_surfaces` agrees in 800 of 800 runs, including negative and overflowing budgets. Retail quits here when video memory reads negative. |
| `ProbePartialTextureUploads`, `ProbeNonLocalTextureMemory` | 0x4cab00, 0x4ca5a0 | near miss 0.826; ProbeNonLocalTextureMemory exact | Emu cases `pcvideocard_probe_partial_uploads` and `pcvideocard_probe_nonlocal` (replay mode, fake COM objects) agree in 600 of 600 runs each. Runs in the hardware test on a fresh profile. |
| `Game` constructor, init, slot 2, render | 0x467990, 0x467b70, 0x467af0, 0x467eb0 | exact | |
| `Game::Tick` | 0x4685d0 | strict exact | Inline-asm `rdtsc` as in retail ([INLINE_ASM.md](compiler/INLINE_ASM.md)). Emu: 400 runs, 0 mismatches. |
| `ResourceManager::AddArchive`, `FileStream::Read` | 0x4e9030, 0x461640 | near miss (0.931) | Emu cases `resource_add_archive` and `filestream_read` agree with retail (800 runs each). Every asset goes through these. |
| `KrustyUI::Create`, `UIDialog::Tick` | 0x4988a0, 0x46ef00 | exact | |
| `ReadDialogResource` | 0x46a920 | bring-up 0.967 (16,120 B) | Every menu screen. Emu: 0 mismatches. |
| `MainDlg::HandleEvent` | 0x44b200 | bring-up 0.992 | No emu case; the instruction review finds only stack layout and register differences (bring-up review). |
| `SPRaceInfoDlg::HandleEvent`, rider dialogs | 0x4507a0, 0x4d72c0, 0x4f8820, 0x44fae0 | bring-up 0.966-0.994 | Emu for 0x4507a0; the three rider `Tick`s pass the instruction review (bring-up review). |
| `LeaveMenusForRace`, `LoadingDlg::HandleEvent` | 0x4536e0, 0x451020 | exact | |
| `EventManager::LoadEvent` | 0x45cb70 | exact | |
| `LoadEventObjects` | 0x4de590 | bring-up 0.985 | Emu: 0 mismatches. |
| `Terrain::Load` | 0x5059d0 | near miss 0.985 | Emu: 0 mismatches, but 42 of 60 retail runs took the fail path. |
| `Terrain::PrepareGeometry` | 0x507610 | bring-up, unscored (unbound) | Has an emu case. |
| `BaseQuarryEvent::PrepareGeometry` | 0x4e14a0 | exact | Emu: 0 mismatches. |
| `EcoSystem::GenerateObjects` | 0x459ce0 | bring-up 0.914 | Uses a private `NormalDistribution(100)` in place of the retail shared one. |
| `BikeRace::Create` | 0x417ed0 | exact | Emu: 0 mismatches. |
| `BikeRace::CreateRacers` | 0x419970 | bring-up 0.999 (13,428 B) | Emu case `bike_race_create_racers` (replay mode) agrees with retail in 400 of 400 runs, all 19 load paths reached. |
| `LoadBike` | 0x4079c0 | bring-up 0.987 | Emu: 0 mismatches. |
| `EventManager::Tick`, `BikeRace::Tick`, `KrustyBike::Tick` | 0x45f200, 0x41d2b0, 0x4977a0 | exact | |
| `KrustyBike::SimulateFrame`, `Vehicle::SimulateFrame` | 0x496790, 0x52a940 | near miss 0.999, 0.998 | |
| Bike AI | 0x40eca0, 0x414370, 0x517340 | bring-up 0.957, 0.951, 0.842 | 34,965 B unit. |
| `Scene::Tick` | 0x4eab00 | exact | Emu `scene_tick`: 800 runs, 0 mismatches. |
| Visibility walk, `TestBox` | 0x481de0, 0x52f570 | near miss 0.733, bring-up 0.796 | Decide what is drawn. `TestBox`: emu case `visibility_testbox` (item 9; D3DIMSoultreeShadow now calls it directly). |
| `LightVertices` | 0x49e4a0 | bring-up 0.754 | Its low score comes mostly from the inline-asm rounding helper. Emu cases agree with retail on every reached branch (item 9). `TransformPoints` 0x4a1b00 is now strict exact. |
| `DrawCurrentLod` | 0x440f30 | bring-up 0.901 (7,851 B) | Reads a local retail leaves uninitialised; source sets it to 0. |
| Particles, projected shadow | 0x4bac60, 0x4db8c0, 0x4dbd30, 0x4dc2b0 | bring-up 0.712; near miss 0.738-0.837 | |
| Texture creation and copies | 0x4c69c0, 0x4c7b40, 0x486170, 0x50c960, 0x50dad0 | near miss 0.867-0.957 | Emu cases for creation and copies (item 7). The two repacks (0x50c960, 0x50dad0) pass the instruction review (bring-up review); they have no emu case. |
| Pixel converters | 0x4d0d40, 0x4cea10, 0x4ce5f0 | bring-up 0.418-0.715 | 8-bit and half-size texture paths. |
| HUD, radar, scoreboard | 0x51c720, 0x48d1e0 | bring-up 0.867-0.973 | `DrawTrackOutline` (0x51c720): emu case `radar_draw_track_outline`, 600 of 600 runs agree. |
| `PCRenderTarget::Clear`, `AdvanceFrame`, `RenderPost3D` | 0x4c5510, 0x4e8cc0, 0x46f320 | exact | |
| Podium, last-race dialog, replay | | bring-up 0.967-0.986 | The podium ran live on 2026-12-25; the last-race dialog (pro circuit only) and the replay never have. |
| Multiplayer dialogs and session | | bring-up 0.964-0.997 | Never exercised live; lobby is stubbed by the shim. |

No step is missing. In the audit build, bring-up units covered 129 scored
functions (223,846 B, of which 33,566 B are identical), and 117 non-identical
functions (135,862 B) came from reviewed near-miss sources outside the
bring-up units.

### Bring-up review

On 2026-11-16 build `build-kjdvaspt` linked 232 bring-up symbols
(by binding). 159 had a clean differential case or a calibration
case. The other 73 were checked:

- **16 bodies with their own logic** are reviewed below: 7 by new differential
  cases (0 of 4,200 runs differ, every probe reached), 1 strict exact and 8
  by reading the instruction diff against retail.
- **46 forwarders** call a canonical or retail body (checked in the linked
  exe: each built body calls out). Their only risk is argument order and
  type conversion. One (`TireNode::LocalToWorldDirection`) has a case; the
  rest are not reviewed one by one.
- **11 aliases** are folded by the linker onto one of those forwarders.

| Body | Retail | Review |
|---|---|---|
| `RadarOverlay::DrawTrackOutline` | 0x51c720 | Case `radar_draw_track_outline`: random track graphs (rings, open chains, links, pre-flagged nodes), modes 0-3; 600 runs. |
| `InlineShock::ClampAndStep` (then the bring-up `BikeQ::ClampAndStepAlong`; BikeAI now calls Shock.cpp's body, which the case checks) | 0x4fa090 | Case `shock_inline_clamp_and_step`; 800 runs. |
| `RotatingShock::ClampAndStep` (then the bring-up `BikeQ::ClampAndStep`; now Shock.cpp's body) | 0x4fa8b0 | Case `shock_rotating_clamp_and_step`, non-finite angles included; 800 runs. |
| `Vec3Normalize` (CollisionVec3) | 0x5087b0 | Case `collision_vec3_normalize`, unit and zero vectors; 800 runs. |
| `TireCross`, `ShockScaleCall` | 0x515600, 0x5015b0 | Cases `tire_cross`, `shock_scale_call` (forwarders; a swapped operand order is caught in 63 of 100 runs); 400 runs each. |
| `LocalToWorldDirection` (TireNode view) | 0x4fd5c0 | Case `tire_node_local_to_world_direction`; 400 runs. The drawing function's view and its case `soultree_local_to_world_direction` were retired: D3DIMSoulTree.cpp calls the SoultreeObject body directly. |
| `Vec3::operator-=` | 0x413160 | Strict exact (33 of 33 bytes). |
| `MainDlg::HandleEvent` | 0x44b200 | Instruction review: the frame is retail's 0x6c4 (0xc64 until the profile-delete buffers moved into their block, 2026-12-07); retail keeps the constant 1 in `edi`, and swaps the operands of one 16-byte `repe cmpsd` equality test. |
| `MPRaceInfoDlg::HandleEvent` | 0x4513a0 | Instruction review: register choice, and one reload of `LpGame+0x570` with no store or call in between. |
| `PCCentralBikeRiderDlg::Tick`, `MPBikeRiderDlg::Tick`, `SPBikeRiderDlg::Tick` | 0x4d72c0, 0x4f8820, 0x44fae0 | Instruction review: in the by-value `Vector3` copy to the camera, one store to the outgoing argument area moves past a load from the source vector. |
| `EcoSystem::WriteListing` | 0x458da0 | Instruction review: base and index swapped in four address operands. |
| `ManagedTextureGroup::RepackWholePages` | 0x50c960 | Instruction review: stack slots (frame 0x78 against 0x80); register choice in the `Contains` loop; the `plannedLevel` store moves past two loads from `groupManager`; the levels loop rereads its bound, while retail loads it once (the loop writes only the stack). |
| `ManagedTextureGroup::RepackWithPartialBlits` | 0x50dad0 | Instruction review: the dead `dropped = 0` store sits before the empty-list return; two `+0x38` loads and one argument push are reordered. |

Planted bugs are caught: `>=` in the shock's `extending` test (40 and 46 of
200 runs), the wrong hit coordinate when the outline re-enters the map (62 of
200), swapped cross-product operands (63 of 100).

Instruction review covers the aligned code only. Switch tables are unresolved
relocations in the candidate, so their targets were not compared. The cases
check one function at a time on random and edge inputs, not integrated play.

#### Near misses without an emu case

`linked_accuracy.py` on `build-kjdvaspt` finds 189 non-identical bodies; 21
(29,020 B) have no `tools/emu_cases` module. Each is accounted for:

- 8 are reviewed above or in item 14: `MainDlg` and `MPRaceInfoDlg`
  `HandleEvent`, the three rider `Tick`s, both repacks and
  `BaseQuarryEvent::PrepareGeometry`.
- 10 have native tests that run the candidate against the retail body
  (`VC6_ROOT` and `MCM2_EXE` required; all 10 pass, none skipped):
  `BackgroundImage::GetDc` (`test_background_dc_behavior`), `GetDXVersion`
  (`test_device_setup_behavior`), `UIEditBox::Draw` and `OnChar`,
  `GUIUser::SetPointerDevice`, `UIListBox::ButtonDown`,
  `MediaControl::Open`, `UIMultiState::Draw`, `Overlay::RestoreRect`,
  `RecordExceptionInfo` (since strict exact, with emu case
  `record_exception_info`).
- `CollisionObject::~CollisionObject` (0x432000) matches all 218 retail
  bytes when compiled alone. The `KrustyBike` vtordisp thunk (0x497c30)
  matches its 8 bytes; retail's 67-byte extent runs on into the padding and
  the deleting destructor after it.

### Blockers and risks, ranked

1. **Long play is untested** (C). The 2026-12-22 runs cover boot, menus, short
   races and leaving them, and 2026-12-25 one finished solo race and its podium;
   not a finished race against AI riders, replays or multiplayer.
2. **Bring-up bodies are approximations** (C for the scores and the per-function
   checks, P for integrated behaviour). Every bring-up body now has a
   differential or calibration case or an instruction review, or is a
   forwarder (see [Bring-up review](#bring-up-review)). The best-guess candidate
   sources are reviewed too (item 14). What is untested is how they behave
   together over real races.
3. **Near misses without an emu case** (C): of 189 non-identical bodies, 21
   have no `tools/emu_cases` module. Each has a native retail test, an
   instruction review or a byte match, or is a documented adaptation (see
   [Near misses without an emu case](#near-misses-without-an-emu-case)).
4. **Low-score render bodies** (C for scores): the visibility walk, particles,
   projected shadow. The pixel halvers, `TransformPoints`, `LightVertices` and
   `TestBox` agree with retail in differential cases (items 8 and 9). A wrong result here shows as missing or miscoloured geometry, not
   as a crash. The 11-05 frames look right for one camera on one track (S).
5. **Environment** (C): the shim accepts the demo's hash, or a source build
   whose `mcm2.map` beside it names the exe's link timestamp (S: built, not
   yet run); the game exits within a
   second under RDP or a disconnected session, as retail does; the EULA must
   be accepted by the user; registry values must exist.
6. **Placeholder globals and guessed initial values** (C that they exist, P
   for effect): `g_visibilityClipper` (defined in `VisibilityQuadTree.cpp`)
   points at an empty static (retail gives no size or type, see
   `VISIBILITYQUADTREE.md#shared-visibility-clipper-pointer`); the KrustyBike stall thresholds
   and trick tables are file-local copies; `k = 0` in `DrawCurrentLod`.
   `audit_bindings.py` lists 47 `data/unknown` names no object defines and 63
   placeholders (CRT helpers only, benign).
7. **Crash sites from 10-30 to 11-05 builds are not re-verified** (C that
   they occurred): `work/run/srcbuild/errorlog.txt` holds 16 access
   violations, the last at 20:01 on 11-05, before the good run.
8. **No headless entry** (C). The only unattended route is `MCM2_AUTORACE`
   through the shim on a real desktop.
9. **Timing** (S): closed. `Game::Tick` and the profiler calibration are
   strict exact, RDTSC included.
10. **Resources** (C): closed on 2026-12-07 for a build given a game copy,
    whose `.rsrc` equals retail's. Without one the exe has no icon or version
    info. Cosmetic.

### Worklist

| # | Item | Effort | Why |
|---|---|---|---|
| 1 | User runs the current build with `MCM2_AUTORACE` (test plan below). | 10 min | Turns blocker 1 into a fact either way. |
| 2 | Done: `tools/record_run.py` writes `run_record.json` into the run directory (exe hash, matching build, its commit and dirty flag, last session, frames, error-log changes); `build_game.py` now records the commit in `report.json`; `BUILDING.md#building-the-game-from-c` cites the last record. | - | Stops the run status drifting from the tree. |
| 3 | Done: `pcvideocard_create_mode_surfaces` (budget threshold, negative and overflowing budgets), `pcvideocard_probe_nonlocal`, `pcvideocard_probe_partial_uploads` and `pcgame_profile_displays` (replay mode with fake DirectDraw, surface, display and registry vtables) agree with retail in every run, all probes reached. Planted bugs are caught: a `>=` budget test (66), the wrong caps bit (98), a 32-pixel tile step (100), a changed error code (44), nine textures instead of ten (56), a misspelt registry key (274). Callee results are modelled, not run. | - | Start-up bodies whose failure ends the process silently. |
| 4 | Done: `tools/emu_cases/filestream_read.py` (buffered, encoded, wrapped and short reads) and `resource_add_archive.py` (replay mode: header, growth, merge, realloc failure, unwind) agree with retail in 800 of 800 runs each; planted bugs are caught. Both bodies had earlier native differential checks (docs/FILESTREAM.md, docs/RESOURCEMANAGER.md). | - | Every asset load depends on them. |
| 5 | Done: `tools/emu_cases/bike_race_create_racers.py` (replay mode) covers the rider archive, replay ranking, the pro circuit career, single player, ghost, AI (event and random skill) and network loads (local, remote players, remote and host AI). It agrees with retail in 400 of 400 runs, all probes reached; a planted grid-position bug gives 47 mismatches in 200. The behaviour is confirmed against these modelled inputs only: callee results are replayed, not run. | - | Largest bring-up body on the race path. |
| 6 | Done: `terrain_load` models mostly well-formed `.trn` files, so 440 of 600 runs load (was 184), and every failure exit keeps runs (no stream, bad tag or version, palette failure, truncation, null allocation). New probes cover the tag and header checks, palette creation and the loaded exit; a 0x200 width exercises the `width == 0x100` test. 600 of 600 runs agree with retail. Planted bugs caught: height-field argument (434), `>=` width test (46), bounds padding (280), quality default (468), block seek (448). Callee results are modelled, not run. | - | The case used to pass mostly by failing early in both builds. |
| 7 | Done: `texture_create_surface` (shared and mip surfaces, the format fallback lists, DirectDraw creation, palette, conversion, mip build, colour key and render states), `texture_copy_rect_to` (BltFast and the 8/16-bit table paths with real pixels), `texture_clone`, `cache_texture_copy_mip_levels` (mip chains of real depth) and `gui_copy_screen_to_texture` (the captured and dimmed pixels at 1-4 bytes) agree with retail in every run, all probes reached. Planted bugs are caught: a wrong fallback format (40), swapped address states (20), `||` in the mip count (112), a halved-twice rect (486), a `>=` level walk (152), the wrong dim mask (98) or checkerboard phase (58). Retail calls GetCaps through null for a mip-mapped 888/8888 texture (no DirectDraw fallback on that path); the cases avoid that input. Callee results are modelled, not run. | - | Texture corruption is hard to spot by eye. |
| 8 | Done: the converters already had cases (`convert555_to8` 0x4d0d40, `halve565` 0x4cea10, `halve555` 0x4ce5f0; 40-60 runs in the suite). Against the game build object they agree with retail in 2,000 of 2,000 runs each (`-n 2000 --seed 7`): random full 16-bit pixels, every filter path (packed, keyed with all-key blocks, rounded) and random 32 KiB index tables. Not exhaustive: sizes stay small (halvers up to 8x8 output, the converter 8-40 pixels wide, as its caller passes multiples of eight). | - | Pure functions with the lowest scores. |
| 9 | Done: emu cases cover `TransformPoints` (0x4a1b00), `VisibilityClipper::TestBox` (0x52f570) and `LightManager::LightVertices` (0x49e4a0) with its three workers, plus linked forwarders (`shadow_clipper_testbox`, `shadow_transform_ortho`; the `light_manager_light_vertices` forwarder case went with the forwarder, 2026-11-28, and `grid_light_vertices` covers the body). They reach every retail branch edge but one the caller rules out (0x49f99c), with no mismatch in 300-400 runs per FPU control word against the game build and `--compile`. `grid_light_vertices` now reaches the term-array regrow path (allocators stubbed at 0x4a2e20/0x4a2e60, with failures) and the exact-unit-length branches; `visibility_testbox` adds boxes on the clip planes, which moved the centre-test boundary mutants from uncaught to caught. Every planted bug is caught except two that compile to identical code. The low scores hide no behaviour difference found so far. | - | Decide whether low scores hide behaviour differences. |
| 10 | Frame comparison: the same `autorace.bin` on retail and source build, compare frames at fixed times. Retail can now load it: the runtime ports `AutoRaceTick` (item 11), and with the fixed clock both builds reach the race on a fixed frame. | 1 day, needs user runs | First whole-program check of rendering and physics. |
| 11 | Built, not yet run. With `MCM2_STATE_LOG=1` the runtime (`runtime/d3drm/replay.c`) writes `statelog.txt`, one line per presented frame: menu, race clock and each racer's position, velocity, speed, laps, gates, place and total time as raw float bits. `MCM2_FIXED_CLOCK=<ms>` makes the game clock and every `srand` seed repeatable. Retail runs a port of `AutoRaceTick` (`MCM2_AUTORACE_PORT=1` uses it on a source build too). `tools/compare_state_logs.py` aligns two logs at the first race frame and names the first field that differs. `tests/test_runtime_replay.py` checks the retail addresses against the bindings and every offset with VC6 `offsetof`. | - | Cheaper and stricter than images for physics and AI. |
| 12 | Re-run the old crash scenarios and map any new EIP. | 1 h of user time | Closes blocker 7. |
| 13 | Done, except the clipper object: `g_SharedNormalDistribution` (0x56ece0) is defined in `NormalDistribution.cpp`, whose `__FILE__` string follows it in retail `.data` (VC6 lays them out in that order); `Group4_EcoBridges.cpp` is gone. The visibility box strip is one D3DLVERTEX-shaped array, so the constructor's 0x2000ffff colour reaches DrawBox's lines as in retail (constructor 0x52d340 and DrawBox 0x52e1f0 stay exact). The 5,000-entry grid texture tables fill retail's gaps exactly. `g_visibilityClipper` stays an empty static: retail gives no size or owner. | - | Removes known layout differences. |
| 14 | Done: all 19 are reviewed. BuildFaceGeometry was already strict exact and moved into cubedraw.cpp. 35 differential cases over the other bodies (one new, `halve8`) re-ran clean, 0 of 8392 runs differ. PrepareGeometry (the debug Atmosphere page) differs only in register choice and one independent move (docs/BUILDING.md#best-guess-review). | - | No candidate source is best-guess any more. |
| 15 | Done: `static_initializers.py` answers `GetVersionExA` and the other imports the game object's initializer calls (directory, IMM32, drives, locale, registry, CRT TLS) with fixed values. All initializers run in both images; 11 more data bindings compare and match, among them the trig tables and `g_TrackGameInstance` (docs/REBUILD_GAPS.md). | - | Completes the static-initializer check. |
| 16 | Done (2026-12-07): `build_game.py` rebuilds the icon from the user's game copy in the build directory (it is never committed), compiles `src/krusty2/mcm2.rc` with VC6 RC and links the `.res`. The `.rsrc` equals retail's ([BUILDING.md](#resources)). | - | Icon and file properties. |
| 17 | Done: VC6 LIB writes no import by undecorated name from a `.def`, but VC6 LINK reads one (WINNT.H `IMPORT_OBJECT_NAME_UNDECORATE`), as in the SDK's import libraries. `build_game.py` sets that name type on the `.def` entries given as `name@N @hint` without NONAME; the hint stays. `DirectInputCreateEx` and both `blade.dll` imports are now by name with retail's hints; the whole import table equals retail. Built and audited, not yet run. | - | Removes a machine-specific ordinal. |
| 18 | Done (not yet run): the shim turns its hooks on for a source build when the `mcm2.map` beside it carries the exe's PE link timestamp (`Timestamp is` line; equal in the last three builds, retail differs). A stale map does not count. `MCM2_FORCE_RUNTIME` stays as an override. | - | Drops `MCM2_FORCE_RUNTIME` from every run. |
| 19 | Partly done (2026-12-25): four laps by hand, the podium and the return to the menu. Left: the replay. | 10 min of user time | The replay has never run in a source build. |
| 21 | Done: every bring-up body without a case was reviewed: 7 new emu cases, 1 strict exact, 8 instruction reviews, 46 forwarders (one with a case) and 11 folded aliases (see Bring-up review). | - | Closes the per-function part of blocker 2. |
| 20 | Done: whole-program emulation is out of scope (see Out of scope). | - | `blade.dll`, DirectDraw and COM make a unicorn boot impractical; per-function replay cases give the coverage. |

### Out of scope

Whole-program emulation: booting either exe under unicorn to a race. The boot
path loads `blade.dll`, creates DirectDraw, Direct3D and DirectInput objects
through COM and pumps a window message loop; emulating that means modelling
those libraries rather than checking the game. Coverage comes from the
per-function `tools/emu_cases` (replay mode answers the COM and callee calls),
the static-initializer run, and live runs on the user's desktop.

### Runtime test plan (the user runs these)

Preconditions: `query user` shows an Active console session, not RDP. Game
closed. Staged directory `work/run/srcbuild` holds the demo data and the
runtime DLLs.

1. Copy the latest build's `mcm2.exe` and `mcm2.map` (`work/game-build/latest.json`
   names its directory) into `work/run/srcbuild`, and install the current shim with
   `python runtime/build.py --stage work/run/srcbuild`. Move the old
   `frames`, `errorlog.txt` and `mcm2_runtime.log` aside.
2. Run with `MCM2_AUTORACE=1 MCM2_AUTORACE_EXIT=120`. The log should say
   `source build (its mcm2.map matches); hooks on`; if it says the build is
   unknown, add `MCM2_FORCE_RUNTIME=1` and report it.
   `autorace.bin` already exists there, so the saved event loads on its own.
   Accept the EULA and the hardware-test box.
3. Run `python tools/record_run.py`, then read `mcm2_runtime.log`,
   `autorace.log`, `errorlog.txt`, `frames/*.bmp`.

| Outcome | Meaning | Next |
|---|---|---|
| Title, loading bar, race with rider, terrain, HUD; menu after 120 s; clean exit. | Current build matches the 11-05 result. | Items 10, 11, 19. |
| Process ends about 1 s after `DirectDrawCreateEx`, no error log. | Session or display mode, as retail under RDP. | Check the session; run the retail demo in `work/run/demo` the same way. |
| "Installation error. Please reinstall". | Registry values missing. | See `runtime/README.md`, start-up requirement 3. |
| Exit right after `SetDisplayMode`. | `CreateModeSurfaces` or the display profile. | Item 3; check `DriverInfo` values. |
| Access violation in `errorlog.txt`. | Map the EIP through the copied `mcm2.map`; note the function and whether it is bring-up. | Emu case for that function. |
| Stays on the loading screen or backdrop remains behind the HUD. | Load did not finish or no colour clear. | Turn the sky cube off or force `clearTarget`; see "Loading dialog close path" in `BUILDING.md#building-the-game-from-c`. |
| Race runs but geometry, textures or lighting look wrong. | Render stand-ins (blocker 4). | Same event on retail; items 7-10. |
| Rider does not move or AI stands still by hand. | Input acquire, or KrustyBike and AI bodies. | Compare with retail; item 11. |

#### Comparison runs (items 10 and 11)

Run these after the run above has written `work/run/srcbuild/autorace.bin`.
Each run uses the same variables and the same saved event:

    MCM2_AUTORACE=1 MCM2_AUTORACE_EXIT=60
    MCM2_FIXED_CLOCK=16 MCM2_STATE_LOG=1 MCM2_AUTO_EULA=1

1. Stage retail with `python runtime/build.py --stage work/run/demo` and copy
   `work/run/srcbuild/autorace.bin` into `work/run/demo`.
2. Run retail twice. After each run, copy `statelog.txt` aside (`retail1.txt`,
   `retail2.txt`) and run
   `python tools/compare_state_logs.py retail1.txt retail2.txt`.
   "identical race frames" means the fixed clock makes a run repeatable.
   Otherwise the first differing frame shows where something else varies
   (another thread, input or a timer the clock does not cover). Report it
   before comparing builds.
3. Run the source build in `work/run/srcbuild` with the same variables, then
   `python tools/compare_state_logs.py retail1.txt work/run/srcbuild/statelog.txt`.
   The first differing field (racer, quantity, frame) is where the
   reconstruction's physics or AI leaves retail.

Then, without `MCM2_AUTORACE`: start Voodoo Basin and Donner Pass from the
menus, ride a full lap, bail out once, finish, and leave through the podium.
Note the first screen that differs from retail.

The `ui\*.dtm` and `HT2_WireSeg*.col` open failures in the log are normal;
the retail log shows the same.
