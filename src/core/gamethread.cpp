#include "gamethread.h"

#include <tlhelp32.h>

namespace {
constexpr u64 kFlag = 0x00, kRet = 0x08, kCode = 0x100, kParams = 0x2000, kSize = 0x3000;

struct FindWnd { u32 pid; DWORD tid; bool titled; };

BOOL CALLBACK onWindow(HWND w, LPARAM l) {
    auto* f = reinterpret_cast<FindWnd*>(l);
    DWORD pid = 0, tid = GetWindowThreadProcessId(w, &pid);
    if (pid != f->pid || !IsWindowVisible(w)) return TRUE;
    bool titled = GetWindowTextLengthW(w) > 0;
    if (!f->tid || (titled && !f->titled)) { f->tid = tid; f->titled = titled; }
    return TRUE;
}

struct Asm {
    std::vector<u8> b;
    Asm& raw(std::initializer_list<int> v) { for (int x : v) b.push_back(u8(x)); return *this; }
    Asm& imm(u64 v) { for (int i = 0; i < 8; i++) b.push_back(u8(v >> (i * 8))); return *this; }
};

std::vector<u8> buildStub(u64 cave, const std::vector<GameThread::Call>& calls, u64 rip) {
    static const int kXmm[6] = {0x04, 0x4C, 0x54, 0x5C, 0x64, 0x6C};
    Asm a;
    a.raw({0x9C, 0x50, 0x51, 0x52, 0x53});                          // pushfq; push rax rcx rdx rbx
    a.raw({0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53});        // push r8..r11
    a.raw({0x48, 0x89, 0xE3, 0x48, 0x83, 0xEC, 0x60, 0xFC});        // mov rbx,rsp; sub rsp,60h; cld
    auto xmm = [&](int op) {
        for (int i = 0; i < 6; i++) {
            a.raw({0xF3, 0x0F, op, kXmm[i], 0x24});
            if (i) a.raw({i * 0x10});
        }
    };
    xmm(0x7F);                                                      // salva xmm0-5
    a.raw({0x48, 0x83, 0xE4, 0xF0, 0x48, 0x83, 0xEC, 0x20});        // and rsp,-16; sub rsp,20h
    static const int kReg[4][2] = {{0x48, 0xB9}, {0x48, 0xBA}, {0x49, 0xB8}, {0x49, 0xB9}};
    for (auto& c : calls) {
        for (size_t i = 0; i < c.args.size(); i++) a.raw({kReg[i][0], kReg[i][1]}).imm(c.args[i]);
        a.raw({0x48, 0xB8}).imm(c.target).raw({0xFF, 0xD0});        // mov rax,target; call rax
    }
    a.raw({0x48, 0xBA}).imm(cave + kRet).raw({0x48, 0x89, 0x02});   // [ret] = rax
    a.raw({0x48, 0x8D, 0x63, 0xA0});                                // lea rsp,[rbx-60h]
    xmm(0x6F);
    a.raw({0x48, 0xBA}).imm(cave + kFlag).raw({0xC7, 0x02, 1, 0, 0, 0});  // [flag] = 1
    a.raw({0x48, 0x89, 0xDC});                                      // mov rsp,rbx
    a.raw({0x41, 0x5B, 0x41, 0x5A, 0x41, 0x59, 0x41, 0x58});        // pop r11..r8
    a.raw({0x5B, 0x5A, 0x59, 0x58, 0x9D});                          // pop rbx rdx rcx rax; popfq
    a.raw({0xFF, 0x25, 0, 0, 0, 0}).imm(rip);                       // jmp [rip]
    return a.b;
}
}  // namespace

void GameThread::attach() {
    if (thread_ && WaitForSingleObject(thread_, 0) == WAIT_TIMEOUT) return;
    if (thread_) CloseHandle(thread_);
    thread_ = nullptr;
    FindWnd f{p_.pid, 0, false};
    EnumWindows(onWindow, reinterpret_cast<LPARAM>(&f));
    if (!f.tid) throw MemError("game window not found");
    thread_ = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT |
                             THREAD_QUERY_INFORMATION | SYNCHRONIZE, FALSE, f.tid);
    if (!thread_) throw MemError("OpenThread failed");

    idle_.clear();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, p_.pid);
    if (snap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W me{};
        me.dwSize = sizeof me;
        for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me))
            if (!_wcsicmp(me.szModule, L"user32.dll") || !_wcsicmp(me.szModule, L"win32u.dll"))
                idle_.push_back({u64(me.modBaseAddr), u64(me.modBaseAddr) + me.modBaseSize});
        CloseHandle(snap);
    }
}

bool GameThread::idleAt(u64 rip) const {
    for (auto& r : idle_) if (rip >= r.first && rip < r.second) return true;
    return false;
}

u64 GameThread::paramBuffer() {
    if (!cave_) {
        cave_ = u64(VirtualAllocEx(p_.h, nullptr, kSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        if (!cave_) throw MemError("VirtualAllocEx failed");
    }
    // finche' uno stub precedente e' in volo i suoi parametri non si toccano
    if (pending_ && p_.get<u32>(cave_ + kFlag) != 1) throw MemError("previous call still running");
    pending_ = false;
    return cave_ + kParams;
}

u64 GameThread::run(const std::vector<Call>& calls, u32 timeoutMs) {
    if (calls.empty() || calls.size() > kMaxCalls) throw MemError("invalid call batch");
    for (auto& c : calls) {
        if (c.args.size() > 4) throw MemError("too many arguments");
        if (!p_.inCode(c.target)) throw MemError("target outside game code");
    }
    attach();
    paramBuffer();
    p_.put<u32>(cave_ + kFlag, 0);

    alignas(16) CONTEXT ctx;
    ULONGLONG end = GetTickCount64() + timeoutMs;
    for (bool started = false; !started;) {
        if (SuspendThread(thread_) == DWORD(-1)) throw MemError("SuspendThread failed");
        const char* err = nullptr;
        try {
            ctx.ContextFlags = CONTEXT_CONTROL;
            if (!GetThreadContext(thread_, &ctx)) {
                err = "GetThreadContext failed";
            } else if (idleAt(ctx.Rip)) {
                auto code = buildStub(cave_, calls, ctx.Rip);
                p_.write(cave_ + kCode, code.data(), code.size());
                FlushInstructionCache(p_.h, LPCVOID(cave_ + kCode), code.size());
                ctx.Rip = cave_ + kCode;
                ctx.ContextFlags = CONTEXT_CONTROL;
                if (SetThreadContext(thread_, &ctx)) started = pending_ = true;
                else err = "SetThreadContext failed";
            }
        } catch (const MemError&) {
            err = "cannot write stub";
        }
        ResumeThread(thread_);  // sempre, qualunque cosa sia successa sopra
        if (err) throw MemError(err);
        if (started) break;
        if (GetTickCount64() >= end) throw MemError("game thread busy, try again");
        if (onWait) onWait();
        Sleep(1);
    }

    end = GetTickCount64() + timeoutMs;
    while (p_.get<u32>(cave_ + kFlag) != 1) {
        if (GetTickCount64() >= end) throw MemError("call started but did not finish");
        if (onWait) onWait();
        Sleep(1);
    }
    pending_ = false;
    return p_.get<u64>(cave_ + kRet);
}

void GameThread::close() {
    if (cave_ && p_.h) {
        u32 flag = 0;
        // con uno stub ancora in volo e' meglio perdere 12 KB che far saltare il gioco
        if (!pending_ || (p_.tryGet(cave_ + kFlag, flag) && flag == 1)) {
            Sleep(20);  // lo stub alza il flag poco prima di uscire
            VirtualFreeEx(p_.h, LPVOID(cave_), 0, MEM_RELEASE);
        }
    }
    cave_ = 0;
    pending_ = false;
    if (thread_) CloseHandle(thread_);
    thread_ = nullptr;
}
