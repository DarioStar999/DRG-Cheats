// Finto gioco: riproduce in memoria le strutture di Unreal che il menu legge (GUObjectArray,
// FNamePool, UClass, FProperty, UFunction, ProcessEvent) con offset DIVERSI da quelli della build
// nota. Serve a provare reflection, freeze, ripristino e chiamate sul game thread senza il gioco.
// Uso: fakegame [spostamento dei campi, default 24]. Lo stato reale finisce in fakegame.txt.
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

using u8 = uint8_t; using u16 = uint16_t; using u32 = uint32_t; using u64 = uint64_t;
struct ClassDef { const char* name; u32 vtable; };
struct FieldDef { const char* name; char type; u32 offset; };
#include "../src/core/schema.inc"

// ---- globali "del gioco", nella sezione .data come nell'originale
struct { void** chunks; int num, max, count; } gObjects;
struct { u64 lock; u32 block, cursor; u8* blocks[8192]; } gNames;
u64 gVt[64][0x80];

static u32 kShift = 24;
static const u32 kPE = 0x4D, kFlags = 0xB4;  // indice di ProcessEvent, FunctionFlags

static u32 fname(const std::string& s) {
    struct Less { bool operator()(const std::string& a, const std::string& b) const { return _stricmp(a.c_str(), b.c_str()) < 0; } };
    static std::map<std::string, u32, Less> known;  // come gli FName veri: vince la prima grafia registrata
    auto it = known.find(s);
    if (it != known.end()) return it->second;
    if (!gNames.blocks[0]) gNames.blocks[0] = (u8*)VirtualAlloc(nullptr, 0x20000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    u32 need = u32((2 + s.size() + 1) & ~size_t(1));
    if (gNames.cursor + need > 0x20000) {
        gNames.blocks[++gNames.block] = (u8*)VirtualAlloc(nullptr, 0x20000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        gNames.cursor = 0;
    }
    u8* e = gNames.blocks[gNames.block] + gNames.cursor;
    *(u16*)e = u16(s.size() << 6);
    memcpy(e + 2, s.data(), s.size());
    u32 id = gNames.block << 16 | gNames.cursor / 2;
    gNames.cursor += need;
    return known[s] = id;
}

using O = u8*;
template <class T> static T& at(O o, u32 off) { return *(T*)(o + off); }

static O make(u64* vt, O cls, const std::string& name, O outer, u32 flags = 0, size_t size = 0x900) {
    if (name.find("PlayerCameraManager") != std::string::npos) size = 0x2C00;
    O o = (O)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    int i = gObjects.num++;
    at<u64>(o, 0) = (u64)vt; at<u32>(o, 8) = flags; at<int>(o, 0xC) = i;
    at<O>(o, 0x10) = cls; at<u32>(o, 0x18) = fname(name); at<O>(o, 0x20) = outer;
    u8*& chunk = (u8*&)gObjects.chunks[i / 65536];
    if (!chunk) { chunk = (u8*)VirtualAlloc(nullptr, 65536 * 0x18, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); gObjects.count++; }
    *(O*)(chunk + (i % 65536) * 0x18 + 8) = o;
    return o;
}

struct Fn { std::map<std::string, u32> p; std::function<void(O, u8*)> body; };
static std::map<O, Fn> gFuncs;
static std::string gCalls;
static DWORD gMain;

extern "C" void fakeProcessEvent(O obj, O func, u8* params) {
    auto it = gFuncs.find(func);
    if (it == gFuncs.end() || GetCurrentThreadId() != gMain) { gCalls += "BAD "; return; }
    if (gCalls.size() > 60000) gCalls = (gCalls.find("BAD") != std::string::npos ? "BAD " : "") + gCalls.substr(50000);
    it->second.body(obj, params);
}
// contiene gli stessi due test su FunctionFlags che il menu cerca nel codice vero
__asm__(".globl fakePE\nfakePE:\n testl $0x400, 0xB4(%rdx)\n testl $0x400000, 0xB4(%rdx)\n jmp fakeProcessEvent\n");
extern "C" void fakePE();
static void nop() {}

static O gClass, gFunction, gStruct, gPackage, gPkg, gTransient;
static std::map<std::string, O> gCls;
static std::map<std::string, u64*> gVtOf;
static std::map<std::string, u32> gOff;

static void property(O owner, const char* type, const std::string& name, u32 off) {
    static std::map<std::string, u8*> types;
    u8*& t = types[type];
    if (!t) { t = (u8*)calloc(1, 0x40); *(u32*)t = fname(type); }
    O f = (O)calloc(1, 0x80);
    at<u8*>(f, 0x8) = t; at<O>(f, 0x10) = owner; at<u32>(f, 0x20) = fname(name); at<u32>(f, 0x44) = off;
    O* link = &at<O>(owner, 0x50);
    while (*link) link = &at<O>(*link, 0x18);
    *link = f;
}

static const char* typeName(char t) {
    switch (t) {
        case 'i': return "IntProperty"; case 'f': return "FloatProperty"; case 'b': return "BoolProperty";
        case 'o': return "ObjectProperty"; case 'a': return "ArrayProperty"; case 'n': return "NameProperty";
        case 'd': return "DoubleProperty"; case 'v': case 'c': return "StructProperty"; default: return "EnumProperty";
    }
}

template <class T> static T& F(O o, const char* field) {
    auto it = gOff.find(field);
    if (it == gOff.end()) { printf("fakegame: %s?\n", field); ExitProcess(9); }
    return at<T>(o, it->second);
}
#define I(o, f) F<int>(o, f)

// firma: "Classe.Funzione", "i:Nome b:Nome ..."; sizeof 4/1/8 e allineamento come in UE
static void function(const char* full, const char* sig, std::function<void(O, u8*, std::map<std::string, u32>&)> body) {
    std::string s = full;
    size_t d = s.find('.');
    O f = make(gVt[1], gFunction, s.substr(d + 1), gCls[s.substr(0, d)]);
    at<u32>(f, kFlags) = 0x400;
    Fn fn;
    u32 off = 0;
    std::string x = sig;
    for (size_t i = 0; i < x.size();) {
        size_t e = x.find(' ', i); if (e == std::string::npos) e = x.size();
        char t = x[i]; std::string n = x.substr(i + 2, e - i - 2);
        u32 sz = t == 'b' || t == 'y' ? 1 : t == 'o' || t == 'n' ? 8 : t == 'v' ? 24 : t == 'c' ? 16 : 4, al = t == 'v' ? 8 : t == 'c' ? 4 : sz;
        off = (off + al - 1) & ~(al - 1);
        property(f, typeName(t), n, off);
        fn.p[n] = off; off += sz; i = e + 1;
    }
    std::string nm = s;
    fn.body = [=](O o, u8* p) mutable { gCalls += nm.substr(nm.find('.') + 1) + " "; body(o, p, const_cast<std::map<std::string, u32>&>(gFuncs[f].p)); };
    gFuncs[f] = fn;
}

static O inst(const char* cls, O outer, const char* name = nullptr) {
    return make(gVtOf[cls], gCls[cls], name ? name : (std::string(cls) + "_0").c_str(), outer);
}

static LRESULT CALLBACK wnd(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcW(w, m, a, b);
}

int main(int argc, char** argv) {
    if (argc > 1) kShift = atoi(argv[1]);
    gMain = GetCurrentThreadId();
    gObjects.chunks = (void**)calloc(64, 8);
    gObjects.max = 64 * 65536;
    fname("None"); fname("ByteProperty");
    for (auto n : {"vector", "x", "Y", "pitch", "doubleproperty", "scriptstruct", "function", "currentcoins", "bcs_board", "getcoin", "returnvalue", "default__object", "package", "intproperty", "actor"}) fname(n);
    for (auto& v : gVt) for (auto& e : v) e = (u64)&nop;
    for (auto& v : gVt) v[kPE] = (u64)&fakePE;

    // metaclassi
    gPackage = make(gVt[1], nullptr, "Package", nullptr);
    gClass = make(gVt[1], nullptr, "Class", nullptr);
    at<O>(gClass, 0x10) = gClass; at<O>(gPackage, 0x10) = gClass;
    gFunction = make(gVt[1], gClass, "Function", nullptr);
    gStruct = make(gVt[1], gClass, "ScriptStruct", nullptr);
    O object = make(gVt[1], gClass, "Object", nullptr);
    make(gVt[0], object, "Default__Object", nullptr, 0x10);
    gPkg = make(gVt[1], gPackage, "/Script/Bacchus", nullptr);
    gTransient = make(gVt[1], gPackage, "/Engine/Transient", nullptr);
    for (int i = 0; i < 40000; i++) make(gVt[1], object, "Filler_" + std::to_string(i), gPkg, 0, 0x40);
    O v = make(gVt[1], gStruct, "Vector", gPkg), r = make(gVt[1], gStruct, "Rotator", gPkg);
    int k = 0;
    for (auto n : {"X", "Y", "Z"}) property(v, "DoubleProperty", n, 8 * k++);
    k = 0;
    if (!getenv("FAKE_BROKEN")) for (auto n : {"Pitch", "Yaw", "Roll"}) property(r, "DoubleProperty", n, 8 * k++);

    // classi del gioco, dallo stesso schema ma con campi spostati
    int vi = 2;
    for (auto& c : kClasses) {
        gVtOf[c.name] = gVt[vi++];
        gCls[c.name] = make(gVt[1], gClass, std::string("BCS_") + c.name, gPkg);
    }
    for (auto n : {"Actor", "WorldSettings", "Character", "CharacterMovementComponent", "PlayerCameraManager"}) gCls[std::string("@") + n] = make(gVt[1], gClass, n, gPkg);
    gCls["BP_Board_C"] = make(gVt[1], gClass, "BP_Board_C", gPkg);
    u32 engineOff = 0x4A0;
    bool renamed = argc > 2;  // simula un campo sparito dopo un update
    for (auto& f : kFields) {
        std::string n = f.name;
        size_t d = n.find('.');
        if (n[0] == '!') continue;
        gOff[n] = n[0] == '@' ? (f.offset ? f.offset : (engineOff += 8)) : f.offset + kShift;
        property(gCls[n.substr(0, d)], typeName(f.type), renamed && n == "SaveGame.Coins" ? "Money" : n.substr(d + 1), gOff[n]);
    }
    for (auto& c : kClasses) make(gVtOf[c.name], gCls[c.name], std::string("Default__BCS_") + c.name, gPkg, 0x10);

    // mondo
    O world = make(gVt[1], object, "World", gPkg), level = make(gVt[1], object, "Level", world), dead = make(gVt[1], object, "LevelUnloaded", nullptr);
    auto drinker = [&](const char* cls, O lvl, int cur, int mx) {
        O a = inst(cls, lvl), c = inst("DrinkerStatusComponent", a);
        F<O>(a, "Drinker.DrinkerStatus") = c;
        F<float>(a, "@Actor.CustomTimeDilation") = 1;
        I(c, "DrinkerStatusComponent.AlcoholCurrent") = cur; I(c, "DrinkerStatusComponent.AlcoholMax") = mx;
        F<float>(c, "DrinkerStatusComponent.AlcoholCurrentPercent") = float(cur) / mx;
        return a;
    };
    O femme = drinker("Drinker_Bartender", level, 31, 79);
    drinker("Drinker_Bartender", dead, 1, 10);
    O player = drinker("Drinker_Player", level, 12, 48);
    O fc = F<O>(femme, "Drinker.DrinkerStatus"), pc = F<O>(player, "Drinker.DrinkerStatus");
    O gi = make(gVt[1], object, "GameInstance", nullptr);
    O pp = inst("PlayerProgressSubsystem", gi), sv = inst("SaveGame", gi), mg = inst("MainGameSubsystem", world);
    O ru = inst("MainGameRuleDataAsset", gPkg), sr = inst("SearchModeSubsystem", world), us = inst("GameUserSettings", gTransient);
#define ST_ "DrinkerStatusComponent."
#define PP "PlayerProgressSubsystem."
#define ST "DrinkerStatusComponent."
#define RU "MainGameRuleDataAsset."
    F<O>(pp, PP "SaveData") = sv; F<O>(pp, PP "MainGameRule") = ru; F<O>(mg, "MainGameSubsystem.MainGameRule") = ru;
    F<O>(mg, "MainGameSubsystem.Player") = player; F<O>(mg, "MainGameSubsystem.Bartender") = femme;
    for (auto [f, x] : std::map<const char*, int>{{PP "CurrentCoins", 849}, {PP "CurrentLP", 2}, {PP "CurrentMaxLP", 3}, {PP "CurrentPlayerLevel", 15}, {PP "CurrentTotalXP", 843}, {PP "CurrentAlcoholMax", 29}, {PP "CurrentRound", 1}, {PP "ClearedRound", 16}}) I(pp, f) = x;
    I(ru, RU "MaxCoins") = 99999; I(ru, RU "FamRuleGaugeMax") = 10; I(ru, RU "OverkillAlcoholMargin") = 5; F<float>(ru, RU "TripDeathChance") = 0.25f;
    F<float>(mg, "MainGameSubsystem.CoinGainedMultiplier") = F<float>(mg, "MainGameSubsystem.CoinUsedMultiplier") = F<float>(mg, "MainGameSubsystem.FamCoinGainedMultiplier") = 1;
    I(mg, "MainGameSubsystem.FamRuleGauge") = 4; I(mg, "MainGameSubsystem.CurrentTurn") = 3;
    I(sr, "SearchModeSubsystem.CurrentCanSearchCount") = 3; F<u8>(us, "GameUserSettings.bSpecialScreenEffect") = 1;
    O ws = inst("WorldSettings", level); F<float>(ws, "@WorldSettings.TimeDilation") = 1;
    O walker = inst("SearchModeCharacter", level), move = make(gVt[1], gCls["@CharacterMovementComponent"], "CharMoveComp", walker);
    F<float>(walker, "@Actor.CustomTimeDilation") = 1; F<O>(walker, "@Character.CharacterMovement") = move;
    F<float>(move, "@CharacterMovementComponent.GravityScale") = 1; F<float>(move, "@CharacterMovementComponent.MaxWalkSpeed") = 600;
    O cam = inst("GameplayCamerasPlayerCameraManager", level); F<float>(cam, "GameplayCamerasPlayerCameraManager.SearchCameraFOVOverride") = 90;
    inst("Board", level); inst("AudioSubsystem", gi); inst("AudioDirector_MainGame", level); inst("NegaPulseSubsystem", world); inst("InteractObject_Rabbit", level); inst("InteractObject", level);
    O ai = inst("BartenderSelectGlassAlgorithmDataAsset", gPkg), fs = inst("FamSkillItemDataAsset", gPkg), ip = inst("InteractPointDataAsset", gPkg);
    F<float>(ai, "BartenderSelectGlassAlgorithmDataAsset.AmarettoPickChance") = 0.5f; I(fs, "FamSkillItemDataAsset.RequiredFamAlcoholPercent") = 30; F<u8>(ip, "InteractPointDataAsset.bIsSpendSearchCost") = 1;
    I(fc, ST_ "DefaultAlcoholMax") = 79; I(pc, ST_ "DefaultAlcoholMax") = 48; I(fc, ST_ "LevelUpThreshold") = I(pc, ST_ "LevelUpThreshold") = 20;
    struct V3 { double x, y, z; };
    static std::map<O, V3> scale, rot; static std::map<O, bool> hidden; static int added = 0, tricksAdded = 0, handed = 0, bursts = 0, hops = 0, flying = 0; static float fade = 0;
    auto get3 = [](std::map<O, V3>& m, O o, double d) -> V3& { return m.emplace(o, V3{d, d, d}).first->second; };
    inst("DrunkEffectPostProcess", level); inst("GamePhaseSubsystem", world); O souls = inst("SoulSubsystem", gi);
    std::vector<O> drinks, tricks;
    for (int i = 0; i < 90; i++) {
        O d = inst("DrinkDataAsset", i == 89 ? gTransient : gPkg); drinks.push_back(d);
        F<u8>(d, "DrinkDataAsset.bIsEnabled") = i % 9 != 0; I(d, "DrinkDataAsset.DrinkID") = i; I(d, "DrinkDataAsset.Alcohol") = I(d, "DrinkDataAsset.FinalAlcohol") = 1 + i % 13; I(d, "DrinkDataAsset.TP") = i % 5; F<u8>(d, "DrinkDataAsset.bIsSpecial") = i % 4 == 0;
    }
    for (int i = 0; i < 6; i++) { O g = inst("Glass", level); F<O>(g, "Glass.DrinkData") = drinks[i * 7 + 3]; F<u8>(g, "Glass.bIsKnownToBartender") = 1; F<u8>(g, "Glass.bIsKnownToPlayer") = i == 1; }
    for (int i = 0; i < 8; i++) { O t = inst("SkillItemDataAsset", gPkg); tricks.push_back(t); I(t, "SkillItemDataAsset.SkillItemID") = 100 + i; I(t, "SkillItemDataAsset.RequiredAlcohol") = 10; F<u8>(t, "SkillItemDataAsset.bIsSealed") = i == 2; F<u8>(t, "SkillItemDataAsset.bIsEnabled") = i < 6; F<u8>(t, "SkillItemDataAsset.bIsSpecial") = i % 3 == 1; I(t, "SkillItemDataAsset.RandomDrawRate") = 10 * (i + 1); }
    at<O>(pp, gOff[PP "CurrentSkillItems"]) = (O)tricks.data(); at<int>(pp, gOff[PP "CurrentSkillItems"] + 8) = 8;
    for (int i = 0; i < 20; i++) { O s = inst("SoulDataAsset", gPkg); F<u8>(s, "SoulDataAsset.bIsEnabled") = 1; F<u32>(s, "SoulDataAsset.SoulID") = fname("Soul_" + std::to_string(i)); I(s, "SoulDataAsset.RequiredCoin") = 50; }
    for (int i = 0; i < 4; i++) { O s = inst("KeyItemDataAsset", gPkg); F<u8>(s, "KeyItemDataAsset.bIsEnabled") = 1; F<u32>(s, "KeyItemDataAsset.KeyItemID") = fname("Key_" + std::to_string(i)); }
    O gl = inst("GameLevelDataAsset", gPkg); I(gl, "GameLevelDataAsset.RerollCostBase") = 20;
    O np = inst("NegaPulseDataAsset", gPkg); F<u8>(np, "NegaPulseDataAsset.bEnabled") = 1;
    int unlocked = 0, ranked = 0, soulsGot = 0, keys = 0; bool saved = false;

    // funzioni
    using P = std::map<std::string, u32>&;
    auto setter = [&](const char* fn, const char* param, const char* field) {
        std::string pn = param, fl = field;
        function(fn, (std::string("i:") + param).c_str(), [=](O o, u8* p, P m) { I(o, fl.c_str()) = *(int*)(p + m[pn]); });
    };
    setter(PP "SetLP", "NewLP", PP "CurrentLP"); setter(PP "SetPlayerLevel", "Value", PP "CurrentPlayerLevel");
    setter(PP "SetCoin", "NewCoin", PP "CurrentCoins"); setter(PP "SetAlcoholMax", "NewAlcoholMax", PP "CurrentAlcoholMax");
    setter(PP "SetCurrentRoundIndex", "NewRoundIndex", PP "CurrentRound"); setter(PP "SetClearedRoundIndex", "NewClearRoundIndex", PP "ClearedRound");
    setter(PP "SetCurrentGameLevel", "NewGameLevel", PP "CurrentGameLevel"); setter(PP "SetCurrentLevelWinCount", "NewLevelWinCount", PP "CurrentLevelWinCount");
    setter(ST "SetAlcoholMax", "Value", ST "AlcoholMax"); setter(ST "SetTotalTP", "Value", ST "TotalTP");
    function(PP "GetCoin", "i:ReturnValue", [](O o, u8* p, P m) { *(int*)(p + m["ReturnValue"]) = I(o, PP "CurrentCoins"); });
    function(PP "GetMaxPlayerLevel", "i:ReturnValue", [](O, u8* p, P m) { *(int*)(p + m["ReturnValue"]) = 40; });
    function(ST "SetCurrentAlcohol", "i:Value b:bShowChange", [](O o, u8* p, P m) {
        int x = *(int*)(p + m["Value"]), mx = I(o, ST "AlcoholMax");
        I(o, ST "AlcoholCurrent") = x; F<float>(o, ST "AlcoholCurrentPercent") = float(x) / mx; if (x >= mx) F<u8>(o, ST "bBusted") = 1; });
    function(ST "Bust", "", [](O o, u8*, P) { F<u8>(o, ST "bBusted") = 1; });
    function(ST "LevelUp", "", [](O o, u8*, P) { I(o, ST "Level")++; });
    function(PP "UnlockDrink", "o:Drink", [&](O, u8* p, P) { O d = *(O*)p; for (O x : drinks) if (x == d) unlocked++; });
    function(PP "RankUpSkill", "i:SkillItemID i:ReturnValue", [&](O, u8* p, P) { if (*(int*)p >= 100 && *(int*)p < 108) ranked++; });
    function(PP "AsyncSaveData", "b:ReturnValue", [&](O, u8* p, P) { saved = true; *p = 1; });
    function(PP "ChangeAllCurrentSkillItemsByRandom", "b:bUseRandomDrawRate", [](O, u8*, P) {});
    function("SoulSubsystem.AcquireSoul", "n:SoulID b:ReturnValue", [&](O o, u8*, P) { soulsGot += o == souls; });
    function("SoulSubsystem.GrantKeyItem", "n:KeyItemID b:ReturnValue", [&](O, u8*, P) { keys++; });
    function("DrinkDataAsset.ResetToDefault", "", [](O, u8*, P) {});
    function("Glass.OpenToPlayer", "b:bUseSkillEffect o:SkillEffectFlipbook", [](O o, u8*, P) { F<u8>(o, "Glass.bIsOpenedToPlayer") = F<u8>(o, "Glass.bIsKnownToPlayer") = 1; });
    function("Glass.CloseFromPlayer", "", [](O o, u8*, P) { F<u8>(o, "Glass.bIsOpenedToPlayer") = F<u8>(o, "Glass.bIsKnownToPlayer") = 0; });
    function("DrunkEffectPostProcess.ChobiSetDrunkEnabled", "b:bEnabled", [](O, u8* p, P) { gCalls += *p ? "on " : "off "; });
    for (auto n : {"MainGameSubsystem.ClearAllSkillItemSeals", "MainGameSubsystem.ClearAllSkillItemFaceDown", "MainGameSubsystem.SortDrinkDeck",
                   "SearchModeSubsystem.SkipNextSearchCostReduction", "SearchModeSubsystem.ForceEndSearch", "SearchModeSubsystem.RefreshSoulInteractPoints",
                   PP "ResetCurrentSkillItemsToInitial", PP "MarkAllUnlockedSkillItemsSeen"}) function(n, "", [](O, u8*, P) {});
    function("MainGameSubsystem.ShuffleDrinkDeck", "i:ShuffleCount", [](O, u8*, P) {});
    function("GameUserSettings.SetSearchFieldOfView", "i:Degrees", [](O, u8* p, P) { gCalls += std::to_string(*(int*)p) + " "; });
    function("GameUserSettings.SetSearchMoveSpeedPercent", "i:Percent", [](O, u8* p, P) { gCalls += std::to_string(*(int*)p) + " "; });

    // --- seconda parte del catalogo
    auto adder = [&](const char* fn, const char* param, const char* field) {
        std::string pn = param, fl = field;
        function(fn, (std::string("i:") + param).c_str(), [=](O o, u8* p, P m) { I(o, fl.c_str()) += *(int*)(p + m[pn]); });
    };
    adder(ST "AddCurrentAlcohol", "Value", ST "AlcoholCurrent"); adder(PP "AddCoin", "DeltaCoin", PP "CurrentCoins"); adder(PP "AddLP", "DeltaLP", PP "CurrentLP");
    adder(PP "AddPlayerLevel", "Value", PP "CurrentPlayerLevel"); adder(PP "AddAlcoholMax", "DeltaAlcoholMax", PP "CurrentAlcoholMax");
    adder("MainGameSubsystem.AddCurrentTurn", "Value", "MainGameSubsystem.CurrentTurn"); adder("MainGameSubsystem.AddFamRuleGauge", "Amount", "MainGameSubsystem.FamRuleGauge");
    function("@Actor.GetActorScale3D", "v:ReturnValue", [=](O o, u8* p, P m) { *(V3*)(p + m["ReturnValue"]) = get3(scale, o, 1); });
    function("@Actor.SetActorScale3D", "v:NewScale3D", [=](O o, u8* p, P m) { get3(scale, o, 1) = *(V3*)(p + m["NewScale3D"]); });
    function("@Actor.K2_GetActorRotation", "v:ReturnValue", [=](O o, u8* p, P m) { *(V3*)(p + m["ReturnValue"]) = get3(rot, o, 0); });
    function("@Actor.K2_SetActorRotation", "v:NewRotation b:bTeleportPhysics b:ReturnValue", [=](O o, u8* p, P m) { get3(rot, o, 0) = *(V3*)(p + m["NewRotation"]); });
    function("@Actor.K2_GetActorLocation", "v:ReturnValue", [](O, u8* p, P m) { *(V3*)(p + m["ReturnValue"]) = {10, 20, 30}; });
    function("@Actor.K2_TeleportTo", "v:DestLocation v:DestRotation b:ReturnValue", [](O, u8* p, P m) { V3 l = *(V3*)(p + m["DestLocation"]); gCalls += l.x == 10 && l.y == 20 && l.z == 30 ? "there " : "BAD "; });
    function("@Actor.SetActorHiddenInGame", "b:bNewHidden", [](O o, u8* p, P) { hidden[o] = *p; });
    function("@Actor.SetActorEnableCollision", "b:bNewActorEnableCollision", [](O, u8*, P) {});
    function("@Character.Jump", "", [](O, u8*, P) { hops++; });
    function("@Character.LaunchCharacter", "v:LaunchVelocity b:bXYOverride b:bZOverride", [](O, u8* p, P m) { gCalls += ((V3*)p)->z == 1500 && p[m["bZOverride"]] ? "up " : "BAD "; });
    function("@CharacterMovementComponent.SetMovementMode", "y:NewMovementMode y:NewCustomMode", [=](O o, u8* p, P) { flying = o == move && *p == 5; });
    function("@PlayerCameraManager.StartCameraFade", "f:FromAlpha f:ToAlpha f:Duration c:Color b:bShouldFadeAudio b:bHoldWhenFinished", [](O, u8* p, P m) { fade = *(float*)(p + m["ToAlpha"]); if (((float*)(p + m["Color"]))[3] != 1) gCalls += "BAD "; });
    function("@PlayerCameraManager.StopCameraFade", "", [](O, u8*, P) { fade = 0; });
    function("Board.TriggerLiquidBurst", "y:Side i:Count", [](O, u8* p, P m) { bursts += *(int*)(p + m["Count"]); });
    function("Board.SetLiquidTargetFill", "y:Side f:Fill01", [](O, u8*, P) {});
    function("MainGameSubsystem.AddDrinkToDeckRandom", "o:DrinkData b:bUseDuplicate i:ReturnValue", [&](O, u8* p, P) { for (O d : drinks) added += d == *(O*)p; });
    function("MainGameSubsystem.AddDrinkToPlayerHand", "o:DrinkData", [&](O, u8* p, P) { for (O d : drinks) handed += d == *(O*)p; });
    function(PP "AddCurrentSkillItemAllowOverLimit", "o:SourceSkillItem", [&](O, u8* p, P) { for (O d : tricks) tricksAdded += d == *(O*)p; });
    for (auto [n, sig] : std::map<const char*, const char*>{
             {PP "SetSkillRank", "i:SkillItemID i:NewRank"}, {PP "AchieveEnding", "i:EndingID"}, {"SearchModeSubsystem.SetKeyItemDisplaysForceHidden", "b:bHidden"}, {"SoulSubsystem.SetDisableAutoLevelAdvance", "b:bDisable"},
             {"MainGameSubsystem.BlessDrinkByDrinkID", "i:DrinkID i:ReturnValue"}, {"MainGameSubsystem.BanDrinkFromDeckOptionByDrinkID", "i:DrinkID i:ReturnValue"}, {"MainGameSubsystem.SetDialogueVisible", "b:bVisible f:duration"},
             {"MainGameSubsystem.RestartRoundForDraw", "b:ReturnValue"}, {"Board.SloshLiquids", "f:Strength"}, {"Board.ChobiShowBoard", "f:SpeedRate"}, {"Board.ChobiHideBoard", "f:SpeedRate"},
             {"DrunkEffectPostProcess.ChobiSetDrunkLevel", "i:Level"}, {"NegaPulseSubsystem.Play", "f:StrengthScale f:NegaScale b:ReturnValue"}, {"AudioSubsystem.SetBGMPaused", "b:bPaused"}, {"AudioSubsystem.StopAllBGM", "f:FadeOutTime"},
             {"GameUserSettings.SetLookYInvertedAll", "b:bInverted"}, {"GameUserSettings.SetLookSensitivityAll", "i:Step"}, {"GameUserSettings.SetQualityIndex", "i:Index"}, {PP "MarkRabbitMemoAcquired", "b:ReturnValue"}, {PP "MarkFamWon", "b:ReturnValue"}})
        function(n, sig, [](O, u8*, P) {});
    for (auto n : {ST "Reset", "Drinker_Bartender.StopFlipbooks", "SearchModeSubsystem.ActivateInteractPointsByWin", "SearchModeSubsystem.ActivateInteractPointsByLose", "SearchModeSubsystem.RefreshKeyItemDisplays", "SoulSubsystem.ClearSearchAssignments",
                   "InteractObject_Rabbit.PlayVanish", PP "ResetLP", PP "RefreshEffectiveAlcoholMax", PP "AdvanceToNextRound", PP "AdvanceClearedRoundIndex", PP "ResetAllSkillRanks", PP "ClearCurrentSkillItems", PP "SaveCurrentSkillItemsToSaveData",
                   PP "RestoreCurrentSkillItemsFromSaveData", "MainGameSubsystem.ResetCurrentTurn", "MainGameSubsystem.ClearSkillItemState", "MainGameSubsystem.SetupDrinkDeck", "MainGameSubsystem.ReturnPlayerDrinksToDeck", "Board.PlayTilt", "Board.ResetTilt",
                   "Board.Rotate", "BP_Board_C.ShakeBoard", "Board.BeginFamTrickSuggestGlow", "Board.EndFamTrickSuggestGlow", "NegaPulseSubsystem.Stop", "AudioDirector_MainGame.RefreshBGM"}) function(n, "", [](O, u8*, P) {});

    WNDCLASSW wc{}; wc.lpfnWndProc = wnd; wc.lpszClassName = L"UnrealWindow"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOWTEXT + 1);
    RegisterClassW(&wc);
    CreateWindowW(L"UnrealWindow", L"Fake game", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 480, 270, nullptr, nullptr, nullptr, nullptr);
    printf("fakegame ready, %d objects\n", gObjects.num); fflush(stdout);
    bool sim = !getenv("FAKE_STATIC");
    for (u32 t = 1;; t++) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) return 0; DispatchMessageW(&m); }
        if (sim && t % 40 == 0) {  // il gioco va avanti: chi e' "bloccato" deve resistere
            I(pp, PP "CurrentCoins") = std::max(0, I(pp, PP "CurrentCoins") - 3);
            int& a = I(pc, ST "AlcoholCurrent"); a = (a + 2) % I(pc, ST "AlcoholMax");
            I(mg, "MainGameSubsystem.CurrentTurn")++;
        }
        if (t % 10 == 0) if (FILE* f = fopen("fakegame.txt", "w")) {
            fprintf(f, "coins=%d lp=%d level=%d xp=%d femme=%d/%d femmeBusted=%d player=%d/%d playerBusted=%d turn=%d gauge=%d gain=%.2f speed=%.2f femmeSpeed=%.2f "
                       "drink3=%d drink3tp=%d peek=%d blind=%d sealed=%d req=%d soulCost=%d reroll=%d trip=%.2f maxcoins=%d search=%d fx=%d nega=%d unlocked=%d ranked=%d souls=%d keys=%d saved=%d saveCoins=%d scaleF=%.2f rotF=%.2f hidF=%d added=%d tricksAdded=%d handed=%d bursts=%d hops=%d flying=%d fade=%.2f gravity=%.2f cinema=%d fov=%.0f famReq=%d rate0=%d ptp=%d lpNow=%d\ncalls=%s\n",
                    I(pp, PP "CurrentCoins"), I(pp, PP "CurrentLP"), I(pp, PP "CurrentPlayerLevel"), I(pp, PP "CurrentTotalXP"), I(fc, ST "AlcoholCurrent"), I(fc, ST "AlcoholMax"), F<u8>(fc, ST "bBusted"),
                    I(pc, ST "AlcoholCurrent"), I(pc, ST "AlcoholMax"), F<u8>(pc, ST "bBusted"), I(mg, "MainGameSubsystem.CurrentTurn"), I(mg, "MainGameSubsystem.FamRuleGauge"), F<float>(mg, "MainGameSubsystem.CoinGainedMultiplier"),
                    F<float>(ws, "@WorldSettings.TimeDilation"), F<float>(femme, "@Actor.CustomTimeDilation"), I(drinks[3], "DrinkDataAsset.Alcohol"), I(drinks[3], "DrinkDataAsset.TP"),
                    [&] { int n = 0; for (int i = 0; i < gObjects.num; i++) { O o = *(O*)((u8*)gObjects.chunks[0] + i * 0x18 + 8); if (at<u64*>(o, 0) == gVtOf["Glass"] && F<u8>(o, "Glass.bIsKnownToPlayer")) n++; } return n; }(),
                    [&] { int n = 0; for (int i = 0; i < gObjects.num; i++) { O o = *(O*)((u8*)gObjects.chunks[0] + i * 0x18 + 8); if (at<u64*>(o, 0) == gVtOf["Glass"] && F<u8>(o, "Glass.bIsKnownToBartender")) n++; } return n; }(),
                    F<u8>(tricks[2], "SkillItemDataAsset.bIsSealed"), I(tricks[0], "SkillItemDataAsset.RequiredAlcohol"),
                    [&] { for (int i = 0; i < gObjects.num; i++) { O o = *(O*)((u8*)gObjects.chunks[0] + i * 0x18 + 8); if (at<u64*>(o, 0) == gVtOf["SoulDataAsset"] && !(at<u32>(o, 8) & 0x10)) return I(o, "SoulDataAsset.RequiredCoin"); } return -1; }(),
                    I(gl, "GameLevelDataAsset.RerollCostBase"), F<float>(ru, RU "TripDeathChance"), I(ru, RU "MaxCoins"), I(sr, "SearchModeSubsystem.CurrentCanSearchCount"), F<u8>(us, "GameUserSettings.bSpecialScreenEffect"), F<u8>(np, "NegaPulseDataAsset.bEnabled"),
                    unlocked, ranked, soulsGot, keys, saved, I(sv, "SaveGame.Coins"), get3(scale, femme, 1).x, get3(rot, femme, 0).y, int(hidden[femme]), added, tricksAdded, handed, bursts, hops, flying, fade, F<float>(move, "@CharacterMovementComponent.GravityScale"), F<u8>(cam, "GameplayCamerasPlayerCameraManager.bEnableLetterbox"), F<float>(cam, "GameplayCamerasPlayerCameraManager.SearchCameraFOVOverride"), I(fs, "FamSkillItemDataAsset.RequiredFamAlcoholPercent"), I(tricks[0], "SkillItemDataAsset.RandomDrawRate"), I(pc, ST "TotalTP"), I(pp, PP "CurrentLP"), gCalls.c_str());
            fclose(f);
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 8, QS_ALLINPUT);
    }
}
