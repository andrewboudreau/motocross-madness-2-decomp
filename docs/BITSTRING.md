# BitString.cpp: the global bit reader and sub-word shifts

`GR_BitString::ReadBits(int)` is last in
[BitString.cpp](../src/krusty2/BitString.cpp), as in retail.
The complete retail body is **125 bytes**, `0x00423ef0..0x00423f6c`, including
`RET 4`; the following three NOP bytes precede the next function. Its ebp
frame, `bswap`, `cmp eax, 0` and store-then-reload of the result mark it as
inline assembly. The body is now one `__asm` block ending in
`mov result, esi`, followed by a compiled `return result;`. VC6 SP3 emits all
125 bytes: **strict exact**. The evidence is in [INLINE_ASM.md](compiler/INLINE_ASM.md).
Production never maps retail code. The 205,632-case native comparison below
passes, and the emu case `bitstring_read` agrees on 400 runs.

## Identity and complete behavior

The raw primary RTTI table at `0x00550f50`, COL `0x0055ae08` with object offset
zero, names `.?AVGR_BitString@@`. The actual constructor at `0x00423d50` writes
that table. `ReadBits` is nonvirtual; its receiver is unused. The complete
strict LZW decoder calls it at `0x004a041a`, `0x004a043b`, `0x004a0461` and
`0x004a05a3`. The first read discards a 32-bit prefix; later calls use the
current dictionary code width. The retained test decodes the complete reader
CFG and proves every reachable byte, branch and final return independently of
the candidate's extent.

The reader uses shared state already defined by canonical `BitString.cpp`:

| Storage | Retail VA | Evidence |
| --- | --- | --- |
| Low-mask array, 33 DWORDs | `0x005681a0` | All 132 bytes match `(1<<n)-1`, n=0..32 |
| Pointer to that array | `0x00568224` | Retail value and actual COFF relocation |
| Current big-endian word | `0x00578e90` | Writable loader-zero storage |
| Bits consumed in current word | `0x00578e94` | Writable loader-zero storage |
| Current input-word cursor | `0x00578e98` | Writable loader-zero storage |

No storage or constructor is replaced. The canonical unit has no CRT
initializer. A comment-only reader-status update preserves its complete
**20 nondebug sections and 30 relocations**, including public symbol offsets,
section flags and all bytes. The retained whole-object pin comes from the
pre-comment object; private equality evidence is
`work/connections46/readbits/comment-proof.json`, with no filename exceptions.

After loading the selected mask, the reader adds count to used bits with
32-bit wrap and uses a signed comparison against 32. Below the boundary it
publishes the new count and extracts high-order bits. At or beyond the boundary
it publishes the remainder **before** dereferencing the next input word. It
then byte-swaps that word and publishes cursor/word. Even an exact-boundary
read eagerly dereferences the following word. The constructor resets this
shared state, so constructing another object redirects reads through the first.

Retail loads the old word before its indexed mask read; the candidate source
orders these reads differently. The finite alias/fault observations below
agree, but this is not a concurrent-access, asynchronous mutation, or complete
fault-register equivalence claim. No zero-count shortcut or bounds guard is
added that would alter retail's reads.

## Functional build review

The standalone candidate has only the four existing canonical global imports;
it introduces no new allocator, thunk or forwarding wrapper. Its complete
nondebug object is also compiled with `tools.build_game.compile_source` and
compared with the object exercised by the native test. Ordinary VC6
`vc6_o2_mt` flags are used, without pragmas or per-source special options.
Admission is individually reviewed nonexact source; linkage and full game
startup/menu/racing completion remain separate checks.

[`tests/test_bitstring_read.py`](../tests/test_bitstring_read.py) checks **42
complete strict bodies/initializers** across canonical `BitString.cpp`,
`Lzw.cpp` and `MemTag.cpp`. This includes the actual 113-byte constructor,
28-byte destructor, 71-byte dictionary reset, 106-byte bank allocator and
522-byte decoder. The source-only decoder links complete actual units, including
real allocation tracking and the native VC6 CRT. The already-reviewed bit
shift pair is linked for the actual class's vtable closure but is not invoked
by these reader/decoder cases. Its separate validation remains
[documented independently](#bit-string-sub-word-shifts).

### Native reader comparison

The retained reader fixture executes the entire emitted candidate and
unmodified hash-pinned retail reader/constructor: **205,632 cases**.

| Matrix | Cases |
| --- | ---: |
| 32 patterns, used0..31, count0..32, four byte alignments | 135,168 |
| Five mask/state/lookahead alias forms, eight patterns, all used/count | 42,240 |
| Invalid pointers and zero through three readable bytes before a guard page | 16,896 |
| Null/address1 receiver, all used/count | 2,112 |
| 384 real-constructor runs, 24 chained reads each, second object reset midway | 9,216 |

An independent MSB-first per-bit oracle checks ordinary and chained return
values plus cursor/word/used state. Comparisons include full prepared input,
object bytes and readable guard-page storage, completion, AV code, access kind
and address, and shared state. Valid alias cases must complete without an
exception; invalid mask cases must read-fault; invalid lookahead pointers must
remain unaccessed below the boundary. Boundary-fault assertions independently
require remainder publication with the old word retained. These assertions
prevent matching unwanted faults from passing as successful behavior.

Native and reference objects/storage have different addresses. Only known
pointer-valued identities for word/used/mask storage are normalized; numeric
returns are never changed. Constructor cases verify retail vptr `0x00550f50`
and stable native vptr, then normalize that prepared object field before reader
execution. The reader does not inspect the vptr. No retail instruction, call,
CRT boundary, or global address is patched.

### Source-only LZW integration

[`lzw_source_decode.cpp`](../tests/fixtures/lzw_source_decode.cpp) executes the
real decoder, reader, constructor/destructor, dictionary reset/allocation and
`MemTag.cpp` allocation helpers on **2,051 packed streams**. No retail function,
replacement allocator, stub or redirected call participates in this executable.

The independent encoder emits a discarded 32-bit prefix, literals, EOS256,
flush258, width-bump257, existing dictionary codes and the next-code KwKwK case.
Its oracle stores complete forward strings, independently of the decoder's
parent-linked reverse stack. Three explicit examples include empty output,
`AAAAAA`, and `ABABBACCC`. A further 256 seeds × eight modes cover all literal
bytes, repeated prior-code use, widths9..15, two flush positions, and repeated
calls with previously allocated banks.

Every run compares exact output and all trailing/leading guards, unchanged
input, dictionary width/nextcode/bump state, and eager reader cursor/word/used.
It checks all **137 × 256 dictionary entries**, including the 49 entries beyond
the reset loop's 35,023-entry bound and each entry's three padding bytes.
Independent expected parent/character state persists across flushes and calls,
as it does in retail's reset behavior. Bank addresses must remain stable after
the initial allocation; actual allocator accounting must rise by exactly
`137*256*12` bytes once, then remain unchanged. The native test uses the real
tracker initialized by canonical CRT startup. Dictionary banks intentionally
remain owned by the decoder for subsequent calls.

The packed streams are bounded successful inputs, with readable eager
lookahead padding. They do not validate malformed/cyclic dictionaries,
arbitrary code-width escalation, input/output exhaustion, allocation failure,
or constructor faults. Reader counts outside0..32 and initial used counts
outside0..31 are unclaimed. CPU register/stack context and fault resumption are
not compared; the prepared x86 alias cases are not a general C++ arbitrary-
pointer or concurrency guarantee. No actual compressed texture asset, renderer,
menu session or complete game run is claimed by these tests.

## Reproduce

```powershell
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_bitstring_read.py -v
```

The retail image is private and pinned to SHA256
`31fde4cc686a5ee89ef9095b90235325b195596867ecacefe511263e1509b874`.
Only the native fixture drivers use `/Od`; every candidate and actual helper
object uses the authentic optimized game profile.

## Bit-string sub-word shifts

### Functional build review

The two sub-word shifts used by `GR_BitString`'s whole-word wrappers sit in
[BitString.cpp](../src/krusty2/BitString.cpp) between those wrappers
and the constructor, in retail order. They are not exact. Names are
provisional; the unit's file name is not recovered (no `__FILE__`).

| Method | Retail VA | Complete retail bytes | Candidate bytes | Resolved matching positions |
|---|---:|---:|---:|---:|
| `ShiftBitsTowardFront(int)` | `0x004239c0` | 420 | 420 | 343 |
| `ShiftBitsTowardBack(int)` | `0x00423b70` | 442 | 442 | 387 |

The test compiles a validation unit holding only the two definitions
(`tools/unit_source.py`) and requires its bodies and relocations to equal the
whole unit's; the unit's nine calibration cases stay strict. The regression
pins the two complete nonexact scores.

### Forms tried

BitString.cpp tags both `//! nonmatching`.

#### ShiftBitsTowardFront

0x004239c0 (343/420): retail keeps `this` in ebp and `count` in ebx and
computes `32 - count` into edi before the first word; VC6 here swaps the
two and computes it later. `src = (unsigned int*)data + 1;` gives retail's
allocation and order (7 differing instructions) but re-reads `data` where
retail forms `lea edx, [esi + 4]`, so it stays `dst + 1`. Unchanged at 343:
every order of the words/dst/carryShift assignments (declared at the top or
assigned as in ShiftTowardFront), for/while(--i)/for(;--i;) loops,
`register` on any subset of the locals, `const int count`, a `count` copy,
the first word in its own local or block, `src = dst; *src++ = ...`, the
src step in the for header, swap-macro spellings (operands and `+`), a
`fill` local or swapped fill arms (worse), and `32 - count` written out
for any subset of the carryShift uses (worse), and 0..8 dead initialised
locals.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 343/420.
`tools/register_web.py`: web swaps of eax and ebx/ebp across the loop; shift
score equals the census (0.893). Stays R.

#### ShiftBitsTowardBack

0x00423b70 (387/442): retail computes `src = dst - 1` (lea esi, [edx - 4]),
steps it forward with `dst` after the last word (add esi, 4) and
pre-decrements it at the loop top; the bottom-decrement loop gave 93/438.
Left: retail keeps `src` in esi and `dst` in edx (VC6 here the other way)
and two swap-macro ORs end in the other register. Unchanged at 387: `src`
assigned before or after the first read, `src++` and `dst++` as separate
statements or a comma expression, `*--src` in the zero test, while(--i)
and a split `*--dst` in the 0xffffffff arm. Worse: `src = dst - 1` after
the store (83), src assigned from `data` (59), while(--words) (154),
swapped fill arms (367), the first word read through `src[1]` (45),
a mask local in the 0xffffffff arm (204), a count-up loop (155),
`32 - count` in place of carryShift (15) and `src` re-derived from
`data` (17); `&data[words - 1]` and a separate `>>= count` stay 387.
Also 387: 0..8 dead initialised locals, `i != 0`/`--i` and `for (i =
words; --i;)` loops, `--src`, `!*src`, a split `dst--` in the 0xffffffff
arm and the head's `dst++`/`src++` in either order. `i > 0` is 386, `dst--`
hoisted ahead of the value test 155 and ahead of the fill arms 343.
Whenever VC6 folds `src = dst - 1; src++` away (src defined after
`dst++`, `src++` ahead of the store, `src = data + words - 2; dst = src +
1`) src gets esi and dst edx as retail and the loop matches (149-151 of 158
instructions, 437-439 bytes), but the head then lacks retail's unfolded
`lea esi, [edx - 4]` .. `add edx, 4` / `add esi, 4`; every form that keeps
the pair unfolded gives dst esi. Also 387: the swap macro with its terms
reversed, `<< 24` forms or casts, an inline swap taking a reference or a
pointer, a `w = *--src` local, the head steps in the for initialiser
(`dst++, src++`; `src++, dst++` 6/443), `dst[0] =`. Worse: `dst[-1] =` 378,
an inline swap by value 170, `i` assigned before the first store 122, a
post-decrement mirror of the loop 60/417, an indexed `w[i]` loop 33/428, a
`last` temporary 13.

2026-12-19, not kept: `src = dst` (the pair folded) raises the census from
0.741 to 0.946 but compiles to 438 bytes and 157 instructions, since VC6
folds it to `mov esi, edx`. Retail's `lea esi, [edx - 4]` (+0x30) and
`add esi, 4` (+0x55) show that the source had the pair, and the higher
census comes from the registers that line up once the instruction is
gone. `tools/mutation_search.py`'s swap of `src++` above the first store
compiles to that same fold; no other kind raises the score.

2026-12-20: a typedef-prefix scan (k = 0..63 typedefs ahead of the unit,
`tools/sweep_variants.py`, 64 compiles) is flat at 387/442.
`tools/register_web.py`: web swaps of eax, ecx, edx and esi (this in ecx,
retail eax 6 times); the `src = dst` fold above stays rejected. Stays R.

### Identity, extent and dependencies

Raw RTTI names `GR_BitString`, with COL `0x0055ae08`, primary table
`0x00550f50` and object offset zero. Table slot 2 reaches the signed shift
dispatcher at `0x00423e90`. Its existing strict whole-word helpers at
`0x004238c0` and `0x00423940` reach the two new bodies. The constructor at
`0x00423d50` and the existing header establish the 32-byte receiver layout:
bit count at +4, data pointer at +8, fill word at +0x18.

Complete recursive retail CFG traversal reaches every byte of each stated
extent. The front returns at `0x00423b48` and `0x00423b61`; the back returns
at `0x00423d0c` and `0x00423d27`. Each return pops four bytes. Stopping at the
first return would omit a fill branch. Neither body has calls or an EH handler.

The only undefined symbol in the standalone candidate is
`?g_WordHighBitMasks@@3PAIA`, already supplied by canonical
`src/krusty2/BitString.cpp`. Its complete 33-DWORD table at
`0x00568098` matches retail and a separate big-endian mask oracle. Its emitted
section is writable initialized data; no new storage or CRT initializer is
introduced by the standalone source.

The wrappers process complete 32-bit words first and call the sub-word bodies
only for positive remainders from 1 through 31. Slot 2 skips null data or zero
bit count. A positive bit count is rounded up to a whole word; the sub-word
operations shift that rounded storage, rather than clipping the final byte to
the nominal bit count. Zero fill clears the incoming edge; any nonzero fill
selects the all-one edge branch. Whole-word fill still uses its actual DWORD.
The constructor normally supplies zero or -1.

### Native validation

`tests/test_bitstring_shifts.py` compiles the actual standalone source and actual
canonical `BitString.cpp` separately with authentic VC6 `/O2`. Only the
validation harness uses `/Od`. Its private, hash-pinned retail mapping executes
the complete retail methods and wrappers. It redirects no retail calls, patches
no candidate objects, and mocks no math, masks, allocation or external API.
Prepared raw receiver storage deliberately bypasses unrelated constructors.

The retained fixture runs **422,838 cases**:

- 412,672 direct cases: both directions, 32 deterministic byte patterns,
  13 positive bit counts spanning partial and complete words through 256 bits,
  four fill values, four byte alignments, and every count from 1 through 31.
  Every successful result is also checked against an independent bit-by-bit
  big-endian oracle.
- 9,984 integration cases execute both actual whole-word wrappers and the
  actual signed virtual-slot body, with counts including 0, 31, 32, 33, 63,
  64, 65, 95, 128 and 257. The independent bit oracle applies here too.
- 132 direct fault/alias cases cover null receivers/data, progressively readable
  DWORDs at the upper guard, a lower guard reached during backwards traversal,
  truncated receivers, and data overlapping the receiver or its fill field.
- 48 cases independently require the slot body's null-data/zero-count early
  exits to succeed without exceptions.
- Two additional independent access-fault oracles require the expected read
  fault address and the exact buffer word already changed before the fault,
  once in each traversal direction.

Every differential case compares the full 1,024-byte prepared storage region,
the entire writable guard page, exception code, access kind and fault address.
Fault tests compare partial memory effects; full register context, instruction
pointer, exception resumption and external exception handlers are not claimed.
These are integer-only bodies; no floating-point contract is introduced.

The finite successful domain uses prepared positive-length buffers. Direct
zero/negative bit counts and arbitrary out-of-range shift arguments can create
invalid indexing or unbounded loops in retail and are not accepted successful
inputs. No real game session, compressed-texture decoding or all bit-string
operations are validated by this fixture. The separate complete `ReadBits`
candidate and source-only LZW integration have their own
[bounded validation](BITSTRING.md).

### Reproduce

```powershell
$env:PYTHONPATH='.'
$env:VC6_ROOT=(Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE=(Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_bitstring_shifts.py -v
```

Private extraction evidence is under `work/provider40`: `bitstring.obj` is the
same-path pre-extraction aggregate, `aggregate-after.obj` is the extracted
aggregate, and `aggregate-preservation.json` records the identical normalized
whole-object fingerprint. `cfg.py`/`cfg.json` and the two `*-cfg.txt` files retain
the complete retail traversal; `*-standalone.json` records the fresh comparisons.
These private artifacts are not inputs required by the retained regression.
