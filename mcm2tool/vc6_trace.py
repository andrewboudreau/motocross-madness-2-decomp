"""Trace authentic VC6 SP3 CL.EXE under a minimal Win32 debugger (Windows only).

The one probe here reads the C++ front end's vtable emission: C1XX.DLL keeps
the classes whose vtables it may emit in a sorted array (0x104d26c4), ordered
by the low 14 bits of each class record's address in the front end's arena
(the binary search at 0x10413c6e compares `record & 0x3fff`). At the end of
the translation unit the walk at 0x10440549 emits the pending vtables in that
array order; the call at 0x10440611 emits one vtable of the class record at
[esp+0x20]. docs/compiler/COMDAT_ORDER.md has the rule this measures.

The hook addresses are those of the C1XX.DLL that config/vc6_sp3_expected.json
pins (12.00.8472); `check_c1xx` refuses any other build by its bytes.
"""
from __future__ import annotations

import ctypes
import ctypes.wintypes as W
import os
import struct
from pathlib import Path

C1XX_BASE = 0x10400000
VTABLE_WALK = 0x10440549      # mov eax, [0x104d26c4]: the walk over the sorted class array
VTABLE_EMIT = 0x10440611      # call 0x1043e7f8: emit one vtable of the record at [esp+0x20]
SORTED_KEY = 0x10413c7c       # and esi, 0x3fff: the array's sort key
EXPECTED_BYTES = {
    VTABLE_WALK: bytes.fromhex('a1c4264d10'),
    VTABLE_EMIT: bytes.fromhex('e8e2e1ffff'),
    SORTED_KEY: bytes.fromhex('81e6ff3f0000'),
}
KEY_MASK = 0x3fff


def check_c1xx(path: Path) -> None:
    """Raise unless the DLL has the bytes the hooks assume."""
    from mcm2tool.pe import PEImage
    image = PEImage(path)
    for va, want in EXPECTED_BYTES.items():
        got = image.bytes_at_va(va, len(want))
        if got != want:
            raise RuntimeError(f'{path}: unexpected bytes at 0x{va:08x} ({got.hex()}, want {want.hex()}); '
                               'not the pinned VC6 SP3 C1XX.DLL')


# --- a minimal debugger for a 32-bit child of a 64-bit (or 32-bit) Python ---

class _STARTUPINFO(ctypes.Structure):
    _fields_ = [('cb', W.DWORD), ('lpReserved', W.LPWSTR), ('lpDesktop', W.LPWSTR), ('lpTitle', W.LPWSTR),
                ('dwX', W.DWORD), ('dwY', W.DWORD), ('dwXSize', W.DWORD), ('dwYSize', W.DWORD),
                ('dwXCountChars', W.DWORD), ('dwYCountChars', W.DWORD), ('dwFillAttribute', W.DWORD),
                ('dwFlags', W.DWORD), ('wShowWindow', W.WORD), ('cbReserved2', W.WORD),
                ('lpReserved2', ctypes.c_void_p), ('hStdInput', W.HANDLE), ('hStdOutput', W.HANDLE),
                ('hStdError', W.HANDLE)]


class _PROCESS_INFORMATION(ctypes.Structure):
    _fields_ = [('hProcess', W.HANDLE), ('hThread', W.HANDLE), ('dwProcessId', W.DWORD), ('dwThreadId', W.DWORD)]


class _EXCEPTION_RECORD(ctypes.Structure):
    _fields_ = [('ExceptionCode', W.DWORD), ('ExceptionFlags', W.DWORD), ('ExceptionRecord', ctypes.c_void_p),
                ('ExceptionAddress', ctypes.c_void_p), ('NumberParameters', W.DWORD),
                ('ExceptionInformation', ctypes.c_size_t * 15)]


class _EXCEPTION_DEBUG_INFO(ctypes.Structure):
    _fields_ = [('ExceptionRecord', _EXCEPTION_RECORD), ('dwFirstChance', W.DWORD)]


class _LOAD_DLL_DEBUG_INFO(ctypes.Structure):
    _fields_ = [('hFile', W.HANDLE), ('lpBaseOfDll', ctypes.c_void_p), ('dwDebugInfoFileOffset', W.DWORD),
                ('nDebugInfoSize', W.DWORD), ('lpImageName', ctypes.c_void_p), ('fUnicode', W.WORD)]


class _CREATE_PROCESS_DEBUG_INFO(ctypes.Structure):
    _fields_ = [('hFile', W.HANDLE), ('hProcess', W.HANDLE), ('hThread', W.HANDLE),
                ('lpBaseOfImage', ctypes.c_void_p), ('dwDebugInfoFileOffset', W.DWORD),
                ('nDebugInfoSize', W.DWORD), ('lpThreadLocalBase', ctypes.c_void_p),
                ('lpStartAddress', ctypes.c_void_p), ('lpImageName', ctypes.c_void_p), ('fUnicode', W.WORD)]


class _DEBUG_UNION(ctypes.Union):
    _fields_ = [('Exception', _EXCEPTION_DEBUG_INFO), ('LoadDll', _LOAD_DLL_DEBUG_INFO),
                ('CreateProcessInfo', _CREATE_PROCESS_DEBUG_INFO), ('ExitCode', W.DWORD),
                ('pad', ctypes.c_byte * 200)]


class _DEBUG_EVENT(ctypes.Structure):
    _fields_ = [('dwDebugEventCode', W.DWORD), ('dwProcessId', W.DWORD), ('dwThreadId', W.DWORD),
                ('u', _DEBUG_UNION)]


class _FLOATING_SAVE_AREA(ctypes.Structure):
    _fields_ = [('a', W.DWORD * 7), ('RegisterArea', ctypes.c_byte * 80), ('Cr0NpxState', W.DWORD)]


class _CONTEXT32(ctypes.Structure):
    _fields_ = [('ContextFlags', W.DWORD), ('Dr0', W.DWORD), ('Dr1', W.DWORD), ('Dr2', W.DWORD), ('Dr3', W.DWORD),
                ('Dr6', W.DWORD), ('Dr7', W.DWORD), ('FloatSave', _FLOATING_SAVE_AREA), ('SegGs', W.DWORD),
                ('SegFs', W.DWORD), ('SegEs', W.DWORD), ('SegDs', W.DWORD), ('Edi', W.DWORD), ('Esi', W.DWORD),
                ('Ebx', W.DWORD), ('Edx', W.DWORD), ('Ecx', W.DWORD), ('Eax', W.DWORD), ('Ebp', W.DWORD),
                ('Eip', W.DWORD), ('SegCs', W.DWORD), ('EFlags', W.DWORD), ('Esp', W.DWORD), ('SegSs', W.DWORD),
                ('ExtendedRegisters', ctypes.c_byte * 512)]


_CONTEXT32_FULL = 0x10000 | 1 | 2 | 4
_DBG_CONTINUE = 0x00010002
_DBG_EXCEPTION_NOT_HANDLED = 0x80010001
_BREAKPOINTS = (0x80000003, 0x4000001f)     # native and WOW64 int3
_SINGLE_STEPS = (0x80000004, 0x4000001e)


def _kernel32():
    k32 = ctypes.WinDLL('kernel32', use_last_error=True)
    k32.WaitForDebugEvent.argtypes = [ctypes.POINTER(_DEBUG_EVENT), W.DWORD]
    k32.ContinueDebugEvent.argtypes = [W.DWORD, W.DWORD, W.DWORD]
    for name in ('ReadProcessMemory', 'WriteProcessMemory'):
        getattr(k32, name).argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                       ctypes.POINTER(ctypes.c_size_t)]
    k32.FlushInstructionCache.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_size_t]
    k32.OpenThread.restype = W.HANDLE
    k32.GetFinalPathNameByHandleW.argtypes = [W.HANDLE, W.LPWSTR, W.DWORD, W.DWORD]
    wow = ctypes.sizeof(ctypes.c_void_p) == 8
    get = k32.Wow64GetThreadContext if wow else k32.GetThreadContext
    put = k32.Wow64SetThreadContext if wow else k32.SetThreadContext
    get.argtypes = put.argtypes = [W.HANDLE, ctypes.POINTER(_CONTEXT32)]
    return k32, get, put


class Debugger:
    """Run one process to completion with int3 breakpoints in named DLLs.

    `hooks` maps a lower-case DLL file name to {preferred VA: callback(debugger, context)}.
    """

    def __init__(self, command_line: str, cwd: str, env: dict | None, hooks: dict):
        self.k32, self._get, self._put = _kernel32()
        self.hooks = hooks
        self.breakpoints: dict[int, tuple[bytes, object]] = {}
        self._rearm: dict[int, int] = {}
        self._threads: dict[int, int] = {}
        si = _STARTUPINFO(); si.cb = ctypes.sizeof(si)
        pi = _PROCESS_INFORMATION()
        block = None
        if env is not None:
            text = ''.join(f'{k}={v}\0' for k, v in env.items()) + '\0'
            block = ctypes.create_unicode_buffer(text, len(text))
        flags = 0x2 | 0x400 | 0x08000000          # DEBUG_ONLY_THIS_PROCESS, UNICODE env, no window
        if not self.k32.CreateProcessW(None, ctypes.create_unicode_buffer(command_line), None, None, False,
                                       flags, block, cwd, ctypes.byref(si), ctypes.byref(pi)):
            raise OSError(ctypes.get_last_error(), 'CreateProcessW failed')
        self.process = pi.hProcess
        self.k32.CloseHandle(pi.hThread)
        self.exit_code = None

    def read(self, address: int, size: int) -> bytes:
        buf = ctypes.create_string_buffer(size); got = ctypes.c_size_t()
        if not self.k32.ReadProcessMemory(self.process, ctypes.c_void_p(address), buf, size, ctypes.byref(got)):
            return b''
        return buf.raw[:got.value]

    def u32(self, address: int) -> int:
        data = self.read(address, 4)
        return struct.unpack('<I', data)[0] if len(data) == 4 else 0

    def cstr(self, address: int, limit: int = 256) -> str:
        data = self.read(address, limit) if address else b''
        end = data.find(b'\0')
        return data[:end if end >= 0 else len(data)].decode('latin-1')

    def _write(self, address: int, data: bytes) -> None:
        got = ctypes.c_size_t()
        self.k32.WriteProcessMemory(self.process, ctypes.c_void_p(address), data, len(data), ctypes.byref(got))
        self.k32.FlushInstructionCache(self.process, ctypes.c_void_p(address), len(data))

    def _arm(self, address: int) -> None:
        self._write(address, b'\xcc')

    def _context(self, tid: int):
        handle = self._threads.get(tid)
        if handle is None:
            handle = self._threads[tid] = self.k32.OpenThread(0x1fffff, False, tid)
        ctx = _CONTEXT32(); ctx.ContextFlags = _CONTEXT32_FULL
        if not self._get(handle, ctypes.byref(ctx)):
            raise OSError(ctypes.get_last_error(), 'GetThreadContext failed')
        return handle, ctx

    def run(self) -> int:
        event = _DEBUG_EVENT()
        while True:
            if not self.k32.WaitForDebugEvent(ctypes.byref(event), 0xffffffff):
                raise OSError(ctypes.get_last_error(), 'WaitForDebugEvent failed')
            code, status = event.dwDebugEventCode, _DBG_CONTINUE
            if code == 6:                                   # LOAD_DLL_DEBUG_EVENT
                info = event.u.LoadDll
                name = ctypes.create_unicode_buffer(600)
                self.k32.GetFinalPathNameByHandleW(info.hFile, name, 600, 0)
                base = info.lpBaseOfDll or 0
                dll = os.path.basename(name.value).lower()
                for (preferred, va), callback in self._dll_hooks(dll):
                    address = va - preferred + base
                    self.breakpoints[address] = (self.read(address, 1), callback)
                    self._arm(address)
                if info.hFile:
                    self.k32.CloseHandle(info.hFile)
            elif code == 3:                                 # CREATE_PROCESS_DEBUG_EVENT
                if event.u.CreateProcessInfo.hFile:
                    self.k32.CloseHandle(event.u.CreateProcessInfo.hFile)
            elif code == 1:                                 # EXCEPTION_DEBUG_EVENT
                record = event.u.Exception.ExceptionRecord
                address = record.ExceptionAddress or 0
                if record.ExceptionCode in _BREAKPOINTS and address in self.breakpoints:
                    original, callback = self.breakpoints[address]
                    handle, ctx = self._context(event.dwThreadId)
                    ctx.Eip = address
                    self._write(address, original)
                    callback(self, ctx)
                    ctx.EFlags |= 0x100                     # step over, then re-arm
                    self._put(handle, ctypes.byref(ctx))
                    self._rearm[event.dwThreadId] = address
                elif record.ExceptionCode in _BREAKPOINTS:
                    pass                                    # the loader's initial breakpoints
                elif record.ExceptionCode in _SINGLE_STEPS and event.dwThreadId in self._rearm:
                    self._arm(self._rearm.pop(event.dwThreadId))
                else:
                    status = _DBG_EXCEPTION_NOT_HANDLED
            elif code == 5:                                 # EXIT_PROCESS_DEBUG_EVENT
                self.exit_code = event.u.ExitCode
                self.k32.ContinueDebugEvent(event.dwProcessId, event.dwThreadId, _DBG_CONTINUE)
                for handle in self._threads.values():
                    self.k32.CloseHandle(handle)
                self.k32.CloseHandle(self.process)
                return self.exit_code
            self.k32.ContinueDebugEvent(event.dwProcessId, event.dwThreadId, status)

    def _dll_hooks(self, dll: str):
        for preferred_va, callback in self.hooks.get(dll, {}).items():
            yield preferred_va, callback


def trace_vtable_keys(command_line: str, cwd: str, env: dict | None = None) -> list[dict]:
    """Compile once under the debugger; the front end's vtable emissions in order.

    Each row: walk (1-based count of walks over the class array), record (the
    class record's address), key (record & 0x3fff) and cls (the class's
    identifier, read from [[record+8]+4]). A class with several vtables gives
    one row per vtable.
    """
    rows: list[dict] = []
    walks = [0]

    def on_walk(dbg, ctx):
        walks[0] += 1

    def on_emit(dbg, ctx):
        record = dbg.u32(ctx.Esp + 0x20)
        rows.append({'walk': walks[0], 'record': record, 'key': record & KEY_MASK,
                     'cls': dbg.cstr(dbg.u32(dbg.u32(record + 8) + 4))})

    hooks = {'c1xx.dll': {(C1XX_BASE, VTABLE_WALK): on_walk, (C1XX_BASE, VTABLE_EMIT): on_emit}}
    debugger = Debugger(command_line, cwd, env, hooks)
    code = debugger.run()
    if code:
        raise RuntimeError(f'CL.EXE exited with {code}: {command_line}')
    return rows
