// dgr-cli: le stesse funzioni della GUI da riga di comando (sostituisce main.py).
#include <cstdio>
#include <cstring>

#include "game/features.h"

static const char* kindName(Kind k) {
    switch (k) {
        case Kind::Action: return "action";
        case Kind::Value: return "value ";
        case Kind::Toggle: return "toggle";
        default: return "toggle+n";
    }
}

static int usage() {
    puts("usage: dgr-cli [status | list | offsets | resolve | run <id> [n] | hold <id> [n] [seconds]]\n"
         "  run    action/value feature, e.g.  dgr-cli run coins.set 5000\n"
         "  hold   keeps a toggle on until Ctrl+C (or for the given seconds), then restores");
    return 1;
}

static volatile bool g_stop = false;
static BOOL WINAPI onCtrl(DWORD) { g_stop = true; Sleep(1500); return TRUE; }

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    std::string cmd = argc > 1 ? argv[1] : "status";
    Engine e;
    e.italian = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ITALIAN;
    if (cmd == "list") {
        for (auto& f : e.features())
            printf("%-20s %-9s %s - %s\n", f.id.c_str(), kindName(f.kind), e.italian ? f.it : f.en, e.italian ? f.itD : f.enD);
        printf("%d\n", int(e.features().size()));
        return 0;
    }
    if (cmd != "status" && cmd != "offsets" && cmd != "resolve" && cmd != "run" && cmd != "hold") return usage();

    u64 seen = 0;
    bool failed = false;
    auto flush = [&] {
        u64 n;
        auto l = e.logs(&n);
        size_t fresh = std::min<size_t>(size_t(n - seen), l.size());
        for (size_t i = l.size() - fresh; i < l.size(); i++) {
            printf("%s %s\n", l[i].error ? "[!]" : "[.]", l[i].text.c_str());
            failed |= l[i].error;
        }
        seen = n;
        fflush(stdout);
    };
    if (cmd == "resolve") e.resolveAgain();
    ULONGLONG end = GetTickCount64() + 15000;
    do { e.step(); flush(); Sleep(10); } while (e.game.status != Game::Status::Ready && GetTickCount64() < end);
    if (e.game.status != Game::Status::Ready) {
        printf("[!] not connected: %s\n", e.game.detail.empty() ? "game not running" : e.game.detail.c_str());
        if (cmd == "resolve" || cmd == "offsets") printf("%s", e.game.diag.c_str());
        return 2;
    }
    failed = false;
    if (cmd == "run" || cmd == "hold") {
        if (argc < 3) return usage();
        int i = e.find(argv[2]);
        if (i < 0) { printf("[!] unknown feature: %s\n", argv[2]); return 1; }
        const Feature& f = e.features()[i];
        double v = argc > 3 ? atof(argv[3]) : f.def;
        bool toggle = f.kind == Kind::Toggle || f.kind == Kind::ToggleValue;
        if (toggle != (cmd == "hold")) return usage();
        if (!toggle) {
            e.trigger(i, v);
            e.step();
        } else {
            SetConsoleCtrlHandler(onCtrl, TRUE);
            e.setToggle(i, true, v);
            ULONGLONG stop = argc > 4 ? GetTickCount64() + ULONGLONG(atof(argv[4]) * 1000) : ~0ull;
            while (!g_stop && GetTickCount64() < stop) { e.step(); flush(); Sleep(10); }
            e.setToggle(i, false, v);
            e.step();
        }
        flush();
    }
    Sleep(210);
    e.step();
    Snapshot s = e.snapshot();
    if (cmd == "resolve") printf("%s", e.game.diag.c_str());
    if (cmd == "offsets") {
        const Profile& p = e.game.profile();
        printf("profile %s\nGUObjectArray 0x%X  FNamePool 0x%X  ProcessEvent #0x%X\n", p.key.c_str(), p.gobjects, p.nameBlocks, p.processEvent);
        for (auto& [k, v] : p.vtables) printf("vt %-28s 0x%X\n", k.c_str(), v);
        for (auto& [k, v] : p.fields) printf("   %-52s 0x%X\n", k.c_str(), v);
        for (auto& m : e.game.missing()) printf("missing %s\n", m.c_str());
        return 0;
    }
    int ready = 0;
    for (auto& f : s.f) ready += f.available;
    printf("build %s  pid %u  fields %d  functions %d  features %d/%d\n", s.build.c_str(), s.pid, int(s.fields), int(s.functions), ready, int(s.f.size()));
    for (auto [n, d] : {std::pair<const char*, DrinkerView*>{"Femme", &s.femme}, {"Player", &s.player}})
        if (d->present) printf("%-7s %d/%d  tp %d%s\n", n, d->cur, d->max, d->tp, d->busted ? "  BUSTED" : "");
    if (s.hasProgress) printf("coins %d  lp %d/%d  level %d  xp %d  alcoholMax %d  round %d\n", s.coins, s.lp, s.maxLp, s.level, s.xp, s.alcoholMax, s.round);
    return failed ? 3 : 0;
}
