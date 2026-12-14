import ctypes
import struct
import time
from ctypes import wintypes

import psutil

from src.offsets import GameOffsets

PROCESS = "PUKEY_GODDESS_SHOT_TRICK-Win64-Shipping.exe"

CHUNK = 64 * 1024          # oggetti per chunk
ITEM = GameOffsets.ItemSize  # 0x18

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
psapi = ctypes.WinDLL("psapi", use_last_error=True)

k32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
k32.OpenProcess.restype = wintypes.HANDLE
k32.ReadProcessMemory.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.LPVOID,
                                  ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
k32.ReadProcessMemory.restype = wintypes.BOOL
k32.WriteProcessMemory.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.LPCVOID,
                                   ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]
k32.WriteProcessMemory.restype = wintypes.BOOL
k32.CreateToolhelp32Snapshot.argtypes = [wintypes.DWORD, wintypes.DWORD]
k32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
k32.Module32FirstW.argtypes = [wintypes.HANDLE, ctypes.c_void_p]
k32.Module32FirstW.restype = wintypes.BOOL
k32.Module32NextW.argtypes = [wintypes.HANDLE, ctypes.c_void_p]
k32.Module32NextW.restype = wintypes.BOOL
k32.CloseHandle.argtypes = [wintypes.HANDLE]
k32.CloseHandle.restype = wintypes.BOOL

psapi.EnumProcessModules.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.HMODULE),
                                     wintypes.DWORD, ctypes.POINTER(wintypes.DWORD)]
psapi.EnumProcessModules.restype = wintypes.BOOL
psapi.GetModuleInformation.argtypes = [wintypes.HANDLE, wintypes.HMODULE,
                                       ctypes.c_void_p, wintypes.DWORD]
psapi.GetModuleInformation.restype = wintypes.BOOL


class MODULEINFO(ctypes.Structure):
    _fields_ = [("lpBaseOfDll", ctypes.c_void_p),
                ("SizeOfImage", wintypes.DWORD),
                ("EntryPoint", ctypes.c_void_p)]


class MODULEENTRY32(ctypes.Structure):
    _fields_ = [("dwSize", wintypes.DWORD),
                ("th32ModuleID", wintypes.DWORD),
                ("th32ProcessID", wintypes.DWORD),
                ("GlblcntUsage", wintypes.DWORD),
                ("ProccntUsage", wintypes.DWORD),
                ("modBaseAddr", ctypes.c_void_p),
                ("modBaseSize", wintypes.DWORD),
                ("hModule", wintypes.HMODULE),
                ("szModule", ctypes.c_wchar * 256),
                ("szExePath", ctypes.c_wchar * 260)]


def PID(process_name=PROCESS):
    for proc in psutil.process_iter(["pid", "name"]):
        name = proc.info.get("name")
        if name and name.lower() == process_name.lower():
            return proc.info["pid"]
    return None


class Process:
    def __init__(self, pid=None):
        self.pid = pid or PID()
        if not self.pid:
            raise SystemExit(f"Process '{PROCESS}' not found.")
        self.h = k32.OpenProcess(0x1F0FFF, False, self.pid)
        if not self.h:
            raise SystemExit(f"Failed to open process '{PROCESS}' (PID: {self.pid})")
        self.base = self._module_base()

    # ------------------------------------------------------------------ base
    def _module_base(self):
        """Base del modulo principale, con retry (all'avvio il processo puo'
        non avere ancora la lista moduli pronta)."""
        last_err = None
        for _ in range(20):
            for finder in (self._base_psapi, self._base_toolhelp):
                try:
                    base = finder()
                except OSError as exc:
                    last_err = exc
                    base = None
                if base:
                    return base
            time.sleep(0.25)
        raise SystemExit(
            f"Failed to find module base address for '{PROCESS}' "
            f"(PID: {self.pid}, last error: {last_err})")

    def _base_psapi(self):
        mods = (wintypes.HMODULE * 1024)()
        needed = wintypes.DWORD(0)
        if not psapi.EnumProcessModules(self.h, mods, ctypes.sizeof(mods), ctypes.byref(needed)):
            raise ctypes.WinError(ctypes.get_last_error())
        if needed.value == 0:
            raise OSError("EnumProcessModules: nessun modulo")
        # il primo modulo e' sempre l'eseguibile principale
        info = MODULEINFO()
        if not psapi.GetModuleInformation(self.h, mods[0], ctypes.byref(info), ctypes.sizeof(info)):
            raise ctypes.WinError(ctypes.get_last_error())
        return info.lpBaseOfDll

    def _base_toolhelp(self):
        snap = k32.CreateToolhelp32Snapshot(0x8 | 0x10, self.pid)
        if not snap or snap == ctypes.c_void_p(-1).value:
            raise ctypes.WinError(ctypes.get_last_error())
        try:
            me = MODULEENTRY32()
            me.dwSize = ctypes.sizeof(me)
            if not k32.Module32FirstW(snap, ctypes.byref(me)):
                raise ctypes.WinError(ctypes.get_last_error())
            while True:
                if me.szModule and me.szModule.lower() == PROCESS.lower():
                    return me.modBaseAddr
                if not k32.Module32NextW(snap, ctypes.byref(me)):
                    break
        finally:
            k32.CloseHandle(snap)
        return None

    # ---------------------------------------------------------------- memory
    def read(self, a, n):
        b = ctypes.create_string_buffer(n)
        c = ctypes.c_size_t(0)
        if not k32.ReadProcessMemory(self.h, ctypes.c_void_p(a), b, n, ctypes.byref(c)):
            raise OSError(f"Failed to read memory at {hex(a)} (PID: {self.pid})")
        if c.value != n:
            raise OSError(f"Incomplete memory read at {hex(a)} (PID: {self.pid})")
        return b.raw[:c.value]

    def write(self, a, b):
        c = ctypes.c_size_t(0)
        if not k32.WriteProcessMemory(self.h, ctypes.c_void_p(a), b, len(b), ctypes.byref(c)):
            raise OSError(f"Failed to write memory at {hex(a)} (PID: {self.pid})")
        return c.value

    def u64(self, a): return struct.unpack("<Q", self.read(a, 8))[0]
    def i32(self, a): return struct.unpack("<i", self.read(a, 4))[0]
    def f32(self, a): return struct.unpack("<f", self.read(a, 4))[0]
    def u8(self, a): return struct.unpack("<B", self.read(a, 1))[0]
    def wi32(self, a, v): return self.write(a, struct.pack("<i", v))
    def wf32(self, a, v): return self.write(a, struct.pack("<f", v))
    def wu8(self, a, v): return self.write(a, struct.pack("<B", v))

    # --------------------------------------------------------------- objects
    def objects(self):
        """Enumera tutti gli UObject in GUObjectArray."""
        g = self.base + GameOffsets.GUObjectArrayRva
        chunks_ptr, num, _max, nchunks = struct.unpack("<QIII", self.read(g, 0x14))

        if not (1000 <= num <= 20_000_000 and 0 < nchunks <= 4096):
            raise OSError(
                f"GUObjectArray non valido (num={num}, chunks={nchunks}): "
                "build non supportata?")

        for ci in range(nchunks):
            try:
                cp = self.u64(chunks_ptr + ci * 8)
            except OSError:
                continue
            if not cp:
                continue
            try:
                # un chunk contiene CHUNK elementi da ITEM byte (1.5 MB)
                raw = self.read(cp, CHUNK * ITEM)
            except OSError:
                continue
            for i in range(CHUNK):
                o = struct.unpack_from("<Q", raw, i * ITEM + GameOffsets.ItemObject)[0]
                if o > 0x10000:
                    yield o

    def find_vtable(self, vtable_rva):
        """Genera tutti gli oggetti la cui vtable corrisponde all'RVA dato."""
        vt = self.base + vtable_rva
        for o in self.objects():
            try:
                if self.u64(o) == vt:
                    yield o
            except OSError:
                continue