#pragma once

#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <vector>

namespace Detour {

struct Entry {
    uintptr_t target = 0;
    size_t len = 6;
    uint8_t original[6] = {};
    uint8_t* trampoline = nullptr;
};

inline std::vector<Entry> g_Entries;
inline uint8_t* g_Page = nullptr;
inline size_t g_PageOffset = 0;

inline uint8_t* AllocTrampoline(size_t size) {
    if (!g_Page || g_PageOffset + size > 4096) {
        g_Page = reinterpret_cast<uint8_t*>(
            VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)
        );
        g_PageOffset = 0;
    }
    if (!g_Page) return nullptr;
    uint8_t* ptr = g_Page + g_PageOffset;
    g_PageOffset += (size + 15) & ~size_t(15);
    return ptr;
}

template <typename Fn>
inline bool Install6Byte(void* targetPtr, Fn detourFn, Fn* outOriginal) {
    if (!targetPtr || !detourFn || !outOriginal) return false;
    uintptr_t target = reinterpret_cast<uintptr_t>(targetPtr);
    const uint8_t expected[6] = {0x55, 0x89, 0xE5, 0x53, 0x57, 0x56};
    if (memcmp(reinterpret_cast<void*>(target), expected, 6) != 0) {
        return false;
    }

    uint8_t* tramp = AllocTrampoline(16);
    if (!tramp) return false;

    memcpy(tramp, expected, 6);
    tramp[6] = 0xE9; // jmp rel32 back to target + 6
    int32_t backRel = static_cast<int32_t>((target + 6) - (reinterpret_cast<uintptr_t>(tramp) + 11));
    memcpy(tramp + 7, &backRel, 4);

    DWORD oldProt = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(target), 6, PAGE_EXECUTE_READWRITE, &oldProt)) {
        return false;
    }

    Entry e{};
    e.target = target;
    e.len = 6;
    memcpy(e.original, expected, 6);
    e.trampoline = tramp;
    g_Entries.push_back(e);

    uint8_t patch[6];
    patch[0] = 0xE9;
    int32_t fwdRel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(detourFn) - (target + 5));
    memcpy(patch + 1, &fwdRel, 4);
    patch[5] = 0x90; // nop
    memcpy(reinterpret_cast<void*>(target), patch, 6);

    DWORD dummy = 0;
    VirtualProtect(reinterpret_cast<void*>(target), 6, oldProt, &dummy);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(target), 6);
    FlushInstructionCache(GetCurrentProcess(), tramp, 16);

    *outOriginal = reinterpret_cast<Fn>(tramp);
    return true;
}

template <typename Fn>
inline bool Install5Byte(void* targetPtr, const uint8_t expected[5], Fn detourFn, Fn* outOriginal) {
    if (!targetPtr || !expected || !detourFn || !outOriginal) return false;
    uintptr_t target = reinterpret_cast<uintptr_t>(targetPtr);
    if (memcmp(reinterpret_cast<void*>(target), expected, 5) != 0) {
        return false;
    }

    uint8_t* tramp = AllocTrampoline(16);
    if (!tramp) return false;

    memcpy(tramp, expected, 5);
    tramp[5] = 0xE9; // jmp rel32 back to target + 5
    int32_t backRel = static_cast<int32_t>((target + 5) - (reinterpret_cast<uintptr_t>(tramp) + 10));
    memcpy(tramp + 6, &backRel, 4);

    DWORD oldProt = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(target), 5, PAGE_EXECUTE_READWRITE, &oldProt)) {
        return false;
    }

    Entry e{};
    e.target = target;
    e.len = 5;
    memcpy(e.original, expected, 5);
    e.trampoline = tramp;
    g_Entries.push_back(e);

    uint8_t patch[5];
    patch[0] = 0xE9;
    int32_t fwdRel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(detourFn) - (target + 5));
    memcpy(patch + 1, &fwdRel, 4);
    memcpy(reinterpret_cast<void*>(target), patch, 5);

    DWORD dummy = 0;
    VirtualProtect(reinterpret_cast<void*>(target), 5, oldProt, &dummy);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(target), 5);
    FlushInstructionCache(GetCurrentProcess(), tramp, 16);

    *outOriginal = reinterpret_cast<Fn>(tramp);
    return true;
}

inline void RemoveAll() {
    for (auto it = g_Entries.rbegin(); it != g_Entries.rend(); ++it) {
        DWORD oldProt = 0;
        if (VirtualProtect(reinterpret_cast<void*>(it->target), it->len, PAGE_EXECUTE_READWRITE, &oldProt)) {
            memcpy(reinterpret_cast<void*>(it->target), it->original, it->len);
            DWORD dummy = 0;
            VirtualProtect(reinterpret_cast<void*>(it->target), it->len, oldProt, &dummy);
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(it->target), it->len);
        }
    }
    g_Entries.clear();
}

} // namespace Detour
