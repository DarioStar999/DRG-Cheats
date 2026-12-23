#pragma once
// Scorciatoie comuni ai due file del catalogo.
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

namespace {  // copia per file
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

const char* const kSnap[] = {PP "CurrentCoins", PP "CurrentAlcoholMax", PP "PersistentAlcoholMaxBonus", PP "CurrentLP",
                             PP "CurrentMaxLP", PP "CurrentPlayerLevel", PP "CurrentTotalXP", PP "BaseHandLimit",
                             PP "InitialActiveTrickCount", PP "CurrentRound", PP "ClearedRound",
                             PP "CurrentGameLevel", PP "CurrentLevelWinCount"};

inline std::string narrowPath(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    s.resize(n - 1);
    return s;
}

// slot 1 = snapshot.ini, gli altri snapshot2.ini, snapshot3.ini...
inline void snapSave(E e, int slot) {
    u64 p = prog(e);
    std::ofstream o(narrowPath(dataDir() + L"\\snapshot" + (slot > 1 ? std::to_wstring(slot) : L"") + L".ini"), std::ios::trunc);
    for (auto* f : kSnap) o << f << "=" << e.game.geti(p, f) << "\n";
    if (!o) throw MemError("cannot write snapshot.ini");
}
inline void snapLoad(E e, int slot) {
    u64 p = prog(e);
    std::ifstream i(narrowPath(dataDir() + L"\\snapshot" + (slot > 1 ? std::to_wstring(slot) : L"") + L".ini"));
    std::map<std::string, int> kv;
    for (std::string l; std::getline(i, l);)
        if (size_t q = l.find('='); q != std::string::npos) kv[l.substr(0, q)] = atoi(l.c_str() + q + 1);
    for (auto* f : kSnap) e.need(kv.count(f), "nessuno snapshot salvato", "no snapshot stored");
    for (auto* f : kSnap) e.game.seti(p, f, kv[f]);
}
}  // namespace
