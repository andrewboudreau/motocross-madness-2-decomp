# Edit-box character input

`src/krusty2/gameui.cpp` reconstructs the complete
`UIEditBox::OnChar(int)` at `0x00474150`. It handles insertion, Backspace,
Enter, double-byte input state, text measurement, redraw, and dialog
notifications. The readable body is unchanged from the former aggregate
candidate. It remains nonexact: VC6 SP3 emits **1,044 bytes**, with **1,018
matching positions** against the complete **1,044-byte** retail extent.
Original translation-unit ownership is unproven.

## Identity and complete extent

The raw primary UIEditBox vtable is `0x00552de8`; its COL at `0x0055c4c0`
has object offset zero and type descriptor `.?AVUIEditBox@@`. Slot 20 points
to `0x00474150`. Both the retail table and the emitted aggregate table are
checked. The canonical GameUi object previously imported this missing method.

The two `ret 4` instructions are at `0x4742e3` and `0x4744d1`. The later
insertion block at `0x4744d4..0x47453c` jumps back to `0x4743ad`; it must not
be omitted. After three alignment bytes, the four DWORD switch destinations
occupy `0x474540..0x47454f`, followed by the 20-byte index map at
`0x474550..0x474563`. The dispatch indexes these tables for values 8 through
27. Padding precedes the next function at `0x474570`. There is no local SEH
registration in this handler. The retained test checks every decoded branch,
all 11 direct calls, all 12 indirect calls, tables, returns, and boundaries.

## Source and dependency evidence

The body is at its retail position in gameui.cpp, tagged `//! nonmatching` (until 2026-11-28 in `samples/ui/`, included by the aggregate `samples/ui/GameUiNearMisses.cpp`; the move kept every score and resolved digest).
Earlier, when `GameUiNearMisses.cpp` first included the standalone body, a fresh
same-path before/after comparison preserved **all 733 nondebug sections and
3,912 relocations**, including every other complete strict/partial body,
constants, vtables, and embedded filenames. There were no exclusions or
filename substitutions in that extraction proof. Private reproduction is in
`work/editbox45/preserve.py` and `extraction-proof.json`, with `before.obj` and
`after.obj` produced from the same aggregate source path.

The retained whole-object pin (now of gameui.cpp, still 733 nondebug
sections and 3,914 relocations) normalizes only the checkout-dependent paths
of three existing `__FILE__` strings: gameui.cpp, ContainerList.h, and
UIDialogTick.cpp. All remaining section bytes, attributes, and relocation
destinations/addends are retained. The standalone function equals the
aggregate function, including its internal-label relocation offsets.

The candidate emits two nondebug sections: compiler directives and a
1,056-byte text section containing the complete 1,044-byte function, its
embedded switch data, and trailing section alignment. It adds no writable
storage, CRT initializer, or exception handler. Its only external names are
five already supplied game methods, `memmove`, and four Win32 imports.
`tools.build_game.compile_source` emits the same complete nondebug object as
the native fixture's candidate build; there are no special compiler flags.

The native fixture extracts the following actual source bodies and compares
each complete body both to retail and to its canonical source object:

| Actual helper | Retail address | Bytes |
| --- | --- | ---: |
| UIControl::OnChar | `0x472320` | 166 |
| GameObject::OnChar | `0x469c00` | 60 |
| UIEditBox::FilterCharacter | `0x473fc0` | 160 |
| UIControl::GetName | `0x470df0` | 7 |
| UIControl::RequestRedraw | `0x470640` | 21 |
| SoundRefillNotifier constructor | `0x4bb720` | 26 |
| Sound::SetVolume | `0x4bcbe0` | 185 |
| Sound::PlayWithOptions | `0x4bc6b0` | 656 |
| Sound::IsPlaying | `0x4bca80` | 172 |

These are **18 strict comparisons**. The notifier constructor is needed before
PlayWithOptions in the validation helper source so VC6 reproduces the actual
inline construction and complete 656-byte body. The native matrix does not
enter its notifier-allocation branch. The unvisited diagnostic filename in
that body is recognized explicitly when comparing helper-source relocation
names with PCAudio.cpp; it is not exposed in the covered executions.

The fixture executes the eight UI/sound helpers on the reachable paths. The
retail path retains its original game-helper calls. Only three verified
`memmove` and three verified `strchr` calls are redirected to the linked VC6
CRT; their original opcodes and destinations are checked first. This does not
claim independent identity of all retail CRT instructions or their exceptional
partial-copy behavior. The real CRT operates on the tested overlapping buffers.

## Native validation

`tests/test_edit_box_on_char.py` compiles the actual standalone candidate and
`tests/fixtures/edit_box_on_char_compare.cpp` separately, then compares them
with a private mapping of the hash-pinned retail executable. No retail mapping,
helper replacement, or fixture code is part of the game build.

The test passes **20,962 scenarios**:

| Finite matrix | Cases |
| --- | ---: |
| Independent insertion, Backspace, handled Enter, and unfocused outcomes | 4 |
| Character values -128..255, four cursor positions, DBCS/filter/capacity modes | 12,288 |
| Lengths 0..8, every contained cursor, capacities 0..11, pending/drop states | 2,160 |
| Special/extreme int inputs, focus, handled/base gate, and child traversal | 1,056 |
| Click/full sounds, audio/group state, buffer status and COM failures | 576 |
| Nine baseline paths and exception/mutation at their 99 encountered boundaries | 1,494 |
| Null/invalid pointer combinations | 18 |
| Progressive text/control/dialog guard-page boundaries | 192 |
| Text aliasing the control name/tail and accepted-character buffer | 3,072 |
| DBCS capacity/pending/drop oracles | 96 |
| Volume clamp/failure, DC failure, guard fault and failed-measurement oracles | 6 |

Ordinary input, capacity, alias, focus/handled/child, and sound matrices require
completion without exceptions. Independent bytewise text/cursor/length oracles
cover the ordinary single-byte paths. Separate assertions cover DBCS pending
state, volume clamping and ignored sound failure, output measurement, and
progressive access faults. They supplement differential comparison rather than
relying only on both executions agreeing.

Every scripted boundary records its receiver, arguments, relevant byte payload,
return value, and the complete prepared world before and after the callback.
Both executions compare final complete storage, the readable guard page,
return/completion state, exception code, and access-violation kind/address.
The callback matrix mutates cursor, length/capacity, text and dialog pointers,
focus, pending state, sound selection, font/surface pointers, filtering and
notification code. Some requested mutation indices become unreachable after a
prior control-flow change; coverage is bounded to the recorded execution.

Actual-header assertions establish the fields used by the fixture and the
four-byte member-call ABI. Prepared raw storage represents controls, dialogs,
children, GUI state, sounds, render targets and surfaces. Constructors and
lifetime management are not exercised. The child and redraw virtual boundaries
are scripted; redraw then executes the actual strict RequestRedraw body.

## Functional build review

The complete candidate is suitable for individual reviewed-nonexact admission
under the finite evidence above. It is not a strict reconstruction or a claim
that menus now run end to end. The body is maintained once, in
`src/krusty2/gameui.cpp`; the native test links an extract of it. It adds the existing missing
`?OnChar@UIEditBox@@UAEHH@Z` definition without introducing another unresolved
game-method dependency.

The platform and sound limits are explicit:

- CharPrevA and IsDBCSLeadByte are scripted with a bounded lead-byte/pair
  contract. This is not a test of every Windows code page, malformed multibyte
  sequence, or installed locale. Prepared characters include double-byte pairs
  and cursor positions inside a pair; these can produce negative measurement
  lengths, which are recorded and handled by the stated measurement contract.
- GDI and surface operations are scripted. GetDC writes a synthetic DC only
  on success; failure skips measurement. Measure always writes both SIZE
  members, including when it returns FALSE, and provides a deterministic
  byte-based width. Retail and candidate ignore that return status. Windows
  failures that leave SIZE unwritten are excluded: no deterministic width is
  claimed for uninitialized output. No actual font rendering or device is used.
- Dialog callbacks inspect only the six initialized common event fields and
  handled flag, plus key and field_0x18 for the base kind-11 event. Enter and
  edit-change event padding/uninitialized fields are neither initialized in
  production nor compared as if defined.
- Sound helpers execute with a bounded static-buffer contract, flags 0x20,
  prepared group/status state, and a finite duplicate list. Buffer status,
  volume, and duplicate Play are scripted COM methods. The matrix covers
  inactive audio, disabled/paused groups, volume clamp/failure and duplicate
  playback failure, but not streaming/notifier creation or the separate
  Sound::Play body. Validation-only definitions for those unvisited external
  dependencies terminate the test if reached; they are never game providers.
- Exceptions cover scripted boundary faults and access violations, including
  partial writes. No register-context, x87 stack, arbitrary exception-resumption,
  thread/scheduler, or actual OS-resource behavior equivalence is claimed.

Reproduce on Windows with authentic VC6 SP3 and the private executable:

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_edit_box_on_char.py -v
```

## Forms tried

Two places differ, both in the scratch register after a value in eax:

- Backspace. Retail loads the cursor into eax after `test eax, eax` on the
  lead-byte result and the text pointer into edx; the candidate loads the
  cursor into edx before the test and the text into eax. Retail's sequence
  is `mov ecx, [length]; test eax, eax; mov eax, [cursor]; je`, then in
  each arm `mov edx, [text]; sub ecx, eax; inc ecx; add edx, eax; push ecx;
  push edx`: it loads both fields before the branch and keeps them in
  ecx/eax across it, where the source reads the length and the cursor into
  locals after the lead-byte test. The cursor read is therefore an in-arm
  read that VC6 hoists between the test and the branch, as the 1004 form
  does; that form then builds the count before it loads the text
  (`sub; inc; push ecx; mov ecx, [text]; add eax, ecx; push eax`).
- Enter. Retail loads eventCode into eax and sets ecx for GetName before the
  two stores; the candidate loads it into ecx and sets ecx after them. The
  register follows the Backspace block: with the length read in the arms
  (339), one arm or an empty block, Enter's eventCode is in eax as in
  retail; the 1018 and 1004 forms give ecx. The edit-change event at the
  end, written the same way, matches.

Forms tried (strict positions of 1,044):

- 2026-10-11: BOOL/char/unsigned locals and function-scope locals were
  tried; other declaration orders and the locals before the call are worse.
  Also worse: only one of the two locals (1004 with `length`, 351 with
  `cursor`), neither (339), the call as the if condition, and the two
  decrements in the other order (1002). At most 1008 (about 60 forms): a
  `char* text` local, `cursor + controlText`, a `count` local,
  `&controlText[cursor]` with `length + 1 - cursor`, length-first stores,
  an Enter-case reorder and all 6 declaration orders x 3 lead-test forms x
  3 decrement forms.
- One memmove per arm followed by a second `if (lead)` for the decrements,
  with only the `length` local, loads both fields before the branch as
  retail does (strict 1024) but gives the text pointer ebx (9 differing
  instructions against 8); with both locals it saves ebp (236), one shared
  memmove or a `step` local drops a call (75-98), and a `text` or `end`
  pointer local is worse (99-338).
- Inline helpers (the lever that fixed KrustyUI::Create) are inert here: a
  memmove wrapper taking (to, text, cursor, length), an inline
  `TextAt(text, cursor)`, a length-shrinking or two-value setter after the
  memmove, and a whole remove helper given the loaded locals all give 1018;
  the helper that loads both fields itself, or takes them as direct member
  arguments, gives 339.
- 2026-11-13, unchanged at 1018 (about 600 variants): the lead/length/cursor
  declaration order, `&controlText[cursor]`, `cursor + controlText`, lead as
  BOOL/bool/`!= 0`/`? 1 : 0`, `if (lead != 0)`, a (BYTE) cast, a dead or
  text-pointer local between length and cursor, declaration then
  assignment, the switch on an int key local, the Enter event's kind/code
  store order and the dialog/gui store order. Worse: cursor declared in
  each arm (1004), length in each arm (339, 1048 bytes), no length local
  (351), no locals (339), the call as the condition (1002 or worse), a
  `length -= cursor` statement (314), GetName before the code store (1005,
  7 instructions).
- 2026-11-14 (about 450 more variants; every one lands on 1018, 1004, 351
  or 339): length/cursor/text/source/count locals placed outside, in the
  arms or absent in every combination and order (with the lead local or the
  call as the condition), function-scope length/cursor declarations shared
  with the insert branch (834-848, 1036 bytes), inline member accessors, a
  memmove wrapper, inline RemoveBefore helpers (with and without the byte
  count, the decrements and a length parameter), comma and ternary
  conditions and a negated test.
