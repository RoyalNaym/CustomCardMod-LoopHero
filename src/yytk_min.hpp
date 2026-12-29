#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN 1
#endif
#include <Windows.h>
#include <TlHelp32.h>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <unordered_map>

// Pure-C / ABI-stable GameMaker & YYToolkit definitions for 32-bit x86 Loop Hero.
// Never pass MSVC STL types (std::string, std::vector, etc.) across DLL boundaries!

enum RVKind : int {
    VALUE_REAL = 0,
    VALUE_STRING = 1,
    VALUE_ARRAY = 2,
    VALUE_PTR = 3,
    VALUE_VEC3 = 4,
    VALUE_UNDEFINED = 5,
    VALUE_OBJECT = 6,
    VALUE_INT32 = 7,
    VALUE_VEC4 = 8,
    VALUE_VEC44 = 9,
    VALUE_INT64 = 10,
    VALUE_ACCESSOR = 11,
    VALUE_NULL = 12,
    VALUE_BOOL = 13,
    VALUE_ITERATOR = 14,
    VALUE_REF = 15,
    VALUE_UNSET = 0x0ffffff
};

enum YYTKStatus : int {
    YYTK_DONTCALL = -1,
    YYTK_OK = 0,
    YYTK_FAIL = 1,
    YYTK_INVALIDARG = 2,
    YYTK_INVALIDRESULT = 3,
    YYTK_NOMATCH = 4,
    YYTK_UNAVAILABLE = 5,
    YYTK_NOT_FOUND = 6
};

enum YYTKColor : int {
    CLR_BLACK = 0,
    CLR_DARKBLUE = 1,
    CLR_GREEN = 2,
    CLR_AQUA = 3,
    CLR_RED = 4,
    CLR_PURPLE = 5,
    CLR_GOLD = 6,
    CLR_DEFAULT = 7,
    CLR_GRAY = 8,
    CLR_BLUE = 9,
    CLR_MATRIXGREEN = 10,
    CLR_LIGHTBLUE = 11,
    CLR_TANGERINE = 12,
    CLR_BRIGHTPURPLE = 13,
    CLR_YELLOW = 14,
    CLR_WHITE = 15
};

struct RefString {
    char* m_Thing;
    int m_refCount;
    int m_Size;
};

#pragma pack(push, 4)
struct RValue {
    union {
        double Real;
        int I32;
        long long I64;
        RefString* String;
        void* Pointer;
    };
    int Flags;
    int Kind;

    RValue() {
        I64 = 0;
        Flags = 0;
        Kind = VALUE_UNSET;
    }

    static RValue FromDouble(double v) {
        RValue rv;
        rv.Real = v;
        rv.Flags = 0;
        rv.Kind = VALUE_REAL;
        return rv;
    }

    static RValue FromInt64(long long v) {
        RValue rv;
        rv.I64 = v;
        rv.Flags = 0;
        rv.Kind = VALUE_INT64;
        return rv;
    }

    static RValue FromBool(bool v) {
        RValue rv;
        rv.Real = v ? 1.0 : 0.0;
        rv.Flags = 0;
        rv.Kind = VALUE_BOOL;
        return rv;
    }

    static RValue Undefined() {
        RValue rv;
        rv.I64 = 0;
        rv.Flags = 0;
        rv.Kind = VALUE_UNDEFINED;
        return rv;
    }

    double AsDouble(double fallback = 0.0) const {
        int k = Kind & 0x0FFFFFF;
        if (k == VALUE_REAL || k == VALUE_BOOL) return Real;
        if (k == VALUE_INT32) return static_cast<double>(I32);
        if (k == VALUE_INT64) return static_cast<double>(I64);
        return fallback;
    }

    long long AsInt64(long long fallback = 0) const {
        int k = Kind & 0x0FFFFFF;
        if (k == VALUE_INT64) return I64;
        if (k == VALUE_INT32) return static_cast<long long>(I32);
        if (k == VALUE_REAL || k == VALUE_BOOL) return static_cast<long long>(Real);
        return fallback;
    }

    int AsInt(int fallback = 0) const {
        return static_cast<int>(AsDouble(static_cast<double>(fallback)));
    }

    const char* AsCStr() const {
        if ((Kind & 0x0FFFFFF) == VALUE_STRING && String && String->m_Thing) {
            return String->m_Thing;
        }
        return nullptr;
    }
};
#pragma pack(pop)
static_assert(sizeof(RValue) == 16, "RValue must be 16 bytes");

struct CInstance;
struct CCode;
struct YYTKPlugin;

using TRoutine = void(__cdecl*)(RValue* _result, CInstance* _self, CInstance* _other, int _argc, RValue* _args);
using PFUNC_YYGMLScript = RValue*(__cdecl*)(CInstance* _self, CInstance* _other, RValue* _result, int _argc, RValue** _args);
using FNPluginEntry = YYTKStatus(*)(YYTKPlugin*);
using FNPluginUnload = YYTKStatus(*)();
using FNPluginPreloadEntry = YYTKStatus(*)(YYTKPlugin*);
using FNYYCreateString = void(__cdecl*)(RValue* _dst, const char* _str);

#pragma pack(push, 1)
struct YYTKPlugin {
    FNPluginEntry PluginEntry;
    FNPluginUnload PluginUnload;
    FNPluginPreloadEntry PluginPreload;
    void* PluginStart;
    void* CoreStart;
};
#pragma pack(pop)

struct YYGMLFuncs {
    const char* pName;
    void* pFunc;
    void* pFuncVar;
};

struct YYTKCodeEventRaw {
    void* vftable;
    void* args[5]; // [0]=selfInst, [1]=otherInst, [2]=CCode*, [3]=RValue*, [4]=int flags
    bool calledOriginal;
    // Wait: let's match CallbackCore disassembly directly:
    // CallbackCore read [edi+0Ch]=CCode*, [edi+10h]=otherInst, [edi+14h]=selfInst!
    // Wait: let's provide safe helper getters using exact verified offsets!
};

inline CCode* GetEventCodeObj(void* rawEvent) {
    return *reinterpret_cast<CCode**>(reinterpret_cast<uint8_t*>(rawEvent) + 0x0C);
}

inline CInstance* GetEventOtherInst(void* rawEvent) {
    return *reinterpret_cast<CInstance**>(reinterpret_cast<uint8_t*>(rawEvent) + 0x10);
}

inline CInstance* GetEventSelfInst(void* rawEvent) {
    return *reinterpret_cast<CInstance**>(reinterpret_cast<uint8_t*>(rawEvent) + 0x14);
}

inline const char* GetCodeName(CCode* codeObj) {
    if (!codeObj) return nullptr;
    return *reinterpret_cast<const char**>(reinterpret_cast<uint8_t*>(codeObj) + 0x5C);
}

inline int GetInstanceId(CInstance* inst) {
    if (!inst) return -4;
    return *reinterpret_cast<int*>(reinterpret_cast<uint8_t*>(inst) + 0x84);
}

// Verified Loop Hero.exe RVAs (original ImageBase = 0x00400000)
constexpr uintptr_t RVA_YYGMLFUNCS_TABLE = 0x0169B6D4; // 0x01A9B6D4 - 0x00400000
constexpr size_t    YYGMLFUNCS_COUNT     = 2612;
constexpr uintptr_t RVA_YYCREATESTRING     = 0x0114DC80; // 0x0154DC80 - 0x00400000
constexpr uintptr_t RVA_YYERROR_SHOWDIALOG = 0x011C7FB0; // 0x015C7FB0 - 0x00400000

// Known Sprite & Object IDs from data.win
constexpr int SPR_S_BUILDINGMENU = 38;
constexpr int SPR_S_CAMP_BEGUNOK = 39;
constexpr int SPR_S_CLOSEBUTON   = 44;
constexpr int SPR_S_LINE_DECOR   = 55;
constexpr int SPR_S_OKNOKART     = 82;
constexpr int SPR_S_CARDCOUNTER  = 84;
constexpr int SPR_S_ITEMPANELDECORTOP = 104;
constexpr int SPR_S_ITEMPANELDECORBOT = 108;
constexpr int SPR_S_ENCYCLO_RAMKA = 113;
constexpr int SPR_S_NEWROAD       = 137;
constexpr int SPR_S_LANDS         = 194;
constexpr int SPR_S_LANDS_BUILD   = 198;
constexpr int SPR_S_LANDS_GLOW    = 199;
constexpr int SPR_S_CHECKBOX       = 279;
constexpr int SPR_S_RAMKAPERENOSKA = 284;
constexpr int SPR_S_CARD_FACE      = 301;
constexpr int SPR_S_BUTTON_LONG    = 804;
constexpr int SPR_S_BUTTON         = 828;
constexpr int SPR_S_BATTLESTATUSRAMKA = 853;
constexpr int SPR_S_BATTLEBOSSRAMKA   = 856;
constexpr int SPR_S_PODICONKISKILOW = 981;
constexpr int SPR_S_EMPTY_BEGUNOK  = 984;
constexpr int SPR_S_SMALLBUTTON    = 1103;
constexpr int SPR_S_CAMP_ENCYCLO_DIALOG = 123;
constexpr int SPR_S_TALKENCICLO         = 528;
constexpr int SPR_S_DIA_PORTRVAMP       = 1012;
constexpr int SPR_S_DIA_PORTRYOTA       = 1026;
constexpr int SPR_S_ENCYCLOMONSTERS     = 1082;
constexpr int SND_TALK_HERO             = 9;

constexpr int OBJ_O_DIALOG                   = 110;
constexpr int OBJ_O_RETREAT                  = 124;
constexpr int OBJ_O_DECK_CARD                = 136;
constexpr int OBJ_O_MENU_CLOSE_BUTTON        = 295;
constexpr int OBJ_O_CAMP_ENCYCLO             = 162;
constexpr int OBJ_O_CAMP_ENCYCLO_RAZDELBUTTON = 164;
constexpr int OBJ_O_CAMP_ENCYCLO_BUTTONS     = 165;
constexpr int OBJ_O_CAMP_ENCYCLO_ENEMYSPRITE = 166;
constexpr int OBJ_O_CAMP_ENCYCLO_DIALOG      = 169;
constexpr int OBJ_O_CAMP_ENCYCLO_RAZDELOPEN  = 170;
constexpr int OBJ_O_CAMP_ENCYCLO_BUTTON      = 183;
constexpr int OBJ_O_DEAD_MENU                = 196;
constexpr int OBJ_O_DEAD_BUTTON              = 197;
constexpr int OBJ_O_FIGHT_WINDOW             = 202;
constexpr int OBJ_O_FIGHT_ENEMY              = 204;
constexpr int OBJ_O_FIGHT_RANGE_ENEMY        = 205;
constexpr int OBJ_O_FIGHT_RANGE_ALLY         = 207;
constexpr int OBJ_O_FIGHT_BUFFS              = 208;
constexpr int OBJ_O_ARROWS                   = 211;
constexpr int OBJ_O_CARD                     = 219;
constexpr int OBJ_O_ENEMY                    = 220;
constexpr int OBJ_O_ROAD                     = 221;
constexpr int OBJ_O_TILE_REMEMBER            = 224;
constexpr int OBJ_O_NOT_ROAD                 = 262;
constexpr int OBJ_O_HERO                     = 263;

constexpr double GML_GLOBAL     = -5.0;

namespace YYTK {

using FNVfLookupFunction = YYTKStatus(*)(const char* szName, TRoutine& outRoutine, int* pOptOutIndex);
using FNGetGlobalInstance = bool(*)(CInstance*& outInstance);
using FNPrintMessage = void(*)(YYTKColor color, const char* fmt, ...);
using FNPmGetPluginAttributes = YYTKStatus(*)(YYTKPlugin* pObject, void*& outAttributes);
using FNPmGetExported = YYTKStatus(*)(const char* szRoutineName, void*& pfnOutRoutine);

inline HMODULE g_YYTKModule = nullptr;
inline FNVfLookupFunction pVfLookupFunction = nullptr;
inline FNGetGlobalInstance pGetGlobalInstance = nullptr;
inline FNPrintMessage pPrintMessage = nullptr;
inline FNPmGetPluginAttributes pPmGetPluginAttributes = nullptr;
inline FNPmGetExported pPmGetExported = nullptr;
inline FNYYCreateString pYYCreateString = nullptr;
inline FILE* g_LogFile = nullptr;
inline char g_ExeDir[MAX_PATH] = {0};

inline void InitPaths() {
    if (g_ExeDir[0] != 0) return;
    GetModuleFileNameA(nullptr, g_ExeDir, MAX_PATH);
    char* slash = strrchr(g_ExeDir, '\\');
    if (slash) *slash = '\0';
    char dirBuf[MAX_PATH];
    snprintf(dirBuf, MAX_PATH, "%s\\Assets", g_ExeDir);
    CreateDirectoryA(dirBuf, nullptr);
    snprintf(dirBuf, MAX_PATH, "%s\\Assets\\CustomCard", g_ExeDir);
    CreateDirectoryA(dirBuf, nullptr);
    char logPath[MAX_PATH];
    snprintf(logPath, MAX_PATH, "%s\\Assets\\CustomCard\\custom_card.log", g_ExeDir);
    g_LogFile = fopen(logPath, "w");
}

inline void Log(YYTKColor col, const char* fmt, ...) {
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (g_LogFile) {
        fprintf(g_LogFile, "%s\n", buf);
        fflush(g_LogFile);
    }
    if (pPrintMessage) {
        pPrintMessage(col, "[CustomCard] %s", buf);
    }
}

inline HMODULE FindYYTKModule() {
    if (g_YYTKModule) return g_YYTKModule;
    HMODULE direct = GetModuleHandleA("YYToolkit.dll");
    if (direct &&
        GetProcAddress(direct, "VfLookupFunction") &&
        GetProcAddress(direct, "PmGetExported")) {
        g_YYTKModule = direct;
        return g_YYTKModule;
    }

    HANDLE snap = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 10; ++attempt) {
        snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
        if (snap != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_BAD_LENGTH) break;
        Sleep(5);
    }
    if (snap == INVALID_HANDLE_VALUE) return nullptr;

    MODULEENTRY32 me{};
    me.dwSize = sizeof(me);
    if (Module32First(snap, &me)) {
        do {
            if (GetProcAddress(me.hModule, "VfLookupFunction") &&
                GetProcAddress(me.hModule, "PmGetExported")) {
                g_YYTKModule = me.hModule;
                break;
            }
        } while (Module32Next(snap, &me));
    }
    CloseHandle(snap);
    return g_YYTKModule;
}

inline bool ResolveYYTKExports() {
    InitPaths();
    HMODULE mod = FindYYTKModule();
    if (!mod) {
        if (g_LogFile) {
            fprintf(g_LogFile, "ResolveYYTKExports failed: FindYYTKModule returned null\n");
            fflush(g_LogFile);
        }
        return false;
    }
    pVfLookupFunction = reinterpret_cast<FNVfLookupFunction>(GetProcAddress(mod, "VfLookupFunction"));
    pGetGlobalInstance = reinterpret_cast<FNGetGlobalInstance>(GetProcAddress(mod, "GetGlobalInstance"));
    pPrintMessage = reinterpret_cast<FNPrintMessage>(GetProcAddress(mod, "PrintMessage"));
    pPmGetPluginAttributes = reinterpret_cast<FNPmGetPluginAttributes>(GetProcAddress(mod, "PmGetPluginAttributes"));
    pPmGetExported = reinterpret_cast<FNPmGetExported>(GetProcAddress(mod, "PmGetExported"));
    uintptr_t exeBase = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    pYYCreateString = reinterpret_cast<FNYYCreateString>(exeBase + RVA_YYCREATESTRING);
    if (!pVfLookupFunction || !pGetGlobalInstance || !pPmGetExported) {
        if (g_LogFile) {
            fprintf(g_LogFile,
                    "ResolveYYTKExports failed: mod=%p VfLookup=%p GetGlobal=%p PrintMsg=%p PmExported=%p\n",
                    reinterpret_cast<void*>(mod),
                    reinterpret_cast<void*>(pVfLookupFunction),
                    reinterpret_cast<void*>(pGetGlobalInstance),
                    reinterpret_cast<void*>(pPrintMessage),
                    reinterpret_cast<void*>(pPmGetExported));
            fflush(g_LogFile);
        }
        return false;
    }
    return true;
}

inline TRoutine LookupBuiltin(const char* name) {
    if (!pVfLookupFunction || !name) return nullptr;
    static std::unordered_map<std::string, TRoutine> s_Cache;
    auto it = s_Cache.find(name);
    if (it != s_Cache.end()) return it->second;
    TRoutine fn = nullptr;
    if (pVfLookupFunction(name, fn, nullptr) == YYTK_OK && fn) {
        s_Cache.emplace(name, fn);
        return fn;
    }
    return nullptr;
}

inline CInstance* GlobalInst() {
    static CInstance* s_CachedGlobal = nullptr;
    if (!s_CachedGlobal && pGetGlobalInstance) {
        pGetGlobalInstance(s_CachedGlobal);
    }
    return s_CachedGlobal;
}

inline RValue CallBuiltin(const char* name, std::initializer_list<RValue> args, CInstance* self = nullptr, CInstance* other = nullptr) {
    RValue res;
    TRoutine fn = LookupBuiltin(name);
    if (!fn) {
        Log(CLR_RED, "Missing GML builtin: %s", name);
        return res;
    }
    if (!self && !other) {
        CInstance* g = GlobalInst();
        self = g;
        other = g;
    }
    RValue argBuf[16];
    int n = 0;
    for (const RValue& a : args) {
        if (n < 16) argBuf[n++] = a;
    }
    fn(&res, self, other, n, n > 0 ? argBuf : nullptr);
    return res;
}

inline RValue MakeString(const char* s) {
    RValue rv;
    if (pYYCreateString) {
        pYYCreateString(&rv, s ? s : "");
    }
    return rv;
}

inline RValue InternString(const char* s) {
    if (!s) s = "";
    static std::unordered_map<std::string, RValue> s_Interned;
    auto it = s_Interned.find(s);
    if (it != s_Interned.end()) {
        if (it->second.String && it->second.String->m_refCount > 0 && it->second.String->m_refCount < 0x10000000) {
            it->second.String->m_refCount = 0x10000000;
        }
        return it->second;
    }
    RValue rv = MakeString(s);
    if (rv.String && rv.String->m_refCount > 0 && rv.String->m_refCount < 1000) {
        rv.String->m_refCount = 0x10000000;
    }
    s_Interned.emplace(s, rv);
    return rv;
}

inline RValue GetGlobalVar(const char* name) {
    return CallBuiltin("variable_global_get", {InternString(name)});
}

inline void SetGlobalVar(const char* name, const RValue& val) {
    CallBuiltin("variable_global_set", {InternString(name), val});
}

inline RValue GetInstVar(double instId, const char* name) {
    return CallBuiltin("variable_instance_get", {RValue::FromDouble(instId), InternString(name)});
}

inline RValue GetInstVar(CInstance* inst, const char* name) {
    if (!inst) return RValue();
    return GetInstVar(static_cast<double>(GetInstanceId(inst)), name);
}

inline void SetInstVar(double instId, const char* name, const RValue& val) {
    CallBuiltin("variable_instance_set", {RValue::FromDouble(instId), InternString(name), val});
}

inline void SetInstVar(CInstance* inst, const char* name, const RValue& val) {
    if (!inst) return;
    SetInstVar(static_cast<double>(GetInstanceId(inst)), name, val);
}

inline void* FindGmlScript(const char* scriptName) {
    uintptr_t exeBase = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    auto* table = reinterpret_cast<YYGMLFuncs*>(exeBase + RVA_YYGMLFUNCS_TABLE);
    for (size_t i = 0; i < YYGMLFUNCS_COUNT; ++i) {
        if (table[i].pName && strcmp(table[i].pName, scriptName) == 0) {
            return table[i].pFunc;
        }
    }
    return nullptr;
}

} // namespace YYTK
