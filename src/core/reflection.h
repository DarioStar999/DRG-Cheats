#pragma once
// Reflection di Unreal letta dall'esterno: nomi, classi, proprieta' e funzioni.
// E' cio' che permette al menu di ricavare gli offset da solo quando cambia la versione.
#include <functional>
#include <unordered_map>

#include "profile.h"

// Gli FName non distinguono maiuscole e minuscole: il testo salvato e' quello di chi li ha registrati
// per primo ("Vector" puo' essere "vector"). Ogni confronto con un nome del gioco passa da qui.
bool nameEq(const std::string& a, const std::string& b);
bool nameStarts(const std::string& s, const std::string& prefix);
struct NameLess { bool operator()(const std::string& a, const std::string& b) const { return _stricmp(a.c_str(), b.c_str()) < 0; } };

struct Param { u32 offset = 0; char type = 0; };

struct Function {
    u64 addr = 0;                         // UFunction* nel processo
    std::map<std::string, Param, NameLess> params;  // riempita al primo uso
    bool loaded = false;
};

struct ResolveReport {
    bool ok = false;
    std::string error;                 // perche' non e' riuscita
    std::vector<std::string> missing;  // campi/classi non trovati in questa versione
    std::string diag;                  // dati per capire cosa e' cambiato (solo se manca qualcosa)
    int changed = 0;                   // offset diversi dalla build 1.0.1.3088
};

class Reflection {
public:
    Reflection(const Process& p, Profile& prof) : p_(p), prof_(prof) {}

    using Log = std::function<void(const std::string&)>;

    // Ricava l'intero profilo da zero. Non scrive nulla nel gioco.
    ResolveReport resolve(const Log& log);
    // Controlla che il profilo caricato combaci con la memoria reale.
    bool validate();
    // Mappa "Classe.Funzione" -> UFunction (indirizzi heap: va rifatta a ogni aggancio).
    void indexFunctions();

    std::string name(u64 fname);
    Function* function(const std::string& key);
    size_t functionCount() const { return funcs_.size(); }

    struct ArrayInfo { u64 chunks = 0; u32 num = 0, count = 0; };
    bool readArray(ArrayInfo& a) const;

private:
    struct Obj { u64 addr, cls, outer, fname; u32 flags; };
    struct Prop { std::string name; char type; u32 offset; };

    bool findObjectArray();
    bool probeItems(u64 chunks, u32& size, u32& off) const;
    bool findNames();
    bool calibrate();
    bool calibrate(u64 vec, u64 rot);
    std::string dumpLayout();
    void findProcessEvent();
    void loadObjects();
    std::vector<Prop> props(u64 ustruct);
    std::vector<u64> findNamed(const std::string& n, const char* metaClass);

    const Process& p_;
    Profile& prof_;
    std::vector<Obj> objs_;
    std::unordered_map<u64, size_t> byAddr_;
    std::unordered_map<u32, std::vector<u8>> blocks_;
    std::map<std::string, Function, NameLess> funcs_;
    std::string stage_;  // fin dove e' arrivata la calibrazione
};
