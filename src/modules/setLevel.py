from src.offsets import GameOffsets
from src.gameThread import for_process
from src.modules.progress import progress

# BCS_PlayerProgressSubsystem::GetMaxPlayerLevel (impl reale, rcx=pp, ritorna eax)
MAX_RVA = 0x4E0B6E0
MAX_PROLOGUE = bytes.fromhex("48 89 5c 24 10 48 89 74 24 18 57 48 83 ec 30 33 c0")


def get_max_level(m, pp):
    try:
        return for_process(m).call(m.base + MAX_RVA, pp, expect=MAX_PROLOGUE, timeout=8.0).i32
    except (OSError, TimeoutError):
        cfg = m.u64(pp + 0x2D0)
        mx = m.i32(cfg + 0x160) if cfg else 0
        return mx if mx >= 1 else 20


def get_level(m):
    pp = progress(m)
    if not pp:
        return None, None
    return pp, m.i32(pp + GameOffsets.ProgressPlayerLevel)


def set_level(m, value):
    """SetPlayerLevel: clamp [1, GetMaxPlayerLevel] e scrive pp+0x24C.
    Nessun evento: se altri sistemi leggono il livello lo vedono al prossimo accesso."""
    pp = progress(m)
    if not pp:
        raise OSError("PlayerProgressSubsystem non trovata")
    mx = get_max_level(m, pp)
    value = max(1, min(int(value), mx))
    m.wi32(pp + GameOffsets.ProgressPlayerLevel, value)
    return value, mx