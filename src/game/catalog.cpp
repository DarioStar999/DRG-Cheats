// Tutte le funzioni del menu. Per aggiungerne una basta una riga qui: GUI, CLI, hotkey,
// controllo di disponibilita' e ripristino dei valori funzionano da soli.
#include <algorithm>
#include <cmath>
#include <fstream>

#include "features.h"

#define ST "DrinkerStatusComponent."
#define PP "PlayerProgressSubsystem."
#define MG "MainGameSubsystem."
#define RU "MainGameRuleDataAsset."
#define DR "DrinkDataAsset."
#define SK "SkillItemDataAsset."
#define LV "GameLevelDataAsset."
#define SG "SaveGame."
#define SE "SearchModeSubsystem."
#define US "GameUserSettings."
#define SO "SoulDataAsset."

namespace {
using E = Engine&;
using Obj = std::function<u64(E)>;

u64 femme(E e) { u64 c = e.game.femme(); e.need(c, "Femme non presente", "Femme not present"); return c; }
u64 player(E e) { u64 c = e.game.player(); e.need(c, "giocatore non presente", "player not present"); return c; }
u64 prog(E e) { u64 c = e.game.progress(); e.need(c, "carica prima un salvataggio", "load a save first"); return c; }
u64 match(E e) { u64 c = e.game.match(); e.need(c, "entra in una sfida", "enter a match"); return c; }
u64 rule(E e) { u64 c = e.game.rule(); e.need(c, "regole non caricate", "rules not loaded"); return c; }
u64 save(E e) { u64 c = e.game.save(); e.need(c, "carica prima un salvataggio", "load a save first"); return c; }
u64 only(E e, const char* cls) { u64 c = e.game.one(cls); e.need(c, "oggetto non caricato ora", "object not loaded right now"); return c; }
u64 search(E e) { return only(e, "SearchModeSubsystem"); }
u64 settings(E e) { return only(e, "GameUserSettings"); }

// scrittura diretta, usata dai freeze: niente game thread, nessuna attesa
void pour(E e, u64 c, int v) {
    if (e.game.geti(c, ST "AlcoholCurrent") == v) return;
    int mx = e.game.geti(c, ST "AlcoholMax");
    e.game.seti(c, ST "AlcoholCurrent", v);
    e.game.set<float>(c, ST "AlcoholCurrentPercent", mx > 0 ? std::min(1.f, float(v) / mx) : 0.f);
}

int alc(E e, u64 c) { return e.game.geti(c, ST "AlcoholCurrent"); }
int lim(E e, u64 c) { return e.game.geti(c, ST "AlcoholMax"); }

std::string snapFile() {
    std::wstring w = dataDir() + L"\\snapshot.ini";
    int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    s.resize(n - 1);
    return s;
}

const char* const kSnap[] = {PP "CurrentCoins", PP "CurrentAlcoholMax", PP "PersistentAlcoholMaxBonus", PP "CurrentLP",
                             PP "CurrentMaxLP", PP "CurrentPlayerLevel", PP "CurrentTotalXP", PP "BaseHandLimit",
                             PP "InitialActiveTrickCount", PP "CurrentRound", PP "ClearedRound",
                             PP "CurrentGameLevel", PP "CurrentLevelWinCount"};
}  // namespace

void Engine::build() {
    auto add = [&](const char* id, Cat c, Kind k, const char* it, const char* en, const char* itD, const char* enD,
                   std::vector<std::string> needs) -> Feature& {
        Feature f;
        f.id = id; f.cat = c; f.kind = k; f.it = it; f.en = en; f.itD = itD; f.enD = enD;
        f.needs = std::move(needs);
        list_.push_back(std::move(f));
        return list_.back();
    };
    auto range = [](Feature& f, double def, double mn, double mx, double step = 1) {
        f.def = def; f.min = mn; f.max = mx; f.step = step;
    };
    // Valore: usa il setter del gioco (aggiorna la UI) e, se non si puo', scrive il campo
    auto value = [&](const char* id, Cat c, const char* it, const char* en, const char* itD, const char* enD, Obj obj,
                     const char* field, double def, double mn, double mx, const char* setter = "", const char* param = "") {
        Feature& f = add(id, c, Kind::Value, it, en, itD, enD, {field});
        range(f, def, mn, mx);
        std::string fld = field, fn = setter;
        f.read = [=](E e) { return e.game.getNum(obj(e), fld); };
        f.run = [=](E e, double v) {
            u64 o = obj(e);
            if (!fn.empty() && e.game.canCall(fn)) {
                try {
                    e.game.call(o, fn, {Arg::i(param, i32(v))});
                    return;
                } catch (const MemError& x) {
                    e.say(std::string("scrittura diretta: ") + x.what(), std::string("direct write: ") + x.what());
                }
            }
            e.game.setNum(o, fld, v);
        };
    };
    // Interruttore che mantiene un campo a un valore e lo ripristina quando si spegne
    auto keep = [&](const char* id, Cat c, const char* it, const char* en, const char* itD, const char* enD, Obj obj,
                    const char* field, double v) {
        Feature& f = add(id, c, Kind::Toggle, it, en, itD, enD, {field});
        std::string fld = field;
        f.tick = [=](E e, double) { e.hold(obj(e), fld, v); };
    };
    auto keepValue = [&](const char* id, Cat c, const char* it, const char* en, const char* itD, const char* enD, Obj obj,
                         const char* field, double def, double mn, double mx, double step = 1) {
        Feature& f = add(id, c, Kind::ToggleValue, it, en, itD, enD, {field});
        range(f, def, mn, mx, step);
        std::string fld = field;
        f.tick = [=](E e, double v) { e.hold(obj(e), fld, v); };
        f.read = [=](E e) { return e.game.getNum(obj(e), fld); };
    };
    // Come sopra ma su tutti gli oggetti di una classe
    auto keepAll = [&](const char* id, Cat c, const char* it, const char* en, const char* itD, const char* enD,
                       std::vector<std::string> classes, const char* field, double v) {
        Feature& f = add(id, c, Kind::Toggle, it, en, itD, enD, {field});
        std::string fld = field;
        f.tick = [=](E e, double) {
            for (auto& k : classes) for (u64 o : e.game.live(k)) e.hold(o, fld, v);
        };
    };
    auto keepAllValue = [&](const char* id, Cat c, const char* it, const char* en, const char* itD, const char* enD,
                            const char* cls, const char* field, double def, double mn, double mx) {
        Feature& f = add(id, c, Kind::ToggleValue, it, en, itD, enD, {field});
        range(f, def, mn, mx);
        std::string fld = field, k = cls;
        f.tick = [=](E e, double v) { for (u64 o : e.game.live(k)) e.hold(o, fld, v); };
    };
    auto action = [&](const char* id, Cat c, const char* it, const char* en, const char* itD, const char* enD,
                      std::vector<std::string> needs, std::function<void(E)> fn) {
        add(id, c, Kind::Action, it, en, itD, enD, std::move(needs)).run = [=](E e, double) { fn(e); };
    };
    // Azione che chiama una funzione del gioco senza argomenti
    auto invoke = [&](const char* id, Cat c, const char* it, const char* en, const char* itD, const char* enD, Obj obj,
                      const char* fn) {
        std::string f = fn;
        action(id, c, it, en, itD, enD, {f + "()"}, [=](E e) { e.game.call(obj(e), f); });
    };
    auto toggle = [&](const char* id, Cat c, const char* it, const char* en, const char* itD, const char* enD,
                      std::vector<std::string> needs, std::function<void(E, double)> tick) -> Feature& {
        Feature& f = add(id, c, Kind::Toggle, it, en, itD, enD, std::move(needs));
        f.tick = std::move(tick);
        return f;
    };
    const std::vector<std::string> kAlc = {ST "AlcoholCurrent", ST "AlcoholMax", ST "AlcoholCurrentPercent"};

    // ============================================================ FEMME
    Cat C = Cat::Femme;
    action("femme.max", C, "Al massimo", "Fill up", "Porta la Femme al limite: bust immediato", "Fills the Femme to her limit: instant bust", kAlc,
           [](E e) { u64 c = femme(e); e.setAlcohol(c, lim(e, c)); });
    action("femme.brink", C, "Sull'orlo", "On the brink", "Un punto sotto il limite", "One point below the limit", kAlc,
           [](E e) { u64 c = femme(e); e.setAlcohol(c, lim(e, c) - 1); });
    action("femme.half", C, "A metà", "Half full", "Esattamente il 50% del limite", "Exactly 50% of the limit", kAlc,
           [](E e) { u64 c = femme(e); e.setAlcohol(c, lim(e, c) / 2); });
    action("femme.zero", C, "Azzera", "Sober up", "Riporta la Femme a zero", "Brings the Femme back to zero", kAlc,
           [](E e) { e.setAlcohol(femme(e), 0); });
    action("femme.add5", C, "+5 alcol", "+5 alcohol", "Aggiunge 5 punti", "Adds 5 points", kAlc,
           [](E e) { u64 c = femme(e); e.setAlcohol(c, alc(e, c) + 5); });
    action("femme.sub5", C, "−5 alcol", "−5 alcohol", "Toglie 5 punti", "Removes 5 points", kAlc,
           [](E e) { u64 c = femme(e); e.setAlcohol(c, alc(e, c) - 5); });
    action("femme.overkill", C, "Overkill", "Overkill", "Supera il limite del margine previsto dalle regole, per il bonus monete",
           "Goes past the limit by the rule margin, for the coin bonus", {ST "AlcoholCurrent", ST "AlcoholMax", RU "OverkillAlcoholMargin"},
           [](E e) { u64 c = femme(e); e.setAlcohol(c, lim(e, c) + std::max(1, e.game.geti(rule(e), RU "OverkillAlcoholMargin")), false); });
    {
        Feature& f = add("femme.set", C, Kind::Value, "Imposta alcol", "Set alcohol", "Valore esatto, limitato al massimo attuale", "Exact value, clamped to the current limit", kAlc);
        range(f, 10, 0, 9999);
        f.read = [](E e) { return double(alc(e, femme(e))); };
        f.run = [](E e, double v) { e.setAlcohol(femme(e), int(v)); };
    }
    value("femme.limit", C, "Imposta limite", "Set limit", "Più è basso, prima va in bust", "The lower it is, the sooner she busts", femme, ST "AlcoholMax", 20, 1, 9999, ST "SetAlcoholMax", "Value");
    action("femme.limithalf", C, "Dimezza limite", "Halve limit", "Limite della Femme diviso due", "Femme's limit divided by two", {ST "AlcoholMax"},
           [](E e) { u64 c = femme(e); e.game.seti(c, ST "AlcoholMax", std::max(1, lim(e, c) / 2)); });
    toggle("femme.freeze", C, "Blocca alcol", "Freeze alcohol", "Il valore attuale non cambia più", "The current value stops changing", kAlc,
           [](E e, double) { u64 c = femme(e); pour(e, c, int(e.memo(c, alc(e, c)))); });
    toggle("femme.alwaysbrink", C, "Sempre sull'orlo", "Always on the brink", "Resta a un punto dal limite: il prossimo drink la stende", "Stays one point below: the next drink finishes her", kAlc,
           [](E e, double) { u64 c = femme(e); if (!e.game.get<u8>(c, ST "bBusted")) pour(e, c, std::max(alc(e, c), lim(e, c) - 1)); });
    toggle("femme.norecover", C, "Non smaltisce mai", "Never recovers", "L'alcol della Femme può solo salire", "Femme's alcohol can only go up", kAlc,
           [](E e, double) { u64 c = femme(e); double& top = e.memo(c, 0); top = std::max(top, double(alc(e, c))); pour(e, c, int(top)); });
    toggle("femme.freezelimit", C, "Blocca limite", "Freeze limit", "Impedisce al limite della Femme di crescere", "Stops the Femme's limit from growing", {ST "AlcoholMax"},
           [](E e, double) { u64 c = femme(e); int v = int(e.memo(c, lim(e, c))); if (lim(e, c) > v) e.game.seti(c, ST "AlcoholMax", v); });
    invoke("femme.bust", C, "Bust adesso", "Bust now", "Chiama la funzione Bust del gioco", "Calls the game's own Bust function", femme, ST "Bust");
    action("femme.unbust", C, "Annulla bust", "Undo bust", "Toglie lo stato di bust alla Femme", "Clears the Femme's busted state", {ST "bBusted"},
           [](E e) { u64 c = femme(e); e.game.set<u8>(c, ST "bBusted", 0); });

    // ============================================================ GIOCATORE
    C = Cat::Player;
    action("player.zero", C, "Sobrio subito", "Sober now", "Azzera il tuo alcol", "Clears your alcohol", kAlc, [](E e) { e.setAlcohol(player(e), 0); });
    toggle("player.god", C, "Sempre sobrio", "Always sober", "Il tuo alcol resta a zero e non puoi perdere", "Your alcohol stays at zero, you cannot lose",
           {ST "AlcoholCurrent", ST "AlcoholMax", ST "AlcoholCurrentPercent", ST "bBusted"},
           [](E e, double) { u64 c = player(e); pour(e, c, 0); if (e.game.get<u8>(c, ST "bBusted")) e.game.set<u8>(c, ST "bBusted", 0); });
    toggle("player.nobust", C, "Mai in bust", "Never bust", "Puoi ubriacarti ma ti fermi a un punto dal limite", "You can get drunk but stop one point short",
           {ST "AlcoholCurrent", ST "AlcoholMax", ST "AlcoholCurrentPercent", ST "bBusted"},
           [](E e, double) {
               u64 c = player(e);
               if (lim(e, c) > 0 && alc(e, c) >= lim(e, c)) pour(e, c, lim(e, c) - 1);
               if (e.game.get<u8>(c, ST "bBusted")) e.game.set<u8>(c, ST "bBusted", 0);
           });
    toggle("player.freeze", C, "Blocca alcol", "Freeze alcohol", "Il tuo valore attuale non cambia più", "Your current value stops changing", kAlc,
           [](E e, double) { u64 c = player(e); pour(e, c, int(e.memo(c, alc(e, c)))); });
    {
        Feature& f = add("player.cap", C, Kind::ToggleValue, "Tetto percentuale", "Percentage cap", "Non superi mai questa % del tuo limite: utile per i trick che richiedono alcol",
                         "Never go above this % of your limit: handy for tricks that need alcohol", kAlc);
        range(f, 60, 0, 99, 5);
        f.tick = [](E e, double v) { u64 c = player(e); int m = int(lim(e, c) * v / 100); if (alc(e, c) > m) pour(e, c, m); };
    }
    {
        Feature& f = add("player.set", C, Kind::Value, "Imposta alcol", "Set alcohol", "Valore esatto, limitato al massimo attuale", "Exact value, clamped to the current limit", kAlc);
        range(f, 5, 0, 9999);
        f.read = [](E e) { return double(alc(e, player(e))); };
        f.run = [](E e, double v) { e.setAlcohol(player(e), int(v)); };
    }
    value("player.limit", C, "Imposta limite", "Set limit", "Limite solo per la sfida in corso", "Limit for the current match only", player, ST "AlcoholMax", 50, 1, 9999, ST "SetAlcoholMax", "Value");
    action("player.limit10", C, "+10 limite", "+10 limit", "Più margine nella sfida in corso", "More headroom in the current match", {ST "AlcoholMax"},
           [](E e) { u64 c = player(e); e.game.seti(c, ST "AlcoholMax", lim(e, c) + 10); });
    value("player.tp", C, "Imposta TP", "Set TP", "Punti trick della sfida", "Trick points for the match", player, ST "TotalTP", 50, 0, 9999, ST "SetTotalTP", "Value");
    toggle("player.tplock", C, "TP infiniti", "Infinite TP", "I TP non scendono mai", "TP never go down", {ST "TotalTP"},
               [](E e, double) { u64 c = player(e); int now = e.game.geti(c, ST "TotalTP"); double& top = e.memo(c, now); if (now < top) e.game.seti(c, ST "TotalTP", int(top)); else top = now; });
    invoke("player.levelup", C, "Sali di livello in sfida", "Level up in match", "Chiama LevelUp sul tuo drinker", "Calls LevelUp on your drinker", player, ST "LevelUp");
    action("player.unbust", C, "Annulla bust", "Undo bust", "Toglie il bust e ti riporta a zero", "Clears the bust and brings you back to zero", {ST "bBusted", ST "AlcoholCurrent"},
           [](E e) { u64 c = player(e); e.game.set<u8>(c, ST "bBusted", 0); pour(e, c, 0); });
    action("player.consumed", C, "Azzera alcol consumato", "Reset alcohol consumed", "Azzera il conteggio della sfida", "Clears the match counter", {ST "TotalAlcoholConsumed"},
           [](E e) { e.game.seti(player(e), ST "TotalAlcoholConsumed", 0); });
    action("player.swap", C, "Scambia con la Femme", "Swap with the Femme", "Scambia i due livelli di alcol", "Swaps both alcohol levels", kAlc,
           [](E e) { u64 p = player(e), f = femme(e); int a = alc(e, p), b = alc(e, f); e.setAlcohol(p, b); e.setAlcohol(f, a); });

    // ============================================================ PROGRESSIONE
    C = Cat::Progress;
    {
        Feature& f = add("coins.set", C, Kind::Value, "Monete", "Coins", "Imposta le monete con l'animazione del gioco", "Sets coins with the in-game animation", {PP "CurrentCoins"});
        range(f, 9999, 0, 99999999);
        f.read = [](E e) { return e.game.getNum(prog(e), PP "CurrentCoins"); };
        f.run = [](E e, double v) { e.setCoins(int(v)); };
    }
    for (auto [id, it, n] : {std::tuple<const char*, const char*, int>{"coins.add100", "+100 monete", 100}, {"coins.add1000", "+1000 monete", 1000}})
        action(id, C, it, n == 100 ? "+100 coins" : "+1000 coins", "Aggiunge al totale attuale", "Adds to the current total", {PP "CurrentCoins"},
               [n = n](E e) { e.setCoins(e.game.geti(prog(e), PP "CurrentCoins") + n); });
    action("coins.max", C, "Monete al massimo", "Max coins", "Usa il tetto definito dalle regole del gioco", "Uses the cap defined by the game rules", {PP "CurrentCoins", RU "MaxCoins"},
           [](E e) { e.setCoins(e.game.geti(rule(e), RU "MaxCoins")); });
    toggle("coins.lock", C, "Monete infinite", "Infinite coins", "Le monete non scendono mai", "Coins never go down", {PP "CurrentCoins"},
           [](E e, double) { u64 p = prog(e); int now = e.game.geti(p, PP "CurrentCoins"); double& top = e.memo(p, now); if (now < top) e.game.seti(p, PP "CurrentCoins", int(top)); else top = now; });
    value("lp.set", C, "LP", "LP", "Tentativi rimasti", "Remaining lives", prog, PP "CurrentLP", 3, 0, 999, PP "SetLP", "NewLP");
    value("lp.max", C, "LP massimi", "Max LP", "Tetto dei tentativi", "Lives cap", prog, PP "CurrentMaxLP", 5, 1, 999);
    toggle("lp.lock", C, "LP infiniti", "Infinite LP", "Tiene gli LP sempre al massimo", "Keeps LP at the maximum", {PP "CurrentLP", PP "CurrentMaxLP"},
           [](E e, double) { u64 p = prog(e); int m = e.game.geti(p, PP "CurrentMaxLP"); if (e.game.geti(p, PP "CurrentLP") < m) e.game.seti(p, PP "CurrentLP", m); });
    value("level.set", C, "Livello", "Level", "Il gioco lo limita al livello massimo", "The game clamps it to the maximum level", prog, PP "CurrentPlayerLevel", 15, 1, 999, PP "SetPlayerLevel", "Value");
    action("level.max", C, "Livello massimo", "Max level", "Chiede al gioco il massimo e lo imposta", "Asks the game for the cap and sets it", {PP "CurrentPlayerLevel", PP "GetMaxPlayerLevel()"},
           [](E e) { u64 p = prog(e); int m = i32(e.game.call(p, PP "GetMaxPlayerLevel")); if (m < 1 || m > 999) throw MemError("invalid maximum"); e.game.seti(p, PP "CurrentPlayerLevel", m); });
    value("xp.set", C, "XP totale", "Total XP", "Esperienza accumulata", "Accumulated experience", prog, PP "CurrentTotalXP", 1000, 0, 9999999);
    action("xp.add", C, "+500 XP", "+500 XP", "Aggiunge esperienza", "Adds experience", {PP "CurrentTotalXP"},
           [](E e) { u64 p = prog(e); e.game.seti(p, PP "CurrentTotalXP", e.game.geti(p, PP "CurrentTotalXP") + 500); });
    value("alcmax.set", C, "Limite alcol permanente", "Permanent alcohol limit", "Il tuo limite di partenza in ogni sfida", "Your starting limit in every match", prog, PP "CurrentAlcoholMax", 50, 1, 9999, PP "SetAlcoholMax", "NewAlcoholMax");
    value("alcmax.bonus", C, "Bonus limite", "Limit bonus", "Bonus permanente delle anime (può essere negativo)", "Permanent soul bonus (can be negative)", prog, PP "PersistentAlcoholMaxBonus", 0, -999, 999);
    value("hand.limit", C, "Trick in mano", "Trick hand size", "Quanti trick puoi tenere", "How many tricks you can hold", prog, PP "BaseHandLimit", 10, 1, 50);
    value("hand.initial", C, "Trick iniziali", "Starting tricks", "Trick attivi all'inizio", "Active tricks at the start", prog, PP "InitialActiveTrickCount", 5, 0, 50);
    value("round.set", C, "Round attuale", "Current round", "Cambia il round della partita", "Changes the run's round", prog, PP "CurrentRound", 1, 0, 999, PP "SetCurrentRoundIndex", "NewRoundIndex");
    value("round.cleared", C, "Round completati", "Cleared rounds", "Progresso dei round vinti", "Won rounds progress", prog, PP "ClearedRound", 1, 0, 999, PP "SetClearedRoundIndex", "NewClearRoundIndex");
    value("round.level", C, "Livello di gioco", "Game level", "Capitolo/difficoltà della Femme", "Femme chapter/difficulty", prog, PP "CurrentGameLevel", 1, 0, 99, PP "SetCurrentGameLevel", "NewGameLevel");
    value("round.wins", C, "Vittorie nel livello", "Wins in level", "Conta per passare al livello successivo", "Counts towards the next level", prog, PP "CurrentLevelWinCount", 1, 0, 99, PP "SetCurrentLevelWinCount", "NewLevelWinCount");
    value("run.consumed", C, "Alcol bevuto nella run", "Alcohol drunk this run", "Usato per statistiche e crescita", "Used for stats and growth", prog, PP "CurrentRunAlcoholConsumed", 0, 0, 999999);
    action("drinks.unlock", C, "Sblocca tutti i drink", "Unlock all drinks", "Aggiunge ogni drink abilitato alla collezione", "Adds every enabled drink to the collection",
           {DR "bIsEnabled", PP "UnlockDrink()"}, [](E e) {
               u64 p = prog(e);
               std::vector<std::pair<u64, std::vector<Arg>>> calls;
               for (u64 d : e.game.live("DrinkDataAsset"))
                   if (e.game.get<u8>(d, DR "bIsEnabled") && e.game.isAsset(d)) calls.push_back({p, {Arg::p("Drink", d)}});
               e.need(calls.size(), "nessun drink caricato", "no drinks loaded");
               int n = e.game.callMany(PP "UnlockDrink", calls);
               e.say(std::to_string(n) + " drink", std::to_string(n) + " drinks");
           });
    action("tricks.rankup", C, "Potenzia i trick in mano", "Rank up held tricks", "+1 rango a ogni trick che possiedi", "+1 rank to every trick you hold",
           {PP "CurrentSkillItems", SK "SkillItemID", PP "RankUpSkill()"}, [](E e) {
               u64 p = prog(e), arr = p + e.game.off(PP "CurrentSkillItems");
               u64 data = e.game.proc().get<u64>(arr);
               i32 n = e.game.proc().get<i32>(arr + 8);
               std::set<i32> ids;
               for (i32 i = 0; i < std::min(n, 60); i++) {
                   u64 it = e.game.proc().get<u64>(data + i * 8ull);
                   if (plausiblePtr(it)) ids.insert(e.game.geti(it, SK "SkillItemID"));
               }
               e.need(ids.size(), "nessun trick in mano", "no tricks in hand");
               std::vector<std::pair<u64, std::vector<Arg>>> calls;
               for (i32 id : ids) calls.push_back({p, {Arg::i("SkillItemID", id)}});
               e.game.callMany(PP "RankUpSkill", calls);
           });
    action("tricks.reroll", C, "Rimescola i trick", "Reroll tricks", "Sostituisce tutti i trick con altri casuali", "Replaces every trick with random ones", {PP "ChangeAllCurrentSkillItemsByRandom()"},
           [](E e) { e.game.call(prog(e), PP "ChangeAllCurrentSkillItemsByRandom", {Arg::b("bUseRandomDrawRate", true)}); });
    invoke("tricks.initial", C, "Trick di partenza", "Reset to starter tricks", "Riporta la mano a quella iniziale", "Puts the hand back to the starting one", prog, PP "ResetCurrentSkillItemsToInitial");
    invoke("tricks.seen", C, "Segna i trick come visti", "Mark tricks as seen", "Toglie tutti i badge NUOVO", "Clears every NEW badge", prog, PP "MarkAllUnlockedSkillItemsSeen");

    // ============================================================ SFIDA
    C = Cat::Match;
    keepValue("coin.gain", C, "Moltiplicatore guadagni", "Coin gain multiplier", "Monete ricevute per il valore scelto", "Coins received times this value", match, MG "CoinGainedMultiplier", 5, 0, 100, 0.5);
    keep("coin.free", C, "Tutto gratis in sfida", "Everything free in match", "Il costo in monete diventa zero", "Coin costs become zero", match, MG "CoinUsedMultiplier", 0);
    keep("coin.femme", C, "Femme al verde", "Broke Femme", "La Femme non guadagna monete", "The Femme earns no coins", match, MG "FamCoinGainedMultiplier", 0);
    action("gauge.max", C, "Gauge al massimo", "Fill gauge", "Riempie la barra della regola Fam", "Fills the Fam rule bar", {MG "FamRuleGauge", RU "FamRuleGaugeMax"},
           [](E e) { e.game.seti(match(e), MG "FamRuleGauge", e.game.geti(rule(e), RU "FamRuleGaugeMax")); });
    action("gauge.zero", C, "Svuota gauge", "Empty gauge", "Azzera la barra della regola Fam", "Clears the Fam rule bar", {MG "FamRuleGauge"},
           [](E e) { e.game.seti(match(e), MG "FamRuleGauge", 0); });
    keep("gauge.lock", C, "Gauge sempre vuota", "Gauge always empty", "La Femme non attiva mai la sua regola", "The Femme never triggers her rule", match, MG "FamRuleGauge", 0);
    value("turn.set", C, "Turno", "Turn", "Cambia il numero del turno", "Changes the turn number", match, MG "CurrentTurn", 1, 0, 999);
    toggle("turn.freeze", C, "Blocca turno", "Freeze turn", "Il contatore dei turni non avanza", "The turn counter does not advance", {MG "CurrentTurn"},
           [](E e, double) { u64 m = match(e); int now = e.game.geti(m, MG "CurrentTurn"), v = int(e.memo(m, now)); if (now != v) e.game.seti(m, MG "CurrentTurn", v); });
    keep("flip.win", C, "Vinci sempre il lancio", "Always win the coin flip", "Il lancio della moneta risulta vinto", "The coin flip counts as won", match, MG "bWonCoinFlip", 1);
    toggle("tricks.unseal", C, "Trick mai sigillati", "Tricks never sealed", "Annulla i sigilli e le carte coperte della Femme", "Cancels the Femme's seals and face-down cards", {SK "bIsSealed", SK "bIsFaceDown"},
           [](E e, double) {
               for (u64 o : e.game.live("SkillItemDataAsset"))
                   for (const char* f : {SK "bIsSealed", SK "bIsFaceDown"})
                       if (e.game.get<u8>(o, f)) e.game.set<u8>(o, f, 0);
           });
    invoke("tricks.clearseals", C, "Togli i sigilli", "Clear seals", "Libera subito i trick, aggiornando le carte", "Frees tricks right away, refreshing the cards", match, MG "ClearAllSkillItemSeals");
    invoke("tricks.faceup", C, "Scopri le carte", "Turn cards face up", "Rigira i trick coperti", "Flips face-down tricks", match, MG "ClearAllSkillItemFaceDown");
    keepAll("tricks.noreq", C, "Trick senza requisiti", "Tricks without requirements", "Il requisito base di alcol diventa zero", "The base alcohol requirement becomes zero", {"SkillItemDataAsset"}, SK "RequiredAlcohol", 0);
    action("deck.shuffle", C, "Rimescola il mazzo", "Shuffle the deck", "Mescola i drink rimasti", "Shuffles the remaining drinks", {MG "ShuffleDrinkDeck()"},
           [](E e) { e.game.call(match(e), MG "ShuffleDrinkDeck", {Arg::i("ShuffleCount", 3)}); });
    invoke("deck.sort", C, "Ordina il mazzo", "Sort the deck", "Mette i drink in ordine prevedibile", "Puts drinks in a predictable order", match, MG "SortDrinkDeck");

    // ============================================================ BICCHIERI
    C = Cat::Glasses;
    toggle("glass.peek", C, "Vedi tutti i bicchieri", "See every glass", "Ogni nuovo bicchiere viene rivelato subito", "Each new glass is revealed at once", {"Glass.bIsOpenedToPlayer", "Glass.bIsKnownToPlayer"},
           [](E e, double) { for (u64 g : e.game.live("Glass")) { e.hold(g, "Glass.bIsOpenedToPlayer", 1); e.hold(g, "Glass.bIsKnownToPlayer", 1); } });
    action("glass.open", C, "Apri i bicchieri", "Open the glasses", "Usa OpenToPlayer: aggiorna anche le etichette", "Uses OpenToPlayer: refreshes labels too", {"Glass.OpenToPlayer()"},
           [](E e) {
               std::vector<std::pair<u64, std::vector<Arg>>> c;
               for (u64 g : e.game.live("Glass")) c.push_back({g, {Arg::b("bUseSkillEffect", false), Arg::p("SkillEffectFlipbook", 0)}});
               e.need(c.size(), "nessun bicchiere sul tavolo", "no glasses on the table");
               e.game.callMany("Glass.OpenToPlayer", c);
           });
    action("glass.close", C, "Richiudi i bicchieri", "Close the glasses", "Nasconde di nuovo il contenuto", "Hides the contents again", {"Glass.CloseFromPlayer()"},
           [](E e) {
               std::vector<std::pair<u64, std::vector<Arg>>> c;
               for (u64 g : e.game.live("Glass")) c.push_back({g, {}});
               e.need(c.size(), "nessun bicchiere sul tavolo", "no glasses on the table");
               e.game.callMany("Glass.CloseFromPlayer", c);
           });
    keepAll("glass.blind", C, "Femme bendata", "Blindfolded Femme", "La Femme non conosce mai il contenuto dei bicchieri", "The Femme never knows what is in the glasses", {"Glass"}, "Glass.bIsKnownToBartender", 0);
    auto scale = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, std::vector<std::string> fields, double def, double mx) {
        std::vector<std::string> needs = fields;
        needs.push_back("DrinkDataAsset");
        Feature& f = add(id, Cat::Glasses, Kind::ToggleValue, it, en, itD, enD, needs);
        range(f, def, 0, mx, 0.5);
        auto apply = [=](E e, double m, bool all) {
            for (u64 d : e.game.live("DrinkDataAsset")) {
                // le copie create dopo l'accensione ereditano gia' il valore modificato
                if (!all && !e.held(d, fields[0]) && !e.game.isAsset(d)) continue;
                for (auto& k : fields) e.hold(d, k, std::round(e.original(d, k) * m));
            }
        };
        f.run = [=](E e, double m) { apply(e, m, true); };
        f.tick = [=](E e, double m) { apply(e, m, false); };
    };
    scale("drink.alcohol", "Gradazione dei drink", "Drink strength", "0 = analcolici, 2 = doppi. Vale per entrambi", "0 = alcohol-free, 2 = double. Applies to both sides", {DR "Alcohol", DR "FinalAlcohol"}, 2, 20);
    scale("drink.tp", "TP dei drink", "Drink TP", "Moltiplica i punti trick di ogni drink", "Multiplies the trick points of every drink", {DR "TP"}, 3, 50);
    toggle("drink.trap", C, "Trappola automatica", "Auto trap", "Bevi analcolico finché la Femme beve doppio: ti riporta a zero e raddoppia ogni suo sorso",
               "You stay dry while she drinks double: resets you to zero and doubles each of her sips", kAlc,
               [](E e, double) {
                   u64 f = femme(e), p = player(e);
                   pour(e, p, 0);
                   int now = alc(e, f);
                   double& last = e.memo(f, now);
                   if (now > last) { now = std::min(lim(e, f), 2 * now - int(last)); pour(e, f, now); }
                   last = now;
               });
    action("drink.reset", C, "Ripristina i drink", "Reset drinks", "Riporta ogni drink ai valori di fabbrica", "Puts every drink back to its default values", {DR "ResetToDefault()"},
           [](E e) {
               std::vector<std::pair<u64, std::vector<Arg>>> c;
               for (u64 d : e.game.live("DrinkDataAsset")) c.push_back({d, {}});
               e.need(c.size(), "nessun drink caricato", "no drinks loaded");
               e.game.callMany(DR "ResetToDefault", c);
           });

    // ============================================================ REGOLE
    C = Cat::Rules;
    keepValue("rule.maxcoins", C, "Tetto monete", "Coin cap", "Quante monete puoi avere", "How many coins you can own", rule, RU "MaxCoins", 999999, 0, 99999999);
    keepValue("rule.maxalc", C, "Tetto limite alcol", "Alcohol limit cap", "Fin dove può crescere il tuo limite", "How far your limit can grow", rule, RU "MaxAlcoholMax", 999, 1, 9999);
    keepValue("rule.maxlevel", C, "Tetto livello", "Level cap", "Livello massimo raggiungibile", "Highest level you can reach", rule, RU "MaxPlayerLevelOverride", 99, 1, 999);
    keepValue("rule.overkillcoin", C, "Monete per overkill", "Coins per overkill", "Premio per ogni punto oltre il limite", "Reward for each point past the limit", rule, RU "OverkillCoinPerAlcohol", 100, 0, 99999, 10);
    keepValue("rule.overkillmargin", C, "Margine overkill", "Overkill margin", "Punti oltre il limite per far scattare l'overkill", "Points past the limit to trigger overkill", rule, RU "OverkillAlcoholMargin", 1, 0, 999);
    keepValue("rule.discard", C, "Monete per scarto", "Coins per discard", "Valore di ogni carta scartata", "Value of each discarded card", rule, RU "HandDiscardCoinPerCard", 100, 0, 99999, 10);
    keepValue("rule.special", C, "Drink speciali più frequenti", "More special drinks", "Peso dei drink speciali nel mazzo", "Weight of special drinks in the deck", rule, RU "SpecialDrinkRatePerKind", 50, 0, 1000, 5);
    keepValue("rule.gauge", C, "Lunghezza gauge Fam", "Fam gauge length", "Più è lunga, più tardi scatta la regola", "The longer it is, the later her rule triggers", rule, RU "FamRuleGaugeMax", 999, 1, 9999);
    keepValue("rule.initcoins", C, "Monete iniziali", "Starting coins", "Per la prossima nuova partita", "For the next new game", rule, RU "InitialCoins", 5000, 0, 999999, 100);
    keepValue("rule.initalc", C, "Limite alcol iniziale", "Starting alcohol limit", "Per la prossima nuova partita", "For the next new game", rule, RU "InitialAlcoholMax", 60, 1, 9999);
    keepAll("rule.reroll", C, "Reroll gratis", "Free rerolls", "Il costo base del reroll diventa zero", "The base reroll cost becomes zero", {"GameLevelDataAsset"}, LV "RerollCostBase", 0);
    keepAllValue("rule.victory", C, "Premio vittoria", "Victory reward", "Moltiplicatore monete a fine sfida", "Coin multiplier at the end of a match", "GameLevelDataAsset", LV "VictoryCoinMultiplier", 10, 0, 1000);
    keepValue("rule.selfdestruct", C, "Usi prima dell'autodistruzione", "Uses before self-destruct", "Quante volte puoi abusare dello stesso trick", "How often you can overuse the same trick", rule, RU "SelfDestructUseCount", 999, 1, 9999);

    // ============================================================ ESPLORAZIONE
    C = Cat::Explore;
    toggle("search.infinite", C, "Ricerche infinite", "Infinite searches", "Il contatore delle ricerche non scende", "The search counter never drops", {SE "CurrentCanSearchCount"},
           [](E e, double) { u64 s = search(e); int now = e.game.geti(s, SE "CurrentCanSearchCount"), v = std::max(1, int(e.memo(s, now))); if (now < v) e.game.seti(s, SE "CurrentCanSearchCount", v); });
    value("search.count", C, "Ricerche rimaste", "Searches left", "Solo per l'esplorazione in corso", "For the current exploration only", search, SE "CurrentCanSearchCount", 10, 0, 99);
    keepValue("search.max", C, "Ricerche massime", "Maximum searches", "Tetto per le prossime esplorazioni", "Cap for the next explorations", rule, RU "MaxSearchAvailableCount", 20, 1, 99);
    invoke("search.skipcost", C, "Prossima ricerca gratis", "Next search free", "La prossima ricerca non consuma tentativi", "The next search costs nothing", search, SE "SkipNextSearchCostReduction");
    invoke("search.end", C, "Termina esplorazione", "End exploration", "Passa subito alla fase successiva", "Jumps straight to the next phase", search, SE "ForceEndSearch");
    invoke("search.refresh", C, "Aggiorna i punti anima", "Refresh soul spots", "Ricalcola le anime disponibili nella stanza", "Recomputes the souls available in the room", search, SE "RefreshSoulInteractPoints");
    keep("rabbit.always", C, "Coniglio garantito", "Guaranteed rabbit", "Probabilità di apparizione al 100%", "Appearance chance set to 100%", rule, RU "RabbitAppearChance", 1);
    keep("rabbit.coin", C, "Coniglio monete garantito", "Guaranteed coin rabbit", "Probabilità di apparizione al 100%", "Appearance chance set to 100%", rule, RU "CoinRabbitChance", 1);
    toggle("trip.never", C, "Niente morte per inciampo", "No trip deaths", "Azzera entrambe le probabilità", "Clears both chances", {RU "TripDeathChance", RU "TripDeathChanceAfterAchieved"},
           [](E e, double) { u64 r = rule(e); e.hold(r, RU "TripDeathChance", 0); e.hold(r, RU "TripDeathChanceAfterAchieved", 0); });
    keepAll("soul.free", C, "Anime gratis", "Free souls", "Nessun costo in monete", "No coin cost", {"SoulDataAsset"}, SO "RequiredCoin", 0);
    keepAll("soul.guaranteed", C, "Anime sempre disponibili", "Souls always available", "Ogni anima ammessa compare di sicuro", "Every eligible soul is sure to appear", {"SoulDataAsset"}, SO "bGuaranteedWhenAvailable", 1);
    keepAllValue("soul.drops", C, "Anime per vittoria", "Souls per win", "Quante anime compaiono dopo una sfida", "How many souls show up after a match", "GameLevelDataAsset", LV "SoulDropCount", 6, 0, 20);
    keepAllValue("soul.unique", C, "Anime uniche", "Unique souls", "Probabilità di anime uniche", "Chance of unique souls", "GameLevelDataAsset", LV "UniqueSoulDrawRate", 100, 0, 100);
    auto grant = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, const char* cls, const char* enabled, const char* key, const char* fn, const char* param) {
        std::string k = cls, en_ = enabled, ky = key, f = fn;
        action(id, Cat::Explore, it, en, itD, enD, {enabled, key, f + "()"}, [=](E e) {
            u64 s = only(e, "SoulSubsystem");
            prog(e);
            std::vector<std::pair<u64, std::vector<Arg>>> c;
            for (u64 o : e.game.live(k))
                if (e.game.get<u8>(o, en_)) c.push_back({s, {Arg::p(param, e.game.get<u64>(o, ky))}});
            e.need(c.size(), "nessun elemento caricato", "nothing loaded");
            int n = e.game.callMany(f, c);
            e.say(std::to_string(n) + " elementi", std::to_string(n) + " items");
        });
    };
    grant("soul.all", "Ottieni tutte le anime", "Get every soul", "Permanente: salva uno snapshot prima", "Permanent: take a snapshot first", "SoulDataAsset", SO "bIsEnabled", SO "SoulID", "SoulSubsystem.AcquireSoul", "SoulID");
    grant("key.all", "Ottieni tutti gli oggetti chiave", "Get every key item", "Permanente: salva uno snapshot prima", "Permanent: take a snapshot first", "KeyItemDataAsset", "KeyItemDataAsset.bIsEnabled", "KeyItemDataAsset.KeyItemID", "SoulSubsystem.GrantKeyItem", "KeyItemID");

    // ============================================================ MONDO E SALVATAGGIO
    C = Cat::World;
    {
        Feature& f = add("world.speed", C, Kind::ToggleValue, "Velocità del gioco", "Game speed", "Rallenta o accelera tutto", "Slows down or speeds up everything", {"WorldSettings", "@WorldSettings.TimeDilation"});
        range(f, 2, 0.1, 10, 0.1);
        f.tick = [](E e, double v) { for (u64 w : e.game.live("WorldSettings")) e.hold(w, "@WorldSettings.TimeDilation", v); };
    }
    {
        Feature& f = add("world.player", C, Kind::ToggleValue, "Velocità del personaggio", "Character speed", "Solo il tuo personaggio in esplorazione", "Only your character while exploring", {"SearchModeCharacter", "@Actor.CustomTimeDilation"});
        range(f, 2, 0.1, 10, 0.1);
        f.tick = [](E e, double v) { for (u64 w : e.game.live("SearchModeCharacter")) e.hold(w, "@Actor.CustomTimeDilation", v); };
    }
    {
        Feature& f = add("world.femme", C, Kind::ToggleValue, "Velocità della Femme", "Femme speed", "Rallenta o accelera le sue animazioni", "Slows down or speeds up her animations", {"Drinker_Bartender", "@Actor.CustomTimeDilation"});
        range(f, 0.5, 0.1, 10, 0.1);
        f.tick = [](E e, double v) { e.hold(e.game.outer(femme(e)), "@Actor.CustomTimeDilation", v); };
    }
    auto setting = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, const char* setter, const char* param, double def, double mn, double mx) {
        std::string s = setter;
        Feature& f = add(id, Cat::World, Kind::Value, it, en, itD, enD, {s + "()"});
        range(f, def, mn, mx);
        f.run = [=](E e, double v) { e.game.call(settings(e), s, {Arg::i(param, i32(v))}); };
    };
    setting("world.fov", "Campo visivo", "Field of view", "Gradi in esplorazione; il gioco può limitarlo", "Degrees while exploring; the game may clamp it", US "SetSearchFieldOfView", "Degrees", 100, 40, 170);
    setting("world.move", "Velocità di movimento", "Movement speed", "Percentuale in esplorazione; il gioco può limitarla", "Percentage while exploring; the game may clamp it", US "SetSearchMoveSpeedPercent", "Percent", 150, 10, 500);
    keep("fx.special", C, "Niente effetti speciali", "No special effects", "Spegne gli effetti a schermo intero", "Turns off full-screen effects", settings, US "bSpecialScreenEffect", 0);
    {
        Feature& f = add("fx.drunk", C, Kind::Toggle, "Vista lucida", "Clear vision", "Spegne la distorsione da ubriaco", "Turns off the drunk distortion", {"DrunkEffectPostProcess.ChobiSetDrunkEnabled()"});
        auto set = [](E e, bool on) { e.game.call(only(e, "DrunkEffectPostProcess"), "DrunkEffectPostProcess.ChobiSetDrunkEnabled", {Arg::b("bEnabled", on)}); };
        f.run = [=](E e, double) { set(e, false); };
        f.stop = [=](E e) { set(e, true); };
    }
    keepAll("fx.nega", C, "Niente lampi negativi", "No negative flashes", "Spegne il flash in negativo dei drink forti", "Turns off the inverted flash on strong drinks", {"NegaPulseDataAsset"}, "NegaPulseDataAsset.bEnabled", 0);
    action("save.tutorials", C, "Salta i tutorial", "Skip tutorials", "Segna come viste tutte le guide", "Marks every help screen as seen",
           {SG "bHasSeenFamRuleSuggest", SG "bHasSeenDrinkDeckHelp", SG "bHasSeenFirstPlayHelp", SG "bHasSeenLevelHelp", SG "bHasSeenFamTrickHelp"},
           [](E e) {
               u64 s = save(e);
               for (const char* f : {SG "bHasSeenFamRuleSuggest", SG "bHasSeenDrinkDeckHelp", SG "bHasSeenFirstPlayHelp", SG "bHasSeenLevelHelp", SG "bHasSeenFamTrickHelp"})
                   e.game.set<u8>(s, f, 1);
           });
    action("save.sync", C, "Copia nel salvataggio", "Copy into the save", "Porta monete, LP, livello e XP nel SaveGame", "Moves coins, LP, level and XP into the SaveGame",
           {SG "Coins", SG "LP", SG "PlayerLevel", SG "TotalXP", SG "InitialActiveTrickCount", SG "PersistentAlcoholMaxBonus"},
           [](E e) {
               u64 p = prog(e), s = save(e);
               for (auto [a, b] : {std::pair<const char*, const char*>{PP "CurrentCoins", SG "Coins"}, {PP "CurrentLP", SG "LP"}, {PP "CurrentPlayerLevel", SG "PlayerLevel"},
                                   {PP "CurrentTotalXP", SG "TotalXP"}, {PP "InitialActiveTrickCount", SG "InitialActiveTrickCount"}, {PP "PersistentAlcoholMaxBonus", SG "PersistentAlcoholMaxBonus"}})
                   e.game.seti(s, b, e.game.geti(p, a));
           });
    invoke("save.now", C, "Salva adesso", "Save now", "Chiama il salvataggio del gioco", "Calls the game's own save", prog, PP "AsyncSaveData");
    action("snap.save", C, "Crea snapshot", "Take snapshot", "Mette da parte le tue statistiche attuali", "Stores your current stats", {kSnap, kSnap + std::size(kSnap)},
           [](E e) {
               u64 p = prog(e);
               std::ofstream o(snapFile(), std::ios::trunc);
               for (auto* f : kSnap) o << f << "=" << e.game.geti(p, f) << "\n";
               if (!o) throw MemError("cannot write snapshot.ini");
           });
    action("snap.load", C, "Ripristina snapshot", "Restore snapshot", "Rimette le statistiche messe da parte", "Puts the stored stats back", {kSnap, kSnap + std::size(kSnap)},
           [](E e) {
               u64 p = prog(e);
               std::ifstream i(snapFile());
               std::map<std::string, int> kv;
               for (std::string l; std::getline(i, l);)
                   if (size_t q = l.find('='); q != std::string::npos) kv[l.substr(0, q)] = atoi(l.c_str() + q + 1);
               for (auto* f : kSnap) e.need(kv.count(f), "nessuno snapshot salvato", "no snapshot stored");
               for (auto* f : kSnap) e.game.seti(p, f, kv[f]);
           });
}
