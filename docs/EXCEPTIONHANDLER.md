# ExceptionHandler (crash reporter)

Canonical reconstruction: `src/krusty2/ExceptionHandler.*`. The unit
has no RTTI and no `__FILE__` literal.

## Extent and identity

The unit spans `0x0045ff80..0x00460acb`. It sits between EventManager.cpp
(`0x0045e89a`; its vector set ends at `0x0045ff7b`) and FollowCam.cpp
(`0x0046315a`). FastMath's initialisers start at `0x00460ad0`.

The literals and the code follow Bruce Dawson's published
ExceptionHandler.cpp (Game Developer, 1999) function by function:
- `"errorlog.txt"`;
- `"Error creating exception report"`;
- the `"a Control-C"`..`"a Microsoft C++ Exception"` table;
- `" - file date is "`.

The file name and the function names come from that listing. That makes them
external context (tier 3), not retail evidence.

The entry wrapper `WinMain` (`0x004a0c19`, see
[MAIN](MAIN.md)) passes `"main thread"` to the filter.

## Status (8 of 8 exact)

| VA | Size | Function |
|---|---:|---|
| `0x0045ff80` | 1290 | `RecordExceptionInfo` |
| `0x00460490` | 75 | `hprintf` |
| `0x004604e0` | 160 | `RecordModuleList` |
| `0x00460580` | 384 | `ShowModuleInfo` |
| `0x00460700` | 147 | `PrintTime` |
| `0x004607a0` | 278 | `RecordSystemInformation` |
| `0x004608c0` | 487 | `GetExceptionDescription` |
| `0x00460ab0` | 27 | `GetFilePart` |

Notes:
- `RecordExceptionInfo` and `ShowModuleInfo` each have `__try/__except`
  regions, with scope tables `0x005526b0` and `0x005526c8`.
  The strict matcher binds a scope-table push under the stable key
  `<function symbol>$scopetable`; `tests/test_seh_scopetable_relocations.py`
  covers it.
- `GetExceptionDescription` builds its 24-entry code/name table on the stack.
  Its loop index is compared unsigned against a `sizeof` quotient (`jb`).

FastMath's `InitFastMath` (`0x00460ad0`, 15 bytes) and its square root table
builder (`0x00460ae0`, 97 bytes) close the same gap. They match in
`src/krusty2/FastMath.cpp`. The rest of FastMath runs to `0x00460d06`, just
before FileStream's code at `0x00460d10` ([FILESTREAM.md](FILESTREAM.md)); its
seven functions all work on the same tables, which puts them in one unit
(tier 2, by position). The tables are uninitialised globals, in `.data`'s
zero-fill beyond its raw bytes.

## RecordExceptionInfo and its inline assembly

The filter at `0x0045ff80..0x0046048a` (1,290 bytes, then six NOPs) is the
first function of the unit and is strict exact in it. The one-shot guard
(`0x0059af58`) is set before `errorlog.txt` is opened; every exit returns
`EXCEPTION_CONTINUE_SEARCH`. The filter appends the exception, machine
information, registers, 16 instruction bytes, up to 2,048 stack words and
the module list. Each instruction-byte read has its own SEH region; the
stack dump has one more.

Retail reads the stack top with `mov eax, fs:[4]` at `0x004602ef` and stores
it to a local. The source writes that as a two-instruction `__asm` block,
the unit's only one; VC6 has no FS-segment intrinsic. The evidence is in
[INLINE_ASM.md](compiler/INLINE_ASM.md#recordexceptioninfo-0x0045ff80). The rest of
the body follows the published listing line for line, including its
`safetyzone` and `nearend` locals. The guard is an `int` because retail
stores a DWORD there.

Validation:
- `tools/emu_cases/record_exception_info.py` runs the canonical body and
  retail under the emulator with FS pointing at a scripted block. 400 of 400
  runs agree on the log text, the Win32 calls and the guard.
- `tests/test_exception_report_behavior.py` links the canonical object and
  runs it against the hash-pinned retail body in 13,838 native scenarios.
  They cover ordered output, dependency arguments, both SEH regions with
  inaccessible memory, stack limits and flush boundaries, access-violation
  parameters, path variants, failed opens and the one-shot guard. Both bodies
  get the same instrumentation at the same offsets. Their helper calls go to
  scripted helpers; the test checks the candidate's relocations name the
  same helpers at those offsets. Their `fs:[4]` load becomes a breakpoint
  that supplies the scenario's stack top. Retail's SEH runtime dependency is
  redirected to the native VC6 CRT.
- `tests/test_exception_report_io.py` links the unit without mocks. Two real
  access violations reach an outer SEH handler after the filter returns
  `EXCEPTION_CONTINUE_SEARCH`. The first appends a real log beside the
  executable (from a different working directory), with the native
  registers, instruction bytes, stack words read through the real `fs:[4]`,
  system information and module list. The second leaves the file unchanged.
  This checks the report path on the current host; the game itself is not
  run.

## Reproduce

```bash
PYTHONPATH=. python tools/match_one.py src/krusty2/ExceptionHandler.cpp 0x45ff80 1290 '?RecordExceptionInfo@@YAHPAU_EXCEPTION_POINTERS@@PBD@Z' -q
python3 tools/run_calibration.py --exe "$MCM2_EXE" --compiler vc6 --vc6-root "$VC6_ROOT"
PYTHONPATH=. python tools/emu_diff.py record_exception_info --compile -n 400
python -m unittest discover -s tests -p 'test_exception_report*.py' -v
```
