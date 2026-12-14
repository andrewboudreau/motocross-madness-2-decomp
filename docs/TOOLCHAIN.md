# Build and private inputs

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

[CRT object matching](VC6_CRT_ATLAS.md) corroborates toolchain family and linked
runtime. [Function matching](VC6_MATCHING.md) constrains compiler profiles;
original per-file switches are not established by a matching banner.

## Pre-push checks

`make prepush` (`PYTHONPATH=. python tools/prepush.py`) runs the pre-push
routine in order and stops at the first failure, with one PASS, FAIL or SKIP
line per step: `tools/static_check.py`, which includes the
[style ratchet](STYLE_LINT.md), the [doc ratchet](#doc-lint) and the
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
and the page what `--page` writes.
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
symbol of a nonexact body the unit links), the census objects (`unit`) and
the "Extent:" ranges quoted in `docs/*.md` but REBUILD_GAPS.md. The notes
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
  first use, there merged with its first assignment.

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
do-while (taken) keeps a contradicted loop bottom (`jge out; jmp back`
against retail's `jl back; jmp out`) beside retail's prologue and cached
0x10 and 0x1e0; every `for` or `while` form with the match's actions in
the loop gives the bottom without ebp or the cached 0x1e0, and a `for`
that only finds the mode has both but tests `i` again after it
([PCVIDEOCARD.md](PCVIDEOCARD.md#pcvideocardprobenonlocaltexturememory)).
Strict bytes in place, which alignment cannot fake,
fell in five of the six not taken and rose in both taken (66 -> 430 and
962 -> 972): a census gain with fewer strict bytes is suspect.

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

- `frame_search.py` runs VC6's slot rule ([VC6_FRAME_LAYOUT.md](VC6_FRAME_LAYOUT.md))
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
today's source-shape levers of [VC6_MATCHING.md](VC6_MATCHING.md), the VC6_*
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
