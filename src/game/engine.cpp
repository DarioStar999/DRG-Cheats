#include <algorithm>
#include <cmath>
#include <cstring>

#include "features.h"

// I livelli bassi parlano inglese: qui i loro messaggi diventano leggibili in italiano.
static std::string tr(std::string s) {
    static const std::pair<const char*, const char*> kWords[] = {
        {"game closed", "gioco chiuso"},
        {"offset: cached profile", "offset: profilo in cache"},
        {"offset: new version, reading them from the game...", "offset: versione nuova, li leggo dal gioco..."},
        {"offset: built-in table (reflection failed", "offset: tabella interna (reflection non riuscita"},
        {" resolved, ", " trovati, "}, {" changed, ", " cambiati, "}, {" missing", " mancanti"},
        {"game functions indexed", "funzioni di gioco trovate"},
        {"not available in this version", "non disponibile in questa versione"},
        {"() not available", "() non disponibile"},
        {"load a save first", "carica prima un salvataggio"},
        {"object no longer exists", "l'oggetto non esiste più"}, {"object was replaced", "l'oggetto è stato sostituito"},
        {"read failed", "lettura non riuscita"}, {"write failed", "scrittura non riuscita"},
        {"game window not found", "finestra del gioco non trovata"},
        {"game thread busy, try again", "gioco occupato, riprova"},
        {"previous call still running", "la chiamata precedente è ancora in corso"},
        {"call started but did not finish", "chiamata avviata ma non conclusa"},
        {"the game is busy, try again", "il gioco è occupato, riprova"},
        {"ProcessEvent self-test failed: game functions disabled", "verifica di ProcessEvent fallita: funzioni di gioco disattivate"},
        {"cannot write snapshot.ini", "impossibile scrivere snapshot.ini"}, {"invalid maximum", "massimo non valido"},
        {"parameter", "parametro"},
    };
    for (auto& [en, it] : kWords)
        if (size_t p = s.find(en); p != std::string::npos) s.replace(p, strlen(en), it);
    return s;
}

Engine::Engine() : game([this](const std::string& s, bool e) { say(tr(s), s, e); }) {
    build();
    st_.resize(list_.size());
    snap_.f.resize(list_.size());
    // un setter puo' aspettare il game thread per secondi: i freeze non devono fermarsi
    game.thread().onWait = [this] { if (!inTicks_) ticks(); };
}

Engine::~Engine() { shutdown(); }

int Engine::find(const std::string& id) const {
    for (size_t i = 0; i < list_.size(); i++) if (list_[i].id == id) return int(i);
    return -1;
}

void Engine::push(std::function<void()> fn) {
    std::lock_guard<std::mutex> l(qm_);
    if (queue_.size() < 256) queue_.push_back(std::move(fn));
}

void Engine::say(const std::string& it, const std::string& en, bool err) {
    std::lock_guard<std::mutex> l(lm_);
    log_.push_back({italian ? it : en, err});
    logSerial_++;
    while (log_.size() > 200) log_.pop_front();
}

std::deque<LogLine> Engine::logs(u64* serial) {
    std::lock_guard<std::mutex> l(lm_);
    if (serial) *serial = logSerial_;
    return log_;
}

Snapshot Engine::snapshot() {
    std::lock_guard<std::mutex> l(sm_);
    return snap_;
}

void Engine::trigger(int i, double v) {
    push([this, i, v] {
        const Feature& f = list_[i];
        if (game.status != Game::Status::Ready) return say("Gioco non collegato", "Game not connected", true);
        if (!available(f)) return say(std::string(f.it) + ": non disponibile in questa versione",
                                      std::string(f.en) + ": not available in this version", true);
        current_ = i;
        try {
            f.run(*this, std::clamp(v, f.min, std::max(f.min, f.max)));
            say(std::string(f.it) + ": fatto", std::string(f.en) + ": done");
        } catch (const std::exception& e) {
            say(std::string(f.it) + ": " + tr(e.what()), std::string(f.en) + ": " + e.what(), true);
        }
        current_ = -1;
    });
}

void Engine::setToggle(int i, bool on, double v) {
    push([this, i, on, v] {
        const Feature& f = list_[i];
        State& s = st_[i];
        s.value = std::clamp(v, f.min, std::max(f.min, f.max));
        if (on == s.on) return;
        if (!on) {
            turnOff(i);
            return say(std::string(f.it) + ": spento", std::string(f.en) + ": off");
        }
        if (game.status != Game::Status::Ready) return say("Gioco non collegato", "Game not connected", true);
        if (!available(f)) return say(std::string(f.it) + ": non disponibile in questa versione",
                                      std::string(f.en) + ": not available in this version", true);
        current_ = i;
        try {
            if (f.run) f.run(*this, s.value);
            s.on = true;
            say(std::string(f.it) + ": attivo", std::string(f.en) + ": on");
        } catch (const std::exception& e) {
            say(std::string(f.it) + ": " + tr(e.what()), std::string(f.en) + ": " + e.what(), true);
        }
        current_ = -1;
    });
}

void Engine::turnOff(int i) {
    State& s = st_[i];
    s.on = false;
    const Process& p = game.proc();
    for (auto& [addr, o] : s.orig) {
        // ripristina solo se l'oggetto e' ancora quello di partenza
        u64 vt = 0;
        if (!p.h || !p.tryGet(o.first, vt) || vt != o.second.vt) continue;
        try { p.write(addr, &o.second.bytes, o.second.size); } catch (const MemError&) {}
    }
    s.orig.clear();
    if (list_[i].stop && game.status == Game::Status::Ready) {
        int saved = current_;
        current_ = i;  // memo() e hold() devono riferirsi a questo interruttore
        try {
            list_[i].stop(*this);
        } catch (const std::exception& e) {
            say(std::string(list_[i].it) + ": ripristino non riuscito (" + tr(e.what()) + ")",
                std::string(list_[i].en) + ": could not restore (" + e.what() + ")", true);
        }
        current_ = saved;
    }
    s.memo.clear();
    s.lastErr.clear();
}

void Engine::panic() {
    push([this] {
        for (size_t i = 0; i < st_.size(); i++) if (st_[i].on) turnOff(int(i));
        say("Tutto spento, valori originali ripristinati", "Everything off, original values restored");
    });
}

void Engine::resolveAgain() {
    push([this] {
        for (size_t i = 0; i < st_.size(); i++) if (st_[i].on) turnOff(int(i));
        game.forceResolve();
    });
}

void Engine::hold(u64 obj, const std::string& field, double v) {
    game.check(obj);
    State& s = st_[current_];
    u64 a = obj + game.off(field);
    char t = game.fieldType(field);
    u32 size = t == 'b' || t == 'y' ? 1 : 4;
    u64 vt = game.proc().get<u64>(obj);
    auto it = s.orig.find(a);
    if (it == s.orig.end() || it->second.second.vt != vt) {
        Orig o{vt, size, 0};
        game.proc().read(a, &o.bytes, size);
        // se un altro interruttore tiene gia' questo campo, l'originale e' il suo
        for (auto& other : st_) {
            auto x = other.orig.find(a);
            if (&other != &s && x != other.orig.end() && x->second.second.vt == vt) o = x->second.second;
        }
        s.orig[a] = {obj, o};
    }
    if (game.getNum(obj, field) != v) game.setNum(obj, field, v);
}

bool Engine::held(u64 obj, const std::string& field) {
    return st_[current_].orig.count(obj + game.off(field)) != 0;
}

double Engine::original(u64 obj, const std::string& field) {
    auto it = st_[current_].orig.find(obj + game.off(field));
    if (it == st_[current_].orig.end() || it->second.second.vt != game.proc().get<u64>(obj))
        return game.getNum(obj, field);
    u64 b = it->second.second.bytes;
    char t = game.fieldType(field);
    if (t == 'f') { float f; memcpy(&f, &b, 4); return f; }
    return t == 'b' || t == 'y' ? double(u8(b)) : double(i32(u32(b)));
}

double& Engine::memo(u64 obj, double init) { return st_[current_].memo.emplace(obj, init).first->second; }

void Engine::need(u64 o, const char* it, const char* en) const {
    if (!o) throw MemError(italian ? it : en);
}

// SetCurrentAlcohol aggiorna anche UI e bust; se non si puo' chiamare si scrivono i campi.
void Engine::setAlcohol(u64 comp, int v, bool clamp) {
    static const std::vector<u8> pro = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x81,
                                        0x24, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xD9};
    int mx = game.geti(comp, "DrinkerStatusComponent.AlcoholMax");
    v = std::max(0, v);
    if (clamp && mx > 0) v = std::min(v, mx);
    try {
        if (game.callKnown(0x4DAB3A0, pro, {comp, u64(v), 1})) return;
        if (game.canCall("DrinkerStatusComponent.SetCurrentAlcohol")) {
            game.call(comp, "DrinkerStatusComponent.SetCurrentAlcohol", {Arg::i("Value", v), Arg::b("bShowChange", true)});
            return;
        }
    } catch (const MemError& e) {
        say(std::string("scrittura diretta: ") + tr(e.what()), std::string("direct write: ") + e.what());
    }
    float pct = mx > 0 ? std::min(1.f, float(v) / mx) : 0.f;
    game.seti(comp, "DrinkerStatusComponent.AlcoholPrevious", game.geti(comp, "DrinkerStatusComponent.AlcoholCurrent"));
    game.seti(comp, "DrinkerStatusComponent.AlcoholCurrent", v);
    game.set<float>(comp, "DrinkerStatusComponent.AlcoholCurrentPercent", pct);
    game.set<u8>(comp, "DrinkerStatusComponent.AlcoholState", pct > 0.6f ? 2 : pct > 0.2f ? 1 : 0);
}

void Engine::setCoins(int v) {
    static const std::vector<u8> pro = {0x48, 0x89, 0x5C, 0x24, 0x20, 0x56, 0x57,
                                        0x41, 0x56, 0x48, 0x83, 0xEC, 0x20};
    u64 p = game.progress();
    need(p, "carica prima un salvataggio", "load a save first");
    v = std::max(0, v);
    try {
        if (game.callKnown(0x4E12890, pro, {p, u64(v), 1})) return;
        if (game.canCall("PlayerProgressSubsystem.SetCoin")) {
            game.call(p, "PlayerProgressSubsystem.SetCoin", {Arg::i("NewCoin", v)});
            return;
        }
    } catch (const MemError& e) {
        say(std::string("scrittura diretta: ") + tr(e.what()), std::string("direct write: ") + e.what());
    }
    game.seti(p, "PlayerProgressSubsystem.CurrentCoins", v);
}

bool Engine::available(const Feature& f) {
    for (auto& n : f.needs)
        if (n.size() > 2 && n.compare(n.size() - 2, 2, "()") == 0) {
            if (!game.canCall(n.substr(0, n.size() - 2))) return false;
        } else if (n.find('.') == std::string::npos) {
            if (!game.profile().vtables.count(n)) return false;
        } else if (!game.hasField(n)) {
            return false;
        }
    return true;
}

void Engine::ticks(bool slow) {
    ULONGLONG now = GetTickCount64();
    if (now < (slow ? nextSlow_ : nextTick_) || game.status != Game::Status::Ready) return;
    if (!slow) inTicks_ = true;  // durante un tick lento quelli rapidi continuano (onWait)
    int saved = current_;
    for (size_t i = 0; i < list_.size(); i++) {
        State& s = st_[i];
        if (!s.on || !list_[i].tick || list_[i].slow != slow) continue;
        current_ = int(i);
        try {
            list_[i].tick(*this, s.value);
            s.lastErr.clear();
        } catch (const std::exception& e) {
            // durante un caricamento e' normale: un solo messaggio, poi si riprova
            if (s.lastErr != e.what())
                say(std::string(list_[i].it) + ": in attesa (" + tr(e.what()) + ")",
                    std::string(list_[i].en) + ": waiting (" + e.what() + ")");
            s.lastErr = e.what();
        }
    }
    current_ = saved;
    if (!slow) inTicks_ = false;
    (slow ? nextSlow_ : nextTick_) = GetTickCount64() + (slow ? 200 : 100);
}

void Engine::step() {
    bool was = game.proc().h != nullptr;
    game.update();
    if (was && !game.proc().h)  // gioco chiuso: gli interruttori non hanno piu' senso
        for (auto& s : st_) s = State{};
    for (;;) {
        std::function<void()> fn;
        {
            std::lock_guard<std::mutex> l(qm_);
            if (queue_.empty()) break;
            fn = std::move(queue_.front());
            queue_.pop_front();
        }
        fn();
        nextPub_ = 0;
    }
    ticks();
    ticks(true);
    if (GetTickCount64() >= nextPub_) publish();
}

void Engine::publish() {
    nextPub_ = GetTickCount64() + 200;
    Snapshot s;
    s.status = game.status;
    s.detail = game.detail;
    s.build = game.proc().fileVersion;
    s.pid = game.proc().pid;
    s.f.resize(list_.size());
    if (s.status == Game::Status::Ready) {
        const Profile& pr = game.profile();
        s.source = pr.source;
        s.key = pr.key;
        s.fields = pr.fields.size();
        s.functions = game.functionCount();
        s.missing = game.missing().size();
        s.calls = pr.processEvent != 0 && s.functions;
        auto safe = [](auto fn) { try { fn(); } catch (const std::exception&) {} };
        auto drinker = [&](u64 c, DrinkerView& v) {
            if (!c) return;
            v.cur = game.geti(c, "DrinkerStatusComponent.AlcoholCurrent");
            v.max = game.geti(c, "DrinkerStatusComponent.AlcoholMax");
            v.tp = game.geti(c, "DrinkerStatusComponent.TotalTP");
            v.busted = game.get<u8>(c, "DrinkerStatusComponent.bBusted") != 0;
            v.present = true;
        };
        safe([&] { drinker(game.femme(), s.femme); });
        safe([&] { drinker(game.player(), s.player); });
        safe([&] {
            u64 p = game.progress();
            if (!p) return;
            auto g = [&](const char* f) { return game.geti(p, std::string("PlayerProgressSubsystem.") + f); };
            s.coins = g("CurrentCoins"); s.lp = g("CurrentLP"); s.maxLp = g("CurrentMaxLP");
            s.level = g("CurrentPlayerLevel"); s.xp = g("CurrentTotalXP");
            s.alcoholMax = g("CurrentAlcoholMax"); s.round = g("CurrentRound");
            s.hasProgress = true;
        });
        safe([&] {
            u64 m = game.match();
            if (!m) return;
            s.inMatch = s.femme.present && s.player.present;
            s.turn = game.geti(m, "MainGameSubsystem.CurrentTurn");
            s.gauge = game.geti(m, "MainGameSubsystem.FamRuleGauge");
            if (u64 r = game.rule()) s.gaugeMax = game.geti(r, "MainGameRuleDataAsset.FamRuleGaugeMax");
        });
        for (u64 o : game.live("Glass")) safe([&] {
            u64 d = game.get<u64>(o, "Glass.DrinkData");
            if (!plausiblePtr(d)) return;
            s.glasses.push_back({game.geti(d, "DrinkDataAsset.Alcohol"), game.geti(d, "DrinkDataAsset.TP"),
                                 game.geti(d, "DrinkDataAsset.DrinkID"), game.get<u8>(o, "Glass.bIsKnownToPlayer") != 0});
        });
        for (size_t i = 0; i < list_.size(); i++) {
            s.f[i].available = available(list_[i]);
            s.f[i].on = st_[i].on;
            if (s.f[i].available && list_[i].read) safe([&] {
                s.f[i].value = list_[i].read(*this);
                s.f[i].hasValue = true;
            });
        }
    }
    std::lock_guard<std::mutex> l(sm_);
    snap_ = std::move(s);
}

void Engine::start() {
    if (run_.exchange(true)) return;
    th_ = std::thread([this] {
        while (run_) {
            try {
                step();
            } catch (const std::exception& e) {
                say(tr(e.what()), e.what(), true);
                Sleep(500);
            }
            Sleep(10);
        }
    });
}

void Engine::shutdown() {
    if (run_.exchange(false) && th_.joinable()) th_.join();
    for (size_t i = 0; i < st_.size(); i++) if (st_[i].on) turnOff(int(i));  // nulla resta modificato
    game.detach();
}
