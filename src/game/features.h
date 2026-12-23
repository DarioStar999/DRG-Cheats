#pragma once
// Catalogo delle funzioni del menu e motore che le esegue.
#include <atomic>
#include <deque>
#include <mutex>
#include <thread>

#include "game.h"

enum class Cat { Femme, Player, Progress, Match, Glasses, Rules, Explore, World, Tricks, Fun, Hard, Style, Combo, Count };
enum class Kind {
    Action,       // pulsante
    Value,        // campo numerico + Applica
    Toggle,       // interruttore
    ToggleValue,  // interruttore con un numero regolabile
};

class Engine;

struct Feature {
    std::string id;
    Cat cat;
    Kind kind;
    const char *it, *en;    // nome
    const char *itD, *enD;  // descrizione
    double def = 0, min = 0, max = 0, step = 1;
    std::vector<std::string> needs;                   // "Classe.Campo" o "Classe.Funzione()"
    std::function<void(Engine&, double)> run;         // Action/Value: esegue. Toggle: all'accensione
    std::function<void(Engine&, double)> tick;        // Toggle: ogni 100 ms finche' e' acceso
    std::function<double(Engine&)> read;              // valore attuale, da mostrare
    bool slow = false;                                // tick che chiama il gioco: non deve fermare i blocchi
    std::function<void(Engine&)> stop;                // Toggle: spegnimento, oltre al ripristino
};

struct DrinkerView { bool present = false, busted = false; int cur = 0, max = 0, tp = 0; };
struct GlassView { int alcohol = 0, tp = 0, id = 0; bool known = false; };

// Copia dello stato per la GUI: la GUI non tocca mai la memoria del gioco.
struct Snapshot {
    Game::Status status = Game::Status::NoGame;
    std::string detail, build, key;
    Profile::Source source = Profile::Source::None;
    u32 pid = 0;
    size_t fields = 0, functions = 0, missing = 0;
    bool calls = false, hasProgress = false, inMatch = false;
    int coins = 0, lp = 0, maxLp = 0, level = 0, xp = 0, alcoholMax = 0, round = 0, turn = 0, gauge = 0, gaugeMax = 0;
    DrinkerView femme, player;
    std::vector<GlassView> glasses;
    struct F { bool on = false, available = false, hasValue = false; double value = 0; };
    std::vector<F> f;  // stesso ordine di Engine::features()
};

struct LogLine { std::string text; bool error; };

class Engine {
public:
    Engine();
    ~Engine();

    const std::vector<Feature>& features() const { return list_; }
    int find(const std::string& id) const;

    // chiamabili da qualunque thread
    void trigger(int index, double value);       // Action / Value
    void setToggle(int index, bool on, double value);
    void panic();                                // spegne tutto e ripristina i valori originali
    void resolveAgain();
    Snapshot snapshot();
    std::deque<LogLine> logs(u64* serial = nullptr);
    std::atomic<bool> italian{true};

    // Un giro del motore; start() lo fa girare in un thread, la CLI lo chiama a mano.
    void step();
    void start();
    void shutdown();

    // --- usate dalle funzioni (solo thread del motore) ---------------------------
    Game game;
    void hold(u64 obj, const std::string& field, double v);  // scrive ricordando l'originale
    double original(u64 obj, const std::string& field);     // valore prima di hold()
    bool held(u64 obj, const std::string& field);
    void setCoins(int v);
    void setAlcohol(u64 comp, int v, bool clamp = true);
    void need(u64 obj, const char* it, const char* en) const;  // lancia se l'oggetto non c'e'
    double& memo(u64 obj, double init);       // memoria dell'interruttore, separata per oggetto
    bool isOn(int index) const { return st_[index].on; }
    void say(const std::string& it, const std::string& en, bool err = false);

private:
    struct Orig { u64 vt; u32 size; u64 bytes; };
    struct State { bool on = false; double value = 0; std::map<u64, std::pair<u64, Orig>> orig; std::map<u64, double> memo; std::string lastErr; };
    void build();
    void buildMore();  // catalog_more.cpp
    void ticks(bool slow = false);
    void turnOff(int i);
    void publish();
    bool available(const Feature& f);
    void push(std::function<void()> fn);

    std::vector<Feature> list_;
    std::vector<State> st_;
    int current_ = -1;
    bool inTicks_ = false;
    std::mutex qm_, sm_, lm_;
    std::deque<std::function<void()>> queue_;
    Snapshot snap_;
    std::deque<LogLine> log_;
    u64 logSerial_ = 0;
    ULONGLONG nextTick_ = 0, nextSlow_ = 0, nextPub_ = 0;
    std::atomic<bool> run_{false};
    std::thread th_;
};
