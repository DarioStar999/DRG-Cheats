// Seconda parte del catalogo: automatismi, trick e mazzo, divertimento, sfide, stile, combo.
// Regola: un tick che chiama funzioni del gioco va marcato slow, cosi' non ferma i blocchi.
#include <array>
#include <filesystem>
#include <random>

#include "catalog.h"

#define MV "@CharacterMovementComponent."
#define CAM "GameplayCamerasPlayerCameraManager."
#define NP "NegaPulseDataAsset."
#define AI "BartenderSelectGlassAlgorithmDataAsset."

namespace {
using Calls = std::vector<std::pair<u64, std::vector<Arg>>>;
using Vec = std::array<double, 3>;
using Needs = std::vector<std::string>;

int rnd(int a, int b) {
    static std::mt19937 g{std::random_device{}()};
    return std::uniform_int_distribution<int>(a, std::max(a, b))(g);
}
double secs() { return GetTickCount64() / 1000.0; }

// vero una volta ogni s secondi; la prima dopo s secondi dall'accensione
bool every(E e, double s) {
    double& t = e.memo(1, secs());
    if (secs() - t < s) return false;
    t = secs();
    return true;
}

double pct(E e, u64 c) { return lim(e, c) > 0 ? double(alc(e, c)) / lim(e, c) : 0; }
void pourPct(E e, u64 c, double p) { pour(e, c, std::clamp(int(std::lround(lim(e, c) * p)), 0, std::max(0, lim(e, c) - 1))); }
void addCoins(E e, int d) { u64 p = prog(e); e.game.seti(p, PP "CurrentCoins", std::max(0, e.game.geti(p, PP "CurrentCoins") + d)); }

u64 femmeActor(E e) { return e.game.outer(femme(e)); }
u64 walker(E e) { u64 c = e.game.one("SearchModeCharacter"); e.need(c, "solo in esplorazione", "only while exploring"); return c; }
u64 board(E e) { u64 b = e.game.one("Board"); e.need(b, "lavagna non presente", "board not present"); return b; }
// componente di movimento: accettato solo se appartiene davvero al personaggio
u64 mover(E e) {
    u64 c = walker(e), m = e.game.get<u64>(c, "@Character.CharacterMovement");
    e.need(plausiblePtr(m) && e.game.outer(m) == c, "personaggio non riconosciuto", "character not recognised");
    return m;
}

std::vector<u64> actors(E e, int who) {
    if (who == 0) return {femmeActor(e)};
    if (who == 1) { auto v = e.game.live("Glass"); e.need(v.size(), "nessun bicchiere sul tavolo", "no glasses on the table"); return v; }
    if (who == 2) return {board(e)};
    return {walker(e)};
}

// dimensioni e rotazioni originali, comuni a tutti gli effetti che le cambiano
// l'indice dell'oggetto distingue un attore nuovo creato allo stesso indirizzo
std::map<std::pair<u64, u64>, Vec> gScale, gRot;
std::pair<u64, u64> who(E e, u64 a) { return {a, u64(e.game.proc().pid) << 32 | e.game.proc().get<u32>(a + 0xC)}; }
Vec base(E e, u64 a, bool rot) {
    auto& m = rot ? gRot : gScale;
    auto it = m.find(who(e, a));
    if (it == m.end()) it = m.emplace(who(e, a), e.game.callVec(a, rot ? "@Actor.K2_GetActorRotation" : "@Actor.GetActorScale3D")).first;
    return it->second;
}
void scaleTo(E e, const std::vector<u64>& who, double x, double y, double z) {
    Calls c;
    for (u64 a : who) { Vec b = base(e, a, false); c.push_back({a, {Arg::v("NewScale3D", b[0] * x, b[1] * y, b[2] * z)}}); }
    e.game.callMany("@Actor.SetActorScale3D", c);
}
void turnTo(E e, const std::vector<u64>& who, double pitch, double yaw, double roll) {
    Calls c;
    for (u64 a : who) { Vec b = base(e, a, true); c.push_back({a, {Arg::v("NewRotation", b[0] + pitch, b[1] + yaw, b[2] + roll), Arg::b("bTeleportPhysics", true)}}); }
    e.game.callMany("@Actor.K2_SetActorRotation", c);
}
void unscale(E e, int who) { auto v = actors(e, who); scaleTo(e, v, 1, 1, 1); for (u64 a : v) gScale.erase(::who(e, a)); }
void unturn(E e, int who) { auto v = actors(e, who); turnTo(e, v, 0, 0, 0); for (u64 a : v) gRot.erase(::who(e, a)); }

void tint(E e, float r, float g, float b, float a) {
    e.game.call(only(e, "GameplayCamerasPlayerCameraManager"), "@PlayerCameraManager.StartCameraFade",
                {Arg::f("FromAlpha", a), Arg::f("ToAlpha", a), Arg::f("Duration", 0.1f), Arg::c("Color", r, g, b), Arg::b("bShouldFadeAudio", false), Arg::b("bHoldWhenFinished", true)});
}
void untint(E e) { e.game.call(only(e, "GameplayCamerasPlayerCameraManager"), "@PlayerCameraManager.StopCameraFade"); }

void burst(E e, int side, int n) { e.game.call(board(e), "Board.TriggerLiquidBurst", {Arg::b("Side", side != 0), Arg::i("Count", n)}); }

std::vector<u64> assets(E e, const char* cls, const char* enabled, std::function<bool(u64)> ok = nullptr) {
    std::vector<u64> v;
    for (u64 o : e.game.live(cls)) if (e.game.get<u8>(o, enabled) && e.game.isAsset(o) && (!ok || ok(o))) v.push_back(o);
    e.need(v.size(), "nessun elemento adatto caricato", "nothing suitable loaded");
    return v;
}
std::vector<u64> drinks(E e, std::function<bool(u64)> ok = nullptr) { return assets(e, "DrinkDataAsset", DR "bIsEnabled", ok); }
std::vector<u64> tricks(E e, std::function<bool(u64)> ok = nullptr) { return assets(e, "SkillItemDataAsset", SK "bIsEnabled", ok); }
void toDeck(E e, const std::vector<u64>& d) {
    u64 m = match(e);
    Calls c;
    for (u64 x : d) c.push_back({m, {Arg::p("DrinkData", x), Arg::b("bUseDuplicate", true)}});
    e.game.callMany(MG "AddDrinkToDeckRandom", c);
}
void giveTricks(E e, int n) {
    u64 p = prog(e);
    auto t = tricks(e);
    Calls c;
    for (int i = 0; i < n; i++) c.push_back({p, {Arg::p("SourceSkillItem", t[rnd(0, int(t.size()) - 1)])}});
    e.game.callMany(PP "AddCurrentSkillItemAllowOverLimit", c);
}
std::vector<int> heldTricks(E e) {
    u64 a = prog(e) + e.game.off(PP "CurrentSkillItems"), data = e.game.proc().get<u64>(a);
    std::set<int> ids;
    for (i32 i = 0, n = std::min(e.game.proc().get<i32>(a + 8), 60); i < n; i++) {
        u64 it = e.game.proc().get<u64>(data + i * 8ull);
        if (plausiblePtr(it)) ids.insert(e.game.geti(it, SK "SkillItemID"));
    }
    e.need(ids.size(), "nessun trick in mano", "no tricks in hand");
    return {ids.begin(), ids.end()};
}
}  // namespace

void Engine::buildMore() {
    Cat C = Cat::Femme;
    auto add = [&](const char* id, Kind k, const char* it, const char* en, const char* itD, const char* enD, Needs needs) -> Feature& {
        Feature f;
        f.id = id; f.cat = C; f.kind = k; f.it = it; f.en = en; f.itD = itD; f.enD = enD; f.needs = std::move(needs);
        list_.push_back(std::move(f));
        return list_.back();
    };
    auto range = [](Feature& f, double def, double mn, double mx, double step) { f.def = def; f.min = mn; f.max = mx; f.step = step; };
    // azione
    auto A = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Needs needs, std::function<void(E)> fn) {
        add(id, Kind::Action, it, en, itD, enD, std::move(needs)).run = [=](E e, double) { fn(e); };
    };
    // azione = una funzione del gioco senza argomenti
    auto G = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Obj obj, const char* fn) {
        std::string f = fn;
        A(id, it, en, itD, enD, {f + "()"}, [=](E e) { e.game.call(obj(e), f); });
    };
    // numero + applica
    auto V = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Needs needs, double def, double mn, double mx, std::function<void(E, double)> fn) -> Feature& {
        Feature& f = add(id, Kind::Value, it, en, itD, enD, std::move(needs));
        range(f, def, mn, mx, 1);
        f.run = std::move(fn);
        return f;
    };
    // numero passato a una funzione del gioco con un solo intero
    auto VG = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Obj obj, const char* fn, const char* param, double def, double mn, double mx) {
        std::string f = fn;
        V(id, it, en, itD, enD, {f + "()"}, def, mn, mx, [=](E e, double v) { e.game.call(obj(e), f, {Arg::i(param, i32(v))}); });
    };
    // interruttore, con o senza numero
    auto T = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Needs needs, std::function<void(E, double)> tick) -> Feature& {
        Feature& f = add(id, Kind::Toggle, it, en, itD, enD, std::move(needs));
        f.tick = std::move(tick);
        return f;
    };
    auto N = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Needs needs, double def, double mn, double mx, double step, std::function<void(E, double)> tick) -> Feature& {
        Feature& f = add(id, Kind::ToggleValue, it, en, itD, enD, std::move(needs));
        range(f, def, mn, mx, step);
        f.tick = std::move(tick);
        return f;
    };
    // campo mantenuto a un valore su un oggetto o su tutti quelli di una classe
    auto K = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Obj obj, const char* field, double v) {
        std::string f = field;
        T(id, it, en, itD, enD, {f}, [=](E e, double) { e.hold(obj(e), f, v); });
    };
    auto KN = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Obj obj, const char* field, double def, double mn, double mx, double step = 1) {
        std::string f = field;
        N(id, it, en, itD, enD, {f}, def, mn, mx, step, [=](E e, double v) { e.hold(obj(e), f, v); }).read = [=](E e) { return e.game.getNum(obj(e), f); };
    };
    auto KA = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, std::vector<std::string> cls, const char* field, double v) {
        std::string f = field;
        T(id, it, en, itD, enD, {f}, [=](E e, double) { for (auto& k : cls) for (u64 o : e.game.live(k)) e.hold(o, f, v); });
    };
    auto KAN = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, std::vector<std::string> cls, const char* field, double def, double mn, double mx, double step = 1) {
        std::string f = field;
        N(id, it, en, itD, enD, {f}, def, mn, mx, step, [=](E e, double v) { for (auto& k : cls) for (u64 o : e.game.live(k)) e.hold(o, f, v); });
    };
    // funzione del gioco accesa/spenta con un bool
    auto SW = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Obj obj, const char* fn, const char* param, bool on) {
        std::string f = fn;
        Feature& x = add(id, Kind::Toggle, it, en, itD, enD, {f + "()"});
        x.run = [=](E e, double) { e.game.call(obj(e), f, {Arg::b(param, on)}); };
        x.stop = [=](E e) { e.game.call(obj(e), f, {Arg::b(param, !on)}); };
    };
    const Needs kAlc = {ST "AlcoholCurrent", ST "AlcoholMax", ST "AlcoholCurrentPercent"};
    const Needs kScale = {"@Actor.GetActorScale3D()", "@Actor.SetActorScale3D()"}, kRot = {"@Actor.K2_GetActorRotation()", "@Actor.K2_SetActorRotation()"};

    // ============================================================ FEMME
    V("femme.percent", "Alcol in percentuale", "Alcohol percentage", "Porta la Femme a questa % del limite", "Brings the Femme to this % of her limit", kAlc, 90, 0, 100, [](E e, double v) { u64 c = femme(e); e.setAlcohol(c, int(lim(e, c) * v / 100)); });
    A("femme.random", "Alcol a caso", "Random alcohol", "Un livello qualsiasi sotto il limite", "Any level below the limit", kAlc, [](E e) { u64 c = femme(e); e.setAlcohol(c, rnd(0, lim(e, c) - 1)); });
    VG("femme.drink", "Falle bere un sorso", "Make her take a sip", "Aggiunge punti come farebbe il gioco", "Adds points the way the game does", femme, ST "AddCurrentAlcohol", "Value", 3, 1, 999);
    A("femme.limitdouble", "Raddoppia limite", "Double limit", "Sfida più lunga: regge il doppio", "Longer match: she holds twice as much", {ST "AlcoholMax"}, [](E e) { u64 c = femme(e); e.game.seti(c, ST "AlcoholMax", std::min(9999, lim(e, c) * 2)); });
    A("femme.limitdefault", "Limite originale", "Original limit", "Rimette il limite previsto dal gioco", "Restores the limit set by the game", {ST "AlcoholMax", ST "DefaultAlcoholMax"}, [](E e) { u64 c = femme(e); int d = e.game.geti(c, ST "DefaultAlcoholMax"); e.need(d > 0, "valore originale non disponibile", "original value not available"); e.game.seti(c, ST "AlcoholMax", d); });
    N("femme.drip", "Flebo alcolica", "Alcohol drip", "Sale di tanti punti al secondo, fino a uno dal limite", "Rises this many points per second, up to one below the limit", kAlc, 1, 1, 50, 1, [](E e, double v) { u64 c = femme(e); if (every(e, 1) && alc(e, c) < lim(e, c) - 1) pour(e, c, std::min(lim(e, c) - 1, alc(e, c) + int(v))); });
    N("femme.floor", "Mai sotto questa %", "Never below this %", "Non può tornare più sobria di così", "She cannot get more sober than this", kAlc, 50, 1, 99, 5, [](E e, double v) { u64 c = femme(e); if (pct(e, c) * 100 < v) pourPct(e, c, v / 100); });
    N("femme.shrink", "Limite che si restringe", "Shrinking limit", "Ogni 5 secondi il suo limite cala di tanto", "Every 5 seconds her limit drops by this much", {ST "AlcoholMax"}, 1, 1, 50, 1, [](E e, double v) { u64 c = femme(e); if (every(e, 5)) e.game.seti(c, ST "AlcoholMax", std::max(alc(e, c) + 1, lim(e, c) - int(v))); });
    N("femme.holdlimit", "Limite fisso", "Fixed limit", "Il limite della Femme resta a questo valore", "The Femme's limit stays at this value", {ST "AlcoholMax"}, 30, 1, 9999, 1, [](E e, double v) { e.hold(femme(e), ST "AlcoholMax", v); });
    K("femme.notp", "Femme senza TP", "Femme without TP", "I suoi punti trick restano a zero", "Her trick points stay at zero", femme, ST "TotalTP", 0);
    K("femme.nolevel", "Non sale mai di livello", "Never levels up", "La soglia del suo livello diventa irraggiungibile", "Her level threshold becomes unreachable", femme, ST "LevelUpThreshold", 99999);
    G("femme.levelup", "Falla salire di livello", "Level her up", "Chiama LevelUp sulla Femme", "Calls LevelUp on the Femme", femme, ST "LevelUp");
    T("femme.immortal", "Sfida infinita", "Endless match", "La Femme non va mai in bust", "The Femme never busts", {ST "AlcoholCurrent", ST "AlcoholMax", ST "AlcoholCurrentPercent", ST "bBusted"}, [](E e, double) { u64 c = femme(e); if (alc(e, c) >= lim(e, c)) pour(e, c, lim(e, c) - 1); if (e.game.get<u8>(c, ST "bBusted")) e.game.set<u8>(c, ST "bBusted", 0); });
    G("femme.stopanim", "Ferma animazione", "Stop animation", "Interrompe l'animazione che sta facendo", "Stops the animation she is playing", femmeActor, "Drinker_Bartender.StopFlipbooks");
    KAN("femme.trickpct", "Quando usa i suoi trick", "When she uses her tricks", "% di alcol che deve avere per giocarli", "Alcohol % she needs before playing them", {"FamSkillItemDataAsset"}, "FamSkillItemDataAsset.RequiredFamAlcoholPercent", 80, 0, 100, 5);
    KA("femme.notricks", "Femme senza trick", "Femme without tricks", "I suoi trick richiedono il 101% di alcol", "Her tricks need 101% alcohol", {"FamSkillItemDataAsset"}, "FamSkillItemDataAsset.RequiredFamAlcoholPercent", 101);
    KA("femme.nocombo", "Niente combo", "No combos", "Non accoppia più due trick", "She no longer pairs two tricks", {"GameLevelDataAsset"}, LV "FamSkillComboBaseChance", 0);
    KAN("ai.amaretto", "IA: scelta Amaretto", "AI: Amaretto pick", "Probabilità con cui la Femme lo sceglie (0-1)", "Chance that the Femme picks it (0-1)", {"BartenderSelectGlassAlgorithmDataAsset"}, AI "AmarettoPickChance", 1, 0, 1, 0.1);
    KAN("ai.center", "IA: bicchiere centrale", "AI: centre glass", "Probabilità di prenderlo se è leggero (0-1)", "Chance to take it when it is weak (0-1)", {"BartenderSelectGlassAlgorithmDataAsset"}, AI "CenterGlassLowDegreePickChance", 0, 0, 1, 0.1);
    KAN("ai.margin", "IA: prudenza", "AI: caution", "Margine dal limite sotto cui diventa cauta", "Distance from her limit at which she gets careful", {"BartenderSelectGlassAlgorithmDataAsset"}, AI "FamLimitMargin", 0, 0, 999);
    KAN("ai.threshold", "IA: quando si preoccupa", "AI: when she worries", "Quota del suo limite che la mette in allarme", "Share of her limit that alarms her", {"BartenderSelectGlassAlgorithmDataAsset"}, AI "FamLimitPercentThreshold", 1, 0, 100, 0.1);
    KAN("ai.player", "IA: quando ti punta", "AI: when she targets you", "Il tuo alcol oltre cui cambia strategia", "Your alcohol level that changes her strategy", {"BartenderSelectGlassAlgorithmDataAsset"}, AI "PlayerIntoxicationThreshold", 999, 0, 999);

    // ============================================================ GIOCATORE
    C = Cat::Player;
    V("player.percent", "Alcol in percentuale", "Alcohol percentage", "Ti porta a questa % del limite", "Brings you to this % of your limit", kAlc, 50, 0, 99, [](E e, double v) { u64 c = player(e); e.setAlcohol(c, int(lim(e, c) * v / 100)); });
    VG("player.drink", "Bevi un sorso", "Take a sip", "Aggiunge punti come farebbe il gioco", "Adds points the way the game does", player, ST "AddCurrentAlcohol", "Value", 3, 1, 999);
    A("player.limitdouble", "Raddoppia limite", "Double limit", "Solo per la sfida in corso", "For the current match only", {ST "AlcoholMax"}, [](E e) { u64 c = player(e); e.game.seti(c, ST "AlcoholMax", std::min(9999, lim(e, c) * 2)); });
    A("player.limitdefault", "Limite originale", "Original limit", "Rimette il limite con cui hai iniziato", "Restores the limit you started with", {ST "AlcoholMax", ST "DefaultAlcoholMax"}, [](E e) { u64 c = player(e); int d = e.game.geti(c, ST "DefaultAlcoholMax"); e.need(d > 0, "valore originale non disponibile", "original value not available"); e.game.seti(c, ST "AlcoholMax", d); });
    N("player.detox", "Smaltimento rapido", "Fast detox", "Smaltisci tanti punti al secondo", "Sober up by this many points per second", kAlc, 1, 1, 50, 1, [](E e, double v) { u64 c = player(e); if (every(e, 1) && alc(e, c) > 0) pour(e, c, std::max(0, alc(e, c) - int(v))); });
    N("player.grow", "Limite che cresce", "Growing limit", "Ogni 5 secondi il tuo limite sale di tanto", "Every 5 seconds your limit rises by this much", {ST "AlcoholMax"}, 1, 1, 50, 1, [](E e, double v) { u64 c = player(e); if (every(e, 5)) e.game.seti(c, ST "AlcoholMax", std::min(9999, lim(e, c) + int(v))); });
    N("player.holdlimit", "Limite fisso", "Fixed limit", "Il tuo limite resta a questo valore", "Your limit stays at this value", {ST "AlcoholMax"}, 100, 1, 9999, 1, [](E e, double v) { e.hold(player(e), ST "AlcoholMax", v); });
    N("player.net", "Rete di sicurezza", "Safety net", "Superato il 90% torni a questa %", "Past 90% you go back to this %", kAlc, 40, 0, 89, 5, [](E e, double v) { u64 c = player(e); if (pct(e, c) >= 0.9) pourPct(e, c, v / 100); });
    N("player.halfdose", "Fegato d'acciaio", "Iron liver", "Assorbi solo questa % di ogni sorso", "You only absorb this % of each sip", kAlc, 50, 0, 100, 10, [](E e, double v) { u64 c = player(e); double& last = e.memo(c, alc(e, c)); int now = alc(e, c); if (now > last) { now = int(last + std::lround((now - last) * v / 100)); pour(e, c, now); } last = now; });
    A("player.tpadd", "+10 TP", "+10 TP", "Aggiunge punti trick", "Adds trick points", {ST "TotalTP"}, [](E e) { u64 c = player(e); e.game.seti(c, ST "TotalTP", e.game.geti(c, ST "TotalTP") + 10); });
    N("player.tprain", "Pioggia di TP", "TP rain", "Tanti punti trick al secondo", "This many trick points per second", {ST "TotalTP"}, 1, 1, 100, 1, [](E e, double v) { u64 c = player(e); if (every(e, 1)) e.game.seti(c, ST "TotalTP", std::min(99999, e.game.geti(c, ST "TotalTP") + int(v))); });
    KN("player.easylevel", "Livello facile", "Easy level up", "Soglia per salire di livello in sfida", "Threshold to level up during a match", player, ST "LevelUpThreshold", 1, 1, 9999);
    G("player.reset", "Ricomincia pulito", "Start clean", "Riporta il tuo stato a inizio sfida", "Resets your state to the start of the match", player, ST "Reset");

    // movimento in esplorazione
    C = Cat::Explore;
    KN("move.walk", "Velocità di corsa", "Run speed", "In cm al secondo, oltre i limiti delle opzioni", "In cm per second, beyond the options menu", mover, MV "MaxWalkSpeed", 1200, 50, 10000, 100);
    KN("move.gravity", "Gravità", "Gravity", "1 = normale, 0.2 = Luna", "1 = normal, 0.2 = Moon", mover, MV "GravityScale", 0.2, 0, 5, 0.1);
    KN("move.jumpforce", "Forza del salto", "Jump force", "Vale anche per la funzione Salta", "Also used by the Jump feature", mover, MV "JumpZVelocity", 1000, 0, 10000, 100);
    G("move.jump", "Salta", "Jump", "Il gioco non ha un salto: eccolo", "The game has no jump: here it is", walker, "@Character.Jump");
    A("move.rocket", "Razzo", "Rocket", "Ti spara verso l'alto", "Shoots you upwards", {"@Character.LaunchCharacter()"}, [](E e) { e.game.call(walker(e), "@Character.LaunchCharacter", {Arg::v("LaunchVelocity", 0, 0, 1500), Arg::b("bXYOverride", false), Arg::b("bZOverride", true)}); });
    KN("move.accel", "Accelerazione", "Acceleration", "Più è alta, più gli scatti sono immediati", "The higher, the snappier", mover, MV "MaxAcceleration", 8000, 100, 50000, 500);
    KN("move.air", "Controllo in aria", "Air control", "Quanto puoi sterzare mentre salti (0-1)", "How much you can steer in the air (0-1)", mover, MV "AirControl", 1, 0, 1, 0.1);
    KN("move.step", "Scavalca ostacoli", "Step over things", "Altezza in cm che superi camminando", "Height in cm you can walk over", mover, MV "MaxStepHeight", 120, 0, 500, 10);
    KN("move.camera", "Velocità della visuale", "Camera turn rate", "Moltiplica la rotazione della telecamera", "Multiplies camera rotation", walker, "SearchModeCharacter.CameraRotationSpeedRate", 2, 0.1, 10, 0.1);
    {
        auto mode = [](E e, int m) { e.game.call(mover(e), "@CharacterMovementComponent.SetMovementMode", {Arg{"NewMovementMode", u64(m), 1}, Arg::b("NewCustomMode", false)}); };
        Feature& f = add("move.fly", Kind::Toggle, "Vola", "Fly", "Segui lo sguardo senza toccare terra", "Move without touching the ground", {"@CharacterMovementComponent.SetMovementMode()", "@Character.CharacterMovement"});
        f.run = [=](E e, double) { mode(e, 5); };
        f.stop = [=](E e) { mode(e, 3); };  // in caduta: atterra da solo
        Feature& g = add("move.ghost", Kind::Toggle, "Fantasma", "Ghost", "Vola e attraversa i muri. Spegnilo in una stanza", "Fly through walls. Turn it off inside a room", {"@CharacterMovementComponent.SetMovementMode()", "@Character.CharacterMovement", "@Actor.SetActorEnableCollision()"});
        g.run = [=](E e, double) { mode(e, 5); e.game.call(walker(e), "@Actor.SetActorEnableCollision", {Arg::b("bNewActorEnableCollision", false)}); };
        g.stop = [=](E e) { e.game.call(walker(e), "@Actor.SetActorEnableCollision", {Arg::b("bNewActorEnableCollision", true)}); mode(e, 3); };
    }
    {
        static Vec pos{}, rot{};
        static bool have = false;
        A("tp.save", "Memorizza posizione", "Save position", "Il punto in cui sei adesso", "The spot where you are now", {"@Actor.K2_GetActorLocation()", "@Actor.K2_GetActorRotation()"}, [](E e) { u64 w = walker(e); pos = e.game.callVec(w, "@Actor.K2_GetActorLocation"); rot = e.game.callVec(w, "@Actor.K2_GetActorRotation"); have = true; });
        A("tp.load", "Teletrasportati lì", "Teleport there", "Torna alla posizione memorizzata", "Back to the saved position", {"@Actor.K2_TeleportTo()"}, [](E e) { e.need(have, "nessuna posizione memorizzata", "no saved position"); e.game.call(walker(e), "@Actor.K2_TeleportTo", {Arg::v("DestLocation", pos[0], pos[1], pos[2]), Arg::v("DestRotation", rot[0], rot[1], rot[2])}); });
    }
    A("search.add", "+1 ricerca", "+1 search", "Un tentativo in più in questa esplorazione", "One more try in this exploration", {SE "CurrentCanSearchCount"}, [](E e) { u64 s = search(e); e.game.seti(s, SE "CurrentCanSearchCount", e.game.geti(s, SE "CurrentCanSearchCount") + 1); });
    KA("search.free", "Ricerche senza costo", "Searches cost nothing", "Nessun punto della stanza consuma tentativi", "No spot in the room uses up tries", {"InteractPointDataAsset"}, "InteractPointDataAsset.bIsSpendSearchCost", 0);
    G("search.win", "Stanza da vincitore", "Winner's room", "Attiva i punti che compaiono dopo una vittoria", "Enables the spots that show up after a win", search, SE "ActivateInteractPointsByWin");
    G("search.lose", "Stanza da perdente", "Loser's room", "Attiva i punti che compaiono dopo una sconfitta", "Enables the spots that show up after a loss", search, SE "ActivateInteractPointsByLose");
    const std::vector<std::string> kInter = {"InteractObject", "InteractObjectReward", "InteractObject_Rabbit"};
    KA("search.anyside", "Interagisci da ogni lato", "Interact from any side", "Non serve più stare davanti agli oggetti", "No need to stand in front of objects", kInter, "InteractObject.bInteractOnlyFromFront", 0);
    KA("search.loser", "Interagisci anche se perdi", "Interact even after losing", "Oggetti usabili anche dopo una sconfitta", "Objects usable after a defeat too", kInter, "InteractObject.bCanInteractWhenLose", 1);
    SW("key.hide", "Nascondi oggetti chiave", "Hide key items", "Toglie dalla stanza gli oggetti esposti", "Removes displayed key items from the room", search, SE "SetKeyItemDisplaysForceHidden", "bHidden", true);
    G("key.refresh", "Aggiorna oggetti chiave", "Refresh key items", "Ridisegna quelli esposti nella stanza", "Redraws the ones displayed in the room", search, SE "RefreshKeyItemDisplays");
    A("key.random", "Oggetto chiave a sorpresa", "Surprise key item", "Uno a caso, permanente", "A random one, permanent", {"KeyItemDataAsset.bIsEnabled", "KeyItemDataAsset.KeyItemID", "SoulSubsystem.GrantKeyItem()"}, [](E e) { auto v = assets(e, "KeyItemDataAsset", "KeyItemDataAsset.bIsEnabled"); e.game.call(only(e, "SoulSubsystem"), "SoulSubsystem.GrantKeyItem", {Arg::p("KeyItemID", e.game.get<u64>(v[rnd(0, int(v.size()) - 1)], "KeyItemDataAsset.KeyItemID"))}); });
    A("soul.random", "Anima a sorpresa", "Surprise soul", "Una a caso, permanente", "A random one, permanent", {SO "bIsEnabled", SO "SoulID", "SoulSubsystem.AcquireSoul()"}, [](E e) { auto v = assets(e, "SoulDataAsset", SO "bIsEnabled"); e.game.call(only(e, "SoulSubsystem"), "SoulSubsystem.AcquireSoul", {Arg::p("SoulID", e.game.get<u64>(v[rnd(0, int(v.size()) - 1)], SO "SoulID"))}); });
    KA("soul.equal", "Anime equiprobabili", "Equal soul odds", "Quelle rare escono quanto le comuni", "Rare ones show up as often as common ones", {"SoulDataAsset"}, SO "DrawWeight", 100);
    G("soul.reassign", "Svuota i punti anima", "Clear soul spots", "Toglie le anime assegnate alla stanza", "Removes the souls assigned to the room", [](E e) { return only(e, "SoulSubsystem"); }, "SoulSubsystem.ClearSearchAssignments");
    SW("soul.stay", "Resta a questo livello", "Stay on this level", "Il livello di gioco non avanza da solo", "The game level does not advance by itself", [](E e) { return only(e, "SoulSubsystem"); }, "SoulSubsystem.SetDisableAutoLevelAdvance", "bDisable", true);
    K("rabbit.never", "Niente conigli", "No rabbits", "Il coniglio non compare più", "The rabbit no longer appears", rule, RU "RabbitAppearChance", 0);
    G("rabbit.vanish", "Fai sparire il coniglio", "Make the rabbit vanish", "Con la sua nuvoletta di fumo", "In its puff of smoke", [](E e) { return only(e, "InteractObject_Rabbit"); }, "InteractObject_Rabbit.PlayVanish");
    G("rabbit.memo", "Appunto del coniglio", "Rabbit memo", "Lo segna come già raccolto", "Marks it as already collected", prog, PP "MarkRabbitMemoAcquired");
    KAN("search.lift", "Oggetti che fluttuano", "Floating objects", "Quanto si sollevano quando li guardi", "How far they rise when you look at them", kInter, "InteractObject.FocusLiftHeight", 60, 0, 1000, 10);
    KAN("search.pop", "Oggetti che si gonfiano", "Popping objects", "Quanto si ingrandiscono quando li guardi", "How much they grow when you look at them", kInter, "InteractObject.FocusScale", 2.5, 0.1, 20, 0.5);

    // ============================================================ PROGRESSIONE
    C = Cat::Progress;
    VG("coins.add", "Aggiungi monete", "Add coins", "La quantità che vuoi", "Any amount you like", prog, PP "AddCoin", "DeltaCoin", 500, 1, 9999999);
    A("coins.double", "Raddoppia monete", "Double coins", "Il totale attuale per due", "Current total times two", {PP "CurrentCoins"}, [](E e) { e.setCoins(int(std::min(99999999.0, e.game.getNum(prog(e), PP "CurrentCoins") * 2))); });
    A("coins.zero", "Portafoglio vuoto", "Empty wallet", "Azzera le monete", "Sets coins to zero", {PP "CurrentCoins"}, [](E e) { e.setCoins(0); });
    N("coins.rain", "Pioggia di monete", "Coin rain", "Tante monete al secondo", "This many coins per second", {PP "CurrentCoins"}, 10, 1, 9999, 5, [](E e, double v) { if (every(e, 1)) addCoins(e, int(v)); });
    N("coins.floor", "Fondo cassa", "Coin floor", "Non scendi mai sotto questa cifra", "You never drop below this amount", {PP "CurrentCoins"}, 500, 1, 9999999, 100, [](E e, double v) { u64 p = prog(e); if (e.game.geti(p, PP "CurrentCoins") < v) e.game.seti(p, PP "CurrentCoins", int(v)); });
    N("coins.bonus", "Mancia", "Tip jar", "% in più su ogni incasso", "Extra % on every income", {PP "CurrentCoins"}, 50, 1, 1000, 10, [](E e, double v) { u64 p = prog(e); int now = e.game.geti(p, PP "CurrentCoins"); double& last = e.memo(p, now); if (now > last) { now += int(std::lround((now - last) * v / 100)); e.game.seti(p, PP "CurrentCoins", now); } last = now; });
    VG("lp.add", "Aggiungi LP", "Add LP", "Tentativi in più", "Extra lives", prog, PP "AddLP", "DeltaLP", 1, 1, 99);
    G("lp.reset", "Ripristina LP", "Reset LP", "Torna al valore pieno previsto dal gioco", "Back to the game's full value", prog, PP "ResetLP");
    VG("level.add", "Aggiungi livelli", "Add levels", "Sale di quanti livelli vuoi", "Goes up by as many levels as you like", prog, PP "AddPlayerLevel", "Value", 1, 1, 99);
    V("xp.addn", "Aggiungi XP", "Add XP", "La quantità che vuoi", "Any amount you like", {PP "CurrentTotalXP"}, 1000, 1, 999999, [](E e, double v) { u64 p = prog(e); e.game.seti(p, PP "CurrentTotalXP", e.game.geti(p, PP "CurrentTotalXP") + int(v)); });
    N("xp.rain", "XP passiva", "Passive XP", "Tanta esperienza al secondo", "This much experience per second", {PP "CurrentTotalXP"}, 5, 1, 9999, 5, [](E e, double v) { u64 p = prog(e); if (every(e, 1)) e.game.seti(p, PP "CurrentTotalXP", e.game.geti(p, PP "CurrentTotalXP") + int(v)); });
    VG("alcmax.add", "Aumenta limite permanente", "Raise permanent limit", "Punti in più per ogni sfida futura", "Extra points for every future match", prog, PP "AddAlcoholMax", "DeltaAlcoholMax", 5, 1, 999);
    G("alcmax.refresh", "Ricalcola limite", "Recalculate limit", "Il gioco lo riconta con tutti i bonus", "The game recounts it with every bonus", prog, PP "RefreshEffectiveAlcoholMax");
    auto field = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, const char* fl, double def, double mx) {
        std::string s = fl;
        V(id, it, en, itD, enD, {s}, def, 0, mx, [=](E e, double v) { e.game.setNum(prog(e), s, v); }).read = [=](E e) { return e.game.getNum(prog(e), s); };
    };
    field("hand.bonus", "Bonus trick iniziali", "Starting tricks bonus", "Si somma ai trick iniziali", "Added to the starting tricks", PP "InitialActiveTrickCountBonus", 2, 50);
    field("soul.capacity", "Capienza anime", "Soul capacity", "Quante anime puoi portare", "How many souls you can carry", PP "CurrentSoulCapacity", 20, 999);
    field("soul.variety", "Varietà di anime", "Soul variety", "Quante anime diverse puoi avere", "How many different souls you can have", PP "CurrentSoulVariety", 20, 999);
    G("round.next", "Round successivo", "Next round", "Avanza di un round", "Moves on by one round", prog, PP "AdvanceToNextRound");
    G("round.clear", "Segna round vinto", "Mark round as won", "+1 ai round completati", "+1 cleared round", prog, PP "AdvanceClearedRoundIndex");
    V("ending.unlock", "Sblocca un finale", "Unlock an ending", "Per numero. Permanente: prima copia i salvataggi", "By number. Permanent: back up your saves first", {PP "AchieveEnding()"}, 1, 0, 99, [](E e, double v) { e.game.call(prog(e), PP "AchieveEnding", {Arg::i("EndingID", int(v))}); });

    // ============================================================ SFIDA
    C = Cat::Match;
    A("turn.next", "Salta un turno", "Skip a turn", "Il contatore avanza di uno", "The counter moves on by one", {MG "AddCurrentTurn()"}, [](E e) { e.game.call(match(e), MG "AddCurrentTurn", {Arg::i("Value", 1)}); });
    G("turn.reset", "Torna al primo turno", "Back to turn one", "Azzera il contatore dei turni", "Resets the turn counter", match, MG "ResetCurrentTurn");
    VG("gauge.add", "Aggiungi gauge", "Add gauge", "Avvicina la regola Fam", "Brings the Fam rule closer", match, MG "AddFamRuleGauge", "Amount", 1, 1, 999);
    KN("coin.price", "Prezzi in sfida", "Match prices", "0.5 = metà prezzo, 2 = doppio", "0.5 = half price, 2 = double", match, MG "CoinUsedMultiplier", 0.5, 0, 100, 0.1);
    KN("coin.femmerate", "Guadagni della Femme", "Femme's earnings", "Moltiplica le monete che riceve", "Multiplies the coins she receives", match, MG "FamCoinGainedMultiplier", 0.5, 0, 100, 0.1);
    G("match.redo", "Rigioca il round", "Replay the round", "Come dopo un pareggio", "As after a draw", match, MG "RestartRoundForDraw");
    K("match.reverse", "Scelta invertita", "Reversed choice", "Accende il flag che inverte la scelta dei bicchieri", "Turns on the flag that reverses the glass choice", match, MG "bIsReverseGlassSelect", 1);
    C = Cat::Rules;
    KN("rule.weak", "Peso speciali leggeri", "Weak specials weight", "Quanto spesso escono quelli deboli", "How often weak ones come up", rule, RU "WeakSpecialDrinkWeight", 100, 0, 1000, 10);
    KN("rule.strong", "Peso speciali forti", "Strong specials weight", "Quanto spesso escono quelli potenti", "How often powerful ones come up", rule, RU "StrongSpecialDrinkWeight", 100, 0, 1000, 10);
    KN("rule.basemin", "Minimo di drink normali", "Minimum normal drinks", "Quota garantita nel mazzo", "Guaranteed share of the deck", rule, RU "BaseDrinkMinRate", 0, 0, 100, 5);
    KN("rule.challenge", "Monete in Challenge", "Challenge starting coins", "Per la prossima partita Challenge", "For the next Challenge run", rule, RU "ChallengeInitialCoins", 5000, 0, 999999, 100);
    KN("rule.starttricks", "Trick a inizio partita", "Tricks at new game", "Per la prossima nuova partita", "For the next new game", rule, RU "InitialCurrentSkillItemCount", 8, 0, 50);
    KN("rule.searchdiv", "Divisore delle ricerche", "Search divisor", "Più è basso, più ricerche ottieni", "The lower it is, the more searches you get", rule, RU "SearchAvailableCountDenominator", 1, 1, 100);
    KN("rule.famroom", "Livello stanza della Femme", "Femme room level", "Da che livello puoi ritirarti", "Level from which you can retreat", rule, RU "FamRoomRetreatMinGameLevel", 0, 0, 99);
    KAN("rule.pairs", "Costo delle combo", "Combo cost", "% di costo quando la Femme accoppia due trick", "Cost % when the Femme pairs two tricks", {"GameLevelDataAsset"}, LV "RandomFamSkillPairCostPercent", 300, 0, 1000, 10);

    // ============================================================ BICCHIERI
    C = Cat::Glasses;
    // valore calcolato dall'originale di ogni drink, ripristinato allo spegnimento
    auto mix = [&](Feature& f, std::function<double(E, u64, double orig, double v)> fn, bool tp = false) {
        f.needs = tp ? Needs{DR "TP"} : Needs{DR "Alcohol", DR "FinalAlcohol", DR "bIsSpecial"};
        f.tick = [=](E e, double v) {
            for (u64 d : e.game.live("DrinkDataAsset"))
                for (const char* k : tp ? std::vector<const char*>{DR "TP"} : std::vector<const char*>{DR "Alcohol", DR "FinalAlcohol"})
                    if (e.held(d, k) || e.game.isAsset(d)) e.hold(d, k, std::max(0.0, std::round(fn(e, d, e.original(d, k), v))));
        };
    };
    auto mixN = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, double def, double mx, double step, std::function<double(E, u64, double, double)> fn, bool tp = false) {
        Feature& f = add(id, Kind::ToggleValue, it, en, itD, enD, {});
        range(f, def, 0, mx, step);
        mix(f, fn, tp);
    };
    auto mixT = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, std::function<double(E, u64, double, double)> fn) { mix(add(id, Kind::Toggle, it, en, itD, enD, {}), fn); };
    mixN("drink.exact", "Tutti uguali", "All the same", "Ogni drink ha esattamente questo alcol", "Every drink has exactly this much alcohol", 5, 999, 1, [](E, u64, double, double v) { return v; });
    mixN("drink.cap", "Gradazione massima", "Strength cap", "Nessun drink supera questo valore", "No drink goes above this value", 6, 999, 1, [](E, u64, double o, double v) { return std::min(o, v); });
    mixN("drink.min", "Gradazione minima", "Strength floor", "Nessun drink è più leggero di così", "No drink is weaker than this", 5, 999, 1, [](E, u64, double o, double v) { return std::max(o, v); });
    mixN("drink.plus", "Correzione", "Spike", "Aggiunge punti a ogni drink", "Adds points to every drink", 2, 999, 1, [](E, u64, double o, double v) { return o + v; });
    mixN("drink.specials", "Speciali potenziati", "Boosted specials", "Moltiplica solo i drink speciali", "Multiplies special drinks only", 2, 20, 0.5, [](E e, u64 d, double o, double v) { return e.game.get<u8>(d, DR "bIsSpecial") ? o * v : o; });
    mixN("drink.tpexact", "TP uguali per tutti", "Same TP for all", "Ogni drink dà questi punti trick", "Every drink gives this many trick points", 5, 999, 1, [](E, u64, double, double v) { return v; }, true);
    KA("drink.pure", "Drink lisci", "Straight drinks", "Ignorano gli effetti applicati al bicchiere", "They ignore effects applied to the glass", {"DrinkDataAsset"}, DR "bIgnorePerGlassAlcoholEffects", 1);
    {
        Feature& f = T("glass.auto", "Apertura automatica", "Auto open", "Apre ogni nuovo bicchiere, etichetta compresa", "Opens each new glass, label included", {"Glass.OpenToPlayer()", "Glass.bIsOpenedToPlayer"}, [](E e, double) {
            Calls c;
            for (u64 g : e.game.live("Glass")) if (!e.game.get<u8>(g, "Glass.bIsOpenedToPlayer")) c.push_back({g, {Arg::b("bUseSkillEffect", false), Arg::p("SkillEffectFlipbook", 0)}});
            if (c.size()) e.game.callMany("Glass.OpenToPlayer", c);
        });
        f.slow = true;
    }

    // ============================================================ TRICK E MAZZO
    C = Cat::Tricks;
    V("tricks.rank", "Imposta rango", "Set rank", "A tutti i trick che hai in mano", "For every trick you hold", {PP "CurrentSkillItems", SK "SkillItemID", PP "SetSkillRank()"}, 3, 1, 99, [](E e, double v) { u64 p = prog(e); Calls c; for (int id : heldTricks(e)) c.push_back({p, {Arg::i("SkillItemID", id), Arg::i("NewRank", int(v))}}); e.game.callMany(PP "SetSkillRank", c); });
    G("tricks.rankreset", "Azzera i ranghi", "Reset ranks", "Tutti i trick tornano al rango base", "Every trick goes back to its base rank", prog, PP "ResetAllSkillRanks");
    A("tricks.add", "Trick a sorpresa", "Surprise trick", "Ne aggiunge uno a caso, anche oltre il limite", "Adds a random one, even past the limit", {SK "bIsEnabled", PP "AddCurrentSkillItemAllowOverLimit()"}, [](E e) { giveTricks(e, 1); });
    V("tricks.addmany", "Pacco di trick", "Trick pack", "Tanti trick casuali in una volta", "Several random tricks at once", {SK "bIsEnabled", PP "AddCurrentSkillItemAllowOverLimit()"}, 5, 1, 20, [](E e, double v) { giveTricks(e, int(v)); });
    V("tricks.byid", "Trick per numero", "Trick by number", "Aggiunge quello con questo ID", "Adds the one with this ID", {SK "bIsEnabled", SK "SkillItemID", PP "AddCurrentSkillItemAllowOverLimit()"}, 1, 0, 99999, [](E e, double v) { auto t = tricks(e, [&](u64 o) { return e.game.geti(o, SK "SkillItemID") == int(v); }); e.game.call(prog(e), PP "AddCurrentSkillItemAllowOverLimit", {Arg::p("SourceSkillItem", t[0])}); });
    A("tricks.allspecial", "Solo trick speciali", "Special tricks only", "Aggiunge tre trick speciali", "Adds three special tricks", {SK "bIsSpecial", PP "AddCurrentSkillItemAllowOverLimit()"}, [](E e) { auto t = tricks(e, [&](u64 o) { return e.game.get<u8>(o, SK "bIsSpecial") != 0; }); u64 p = prog(e); Calls c; for (int i = 0; i < 3; i++) c.push_back({p, {Arg::p("SourceSkillItem", t[rnd(0, int(t.size()) - 1)])}}); e.game.callMany(PP "AddCurrentSkillItemAllowOverLimit", c); });
    G("tricks.clear", "Svuota la mano", "Empty hand", "Butta tutti i trick", "Throws every trick away", prog, PP "ClearCurrentSkillItems");
    G("tricks.store", "Salva questa mano", "Store this hand", "La scrive nel salvataggio", "Writes it into the save", prog, PP "SaveCurrentSkillItemsToSaveData");
    G("tricks.restore", "Recupera la mano salvata", "Recall stored hand", "Rilegge i trick dal salvataggio", "Reads the tricks back from the save", prog, PP "RestoreCurrentSkillItemsFromSaveData");
    G("tricks.state", "Ripulisci effetti", "Clean trick effects", "Toglie gli stati temporanei dai trick", "Removes temporary states from tricks", match, MG "ClearSkillItemState");
    KA("tricks.select", "Tutti selezionabili", "All selectable", "Nessun trick resta grigio", "No trick stays greyed out", {"SkillItemDataAsset"}, SK "bCanSelect", 1);
    KA("tricks.keep", "Trick che non scadono", "Tricks never expire", "Quelli temporanei restano in mano", "Temporary ones stay in your hand", {"SkillItemDataAsset"}, SK "bAutoRemove", 0);
    KAN("tricks.expire", "Durata temporanei", "Temporary duration", "Turni prima che spariscano", "Turns before they disappear", {"SkillItemDataAsset"}, SK "AutoRemoveRemainTurn", 10, 1, 999);
    KA("tricks.anyglass", "Anche sui bicchieri aperti", "Open glasses too", "I trick non chiedono più un bicchiere coperto", "Tricks no longer need a covered glass", {"SkillItemDataAsset"}, SK "bRequiresUnopenedGlass", 0);
    KA("tricks.equal", "Trick equiprobabili", "Equal trick odds", "Quelli rari escono quanto i comuni", "Rare ones come up as often as common ones", {"SkillItemDataAsset"}, SK "RandomDrawRate", 100);
    T("tricks.rare", "Pesca fortunata", "Lucky draw", "Escono quasi solo trick speciali", "Almost only special tricks come up", {SK "bIsSpecial", SK "RandomDrawRate"}, [](E e, double) { for (u64 o : e.game.live("SkillItemDataAsset")) e.hold(o, SK "RandomDrawRate", e.game.get<u8>(o, SK "bIsSpecial") ? 1000 : 1); });
    KA("tricks.hidden", "Trick nascosti", "Hidden tricks", "Abilita quelli disattivati: possono essere incompleti", "Enables disabled ones: they may be unfinished", {"SkillItemDataAsset"}, SK "bIsEnabled", 1);
    KA("drinks.hidden", "Drink nascosti", "Hidden drinks", "Abilita quelli disattivati: possono essere incompleti", "Enables disabled ones: they may be unfinished", {"DrinkDataAsset"}, DR "bIsEnabled", 1);
    G("deck.new", "Mazzo nuovo", "New deck", "Ricostruisce il mazzo da zero", "Rebuilds the deck from scratch", match, MG "SetupDrinkDeck");
    const Needs kDeck = {DR "bIsEnabled", DR "Alcohol", MG "AddDrinkToDeckRandom()"};
    A("deck.random", "Drink a sorpresa nel mazzo", "Surprise drink in deck", "Ne infila uno a caso", "Slips in a random one", kDeck, [](E e) { auto d = drinks(e); toDeck(e, {d[rnd(0, int(d.size()) - 1)]}); });
    V("deck.byid", "Drink per numero", "Drink by number", "Mette nel mazzo quello con questo ID", "Puts the one with this ID into the deck", {DR "bIsEnabled", DR "DrinkID", MG "AddDrinkToDeckRandom()"}, 1, 0, 99999, [](E e, double v) { toDeck(e, {drinks(e, [&](u64 o) { return e.game.geti(o, DR "DrinkID") == int(v); })[0]}); });
    auto extreme = [](E e, bool strong) {
        auto d = drinks(e);
        std::sort(d.begin(), d.end(), [&](u64 a, u64 b) { int x = e.game.geti(a, DR "Alcohol"), y = e.game.geti(b, DR "Alcohol"); return strong ? x > y : x < y; });
        d.resize(std::min<size_t>(3, d.size()));
        toDeck(e, d);
    };
    A("deck.strong", "Mazzo pesante", "Heavy deck", "Aggiunge i tre drink più forti", "Adds the three strongest drinks", kDeck, [=](E e) { extreme(e, true); });
    A("deck.weak", "Mazzo leggero", "Light deck", "Aggiunge i tre drink più deboli", "Adds the three weakest drinks", kDeck, [=](E e) { extreme(e, false); });
    A("deck.specials", "Mazzo speciale", "Special deck", "Aggiunge fino a dieci drink speciali diversi", "Adds up to ten different special drinks", {DR "bIsEnabled", DR "bIsSpecial", MG "AddDrinkToDeckRandom()"}, [](E e) { auto d = drinks(e, [&](u64 o) { return e.game.get<u8>(o, DR "bIsSpecial") != 0; }); std::shuffle(d.begin(), d.end(), std::mt19937{std::random_device{}()}); d.resize(std::min<size_t>(10, d.size())); toDeck(e, d); });
    A("deck.hand", "Drink in mano", "Drink to hand", "Te ne dà uno a caso", "Gives you a random one", {DR "bIsEnabled", MG "AddDrinkToPlayerHand()"}, [](E e) { auto d = drinks(e); e.game.call(match(e), MG "AddDrinkToPlayerHand", {Arg::p("DrinkData", d[rnd(0, int(d.size()) - 1)])}); });
    G("deck.return", "Rimetti i drink nel mazzo", "Return drinks to deck", "Quelli che hai in mano", "The ones in your hand", match, MG "ReturnPlayerDrinksToDeck");
    VG("deck.bless", "Benedici un drink", "Bless a drink", "Per ID, con l'effetto benedizione del gioco", "By ID, with the game's blessing effect", match, MG "BlessDrinkByDrinkID", "DrinkID", 1, 0, 99999);
    VG("deck.ban", "Bandisci un drink", "Ban a drink", "Per ID: non esce più in questa sfida", "By ID: it stops showing up in this match", match, MG "BanDrinkFromDeckOptionByDrinkID", "DrinkID", 1, 0, 99999);

    // ============================================================ DIVERTIMENTO
    C = Cat::Fun;
    auto size = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, int who, double def) {
        Feature& f = N(id, it, en, itD, enD, kScale, def, 0.1, 10, 0.1, [=](E e, double v) {
            auto w = actors(e, who);  // riapplica solo se cambia il numero o compare un oggetto nuovo
            u64 sig = u64(v * 100); for (u64 a : w) sig = sig * 31 + a;
            double& last = e.memo(2, -1);
            if (last == double(sig >> 12)) return;
            scaleTo(e, w, v, v, v);
            last = double(sig >> 12);
        });
        f.slow = true;
        f.stop = [=](E e) { unscale(e, who); };
    };
    size("fun.femme", "Dimensioni della Femme", "Femme size", "2 = gigante, 0.5 = tascabile", "2 = giant, 0.5 = pocket size", 0, 1.5);
    size("fun.glass", "Dimensioni dei bicchieri", "Glass size", "Boccali enormi o bicchierini", "Huge mugs or tiny shots", 1, 1.8);
    size("fun.board", "Dimensioni della lavagna", "Board size", "Il tabellone dei punteggi", "The score board", 2, 1.3);
    size("fun.self", "Le tue dimensioni", "Your size", "In esplorazione: formica o colosso", "While exploring: ant or colossus", 3, 0.3);
    auto shape = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, int who, std::function<Vec(double t)> fn, bool still = false) {
        Feature& f = T(id, it, en, itD, enD, kScale, [=](E e, double) {
            double& done = e.memo(2, 0);
            if (still && done) return;
            Vec v = fn(secs());
            scaleTo(e, actors(e, who), v[0], v[1], v[2]);
            done = 1;
        });
        f.slow = true;
        f.stop = [=](E e) { unscale(e, who); };
    };
    shape("fun.pancake", "Femme frittella", "Pancake Femme", "Bassa e larghissima", "Short and very wide", 0, [](double) { return Vec{1.7, 1.7, 0.45}; }, true);
    shape("fun.noodle", "Femme spaghetto", "Noodle Femme", "Alta e sottilissima", "Tall and very thin", 0, [](double) { return Vec{0.5, 0.5, 1.7}; }, true);
    shape("fun.breath", "Femme gelatina", "Jelly Femme", "Si allarga e si allunga di continuo", "She keeps squashing and stretching", 0, [](double t) { double s = std::sin(t * 3) * 0.18; return Vec{1 + s, 1 + s, 1 - s}; });
    shape("fun.bounce", "Bicchieri ballerini", "Dancing glasses", "Si gonfiano a tempo", "They pulse to the beat", 1, [](double t) { double s = 1 + 0.3 * std::fabs(std::sin(t * 4)); return Vec{s, s, s}; });
    auto spin = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, int who, std::function<Vec(double t, double v)> fn, double def, double mx) {
        Feature& f = N(id, it, en, itD, enD, kRot, def, 1, mx, 5, [=](E e, double v) { Vec r = fn(secs(), v); turnTo(e, actors(e, who), r[0], r[1], r[2]); });
        f.slow = true;
        f.stop = [=](E e) { unturn(e, who); };
    };
    spin("fun.spinglass", "Bicchieri trottola", "Spinning glasses", "Gradi al secondo, a scatti", "Degrees per second, in steps", 1, [](double t, double v) { return Vec{0, std::fmod(t * v, 360), 0}; }, 90, 720);
    spin("fun.spinfemme", "Femme trottola", "Spinning Femme", "Gradi al secondo, a scatti", "Degrees per second, in steps", 0, [](double t, double v) { return Vec{0, std::fmod(t * v, 360), 0}; }, 60, 720);
    spin("fun.sway", "Femme barcollante", "Swaying Femme", "Dondola di tanti gradi", "Sways by this many degrees", 0, [](double t, double v) { return Vec{0, 0, std::sin(t * 2) * v}; }, 12, 90);
    spin("fun.swayboard", "Mal di mare", "Seasick", "La lavagna rolla come su una nave", "The board rolls like on a ship", 2, [](double t, double v) { return Vec{0, 0, std::sin(t * 1.5) * v}; }, 8, 90);
    auto hide = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, int who) {
        auto set = [=](E e, bool h) { Calls c; for (u64 a : actors(e, who)) c.push_back({a, {Arg::b("bNewHidden", h)}}); e.game.callMany("@Actor.SetActorHiddenInGame", c); };
        Feature& f = add(id, Kind::Toggle, it, en, itD, enD, {"@Actor.SetActorHiddenInGame()"});
        f.run = [=](E e, double) { set(e, true); };
        f.stop = [=](E e) { set(e, false); };
    };
    hide("fun.ghostfemme", "Femme invisibile", "Invisible Femme", "Bevi contro il nulla", "Drink against thin air", 0);
    hide("fun.ghostglass", "Bicchieri invisibili", "Invisible glasses", "Quelli sul tavolo adesso", "The ones on the table right now", 1);
    hide("fun.ghostboard", "Lavagna invisibile", "Invisible board", "Nessun punteggio in vista", "No score in sight", 2);
    A("board.slosh", "Scuoti i liquidi", "Slosh the liquids", "Un'onda nei tubi della lavagna", "A wave in the board's tubes", {"Board.SloshLiquids()"}, [](E e) { e.game.call(board(e), "Board.SloshLiquids", {Arg::f("Strength", 5)}); });
    T("board.storm", "Tempesta nei tubi", "Storm in the tubes", "I liquidi non stanno mai fermi", "The liquids never settle", {"Board.SloshLiquids()"}, [](E e, double) { if (every(e, 0.7)) e.game.call(board(e), "Board.SloshLiquids", {Arg::f("Strength", float(rnd(3, 9)))}); }).slow = true;
    A("board.burst", "Fontana di bollicine", "Bubble fountain", "Uno spruzzo da entrambi i lati", "A burst on both sides", {"Board.TriggerLiquidBurst()"}, [](E e) { burst(e, 0, 40); burst(e, 1, 40); });
    T("board.fizz", "Spumante", "Sparkling", "Bollicine continue, un lato alla volta", "Endless bubbles, one side at a time", {"Board.TriggerLiquidBurst()"}, [](E e, double) { if (every(e, 0.8)) { double& s = e.memo(2, 0); burst(e, int(s), 12); s = 1 - s; } }).slow = true;
    {
        auto fill = [](E e, float a, float b) { u64 o = board(e); e.game.callMany("Board.SetLiquidTargetFill", {{o, {Arg::b("Side", false), Arg::f("Fill01", a)}}, {o, {Arg::b("Side", true), Arg::f("Fill01", b)}}}); };
        Feature& f = T("board.wave", "Altalena dei livelli", "Level seesaw", "I tubi salgono e scendono: è solo scena", "The tubes go up and down: just for show", {"Board.SetLiquidTargetFill()", ST "AlcoholCurrent"}, [=](E e, double) { float s = float(0.5 + 0.45 * std::sin(secs() * 2)); fill(e, s, 1 - s); });
        f.slow = true;
        f.stop = [=](E e) { fill(e, float(pct(e, player(e))), float(pct(e, femme(e)))); };
    }
    G("board.tilt", "Inclina la lavagna", "Tilt the board", "L'animazione usata dal gioco", "The game's own animation", board, "Board.PlayTilt");
    G("board.straight", "Raddrizza la lavagna", "Straighten the board", "Annulla l'inclinazione", "Undoes the tilt", board, "Board.ResetTilt");
    G("board.shake", "Terremoto", "Earthquake", "Fa tremare la lavagna", "Shakes the board", board, "BP_Board_C.ShakeBoard");
    G("board.rotate", "Gira la lavagna", "Flip the board", "Mostra l'altro lato", "Shows the other side", board, "Board.Rotate");
    {
        Feature& f = add("board.glow", Kind::Toggle, "Lavagna luminosa", "Glowing board", "Tiene acceso il bagliore dei trick", "Keeps the trick glow on", {"Board.BeginFamTrickSuggestGlow()", "Board.EndFamTrickSuggestGlow()"});
        f.run = [](E e, double) { e.game.call(board(e), "Board.BeginFamTrickSuggestGlow"); };
        f.stop = [](E e) { e.game.call(board(e), "Board.EndFamTrickSuggestGlow"); };
    }
    const Needs kTime = {"WorldSettings", "@WorldSettings.TimeDilation"};
    auto clock = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Needs extra, std::function<double(E)> fn) {
        Needs n = kTime; n.insert(n.end(), extra.begin(), extra.end());
        T(id, it, en, itD, enD, n, [=](E e, double) { double v = fn(e); for (u64 w : e.game.live("WorldSettings")) e.hold(w, "@WorldSettings.TimeDilation", v); });
    };
    clock("time.drunk", "Tempo ubriaco", "Drunk time", "Accelera e rallenta di continuo", "Keeps speeding up and slowing down", {}, [](E) { return 1.05 + 0.65 * std::sin(secs() * 1.3); });
    clock("time.yours", "Più bevi, più rallenta", "The more you drink, the slower", "Il tempo segue il tuo alcol", "Time follows your alcohol", kAlc, [](E e) { return 1.0 - 0.7 * std::min(1.0, pct(e, player(e))); });
    clock("time.hers", "Più beve, più accelera", "The more she drinks, the faster", "Il tempo segue l'alcol della Femme", "Time follows the Femme's alcohol", kAlc, [](E e) { return 1.0 + 1.5 * std::min(1.0, pct(e, femme(e))); });
    clock("time.stop", "Ferma il tempo", "Freeze time", "Tutto immobile finché non lo spegni", "Everything stands still until you turn it off", {}, [](E) { return 0.0001; });
    clock("time.hiccup", "Singhiozzo", "Hiccups", "Uno scatto veloce ogni pochi secondi", "A quick jolt every few seconds", {}, [](E) { return std::fmod(secs(), 4) < 0.5 ? 4.0 : 1.0; });
    T("fun.mirror", "Specchio", "Mirror", "Hai sempre la sua stessa % di alcol, senza bust", "You always share her alcohol %, without busting", kAlc, [](E e, double) { pourPct(e, player(e), std::min(0.99, pct(e, femme(e)))); });
    T("fun.vampire", "Vampiro", "Vampire", "Ogni sorso che bevi finisce a lei", "Every sip you take goes to her instead", kAlc, [](E e, double) { u64 p = player(e), f = femme(e); double& last = e.memo(p, alc(e, p)); int now = alc(e, p); if (now > last) { pour(e, f, std::min(lim(e, f) - 1, alc(e, f) + now - int(last))); pour(e, p, int(last)); } else last = now; });
    T("fun.seesaw", "Vasi comunicanti", "Communicating vessels", "Quando lei beve, tu smaltisci altrettanto", "When she drinks, you sober up by as much", kAlc, [](E e, double) { u64 p = player(e), f = femme(e); double& last = e.memo(f, alc(e, f)); int now = alc(e, f); if (now > last) pour(e, p, std::max(0, alc(e, p) - (now - int(last)))); last = now; });
    N("fun.swapper", "Scambio a sorpresa", "Surprise swap", "Ogni tanti secondi vi scambia l'alcol", "Swaps your alcohol every so many seconds", kAlc, 20, 2, 600, 5, [](E e, double v) { if (!every(e, v)) return; u64 p = player(e), f = femme(e); double a = pct(e, p), b = pct(e, f); pourPct(e, p, b); pourPct(e, f, a); });
    N("fun.chaos", "Caos", "Chaos", "Ogni tanti secondi, alcol a caso per entrambi", "Every so many seconds, random alcohol for both", kAlc, 15, 2, 600, 5, [](E e, double v) { if (every(e, v)) for (u64 c : {player(e), femme(e)}) pourPct(e, c, rnd(0, 95) / 100.0); });
    A("fun.roulette", "Roulette russa", "Russian roulette", "Uno dei due finisce a un punto dal limite", "One of you ends up one point from the limit", kAlc, [](E e) { u64 c = rnd(0, 1) ? femme(e) : player(e); e.setAlcohol(c, lim(e, c) - 1); });
    A("fun.doubleup", "Doppio o niente", "Double or nothing", "50%: monete raddoppiate o azzerate", "50%: coins doubled or gone", {PP "CurrentCoins"}, [](E e) { int c = e.game.geti(prog(e), PP "CurrentCoins"); bool w = rnd(0, 1); e.setCoins(w ? int(std::min(99999999ll, 2ll * c)) : 0); e.say(w ? "Hai vinto!" : "Hai perso tutto", w ? "You won!" : "You lost it all"); });
    A("fun.slot", "Slot machine", "Slot machine", "Costa 50 monete, ne paga fino a 5000", "Costs 50 coins, pays up to 5000", {PP "CurrentCoins"}, [](E e) {
        int c = e.game.geti(prog(e), PP "CurrentCoins");
        e.need(c >= 50, "servono 50 monete", "you need 50 coins");
        int a = rnd(1, 7), b = rnd(1, 7), d = rnd(1, 7), win = a == b && b == d ? (a == 7 ? 5000 : 500) : a == b || b == d || a == d ? 75 : 0;
        std::string r = std::to_string(a) + " " + std::to_string(b) + " " + std::to_string(d) + "  +" + std::to_string(win);
        e.setCoins(c - 50 + win);
        e.say(r, r);
    });
    N("fun.sponsor", "Sponsor", "Sponsor", "Monete per ogni punto che beve la Femme", "Coins for every point the Femme drinks", {ST "AlcoholCurrent", PP "CurrentCoins"}, 10, 1, 9999, 5, [](E e, double v) { u64 f = femme(e); double& last = e.memo(f, alc(e, f)); int now = alc(e, f); if (now > last) addCoins(e, int((now - last) * v)); last = now; });
    N("fun.paid", "Bevitore professionista", "Professional drinker", "Monete per ogni punto che bevi tu", "Coins for every point you drink", {ST "AlcoholCurrent", PP "CurrentCoins"}, 10, 1, 9999, 5, [](E e, double v) { u64 p = player(e); double& last = e.memo(p, alc(e, p)); int now = alc(e, p); if (now > last) addCoins(e, int((now - last) * v)); last = now; });
    mixT("fun.random", "Drink misteriosi", "Mystery drinks", "Gradazioni a caso da 0 a 15", "Random strengths from 0 to 15", [](E e, u64 d, double, double) { return e.memo(d, rnd(0, 15)); });
    mixT("fun.invert", "Mondo al contrario", "Upside down", "I forti diventano deboli e viceversa", "Strong ones become weak and vice versa", [](E, u64, double o, double) { return std::max(0.0, 14 - o); });
    mixT("fun.bomb", "Bicchiere bomba", "Bomb glass", "Un drink su sei vale 50, gli altri zero", "One drink in six is worth 50, the rest zero", [](E e, u64 d, double, double) { return e.memo(d, rnd(1, 6) == 1 ? 50 : 0); });
    {
        T("fun.ice", "Pavimento ghiacciato", "Icy floor", "In esplorazione scivoli ovunque", "You slide everywhere while exploring", {MV "GroundFriction", MV "BrakingDecelerationWalking", "@Character.CharacterMovement"}, [](E e, double) { u64 m = mover(e); e.hold(m, MV "GroundFriction", 0.05); e.hold(m, MV "BrakingDecelerationWalking", 20); });
    }
    T("fun.hop", "Canguro", "Kangaroo", "In esplorazione salti da solo di continuo", "You keep hopping while exploring", {"@Character.Jump()"}, [](E e, double) { if (every(e, 1)) e.game.call(walker(e), "@Character.Jump"); }).slow = true;

    // ============================================================ SFIDE ESTREME (contro di te)
    C = Cat::Hard;
    KA("hard.blind", "Al buio", "In the dark", "Non vedi mai cosa c'è nei bicchieri", "You never see what is in the glasses", {"Glass"}, "Glass.bIsOpenedToPlayer", 0);
    KA("hard.oracle", "Femme veggente", "Psychic Femme", "Lei conosce sempre ogni bicchiere", "She always knows every glass", {"Glass"}, "Glass.bIsKnownToBartender", 1);
    N("hard.limit", "Astemio", "Lightweight", "Il tuo limite resta bassissimo", "Your limit stays very low", {ST "AlcoholMax"}, 10, 2, 999, 1, [](E e, double v) { e.hold(player(e), ST "AlcoholMax", v); });
    N("hard.herlimit", "Femme di ferro", "Iron Femme", "Il suo limite resta altissimo", "Her limit stays very high", {ST "AlcoholMax"}, 200, 1, 9999, 10, [](E e, double v) { e.hold(femme(e), ST "AlcoholMax", v); });
    N("hard.detox", "Femme che smaltisce", "Sobering Femme", "Perde tanti punti ogni 5 secondi", "She loses this many points every 5 seconds", kAlc, 1, 1, 50, 1, [](E e, double v) { u64 c = femme(e); if (every(e, 5)) pour(e, c, std::max(0, alc(e, c) - int(v))); });
    N("hard.drip", "Bar aperto", "Open bar", "Bevi tanti punti ogni 5 secondi", "You drink this many points every 5 seconds", kAlc, 1, 1, 50, 1, [](E e, double v) { u64 c = player(e); if (every(e, 5)) pour(e, c, std::min(std::max(0, lim(e, c) - 1), alc(e, c) + int(v))); });
    KA("hard.sealed", "Trick sigillati", "Sealed tricks", "Vinci senza poter usare trick", "Win without using tricks", {"SkillItemDataAsset"}, SK "bIsSealed", 1);
    KA("hard.facedown", "Trick coperti", "Face-down tricks", "Li usi senza sapere quali sono", "Use them without knowing which is which", {"SkillItemDataAsset"}, SK "bIsFaceDown", 1);
    K("hard.poor", "Voto di povertà", "Vow of poverty", "Non guadagni monete in sfida", "You earn no coins in matches", match, MG "CoinGainedMultiplier", 0);
    K("hard.prices", "Inflazione", "Inflation", "In sfida tutto costa il triplo", "Everything costs three times as much in matches", match, MG "CoinUsedMultiplier", 3);
    K("hard.flip", "Lancio sfortunato", "Unlucky flip", "Perdi sempre il lancio della moneta", "You always lose the coin flip", match, MG "bWonCoinFlip", 0);
    KA("hard.combo", "Combo garantita", "Guaranteed combo", "La Femme accoppia sempre due trick", "The Femme always pairs two tricks", {"GameLevelDataAsset"}, LV "FamSkillComboBaseChance", 1);
    KA("hard.tricks", "Femme scatenata", "Femme unleashed", "Usa i trick anche da sobria", "She uses tricks even when sober", {"FamSkillItemDataAsset"}, "FamSkillItemDataAsset.RequiredFamAlcoholPercent", 0);
    KA("hard.unlocked", "Repertorio completo", "Full repertoire", "I suoi trick non aspettano i drink sbloccati", "Her tricks no longer wait for unlocked drinks", {"FamSkillItemDataAsset"}, "FamSkillItemDataAsset.RequiredUnlockedSpecialDrinkCount", 0);
    N("hard.gauge", "Regola lampo", "Quick rule", "La gauge Fam si riempie con così poco", "The Fam gauge fills with just this much", {RU "FamRuleGaugeMax"}, 2, 1, 99, 1, [](E e, double v) { e.hold(rule(e), RU "FamRuleGaugeMax", v); });
    T("hard.onelife", "Una vita sola", "One life", "Gli LP non superano mai 1", "LP never go above 1", {PP "CurrentLP"}, [](E e, double) { u64 p = prog(e); if (e.game.geti(p, PP "CurrentLP") > 1) e.hold(p, PP "CurrentLP", 1); });
    K("hard.trip", "Pavimento assassino", "Killer floor", "Inciampare è sempre fatale", "Tripping is always fatal", rule, RU "TripDeathChance", 1);
    K("hard.search", "Una sola ricerca", "Single search", "Per le prossime esplorazioni", "For the next explorations", rule, RU "MaxSearchAvailableCount", 1);

    // ============================================================ STILE
    C = Cat::Style;
    const Needs kTint = {"@PlayerCameraManager.StartCameraFade()", "@PlayerCameraManager.StopCameraFade()"};
    auto filter = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, float r, float g, float b, double def) {
        Feature& f = N(id, it, en, itD, enD, kTint, def, 1, 95, 5, [=](E e, double v) { double& last = e.memo(only(e, "GameplayCamerasPlayerCameraManager"), -1); if (last == v) return; tint(e, r, g, b, float(v / 100)); last = v; });
        f.slow = true;
        f.stop = untint;
    };
    filter("tint.red", "Filtro rosso", "Red filter", "Luci da locale notturno, intensità in %", "Nightclub lights, strength in %", 1, 0, 0.05f, 20);
    filter("tint.blue", "Filtro blu", "Blue filter", "Notte fredda, intensità in %", "Cold night, strength in %", 0.05f, 0.2f, 1, 20);
    filter("tint.green", "Filtro assenzio", "Absinthe filter", "Tutto verde, intensità in %", "Everything green, strength in %", 0.1f, 1, 0.2f, 18);
    filter("tint.gold", "Filtro tramonto", "Sunset filter", "Caldo e dorato, intensità in %", "Warm and golden, strength in %", 1, 0.5f, 0.05f, 18);
    filter("tint.pink", "Filtro rosa", "Pink filter", "Zucchero filato, intensità in %", "Cotton candy, strength in %", 1, 0.2f, 0.6f, 20);
    filter("tint.dark", "Luci basse", "Dim lights", "Oscura lo schermo, intensità in %", "Darkens the screen, strength in %", 0, 0, 0, 40);
    filter("tint.fog", "Nebbia", "Fog", "Vela tutto di bianco, intensità in %", "Veils everything in white, strength in %", 0.9f, 0.9f, 0.95f, 30);
    {
        Feature& f = N("tint.rainbow", "Arcobaleno", "Rainbow", "I colori scorrono lentamente, intensità in %", "Colours drift slowly, strength in %", kTint, 18, 1, 95, 5, [](E e, double v) { double t = secs() * 0.6; auto k = [&](double o) { return float(0.5 + 0.5 * std::sin(t + o)); }; tint(e, k(0), k(2.1), k(4.2), float(v / 100)); });
        f.slow = true;
        f.stop = untint;
        Feature& g = T("tint.drunk", "Vista annebbiata", "Blurry eyes", "Lo schermo si scurisce quanto più bevi", "The screen gets darker the more you drink", {kTint[0], kTint[1], ST "AlcoholCurrent"}, [](E e, double) { tint(e, 0.25f, 0, 0.2f, float(0.6 * std::min(1.0, pct(e, player(e))))); });
        g.slow = true;
        g.stop = untint;
    }
    A("tint.curtain", "Sipario", "Curtain", "Dal nero alla scena in tre secondi", "From black to the scene in three seconds", {kTint[0]}, [](E e) { e.game.call(only(e, "GameplayCamerasPlayerCameraManager"), "@PlayerCameraManager.StartCameraFade", {Arg::f("FromAlpha", 1), Arg::f("ToAlpha", 0), Arg::f("Duration", 3), Arg::c("Color", 0, 0, 0), Arg::b("bShouldFadeAudio", false), Arg::b("bHoldWhenFinished", false)}); });
    auto cam = [](E e) { return only(e, "GameplayCamerasPlayerCameraManager"); };
    T("cam.cinema", "Bande da cinema", "Cinema bars", "Formato panoramico con le bande nere", "Widescreen with black bars", {CAM "bEnableLetterbox"}, [=](E e, double) { e.hold(cam(e), CAM "bEnableLetterbox", 1); });
    N("cam.ratio", "Formato dell'immagine", "Aspect ratio", "2.39 = cinema, 1.33 = vecchia TV", "2.39 = cinema, 1.33 = old TV", {CAM "bEnableLetterbox", CAM "LetterboxAspectRatio"}, 2.39, 1, 4, 0.1, [=](E e, double v) { e.hold(cam(e), CAM "bEnableLetterbox", 1); e.hold(cam(e), CAM "LetterboxAspectRatio", v); });
    KN("cam.fov", "FOV senza limiti", "Unlimited FOV", "In esplorazione, oltre il massimo delle opzioni", "While exploring, past the options maximum", cam, CAM "SearchCameraFOVOverride", 130, 5, 170, 5);
    T("cam.wobble", "FOV ubriaco", "Drunk FOV", "In esplorazione la visuale respira", "The view breathes while exploring", {CAM "SearchCameraFOVOverride"}, [=](E e, double) { e.hold(cam(e), CAM "SearchCameraFOVOverride", 90 + 18 * std::sin(secs() * 1.5)); });
    auto drunk = [](E e, int l) { e.game.call(only(e, "DrunkEffectPostProcess"), "DrunkEffectPostProcess.ChobiSetDrunkLevel", {Arg::i("Level", l)}); };
    V("fx.level", "Livello effetto sbronza", "Drunk effect level", "Quanto si deforma lo schermo", "How much the screen warps", {"DrunkEffectPostProcess.ChobiSetDrunkLevel()"}, 3, 0, 10, [=](E e, double v) { drunk(e, int(v)); });
    A("fx.pulse", "Lampo in negativo", "Negative flash", "Lo stesso dei drink forti", "The same one strong drinks trigger", {"NegaPulseSubsystem.Play()"}, [](E e) { e.game.call(only(e, "NegaPulseSubsystem"), "NegaPulseSubsystem.Play", {Arg::f("StrengthScale", 1), Arg::f("NegaScale", 1)}); });
    G("fx.pulsestop", "Ferma il lampo", "Stop the flash", "Interrompe quello in corso", "Cuts the current one short", [](E e) { return only(e, "NegaPulseSubsystem"); }, "NegaPulseSubsystem.Stop");
    KAN("fx.negamin", "Soglia dei lampi", "Flash threshold", "Alcol minimo del drink che li fa partire", "Minimum drink alcohol that triggers them", {"NegaPulseDataAsset"}, NP "MinAlcohol", 1, 0, 999);
    KAN("fx.negacontrast", "Contrasto dei lampi", "Flash contrast", "Quanto sono marcati", "How marked they are", {"NegaPulseDataAsset"}, NP "Contrast", 2, 0, 10, 0.5);
    KAN("fx.negabeats", "Battiti del lampo", "Flash beats", "Quante pulsazioni fa ogni volta", "How many pulses each one has", {"NegaPulseDataAsset"}, NP "BeatCount", 3, 0, 10);
    KAN("fx.negavolume", "Volume del battito", "Heartbeat volume", "0 lo toglie, 1 è pieno", "0 removes it, 1 is full", {"NegaPulseDataAsset"}, NP "BeatSoundVolume", 0, 0, 2, 0.1);
    auto audio = [](E e) { return only(e, "AudioSubsystem"); };
    SW("music.pause", "Metti in pausa la musica", "Pause the music", "Gli effetti sonori restano", "Sound effects stay on", audio, "AudioSubsystem.SetBGMPaused", "bPaused", true);
    A("music.stop", "Sfuma la musica", "Fade the music out", "Silenzio in tre secondi", "Silence in three seconds", {"AudioSubsystem.StopAllBGM()"}, [=](E e) { e.game.call(audio(e), "AudioSubsystem.StopAllBGM", {Arg::f("FadeOutTime", 3)}); });
    G("music.refresh", "Fai ripartire la musica", "Restart the music", "Rimette quella giusta per la scena", "Puts back the right track for the scene", [](E e) { return only(e, "AudioDirector_MainGame"); }, "AudioDirector_MainGame.RefreshBGM");
    KN("text.speed", "Velocità dei dialoghi", "Dialogue speed", "Moltiplica la velocità del testo", "Multiplies text speed", settings, US "DialogueTextSpeedScale", 5, 0.1, 100, 0.5);
    {
        auto set = [](E e, bool v) { e.game.call(match(e), MG "SetDialogueVisible", {Arg::b("bVisible", v), Arg::f("duration", 0.2f)}); };
        Feature& f = add("text.hide", Kind::Toggle, "Nascondi i dialoghi", "Hide dialogue", "Per screenshot puliti", "For clean screenshots", {MG "SetDialogueVisible()"});
        f.run = [=](E e, double) { set(e, false); };
        f.stop = [=](E e) { set(e, true); };
    }
    {
        auto show = [](E e, bool on) { e.game.call(board(e), on ? "Board.ChobiShowBoard" : "Board.ChobiHideBoard", {Arg::f("SpeedRate", 1)}); };
        Feature& f = add("board.away", Kind::Toggle, "Ritira la lavagna", "Put the board away", "Esce di scena con la sua animazione", "Leaves the scene with its own animation", {"Board.ChobiHideBoard()", "Board.ChobiShowBoard()"});
        f.run = [=](E e, double) { show(e, false); };
        f.stop = [=](E e) { show(e, true); };
    }
    SW("look.invert", "Inverti asse verticale", "Invert vertical look", "Mouse e gamepad insieme", "Mouse and gamepad together", settings, US "SetLookYInvertedAll", "bInverted", true);
    VG("look.sens", "Sensibilità visuale", "Look sensitivity", "Il valore delle opzioni, per mouse e gamepad", "The options value, for mouse and gamepad", settings, US "SetLookSensitivityAll", "Step", 10, 0, 100);
    VG("gfx.quality", "Qualità grafica", "Graphics quality", "Indice delle opzioni: 0 è il più basso", "Options index: 0 is the lowest", settings, US "SetQualityIndex", "Index", 2, 0, 10);

    // ============================================================ SALVATAGGI
    C = Cat::World;
    A("save.backup", "Copia i salvataggi", "Back up saves", "In DGR-Cheats\\backup, con data e ora", "Into DGR-Cheats\\backup, with date and time", {}, [](E e) {
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::path root = fs::path(dataDir()).parent_path(), src;
        for (auto& d : fs::directory_iterator(root, ec)) {
            std::wstring n = d.path().filename().wstring();
            if (n.rfind(L"PUKEY_GODDESS", 0) == 0 && fs::is_directory(d.path() / "Saved" / "SaveGames", ec)) src = d.path() / "Saved" / "SaveGames";
        }
        e.need(!src.empty(), "cartella dei salvataggi non trovata", "save folder not found");
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t b[64];
        swprintf(b, 64, L"%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        fs::path dst = fs::path(dataDir()) / "backup" / b;
        fs::create_directories(dst, ec);
        int n = 0;
        for (auto& f : fs::recursive_directory_iterator(src, ec)) {
            fs::path to = dst / f.path().lexically_relative(src);
            if (f.is_directory()) { fs::create_directories(to, ec); continue; }
            e.need(CopyFileW(f.path().c_str(), to.c_str(), TRUE), "copia non riuscita", "copy failed");
            n++;
        }
        e.need(n, "nessun salvataggio da copiare", "no saves to copy");
        e.need(!ec, "copia non riuscita", "copy failed");
    });
    const Needs kS = {kSnap, kSnap + std::size(kSnap)};
    A("snap2.save", "Crea snapshot 2", "Take snapshot 2", "Un secondo posto per le statistiche", "A second slot for your stats", kS, [](E e) { snapSave(e, 2); });
    A("snap2.load", "Ripristina snapshot 2", "Restore snapshot 2", "Rimette le statistiche del posto 2", "Puts back the stats from slot 2", kS, [](E e) { snapLoad(e, 2); });
    A("snap3.save", "Crea snapshot 3", "Take snapshot 3", "Un terzo posto per le statistiche", "A third slot for your stats", kS, [](E e) { snapSave(e, 3); });
    A("snap3.load", "Ripristina snapshot 3", "Restore snapshot 3", "Rimette le statistiche del posto 3", "Puts back the stats from slot 3", kS, [](E e) { snapLoad(e, 3); });
    N("save.auto", "Salvataggio automatico", "Autosave", "Ogni tanti minuti", "Every so many minutes", {PP "AsyncSaveData()"}, 5, 1, 120, 1, [](E e, double v) { if (every(e, v * 60)) e.game.call(prog(e), PP "AsyncSaveData"); }).slow = true;
    A("save.help", "Rivedi i tutorial", "See tutorials again", "Il contrario di Salta i tutorial", "The opposite of Skip tutorials", {SG "bHasSeenFamRuleSuggest", SG "bHasSeenDrinkDeckHelp", SG "bHasSeenFirstPlayHelp", SG "bHasSeenLevelHelp", SG "bHasSeenFamTrickHelp"}, [](E e) { u64 s = save(e); for (const char* f : {SG "bHasSeenFamRuleSuggest", SG "bHasSeenDrinkDeckHelp", SG "bHasSeenFirstPlayHelp", SG "bHasSeenLevelHelp", SG "bHasSeenFamTrickHelp"}) e.game.set<u8>(s, f, 0); });
    A("save.bar", "Bonus del bar", "Bar bonus", "Lo rimette in attesa di essere riscosso", "Makes it ready to be collected again", {SG "bBarDrinkBonusPending"}, [](E e) { e.game.set<u8>(save(e), SG "bBarDrinkBonusPending", 1); });
    G("save.famwon", "Segna Femme battuta", "Mark Femme as beaten", "Permanente: prima copia i salvataggi", "Permanent: back up your saves first", prog, PP "MarkFamWon");

    // ============================================================ COMBO: accendono piu' funzioni insieme
    C = Cat::Combo;
    using Set = std::vector<std::pair<const char*, double>>;
    auto combo = [&](const char* id, const char* it, const char* en, const char* itD, const char* enD, Set set) {
        Feature& f = add(id, Kind::Toggle, it, en, itD, enD, {});
        f.run = [=](E e, double) {
            for (size_t i = 0; i < set.size(); i++) {
                int k = e.find(set[i].first);
                if (k < 0 || e.isOn(k)) continue;  // gia' acceso dall'utente: non e' nostro da spegnere
                e.setToggle(k, true, set[i].second);
                e.memo(i, 1);
            }
        };
        f.stop = [=](E e) { for (size_t i = 0; i < set.size(); i++) if (e.memo(i, 0)) e.setToggle(e.find(set[i].first), false, set[i].second); };
    };
    combo("combo.god", "Invincibile", "Invincible", "Sempre sobrio, LP, TP e monete infiniti", "Always sober, infinite LP, TP and coins", {{"player.god", 0}, {"lp.lock", 0}, {"player.tplock", 0}, {"coins.lock", 0}});
    combo("combo.xray", "Raggi X", "X-ray", "Bicchieri visibili, trick liberi, vista lucida", "Visible glasses, free tricks, clear vision", {{"glass.peek", 0}, {"tricks.unseal", 0}, {"fx.drunk", 0}, {"fx.nega", 0}});
    combo("combo.tourist", "Turista", "Tourist", "Esplori senza limiti, costi né cadute", "Explore with no limits, costs or falls", {{"search.infinite", 0}, {"search.free", 0}, {"soul.free", 0}, {"trip.never", 0}, {"search.anyside", 0}});
    combo("combo.tycoon", "Magnate", "Tycoon", "Guadagni alti, reroll e sfide gratis", "High income, free rerolls and matches", {{"coin.gain", 5}, {"coin.free", 0}, {"rule.reroll", 0}, {"coins.rain", 25}, {"rule.maxcoins", 9999999}});
    combo("combo.magician", "Prestigiatore", "Magician", "Trick senza requisiti, scadenze o sigilli", "Tricks with no requirements, expiry or seals", {{"tricks.noreq", 0}, {"tricks.keep", 0}, {"tricks.select", 0}, {"tricks.unseal", 0}, {"tricks.anyglass", 0}, {"player.tplock", 0}});
    combo("combo.rush", "Partita lampo", "Speed run", "Gioco veloce, dialoghi rapidi, Femme fragile", "Fast game, quick dialogue, fragile Femme", {{"world.speed", 2}, {"text.speed", 10}, {"femme.holdlimit", 25}});
    combo("combo.doll", "Femme disarmata", "Disarmed Femme", "Senza trick, combo, TP, monete né regola", "No tricks, combos, TP, coins or rule", {{"femme.notricks", 0}, {"femme.nocombo", 0}, {"femme.notp", 0}, {"coin.femme", 0}, {"gauge.lock", 0}, {"glass.blind", 0}});
    combo("combo.party", "Festa", "Party", "Arcobaleno, bicchieri ballerini e spumante", "Rainbow, dancing glasses and bubbles", {{"tint.rainbow", 15}, {"fun.bounce", 0}, {"board.fizz", 0}, {"fun.breath", 0}});
    combo("combo.hangover", "Postumi", "Hangover", "Tempo ubriaco, mal di mare e vista annebbiata", "Drunk time, seasickness and blurry eyes", {{"time.drunk", 0}, {"fun.swayboard", 8}, {"tint.drunk", 0}, {"fun.sway", 10}});
    combo("combo.casino", "Casinò", "Casino", "Drink misteriosi, scambi a sorpresa e sponsor", "Mystery drinks, surprise swaps and a sponsor", {{"fun.random", 0}, {"fun.swapper", 30}, {"fun.sponsor", 10}});
    combo("combo.film", "Film noir", "Film noir", "Bande nere, luci basse e tempo rallentato", "Black bars, dim lights and slow time", {{"cam.cinema", 0}, {"tint.dark", 35}, {"world.speed", 0.8}});
    combo("combo.moon", "Passeggiata lunare", "Moonwalk", "Gravità bassa, salti alti e controllo in aria", "Low gravity, high jumps and air control", {{"move.gravity", 0.2}, {"move.jumpforce", 700}, {"move.air", 1}, {"fun.hop", 0}});
    combo("combo.nightmare", "Incubo", "Nightmare", "Al buio, una vita, Femme veggente e scatenata", "In the dark, one life, psychic unleashed Femme", {{"hard.blind", 0}, {"hard.oracle", 0}, {"hard.onelife", 0}, {"hard.tricks", 0}, {"hard.combo", 0}});
    combo("combo.monk", "Monaco", "Monk", "Niente trick, monete o aiuti: solo tu e i bicchieri", "No tricks, coins or help: just you and the glasses", {{"hard.sealed", 0}, {"hard.poor", 0}, {"hard.search", 0}});
    A("combo.start", "Partenza forte", "Head start", "5000 monete, 9 LP e limite permanente a 60", "5000 coins, 9 LP and a permanent limit of 60", {PP "CurrentCoins", PP "CurrentLP", PP "CurrentMaxLP", PP "CurrentAlcoholMax"}, [](E e) { u64 p = prog(e); e.setCoins(std::max(5000, e.game.geti(p, PP "CurrentCoins"))); for (auto [f, v] : {std::pair<const char*, int>{PP "CurrentMaxLP", 9}, {PP "CurrentLP", 9}, {PP "CurrentAlcoholMax", 60}}) e.game.seti(p, f, std::max(v, e.game.geti(p, f))); });
    A("combo.finish", "Colpo di grazia", "Finishing move", "Tu a zero, lei a un punto dal limite", "You at zero, her one point from the limit", kAlc, [](E e) { u64 f = femme(e); e.setAlcohol(player(e), 0); e.setAlcohol(f, lim(e, f) - 1); });
    N("auto.finish", "Vittoria automatica", "Auto win", "Da questo turno la Femme resta a un punto dal limite", "From this turn on the Femme stays one point from the limit", {ST "AlcoholCurrent", ST "AlcoholMax", ST "AlcoholCurrentPercent", MG "CurrentTurn"}, 5, 1, 999, 1, [](E e, double v) { u64 f = femme(e); if (e.game.geti(match(e), MG "CurrentTurn") >= v && alc(e, f) < lim(e, f) - 1) pour(e, f, lim(e, f) - 1); });
    N("auto.comeback", "Rimonta", "Comeback", "Se sei più ubriaco di lei, smaltisci tanti punti al secondo", "While you are drunker than her, you sober up by this much per second", kAlc, 2, 1, 50, 1, [](E e, double v) { u64 p = player(e), f = femme(e); if (every(e, 1) && pct(e, p) > pct(e, f)) pour(e, p, std::max(0, alc(e, p) - int(v))); });
}
