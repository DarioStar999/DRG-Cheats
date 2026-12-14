
import queue
import threading
import tkinter as tk
from tkinter import ttk

from src.moduleLoader import ModuleLoader
from src.offsets import GameOffsets
from src.process import Process


loader = ModuleLoader()
loader.load_all()

progress = loader.get("progress")
drinkers = loader.get("drinkers")
set_alcohol = loader.get("set_alcohol")
get_coins = loader.get("get_coins")
set_coins = loader.get("set_coins")
add_coins = loader.get("add_coins")
set_level = loader.get("set_level")


class CheatsGUI:
    BG = "#11151d"
    PANEL = "#1a202b"
    FG = "#e8edf5"
    MUTED = "#9ba8ba"
    ACCENT = "#76a9fa"

    def __init__(self, root):
        self.root = root
        self.root.title("DGR Cheats")
        self.root.geometry("620x690")
        self.root.minsize(540, 620)
        self.root.configure(bg=self.BG)

        self.pr = None
        self.ds = []
        self.pp = None
        self.busy = False
        self.events = queue.Queue()
        self.status_var = tk.StringVar(value="Connecting to game...")
        self.pid_var = tk.StringVar(value="PID: —")
        self.base_var = tk.StringVar(value="Base: —")
        self.drinker_vars = {}
        self.stat_vars = {
            key: tk.StringVar(value="—")
            for key in ("coins", "lp", "level", "xp", "alcohol")
        }

        self._style()
        self._build()
        self.root.after(150, self._drain_events)
        self.root.after(500, self.refresh)

    def _style(self):
        style = ttk.Style()
        style.theme_use("clam")
        style.configure("TFrame", background=self.BG)
        style.configure("Panel.TFrame", background=self.PANEL)
        style.configure("TLabel", background=self.BG, foreground=self.FG, font=("Segoe UI", 10))
        style.configure("Muted.TLabel", background=self.BG, foreground=self.MUTED, font=("Segoe UI", 9))
        style.configure("Panel.TLabel", background=self.PANEL, foreground=self.FG, font=("Segoe UI", 10))
        style.configure("Title.TLabel", background=self.BG, foreground=self.FG, font=("Segoe UI Semibold", 21))
        style.configure("CardTitle.TLabel", background=self.PANEL, foreground=self.MUTED, font=("Segoe UI", 9))
        style.configure("Value.TLabel", background=self.PANEL, foreground=self.FG, font=("Segoe UI Semibold", 17))
        style.configure("TButton", font=("Segoe UI Semibold", 9), padding=(10, 7), background="#293446", foreground=self.FG, borderwidth=0)
        style.map("TButton", background=[("active", "#37465d"), ("disabled", "#222a35")])
        style.configure("Accent.TButton", background="#3977d5", foreground="white")
        style.map("Accent.TButton", background=[("active", "#4b8be9")])
        style.configure("TEntry", fieldbackground="#10151d", foreground=self.FG, insertcolor=self.FG, bordercolor="#344052", padding=7)

    def _build(self):
        outer = ttk.Frame(self.root, padding=22)
        outer.pack(fill="both", expand=True)

        header = ttk.Frame(outer)
        header.pack(fill="x", pady=(0, 14))

        ttk.Label(header, text="DGR Cheats", style="Title.TLabel").pack(anchor="w")
        ttk.Label(header, text="Game status and quick tools", style="Muted.TLabel").pack(anchor="w", pady=(2, 0))

        connection = ttk.Frame(outer, style="Panel.TFrame", padding=(14, 11))
        connection.pack(fill="x", pady=(0, 14))

        ttk.Label(connection, textvariable=self.status_var, style="Panel.TLabel").pack(side="left")
        ttk.Button(connection, text="Refresh", command=self.refresh).pack(side="right")

        meta = ttk.Frame(outer)
        meta.pack(fill="x", pady=(0, 14))

        ttk.Label(meta, textvariable=self.pid_var, style="Muted.TLabel").pack(side="left")
        ttk.Label(meta, textvariable=self.base_var, style="Muted.TLabel").pack(side="right")

        stats = ttk.Frame(outer)
        stats.pack(fill="x", pady=(0, 14))

        cards = [
            ("Coins", "coins"),
            ("LP", "lp"),
            ("Level", "level"),
            ("Total XP", "xp"),
            ("Max Alcohol", "alcohol")
        ]

        for i, (title, key) in enumerate(cards):
            stats.columnconfigure(i, weight=1, uniform="card")
            card = ttk.Frame(stats, style="Panel.TFrame", padding=(11, 12))
            card.grid(
                row=0,
                column=i,
                sticky="nsew",
                padx=(0 if i == 0 else 5, 0 if i == len(cards) - 1 else 5)
            )
            ttk.Label(card, text=title, style="CardTitle.TLabel").pack(anchor="w")
            ttk.Label(card, textvariable=self.stat_vars[key], style="Value.TLabel").pack(anchor="w", pady=(5, 0))

        self.drinkers_panel = ttk.Frame(outer, style="Panel.TFrame", padding=14)
        self.drinkers_panel.pack(fill="x", pady=(0, 14))

        ttk.Label(
            self.drinkers_panel,
            text="ALCOHOL STATUS",
            style="CardTitle.TLabel"
        ).pack(anchor="w", pady=(0, 8))

        self.drinker_rows = ttk.Frame(self.drinkers_panel, style="Panel.TFrame")
        self.drinker_rows.pack(fill="x")

        controls = ttk.Frame(outer, style="Panel.TFrame", padding=14)
        controls.pack(fill="x")

        ttk.Label(
            controls,
            text="ACTIONS",
            style="CardTitle.TLabel"
        ).grid(row=0, column=0, columnspan=6, sticky="w", pady=(0, 9))

        self.buttons = []

        self._button(controls, "Max Alcohol", lambda: self._alcohol_action("max"), 1, 0, "Accent.TButton")
        self._button(controls, "Near Max", lambda: self._alcohol_action("brink"), 1, 1)
        self._button(controls, "Zero Alcohol", lambda: self._alcohol_action("zero"), 1, 2)
        self._button(controls, "Player Zero", lambda: self._alcohol_action("player0"), 1, 3)

        ttk.Label(controls, text="Coins", style="Panel.TLabel").grid(row=2, column=0, sticky="w", pady=(12, 0))

        self.coins_entry = ttk.Entry(controls, width=13)
        self.coins_entry.grid(row=2, column=1, sticky="ew", padx=5, pady=(12, 0))

        self._button(controls, "Set", self._set_coins, 2, 2, "Accent.TButton", pady=(12, 0))
        self._button(controls, "+10", lambda: self._add_coins(10), 2, 3, pady=(12, 0))
        self._button(controls, "−10", lambda: self._add_coins(-10), 2, 4, pady=(12, 0))

        ttk.Label(controls, text="Level", style="Panel.TLabel").grid(row=3, column=0, sticky="w", pady=(9, 0))

        self.level_entry = ttk.Entry(controls, width=13)
        self.level_entry.grid(row=3, column=1, sticky="ew", padx=5, pady=(9, 0))

        self._button(controls, "Set", self._set_level, 3, 2, "Accent.TButton", pady=(9, 0))

        for col in range(6):
            controls.columnconfigure(col, weight=1 if col in (1, 2, 3, 4) else 0)

        ttk.Label(
            outer,
            text="Values are automatically refreshed every 2 seconds.",
            style="Muted.TLabel"
        ).pack(anchor="w", pady=(11, 0))

    def _button(self, parent, text, command, row, col, style="TButton", **kwargs):
        pady = kwargs.pop("pady", 2)
        button = ttk.Button(parent, text=text, command=command, style=style)
        button.grid(row=row, column=col, sticky="ew", padx=4, pady=pady)
        self.buttons.append(button)
        return button

    def _run(self, task):
        if self.busy:
            return

        self.busy = True

        for button in self.buttons:
            button.state(["disabled"])

        self.status_var.set("Reading/writing data...")

        def worker():
            try:
                result = task()
                self.events.put((True, result))
            except BaseException as exc:
                self.events.put((False, str(exc)))

        threading.Thread(target=worker, daemon=True).start()

    def refresh(self):
        def read_state():
            pr = Process()
            ds = drinkers(pr) if drinkers else []
            pp = progress(pr) if progress else None

            data = {"pr": pr, "ds": ds, "pp": pp}

            if pp:
                for key, offset in (
                    ("coins", GameOffsets.ProgressCoins),
                    ("lp", GameOffsets.ProgressLP),
                    ("level", GameOffsets.ProgressPlayerLevel),
                    ("xp", GameOffsets.ProgressTotalXP),
                    ("alcohol", GameOffsets.ProgressAlcoholMax)
                ):
                    data[key] = pr.i32(pp + offset)

            return data

        self._run(read_state)

    def _drain_events(self):
        finished = False

        try:
            while True:
                ok, result = self.events.get_nowait()
                finished = True
                self.busy = False

                for button in self.buttons:
                    button.state(["!disabled"])

                if ok and isinstance(result, dict) and "pr" in result:
                    self._show_state(result)
                    self.status_var.set(
                        result.get("notice") or (
                            "Game connected" if result["pp"]
                            else "Game found · no save loaded"
                        )
                    )
                elif ok:
                    self.status_var.set(str(result))
                else:
                    self.status_var.set(f"Error: {result}")

        except queue.Empty:
            pass

        if finished and not self.busy:
            self.root.after(2000, self.refresh)

        self.root.after(150, self._drain_events)

    def _show_state(self, data):
        self.pr, self.ds, self.pp = data["pr"], data["ds"], data["pp"]

        self.pid_var.set(f"PID: {self.pr.pid}")
        self.base_var.set(f"Base: 0x{self.pr.base:X}")

        for key in self.stat_vars:
            self.stat_vars[key].set(
                f"{data[key]:,}" if data.get(key) is not None else "—"
            )

        for child in self.drinker_rows.winfo_children():
            child.destroy()

        self.drinker_vars.clear()

        if not self.ds:
            ttk.Label(
                self.drinker_rows,
                text="No active characters. Load a save or enter a tavern.",
                style="Panel.TLabel"
            ).pack(anchor="w")

        for d in self.ds:
            name = "Femme" if d["femme"] else "Player"
            pct = max(0, min(100, d["pct"] * 100))

            row = ttk.Frame(self.drinker_rows, style="Panel.TFrame")
            row.pack(fill="x", pady=3)

            ttk.Label(
                row,
                text=name,
                style="Panel.TLabel",
                width=10
            ).pack(side="left")

            ttk.Label(
                row,
                text=f"{d['cur']} / {d['max']}  ·  {pct:.0f}%" + (
                    "  ·  BUSTED" if d["busted"] else ""
                ),
                style="Panel.TLabel"
            ).pack(side="left")

            self.drinker_vars[name] = d

    def _require(self, fn, label):
        if not self.pr:
            raise RuntimeError("Game not connected")

        if not fn:
            raise RuntimeError(f"Module {label} is unavailable")

    def _alcohol_action(self, action):
        def update():
            self._require(set_alcohol, "set_alcohol")

            ds = drinkers(self.pr)

            d = (
                next((x for x in ds if x["femme"]), None)
                if action != "player0"
                else next((x for x in ds if not x["femme"]), None)
            )

            if not d:
                raise RuntimeError("Character not found")

            value = {
                "max": d["max"],
                "brink": max(0, d["max"] - 1),
                "zero": 0,
                "player0": 0
            }[action]

            set_alcohol(self.pr, d, value)

            return self._read_again()

        self._run(update)

    def _set_coins(self):
        try:
            value = int(self.coins_entry.get().strip())
        except ValueError:
            self.status_var.set("Enter a valid coin amount")
            return

        def update():
            self._require(set_coins, "set_coins")
            set_coins(self.pr, value)
            return self._read_again()

        self._run(update)

    def _add_coins(self, delta):
        def update():
            self._require(add_coins, "add_coins")
            add_coins(self.pr, delta)
            return self._read_again()

        self._run(update)

    def _set_level(self):
        try:
            value = int(self.level_entry.get().strip())
        except ValueError:
            self.status_var.set("Enter a valid level")
            return

        def update():
            self._require(set_level, "set_level")

            actual, maximum = set_level(self.pr, value)
            data = self._read_again()
            data["notice"] = f"Level set to {actual} (maximum {maximum})"

            return data

        self._run(update)

    def _read_again(self):
        pr = self.pr
        ds = drinkers(pr) if drinkers else []
        pp = progress(pr) if progress else None

        data = {"pr": pr, "ds": ds, "pp": pp}

        if pp:
            for key, offset in (
                ("coins", GameOffsets.ProgressCoins),
                ("lp", GameOffsets.ProgressLP),
                ("level", GameOffsets.ProgressPlayerLevel),
                ("xp", GameOffsets.ProgressTotalXP),
                ("alcohol", GameOffsets.ProgressAlcoholMax)
            ):
                data[key] = pr.i32(pp + offset)

        return data


if __name__ == "__main__":
    root = tk.Tk()
    app = CheatsGUI(root)
    root.mainloop()
