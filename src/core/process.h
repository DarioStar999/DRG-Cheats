#pragma once
// Accesso esterno al processo di gioco (ReadProcessMemory / WriteProcessMemory).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using i32 = int32_t;

struct MemError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

inline bool plausiblePtr(u64 p) { return p > 0x10000 && p < 0x7FFFFFFF0000ull && (p & 7) == 0; }

struct Section {
    u32 rva = 0, size = 0;
    bool writable = false, executable = false;
};

class Process {
public:
    static constexpr const wchar_t* kExe = L"PUKEY_GODDESS_SHOT_TRICK-Win64-Shipping.exe";

    Process() = default;
    ~Process() { close(); }
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    static u32 findPid();
    void open(u32 pid);  // lancia MemError
    void close();
    bool alive() const;

    bool tryRead(u64 a, void* out, size_t n) const;
    void read(u64 a, void* out, size_t n) const;
    void write(u64 a, const void* in, size_t n) const;
    template <class T> T get(u64 a) const { T v{}; read(a, &v, sizeof v); return v; }
    template <class T> bool tryGet(u64 a, T& v) const { return tryRead(a, &v, sizeof v); }
    template <class T> void put(u64 a, T v) const { write(a, &v, sizeof v); }

    bool inModule(u64 a) const { return a >= base && a < base + imageSize; }
    bool inCode(u64 a) const;

    HANDLE h = nullptr;
    u32 pid = 0;
    u64 base = 0;
    u32 imageSize = 0, timeStamp = 0;
    std::string fileVersion;  // dalla risorsa VERSIONINFO dell'exe
    std::vector<Section> sections;

private:
    void parseHeaders();
    void readFileVersion();
};
