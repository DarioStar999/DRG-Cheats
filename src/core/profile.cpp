#include "profile.h"

#include <cstring>
#include <filesystem>
#include <fstream>

#include "schema.inc"

namespace fs = std::filesystem;

const std::vector<ClassDef>& schemaClasses() {
    static const std::vector<ClassDef> v(std::begin(kClasses), std::end(kClasses));
    return v;
}
const std::vector<FieldDef>& schemaFields() {
    static const std::vector<FieldDef> v(std::begin(kFields), std::end(kFields));
    return v;
}

std::wstring dataDir() {
    wchar_t buf[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    std::wstring d = (n && n < MAX_PATH ? std::wstring(buf) : L".") + L"\\DGR-Cheats";
    std::error_code ec;
    fs::create_directories(d, ec);
    return d;
}

std::wstring Profile::dir() {
    std::wstring d = dataDir() + L"\\profiles";
    std::error_code ec;
    fs::create_directories(d, ec);
    return d;
}

std::string Profile::keyFor(const Process& p) {
    char b[96];
    snprintf(b, sizeof b, "%s_%08X_%X", p.fileVersion == "?" ? "x" : p.fileVersion.c_str(),
             p.timeStamp, p.imageSize);
    return b;
}

Profile Profile::builtin() {
    Profile p;
    p.version = "1.0.1.3088";
    p.source = Source::Builtin;
    p.gobjects = 0x891DB00;
    p.gaNum = 0x8; p.gaMax = 0xC; p.gaChunks = 0x10;
    p.itemSize = 0x18; p.itemObj = 0x8;
    for (auto& c : kClasses) p.vtables[c.name] = c.vtable;
    for (auto& f : kFields) if (f.offset) p.fields[f.name] = f.offset;
    return p;
}

bool Profile::isBuiltinBuild(const Process& p) {
    // stessa dimensione dell'immagine E stesso prologo di SetCoin: la sola dimensione non basta
    static const u8 prologue[] = {0x48, 0x89, 0x5C, 0x24, 0x20, 0x56, 0x57,
                                  0x41, 0x56, 0x48, 0x83, 0xEC, 0x20};
    u8 b[sizeof prologue];
    return p.imageSize == 0x93E0000 && p.tryRead(p.base + 0x4E12890, b, sizeof b) &&
           !memcmp(b, prologue, sizeof b);
}

// elenco unico dei valori scalari, usato sia da save che da load
template <class P, class F> static void eachScalar(P& p, F f) {
    f("gobjects", p.gobjects); f("gaNum", p.gaNum); f("gaMax", p.gaMax); f("gaChunks", p.gaChunks);
    f("itemSize", p.itemSize); f("itemObj", p.itemObj);
    f("nameBlocks", p.nameBlocks); f("nameHeader", p.nameHeader);
    f("childProps", p.childProps); f("ffName", p.ffName); f("ffNext", p.ffNext);
    f("ffClass", p.ffClass); f("ffClassName", p.ffClassName); f("propOffset", p.propOffset);
    f("processEvent", p.processEvent);
}

static constexpr int kFormat = 1;

bool Profile::save() const {
    fs::path path = fs::path(dir()) / (key + ".ini");
    std::ofstream o(path, std::ios::trunc);
    if (!o) return false;
    o << "; profilo generato automaticamente, si puo' cancellare\nformat=" << kFormat
      << "\nschema=" << schemaFields().size() << "\nversion=" << version << "\n" << std::hex;
    eachScalar(*this, [&](const char* n, u32 v) { o << n << "=" << v << "\n"; });
    for (auto& [k, v] : vtables) o << "vt." << k << "=" << v << "\n";
    for (auto& [k, v] : fields) o << "f." << k << "=" << v << "\n";
    o << "end=1\n";  // un file troncato non viene accettato
    return bool(o);
}

bool Profile::load(const std::string& key, Profile& out) {
    std::ifstream i(fs::path(dir()) / (key + ".ini"));
    if (!i) return false;
    std::map<std::string, std::string> kv;
    for (std::string l; std::getline(i, l);) {
        size_t e = l.find('=');
        if (l.empty() || l[0] == ';' || e == std::string::npos) continue;
        kv[l.substr(0, e)] = l.substr(e + 1);
    }
    if (kv["end"] != "1" || kv["format"] != std::to_string(kFormat) ||
        kv["schema"] != std::to_string(schemaFields().size()))
        return false;  // troncato, o scritto da un menu con uno schema diverso
    Profile p;
    p.key = key;
    p.version = kv["version"];
    p.source = Source::Cache;
    auto num = [](const std::string& s) { return u32(strtoul(s.c_str(), nullptr, 16)); };
    eachScalar(p, [&](const char* n, u32& v) { v = num(kv[n]); });
    for (auto& [k, v] : kv) {
        if (k.rfind("vt.", 0) == 0) p.vtables[k.substr(3)] = num(v);
        if (k.rfind("f.", 0) == 0) p.fields[k.substr(2)] = num(v);
    }
    if (!p.usable()) return false;
    out = std::move(p);
    return true;
}
