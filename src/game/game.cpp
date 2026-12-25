#include "game.h"

#include <algorithm>
#include <cstring>

static const std::vector<u64> kNone;

void Game::detach() {
    gt_.close();
    refl_.reset();
    proc_.close();
    prof_ = Profile{};
    slots_.clear();
    live_.clear();
    vtOf_.clear();
    vtToClass_.clear();
    missing_.clear();
    callsBroken_ = callsTested_ = false;
}

void Game::forceResolve() {
    force_ = true;
    nextTry_ = 0;
    if (proc_.h) status = Status::Resolving;
}

void Game::attach(u32 pid) {
    detach();
    proc_.open(pid);
    log("PID " + std::to_string(pid) + "  -  build " + proc_.fileVersion);
    status = Status::Resolving;
}

// Sceglie il profilo: cache per questa impronta -> build nota -> reflection.
bool Game::prepare() {
    std::string key = Profile::keyFor(proc_);
    prof_ = Profile{};
    refl_ = std::make_unique<Reflection>(proc_, prof_);

    if (!force_ && Profile::load(key, prof_)) {
        if (refl_->validate()) {
            log("offset: cached profile " + key);
        } else {
            prof_ = Profile{};
            refl_ = std::make_unique<Reflection>(proc_, prof_);
        }
    }
    if (!prof_.usable()) {
        log("offset: new version, reading them from the game...");
        ResolveReport r = refl_->resolve([this](const std::string& s) { log(s); });
        diag = r.diag;
        if (r.ok) {
            missing_ = r.missing;
            // LastRenderTime non e' riflesso: vale solo sulla build nota
            if (Profile::isBuiltinBuild(proc_))
                prof_.fields["!Actor.LastRenderTime"] = 0x198;
            prof_.save();
            log("offset: " + std::to_string(prof_.fields.size()) + " resolved, " + std::to_string(r.changed) +
                " changed, " + std::to_string(r.missing.size()) + " missing");
        } else if (Profile::isBuiltinBuild(proc_)) {
            // non salvato in cache: al prossimo avvio si riprova
            prof_ = Profile::builtin();
            prof_.key = key;
            if (!refl_->validate()) { detail = "GUObjectArray"; prof_ = Profile{}; return false; }
            log("offset: built-in table (reflection failed: " + r.error + ")", true);
        } else {
            detail = r.error;
            prof_ = Profile{};
            return false;
        }
    }
    force_ = false;
    missing_.clear();
    for (auto& f : schemaFields())
        if (f.name[0] != '!' && !prof_.fields.count(f.name)) missing_.push_back(f.name);
    refl_->indexFunctions();
    log(std::to_string(refl_->functionCount()) + " game functions indexed");

    classNames_.assign(1, "");
    vtToClass_.clear();
    for (auto& [n, rva] : prof_.vtables) {
        vtToClass_[proc_.base + rva] = u32(classNames_.size());
        classNames_.push_back(n);
    }
    slots_.clear();
    nextScan_ = nextFull_ = 0;
    return true;
}

void Game::update() {
    ULONGLONG now = GetTickCount64();
    if (proc_.h && !proc_.alive()) {
        log("game closed");
        detach();
        status = Status::NoGame;
    }
    if (!proc_.h) {
        if (now < nextTry_) return;
        nextTry_ = now + 1000;
        u32 pid = Process::findPid();
        if (!pid) { status = Status::NoGame; return; }
        try {
            attach(pid);
        } catch (const MemError& e) {
            detail = e.what();
            status = Status::Denied;
            return;
        }
        nextTry_ = 0;
    }
    if (status != Status::Ready) {
        if (now < nextTry_) return;
        bool ok = false;
        try {
            ok = prepare();
        } catch (const std::exception& e) {
            detail = e.what();
        }
        if (!ok) {
            // all'avvio le classi non sono ancora caricate: si riprova, senza mai scrivere
            status = Status::Unsupported;
            nextTry_ = GetTickCount64() + 4000;
            return;
        }
        status = Status::Ready;
        detail.clear();
    }
    if (now >= nextScan_) {
        scan();
        nextScan_ = GetTickCount64() + 700;
    }
}

// Scansione incrementale: rilegge solo gli oggetti il cui FUObjectItem e' cambiato.
void Game::scan() {
    Reflection::ArrayInfo a;
    if (!refl_ || !refl_->readArray(a)) return;
    ULONGLONG now = GetTickCount64();
    if (now >= nextFull_) {
        slots_.clear();
        nextFull_ = now + 30000;
    }
    slots_.resize(a.num);
    live_.clear();
    vtOf_.clear();
    const u32 isz = prof_.itemSize, cmp = std::min<u32>(isz, 0x20);
    std::vector<u8> raw;
    for (u32 c = 0; c < a.count && c * 65536 < a.num; c++) {
        u64 chunk = 0;
        if (!proc_.tryGet(a.chunks + c * 8, chunk) || !chunk) continue;
        u32 n = std::min<u32>(65536, a.num - c * 65536);
        raw.resize(size_t(n) * isz);
        if (!proc_.tryRead(chunk, raw.data(), raw.size())) continue;
        for (u32 i = 0; i < n; i++) {
            const u8* it = raw.data() + size_t(i) * isz;
            Slot& s = slots_[size_t(c) * 65536 + i];
            u64 o;
            memcpy(&o, it + prof_.itemObj, 8);
            bool same = !memcmp(s.item, it, cmp);
            if (same && !s.cls) continue;
            if (!same) { memcpy(s.item, it, cmp); s.cls = 0; }
            u64 head[2];
            if (!plausiblePtr(o) || !proc_.tryRead(o, head, sizeof head)) { s.cls = 0; continue; }
            auto k = vtToClass_.find(head[0]);
            // RF_ClassDefaultObject | RF_ArchetypeObject: modelli, non istanze
            bool wanted = k != vtToClass_.end() && !(u32(head[1]) & 0x30);
            s.cls = wanted ? k->second : 0;
            if (!wanted) continue;
            live_[classNames_[s.cls]].push_back(o);
            vtOf_[o] = head[0];
        }
    }
}

const std::vector<u64>& Game::live(const std::string& cls) const {
    auto it = live_.find(cls);
    return it == live_.end() ? kNone : it->second;
}

bool Game::isAsset(u64 o) {
    if (!refl_ || !prof_.nameBlocks) return true;
    u64 out = 0, cls = 0, nm = 0;
    if (!proc_.tryGet(o + 0x20, out) || !plausiblePtr(out) || !proc_.tryGet(out + 0x10, cls) ||
        !proc_.tryGet(cls + 0x18, nm) || !nameEq(refl_->name(nm), "Package"))
        return false;
    u64 pk = 0;
    return proc_.tryGet(out + 0x18, pk) && !nameStarts(refl_->name(pk), "/Engine/Transient");
}

void Game::check(u64 o) const {
    u64 vt = 0;
    if (!plausiblePtr(o) || !proc_.tryGet(o, vt) || !proc_.inModule(vt)) throw MemError("object no longer exists");
    auto it = vtOf_.find(o);
    if (it != vtOf_.end() && it->second != vt) throw MemError("object was replaced");
}

u64 Game::progress() {
    for (u64 o : live("PlayerProgressSubsystem")) {
        u64 s = 0;
        if (proc_.tryGet(o + off("PlayerProgressSubsystem.SaveData"), s) && plausiblePtr(s)) return o;
    }
    return 0;
}

u64 Game::save() {
    u64 p = progress();
    return p ? get<u64>(p, "PlayerProgressSubsystem.SaveData") : 0;
}

u64 Game::match() {
    for (u64 o : live("MainGameSubsystem"))
        if (plausiblePtr(get<u64>(o, "MainGameSubsystem.Player"))) return o;
    return one("MainGameSubsystem");
}

u64 Game::rule() {
    for (auto& [o, f] : {std::pair<u64, const char*>{match(), "MainGameSubsystem.MainGameRule"},
                         {progress(), "PlayerProgressSubsystem.MainGameRule"}}) {
        u64 r = o && hasField(f) ? get<u64>(o, f) : 0;
        if (plausiblePtr(r)) return r;
    }
    return one("MainGameRuleDataAsset");
}

// Prima strada: i puntatori del MainGameSubsystem. Seconda: scansione dei componenti con le
// regole di 02-UBRIACHEZZA.md (attore in un mondo caricato, renderizzato per ultimo).
static u64 findDrinker(Game& g, const char* cls, const char* ref) {
    auto vt = g.profile().vtables.find(cls);
    if (vt == g.profile().vtables.end()) return 0;
    const Process& p = g.proc();
    const u64 want = p.base + vt->second;
    u64 actor = 0, v = 0;
    if (u64 m = g.match(); m && g.hasField(ref) && p.tryGet(m + g.off(ref), actor) && plausiblePtr(actor) &&
                           p.tryGet(actor, v) && v == want && g.hasField("Drinker.DrinkerStatus")) {
        u64 comp = 0;
        if (p.tryGet(actor + g.off("Drinker.DrinkerStatus"), comp) && plausiblePtr(comp)) return comp;
    }
    u64 best = 0;
    std::pair<float, i32> score{-1e30f, -1};
    for (u64 comp : g.live("DrinkerStatusComponent")) {
        u64 level = 0, world = 0;
        if (!p.tryGet(comp + 0x20, actor) || !plausiblePtr(actor) || !p.tryGet(actor, v) || v != want) continue;
        if (!p.tryGet(actor + 0x20, level) || !plausiblePtr(level)) continue;
        if (!p.tryGet(level + 0x20, world) || !plausiblePtr(world)) continue;
        std::pair<float, i32> s{0.f, 0};
        if (g.hasField("!Actor.LastRenderTime")) p.tryGet(actor + g.off("!Actor.LastRenderTime"), s.first);
        p.tryGet(actor + 0xC, s.second);
        if (s > score) { score = s; best = comp; }
    }
    return best;
}

u64 Game::femme() { return findDrinker(*this, "Drinker_Bartender", "MainGameSubsystem.Bartender"); }
u64 Game::player() { return findDrinker(*this, "Drinker_Player", "MainGameSubsystem.Player"); }

u32 Game::off(const std::string& f) const {
    auto it = prof_.fields.find(f);
    if (it == prof_.fields.end()) throw MemError(f + " not available in this version");
    return it->second;
}

char Game::fieldType(const std::string& f) const {
    static const std::map<std::string, char> types = [] {
        std::map<std::string, char> m;
        for (auto& d : schemaFields()) m[d.name] = d.type;
        return m;
    }();
    auto it = types.find(f);
    return it == types.end() ? '?' : it->second;
}

double Game::getNum(u64 o, const std::string& f) const {
    switch (fieldType(f)) {
        case 'f': return get<float>(o, f);
        case 'b': case 'y': return get<u8>(o, f);
        default: return get<i32>(o, f);
    }
}

void Game::setNum(u64 o, const std::string& f, double v) const {
    switch (fieldType(f)) {
        case 'f': set<float>(o, f, float(v)); break;
        case 'b': set<u8>(o, f, v != 0); break;
        case 'y': set<u8>(o, f, u8(v)); break;
        default: set<i32>(o, f, i32(v)); break;
    }
}

bool Game::canCall(const std::string& fn) {
    return refl_ && !callsBroken_ && prof_.processEvent && refl_->function(fn) != nullptr;
}

bool Game::callKnown(u32 rva, const std::vector<u8>& prologue, const std::vector<u64>& args) {
    std::vector<u8> b(prologue.size());
    if (!proc_.tryRead(proc_.base + rva, b.data(), b.size()) || b != prologue) return false;
    gt_.call(proc_.base + rva, args);
    return true;
}

// Prima chiamata: un getter innocuo deve restituire lo stesso valore letto in memoria.
void Game::selfTest() {
    if (callsTested_) return;
    const char* probe = "PlayerProgressSubsystem.GetCoin";
    u64 p = progress();
    if (!p || !canCall(probe)) throw MemError("load a save first");
    callsTested_ = true;
    // le monete possono cambiare proprio durante la prova: vale solo un confronto a valore fermo
    const char* coins = "PlayerProgressSubsystem.CurrentCoins";
    for (int i = 0; i < 20; i++) {
        i32 before = geti(p, coins), got = 0;
        try {
            got = i32(call(p, probe));
        } catch (...) {
            callsTested_ = false;  // thread occupato: non dice nulla sulla validita'
            throw;
        }
        i32 after = geti(p, coins);
        if (got == before || got == after) return;
        if (before == after) {
            callsBroken_ = true;
            throw MemError("ProcessEvent self-test failed: game functions disabled");
        }
    }
    callsTested_ = false;
    throw MemError("the game is busy, try again");
}

std::vector<u8> Game::pack(const std::string& fn, const std::vector<Arg>& args, size_t bytes) {
    Function* f = refl_->function(fn);
    std::vector<u8> buf(bytes);
    for (auto& [n, p] : f->params)
        if (p.offset + 8 > bytes) throw MemError(fn + ": parameters too large");
    for (auto& a : args) {
        auto it = f->params.find(a.name);
        if (it == f->params.end()) throw MemError(fn + ": parameter " + a.name + " changed");
        memcpy(buf.data() + it->second.offset, a.size > 8 ? static_cast<const void*>(a.wide) : &a.raw, a.size);
    }
    return buf;
}

u64 Game::call(u64 obj, const std::string& fn, const std::vector<Arg>& args) {
    if (!canCall(fn)) throw MemError(fn + "() not available");
    selfTest();
    check(obj);
    Function* f = refl_->function(fn);
    auto buf = pack(fn, args, GameThread::kParamBytes);
    u64 params = gt_.paramBuffer();
    proc_.write(params, buf.data(), buf.size());
    u64 pe = proc_.get<u64>(proc_.get<u64>(obj) + prof_.processEvent * 8ull);
    gt_.call(pe, {obj, f->addr, params});
    auto ret = f->params.find("ReturnValue");
    if (ret == f->params.end()) return 0;
    u64 v = 0;
    char t = ret->second.type;
    proc_.read(params + ret->second.offset, &v, t == 'b' || t == 'y' ? 1 : t == 'o' || t == 'n' ? 8 : 4);
    return v;
}

std::array<double, 3> Game::callVec(u64 obj, const std::string& fn) {
    call(obj, fn);
    std::array<double, 3> v{};
    proc_.read(gt_.paramBuffer() + refl_->function(fn)->params.at("ReturnValue").offset, v.data(), 24);
    return v;
}

int Game::callMany(const std::string& fn, const std::vector<std::pair<u64, std::vector<Arg>>>& calls) {
    if (!canCall(fn)) throw MemError(fn + "() not available");
    selfTest();
    constexpr size_t kSlot = GameThread::kParamBytes / GameThread::kMaxCalls & ~size_t(15);
    u64 func = refl_->function(fn)->addr;
    for (size_t i = 0; i < calls.size(); i += GameThread::kMaxCalls) {
        std::vector<GameThread::Call> batch;
        u64 params = gt_.paramBuffer();
        for (size_t k = i; k < calls.size() && batch.size() < GameThread::kMaxCalls; k++) {
            u64 obj = calls[k].first, slot = params + batch.size() * kSlot;
            check(obj);
            auto buf = pack(fn, calls[k].second, kSlot);
            proc_.write(slot, buf.data(), buf.size());
            u64 pe = proc_.get<u64>(proc_.get<u64>(obj) + prof_.processEvent * 8ull);
            batch.push_back({pe, {obj, func, slot}});
        }
        gt_.run(batch);
    }
    return int(calls.size());
}
