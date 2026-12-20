# ResourceManager.cpp

`src/krusty2/ResourceManager.h` / `ResourceManager.cpp`. Evidence:
the `__FILE__` literal `D:\aardvark\VC\krusty2\ResourceManager.cpp`
(`0x00572b64`), which every allocation from `0x004e8de6` to `0x004e975f`
passes (lines 24 to 478) and the unwind funclets `0x0054daa0..0x0054db26`
too, RTTI `ResourceItem : BaseObject` (vtable `0x00557858`, 0x20 bytes)
and the "RS2" archive tag (`0x00572b90`). The file runs from `0x004e8d30`
(the initializers of the global manager at `0x00689c78`, which
`0x00572b44` points to) to `0x004e9960`, an out-of-line copy of an inline
`FileStream` method; SceneManager.cpp starts at `0x004e9980`. The data run
`0x00572b44` (the manager pointer), `0x00572b48` (ResourceItem's type
descriptor), the literal and "RS2" is this file's.
Names other than ResourceItem are provisional.

The manager keeps named items (ResourceItem: a name, the archive stream
holding the file and its offset, or the object loaded from it), opens
"RS2" archives and adds their items, finds items by name or object, and
releases archives. `ResourceManager.h` provides the shared full declaration;
`ResourceEntry.h` includes it and retains `UnknownResourceEntry` as
an alias of ResourceItem. SceneManager's `UnknownSceneResourceManager` is
likewise an alias of the same manager. Both include paths can be used together.

The archive opener `0x004e9030` is in ResourceManager.cpp, between
SetItemObject `0x004e9010` and FindItem `0x004e9360` as in retail, tagged
`//! nonmatching` ([AddArchive](#addarchive)). Its behaviour test links a
validation unit named `ResourceManager.cpp` holding only that definition.

## Existing provider connections

Seven formerly unresolved identities now call existing strict providers:
the manager constructor and destructor (`0x004e8e80`, `0x004e8ea0`), FindItem
(`0x004e9360`), AddLooseFile (`0x004e9430`), AddObject (`0x004e96b0`),
SetItemObject (`0x004e9010`) and RemoveArchiveItems (`0x004e9830`). No method
body, wrapper, forwarding alias or singleton storage was added by this change.

The scene's local manager occupies `0x18` bytes with archive/item arrays at
`+0x10`/`+0x14`. Its constructor clears all six fields, and its destructor
releases archive streams and items, then frees the tables. Scene CountObjects
and CountTextures now reference that same lifecycle, including exception
cleanup. FindItem returns the actual `0x20`-byte ResourceItem, whose object,
archive and offset are at `+0x10`, `+0x14` and `+0x18`. The callers previously
used compatible field offsets through a different return type.

AddLooseFile, AddObject and RemoveArchiveItems return integers; callers that
previously declared void continue to discard the result. AddObject stores its
second argument as the item's object pointer. TextureMap now passes its map
pointer directly, and SetItemObject's former integer overload is removed:
callers pass an object pointer or a null pointer. The call argument sizes and
retail destinations are unchanged.

`tests/test_scene_connections.py` compiles the real manager and eight caller
translation units, verifies all seven provider bodies strictly against retail,
and requires the imports to use those supplied names. Its compile-only layout
fixture checks both include paths, legacy alias type identity, the scene's
stack size, ResourceItem size and accessed fields. The affected calibration
closure preserves every prior strict case, including the previously sensitive
TrackGame `0x00520ab0`. The real link removes all seven missing names; this does
not establish functional resource loading or startup.

## Functional build review

The complete retail extent is 804 bytes. Authentic VC6 SP3 emits 798 bytes
with `vc6_o2_mt` and `vc6_o2_ml`, 795 with their `g6` profiles, and 670 with
`vc6_o1_mt` / `vc6_o1_ml`. None is a strict match. The O2 body preserves the
decoded branches, calls and arguments; retail additionally keeps the result
in the `new` temporary's stack slot and returns through that slot, with a
corresponding final store/pop scheduling difference. The reference comparison
finds no missing or extra call targets, address references or immediates.
This supports a complete candidate, not a claim of byte identity.

Retail FuncInfo `0x005632f8` has two unwind states, each leading to `-1`,
and no try blocks. The cleanup funclets at `0x0054daa0` and `0x0054dab7`
release the line-212 stream allocation and line-261 item allocation when
their constructors throw. The candidate has the same unwind structure.
No forced stack homing, extra cleanup, assembly or extent trimming is used.

`test_resource_archive_behavior.py` compiles the standalone source and a
native fixture with VC6, verifies that the sample defines only the one
method and no manager storage, and checks its authoritative 798-byte COFF
extent and exception metadata. It hashes the private retail image, decodes
the full target and its exception handlers, and redirects only their
verified direct dependency calls inside private validation memory. The
retail exception handler uses the same linked VC6 runtime as the source.
Production never loads or executes this reference memory.

The fixture compares 17,292 finite scenarios, including:

- Empty and populated managers, spare and exhausted capacities, and archive entry
  counts `-1`, `0`, `1` and `3`.
- Open failure, invalid and lowercase archive headers, first/second header
  read failures and later entry-read failures.
- Flags `0`, `1` and `-7`, with both scripted `IsValidFile` results, checking
  the short circuit and normalized argument passed to `Open`.
- Failed table/name reallocations, duplicate entries, virtual release and
  destruction, and exceptions from each allocation/constructor position.

Each pair compares the result or exception, every manager byte, complete
arena contents (including retired allocations), allocation ownership, and
ordered calls with receiver identities, sizes, line numbers and payload
hashes. The diagnostic `__FILE__` basenames are checked and normalized:
retail names `ResourceManager.cpp`, while the candidate names its actual
sample source. Their diagnostic strings are not byte-identical.

These are scripted dependency tests. Constructors, allocation, file I/O,
merge behavior and release are controlled; this does not validate real
archive parsing end to end or arbitrary allocation failures. In particular,
a failed name realloc produces a null destination, which the scripted read
returns as failure and the merge transcript accepts. Real stream behavior
on that invalid destination is outside this test. Actual stream and resource
providers must still be tested together before claiming functional startup.

Two unusual retail behaviors are deliberately preserved: archive insertion
occurs only inside the capacity-growth branch, and entry read return values
are ignored. Failed table reallocations can still leave a nonnull return
stream and an increased item count. The fixture observes these outcomes;
it does not repair them.

Reproduce on native Windows with the private inputs installed:

```powershell
$env:VC6_ROOT = (Resolve-Path work/vc6sp3-disc).Path
$env:MCM2_EXE = (Resolve-Path work/game/mcm2.exe).Path
python -m unittest discover -s tests -p test_resource_archive_behavior.py -v
python tools/reference_diff.py --vc6-root work/vc6sp3-disc --exe work/game/mcm2.exe --va 0x004e9030 --json work/resource-archive-references.json
```

## Field names

From the allocations and loops in this file (tier 3 names): the manager's `itemCapacity`, `archiveCapacity`,
`itemCount`, `archiveCount`, `archives` and `items` (+0x00..+0x14, grown
by `DebugRealloc` in 0x004e9430, 0x004e96b0 and the 0x004e9030 near
miss), and ResourceItem's
`name`, `nameSize` and `object` (+0x08, +0x0c, +0x10). ResourceItem's
archive, offset and size (+0x14, +0x18, +0x1c) are also consumed by
FileStream.cpp. These field names describe the decoded uses.

## Function names

`0x004e8f40` is `MergeWithExisting` (it moves an item onto an existing
item of the same name), `0x004e9010` is `SetItemObject`, and `0x004e9030`
is `AddArchive`. The full header also names `FindItem` (`0x004e9360`),
`FindItemByObject` (`0x004e93f0`), `AddLooseFile` (`0x004e9430`),
`AddObject` (`0x004e96b0`), `RemoveArchiveItems` (`0x004e9830`) and
`ReleaseItem` (`0x004e9900`). These semantic names remain provisional.
The canonical signatures now also cover the former reduced declarations;
these source-level names remain inferred even where the ABI is confirmed.

## Functions

### MergeWithExisting

MergeWithExisting (`0x004e8f40`) asks the header's inline IsArchiveInUse,
which has no out-of-line copy, whether the old archive is still in use.
Written as that inline, VC6 saves ebp only on the path that uses it, as
retail does; with the loop open-coded here, VC6 saves ebp in the prologue.
The header tags the inline `//! codegen`.

### AddArchive

Not exact. Under `vc6_o2_mt` the candidate scores 120/804 strict (798
bytes; 263/266 aligned instructions). Retail stores EBX into the `new`
temporary's slot (`[esp+0x14]`) after the unwind-state reset and returns
from that slot; the candidate returns EBX directly. These forms leave that
difference unchanged: declaring `archive` separately (at the top or after
the other locals), every order of the `i`/`magic`/`count` declarations, a
`result` local at the success return, separate `stream` and `archive`
variables, and an inline `NewArchive` helper that returns the `new`
expression or a named local. Rewriting the function with early returns is
worse (126 strict, but 260/266 aligned and 801 bytes).

More forms tried, all 120 strict of 804 unless noted:

- A separate `result = archive` local returned at the end is
  copy-propagated back into EBX. Appending to the archives only in the
  grown-storage branch is retail behavior (checked against `0x004e9030`).
- `archive = result = new`, `result = archive = new`, `result = new;
  archive = result`, `result = 0` or `archive = 0` first, a reference
  `FileStream*& result = archive`, an inline NewArchive helper (two forms)
  and a cast return: the copy is propagated into EBX. `if ((archive = new
  ...) != 0) result = archive; else result = 0;` is worse (131/820); a dead
  `slot = &result` is eliminated. Retail homes the ResourceItem temporary
  in the dead `flags` argument slot (`[esp + 0x2c]`); QuarryStuntEvent
  `0x004de590` (also a near miss) shows the same new-temporary homing.
- Compiled behind 0 to 63 prepended typedefs, `0x004e9030` has the same
  code at every count, so its difference is not a declaration-count effect
  (docs/compiler/OPERAND_ORDER.md section 2).
- 2026-11-28: early returns for the two failure paths (126 of 801) and one
  shared failure tail through a label (114) do not home `archive` in the
  new temporary's slot either.
- 2026-11-29: rechecked. The frame is equal (0xc: count 0xc, magic 0x10,
  the `new` temporary 0x14). The single difference is retail's
  `mov [esp+0x14], ebx` after the EH state reset and the return from that
  slot; nothing new tried.

2026-12-20: `tools/decl_shift_scan.py` 120 at every k = 0..63;
`tools/register_web.py --all-r` has every register on its own partner (the
difference is spill moves); `tools/shift_score.py` 0.953. Stays R.

### RemoveArchiveItems

Retail tests each item's reference count with an unsigned compare (`ja`):
above 1, someone besides the table holds the item. GetRefCount returns
int, so the source casts the count to unsigned int.
