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
| `nonmatching` | replaces `// Not exact` | no note; the anchor holds status, score, diagnosis and forms tried |
| `codegen` | a source shape kept because it gives retail's code | a few words; the explanation is in the linked doc |
| `retail-quirk` | code that looks wrong or redundant but retail has it | what is odd; a link when there is more to say |
| `order` | a definition out of retail order | why; `ORIGINAL_UNITS.md#definition-order` |
| `asm` | inline asm where retail shows the original had it | [INLINE_ASM_FLOATTOINT.md](INLINE_ASM_FLOATTOINT.md) |

Decisions taken in the pilot (TrackGame.h, CollisionObject):

- One tag per definition, by precedence: `nonmatching`, `retail-quirk`,
  `codegen`, `order`. The winner's doc entry covers the others
  (SetTransform is nonmatching and has codegen shapes; GetWorldBounds and
  QueryCollisions are quirks with codegen shapes).
- A function's tag goes at its definition, not at a header declaration. A
  header tag marks a declaration that is itself the shape: an unused
  declaration kept because removing it changes code, or a member type kept for
  the bytes (TrackGame's `gateCount`, whose float use is a cast in another
  file). Two adjacent declarations kept for one reason share one tag on the
  first, and its note says "these two".
- An inline helper that exists for a shape (a written-out copy of an
  out-of-line function, a by-reference variant) gets its own `codegen` tag.
- A link names the doc as `<DOC>.md#<anchor>` (docs/ is implied); the anchor is
  the GitHub slug of a heading. A unit doc gives each tagged function a `###`
  heading with its name, so the slug is the lowercased name. A doc that covers
  several classes uses the qualified name (`### UIDialog::NotifyParent`, slug
  `uidialognotifyparent`).
- No function name followed by `(` in a comment: tests find a definition by
  its name and `(`, and a comment can match first. No comment contains
  `#include` either: tests slice sources by it.

Decisions taken in the first five S3 batches (2026-12-07; Vehicle, Bike,
Motnctrl, Terrain, FollowCam, gameui, the physics bodies, Tire, BikeAI, the
shadows, D3DIMSoulTree, Camera):

- A nonexact function that had no status comment gets a `nonmatching` tag
  too; its entry gets a freshly measured score.
- `retail-quirk` also covers a result computed and never used and an override
  that only calls its base, when retail has them. A quirk or a codegen shape
  inside a nonmatching function goes under that function's entry.
- A macro, global or file-scope helper kept for the bytes takes its tag on the
  line before its definition (`#define` too); adjacent ones share one ("these
  three"). A header inline defined after its class takes its tag there. A
  member whose type is kept for the bytes takes a header tag (Camera's
  `viewport`); a function that exists for the bytes takes it at its
  definition (LogDefaultParameter). Other header declarations keep a short
  description and no tag; the full description is at the definition. An
  unused declaration that changes no code keeps a plain comment.
- A helper that exists for one function's shape links that function's entry,
  or a group entry ("Helpers", "The vector constants"), and keeps its own
  tag; a helper with its own explanation gets its own heading.
- A tag comes from what a source comment said; none is invented from the docs.
  Its note stays under about 110 characters.
- A source file starts with `// Name.cpp`, `//` and what the unit is for; a
  header's comment goes above its `#ifndef` guard. A comment far from what it
  describes moves to it; one that covers a global and a function is split.
- Codegen notes leave function bodies, nonmatching ones included. A short
  "why" stays where the code looks wrong.
- Comments keep game values (event and timer codes, transition types, `0x7fff`
  for forever) and say sizes and keys in words ("at most 20 characters",
  "Home and End"). Bit-position notes on bitfields go: the declaration order
  holds the position. A comment may name the file that uses a member.
- A unit doc has function-name `###` headings in retail order (a constructor
  is `### Constructor`) and, as needed, `## Unit`, `## Data`, `## Header`,
  `## Class`, `## Fields` and `## Functions` sections. One doc may cover a
  header two units share (PHYSICSBODY.md). Entries keep dates but not session
  or wave labels, and may point at a `targets.json` note or an existing
  forms-tried section instead of copying it. A doc that said a function is
  "marked `Not exact`" says it is tagged `//! nonmatching`.

## Where the evidence goes

Before deleting a comment, decide where what it says lives:

1. A tool holds it (addresses: the bindings and `tools/find_class.py`; offsets
   and sizes: the compiler's layout; slots: the vtables): drop it.
2. It is evidence no doc holds: move it to the unit doc (the existing one, else
   a new `docs/<UNIT>.md`, like [COLLISIONOBJECT.md](COLLISIONOBJECT.md)).
   Status, score and forms tried go under the function's heading there.
   Naming evidence goes to NAMING.md's
   [name evidence from source comments](NAMING.md#name-evidence-from-source-comments)
   when no row records it. Do not copy a fact a doc already has; link it.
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
     DECOMPILATION_PROGRESS.md with `tools/decompilation_progress.py`);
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
  headers whose NAME would be the same (case ignored), so DebugAlloc.h and
  MemTag.h keep `#pragma once` beside the `core/` headers of the same names,
  which stay because the number of included files is a compiler input
  ([VC6_OPERAND_ORDER.md](VC6_OPERAND_ORDER.md#23-practical-consequences)).
  The directives are tokens, so objproof proves a guard change; it may move a
  unit's RTTI COMDATs, which that section also describes.
