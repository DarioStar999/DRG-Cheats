#include "reflection.h"

#include <set>
#include <algorithm>
#include <cstring>
#include <string.h>

namespace {
constexpr u32 kPerChunk = 65536;
constexpr u32 kFlagCDO = 0x10;
constexpr u32 kBlockBytes = 0x20000;

template <class T> T at(const std::vector<u8>& b, size_t i) {
    T v{};
    if (i + sizeof v <= b.size()) memcpy(&v, b.data() + i, sizeof v);
    return v;
}

bool isIdent(const std::string& s) {
    if (s.empty() || s.size() > 200) return false;
    return std::all_of(s.begin(), s.end(), [](unsigned char c) { return c >= 32 && c < 127; });
}

char typeCode(const std::string& t0) {
    auto t = [&](const char* n) { return nameEq(t0, n); };
    if (t("IntProperty")) return 'i';
    if (t("FloatProperty")) return 'f';
    if (t("BoolProperty")) return 'b';
    if (t("ObjectProperty") || t("ObjectPtrProperty") || t("ClassProperty")) return 'o';
    if (t("ArrayProperty")) return 'a';
    if (t("NameProperty")) return 'n';
    if (t("ByteProperty") || t("EnumProperty")) return 'y';
    return '?';
}
}  // namespace

bool nameEq(const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) == 0; }
bool nameStarts(const std::string& s, const std::string& p) { return _strnicmp(s.c_str(), p.c_str(), p.size()) == 0; }

// ------------------------------------------------------------------ GUObjectArray

bool Reflection::readArray(ArrayInfo& a) const {
    u64 g = p_.base + prof_.gobjects;
    if (!p_.tryGet(g, a.chunks) || !p_.tryGet(g + prof_.gaNum, a.num) ||
        !p_.tryGet(g + prof_.gaChunks, a.count))
        return false;
    return plausiblePtr(a.chunks) && a.num >= 1000 && a.num <= 20000000 && a.count > 0 && a.count <= 4096;
}

// Un vero array di UObject ha obj->InternalIndex == posizione: verifica molto piu' forte
// dei soli controlli di plausibilita' e ricava anche la forma di FUObjectItem.
bool Reflection::probeItems(u64 chunks, u32& size, u32& off) const {
    u64 c0 = 0;
    if (!p_.tryGet(chunks, c0) || !plausiblePtr(c0)) return false;
    std::vector<u8> raw(64 * 0x28);
    if (!p_.tryRead(c0, raw.data(), raw.size())) return false;
    for (u32 sz : {0x18u, 0x20u, 0x10u, 0x28u})
        for (u32 o = 0; o + 8 <= sz; o += 8) {
            int good = 0;
            for (u32 i = 0; i < 64; i++) {
                u64 obj = at<u64>(raw, i * sz + o), vt = 0;
                u32 idx = ~0u;
                if (plausiblePtr(obj) && p_.tryGet(obj, vt) && p_.inModule(vt) &&
                    p_.tryGet(obj + 0xC, idx) && idx == i)
                    good++;
            }
            if (good >= 16) { size = sz; off = o; return true; }
        }
    return false;
}

bool Reflection::findObjectArray() {
    struct Layout { u32 num, max, chunks; };
    // UE 5.8 (questa build) e disposizione classica FChunkedFixedUObjectArray
    static const Layout layouts[] = {{0x8, 0xC, 0x10}, {0x14, 0x10, 0x1C}};
    for (auto& s : p_.sections) {
        if (!s.writable || s.size < 0x40) continue;
        std::vector<u8> d(s.size);
        if (!p_.tryRead(p_.base + s.rva, d.data(), d.size())) continue;
        for (size_t i = 0; i + 0x20 <= d.size(); i += 8) {
            u64 ptr = at<u64>(d, i);
            if (!plausiblePtr(ptr) || p_.inModule(ptr)) continue;
            for (auto& l : layouts) {
                u32 num = at<u32>(d, i + l.num), mx = at<u32>(d, i + l.max), nc = at<u32>(d, i + l.chunks);
                if (num < 1000 || num > 20000000 || mx < num || nc < (num + kPerChunk - 1) / kPerChunk ||
                    nc > mx / kPerChunk + 1 || nc > 4096)
                    continue;
                u32 sz, off;
                if (!probeItems(ptr, sz, off)) continue;
                prof_.gobjects = u32(s.rva + i);
                prof_.gaNum = l.num; prof_.gaMax = l.max; prof_.gaChunks = l.chunks;
                prof_.itemSize = sz; prof_.itemObj = off;
                return true;
            }
        }
    }
    return false;
}

void Reflection::loadObjects() {
    objs_.clear();
    byAddr_.clear();
    ArrayInfo a;
    if (!readArray(a)) return;
    objs_.reserve(a.num);
    std::vector<u8> raw, h(0x28);
    for (u32 c = 0; c < a.count; c++) {
        if (c * kPerChunk >= a.num) break;
        u64 chunk = 0;
        if (!p_.tryGet(a.chunks + c * 8, chunk) || !chunk) continue;
        u32 n = std::min(kPerChunk, a.num - c * kPerChunk);
        raw.resize(size_t(n) * prof_.itemSize);
        if (!p_.tryRead(chunk, raw.data(), raw.size())) continue;
        for (u32 i = 0; i < n; i++) {
            u64 o = at<u64>(raw, size_t(i) * prof_.itemSize + prof_.itemObj);
            if (!plausiblePtr(o) || !p_.tryRead(o, h.data(), h.size())) continue;
            byAddr_[o] = objs_.size();
            objs_.push_back({o, at<u64>(h, 0x10), at<u64>(h, 0x20), at<u64>(h, 0x18), at<u32>(h, 8)});
        }
    }
}

// ------------------------------------------------------------------ FNamePool

bool Reflection::findNames() {
    auto header = [&](u64 blk) -> u32 {
        char b[16];
        if (!p_.tryRead(blk, b, sizeof b)) return 0;
        for (u32 h : {2u, 4u, 6u})
            if (!memcmp(b + h, "None", 4)) return h;
        return 0;
    };
    // prima passata: Blocks e' preceduto da CurrentBlock e CurrentByteCursor.
    // seconda: qualunque puntatore, nel caso il contenitore sia cambiato.
    for (int pass = 0; pass < 2; pass++) {
        for (auto& s : p_.sections) {
            if (!s.writable || s.size < 0x40) continue;
            std::vector<u8> d(s.size);
            if (!p_.tryRead(p_.base + s.rva, d.data(), d.size())) continue;
            for (size_t i = 8; i + 8 <= d.size(); i += 8) {
                u64 ptr = at<u64>(d, i);
                if (!plausiblePtr(ptr) || p_.inModule(ptr)) continue;
                if (pass == 0) {
                    u32 block = at<u32>(d, i - 8), cursor = at<u32>(d, i - 4);
                    if (block >= 8192 || !cursor || cursor > kBlockBytes) continue;
                }
                u32 h = header(ptr);
                if (!h) continue;
                prof_.nameBlocks = u32(s.rva + i);
                prof_.nameHeader = h;
                blocks_.clear();
                // conferma: i nomi dei primi oggetti devono essere leggibili
                int good = 0, tot = 0;
                for (size_t k = 0; k < objs_.size() && tot < 200; k++, tot++)
                    good += isIdent(name(objs_[k].fname));
                if (tot && good * 10 >= tot * 9) return true;
            }
        }
    }
    prof_.nameBlocks = 0;
    return false;
}

std::string Reflection::name(u64 fname) {
    if (!prof_.nameBlocks) return {};
    u32 id = u32(fname), blk = id >> 16, off = (id & 0xFFFF) * 2;
    if (blk >= 8192) return {};
    auto fetch = [&](std::vector<u8>& b) {
        u64 ptr = 0;
        if (!p_.tryGet(p_.base + prof_.nameBlocks + blk * 8ull, ptr) || !plausiblePtr(ptr)) return;
        b.resize(kBlockBytes);
        if (!p_.tryRead(ptr, b.data(), b.size())) b.clear();
    };
    auto& b = blocks_[blk];
    if (b.empty()) fetch(b);
    u16 hdr = at<u16>(b, off + prof_.nameHeader - 2);
    if (!hdr && !b.empty()) {  // il blocco e' cresciuto dopo la copia
        fetch(b);
        hdr = at<u16>(b, off + prof_.nameHeader - 2);
    }
    u32 len = hdr >> 6;
    if (!len || (hdr & 1) || off + prof_.nameHeader + len > b.size()) return {};
    return std::string(reinterpret_cast<char*>(b.data()) + off + prof_.nameHeader, len);
}

// ------------------------------------------------------------------ layout UStruct / FField

std::vector<u64> Reflection::findNamed(const std::string& n, const char* metaClass) {
    std::vector<u64> out;
    std::unordered_map<u64, bool> meta;
    for (auto& o : objs_) {
        auto it = meta.find(o.cls);
        if (it == meta.end()) {
            auto c = byAddr_.find(o.cls);
            it = meta.emplace(o.cls, c != byAddr_.end() && nameEq(name(objs_[c->second].fname), metaClass)).first;
        }
        if (it->second && nameEq(name(o.fname), n)) out.push_back(o.addr);
    }
    return out;
}

// Usa Vector e Rotator (struct del motore, tre double) come campioni noti.
bool Reflection::calibrate() {
    auto vec = findNamed("Vector", "ScriptStruct"), rot = findNamed("Rotator", "ScriptStruct");
    stage_ = vec.empty() || rot.empty() ? "Vector/Rotator not found" : "properties not found";
    for (u64 v : vec)
        for (u64 r : rot)
            if (calibrate(v, r)) return true;
    prof_.childProps = 0;
    return false;
}

bool Reflection::calibrate(u64 vec, u64 rot) {
    // i tre campi, in qualunque ordine siano concatenati
    auto chain = [&](u64 st, const char* const (&want)[3], u64 (&f)[3]) {
        f[0] = f[1] = f[2] = 0;
        u64 at = st + prof_.childProps;
        for (int i = 0; i < 3; i++) {
            u64 cur = 0, nm = 0;
            if (!p_.tryGet(at, cur) || !plausiblePtr(cur) || !p_.tryGet(cur + prof_.ffName, nm)) return false;
            std::string n = name(nm);
            int k = 0;
            while (k < 3 && (f[k] || !nameEq(n, want[k]))) k++;
            if (k == 3) return false;
            f[k] = cur;
            at = cur + prof_.ffNext;
        }
        return true;
    };
    static const char* const xyz[3] = {"X", "Y", "Z"};
    static const char* const pyr[3] = {"Pitch", "Yaw", "Roll"};
    u64 v[3], r[3];
    for (prof_.childProps = 0x28; prof_.childProps < 0x180; prof_.childProps += 8) {
        u64 first = 0;
        if (!p_.tryGet(vec + prof_.childProps, first) || !plausiblePtr(first)) continue;
        for (prof_.ffName = 0x8; prof_.ffName <= 0x60; prof_.ffName += 4) {
            u64 nm = 0;
            if (!p_.tryGet(first + prof_.ffName, nm)) continue;
            std::string n = name(nm);
            if (!nameEq(n, "X") && !nameEq(n, "Y") && !nameEq(n, "Z")) continue;
            for (prof_.ffNext = 0x8; prof_.ffNext <= 0x90; prof_.ffNext += 8) {
                if (!chain(vec, xyz, v) || !chain(rot, pyr, r)) continue;
                for (u32 o = 0x20; o < 0xA0; o += 4) {
                    bool ok = true;
                    for (u32 i = 0; i < 3 && ok; i++) {
                        u32 a = ~0u, b = ~0u;
                        ok = p_.tryGet(v[i] + o, a) && p_.tryGet(r[i] + o, b) && a == i * 8 && b == i * 8;
                    }
                    if (!ok) continue;
                    prof_.propOffset = o;
                    for (u32 c = 0; c <= 0x40; c += 8)
                        for (u32 k = 0; k <= 0x20; k += 4) {
                            u64 fc = 0, tn = 0;
                            if (p_.tryGet(v[0] + c, fc) && plausiblePtr(fc) && p_.tryGet(fc + k, tn) &&
                                nameEq(name(tn), "DoubleProperty")) {
                                prof_.ffClass = c;
                                prof_.ffClassName = k;
                                return true;
                            }
                        }
                    stage_ = "property types not found";  // senza i tipi non possiamo verificare i campi
                }
                if (stage_ == "properties not found") stage_ = "property offsets not found";
            }
        }
    }
    return false;
}

// Solo lettura: la memoria attorno a Vector e Rotator, con i nomi riconosciuti accanto.
std::string Reflection::dumpLayout() {
    std::string out;
    char b[160];
    auto dump = [&](const std::string& title, u64 addr, u32 size) {
        out += title + "\n";
        for (u32 i = 0; i < size; i += 16) {
            u32 w[4] = {};
            if (!p_.tryRead(addr + i, w, 16)) { out += "  ??\n"; return; }
            snprintf(b, sizeof b, "  %03X  %08X %08X %08X %08X ", i, w[0], w[1], w[2], w[3]);
            out += b;
            for (u32 k = 0; k < 4; k++) {
                std::string n = w[k] ? name(w[k]) : "";
                if (isIdent(n) && n.size() < 40) out += " " + std::to_string(k) + ":" + n;
            }
            out += "\n";
        }
    };
    snprintf(b, sizeof b, "objects %d  names 0x%X/%d\n", int(objs_.size()), prof_.nameBlocks, int(prof_.nameHeader));
    out += b;
    for (const char* n : {"Vector", "Rotator"}) {
        auto v = findNamed(n, "ScriptStruct");
        out += std::string(n) + ": " + std::to_string(v.size()) + " found\n";
        if (v.empty()) {
            // con quale metaclasse esiste, se esiste
            int shown = 0;
            for (auto& o : objs_) {
                if (shown >= 8 || !nameEq(name(o.fname), n)) continue;
                auto c = byAddr_.find(o.cls);
                out += "  " + name(o.fname) + " is a " + (c == byAddr_.end() ? "?" : name(objs_[c->second].fname)) + "\n";
                shown++;
            }
            continue;
        }
        dump(std::string(n) + " struct", v[0], 0x140);
        for (u32 i = 0x28; i < 0x140; i += 8) {
            u64 q = 0;
            if (!p_.tryGet(v[0] + i, q) || !plausiblePtr(q) || p_.inModule(q)) continue;
            snprintf(b, sizeof b, " -> +%X", i);
            dump(b, q, 0xA0);
            for (u32 k = 0; k <= 0x28; k += 8) {  // FFieldClass sta nel modulo
                u64 m = 0;
                if (!p_.tryGet(q + k, m) || !p_.inModule(m)) continue;
                snprintf(b, sizeof b, " -> +%X -> +%X", i, k);
                dump(b, m, 0x40);
            }
        }
    }
    return out;
}

std::vector<Reflection::Prop> Reflection::props(u64 st) {
    std::vector<Prop> out;
    u64 cur = 0;
    p_.tryGet(st + prof_.childProps, cur);
    for (int guard = 0; plausiblePtr(cur) && guard < 2000; guard++) {
        u64 nm = 0, fc = 0, tn = 0, next = 0;
        u32 off = 0;
        if (!p_.tryGet(cur + prof_.ffName, nm) || !p_.tryGet(cur + prof_.propOffset, off) ||
            !p_.tryGet(cur + prof_.ffClass, fc) || !p_.tryGet(fc + prof_.ffClassName, tn))
            break;
        out.push_back({name(nm), typeCode(name(tn)), off});
        if (!p_.tryGet(cur + prof_.ffNext, next)) break;
        cur = next;
    }
    return out;
}

// ------------------------------------------------------------------ ProcessEvent

// UObject::ProcessEvent e' l'unica virtuale che controlla FunctionFlags sia per FUNC_Native (0x400)
// sia per FUNC_HasOutParms (0x400000): cerchiamo i due "test [reg+disp32], imm32" sullo stesso campo.
void Reflection::findProcessEvent() {
    prof_.processEvent = 0;
    u64 vt = 0;
    if (objs_.empty()) return;
    u64 obj = 0;
    for (auto& o : objs_) if ((o.flags & kFlagCDO) && nameEq(name(o.fname), "Default__Object")) obj = o.addr;
    if (!obj || !p_.tryGet(obj, vt)) return;
    std::vector<u8> code(0xF00);
    for (u32 i = 0x20; i < 0x80; i++) {
        u64 f = 0;
        if (!p_.tryGet(vt + i * 8, f) || !p_.inCode(f) || !p_.tryRead(f, code.data(), code.size())) continue;
        std::vector<u32> native, outp;
        for (size_t k = 0; k + 10 <= code.size(); k++) {
            if (code[k] != 0xF7) continue;
            u8 m = code[k + 1];
            if ((m >> 6) != 2 || ((m >> 3) & 7) != 0 || (m & 7) == 4) continue;
            u32 disp = at<u32>(code, k + 2), imm = at<u32>(code, k + 6);
            if (disp < 0x80 || disp > 0x200) continue;
            if (imm == 0x400 && k < 0x400) native.push_back(disp);
            if (imm == 0x400000) outp.push_back(disp);
        }
        for (u32 d : native)
            if (std::find(outp.begin(), outp.end(), d) != outp.end()) { prof_.processEvent = i; return; }
    }
}

// ------------------------------------------------------------------ funzioni

void Reflection::indexFunctions() {
    funcs_.clear();
    if (!prof_.canReflect()) return;
    if (objs_.empty()) loadObjects();
    std::unordered_map<u64, bool> isFunc;
    std::unordered_map<u64, std::string> owner;
    for (auto& o : objs_) {
        auto it = isFunc.find(o.cls);
        if (it == isFunc.end()) {
            auto c = byAddr_.find(o.cls);
            it = isFunc.emplace(o.cls, c != byAddr_.end() && nameEq(name(objs_[c->second].fname), "Function")).first;
        }
        if (!it->second) continue;
        auto w = owner.find(o.outer);
        if (w == owner.end()) {
            auto c = byAddr_.find(o.outer);
            w = owner.emplace(o.outer, c == byAddr_.end() ? "" : name(objs_[c->second].fname)).first;
        }
        // funzioni del gioco ("Classe.Nome"), poche del motore ("@Classe.Nome") e quelle Blueprint della lavagna
        static const std::set<std::string, NameLess> kEngine = {"Actor", "Character", "CharacterMovementComponent", "PlayerCameraManager"};
        const std::string& own = w->second;
        std::string key;
        if (nameStarts(own, "BCS_")) key = own.substr(4);
        else if (kEngine.count(own)) key = "@" + own;
        else if (nameEq(own, "BP_Board_C")) key = own;
        else continue;
        Function f;
        f.addr = o.addr;
        funcs_[key + "." + name(o.fname)] = f;
    }
    objs_.clear();
    objs_.shrink_to_fit();
    byAddr_.clear();
}

Function* Reflection::function(const std::string& key) {
    auto it = funcs_.find(key);
    if (it == funcs_.end()) return nullptr;
    if (!it->second.loaded) {
        for (auto& pr : props(it->second.addr)) it->second.params[pr.name] = {pr.offset, pr.type};
        it->second.loaded = true;
    }
    return &it->second;
}

// ------------------------------------------------------------------ risoluzione completa

ResolveReport Reflection::resolve(const Log& log) {
    ResolveReport r;
    Profile known = Profile::builtin();
    prof_ = Profile{};
    prof_.key = Profile::keyFor(p_);
    prof_.version = p_.fileVersion;
    blocks_.clear();
    funcs_.clear();
    char b[128];

    if (!findObjectArray()) { r.error = "GUObjectArray"; return r; }
    snprintf(b, sizeof b, "GUObjectArray  +0x%X  (item 0x%X)", prof_.gobjects, prof_.itemSize);
    log(b);
    loadObjects();
    if (!findNames()) { r.error = "FNamePool"; return r; }
    snprintf(b, sizeof b, "FNamePool  +0x%X", prof_.nameBlocks);
    log(b);
    if (!calibrate()) { r.error = "UStruct/FProperty layout: " + stage_; r.diag = dumpLayout(); return r; }
    findProcessEvent();
    snprintf(b, sizeof b, "ProcessEvent  %s #0x%X", prof_.processEvent ? "vtable" : "not found", prof_.processEvent);
    log(b);

    // classi e CDO che ci interessano, in un'unica passata
    std::map<std::string, u64, NameLess> cls;
    for (auto& c : schemaClasses()) cls[c.name] = 0;
    for (auto& f : schemaFields())
        if (f.name[0] == '@') cls[std::string(f.name).substr(0, std::string(f.name).find('.'))] = 0;  // classi del motore
    for (auto& o : objs_) {
        bool cdo = (o.flags & kFlagCDO) != 0;
        auto meta = byAddr_.find(o.cls);
        if (meta == byAddr_.end()) continue;
        bool klass = !cdo && objs_[meta->second].cls == o.cls;  // Class e' istanza di se stessa
        if (!cdo && !klass) continue;
        std::string n = name(o.fname);
        if (cdo && nameStarts(n, "Default__BCS_")) {
            auto it = cls.find(n.substr(13));
            u64 vt = 0;
            if (it != cls.end() && p_.tryGet(o.addr, vt) && p_.inModule(vt))
                prof_.vtables[it->first] = u32(vt - p_.base);
        } else if (klass) {
            if (nameStarts(n, "BCS_")) {
                auto it = cls.find(n.substr(4));
                if (it != cls.end()) it->second = o.addr;
            } else if (auto it = cls.find("@" + n); it != cls.end()) {
                it->second = o.addr;
            }
        }
    }

    std::map<std::string, std::map<std::string, Prop, NameLess>> all;
    for (auto& [n, a] : cls) {
        if (!a) continue;
        std::map<u32, int> uses;
        auto ps = props(a);
        for (auto& p : ps) uses[p.offset]++;
        for (auto& p : ps) {
            // due bool sullo stesso byte = bitfield: scriverlo toccherebbe gli altri flag
            if (p.type == 'b' && uses[p.offset] > 1) p.type = '?';
            all[n][p.name] = p;
        }
    }
    for (auto& c : schemaClasses())
        if (!prof_.vtables.count(c.name)) r.missing.push_back(c.name);
        else if (known.vtables[c.name] != prof_.vtables[c.name]) r.changed++;
    for (auto& f : schemaFields()) {
        std::string full = f.name;
        if (full[0] == '!') continue;  // non riflesso
        size_t dot = full.find('.');
        auto& m = all[full.substr(0, dot)];
        auto it = m.find(full.substr(dot + 1));
        if (it == m.end() || it->second.type != f.type) { r.missing.push_back(full); continue; }
        prof_.fields[full] = it->second.offset;
        if (f.offset && f.offset != it->second.offset) r.changed++;
    }
    // per i campi non trovati: cosa contiene adesso la loro classe
    std::set<std::string> shown;
    for (auto& m : r.missing) {
        std::string c = m.substr(0, m.find('.'));
        if (!shown.insert(c).second) continue;
        auto k = cls.find(c);
        r.diag += "class " + c + (k == cls.end() || !k->second ? ": not found\n" : ":\n");
        for (auto& [n, p] : all[c]) {
            snprintf(b, sizeof b, "  %.80s %c 0x%X\n", n.c_str(), p.type, p.offset);
            r.diag += b;
        }
    }
    for (const char* need : {"DrinkerStatusComponent", "PlayerProgressSubsystem", "MainGameSubsystem"})
        if (!prof_.vtables.count(need)) { r.error = std::string("class ") + need; return r; }
    prof_.source = Profile::Source::Reflection;
    r.ok = true;
    return r;
}

bool Reflection::validate() {
    ArrayInfo a;
    u32 sz = 0, off = 0;
    if (!prof_.usable() || !readArray(a) || !probeItems(a.chunks, sz, off) || sz != prof_.itemSize ||
        off != prof_.itemObj)
        return false;
    return !prof_.nameBlocks || nameEq(name(0), "None");
}
