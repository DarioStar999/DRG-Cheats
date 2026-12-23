#pragma once
// Profilo di una versione del gioco: tutti gli RVA, i layout e gli offset che servono al menu.
#include <map>
#include <string>

#include "process.h"

struct ClassDef { const char* name; u32 vtable; };
struct FieldDef { const char* name; char type; u32 offset; };

struct Profile {
    enum class Source { None, Builtin, Cache, Reflection };

    std::string key;      // impronta: versione file + timestamp PE + dimensione immagine
    std::string version;
    Source source = Source::None;

    // GUObjectArray
    u32 gobjects = 0;
    u32 gaNum = 0, gaMax = 0, gaChunks = 0;
    u32 itemSize = 0, itemObj = 0;
    // FNamePool (RVA dell'array Blocks) e dimensione del prefisso di ogni FNameEntry
    u32 nameBlocks = 0, nameHeader = 0;
    // reflection
    u32 childProps = 0, ffName = 0, ffNext = 0, ffClass = 0, ffClassName = 0, propOffset = 0;
    u32 processEvent = 0;  // indice nella vtable, 0 = non trovato

    std::map<std::string, u32> vtables;  // classe -> RVA
    std::map<std::string, u32> fields;   // Classe.Campo -> offset

    bool usable() const { return gobjects && !vtables.empty(); }
    bool canReflect() const { return nameBlocks && childProps && propOffset; }

    static std::string keyFor(const Process& p);
    static Profile builtin();               // build 1.0.1.3088
    static bool isBuiltinBuild(const Process& p);
    static std::wstring dir();              // %LOCALAPPDATA%\DGR-Cheats\profiles
    bool save() const;
    static bool load(const std::string& key, Profile& out);
};

const std::vector<ClassDef>& schemaClasses();
const std::vector<FieldDef>& schemaFields();
std::wstring dataDir();  // %LOCALAPPDATA%\DGR-Cheats
