#include "process.h"

#include <psapi.h>
#include <tlhelp32.h>

static std::string winErr(const char* what) {
    return std::string(what) + " (Win32 " + std::to_string(GetLastError()) + ")";
}

u32 Process::findPid() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof pe;
    u32 pid = 0;
    for (BOOL ok = Process32FirstW(snap, &pe); ok && !pid; ok = Process32NextW(snap, &pe))
        if (_wcsicmp(pe.szExeFile, kExe) == 0) pid = pe.th32ProcessID;
    CloseHandle(snap);
    return pid;
}

void Process::open(u32 id) {
    close();
    // solo i diritti che servono, niente PROCESS_ALL_ACCESS
    h = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION |
                        PROCESS_QUERY_INFORMATION | SYNCHRONIZE, FALSE, id);
    if (!h) throw MemError(winErr("OpenProcess: run as administrator?"));
    pid = id;
    HMODULE mod = nullptr;
    DWORD need = 0;
    if (!EnumProcessModulesEx(h, &mod, sizeof mod, &need, LIST_MODULES_64BIT) || !mod) {
        std::string e = winErr("EnumProcessModules");
        close();
        throw MemError(e);
    }
    base = reinterpret_cast<u64>(mod);  // il primo modulo e' sempre l'exe
    try {
        parseHeaders();
    } catch (...) {
        close();
        throw;
    }
    readFileVersion();
}

void Process::close() {
    if (h) CloseHandle(h);
    h = nullptr;
    pid = 0;
    base = 0;
    imageSize = timeStamp = 0;
    fileVersion.clear();
    sections.clear();
}

bool Process::alive() const { return h && WaitForSingleObject(h, 0) == WAIT_TIMEOUT; }

bool Process::tryRead(u64 a, void* out, size_t n) const {
    SIZE_T got = 0;
    return ReadProcessMemory(h, reinterpret_cast<LPCVOID>(a), out, n, &got) && got == n;
}

void Process::read(u64 a, void* out, size_t n) const {
    if (!tryRead(a, out, n)) throw MemError("read failed");
}

void Process::write(u64 a, const void* in, size_t n) const {
    SIZE_T put = 0;
    if (!WriteProcessMemory(h, reinterpret_cast<LPVOID>(a), in, n, &put) || put != n)
        throw MemError("write failed");
}

bool Process::inCode(u64 a) const {
    if (!inModule(a)) return false;
    u64 r = a - base;
    for (auto& s : sections)
        if (s.executable && r >= s.rva && r < u64(s.rva) + s.size) return true;
    return false;
}

void Process::parseHeaders() {
    auto dos = get<IMAGE_DOS_HEADER>(base);
    if (dos.e_magic != IMAGE_DOS_SIGNATURE) throw MemError("invalid PE image");
    auto nt = get<IMAGE_NT_HEADERS64>(base + dos.e_lfanew);
    if (nt.Signature != IMAGE_NT_SIGNATURE) throw MemError("invalid PE image");
    imageSize = nt.OptionalHeader.SizeOfImage;
    timeStamp = nt.FileHeader.TimeDateStamp;
    u64 sec = base + dos.e_lfanew + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) +
              nt.FileHeader.SizeOfOptionalHeader;
    for (int i = 0; i < nt.FileHeader.NumberOfSections; i++) {
        auto s = get<IMAGE_SECTION_HEADER>(sec + i * sizeof(IMAGE_SECTION_HEADER));
        sections.push_back({s.VirtualAddress, s.Misc.VirtualSize,
                            (s.Characteristics & IMAGE_SCN_MEM_WRITE) != 0,
                            (s.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0});
    }
}

void Process::readFileVersion() {
    fileVersion = "?";
    wchar_t path[1024];
    DWORD n = 1024, dummy = 0;
    if (!QueryFullProcessImageNameW(h, 0, path, &n)) return;
    DWORD size = GetFileVersionInfoSizeW(path, &dummy);
    if (!size) return;
    std::vector<u8> buf(size);
    VS_FIXEDFILEINFO* fi = nullptr;
    UINT len = 0;
    if (!GetFileVersionInfoW(path, 0, size, buf.data()) ||
        !VerQueryValueW(buf.data(), L"\\", reinterpret_cast<void**>(&fi), &len) || !fi)
        return;
    fileVersion = std::to_string(HIWORD(fi->dwFileVersionMS)) + "." +
                  std::to_string(LOWORD(fi->dwFileVersionMS)) + "." +
                  std::to_string(HIWORD(fi->dwFileVersionLS)) + "." +
                  std::to_string(LOWORD(fi->dwFileVersionLS));
}
