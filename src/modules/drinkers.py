import sys
from src.process import Process
from src.offsets import GameOffsets

def drinkers(m):
    out = []
    for comp in m.find_vtable(GameOffsets.BCS_DrinkerStatusComponentVtableRva):
        try:
            actor = m.u64(comp + GameOffsets.UObjectOuter)
            if actor < 0x10000:
                continue
            avt = m.u64(actor)
            is_fam = avt == m.base + GameOffsets.BCS_Drinker_BartenderVtableRva
            is_player = avt == m.base + GameOffsets.BCS_Drinker_PlayerVtableRva
            if not (is_fam or is_player):
                continue
            lvl = m.u64(actor + GameOffsets.UObjectOuter)
            if lvl < 0x10000:
                continue
            if m.u64(lvl + GameOffsets.UObjectOuter) < 0x10000:
                continue
            out.append(dict(actor=actor,comp=comp,femme=is_fam,cur=m.i32(comp + GameOffsets.StatusCurrent),max=m.i32(comp + GameOffsets.StatusMax),pct=m.f32(comp + GameOffsets.StatusPercent),busted=m.u8(comp + GameOffsets.StatusBusted)))
        except OSError:
            pass
    return out