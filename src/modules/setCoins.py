import time

from src.offsets import GameOffsets
from src.gameThread import for_process
from src.modules.progress import progress

# PlayerProgressSubsystem::SetCoin(int value, bool showChange)
RVA = 0x4E12890
PROLOGUE = bytes.fromhex("48 89 5c 24 20 56 57 41 56 48 83 ec 20")


def _call(gt, addr, *args, expect):
    """call sul game thread con qualche retry se la finestra non e' in idle."""
    for _ in range(5):
        try:
            return gt.call(addr, *args, expect=expect, timeout=8.0)
        except TimeoutError:
            time.sleep(0.25)
    raise


def get_coins(m):
    pp = progress(m)
    if not pp:
        return None, None
    return pp, m.i32(pp + GameOffsets.ProgressCoins)


def set_coins(m, value, show_change=True, fallback=False):
    """Imposta le monete. Ritorna il valore effettivo (dopo il clamp del gioco).

    E' il vero PlayerProgressSubsystem::SetCoin: scrive +0x238, trasmette
    OnCoinChanged(old, new) — da cui il widget WB_Coin_C fa partire
    l'animazione "+N" quando new > old — e aggiorna le stat achievement.
    Se il valore non cambia (es. sei al tetto cfg+0xC4) esce subito senza
    eventi: nessun popup.
    """
    pp, _ = get_coins(m)
    if not pp:
        raise OSError("PlayerProgressSubsystem non trovata")
    value = max(0, int(value))

    try:
        _call(for_process(m), m.base + RVA, pp, value, show_change, expect=PROLOGUE)
    except OSError:
        if not fallback:
            raise
        # scrittura diretta: cambia il numero ma NON emette eventi (niente GUI)
        m.wi32(pp + GameOffsets.ProgressCoins, value)
    return m.i32(pp + GameOffsets.ProgressCoins)


def add_coins(m, delta, show_change=True, fallback=False):
    """+N / -N: legge il valore corrente e chiama SetCoin(cur + delta)."""
    pp, cur = get_coins(m)
    if not pp:
        raise OSError("PlayerProgressSubsystem non trovata")
    return set_coins(m, cur + int(delta), show_change, fallback)