# dirlist.cpp

## Unit

`src/krusty2/DirectoryList.h` / `dirlist.cpp`. Evidence: the
`__FILE__` literal `D:\aardvark\VC\krusty2\dirlist.cpp` (`0x00569204`;
DebugMalloc line 32, `new` lines 44, 328, 374, 464/465, 480 and 512, delete
line 63), RTTI `DirectoryList` (vtable `0x005516e0`, 0x21c bytes) and
`CombinedDirectoryList : DirectoryList` (vtable `0x005516ec`), and the
Win32 imports the code calls. The file runs from `0x00449e60` to
`0x0044b09f`; dlgprocs.cpp follows. Method names are provisional; field
names follow the Win32 calls that fill them.

- The drive list (no RTTI; 8 bytes; TrackGameMode's constructor calls its
  folded two-field constructor at `0x005221d2` and Rescan at `0x005221e7`,
  [STARTUP_LIST_CONSTRUCTORS.md](STARTUP_LIST_CONSTRUCTORS.md)):
  `GetLogicalDriveStringsA`, `GetDriveTypeA` and, for fixed and CD-ROM
  drives, `GetVolumeInformationA` fill 0x10c-byte entries (root, type,
  volume name). TrackGameMode's FindCdDirectory `0x00523bf0` looks for the
  CD-ROM whose volume is "MCM2".
- `DirectoryList`: a directory (+0x110, `GetCurrentDirectoryA` initially)
  and pattern (+0xc), listed with `FindFirstFileA`/`FindNextFileA` into
  0x10c-byte entries (name, attributes, a tag). Names "", "." and ".." are
  skipped, and only directories are kept unless +0x218 is set. It also
  walks (+0x8), sorts (`qsort`/`_stricmp`) and deletes a tree
  (`DeleteFileA`/`RemoveDirectoryA`).
- `CombinedDirectoryList` lists two directories (+0x21c, +0x320) and
  merges them.

Exact: 27 calibration cases (everything above).

## Functions

### COPY_NAME

The MAX_PATH - 1 clamped copy is a macro: retail addresses the destination
at each use and loads the clamp constant first, which an inline function
does not reproduce.

### DirectoryList::IsListed

The found-file filter `0x0044a600` tests the directory bit with an `if`
returning 1 or 0; `(attributes >> 4) & 1` in any type or cast gives VC6's
byte load (`mov al`, eax known zero) instead of retail's `and eax, 0xff`.

### DirectoryList::GetCount

The linker folded this body (/OPT:ICF) into FontTexture.cpp's identical
`mov eax, [ecx + 4]; ret` at `0x004673b0`, which SelectGamePicProcs.cpp
calls, so its place in dirlist.cpp is not known; it stays where the class
declares it ([ORIGINAL_UNITS.md](ORIGINAL_UNITS.md#definition-order)).

### CombinedDirectoryList::Scan

The entry setter DirectoryEntry::Set is an inline method, tagged
`//! codegen`: CombinedDirectoryList slot 1 `0x0044ac30` copies all three
entry lists through it (written out with COPY_NAME, VC6 keeps a separate
pointer and loses the merged count's register). It initialises the search
as `for (j = 0, found = 0; ...)` (`found = 0` first swaps the two slots).
