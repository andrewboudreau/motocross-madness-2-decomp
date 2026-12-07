# Style lint and its ratchet

`tools/style_lint.py` counts decompilation artifacts and style deviations in
the tracked `src/**/*.cpp` and `src/**/*.h`. `tools/static_check.py` runs it
and fails when a count rises above `config/style_baseline.json`, so the
[W5](ROADMAP.md) cleanups can only lower the counts. The lint only measures; it
never edits source. It needs no compiler or private input and reads the tree in
under a second.

```bash
PYTHONPATH=. python tools/style_lint.py              # the check static_check runs
PYTHONPATH=. python tools/style_lint.py --summary    # totals per rule beside the baseline
PYTHONPATH=. python tools/style_lint.py --file src/krusty2/FollowRacer.cpp
PYTHONPATH=. python tools/style_lint.py --update     # lock lower counts in after a cleanup
```

`--json` prints a machine-readable report; with `--file` it carries every
finding. Exit status: 0 when no count is above the baseline, 1 when one is (or
when `--update` would raise a count), 2 for bad input such as a missing or
malformed baseline.

## Rules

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

## Precision and known misses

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
  (`guard_name`; [SOURCE_STYLE.md](SOURCE_STYLE.md#braces-and-include-guards)).

## The ratchet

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
