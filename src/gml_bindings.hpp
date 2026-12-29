#pragma once

#include "../PluginSetup.h"
#include "mod_constants.hpp"
#include "runtime_resolver.hpp"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <unordered_map>

namespace CustomCardMod {

// Convenience wrapper around the SDK's RValue with the accessors used by this mod.
// It is layout-compatible with RValue (verified by the static_assert below) and
// never owns or frees GameMaker values; ownership stays with the game.
struct GmlValue : public ::RValue {
    GmlValue() {
        I64 = 0;
        Flags = 0;
        Kind = VALUE_UNSET;
    }

    static GmlValue FromDouble(double v) {
        GmlValue rv;
        rv.Real = v;
        rv.Flags = 0;
        rv.Kind = VALUE_REAL;
        return rv;
    }

    static GmlValue FromInt64(long long v) {
        GmlValue rv;
        rv.I64 = v;
        rv.Flags = 0;
        rv.Kind = VALUE_INT64;
        return rv;
    }

    static GmlValue FromBool(bool v) {
        GmlValue rv;
        rv.Real = v ? 1.0 : 0.0;
        rv.Flags = 0;
        rv.Kind = VALUE_BOOL;
        return rv;
    }

    static GmlValue Undefined() {
        GmlValue rv;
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

static_assert(sizeof(GmlValue) == sizeof(::RValue), "GmlValue must match RValue layout");
static_assert(sizeof(GmlValue) == 16, "RValue must be 16 bytes");

using RValue = GmlValue;

using PFUNC_YYGMLScript = GmlValue* (__cdecl*)(CInstance* _self, CInstance* _other, GmlValue* _result, int _argc, GmlValue** _args);

static_assert(offsetof(CInstance, i_id) == 0x84, "CInstance layout mismatch");
static_assert(offsetof(CCode, i_pName) == 0x5C, "CCode layout mismatch");

namespace Gml {

// YYTK is built with MSVC, so don't pass it std types (breaks the Zig build)
inline CCode* EventCode(YYTKCodeEvent* event) {
    return *reinterpret_cast<CCode**>(reinterpret_cast<uint8_t*>(event) + 0x0C);
}

inline CInstance* EventSelf(YYTKCodeEvent* event) {
    return *reinterpret_cast<CInstance**>(reinterpret_cast<uint8_t*>(event) + 0x14);
}

using FNYYCreateString = void(__cdecl*)(::RValue* _dst, const char* _str);
using FNVfLookupFunction = YYTKStatus(*)(const char* _name, TRoutine& _outRoutine, int* _optOutIndex);

inline char g_ExeDir[MAX_PATH] = {0};
inline FILE* g_LogFile = nullptr;
inline FNYYCreateString pYYCreateString = nullptr;
inline uintptr_t g_YYErrorShowDialog = 0;
inline std::unordered_map<std::string, void*> g_ScriptMap;
inline uintptr_t g_ScriptTableBase = 0;
inline bool g_RuntimeResolved = false;
inline bool g_ScriptTableUsedFallback = false;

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

inline void Log(Color col, const char* fmt, ...);

inline void ResolveRuntime() {
    if (g_RuntimeResolved) return;
    g_RuntimeResolved = true;

    uintptr_t exeBase = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));

    // Loop Hero 1.155 (GameMaker YYC runtime) signatures. Wildcards cover
    // relocated addresses (SEH handler, security cookie) and relative calls.
    static const uint8_t kYYCreateStringPattern[] = {
        0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68, 0x94, 0x2A, 0x7F, 0x01,
        0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x50, 0x51, 0x53, 0x56,
        0x57, 0xA1, 0x34, 0x55, 0xB2, 0x01, 0x33, 0xC5, 0x50, 0x8D,
        0x45, 0xF4, 0x64, 0xA3, 0x00, 0x00, 0x00, 0x00, 0x8B, 0x7D,
        0x08, 0xB8, 0x01, 0x00, 0x00, 0x00, 0x8B, 0x4F, 0x0C, 0x83,
        0xE1, 0x1F, 0xD3, 0xE0, 0xA8, 0x46, 0x74, 0x09, 0x57, 0xE8,
        0xB0, 0x43, 0xEB, 0xFE, 0x83, 0xC4, 0x04,
    };
    static const char* kYYCreateStringMask =
        "xxxxxx????xxxxxxxxxxxx????xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx????xxx";

    uintptr_t createString = Runtime::FindPattern(kYYCreateStringPattern, kYYCreateStringMask, true);
    if (createString) {
        pYYCreateString = reinterpret_cast<FNYYCreateString>(createString);
        Log(CLR_GREEN, "Resolved YYCreateString at %p via pattern scan.", reinterpret_cast<void*>(createString));
    } else {
        pYYCreateString = reinterpret_cast<FNYYCreateString>(exeBase + RVA_YYCREATESTRING);
        Log(CLR_YELLOW, "YYCreateString pattern not found; using Loop Hero 1.155 fallback at %p.",
            reinterpret_cast<void*>(pYYCreateString));
    }

    static const uint8_t kYYErrorShowDialogPattern[] = {
        0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68, 0xED, 0x5C, 0x7F, 0x01,
        0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x50, 0xB8, 0x4C, 0x80,
        0x00, 0x00, 0xE8, 0x75, 0x6B, 0x1F, 0x00, 0xA1, 0x34, 0x55,
        0xB2, 0x01, 0x33, 0xC5, 0x89, 0x45, 0xF0, 0x56,
    };
    static const char* kYYErrorShowDialogMask =
        "xxxxxx????xxxxxxxxxxxxx????x????xxxxxx";

    uintptr_t errorDialog = Runtime::FindPattern(kYYErrorShowDialogPattern, kYYErrorShowDialogMask, true);
    if (errorDialog) {
        g_YYErrorShowDialog = errorDialog;
        Log(CLR_GREEN, "Resolved YYError_ShowDialog at %p via pattern scan.", reinterpret_cast<void*>(errorDialog));
    } else {
        g_YYErrorShowDialog = exeBase + RVA_YYERROR_SHOWDIALOG;
        Log(CLR_YELLOW, "YYError_ShowDialog pattern not found; using Loop Hero 1.155 fallback at %p.",
            reinterpret_cast<void*>(g_YYErrorShowDialog));
    }

    g_ScriptTableUsedFallback = false;
    if (Runtime::ResolveScriptTable(g_ScriptMap, g_ScriptTableBase, g_ScriptTableUsedFallback)) {
        Log(g_ScriptTableUsedFallback ? CLR_YELLOW : CLR_GREEN,
            "Resolved YYGMLFuncs table at %p (%zu scripts%s).",
            reinterpret_cast<void*>(g_ScriptTableBase),
            g_ScriptMap.size(),
            g_ScriptTableUsedFallback ? ", 1.155 fallback" : ", pattern scan");
    } else {
        g_ScriptMap.clear();
        Log(CLR_RED, "Failed to resolve YYGMLFuncs script table (pattern scan and 1.155 fallback failed).");
    }
}

inline void Shutdown() {
    if (g_LogFile) {
        fclose(g_LogFile);
        g_LogFile = nullptr;
    }
}

inline void Log(Color col, const char* fmt, ...) {
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (g_LogFile) {
        fprintf(g_LogFile, "%s\n", buf);
        fflush(g_LogFile);
    }
    PrintMessage(col, "[CustomCard] %s", buf);
}

inline TRoutine LookupBuiltin(const char* name) {
    if (!name) return nullptr;
    static std::unordered_map<std::string, TRoutine> s_Cache;
    auto it = s_Cache.find(name);
    if (it != s_Cache.end()) return it->second;
    static const auto s_Lookup = reinterpret_cast<FNVfLookupFunction>(
        GetProcAddress(GetYYTKModule(), "VfLookupFunction"));
    TRoutine fn = nullptr;
    if (s_Lookup && s_Lookup(name, fn, nullptr) == YYTK_OK && fn) {
        s_Cache.emplace(name, fn);
        return fn;
    }
    return nullptr;
}

inline CInstance* GlobalInst() {
    static CInstance* s_CachedGlobal = nullptr;
    if (!s_CachedGlobal) {
        GetGlobalInstance(s_CachedGlobal);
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
    ::RValue argBuf[32];
    int n = 0;
    for (const GmlValue& a : args) {
        if (n < 32) argBuf[n++] = a;
    }
    fn(reinterpret_cast<::RValue*>(&res), self, other, n, n > 0 ? argBuf : nullptr);
    return res;
}

inline RValue MakeString(const char* s) {
    RValue rv;
    if (!pYYCreateString) ResolveRuntime();
    if (pYYCreateString) {
        pYYCreateString(reinterpret_cast<::RValue*>(&rv), s ? s : "");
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
    return CallBuiltin("variable_global_get", { InternString(name) });
}

inline void SetGlobalVar(const char* name, const RValue& val) {
    CallBuiltin("variable_global_set", { InternString(name), val });
}

inline RValue GetInstVar(double instId, const char* name) {
    return CallBuiltin("variable_instance_get", { RValue::FromDouble(instId), InternString(name) });
}

inline RValue GetInstVar(CInstance* inst, const char* name) {
    if (!inst) return RValue();
    return GetInstVar(static_cast<double>(inst->i_id), name);
}

inline void SetInstVar(double instId, const char* name, const RValue& val) {
    CallBuiltin("variable_instance_set", { RValue::FromDouble(instId), InternString(name), val });
}

inline void SetInstVar(CInstance* inst, const char* name, const RValue& val) {
    if (!inst) return;
    SetInstVar(static_cast<double>(inst->i_id), name, val);
}

inline int InstanceId(CInstance* inst) {
    return inst ? inst->i_id : -4;
}

inline void* FindGmlScript(const char* scriptName) {
    if (!scriptName) return nullptr;
    if (!g_RuntimeResolved) ResolveRuntime();
    auto it = g_ScriptMap.find(scriptName);
    if (it != g_ScriptMap.end()) return it->second;
    return nullptr;
}

} // namespace Gml

} // namespace CustomCardMod
