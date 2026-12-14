import atexit
import ctypes
import struct
import threading
import time
from ctypes import wintypes

from src.process import k32, MODULEENTRY32

u32 = ctypes.WinDLL("user32", use_last_error=True)  # finestre: IsWindowVisible, EnumWindows, ...

# ------------------------------------------------------- Win32 non dichiarate
k32.OpenThread.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
k32.OpenThread.restype = wintypes.HANDLE
k32.SuspendThread.argtypes = [wintypes.HANDLE]
k32.SuspendThread.restype = wintypes.DWORD
k32.ResumeThread.argtypes = [wintypes.HANDLE]
k32.ResumeThread.restype = wintypes.DWORD
k32.GetThreadContext.argtypes = [wintypes.HANDLE, ctypes.c_void_p]
k32.GetThreadContext.restype = wintypes.BOOL
k32.SetThreadContext.argtypes = [wintypes.HANDLE, ctypes.c_void_p]
k32.SetThreadContext.restype = wintypes.BOOL
k32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
k32.WaitForSingleObject.restype = wintypes.DWORD
k32.VirtualAllocEx.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_size_t,
                               wintypes.DWORD, wintypes.DWORD]
k32.VirtualAllocEx.restype = ctypes.c_void_p
k32.VirtualFreeEx.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_size_t, wintypes.DWORD]
k32.VirtualFreeEx.restype = wintypes.BOOL
u32.IsWindowVisible.argtypes = [wintypes.HWND]
u32.IsWindowVisible.restype = wintypes.BOOL
u32.GetWindowTextLengthW.argtypes = [wintypes.HWND]
u32.GetWindowTextLengthW.restype = ctypes.c_int
u32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
u32.GetWindowThreadProcessId.restype = wintypes.DWORD
WNDENUMPROC = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
u32.EnumWindows.argtypes = [WNDENUMPROC, wintypes.LPARAM]
u32.EnumWindows.restype = wintypes.BOOL

THREAD_SUSPEND_RESUME = 0x0002
THREAD_GET_CONTEXT = 0x0008
THREAD_SET_CONTEXT = 0x0010
THREAD_QUERY_INFORMATION = 0x0040
THREAD_SYNCHRONIZE = 0x00100000        #serve a WaitForSingleObject in alive()
CONTEXT_CONTROL = 0x00100000 | 0x1
MEM_COMMIT_RESERVE = 0x3000
MEM_RELEASE = 0x8000
PAGE_EXECUTE_READWRITE = 0x40
WAIT_TIMEOUT = 0x102

# --- layout della pagina RWX (mailbox + codice) ---
CAVE_SIZE = 0x1000
FLAG_OFF = 0x00      # u32: 0 = libero, 1 = chiamata completata
RET_OFF = 0x08       # u64: rax
RETF_OFF = 0x10      # 16 byte: xmm0
DATA_OFF = 0x40      # costanti float
CODE_OFF = 0x100     # stub

INT_REG = ((0x48, 0xB9), (0x48, 0xBA), (0x49, 0xB8), (0x49, 0xB9))  # rcx rdx r8 r9
XMM_SAVE = (b"\x04", b"\x4C", b"\x54", b"\x5C", b"\x64", b"\x6C")


class _F64(float):
    """Forza un argomento double (xmm invece di float32)."""


def D(v):
    return _F64(v)


def _marshal(args):
    out = []
    for a in args:
        if isinstance(a, _F64):
            out.append(("f64", float(a)))
        elif isinstance(a, float):
            out.append(("f32", a))
        else:
            out.append(("i", int(a)))       # int, bool, puntatori
    return out


class Ret:
    __slots__ = ("raw", "f")

    def __init__(self, raw, f):
        self.raw = raw
        self.f = f

    @property
    def i32(self):
        v = self.raw & 0xFFFFFFFF
        return v - (1 << 32) if v & 0x80000000 else v

    def __int__(self):
        return self.raw

    def __repr__(self):
        return f"Ret(0x{self.raw:X}, f={self.f!r}, i32={self.i32})"


class M128A(ctypes.Structure):
    _fields_ = [("Low", ctypes.c_uint64), ("High", ctypes.c_int64)]


class XMM_SAVE_AREA32(ctypes.Structure):
    _fields_ = [
        ("ControlWord", ctypes.c_uint16), ("StatusWord", ctypes.c_uint16),
        ("TagWord", ctypes.c_uint8), ("Reserved1", ctypes.c_uint8),
        ("ErrorOpcode", ctypes.c_uint16), ("ErrorOffset", ctypes.c_uint32),
        ("ErrorSelector", ctypes.c_uint16), ("Reserved2", ctypes.c_uint16),
        ("DataOffset", ctypes.c_uint32), ("DataSelector", ctypes.c_uint16),
        ("Reserved3", ctypes.c_uint16), ("MxCsr", ctypes.c_uint32),
        ("MxCsr_Mask", ctypes.c_uint32),
        ("FloatRegisters", M128A * 8), ("XmmRegisters", M128A * 16),
        ("Reserved4", ctypes.c_uint8 * 96),
    ]


class CONTEXT(ctypes.Structure):
    """CONTEXT AMD64: sizeof 0x4D0, ContextFlags 0x30, Rsp 0x98, Rip 0xF8."""
    _fields_ = [
        ("P1Home", ctypes.c_uint64), ("P2Home", ctypes.c_uint64),
        ("P3Home", ctypes.c_uint64), ("P4Home", ctypes.c_uint64),
        ("P5Home", ctypes.c_uint64), ("P6Home", ctypes.c_uint64),
        ("ContextFlags", wintypes.DWORD), ("MxCsr", wintypes.DWORD),
        ("SegCs", wintypes.WORD), ("SegDs", wintypes.WORD),
        ("SegEs", wintypes.WORD), ("SegFs", wintypes.WORD),
        ("SegGs", wintypes.WORD), ("SegSs", wintypes.WORD),
        ("EFlags", wintypes.DWORD),
        ("Dr0", ctypes.c_uint64), ("Dr1", ctypes.c_uint64),
        ("Dr2", ctypes.c_uint64), ("Dr3", ctypes.c_uint64),
        ("Dr6", ctypes.c_uint64), ("Dr7", ctypes.c_uint64),
        ("Rax", ctypes.c_uint64), ("Rcx", ctypes.c_uint64),
        ("Rdx", ctypes.c_uint64), ("Rbx", ctypes.c_uint64),
        ("Rsp", ctypes.c_uint64), ("Rbp", ctypes.c_uint64),
        ("Rsi", ctypes.c_uint64), ("Rdi", ctypes.c_uint64),
        ("R8", ctypes.c_uint64), ("R9", ctypes.c_uint64),
        ("R10", ctypes.c_uint64), ("R11", ctypes.c_uint64),
        ("R12", ctypes.c_uint64), ("R13", ctypes.c_uint64),
        ("R14", ctypes.c_uint64), ("R15", ctypes.c_uint64),
        ("Rip", ctypes.c_uint64),
        ("FltSave", XMM_SAVE_AREA32),
        ("VectorRegister", M128A * 26), ("VectorControl", ctypes.c_uint64),
        ("DebugControl", ctypes.c_uint64),
        ("LastBranchToRip", ctypes.c_uint64), ("LastBranchFromRip", ctypes.c_uint64),
        ("LastExceptionToRip", ctypes.c_uint64), ("LastExceptionFromRip", ctypes.c_uint64),
    ]


def _new_context():
    raw = ctypes.create_string_buffer(ctypes.sizeof(CONTEXT) + 16)
    addr = (ctypes.addressof(raw) + 15) & ~15
    return raw, CONTEXT.from_address(addr)


def game_thread_id(pid):
    cands = []

    def cb(hwnd, _):
        owner = wintypes.DWORD()
        tid = u32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if owner.value == pid and u32.IsWindowVisible(hwnd):
            cands.append((u32.GetWindowTextLengthW(hwnd) > 0, tid))
        return True

    u32.EnumWindows(WNDENUMPROC(cb), 0)
    if not cands:
        return None
    cands.sort(reverse=True)
    return cands[0][1]


def _build_stub(cave, target, args, saved_rip):
    """Ritorna (data, code). data va scritta a cave+DATA_OFF, code a cave+CODE_OFF."""
    code, data = bytearray(), bytearray()
    X = lambda v: struct.pack("<Q", v & 0xFFFFFFFFFFFFFFFF)
    D32 = lambda v: struct.pack("<I", v & 0xFFFFFFFF)

    code += b"\x9C"                                          # pushfq
    for op in (b"\x50", b"\x51", b"\x52", b"\x53",
               b"\x41\x50", b"\x41\x51", b"\x41\x52", b"\x41\x53"):
        code += op                                           # push rax..rbx, r8..r11
    code += b"\x48\x89\xE3"                                  # mov rbx, rsp
    code += b"\x48\x83\xEC\x60"                              # sub rsp, 0x60
    for i, modrm in enumerate(XMM_SAVE):
        code += b"\xF3\x0F\x7F" + modrm + b"\x24" + (b"" if i == 0 else bytes([i * 0x10]))
    code += b"\x48\x8D\x43\xA0"                              # lea rax, [rbx-0x60]
    code += b"\x48\x83\xE0\xF0"                              # and rax, -16
    code += b"\x48\x83\xE8\x20"                              # sub rax, 0x20
    code += b"\x48\x89\xC4"                                  # mov rsp, rax

    # argomenti 5+ -> stack a [rsp+0x20+8*(pos-4)]
    for pos, (kind, val) in enumerate(args):
        if pos < 4:
            continue
        disp = 0x20 + 8 * (pos - 4)
        if kind == "f32":
            code += bytes([0xC7, 0x44, 0x24, disp])
            code += D32(struct.unpack("<I", struct.pack("<f", val))[0])
        else:
            code += b"\x48\xB8" + X(int(val))
            code += bytes([0x48, 0x89, 0x44, 0x24, disp])

    floats = [(p, k, v) for p, (k, v) in enumerate(args) if k in ("f32", "f64") and p < 4]
    if floats:
        code += b"\x48\xB8" + X(cave + DATA_OFF)             # mov rax, data_base
        for pos, kind, val in floats:
            off = len(data)
            data += struct.pack("<f" if kind == "f32" else "<d", val)
            op = b"\xF3" if kind == "f32" else b"\xF2"       # movss / movsd
            if off == 0:
                code += op + b"\x0F\x10" + bytes([pos << 3])
            else:
                code += op + b"\x0F\x10" + bytes([0x40 | (pos << 3), off])

    # interi nei registri, per POSIZIONE (arg 0 -> rcx, ...)
    for pos, (kind, val) in enumerate(args):
        if pos >= 4 or kind in ("f32", "f64"):
            continue
        hi, lo = INT_REG[pos]
        code += bytes([hi, lo]) + X(int(val))

    code += b"\x48\xB8" + X(target)                          # mov rax, target
    code += b"\xFF\xD0"                                      # call rax
    code += b"\x48\xBA" + X(cave + RET_OFF) + b"\x48\x89\x02"      # [ret]  = rax
    code += b"\x48\xBA" + X(cave + RETF_OFF) + b"\xF3\x0F\x7F\x02" # [retf] = xmm0
    code += b"\x48\xBA" + X(cave + FLAG_OFF) + b"\xC7\x02\x01\x00\x00\x00"

    code += b"\x48\x8D\x63\xA0"                              # lea rsp, [rbx-0x60]
    for i, modrm in enumerate(XMM_SAVE):
        code += b"\xF3\x0F\x6F" + modrm + b"\x24" + (b"" if i == 0 else bytes([i * 0x10]))
    code += b"\x48\x89\xDC"                                  # mov rsp, rbx
    for op in (b"\x41\x5B", b"\x41\x5A", b"\x41\x59", b"\x41\x58",
               b"\x5B", b"\x5A", b"\x59", b"\x58"):
        code += op                                           # pop r11..rax
    code += b"\x9D"                                          # popfq
    code += b"\xFF\x25\x00\x00\x00\x00" + X(saved_rip)       # jmp qword [rip]

    assert DATA_OFF + len(data) <= CODE_OFF, "costanti sovrapposte al codice"
    assert CODE_OFF + len(code) < CAVE_SIZE, "stub troppo grande"
    return bytes(data), bytes(code)


class GameThread:
    def __init__(self, m, tid=None):
        self.m = m
        self.tid = tid or game_thread_id(m.pid)
        if not self.tid:
            raise OSError("game thread non trovato (finestra del gioco assente?)")
        self.h = k32.OpenThread(
            THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT |
            THREAD_QUERY_INFORMATION | THREAD_SYNCHRONIZE, False, self.tid)
        if not self.h:
            raise ctypes.WinError(ctypes.get_last_error())
        self.cave = None
        self._idle = None
        self.lock = threading.Lock()

    # ---------------------------------------------------------------- stato
    def alive(self):
        return bool(self.h) and k32.WaitForSingleObject(self.h, 0) == WAIT_TIMEOUT

    def close(self):
        try:
            if self.cave:
                k32.VirtualFreeEx(self.m.h, self.cave, 0, MEM_RELEASE)
                self.cave = None
            if self.h:
                k32.CloseHandle(self.h)
                self.h = None
        except Exception:
            pass

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.close()

    def _get_cave(self):
        if not self.cave:
            p = k32.VirtualAllocEx(self.m.h, None, CAVE_SIZE,
                                   MEM_COMMIT_RESERVE, PAGE_EXECUTE_READWRITE)
            if not p:
                raise ctypes.WinError(ctypes.get_last_error())
            self.cave = p
        return self.cave

    def _idle_ranges(self):
        """user32/win32u = message pump: li' il thread non tiene lock del gioco."""
        if self._idle is None:
            spans = []
            snap = k32.CreateToolhelp32Snapshot(0x8, self.m.pid)
            if snap and snap != ctypes.c_void_p(-1).value:
                try:
                    me = MODULEENTRY32()
                    me.dwSize = ctypes.sizeof(me)
                    ok = k32.Module32FirstW(snap, ctypes.byref(me))
                    while ok:
                        if me.szModule.lower() in ("user32.dll", "win32u.dll"):
                            spans.append((me.modBaseAddr, me.modBaseAddr + me.modBaseSize))
                        ok = k32.Module32NextW(snap, ctypes.byref(me))
                finally:
                    k32.CloseHandle(snap)
            self._idle = spans
        return self._idle

    # ------------------------------------------------------------- chiamata
    def call(self, target, *args, timeout=2.0, force=False, expect=None):
        """Chiama target(*args) sul game thread. Ritorna Ret (rax + xmm0).

        expect: prologo atteso (bytes) per accorgersi se il gioco e' cambiato.
        """
        if expect is not None and self.m.read(target, len(expect)) != expect:
            raise OSError(f"prologo inatteso a 0x{target:X}: build del gioco cambiata?")
        packed = _marshal(args)
        cave = self._get_cave()
        flag = cave + FLAG_OFF
        spans = self._idle_ranges()

        with self.lock:
            self.m.wi32(flag, 0)
            deadline = time.time() + timeout
            while True:
                if k32.SuspendThread(self.h) == 0xFFFFFFFF:
                    raise ctypes.WinError(ctypes.get_last_error())
                try:
                    raw, ctx = _new_context()
                    ctx.ContextFlags = CONTEXT_CONTROL
                    if not k32.GetThreadContext(self.h, ctypes.byref(ctx)):
                        raise ctypes.WinError(ctypes.get_last_error())
                    idle = force or any(lo <= ctx.Rip < hi for lo, hi in spans)
                    if idle:
                        data, code = _build_stub(cave, target, packed, ctx.Rip)
                        if data:
                            self.m.write(cave + DATA_OFF, data)
                        self.m.write(cave + CODE_OFF, code)
                        ctx.Rip = cave + CODE_OFF
                        ctx.ContextFlags = CONTEXT_CONTROL
                        if not k32.SetThreadContext(self.h, ctypes.byref(ctx)):
                            raise ctypes.WinError(ctypes.get_last_error())
                        break
                    if time.time() >= deadline:
                        raise TimeoutError("game thread non in idle (user32): riprova")
                finally:
                    k32.ResumeThread(self.h)
                time.sleep(0.005)

            deadline = time.time() + timeout
            while time.time() < deadline:
                if self.m.i32(flag) == 1:
                    return Ret(self.m.u64(cave + RET_OFF), self.m.f32(cave + RETF_OFF))
                time.sleep(0.002)
            raise TimeoutError("stub partito ma flag non alzato")


# ------------------------------------------------------------------- cache
_instances = {}
_cache_lock = threading.Lock()


def for_process(m, tid=None):
    """Istanza riusabile per processo (un solo thread handle + una cave)."""
    with _cache_lock:
        gt = _instances.get(m.pid)
        if gt is not None and gt.alive() and (tid is None or gt.tid == tid):
            return gt
        if gt is not None:
            gt.close()
        gt = GameThread(m, tid)
        _instances[m.pid] = gt
        return gt


atexit.register(lambda: [g.close() for g in list(_instances.values())])