from src.offsets import GameOffsets
from src.gameThread import for_process

RVA = 0x4DAB3A0
PROLOGUE = bytes.fromhex("40 53 48 83 ec 20 8b 81 24 01 00 00 48 8b d9")

def set_alcohol(m, d, value, show_change=True, fallback=True):
    comp = d["comp"]
    mx = m.i32(comp + GameOffsets.StatusMax)
    value = max(0, int(value))
    if mx > 0:
        value = min(value, mx)
    try:
        for_process(m).call(m.base + RVA, comp, value, show_change, expect=PROLOGUE)
        return True
    except (OSError, TimeoutError):
        if not fallback:
            raise
    old = m.i32(comp + GameOffsets.StatusCurrent)
    pct = min(value / mx, 1.0) if mx > 0 else 0.0
    state = 2 if pct > 0.6 else 1 if pct > 0.2 else 0
    m.wi32(comp + GameOffsets.StatusPrevious, old if show_change else value)
    m.wi32(comp + GameOffsets.StatusCurrent, value)
    m.wf32(comp + GameOffsets.StatusPercent, pct)
    m.wu8(comp + GameOffsets.StatusState, state)
    d["cur"], d["max"], d["pct"] = value, mx, pct
    return False