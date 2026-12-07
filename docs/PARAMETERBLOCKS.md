# Parameterblocks.cpp INI reader

`src/krusty2/Parameterblocks.h` / `Parameterblocks.cpp` reconstruct
`D:\aardvark\VC\krusty2\Parameterblocks.cpp`, `0x004b6f30..0x004b8465`. Under
`vc6_o2_mt`, all 27 functions match exactly with every relocation bound
(27 calibration cases).

The TU reads INI-style text: `[section]` headers, then `key=value` lines or
comma-separated rows. Lines starting with `;` are comments. It reads through
the game's file stream, and archives can redirect that stream.

| VA | Size | Role |
|---|---:|---|
| `0x004b6f30` | 118 | classifies a token: 2 has a letter, 1 has a '.', 0 otherwise |
| `0x004b6fb0` | 130 | parses a token into a typed value (string copy at line 44) |
| `0x004b7040` | 64 | converts a value to int |
| `0x004b7080` | 57 | converts a value to float |
| `0x004b70c0` | 108 | converts a value to text |
| `0x004b7130` | 91 | constructor |
| `0x004b7190` | 136 | destructor |
| `0x004b7220` | 157 | opens a file through the archives |
| `0x004b72c0` | 664 | finds a section by scanning and loads its lines |
| `0x004b7560` | 575 | indexes every section's offset, line count and mode |
| `0x004b77a0` | 130 | opens a stream at an offset, optionally indexing it |
| `0x004b7830` | 84 | returns a section's index, or -1 |
| `0x004b7890` | 83 | frees the loaded lines |
| `0x004b78f0` | 573 | selects a section, using the index when there is one |
| `0x004b7b30` | 437 | looks up the raw value of `key` |
| `0x004b7cf0` | 379 | looks up an int value (accepts T/F/ON/OFF/Y/N) |
| `0x004b7e70` | 74 | looks up a float value |
| `0x004b7ec0`, `0x004b7f10`, `0x004b7f40` | 77, 41, 41 | the same lookups with a default |
| `0x004b7f70` | 155 | starts reading a section's rows |
| `0x004b8010` | 357 | reads the next row into up to 16 values |
| `0x004b8180`, `0x004b81c0`, `0x004b8200` | 56 each | get a row value as int, float or text |
| `0x004b8240` | 280 | lists the section names, each followed by '?' |
| `0x004b8360` | 261 | strips whitespace outside brackets and quotes (includes the jump tables) |

## Evidence

- Ownership. Confirmed: functions in this range push the `Parameterblocks.cpp`
  literal (`0x0056f808`). Strong inference: the range has no `$E`
  initializers. It ends where `Parser.cpp`'s code starts (`0x004b8470`, whose
  literal is `0x0056f864`). It starts after the destructor of the previous
  TU's palette, which ends at `0x004b6f26`.
- The class. Strong inference: it has no vtable and no RTTI.
  - `D3DIMSoultreeMotnctrl.cpp` allocates `0x5c4` bytes for it with its own
    `__FILE__` (`0x004458b5`), then calls the constructor `0x004b7130`.
  - It later frees the object by calling `0x004b7190` and then the plain
    operator delete (`0x00445931`), so `0x004b7190` is the destructor.
  - The layout comes from the constructor's stores and the field uses.
    Samples under `samples/physics/motion/` call the object "SltFile". Its
    first section there is `General info`.
- Callees outside the TU, each bound to its own address:
  - The tokenizer `0x00515dc0`/`0x00515df0`, declared in
    `src/krusty2/Tokenizer.h` and reconstructed in `Track.cpp`.
  - The stream members `0x00461340`, `0x00461600` and `0x00461aa0`.
  - The archive members `0x004e9360`, `0x004e9030` and `0x004e9430`.
  - The out-of-line copies of three recursive inline stream accessors:
    `0x0043e9e0` (get the mode byte), `0x0043e9b0` (set it) and `0x00461d20`
    (reset it).
  - `UnknownParameterStream` is now an alias of the shared
    `FileStream` in `FileStream.h`. The parameter implementation
    uses `ResourceManager.h`'s resource manager and `ResourceItem` declarations.
    `AddArchive` returns the stream pointer tested by this caller;
    `FindItem` supplies the archive at `+0x14` and offset at `+0x18`.
    The former separate archive view is removed. FindItem and AddLooseFile
    have canonical providers; AddArchive is supplied by the explicitly reviewed
    nonexact [archive loader candidate](RESOURCEMANAGER.md#functional-build-review).
- Allocator line numbers are literal operands:
  - 44, 141, 147, 273, 275, 285, 290, 318, 321, 362, 459, 471 and 802.

## Functions

The source details retail needs, in retail order.

### ClassifyParameterValue

Retail stops the scan at the first letter by setting the index to the
length, not with `break`.

### ParseParameterValue

`0x004b6fb0` computes the string size into a local before calling
`DebugMalloc`. Passing `strlen(text) + 1` as the argument moves the
`__FILE__` and line pushes ahead of `not ecx` (93%).

### The value converters

The int and float converters copy the raw 32 bits for both numeric types,
with no conversion between int and float, in two identical case bodies.
VC6 does not merge them. A float value read as an int, or an int value read
as a float, comes back as its bit pattern.

### OpenFromArchives

`0x004b7220`: retail keeps `this` in `ebx` and `path` in `ebp`, and saves
`ebp` only around the not-found block. With the found call
`Attach(entry->archive, entry->offset, index)` written
once after the not-found block, VC6 swaps the two registers (144 of 157
bytes); early returns, if/else, a top-declared entry, a local copy of the
path, `== 0` comparisons, inline helpers for the lookups and a `self` copy of
`this` do not change it. Writing the call out a second time at the end of the
not-found block makes it exact: VC6 cross-jumps the two copies into one block,
but the extra source reference raises `this` above `path` in the callee-saved
register order. In a probe, a field store through `this` (one reference
more than the duplicated call) raised it above `name` into `edi` instead.

### ScanSection

In `0x004b72c0`, `lines` must be cleared before the line count and the
capacity. In any other order VC6 keeps a zero in `ebx` from the function's
entry (32% match).

### SelectSection

The shared stream's recursive `ResetTextMode` remains inline. This preserves
SelectSection's complete 573-byte body; its recursive call also naturally
emits the exact 30-byte out-of-line copy at `0x00461d20`. That calibration
case now checks the Parameterblocks object. All 27 parameter-reader bodies
remain strict exact. This establishes body and call compatibility, not the
original header spelling or ownership of the emitted copy.

### ReadString

The 1023-character clamps (here, in ScanSection and in SelectSection) are
`PB_MIN(PB_LINE_SIZE - 1, length)`, with the length in its own `int` local.
VC6 loads 0x3ff first and then branches on `jg`. Putting the length first,
or clamping with `if`, gives the reverse branch. Clamping `strlen` directly
evaluates it twice.

### ReadInt

ReadInt `0x004b7cf0`, ReadFloat `0x004b7e70` and BeginRows `0x004b7f70` keep
their failure `return 0` at the end, after the success block. Early returns
invert the branch.

### BeginRows

Retail calls FindSection twice with the same name, tests the second result
and uses the first.

### The row getters

GetRowInt and GetRowFloat reject an index only above the value count
(retail's `jle`), so they accept index == count; GetRowString rejects it
(`jl`).

### StripBlanks

`0x004b8360` declares `count`, `quoted`, `depth` and then `length`. VC6
then places `length` in the dead `in` slot, as retail does. The case
bodies follow the source order `[`, `"`, `]`, whitespace.

## Remaining uncertainty

Every name is provisional (tier 3). Field meanings come from how the TU uses
them. These fields are never read here: `+0x04`, `+0x0c`, `+0x10..0x113`,
`+0x114` and `+0x534`. The stream's `+0x01` and `+0x03` mode bytes are named
only by their accessors.

## Reproduce

```bash
python tools/compile.py src/krusty2/Parameterblocks.cpp -o work/pb.obj \
  --vc6-root "$VC6_ROOT" --profile vc6_o2_mt
python tools/match.py --exe work/game/mcm2.exe --target-va 0x004b7b30 \
  --target-size 437 --obj work/pb.obj \
  --symbol '?ReadString@ParameterBlock@@QAEHPBDPADH@Z' \
  --bindings src/krusty2/Parameterblocks.bindings.json --json
```
