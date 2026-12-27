#pragma once

#include "mod_constants.hpp"

#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace CustomCardMod::Runtime {

struct SectionInfo {
    uintptr_t begin = 0;
    uintptr_t end = 0;
    bool readable = false;
    bool executable = false;
};

struct ModuleInfo {
    uintptr_t base = 0;
    size_t size = 0;
    bool valid = false;
    std::vector<SectionInfo> sections;
};

inline ModuleInfo BuildMainModuleInfo() {
    ModuleInfo info;
    HMODULE module = GetModuleHandleA(nullptr);
    if (!module) return info;

    const auto* base = reinterpret_cast<const uint8_t*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return info;

    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return info;

    info.base = reinterpret_cast<uintptr_t>(base);
    info.size = nt->OptionalHeader.SizeOfImage;
    const uintptr_t imageEnd = info.base + info.size;

    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
        const size_t mappedSize = (section->Misc.VirtualSize > section->SizeOfRawData)
                                      ? section->Misc.VirtualSize
                                      : section->SizeOfRawData;
        if (mappedSize == 0) continue;

        SectionInfo si;
        si.begin = info.base + section->VirtualAddress;
        si.end = si.begin + mappedSize;
        if (si.end > imageEnd) si.end = imageEnd;
        si.readable = (section->Characteristics & IMAGE_SCN_MEM_READ) != 0;
        si.executable = (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
        if (si.begin < si.end && si.readable) {
            info.sections.push_back(si);
        }
    }

    info.valid = !info.sections.empty();
    return info;
}

inline const ModuleInfo& MainModule() {
    static const ModuleInfo info = BuildMainModuleInfo();
    return info;
}

inline bool IsInReadableRange(uintptr_t addr, size_t length = 1) {
    if (length == 0 || addr + length < addr) return false;
    const uintptr_t end = addr + length;
    for (const SectionInfo& s : MainModule().sections) {
        if (s.readable && addr >= s.begin && end <= s.end) return true;
    }
    return false;
}

inline bool IsInExecutableRange(uintptr_t addr, size_t length = 1) {
    if (length == 0 || addr + length < addr) return false;
    const uintptr_t end = addr + length;
    for (const SectionInfo& s : MainModule().sections) {
        if (s.executable && addr >= s.begin && end <= s.end) return true;
    }
    return false;
}

inline bool MatchesPattern(const uint8_t* data, const uint8_t* pattern, const char* mask, size_t length) {
    for (size_t i = 0; i < length; ++i) {
        if (mask[i] != '?' && data[i] != pattern[i]) return false;
    }
    return true;
}

// Masked byte-pattern search across the main module's readable sections.
inline uintptr_t FindPattern(const uint8_t* pattern, const char* mask, bool executableOnly) {
    if (!pattern || !mask) return 0;
    const size_t length = std::strlen(mask);
    if (length == 0) return 0;

    size_t anchor = 0;
    while (anchor < length && mask[anchor] == '?') ++anchor;
    if (anchor == length) return 0;

    for (const SectionInfo& s : MainModule().sections) {
        if (!s.readable || (executableOnly && !s.executable)) continue;
        if (s.end - s.begin < length) continue;

        const uint8_t* begin = reinterpret_cast<const uint8_t*>(s.begin);
        const size_t maxOffset = static_cast<size_t>(s.end - s.begin - length);
        size_t offset = 0;

        while (offset <= maxOffset) {
            const uint8_t* start = begin + offset;
            const size_t remaining = (maxOffset - offset) + 1;
            const uint8_t* hit = static_cast<const uint8_t*>(
                std::memchr(start + anchor, pattern[anchor], remaining));
            if (!hit) break;

            const uint8_t* candidate = hit - anchor;
            if (MatchesPattern(candidate, pattern, mask, length)) {
                return reinterpret_cast<uintptr_t>(candidate);
            }
            offset = static_cast<size_t>(candidate - begin) + 1;
        }
    }
    return 0;
}

inline uintptr_t FindModuleString(const char* text) {
    if (!text) return 0;
    const size_t length = std::strlen(text) + 1; // include terminator
    const std::string mask(length, 'x');
    return FindPattern(reinterpret_cast<const uint8_t*>(text), mask.c_str(), false);
}

inline void FindPointerHits(uintptr_t target, std::vector<uintptr_t>& outHits) {
    outHits.clear();
    const uintptr_t value = target;
    constexpr size_t ptrSize = sizeof(uintptr_t);

    for (const SectionInfo& s : MainModule().sections) {
        if (!s.readable || s.executable) continue;
        uintptr_t addr = (s.begin + ptrSize - 1) & ~(static_cast<uintptr_t>(ptrSize) - 1);
        for (; addr + ptrSize <= s.end; addr += ptrSize) {
            uintptr_t candidate = 0;
            std::memcpy(&candidate, reinterpret_cast<const void*>(addr), ptrSize);
            if (candidate == value) outHits.push_back(addr);
        }
    }
}

struct ScriptEntry {
    const char* name = nullptr;
    void* func = nullptr;
};

// YYGMLFuncs entry: { const char* pName; void* pFunc; void* pFuncVar; }
inline bool ReadScriptEntry(uintptr_t address, ScriptEntry& outEntry) {
    if (!IsInReadableRange(address, 12)) return false;

    uint32_t nameAddress = 0;
    uint32_t funcAddress = 0;
    uint32_t varAddress = 0;
    std::memcpy(&nameAddress, reinterpret_cast<const void*>(address + 0), 4);
    std::memcpy(&funcAddress, reinterpret_cast<const void*>(address + 4), 4);
    std::memcpy(&varAddress, reinterpret_cast<const void*>(address + 8), 4);

    if (!IsInReadableRange(nameAddress, 4)) return false;
    if (!IsInExecutableRange(funcAddress, 1)) return false;
    if (varAddress != 0 && !IsInReadableRange(varAddress, 1)) return false;

    const char* name = reinterpret_cast<const char*>(nameAddress);
    if (std::strncmp(name, "gml_", 4) != 0) return false;
    for (size_t i = 0; i < 512; ++i) {
        if (!IsInReadableRange(nameAddress + i, 1)) return false;
        if (name[i] == '\0') {
            outEntry.name = name;
            outEntry.func = reinterpret_cast<void*>(static_cast<uintptr_t>(funcAddress));
            return i > 0;
        }
    }
    return false;
}

inline bool BuildScriptTableFromEntry(uintptr_t entryAddress,
                                      std::unordered_map<std::string, void*>& outScripts,
                                      uintptr_t& outTableStart) {
    ScriptEntry anchorEntry;
    if (!ReadScriptEntry(entryAddress, anchorEntry)) return false;

    uintptr_t start = entryAddress;
    for (size_t i = 0; i < 20000 && start >= 12; ++i) {
        ScriptEntry previous;
        if (!ReadScriptEntry(start - 12, previous)) break;
        start -= 12;
    }

    uintptr_t end = entryAddress;
    for (size_t i = 0; i < 20000; ++i) {
        ScriptEntry current;
        if (!ReadScriptEntry(end, current)) break;
        end += 12;
    }

    outScripts.clear();
    for (uintptr_t addr = start; addr < end; addr += 12) {
        ScriptEntry entry;
        if (!ReadScriptEntry(addr, entry)) break;
        outScripts.emplace(entry.name, entry.func);
    }

    if (outScripts.size() < 32) return false;
    outTableStart = start;
    return true;
}

// Locate the YYGMLFuncs table by finding a known script name string, then locating
// the table entry that points to it. Falls back to the known Loop Hero 1.155 RVA.
inline bool ResolveScriptTable(std::unordered_map<std::string, void*>& outScripts,
                               uintptr_t& outTableStart,
                               bool& outUsedFallback) {
    static const char* kAnchorNames[] = {
        "gml_Script___texts_all",
        "gml_Script___card_name",
        "gml_Object_o_camp_deck_menu_Step_0",
        "gml_Script___savegame",
    };

    for (const char* anchorName : kAnchorNames) {
        const uintptr_t stringAddress = FindModuleString(anchorName);
        if (!stringAddress) continue;

        std::vector<uintptr_t> pointerHits;
        FindPointerHits(stringAddress, pointerHits);
        for (uintptr_t entryAddress : pointerHits) {
            uintptr_t tableStart = 0;
            if (BuildScriptTableFromEntry(entryAddress, outScripts, tableStart)) {
                outTableStart = tableStart;
                outUsedFallback = false;
                return true;
            }
        }
    }

    // Fallback for Loop Hero 1.155 if the scan did not find the table.
    if (MainModule().valid) {
        const uintptr_t tableStart = MainModule().base + RVA_YYGMLFUNCS_TABLE;
        ScriptEntry firstEntry;
        if (ReadScriptEntry(tableStart, firstEntry)) {
            uintptr_t foundStart = tableStart;
            if (BuildScriptTableFromEntry(tableStart, outScripts, foundStart)) {
                outTableStart = foundStart;
                outUsedFallback = true;
                return true;
            }
        }
    }

    return false;
}

} // namespace CustomCardMod::Runtime
