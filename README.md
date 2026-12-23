# DGR Cheats

External cheat menu for **Drunken Goddess Reflux / PUKEY GODDESS SHOT TRICK** (single player), written in C++17 with a native Windows glass interface. 120 features, one `.exe`, no DLL injected, no dependencies.

![Overview](src/img/v2-panoramica.png)

The screenshots show the menu connected to the test program in `tests/`, not to the real game. On Windows 10/11 what is behind the window shows through, blurred.

## Use

1. Start the game and load a save.
2. Run `DGR-Cheats.exe`. If it says *Run as administrator*, do that.
3. `Ins` shows or hides the menu.

- Default keys: `F1` fill the Femme up, `F2` on the brink, `F3` sober her up, `F4` sober yourself up, `F5` freeze her alcohol, `F6` always sober, `F7` see every glass, `F8` +1000 coins. Hover any feature and click the keyboard icon to give it a key (`Del` removes it). Keys only work while the game or the menu is in front.
- **All off**, or closing the menu, turns every toggle off and puts the original values back.
- *Take snapshot* before anything marked permanent, and back up your save file.
- Interface in Italian and English.

## Offsets update themselves

At every start the menu identifies the game build (file version + PE timestamp + image size).

1. Build already seen: it loads the saved profile and checks it.
2. New build: it finds `GUObjectArray` and `FNamePool` by pattern and reads classes, fields and functions from Unreal's own reflection data, then saves the result in `%LOCALAPPDATA%\DGR-Cheats\profiles`.
3. A field that no longer exists disables only the features that need it.
4. If nothing can be read safely, it writes nothing and keeps retrying.

It also works if the game is updated while the menu is open. *Settings > Read offsets again* forces it.

## Status

| | |
|---|---|
| Offsets of build 1.0.1.3088 | from the [documentation repo](https://github.com/DarioStar999/DGR-documentation-REV) |
| Setting coins and alcohol through the game's setters | same functions as the old Python version |
| Engine, all 120 features, auto-offsets | tested end to end against a simulated game process |
| Reflection and game function calls on the **real** game | **not tested yet** |

If the check on game functions fails, they are switched off and the rest keeps working through plain memory writes.

## Features

<details><summary><b>Femme</b> (16)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Fill up | Fills the Femme to her limit: instant bust | `femme.max` |
| On the brink | One point below the limit | `femme.brink` |
| Half full | Exactly 50% of the limit | `femme.half` |
| Sober up | Brings the Femme back to zero | `femme.zero` |
| +5 alcohol | Adds 5 points | `femme.add5` |
| −5 alcohol | Removes 5 points | `femme.sub5` |
| Overkill | Goes past the limit by the rule margin, for the coin bonus | `femme.overkill` |
| Set alcohol | Exact value, clamped to the current limit | `femme.set` |
| Set limit | The lower it is, the sooner she busts | `femme.limit` |
| Halve limit | Femme's limit divided by two | `femme.limithalf` |
| Freeze alcohol | The current value stops changing | `femme.freeze` |
| Always on the brink | Stays one point below: the next drink finishes her | `femme.alwaysbrink` |
| Never recovers | Femme's alcohol can only go up | `femme.norecover` |
| Freeze limit | Stops the Femme's limit from growing | `femme.freezelimit` |
| Bust now | Calls the game's own Bust function | `femme.bust` |
| Undo bust | Clears the Femme's busted state | `femme.unbust` |

</details>

<details><summary><b>Player</b> (14)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Sober now | Clears your alcohol | `player.zero` |
| Always sober | Your alcohol stays at zero, you cannot lose | `player.god` |
| Never bust | You can get drunk but stop one point short | `player.nobust` |
| Freeze alcohol | Your current value stops changing | `player.freeze` |
| Percentage cap | Never go above this % of your limit: handy for tricks that need alcohol | `player.cap` |
| Set alcohol | Exact value, clamped to the current limit | `player.set` |
| Set limit | Limit for the current match only | `player.limit` |
| +10 limit | More headroom in the current match | `player.limit10` |
| Set TP | Trick points for the match | `player.tp` |
| Infinite TP | TP never go down | `player.tplock` |
| Level up in match | Calls LevelUp on your drinker | `player.levelup` |
| Undo bust | Clears the bust and brings you back to zero | `player.unbust` |
| Reset alcohol consumed | Clears the match counter | `player.consumed` |
| Swap with the Femme | Swaps both alcohol levels | `player.swap` |

</details>

<details><summary><b>Progression</b> (26)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Coins | Sets coins with the in-game animation | `coins.set` |
| +100 coins | Adds to the current total | `coins.add100` |
| +1000 coins | Adds to the current total | `coins.add1000` |
| Max coins | Uses the cap defined by the game rules | `coins.max` |
| Infinite coins | Coins never go down | `coins.lock` |
| LP | Remaining lives | `lp.set` |
| Max LP | Lives cap | `lp.max` |
| Infinite LP | Keeps LP at the maximum | `lp.lock` |
| Level | The game clamps it to the maximum level | `level.set` |
| Max level | Asks the game for the cap and sets it | `level.max` |
| Total XP | Accumulated experience | `xp.set` |
| +500 XP | Adds experience | `xp.add` |
| Permanent alcohol limit | Your starting limit in every match | `alcmax.set` |
| Limit bonus | Permanent soul bonus (can be negative) | `alcmax.bonus` |
| Trick hand size | How many tricks you can hold | `hand.limit` |
| Starting tricks | Active tricks at the start | `hand.initial` |
| Current round | Changes the run's round | `round.set` |
| Cleared rounds | Won rounds progress | `round.cleared` |
| Game level | Femme chapter/difficulty | `round.level` |
| Wins in level | Counts towards the next level | `round.wins` |
| Alcohol drunk this run | Used for stats and growth | `run.consumed` |
| Unlock all drinks | Adds every enabled drink to the collection | `drinks.unlock` |
| Rank up held tricks | +1 rank to every trick you hold | `tricks.rankup` |
| Reroll tricks | Replaces every trick with random ones | `tricks.reroll` |
| Reset to starter tricks | Puts the hand back to the starting one | `tricks.initial` |
| Mark tricks as seen | Clears every NEW badge | `tricks.seen` |

</details>

<details><summary><b>Match</b> (15)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Coin gain multiplier | Coins received times this value | `coin.gain` |
| Everything free in match | Coin costs become zero | `coin.free` |
| Broke Femme | The Femme earns no coins | `coin.femme` |
| Fill gauge | Fills the Fam rule bar | `gauge.max` |
| Empty gauge | Clears the Fam rule bar | `gauge.zero` |
| Gauge always empty | The Femme never triggers her rule | `gauge.lock` |
| Turn | Changes the turn number | `turn.set` |
| Freeze turn | The turn counter does not advance | `turn.freeze` |
| Always win the coin flip | The coin flip counts as won | `flip.win` |
| Tricks never sealed | Cancels the Femme's seals and face-down cards | `tricks.unseal` |
| Clear seals | Frees tricks right away, refreshing the cards | `tricks.clearseals` |
| Turn cards face up | Flips face-down tricks | `tricks.faceup` |
| Tricks without requirements | The base alcohol requirement becomes zero | `tricks.noreq` |
| Shuffle the deck | Shuffles the remaining drinks | `deck.shuffle` |
| Sort the deck | Puts drinks in a predictable order | `deck.sort` |

</details>

<details><summary><b>Glasses</b> (8)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| See every glass | Each new glass is revealed at once | `glass.peek` |
| Open the glasses | Uses OpenToPlayer: refreshes labels too | `glass.open` |
| Close the glasses | Hides the contents again | `glass.close` |
| Blindfolded Femme | The Femme never knows what is in the glasses | `glass.blind` |
| Drink strength | 0 = alcohol-free, 2 = double. Applies to both sides | `drink.alcohol` |
| Drink TP | Multiplies the trick points of every drink | `drink.tp` |
| Auto trap | You stay dry while she drinks double: resets you to zero and doubles each of her sips | `drink.trap` |
| Reset drinks | Puts every drink back to its default values | `drink.reset` |

</details>

<details><summary><b>Rules</b> (13)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Coin cap | How many coins you can own | `rule.maxcoins` |
| Alcohol limit cap | How far your limit can grow | `rule.maxalc` |
| Level cap | Highest level you can reach | `rule.maxlevel` |
| Coins per overkill | Reward for each point past the limit | `rule.overkillcoin` |
| Overkill margin | Points past the limit to trigger overkill | `rule.overkillmargin` |
| Coins per discard | Value of each discarded card | `rule.discard` |
| More special drinks | Weight of special drinks in the deck | `rule.special` |
| Fam gauge length | The longer it is, the later her rule triggers | `rule.gauge` |
| Starting coins | For the next new game | `rule.initcoins` |
| Starting alcohol limit | For the next new game | `rule.initalc` |
| Free rerolls | The base reroll cost becomes zero | `rule.reroll` |
| Victory reward | Coin multiplier at the end of a match | `rule.victory` |
| Uses before self-destruct | How often you can overuse the same trick | `rule.selfdestruct` |

</details>

<details><summary><b>Exploration</b> (15)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Infinite searches | The search counter never drops | `search.infinite` |
| Searches left | For the current exploration only | `search.count` |
| Maximum searches | Cap for the next explorations | `search.max` |
| Next search free | The next search costs nothing | `search.skipcost` |
| End exploration | Jumps straight to the next phase | `search.end` |
| Refresh soul spots | Recomputes the souls available in the room | `search.refresh` |
| Guaranteed rabbit | Appearance chance set to 100% | `rabbit.always` |
| Guaranteed coin rabbit | Appearance chance set to 100% | `rabbit.coin` |
| No trip deaths | Clears both chances | `trip.never` |
| Free souls | No coin cost | `soul.free` |
| Souls always available | Every eligible soul is sure to appear | `soul.guaranteed` |
| Souls per win | How many souls show up after a match | `soul.drops` |
| Unique souls | Chance of unique souls | `soul.unique` |
| Get every soul | Permanent: take a snapshot first | `soul.all` |
| Get every key item | Permanent: take a snapshot first | `key.all` |

</details>

<details><summary><b>World and save</b> (13)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Game speed | Slows down or speeds up everything | `world.speed` |
| Character speed | Only your character while exploring | `world.player` |
| Femme speed | Slows down or speeds up her animations | `world.femme` |
| Field of view | Degrees while exploring; the game may clamp it | `world.fov` |
| Movement speed | Percentage while exploring; the game may clamp it | `world.move` |
| No special effects | Turns off full-screen effects | `fx.special` |
| Clear vision | Turns off the drunk distortion | `fx.drunk` |
| No negative flashes | Turns off the inverted flash on strong drinks | `fx.nega` |
| Skip tutorials | Marks every help screen as seen | `save.tutorials` |
| Copy into the save | Moves coins, LP, level and XP into the SaveGame | `save.sync` |
| Save now | Calls the game's own save | `save.now` |
| Take snapshot | Stores your current stats | `snap.save` |
| Restore snapshot | Puts the stored stats back | `snap.load` |

</details>

## Command line

```
dgr-cli status
dgr-cli list
dgr-cli offsets
dgr-cli resolve
dgr-cli run coins.set 5000
dgr-cli hold player.god
```

## Build

Windows, Visual Studio 2022 with the C++ desktop workload: run `build.bat`.

Linux, mingw-w64:

```
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
ninja -C build
```

Tests: add `-DDGR_TESTS=ON` (GCC only) and run `e2e.exe` from the build folder. It starts a fake game that has UE objects, names and reflection, and runs every feature against it.

To add a feature, add one entry in `src/game/catalog.cpp`: GUI, CLI, hotkeys, availability check and restore come with it.
