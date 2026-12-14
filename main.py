import sys
from src.process import Process
from src.offsets import GameOffsets
from src.moduleLoader import ModuleLoader

loader = ModuleLoader()
loader.load_all()

progress = loader.get("progress")
drinkers = loader.get("drinkers")
set_alcohol = loader.get("set_alcohol")
get_coins = loader.get("get_coins")
set_coins = loader.get("set_coins")
add_coins = loader.get("add_coins")
set_level = loader.get("set_level")

USAGE = "usage: py main.py [status|max|brink|zero|player0|coins [n|+n|-n]|level [n]]"

def show(pr, ds):
    print(f"pid {pr.pid}  base 0x{pr.base:X}")
    if not ds:
        print("no active drinker: load a save or enter a tavern/dungeon")
    for d in ds:
        who = "Femme" if d["femme"] else "Player"
        print(
            f"{who}  {d['cur']}/{d['max']} ({d['pct']:.2f})  "
            f"busted={d['busted']}  "
            f"actor=0x{d['actor']:X}  comp=0x{d['comp']:X}"
        )
    if progress is None:
        print("progress module not loaded")
        return
    pp = progress(pr)
    if pp:
        print(
            f"progress 0x{pp:X}  "
            f"coins={pr.i32(pp + GameOffsets.ProgressCoins)}  "
            f"lp={pr.i32(pp + GameOffsets.ProgressLP)}  "
            f"lvl={pr.i32(pp + GameOffsets.ProgressPlayerLevel)}  "
            f"xp={pr.i32(pp + GameOffsets.ProgressTotalXP)}  "
            f"alcoholMax={pr.i32(pp + GameOffsets.ProgressAlcoholMax)}"
        )
    else:
        print("progress: no live instance found")

def coins_cmd(pr, args):
    if get_coins is None or set_coins is None:
        print("Error: set_coins module not loaded")
        return
    pp, cur = get_coins(pr)
    if not pp:
        print("coins: nessuna istanza viva (partita caricata?)")
        return
    if not args:
        print(f"coins: {cur}")
        return

    arg = args[0].strip()
    try:
        if arg[:1] in "+-" and arg[1:].isdigit():
            new = add_coins(pr, int(arg), fallback=False)
        else:
            new = set_coins(pr, int(arg), fallback=False)
        print(f"coins: {cur} -> {new}")
    except (OSError, ValueError) as e:
        print(f"coins: errore: {e}")

def main():
    pr = Process()
    if drinkers is None:
        print("Error: drinkers module not loaded")
        return
    if set_alcohol is None:
        print("Error: set_alcohol module not loaded")
        return
    ds = drinkers(pr)
    cmd = sys.argv[1].lower() if len(sys.argv) > 1 else "status"
    femme = next((d for d in ds if d["femme"]), None)
    player = next((d for d in ds if not d["femme"]), None)

    if cmd == "max" and femme:
        set_alcohol(pr, femme, femme["max"])
    elif cmd == "brink" and femme:
        set_alcohol(pr, femme, femme["max"] - 1)
    elif cmd == "zero" and femme:
        set_alcohol(pr, femme, 0)
    elif cmd == "player0" and player:
        set_alcohol(pr, player, 0)
    elif cmd == "coins+":
        coins_cmd(pr, ["+10"])
    elif cmd == "coins-":
        coins_cmd(pr, ["-10"])
    elif cmd == "coins":
        coins_cmd(pr, sys.argv[2:])
    elif cmd == "level" and set_level is not None:
        set_level(pr, 15)
    elif cmd != "status":
        print(f"unknown command: {cmd}")
        print(USAGE)
        return
    show(pr, ds)

if __name__ == "__main__":
    main()