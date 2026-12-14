import sys
from src.process import Process
from src.offsets import GameOffsets

def progress(m):
    best, best_save = None, 0
    for o in m.find_vtable(GameOffsets.BCS_PlayerProgressSubsystemVtableRva):
        try:
            save = m.u64(o+GameOffsets.ProgressSaveData)
        except OSError:
            continue
        if save > best_save:
            best, best_save = o, save
    return best