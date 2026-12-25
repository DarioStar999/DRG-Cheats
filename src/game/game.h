#pragma once
// Vista ad alto livello del gioco: oggetti vivi, lettura/scrittura per nome, chiamate di funzione.
#include <array>
#include <functional>
#include <memory>
#include <set>
#include <unordered_map>

#include "../core/gamethread.h"
#include "../core/reflection.h"

struct Arg {
    const char* name;
    u64 raw;
    u32 size;
    u8 wide[24] = {};  // FVector/FRotator (3 double) o FLinearColor (4 float)
    static Arg i(const char* n, i32 v) { return {n, u32(v), 4}; }
    static Arg f(const char* n, float v) { u32 r; memcpy(&r, &v, 4); return {n, r, 4}; }
    static Arg b(const char* n, bool v) { return {n, u64(v), 1}; }
    static Arg v(const char* n, double x, double y, double z) { Arg a{n, 0, 24}; double d[3] = {x, y, z}; memcpy(a.wide, d, 24); return a; }
    static Arg c(const char* n, float r, float g, float b) { Arg a{n, 0, 16}; float d[4] = {r, g, b, 1}; memcpy(a.wide, d, 16); return a; }
    static Arg p(const char* n, u64 v) { return {n, v, 8}; }  // puntatore o FName
};

class Game {
public:
    using Log = std::function<void(const std::string&, bool error)>;
    explicit Game(Log log) : log_(std::move(log)), gt_(proc_) {}

    // --- ciclo di vita -----------------------------------------------------
    enum class Status { NoGame, Resolving, Ready, Unsupported, Denied };
    Status status = Status::NoGame;
    std::string detail;
    void update();         // aggancio, controllo versione, scansione degli oggetti
    void detach();
    void forceResolve();   // ignora la cache e rilegge tutto

    const Process& proc() const { return proc_; }
    const Profile& profile() const { return prof_; }
    const std::vector<std::string>& missing() const { return missing_; }
    std::string diag;  // dettagli dell'ultima lettura degli offset, se qualcosa non torna
    size_t functionCount() const { return refl_ ? refl_->functionCount() : 0; }

    // --- oggetti -----------------------------------------------------------
    const std::vector<u64>& live(const std::string& cls) const;
    u64 progress();    // istanza con SaveData valido
    u64 save();
    u64 match();       // MainGameSubsystem
    u64 rule();
    u64 femme();       // componente DrinkerStatus
    u64 player();
    u64 one(const char* cls) const { auto& v = live(cls); return v.empty() ? 0 : v.front(); }
    u64 outer(u64 o) const { return proc_.get<u64>(o + 0x20); }
    bool isAsset(u64 o);  // true se l'outer e' un Package (asset, non copia runtime)

    // --- campi, per nome "Classe.Campo" --------------------------------------
    bool hasField(const std::string& f) const { return prof_.fields.count(f) != 0; }
    u32 off(const std::string& f) const;
    template <class T> T get(u64 o, const std::string& f) const { return proc_.get<T>(o + off(f)); }
    template <class T> void set(u64 o, const std::string& f, T v) const {
        check(o);
        proc_.put<T>(o + off(f), v);
    }
    i32 geti(u64 o, const std::string& f) const { return get<i32>(o, f); }
    void seti(u64 o, const std::string& f, i32 v) const { set<i32>(o, f, v); }
    char fieldType(const std::string& f) const;
    double getNum(u64 o, const std::string& f) const;
    void setNum(u64 o, const std::string& f, double v) const;
    void check(u64 o) const;  // l'oggetto esiste ancora? altrimenti lancia

    // --- funzioni di gioco, sul game thread ------------------------------------
    bool canCall(const std::string& fn);
    u64 call(u64 obj, const std::string& fn, const std::vector<Arg>& args = {});
    // Come call(), per funzioni che restituiscono un FVector o FRotator
    std::array<double, 3> callVec(u64 obj, const std::string& fn);
    // Stessa funzione su molti oggetti/argomenti, in un solo frame. Restituisce quante chiamate.
    int callMany(const std::string& fn, const std::vector<std::pair<u64, std::vector<Arg>>>& calls);
    // Variante verificata in gioco sulla build nota: implementazione diretta se il prologo combacia.
    bool callKnown(u32 rva, const std::vector<u8>& prologue, const std::vector<u64>& args);
    GameThread& thread() { return gt_; }

    void log(const std::string& s, bool err = false) { log_(s, err); }

private:
    void attach(u32 pid);
    bool prepare();
    void selfTest();
    std::vector<u8> pack(const std::string& fn, const std::vector<Arg>& args, size_t bytes);
    void scan();

    Log log_;
    Process proc_;
    Profile prof_;
    std::unique_ptr<Reflection> refl_;
    GameThread gt_;
    std::vector<std::string> missing_;
    bool force_ = false, callsBroken_ = false, callsTested_ = false;
    ULONGLONG nextTry_ = 0, nextScan_ = 0, nextFull_ = 0;

    struct Slot { u8 item[0x20]; u32 cls; };  // cls = indice in classNames_, 0 = non interessa
    std::vector<Slot> slots_;
    std::vector<std::string> classNames_;
    std::unordered_map<u64, u32> vtToClass_;
    std::unordered_map<std::string, std::vector<u64>> live_;
    std::unordered_map<u64, u64> vtOf_;
};
