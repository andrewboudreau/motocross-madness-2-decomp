# Source style

Comments in canonical source read like the original developers' (ROADMAP W5,
batch S3). This page gives the voice, the `//!` tags and where everything else
goes. `tools/style_lint.py` checks the parts a tool can check.

## Voice

A comment says what a thing is for in game terms, or why code that looks odd
is as it is. It is short, in the present tense, and has no history. It does
not carry retail addresses, member offsets, slot numbers, hex sizes, stack
offsets, match status, scores, forms tried, evidence tiers or pointers to
analysis files: tools hold those, and the docs hold the rest.

```cpp
// before
float elapsedSeconds;  // RaceStatus.cpp 0x004e62d0 adds it to 60 times +0x70
int collisionEnabled;  // 0x00438e8b: when 0, 0x00438e70 clears hasContact and returns 0 without querying; Configure stores its 3rd argument here; ctor sets 1
// after
float elapsedSeconds;  // and the seconds into the current minute
int collisionEnabled;  // 0: QueryCollisions finds nothing
```

```cpp
// before
// 0x00432260 (cdecl): relative frame of m1 between two other frames.  Expresses m1 in the
// frames m2 and m3 (t = m1 * inverse(frame)) and returns the transform between those two
// results.  Which of the two temporaries is the "from" side is read from the push order of
// the final 0x00432180 call and is tier 2; the geometric meaning is tier 3.
// ... eight more lines: why two products are written out, "Near miss (441/458)", forms tried
void CollisionRelativeFrame(Matrix4* out, const Matrix4* m1, const Matrix4* m2, const Matrix4* m3)
// after
// Expresses m1 in frame m2 and in frame m3 and returns the transform that takes
// the first result to the second.
//! nonmatching -> COLLISIONOBJECT.md#collisionrelativeframe
void CollisionRelativeFrame(Matrix4* out, const Matrix4* m1, const Matrix4* m2, const Matrix4* m3)
```

A comment over a group of definitions may introduce them in game terms
(CollisionObject's hull tests and model tests). Comments inside a body stay
when they say what a line does (`// not used`, `// a static mesh: no test`).
Notes about the code VC6 emits leave the body: they become the function's tag
and its doc entry.

## Tags

`//! kind[: note] [-> DOC.md#anchor]`, on the line before the definition (after
its comment), at most one per definition.

| Kind | Use | Note and link |
|---|---|---|
| `nonmatching` | a linked body that is not byte-exact | no note; the anchor holds status, score, diagnosis and forms tried |
| `codegen` | a source shape kept because it gives retail's code | a few words; the explanation is in the linked doc |
| `retail-quirk` | code that looks wrong or redundant but retail has it | what is odd; a link when there is more to say |
| `order` | a definition whose place in its unit is not retail's, or is unknown | why; `UNITS.md#definition-order` |
| `asm` | inline asm where retail shows the original had it | the site's entry in [INLINE_ASM.md](compiler/INLINE_ASM.md) |

### Which kind

- One tag per definition, by precedence: `nonmatching`, `asm`,
  `retail-quirk`, `codegen`, `order`. The winner's doc entry covers the
  others (SetTransform is nonmatching and has codegen shapes; GetWorldBounds
  and QueryCollisions are quirks with codegen shapes; Halve555's entry links
  its compiler/INLINE_ASM.md site), and a quirk or a codegen shape inside a
  nonmatching function goes under that function's entry.
- A tag comes from what a source comment said; none is invented from the docs.
  An exact function whose source had no note gets no tag, even when its doc
  entry records forms that mattered.
- `nonmatching` replaces `// Not exact`. A nonexact function that had no
  status comment gets one too, and its entry a freshly measured score.
- `retail-quirk`, when retail has it: an override that only calls its base, or
  one that skips a level (VCRDlg::OnControlPress calls GameObject's, not
  UIDialog's); a result computed and never used; text formatted and never
  shown; a field or flag never written; two identical arms (with a short note
  in the body as well); an empty destructor that leaves a resource open
  (SceneArchiveFinder's).
- `codegen` covers declarations as well as definitions: an unused declaration
  kept because removing it changes code; a member whose type is kept for the
  bytes (TrackGame's `gateCount`, whose float use is a cast in another file;
  Camera's `viewport`); a pure virtual placed before the destructor to keep
  the vtable's order; a struct kept only for its shape (the tag goes on the
  struct when it has no constructor); a header kept apart (DemoDlg.h,
  DialogEventKind.h); a group of declared-only call views (one tag).
- `order` covers an identical-code fold whose surviving body lies outside the
  unit's range (`order: an identical-code fold, so its place is unknown`); a
  fold whose body lies inside the range is where retail has it and takes no
  tag. It also covers a definition placed by its linkage (AgeManager's
  comparator is not static, which would move it; `-> UNITS.md#rules`)
  and one placed early because a later definition needs its declaration.
  A unit with no span in `config/units.json` (one that holds only folds or data) has no
  range, so every fold it defines takes the tag. Vtable order is `codegen`,
  not `order`.
- `asm` goes on a definition containing `__asm`. Callers of the fistp helper
  ([INLINE_ASM.md](compiler/INLINE_ASM.md#inline-asm-float-to-int-helper)) get none.

### Where a tag goes

- A function's tag goes at its definition, not at a header declaration. Other
  header declarations keep a short description and no tag; the full
  description is at the definition. A declaration that is never used or never
  defined, and changes no code, keeps a plain comment.
- A macro, global or file-scope helper kept for the bytes takes its tag on the
  line before its definition (`#define` too); adjacent ones share one, whose
  note says "these two" or "these three". A header inline defined after its
  class takes its tag there; one defined in its class for the code's shape
  takes it at that in-class definition.
- An inline helper that exists for a shape (a written-out copy of an
  out-of-line function, a by-reference variant) gets its own `codegen` tag. A
  helper or macro that exists for one function's shape links that function's
  entry, or a group entry ("Helpers", "The vector constants"); a helper with
  its own explanation gets its own heading.
- Vector constants take a `codegen` tag only when their comment gave a reason
  (an initializer order, a `.data` position); otherwise a plain comment says
  what they are and who reads them.

### Notes and links

- A link names the doc as `<DOC>.md#<anchor>` (docs/ is implied); the anchor is
  the GitHub slug of a heading. A unit doc gives each tagged function a `###`
  heading with its name, so the slug is the lowercased name. A doc that covers
  several classes uses the qualified name (`### UIDialog::NotifyParent`, slug
  `uidialognotifyparent`).
- One anchor per tag. When one entry covers two functions, the second gets a
  short entry that links back; when several definitions share one reason,
  each has its own tag linking a group entry ("The row getters"), unless
  they are adjacent: then one tag, whose note says "these two" or "these
  three", covers them, as it does for adjacent macros. A paragraph
  a tag needs becomes a heading. Headings carry no counts and no status
  suffixes, so their slugs stay put.
- A note stays under about 110 characters.

### Comments

- No function name followed by `(` in a comment: tests find a definition by
  its name and `(`, and a comment can match first. Say it in words ("passes
  the budget to the loader thread"). No comment contains `#include` either:
  tests slice sources by it. A comment about where an include goes gives the
  reason ("the pick ray is a complete CollisionObject").
- A source file starts with `// Name.cpp`, `//` and what the unit is for, even
  when its first line used to be an `#include`. A header in a subfolder names
  itself by file name alone (core/MemTag.h opens with `// MemTag.h`).
  A header's comment goes above
  its `#ifndef` guard, or above `#pragma once` where it keeps one. A comment
  far from what it describes moves to it; one that covers a global and a
  function is split.
- Codegen notes leave function bodies, nonmatching ones included. A short
  "why" stays where the code looks wrong. A note that compared retail with
  VC6 says what the code does instead.
- Comments keep game values (event and timer codes, transition types, `0x7fff`
  for forever) and say sizes and keys in words ("at most 20 characters",
  "Home and End", "Shift+F11"). A hex value that reads as an offset goes into
  words ("all ones after Reset"); flag and FVF constants stay hex. Bit-position
  notes on bitfields go: the declaration order holds the position. A comment
  may name the file or the method that uses a member; slot numbers become
  method names.
- A function-local static written out as file statics (so a fixture can reset
  them) keeps a plain comment saying why.

### Unit docs

- A unit doc has function-name `###` headings in retail order (a constructor
  is `### Constructor`) and, as needed, `## Unit`, `## Data`, `## Header`,
  `## Class`, `## Fields` and `## Functions` sections. One doc may cover a
  header two units share (PHYSICSBODY.md), and a doc covering two units gives
  each its own functions section (PROCIRCUIT.md). A new unit doc is written
  only where no existing doc fits.
- Entries keep dates but not session or wave labels ("an earlier pass" where
  two passes must be told apart), and may point at a `targets.json` note or
  an existing forms-tried section instead of copying it. A doc says where a
  body is today and names no deleted file by path; notes kept from an earlier
  stage say so ("Earlier notes, from when the function was compiled on its
  own"). A doc that said a function is "marked `Not exact`" says it is tagged
  `//! nonmatching`.
- When a source comment and retail disagree, the doc takes retail's value and
  the commit says so. A doc's line quote that was already wrong is corrected
  when it is found.

## Where the evidence goes

Before deleting a comment, decide where what it says lives:

1. A tool holds it (addresses: the bindings and `tools/find_class.py`; offsets
   and sizes: the compiler's layout; slots: the vtables): drop it.
2. It is evidence no doc holds: move it to the unit doc (the existing one, else
   a new `docs/<UNIT>.md`, like [COLLISIONOBJECT.md](COLLISIONOBJECT.md)).
   Status, score and forms tried go under the function's heading there.
   Naming evidence goes to the unit doc's Names section when it has one, else
   to NAMING.md's
   [name evidence from source comments](NAMING.md#name-evidence-from-source-comments);
   a row for the same name is extended, not repeated. Do not copy a fact a doc
   already has; link it.
3. It is history or superseded (sample-file banners, ownership notes the
   `__FILE__` bracket replaced, claims the code contradicts): drop it and list
   it in the commit message.

Docs that quote a moved source line number are updated in the same commit.

## Per file

1. `PYTHONPATH=. python tools/style_lint.py --file PATH` lists the findings.
2. Rewrite the comments, move the evidence, add the tags. Never add or remove a
   declaration: header declaration counts change VC6's register choices
   ([TRACKGAME.md](TRACKGAME.md#status)).
3. Prove it:
   - `PYTHONPATH=. python tools/token_equiv.py --rev HEAD PATH...` reports every
     file equivalent (comments and whitespace only, `__LINE__` uses unmoved);
   - `PYTHONPATH=. python tools/style_lint.py --update` lowers the counts only,
     and `PYTHONPATH=. python tools/static_check.py` passes (regenerate a stale
     STATUS.md with `tools/decompilation_progress.py`);
   - `env -u MCM2_EXE -u VC6_ROOT PYTHONPATH=. python -m unittest discover -s tests`;
   - with the private inputs set, the tests
     `PYTHONPATH=. python tools/tests_for.py --oneline PATH...` lists.
4. One commit per file; a class's header and source may share one. Files are
   CRLF: normalise anything a tool wrote with LF.

## Braces and include guards

Batch S4's layout rules, which two tools apply (dry runs without `--apply`;
`--exclude` leaves files out):

- A function definition whose body runs on past its first line opens its `{`
  on a line of its own, indented like the signature: free functions, members,
  constructors (below the initializer list) and inline members in a class. A
  comment after the `{` stays on the brace's line. A body that opens and closes
  on one line (`int Count() { return count; }`), control blocks, classes and
  initializers keep theirs. `tools/brace_own_line.py` moves the braces the
  `brace-same-line` rule counts; token_equiv proves the result.
- A header is wrapped in `#ifndef NAME_H` / `#define NAME_H` ... `#endif`,
  without `#pragma once`. NAME is the file name in capitals with an underscore
  between its words, no prefix or directory: CameraState.h `CAMERA_STATE_H`,
  Math3D.h `MATH3D_H`, GR_BitString.h `GR_BIT_STRING_H`, VCRfile.h
  `VCR_FILE_H`. The header's comment comes first, the guard right below it;
  `#endif` closes the file after a blank line and carries no comment.
  `tools/include_guards.py` writes and respells the guards. It refuses two
  headers whose NAME would be the same (case ignored), so DebugAlloc.h,
  GameObject.h and MemTag.h keep `#pragma once` beside the `core/` headers of the same names,
  which stay because the number of included files is a compiler input
  ([OPERAND_ORDER.md](compiler/OPERAND_ORDER.md#23-practical-consequences)).
  The directives are tokens, so objproof proves a guard change; it may move a
  unit's RTTI COMDATs, which that section also describes.

## Spellings

Batch S5 spells values as the developers' code did. Three tools find the spots
and rewrite them (dry runs without `--apply`; `--exclude` and `--exclude-from`
leave files out), and objproof proves each pass IDENTICAL:

- A line number passed beside a file name (`new (__FILE__, 2463)`,
  `DebugFree(p, __FILE__, 17)`) is decimal, as `__LINE__` gave it:
  `tools/decimal_line_numbers.py`.
- A null pointer is `NULL`: `tools/null_pointer_constants.py` asks clang-tidy
  which zeros are pointers. A file that uses one before anything it includes
  defines NULL keeps `0` (objproof reports C2065 there).
- A minimum or maximum written out as a ternary is `min(a, b)` or `max(a, b)`,
  in units that see WINDEF.H's macros through windows.h (STDLIB.H defines them
  for C only): `tools/min_max_macros.py`. `a < b ? a : b` is the macro's own
  expression; the swapped forms (`a > b ? b : a` as `min(b, a)`, written with
  `--swapped`) compare the other way once expanded and stay only in units
  objproof finds IDENTICAL. `<=` and `>=` forms are not the macros.
- DirectX, Win32 and multimedia values carry the SDK's names, from the
  `src/sdk/` stand-ins. A name VC98's headers cannot give a unit goes in
  `src/sdk/SdkCompat.h` as a macro with the SDK's spelling and value, in its
  SDK header's group and order, and the unit includes it after `<windows.h>`.
  Never supply an SDK name with a declaration (an enum, typedef or struct):
  the declaration count is a compiler input. Where a number goes to an SDK
  call or is compared with its result, write the name the API fixes
  (`DIENUM_STOP` from an enumeration callback, `WAIT_OBJECT_0 + 2`,
  `SOCKET_ERROR`, `DSERR_ALLOCATED`); leave numbers the API does not name.
  Prove a move over every includer: taking a macro out of a widely included
  header can reorder other objects' RTTI COMDATs, which is why
  PCInputDevice.h keeps DIERR_INPUTLOST, DIERR_NOTACQUIRED and
  GET_DIDEVICE_SUBTYPE under their SDK names
  ([INPUT_DEVICES.md](INPUT_DEVICES.md#get_didevice_subtype)).

## Style lint and its ratchet

`tools/style_lint.py` counts decompilation artifacts and style deviations in
the tracked `src/**/*.cpp` and `src/**/*.h`. `tools/static_check.py` runs it
and fails when a count rises above `config/style_baseline.json`, so the
[W5](ROADMAP.md) cleanups can only lower the counts. The lint only measures; it
never edits source. It needs no compiler or private input and reads the tree in
under a second.

```bash
PYTHONPATH=. python tools/style_lint.py              # the check static_check runs
PYTHONPATH=. python tools/style_lint.py --summary    # totals per rule beside the baseline
PYTHONPATH=. python tools/style_lint.py --file src/krusty2/MPFollow.cpp
PYTHONPATH=. python tools/style_lint.py --update     # lock lower counts in after a cleanup
```

`--json` prints a machine-readable report; with `--file` it carries every
finding. Exit status: 0 when no count is above the baseline, 1 when one is (or
when `--update` would raise a count), 2 for bad input such as a missing or
malformed baseline.

### Rules

Comments, string literals and character literals are split from the code
first (`/* */`, `//` with backslash-newline continuation, escapes). The comment
rules read only comment text; the code rules read only code, with literal
contents blanked. A finding is a line on which a rule fires: a line counts once
per rule however many hits it has.

| Rule | Counts a line with | Examples |
|---|---|---|
| `addr-comment` | a retail virtual address, 0x00401000 to 0x0068ffff, in a comment; bare forms are `00` plus six hex digits, or six hex digits from 4 to 6 that include a letter | `// 0x004a9aa0: applies a kind-0x10 replay delta`, `(vtable 0x0055177c)`, `4ba300/4ba320`, `00527A20` |
| `offset-comment` | a member offset, hex size or vtable slot in a comment | `// +0x20 second contact point`, `this+12`, `[esp+8]`, `(+0)`, a member comment that opens with `0x14`, `0x204 bytes`, `slot 23` |
| `status-comment` | a match status, or a note on what retail or VC6 code generation does | `Status: near miss`, `strict exact`, `Not exact (276 of 1759 bytes)`, `(67/342)`, `330 -> 340`, `aligned 215`, `3 forms tried`, `retail keeps the sum in ebx`, `VC6 merges the two tails` |
| `placeholder-name` | an identifier in code that names a placeholder | `field_0x40`, `pad_0x10`, `d3d_field_0x1f4`, `UnknownVirtualSlot28`, `UnknownTimer`, `UNKNOWN_GARAGE_SETTINGS`, `Slot3`, `unused`, `pad2` |
| `reinterpret-cast` | `reinterpret_cast` in code | |
| `brace-same-line` | a function definition (free, member or constructor) whose `{` follows the signature on its line while the body goes on to later lines | `int F(int a) {` |
| `pragma-once` | `#pragma once` | |
| `include-guard` | a header that is not wrapped in `#ifndef NAME_H` / `#define NAME_H` ... `#endif`, NAME being the file name in capitals | a header with only `#pragma once`; `MCM2_PHYSICS_COMMON_MATH3D_H` in Math3D.h |
| `tag-format` | a `//!` comment outside `//! KIND[: note] [-> DOC.md#anchor]`, KIND one of `nonmatching`, `asm`, `retail-quirk`, `codegen`, `order` | `//!nonmatching`, `//! todo: later`, `//! order:` |

A `//!` tag is checked only by `tag-format`: an address or a codegen note in
its text is not counted by the comment rules. The reference after `->` is a
markdown path; its `#anchor` is optional.

### Precision and known misses

Calibrated by hand on samples of the 2026-12-07 tree; `--file` shows any
file's findings with what fired.

- `addr-comment`: every sampled hit was a retail address. A constant in range
  written in a comment (a colour such as `0x404040`) would count; none was
  found. Six-digit decimal numbers do not count.
- `offset-comment`: no false positive found. It misses a hex offset in the
  middle of a sentence (`the field at 0x14`): a bare hex number counts only when
  it opens the comment.
- `status-comment`: about 95% of sampled hits were status or codegen notes. The
  false positives were prose in the same words, such as `exact triple product`,
  `exact component-wise equality`, `exact either way since 1/256 is a power of
  two` and `Retail ignores the argument: it scales the game's own frame time`
  (a game frame, not a stack frame). A game value written as a fraction counts
  as a score when its denominator is 50 or more: the network deltas' scale
  `x 15/64` is one. `exact` does not count after `the` or `an`, or before
  `for`, `when`, `ties`, `integers` or `match`.
- `placeholder-name`: `reserved` does not count, because Win32 and DirectX
  structures use it. `padding_width`, `unusedCount`, `SlotCount` and
  `isUnknown` do not count.
- `brace-same-line`: no false positive found. Control blocks, class, struct,
  enum, namespace and `extern "C"` bodies and aggregate initializers do not
  count, nor does a body that opens and closes on one line
  (`int H() { return 2; }`). Preprocessor lines are skipped, so a function body
  inside a `#define` is not seen; both branches of an `#if`/`#else` are read as
  code. `tools/brace_own_line.py` moves exactly the braces this rule counts (it
  calls the rule's own detection).
- `pragma-once` and `include-guard`: a header with only `#pragma once` counts
  once under each rule, and a proper guard clears both. The guard must spell the
  file name once underscores are ignored: `CAMERA_STATE_H` and `CAMERASTATE_H`
  both fit CameraState.h; prefixes such as `MCM2_` or directory names do not.
  `tools/include_guards.py` writes one spelling, an underscore between words
  (`guard_name`; [SOURCE_STYLE.md](#braces-and-include-guards)).

### The ratchet

`config/style_baseline.json` holds, per file, the allowed count of each rule; a
file or rule it does not list allows none, so a new file starts at zero. The
check fails when a count is above its entry. The report names the file and rule
and lists the new lines: the findings on lines that `git diff` marks as added
since the commit that last changed the baseline (all of the rule's lines when
none is new, as after a hand-lowered entry).

- After a cleanup, the lower counts pass with a note. `--update` locks them in:
  it rewrites the baseline only when a count changed and drops files left
  without findings. Commit the baseline with the cleanup.
- `--update` refuses to raise a count unless `--allow-increase` is given. Raise
  one only for a reason the commit message states.
- Counts are keyed by path. A rename, split or merge moves findings to another
  path and needs `--update --allow-increase`; compare `--summary` before and
  after, since the rule totals should not rise.
- Only files tracked by git are read: `git add` a new file to check it before
  committing.

`make static-check`, CI and `tools/prepush.py` (`make prepush`) run the same
check through `tools/static_check.py`.
