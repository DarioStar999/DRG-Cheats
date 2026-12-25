# DGR Cheats

External cheat menu for **Drunken Goddess Reflux / PUKEY GODDESS SHOT TRICK** (single player), written in C++17 with a native Windows glass interface. 376 features, one `.exe`, no DLL injected, no dependencies.

![Overview](src/img/v2-panoramica.png)
![Fun](src/img/v2-divertimento.png)

The screenshots show the menu connected to the test program in `tests/`, not to the real game. On Windows 10/11 what is behind the window shows through, blurred.

## Use

1. Start the game and load a save.
2. Run `DGR-Cheats.exe`. If it says *Run as administrator*, do that.
3. `Ins` shows or hides the menu.

- Default keys: `F1` fill the Femme up, `F2` on the brink, `F3` sober her up, `F4` sober yourself up, `F5` freeze her alcohol, `F6` always sober, `F7` see every glass, `F8` +1000 coins. Hover any feature and click the keyboard icon to give it a key (`Del` removes it). Keys only work while the game or the menu is in front.
- **All off**, or closing the menu, turns every toggle off and puts the original values back.
- Run *Back up saves* before anything marked permanent. It copies your save files to `%LOCALAPPDATA%\DGR-Cheats\backup`. Snapshots only hold stats such as coins and level.
- *Combos* switch on several features at once. Turning one off leaves alone whatever you had already switched on.
- Movement, flying and the size of your character work only while exploring.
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
| Engine, all 376 features, auto-offsets | tested end to end against a simulated game process |
| Reading offsets on the **real** game | works on build 1.0.2.3104: 160 of 160 fields, 1347 functions, 0 missing |
| Game function calls and each feature's effect on the **real** game | **not tested yet** |

If the check on game functions fails, they are switched off and the rest keeps working through plain memory writes.

## Features

<details><summary><b>Femme</b> (38)</summary>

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
| Alcohol percentage | Brings the Femme to this % of her limit | `femme.percent` |
| Random alcohol | Any level below the limit | `femme.random` |
| Make her take a sip | Adds points the way the game does | `femme.drink` |
| Double limit | Longer match: she holds twice as much | `femme.limitdouble` |
| Original limit | Restores the limit set by the game | `femme.limitdefault` |
| Alcohol drip | Rises this many points per second, up to one below the limit | `femme.drip` |
| Never below this % | She cannot get more sober than this | `femme.floor` |
| Shrinking limit | Every 5 seconds her limit drops by this much | `femme.shrink` |
| Fixed limit | The Femme's limit stays at this value | `femme.holdlimit` |
| Femme without TP | Her trick points stay at zero | `femme.notp` |
| Never levels up | Her level threshold becomes unreachable | `femme.nolevel` |
| Level her up | Calls LevelUp on the Femme | `femme.levelup` |
| Endless match | The Femme never busts | `femme.immortal` |
| Stop animation | Stops the animation she is playing | `femme.stopanim` |
| When she uses her tricks | Alcohol % she needs before playing them | `femme.trickpct` |
| Femme without tricks | Her tricks need 101% alcohol | `femme.notricks` |
| No combos | She no longer pairs two tricks | `femme.nocombo` |
| AI: Amaretto pick | Chance that the Femme picks it (0-1) | `ai.amaretto` |
| AI: centre glass | Chance to take it when it is weak (0-1) | `ai.center` |
| AI: caution | Distance from her limit at which she gets careful | `ai.margin` |
| AI: when she worries | Share of her limit that alarms her | `ai.threshold` |
| AI: when she targets you | Your alcohol level that changes her strategy | `ai.player` |

</details>

<details><summary><b>Player</b> (27)</summary>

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
| Alcohol percentage | Brings you to this % of your limit | `player.percent` |
| Take a sip | Adds points the way the game does | `player.drink` |
| Double limit | For the current match only | `player.limitdouble` |
| Original limit | Restores the limit you started with | `player.limitdefault` |
| Fast detox | Sober up by this many points per second | `player.detox` |
| Growing limit | Every 5 seconds your limit rises by this much | `player.grow` |
| Fixed limit | Your limit stays at this value | `player.holdlimit` |
| Safety net | Past 90% you go back to this % | `player.net` |
| Iron liver | You only absorb this % of each sip | `player.halfdose` |
| +10 TP | Adds trick points | `player.tpadd` |
| TP rain | This many trick points per second | `player.tprain` |
| Easy level up | Threshold to level up during a match | `player.easylevel` |
| Start clean | Resets your state to the start of the match | `player.reset` |

</details>

<details><summary><b>Progression</b> (45)</summary>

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
| Add coins | Any amount you like | `coins.add` |
| Double coins | Current total times two | `coins.double` |
| Empty wallet | Sets coins to zero | `coins.zero` |
| Coin rain | This many coins per second | `coins.rain` |
| Coin floor | You never drop below this amount | `coins.floor` |
| Tip jar | Extra % on every income | `coins.bonus` |
| Add LP | Extra lives | `lp.add` |
| Reset LP | Back to the game's full value | `lp.reset` |
| Add levels | Goes up by as many levels as you like | `level.add` |
| Add XP | Any amount you like | `xp.addn` |
| Passive XP | This much experience per second | `xp.rain` |
| Raise permanent limit | Extra points for every future match | `alcmax.add` |
| Recalculate limit | The game recounts it with every bonus | `alcmax.refresh` |
| Starting tricks bonus | Added to the starting tricks | `hand.bonus` |
| Soul capacity | How many souls you can carry | `soul.capacity` |
| Soul variety | How many different souls you can have | `soul.variety` |
| Next round | Moves on by one round | `round.next` |
| Mark round as won | +1 cleared round | `round.clear` |
| Unlock an ending | By number. Permanent: back up your saves first | `ending.unlock` |

</details>

<details><summary><b>Match</b> (22)</summary>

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
| Skip a turn | The counter moves on by one | `turn.next` |
| Back to turn one | Resets the turn counter | `turn.reset` |
| Add gauge | Brings the Fam rule closer | `gauge.add` |
| Match prices | 0.5 = half price, 2 = double | `coin.price` |
| Femme's earnings | Multiplies the coins she receives | `coin.femmerate` |
| Replay the round | As after a draw | `match.redo` |
| Reversed choice | Turns on the flag that reverses the glass choice | `match.reverse` |

</details>

<details><summary><b>Glasses</b> (16)</summary>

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
| All the same | Every drink has exactly this much alcohol | `drink.exact` |
| Strength cap | No drink goes above this value | `drink.cap` |
| Strength floor | No drink is weaker than this | `drink.min` |
| Spike | Adds points to every drink | `drink.plus` |
| Boosted specials | Multiplies special drinks only | `drink.specials` |
| Same TP for all | Every drink gives this many trick points | `drink.tpexact` |
| Straight drinks | They ignore effects applied to the glass | `drink.pure` |
| Auto open | Opens each new glass, label included | `glass.auto` |

</details>

<details><summary><b>Rules</b> (21)</summary>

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
| Weak specials weight | How often weak ones come up | `rule.weak` |
| Strong specials weight | How often powerful ones come up | `rule.strong` |
| Minimum normal drinks | Guaranteed share of the deck | `rule.basemin` |
| Challenge starting coins | For the next Challenge run | `rule.challenge` |
| Tricks at new game | For the next new game | `rule.starttricks` |
| Search divisor | The lower it is, the more searches you get | `rule.searchdiv` |
| Femme room level | Level from which you can retreat | `rule.famroom` |
| Combo cost | Cost % when the Femme pairs two tricks | `rule.pairs` |

</details>

<details><summary><b>Exploration</b> (46)</summary>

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
| Get every soul | Permanent: back up your saves first | `soul.all` |
| Get every key item | Permanent: back up your saves first | `key.all` |
| Run speed | In cm per second, beyond the options menu | `move.walk` |
| Gravity | 1 = normal, 0.2 = Moon | `move.gravity` |
| Jump force | Also used by the Jump feature | `move.jumpforce` |
| Jump | The game has no jump: here it is | `move.jump` |
| Rocket | Shoots you upwards | `move.rocket` |
| Acceleration | The higher, the snappier | `move.accel` |
| Air control | How much you can steer in the air (0-1) | `move.air` |
| Step over things | Height in cm you can walk over | `move.step` |
| Camera turn rate | Multiplies camera rotation | `move.camera` |
| Fly | Move without touching the ground | `move.fly` |
| Ghost | Fly through walls. Turn it off inside a room | `move.ghost` |
| Save position | The spot where you are now | `tp.save` |
| Teleport there | Back to the saved position | `tp.load` |
| +1 search | One more try in this exploration | `search.add` |
| Searches cost nothing | No spot in the room uses up tries | `search.free` |
| Winner's room | Enables the spots that show up after a win | `search.win` |
| Loser's room | Enables the spots that show up after a loss | `search.lose` |
| Interact from any side | No need to stand in front of objects | `search.anyside` |
| Interact even after losing | Objects usable after a defeat too | `search.loser` |
| Hide key items | Removes displayed key items from the room | `key.hide` |
| Refresh key items | Redraws the ones displayed in the room | `key.refresh` |
| Surprise key item | A random one, permanent | `key.random` |
| Surprise soul | A random one, permanent | `soul.random` |
| Equal soul odds | Rare ones show up as often as common ones | `soul.equal` |
| Clear soul spots | Removes the souls assigned to the room | `soul.reassign` |
| Stay on this level | The game level does not advance by itself | `soul.stay` |
| No rabbits | The rabbit no longer appears | `rabbit.never` |
| Make the rabbit vanish | In its puff of smoke | `rabbit.vanish` |
| Rabbit memo | Marks it as already collected | `rabbit.memo` |
| Floating objects | How far they rise when you look at them | `search.lift` |
| Popping objects | How much they grow when you look at them | `search.pop` |

</details>

<details><summary><b>World and save</b> (22)</summary>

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
| Back up saves | Into DGR-Cheats\backup, with date and time | `save.backup` |
| Take snapshot 2 | A second slot for your stats | `snap2.save` |
| Restore snapshot 2 | Puts back the stats from slot 2 | `snap2.load` |
| Take snapshot 3 | A third slot for your stats | `snap3.save` |
| Restore snapshot 3 | Puts back the stats from slot 3 | `snap3.load` |
| Autosave | Every so many minutes | `save.auto` |
| See tutorials again | The opposite of Skip tutorials | `save.help` |
| Bar bonus | Makes it ready to be collected again | `save.bar` |
| Mark Femme as beaten | Permanent: back up your saves first | `save.famwon` |

</details>

<details><summary><b>Tricks and deck</b> (28)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Set rank | For every trick you hold | `tricks.rank` |
| Reset ranks | Every trick goes back to its base rank | `tricks.rankreset` |
| Surprise trick | Adds a random one, even past the limit | `tricks.add` |
| Trick pack | Several random tricks at once | `tricks.addmany` |
| Trick by number | Adds the one with this ID | `tricks.byid` |
| Special tricks only | Adds three special tricks | `tricks.allspecial` |
| Empty hand | Throws every trick away | `tricks.clear` |
| Store this hand | Writes it into the save | `tricks.store` |
| Recall stored hand | Reads the tricks back from the save | `tricks.restore` |
| Clean trick effects | Removes temporary states from tricks | `tricks.state` |
| All selectable | No trick stays greyed out | `tricks.select` |
| Tricks never expire | Temporary ones stay in your hand | `tricks.keep` |
| Temporary duration | Turns before they disappear | `tricks.expire` |
| Open glasses too | Tricks no longer need a covered glass | `tricks.anyglass` |
| Equal trick odds | Rare ones come up as often as common ones | `tricks.equal` |
| Lucky draw | Almost only special tricks come up | `tricks.rare` |
| Hidden tricks | Enables disabled ones: they may be unfinished | `tricks.hidden` |
| Hidden drinks | Enables disabled ones: they may be unfinished | `drinks.hidden` |
| New deck | Rebuilds the deck from scratch | `deck.new` |
| Surprise drink in deck | Slips in a random one | `deck.random` |
| Drink by number | Puts the one with this ID into the deck | `deck.byid` |
| Heavy deck | Adds the three strongest drinks | `deck.strong` |
| Light deck | Adds the three weakest drinks | `deck.weak` |
| Special deck | Adds up to ten different special drinks | `deck.specials` |
| Drink to hand | Gives you a random one | `deck.hand` |
| Return drinks to deck | The ones in your hand | `deck.return` |
| Bless a drink | By ID, with the game's blessing effect | `deck.bless` |
| Ban a drink | By ID: it stops showing up in this match | `deck.ban` |

</details>

<details><summary><b>Fun</b> (45)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Femme size | 2 = giant, 0.5 = pocket size | `fun.femme` |
| Glass size | Huge mugs or tiny shots | `fun.glass` |
| Board size | The score board | `fun.board` |
| Your size | While exploring: ant or colossus | `fun.self` |
| Pancake Femme | Short and very wide | `fun.pancake` |
| Noodle Femme | Tall and very thin | `fun.noodle` |
| Jelly Femme | She keeps squashing and stretching | `fun.breath` |
| Dancing glasses | They pulse to the beat | `fun.bounce` |
| Spinning glasses | Degrees per second, in steps | `fun.spinglass` |
| Spinning Femme | Degrees per second, in steps | `fun.spinfemme` |
| Swaying Femme | Sways by this many degrees | `fun.sway` |
| Seasick | The board rolls like on a ship | `fun.swayboard` |
| Invisible Femme | Drink against thin air | `fun.ghostfemme` |
| Invisible glasses | The ones on the table right now | `fun.ghostglass` |
| Invisible board | No score in sight | `fun.ghostboard` |
| Slosh the liquids | A wave in the board's tubes | `board.slosh` |
| Storm in the tubes | The liquids never settle | `board.storm` |
| Bubble fountain | A burst on both sides | `board.burst` |
| Sparkling | Endless bubbles, one side at a time | `board.fizz` |
| Level seesaw | The tubes go up and down: just for show | `board.wave` |
| Tilt the board | The game's own animation | `board.tilt` |
| Straighten the board | Undoes the tilt | `board.straight` |
| Earthquake | Shakes the board | `board.shake` |
| Flip the board | Shows the other side | `board.rotate` |
| Glowing board | Keeps the trick glow on | `board.glow` |
| Drunk time | Keeps speeding up and slowing down | `time.drunk` |
| The more you drink, the slower | Time follows your alcohol | `time.yours` |
| The more she drinks, the faster | Time follows the Femme's alcohol | `time.hers` |
| Freeze time | Everything stands still until you turn it off | `time.stop` |
| Hiccups | A quick jolt every few seconds | `time.hiccup` |
| Mirror | You always share her alcohol %, without busting | `fun.mirror` |
| Vampire | Every sip you take goes to her instead | `fun.vampire` |
| Communicating vessels | When she drinks, you sober up by as much | `fun.seesaw` |
| Surprise swap | Swaps your alcohol every so many seconds | `fun.swapper` |
| Chaos | Every so many seconds, random alcohol for both | `fun.chaos` |
| Russian roulette | One of you ends up one point from the limit | `fun.roulette` |
| Double or nothing | 50%: coins doubled or gone | `fun.doubleup` |
| Slot machine | Costs 50 coins, pays up to 5000 | `fun.slot` |
| Sponsor | Coins for every point the Femme drinks | `fun.sponsor` |
| Professional drinker | Coins for every point you drink | `fun.paid` |
| Mystery drinks | Random strengths from 0 to 15 | `fun.random` |
| Upside down | Strong ones become weak and vice versa | `fun.invert` |
| Bomb glass | One drink in six is worth 50, the rest zero | `fun.bomb` |
| Icy floor | You slide everywhere while exploring | `fun.ice` |
| Kangaroo | You keep hopping while exploring | `fun.hop` |

</details>

<details><summary><b>Hard mode</b> (18)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| In the dark | You never see what is in the glasses | `hard.blind` |
| Psychic Femme | She always knows every glass | `hard.oracle` |
| Lightweight | Your limit stays very low | `hard.limit` |
| Iron Femme | Her limit stays very high | `hard.herlimit` |
| Sobering Femme | She loses this many points every 5 seconds | `hard.detox` |
| Open bar | You drink this many points every 5 seconds | `hard.drip` |
| Sealed tricks | Win without using tricks | `hard.sealed` |
| Face-down tricks | Use them without knowing which is which | `hard.facedown` |
| Vow of poverty | You earn no coins in matches | `hard.poor` |
| Inflation | Everything costs three times as much in matches | `hard.prices` |
| Unlucky flip | You always lose the coin flip | `hard.flip` |
| Guaranteed combo | The Femme always pairs two tricks | `hard.combo` |
| Femme unleashed | She uses tricks even when sober | `hard.tricks` |
| Full repertoire | Her tricks no longer wait for unlocked drinks | `hard.unlocked` |
| Quick rule | The Fam gauge fills with just this much | `hard.gauge` |
| One life | LP never go above 1 | `hard.onelife` |
| Killer floor | Tripping is always fatal | `hard.trip` |
| Single search | For the next explorations | `hard.search` |

</details>

<details><summary><b>Style</b> (30)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Red filter | Nightclub lights, strength in % | `tint.red` |
| Blue filter | Cold night, strength in % | `tint.blue` |
| Absinthe filter | Everything green, strength in % | `tint.green` |
| Sunset filter | Warm and golden, strength in % | `tint.gold` |
| Pink filter | Cotton candy, strength in % | `tint.pink` |
| Dim lights | Darkens the screen, strength in % | `tint.dark` |
| Fog | Veils everything in white, strength in % | `tint.fog` |
| Rainbow | Colours drift slowly, strength in % | `tint.rainbow` |
| Blurry eyes | The screen gets darker the more you drink | `tint.drunk` |
| Curtain | From black to the scene in three seconds | `tint.curtain` |
| Cinema bars | Widescreen with black bars | `cam.cinema` |
| Aspect ratio | 2.39 = cinema, 1.33 = old TV | `cam.ratio` |
| Unlimited FOV | While exploring, past the options maximum | `cam.fov` |
| Drunk FOV | The view breathes while exploring | `cam.wobble` |
| Drunk effect level | How much the screen warps | `fx.level` |
| Negative flash | The same one strong drinks trigger | `fx.pulse` |
| Stop the flash | Cuts the current one short | `fx.pulsestop` |
| Flash threshold | Minimum drink alcohol that triggers them | `fx.negamin` |
| Flash contrast | How marked they are | `fx.negacontrast` |
| Flash beats | How many pulses each one has | `fx.negabeats` |
| Heartbeat volume | 0 removes it, 1 is full | `fx.negavolume` |
| Pause the music | Sound effects stay on | `music.pause` |
| Fade the music out | Silence in three seconds | `music.stop` |
| Restart the music | Puts back the right track for the scene | `music.refresh` |
| Dialogue speed | Multiplies text speed | `text.speed` |
| Hide dialogue | For clean screenshots | `text.hide` |
| Put the board away | Leaves the scene with its own animation | `board.away` |
| Invert vertical look | Mouse and gamepad together | `look.invert` |
| Look sensitivity | The options value, for mouse and gamepad | `look.sens` |
| Graphics quality | Options index: 0 is the lowest | `gfx.quality` |

</details>

<details><summary><b>Combos</b> (18)</summary>

| Feature | What it does | CLI id |
|---|---|---|
| Invincible | Always sober, infinite LP, TP and coins | `combo.god` |
| X-ray | Visible glasses, free tricks, clear vision | `combo.xray` |
| Tourist | Explore with no limits, costs or falls | `combo.tourist` |
| Tycoon | High income, free rerolls and matches | `combo.tycoon` |
| Magician | Tricks with no requirements, expiry or seals | `combo.magician` |
| Speed run | Fast game, quick dialogue, fragile Femme | `combo.rush` |
| Disarmed Femme | No tricks, combos, TP, coins or rule | `combo.doll` |
| Party | Rainbow, dancing glasses and bubbles | `combo.party` |
| Hangover | Drunk time, seasickness and blurry eyes | `combo.hangover` |
| Casino | Mystery drinks, surprise swaps and a sponsor | `combo.casino` |
| Film noir | Black bars, dim lights and slow time | `combo.film` |
| Moonwalk | Low gravity, high jumps and air control | `combo.moon` |
| Nightmare | In the dark, one life, psychic unleashed Femme | `combo.nightmare` |
| Monk | No tricks, coins or help: just you and the glasses | `combo.monk` |
| Head start | 5000 coins, 9 LP and a permanent limit of 60 | `combo.start` |
| Finishing move | You at zero, her one point from the limit | `combo.finish` |
| Auto win | From this turn on the Femme stays one point from the limit | `auto.finish` |
| Comeback | While you are drunker than her, you sober up by this much per second | `auto.comeback` |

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

Tests: add `-DDGR_TESTS=ON` (GCC only) and run `e2e.exe` from the build folder. It starts a fake game that has UE objects, names and reflection, and runs every feature against it. `e2e.exe core` and `e2e.exe sweep` run the two halves separately.

To add a feature, add one entry in `src/game/catalog.cpp` or `src/game/catalog_more.cpp`: GUI, CLI, hotkeys, availability check and restore come with it.
