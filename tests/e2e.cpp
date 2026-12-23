// Test end-to-end: avvia il finto gioco, esegue OGNI funzione del menu e confronta con lo stato
// scritto dal gioco stesso (fakegame.txt), poi simula due aggiornamenti (offset spostati, campo rimosso).
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include "../src/game/features.h"

namespace fs = std::filesystem;
static int g_fail = 0, g_ok = 0;
#define CHECK(c, ...) do { if (c) g_ok++; else { g_fail++; printf("FAIL %s:%d %s  ", __FILE__, __LINE__, #c); printf(__VA_ARGS__); puts(""); } fflush(stdout); } while (0)

struct Fake {
    PROCESS_INFORMATION pi{};
    // stamp cambia il timestamp PE: per il menu e' un'altra versione del gioco
    Fake(const std::wstring& args, u32 stamp) {
        fs::path src = fs::path(Process::kExe), dir = "v" + std::to_string(stamp), dst = dir / src;
        fs::create_directories(dir);
        std::ifstream i(src, std::ios::binary);
        std::stringstream ss; ss << i.rdbuf();
        std::string b = ss.str();
        u32 pe; memcpy(&pe, &b[0x3C], 4); memcpy(&b[pe + 8], &stamp, 4);
        std::ofstream(dst, std::ios::binary) << b;
        std::wstring cmd = L"\"" + fs::absolute(dst).wstring() + L"\" " + args;
        STARTUPINFOW si{}; si.cb = sizeof si;
        if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) printf("CreateProcess %lu\n", GetLastError());
    }
    ~Fake() { TerminateProcess(pi.hProcess, 0); WaitForSingleObject(pi.hProcess, 5000); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
};

static std::string line(int n) {
    for (int t = 0; t < 50; t++) {
        std::ifstream i("fakegame.txt");
        std::string a, b;
        if (std::getline(i, a) && std::getline(i, b) && b.rfind("calls=", 0) == 0) return n ? b : a;
        Sleep(10);
    }
    return "";
}
static double val(const char* k) {
    std::string l = " " + line(0);
    size_t p = l.find(std::string(" ") + k + "=");
    return p == std::string::npos ? -999 : atof(l.c_str() + p + strlen(k) + 2);
}

static void pump(Engine& e, u32 ms) { ULONGLONG end = GetTickCount64() + ms; do { e.step(); Sleep(5); } while (GetTickCount64() < end); }
static bool ready(Engine& e) { ULONGLONG end = GetTickCount64() + 20000; while (e.game.status != Game::Status::Ready && GetTickCount64() < end) { e.step(); Sleep(10); } pump(e, 150); return e.game.status == Game::Status::Ready; }
static int errors(Engine& e, bool print = true) {
    static u64 seen = 0; u64 n; auto l = e.logs(&n); int c = 0;
    if (n < seen) seen = 0;
    for (size_t i = l.size() - std::min<size_t>(size_t(n - seen), l.size()); i < l.size(); i++)
        if (l[i].error || l[i].text.find("waiting") != std::string::npos || l[i].text.find("direct write") != std::string::npos) { c++; if (print) printf("   log: %s\n", l[i].text.c_str()); }
    seen = n; return c;
}
static void act(Engine& e, const char* id, double v = 0) { int i = e.find(id); CHECK(i >= 0, "%s", id); if (i < 0) return; e.trigger(i, v); e.step(); CHECK(errors(e) == 0, "%s", id); }
static void sw(Engine& e, const char* id, bool on, double v = 0) { int i = e.find(id); CHECK(i >= 0, "%s", id); if (i < 0) return; e.setToggle(i, on, v); pump(e, on ? 250 : 30); CHECK(errors(e) == 0, "%s", id); }
static void settle(Engine& e) { pump(e, 260); }

static void sweep(Engine& e) {
    // ogni funzione, una alla volta, coi valori predefiniti: nessun errore ammesso
    for (auto& f : e.features()) {
        int i = e.find(f.id);
        if (f.id == "save.backup") continue;  // provata a parte
        if (f.id == "fun.slot") act(e, "coins.set", 5000);  // costa 50 monete
        if (f.id == "tricks.byid") { act(e, "tricks.byid", 101); continue; }
        if (f.kind == Kind::Action || f.kind == Kind::Value) e.trigger(i, f.def), e.step();
        else { e.setToggle(i, true, f.def); pump(e, 60); e.setToggle(i, false, f.def); e.step(); e.step(); }
        int n = errors(e);
        CHECK(n == 0, "%s", f.id.c_str());
    }
}

// senza argomenti: tutto. "sweep" / "core": le due meta', per eseguirle in parallelo (cartelle e utenti diversi)
int main(int argc, char** argv) {
    const std::string part = argc > 1 ? argv[1] : "";
    SetConsoleOutputCP(CP_UTF8);
    for (auto& f : fs::directory_iterator(Profile::dir())) if (f.path().string().find("_000003E") != std::string::npos) fs::remove(f);
    {
        puts("== 1. versione sconosciuta: offset spostati di 24");
        Fake g(L"24", 1000);
        Engine e; e.italian = false;
        CHECK(ready(e), "%s", e.game.detail.c_str());
        CHECK(e.game.profile().source == Profile::Source::Reflection, "source");
        CHECK(e.game.missing().empty(), "missing %d", int(e.game.missing().size()));
        CHECK(e.game.off("PlayerProgressSubsystem.CurrentCoins") == 0x238 + 24, "coins");
        errors(e, false);
        if (part != "sweep") {
        act(e, "coins.set", 5000); settle(e); CHECK(val("coins") > 4900 && val("coins") <= 5000, "%g", val("coins"));
        sw(e, "coins.lock", true); double c0 = val("coins"); pump(e, 1500); CHECK(val("coins") >= c0 - 4, "%g < %g", val("coins"), c0); sw(e, "coins.lock", false);
        act(e, "level.max"); act(e, "lp.set", 7); act(e, "xp.set", 1234); settle(e);
        CHECK(val("level") == 40 && val("lp") == 7 && val("xp") == 1234, "level %g lp %g xp %g", val("level"), val("lp"), val("xp"));

        act(e, "femme.brink"); settle(e); CHECK(val("femme") == 78 && val("femmeBusted") == 0, "%g", val("femme"));
        act(e, "femme.max"); settle(e); CHECK(val("femmeBusted") == 1, "bust");
        act(e, "femme.unbust"); act(e, "femme.set", 20); settle(e); CHECK(val("femme") == 20 && val("femmeBusted") == 0, "%g", val("femme"));
        sw(e, "player.god", true); int zero = 0; for (int i = 0; i < 10; i++) { pump(e, 120); zero += val("player") <= 2; } CHECK(zero == 10, "god %d/10", zero); sw(e, "player.god", false);
        act(e, "player.swap"); act(e, "player.limit", 99); settle(e); CHECK(line(0).find("/99 playerBusted") != std::string::npos, "limit");

        sw(e, "glass.peek", true); settle(e); CHECK(val("peek") == 6, "%g", val("peek")); sw(e, "glass.peek", false); settle(e); CHECK(val("peek") == 1, "restore %g", val("peek"));
        sw(e, "glass.blind", true); settle(e); CHECK(val("blind") == 0, "blind"); sw(e, "glass.blind", false); settle(e); CHECK(val("blind") == 6, "restore");
        sw(e, "drink.alcohol", true, 2); settle(e); CHECK(val("drink3") == 8, "x2 una volta sola: %g", val("drink3"));
        e.setToggle(e.find("drink.alcohol"), true, 0); settle(e); CHECK(val("drink3") == 0, "x0 dal valore originale: %g", val("drink3"));
        sw(e, "drink.alcohol", false); settle(e); CHECK(val("drink3") == 4, "restore %g", val("drink3"));

        sw(e, "coin.gain", true, 5); sw(e, "world.speed", true, 3); sw(e, "world.femme", true, 0.5); sw(e, "tricks.noreq", true); sw(e, "tricks.unseal", true);
        sw(e, "soul.free", true); sw(e, "rule.reroll", true); sw(e, "trip.never", true); sw(e, "rule.maxcoins", true, 123456); sw(e, "fx.special", true); sw(e, "fx.nega", true); sw(e, "fx.drunk", true); settle(e);
        CHECK(val("gain") == 5 && val("speed") == 3 && val("femmeSpeed") == 0.5 && val("req") == 0 && val("sealed") == 0, "%s", line(0).c_str());
        CHECK(val("soulCost") == 0 && val("reroll") == 0 && val("trip") == 0 && val("maxcoins") == 123456 && val("fx") == 0 && val("nega") == 0, "%s", line(0).c_str());
        e.panic(); settle(e); errors(e);
        CHECK(val("gain") == 1 && val("speed") == 1 && val("femmeSpeed") == 1 && val("req") == 10 && val("soulCost") == 50 && val("reroll") == 20 && val("trip") == 0.25 && val("maxcoins") == 99999 && val("fx") == 1 && val("nega") == 1, "panic: %s", line(0).c_str());

        sw(e, "turn.freeze", true); double t0 = val("turn"); pump(e, 1200); CHECK(val("turn") <= t0 + 1, "turn"); sw(e, "turn.freeze", false);
        act(e, "drinks.unlock"); act(e, "tricks.rankup"); act(e, "soul.all"); act(e, "key.all"); act(e, "save.sync"); act(e, "save.now"); settle(e);
        CHECK(val("unlocked") == 79 && val("ranked") == 8 && val("souls") == 20 && val("keys") == 4 && val("saved") == 1, "%s", line(0).c_str());
        CHECK(val("saveCoins") > 4000, "sync");
        act(e, "snap.save"); act(e, "xp.set", 1); act(e, "snap.load"); settle(e); CHECK(val("xp") == 1234, "snapshot %g", val("xp"));
        CHECK(line(1).find("BAD") == std::string::npos, "chiamata fuori dal game thread");
        puts("   seconda parte del catalogo");
        CHECK(e.features().size() >= 320, "%d", int(e.features().size()));
        { std::set<std::string> ids; for (auto& f : e.features()) CHECK(ids.insert(f.id).second, "doppione %s", f.id.c_str()); }
        sw(e, "fun.femme", true, 2); settle(e); settle(e); CHECK(val("scaleF") == 2, "%g", val("scaleF")); e.setToggle(e.find("fun.femme"), true, 0.5); pump(e, 600); CHECK(val("scaleF") == 0.5, "%g", val("scaleF"));
        sw(e, "fun.femme", false); settle(e); CHECK(val("scaleF") == 1, "restore %g", val("scaleF"));
        sw(e, "fun.pancake", true); settle(e); CHECK(val("scaleF") == 1.7, "%g", val("scaleF")); sw(e, "fun.pancake", false); settle(e); CHECK(val("scaleF") == 1, "restore");
        sw(e, "fun.spinfemme", true, 90); double r0 = val("rotF"); pump(e, 700); CHECK(val("rotF") != r0, "spin"); sw(e, "fun.spinfemme", false); settle(e); CHECK(val("rotF") == 0, "restore %g", val("rotF"));
        sw(e, "fun.ghostfemme", true); settle(e); CHECK(val("hidF") == 1, "hide"); sw(e, "fun.ghostfemme", false); settle(e); CHECK(val("hidF") == 0, "show");
        sw(e, "tint.red", true, 30); settle(e); CHECK(val("fade") == 0.3, "%g", val("fade")); sw(e, "tint.red", false); settle(e); CHECK(val("fade") == 0, "restore");
        sw(e, "move.gravity", true, 0.2); sw(e, "move.fly", true); settle(e); CHECK(val("gravity") == 0.2 && val("flying") == 1, "%s", line(0).c_str());
        sw(e, "move.gravity", false); sw(e, "move.fly", false); settle(e); CHECK(val("gravity") == 1 && val("flying") == 0, "restore");
        act(e, "tp.save"); act(e, "tp.load"); act(e, "move.rocket"); CHECK(line(1).find("BAD") == std::string::npos, "vettori");
        act(e, "deck.strong"); act(e, "deck.byid", 5); act(e, "tricks.addmany", 7); act(e, "deck.hand"); settle(e); CHECK(val("added") == 4 && val("tricksAdded") == 7 && val("handed") == 1, "%s", line(0).c_str());
        e.trigger(e.find("deck.byid"), 88888); e.step(); CHECK(errors(e, false) == 1, "ID inesistente");
        sw(e, "drink.exact", true, 7); settle(e); CHECK(val("drink3") == 7, "%g", val("drink3")); sw(e, "drink.exact", false); settle(e); CHECK(val("drink3") == 4, "restore");
        sw(e, "tricks.rare", true); settle(e); CHECK(val("rate0") == 1, "rate"); sw(e, "tricks.rare", false); settle(e); CHECK(val("rate0") == 10, "restore");
        sw(e, "player.god", true); sw(e, "combo.god", true); settle(e); CHECK(e.isOn(e.find("coins.lock")), "combo accende");
        sw(e, "combo.god", false); pump(e, 60); CHECK(!e.isOn(e.find("coins.lock")) && e.isOn(e.find("player.god")), "combo spegne solo il suo"); sw(e, "player.god", false);
        sw(e, "time.stop", true); settle(e); CHECK(val("speed") == 0, "%g", val("speed")); sw(e, "time.stop", false); settle(e); CHECK(val("speed") == 1, "restore");
        // i blocchi rapidi devono reggere anche con molti effetti lenti accesi
        sw(e, "combo.party", true); sw(e, "fun.spinglass", true, 90); sw(e, "player.god", true); zero = 0;
        for (int i = 0; i < 15; i++) { pump(e, 100); zero += val("player") <= 2; } CHECK(zero >= 14, "god con effetti lenti %d/15", zero);
        CHECK(val("bursts") > 0, "spumante"); e.panic(); settle(e); pump(e, 200); errors(e); CHECK(val("scaleF") == 1 && val("fade") == 0, "panic: %s", line(0).c_str());
        for (auto& f : e.features()) CHECK(!e.isOn(e.find(f.id)), "ancora acceso %s", f.id.c_str());
        // copia dei salvataggi, da una cartella di prova
        fs::path local = fs::path(dataDir()).parent_path(), game = local / "PUKEY_GODDESS_E2E", saves = game / "Saved" / "SaveGames";
        fs::create_directories(saves); std::ofstream(saves / "Slot.sav") << "prova";
        auto copies = [&] { int n = 0; std::error_code ec; for (auto& d : fs::recursive_directory_iterator(fs::path(dataDir()) / "backup", ec)) n += d.path().filename() == "Slot.sav"; return n; };
        int before = copies(); act(e, "save.backup"); CHECK(copies() == before + 1, "backup");
        fs::remove_all(game);
        }
        if (part != "core") { puts("   tutte le funzioni, una per una"); sweep(e); }
        CHECK(line(1).find("BAD") == std::string::npos, "chiamata fuori dal game thread");
        // l'uscita dal menu deve ripristinare
        sw(e, "world.speed", true, 4); e.shutdown(); Sleep(200); CHECK(val("speed") == 1, "exit restore");
        CHECK(WaitForSingleObject(g.pi.hProcess, 0) == WAIT_TIMEOUT, "il gioco e' vivo");
    }
    if (part != "sweep") {
        puts("== 2. stessa versione: profilo dalla cache");
        Fake g(L"24", 1000); Engine e; e.italian = false;
        CHECK(ready(e) && e.game.profile().source == Profile::Source::Cache, "cache");
        errors(e, false);
        puts("== 3. il gioco si chiude e riapre aggiornato (offset +64, SaveGame.Coins sparito) a menu aperto");
        TerminateProcess(g.pi.hProcess, 0); pump(e, 400);
        CHECK(e.game.status == Game::Status::NoGame, "detach");
        Fake h(L"64 renamed", 1001);
        CHECK(ready(e) && e.game.profile().source == Profile::Source::Reflection, "re-resolve");
        CHECK(e.game.off("PlayerProgressSubsystem.CurrentCoins") == 0x238 + 64, "coins");
        CHECK(e.game.missing().size() == 1 && e.game.missing()[0] == "SaveGame.Coins", "missing");
        errors(e, false);
        act(e, "coins.set", 777); settle(e); CHECK(val("coins") > 700, "coins %g", val("coins"));
        int off = 0; for (auto& f : e.snapshot().f) off += !f.available;
        CHECK(off == 1, "solo save.sync deve spegnersi: %d", off);
        e.trigger(e.find("save.sync"), 0); e.step(); CHECK(errors(e, false) == 1 && val("saveCoins") == 0, "bloccata senza scrivere");
    }
    printf("\n%d ok, %d fail\n", g_ok, g_fail);
    return g_fail != 0;
}
