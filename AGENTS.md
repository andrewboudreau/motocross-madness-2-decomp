# Agent workflow

## Objective and evidence

Reconstruct readable C++ that reproduces retail MCM2 x86 under VC6 SP3.

1. Confirmed: literal RTTI/source strings, COL/vtable addresses and offsets,
   target bytes, PE/import metadata, decoded direct instruction behavior.
2. Strong inference: repeated offsets, parsed base relations, canonical compiler
   artifacts, source attribution supported by independent context.
3. Provisional: semantic names, unproven C++ types/signatures and TU ownership
   inferred only from proximity.

Never silently promote inference to confirmed evidence. Preserve multiple and
virtual inheritance, secondary object offsets and adjustor thunks. A type can
have several vtables; always use `object_offset`. Shared tiny addresses alone
do not prove method identity. Prefer UnknownVirtualSlotN/field_0xNN names.

## Work loop

Start with `make status`, [setup](docs/BUILDING.md),
[the last handoff](docs/HANDOFF.md) and
[current matches/next targets](docs/MATCHING.md).

1. Select a target with defensible VA and extent. Inspect RTTI/slot, inheritance,
   source hints, destructor/thunk and vptr-write evidence before naming it.
2. Use `analysis/class_dossiers.json` as a join view, then trace claims back to
   `rtti_classes.json`, `vtables.json`, `vtable_overrides.json`,
   `class_layout_hints.json`, `deleting_destructors.json`, `vtable_thunks.json`,
   `vtable_write_xrefs.json` and `source_xrefs.json`.
3. Keep uncertain candidates in `samples/`. Reconstructed source belongs in
   the flat `src/krusty2/`, as retail compiled every unit from one folder. A
   unit takes its retail name only with strong ownership evidence; the unit
   manifest (`config/units.json`) lists unconfirmed names as provisional.
   `src/sdk/` stands in for SDK headers and is not original source. Runtime
   aids that only the game build compiles go in `src/bringup/*.cpp` (none
   now). Once a unit is established, nonexact bodies move into it in retail
   order with a `//! nonmatching` tag and an entry in its unit doc
   ([SOURCE_STYLE.md](docs/SOURCE_STYLE.md)) ([UNITS.md](docs/UNITS.md)).
   Filename-only skeletons belong in ignored `generated/`.
4. Compile with authentic VC6 SP3 and compare all bytes with relocations resolved.
   Clang is an ABI/code-shape check, not the historical compiler authority.
5. Calibrate flags before distorting readable source. Inline assembly is
   allowed only where retail's bytes show the original source had it (for
   example the fld/fistp helper in [INLINE_ASM.md](docs/compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)):
   write it as readable `__asm` mnemonics, record the evidence, and verify it in
   the emulator. Match it first; make it more readable later. Never use asm for
   ordinary compiler output, and no `_emit`, copied machine-code arrays, .byte
   directives, naked functions without prologue evidence, or matching-only
   linker tricks. Do not trim function extents to the requested target length.
6. Regenerate the function manifest/dossiers/queue after adding candidates.
   The legacy queue does not ingest VC6 reports; consult the actual matrix.
7. Run the affected checks and publish completed, validated slices to main.
   Fetch remote changes first and preserve unrelated local work.

```bash
python3 tools/find_class.py UIControl
python3 tools/discover_easy_targets.py --class UIControl
python3 tools/nearest_source.py 0x4703c0
make static-check test
make vc6-gate VC6_ROOT="$VC6_ROOT"
make vc6-profile-matrix
```

Do not hand-maintain trivial generated accessor probes. `make easy-smoke-vc6`
regenerates and checks them; a failure is compiler/profile evidence first.

## Category and library evidence

Read the [categories](docs/EVIDENCE.md#allocation-categories-and-source-navigation) and
[provenance](docs/EVIDENCE.md#code-and-library-ownership) sections of EVIDENCE.md.
Categories describe accounting contexts, not exclusive source/class ownership.
Inspect literal selectors, source-reference instructions and non-inherited
primary RTTI slots. Do not propagate labels to callees, sibling methods, derived
classes or whole files. Mixed-category orchestration remains many-to-many.
External references are context until independently checked against retail.

## Private inputs and verification

Never commit VC6 binaries/headers/libraries, game data, generated objects,
signed bundle URLs or tokens. Use the verified installer and wrapper in
[BUILDING.md](docs/BUILDING.md). A static fingerprint is not compiler execution:
readiness requires authentic CL.EXE to emit nonempty i386 COFF. Keep readiness,
byte matching, source quality and library identity as separate claims.

## Repository hygiene

Current docs record facts, remaining uncertainty and reproduction commands.
Remove superseded stage reports, solved speculation and duplicate candidates;
Git history holds the chronology. Route checks through canonical source after
promotion. Retain regression tests that protect matching/evidence behavior.
Generated reports stay in ignored analysis/work directories and must not rewrite
tracked documentation. Do not delete private inputs as routine build cleanup.
