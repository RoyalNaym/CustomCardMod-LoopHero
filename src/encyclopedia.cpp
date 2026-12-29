#include "mod_state.hpp"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace CustomCardMod {

namespace {

constexpr int DS_TYPE_MAP = 1;

bool g_LoggedUnlockArgs = false;
bool g_LoggedDrawArgs   = false;
bool g_LoggedIniLookup  = false;

double GetPediaListId(int tabIndex) {
    if (tabIndex < 0) return -1.0;
    RValue pl = YYTK::GetGlobalVar("pedia_lists");
    if ((pl.Kind & 0x0FFFFFF) != VALUE_ARRAY) return -1.0;
    int len = YYTK::CallBuiltin("array_length", {pl}).AsInt(0);
    if (tabIndex >= len) return -1.0;
    double listId = YYTK::CallBuiltin("array_get", {pl, RValue::FromDouble(static_cast<double>(tabIndex))}).AsDouble(-1.0);
    return DsListExists(listId) ? listId : -1.0;
}

bool DsMapExists(double mapId) {
    if (mapId < 0.0) return false;
    return YYTK::CallBuiltin("ds_exists", {
        RValue::FromDouble(mapId),
        RValue::FromDouble(static_cast<double>(DS_TYPE_MAP))
    }).AsDouble(0.0) > 0.5;
}

int ReadStatListCount(const char* listGlobalName, int entryId) {
    if (entryId < 0) return 0;
    double listId = YYTK::GetGlobalVar(listGlobalName).AsDouble(-1.0);
    if (!DsListExists(listId)) return 0;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(listId)}).AsInt(0);
    if (entryId >= sz) return 0;
    return YYTK::CallBuiltin("ds_list_find_value", {
        RValue::FromDouble(listId),
        RValue::FromDouble(static_cast<double>(entryId))
    }).AsInt(0);
}

std::vector<int> FindSectionMarkerIndices(double listId) {
    std::vector<int> markers;
    if (!DsListExists(listId)) return markers;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(listId)}).AsInt(0);
    for (int i = 0; i < sz; ++i) {
        double v = YYTK::CallBuiltin("ds_list_find_value", {
            RValue::FromDouble(listId),
            RValue::FromDouble(static_cast<double>(i))
        }).AsDouble(0.0);
        if (v < 0.0) {
            markers.push_back(i);
        }
    }
    return markers;
}

void InsertIntoEncycloSection(double listId, int sectionIdx, int entryId) {
    if (!DsListExists(listId)) return;
    if (DsListFindCard(listId, entryId) >= 0) return;

    std::vector<int> markers = FindSectionMarkerIndices(listId);
    if (sectionIdx >= 0 && sectionIdx + 1 < static_cast<int>(markers.size())) {
        int insertAt = markers[static_cast<size_t>(sectionIdx + 1)];
        YYTK::CallBuiltin("ds_list_insert", {
            RValue::FromDouble(listId),
            RValue::FromDouble(static_cast<double>(insertAt)),
            RValue::FromDouble(static_cast<double>(entryId))
        });
    } else {
        YYTK::CallBuiltin("ds_list_add", {
            RValue::FromDouble(listId),
            RValue::FromDouble(static_cast<double>(entryId))
        });
    }
}

int CardEncycloSectionIndex(int cardType) {
    switch (cardType) {
        case CARD_TYPE_ROAD:      return 0; // Road
        case CARD_TYPE_ROADSIDE:  return 1; // Roadside
        case CARD_TYPE_LANDSCAPE: return 2; // Landscape
        case CARD_TYPE_SPECIAL:   return 3; // Special
        case CARD_TYPE_GOLDEN:    return 4; // Golden
        default:                  return 2;
    }
}

void LogEncycloListSample(const char* label, double listId) {
    if (!DsListExists(listId)) {
        YYTK::Log(CLR_YELLOW, "[Encyclo] %s: invalid list (%.0f)", label, listId);
        return;
    }
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(listId)}).AsInt(0);
    std::vector<int> markers = FindSectionMarkerIndices(listId);
    std::string markerStr;
    for (size_t i = 0; i < markers.size(); ++i) {
        double mv = YYTK::CallBuiltin("ds_list_find_value", {
            RValue::FromDouble(listId),
            RValue::FromDouble(static_cast<double>(markers[i]))
        }).AsDouble(0.0);
        char mb[32];
        snprintf(mb, sizeof(mb), "%d:%.0f", markers[i], mv);
        if (i > 0) markerStr += ", ";
        markerStr += mb;
    }
    YYTK::Log(CLR_AQUA, "[Encyclo] %s: id=%.0f size=%d markers=[%s]", label, listId, sz, markerStr.c_str());
}

bool ExtractLastInt(const std::string& s, int& outVal) {
    int end = static_cast<int>(s.size()) - 1;
    while (end >= 0 && !isdigit(static_cast<unsigned char>(s[static_cast<size_t>(end)]))) {
        --end;
    }
    if (end < 0) return false;
    int start = end;
    while (start > 0 && isdigit(static_cast<unsigned char>(s[static_cast<size_t>(start - 1)]))) {
        --start;
    }
    int val = 0;
    for (int i = start; i <= end; ++i) {
        val = val * 10 + (s[static_cast<size_t>(i)] - '0');
        if (val > 1000000) return false;
    }
    outVal = val;
    return true;
}

bool ParsePositiveIntAt(const char* p, int& outVal, const char** outEnd = nullptr) {
    if (!p || !isdigit(static_cast<unsigned char>(*p))) return false;
    int val = 0;
    while (isdigit(static_cast<unsigned char>(*p))) {
        val = val * 10 + (*p - '0');
        if (val > 1000000) return false;
        ++p;
    }
    outVal = val;
    if (outEnd) *outEnd = p;
    return true;
}

bool IsCustomPediaSeenEncodedKey(long long encodedKey) {
    if (encodedKey < 0) return false;
    if ((encodedKey >> 32) != 0) return false;
    long long type = (encodedKey >> 24) & 0xFF;
    long long num  = encodedKey & 0xFFFFFF;
    if (type == 0) return num >= FIRST_CUSTOM_CARD_ID;
    if (type == 1) return num >= FIRST_CUSTOM_ENEMY_ID;
    return false;
}

RValue MakePediaSeenKey(int type, int number) {
    long long encoded = (static_cast<long long>(type & 0xFF) << 24) |
                        (static_cast<long long>(number) & 0xFFFFFF);
    return RValue::FromInt64(encoded);
}

RValue ReconstructStrippedSeenNumKey(const StrippedPediaSeenNum& entry) {
    if (entry.keyKind == VALUE_INT64) {
        return RValue::FromInt64(entry.keyI64);
    }
    if (entry.keyKind == VALUE_INT32) {
        RValue rv;
        rv.I32 = entry.keyI32;
        rv.Flags = 0;
        rv.Kind = VALUE_INT32;
        return rv;
    }
    return RValue::FromDouble(entry.keyDouble);
}

bool IsCustomPediaSeenStrKey(const std::string& key) {
    std::string low = key;
    for (char& c : low) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));

    bool allDigits = !low.empty();
    for (char c : low) {
        if (!isdigit(static_cast<unsigned char>(c))) {
            allDigits = false;
            break;
        }
    }
    if (allDigits) {
        errno = 0;
        char* endPtr = nullptr;
        long long parsed = std::strtoll(low.c_str(), &endPtr, 10);
        if (errno != ERANGE && endPtr && *endPtr == '\0') {
            return IsCustomPediaSeenEncodedKey(parsed);
        }
        return false;
    }

    int num = -1;
    if (!ExtractLastInt(low, num)) return false;

    if (low.find("tile") != std::string::npos ||
        low.find("crd") != std::string::npos ||
        low.rfind("0_", 0) == 0) {
        return num >= FIRST_CUSTOM_CARD_ID;
    }
    if (low.find("enemy") != std::string::npos ||
        low.find("mnstr") != std::string::npos ||
        low.rfind("1_", 0) == 0) {
        return num >= FIRST_CUSTOM_ENEMY_ID;
    }
    return false;
}

// Returns true if (section, key) targets one of our custom card/enemy IDs.
// When it returns true, `outFound` says whether that exact key exists and `outVal` receives the text.
bool MatchCustomEncycloIniKey(const char* section, const char* key, bool& outFound, std::string& outVal) {
    outFound = false;
    outVal.clear();
    if (!section || !key || !section[0] || !key[0]) return false;

    if (strcmp(section, "cardroad") == 0 && strncmp(key, "crd", 3) == 0) {
        const char* afterId = nullptr;
        int cid = -1;
        if (!ParsePositiveIntAt(key + 3, cid, &afterId)) return false;
        if (cid < FIRST_CUSTOM_CARD_ID || !afterId || afterId[0] != '_') return false;
        int suffix = -1;
        const char* afterSuf = nullptr;
        if (!ParsePositiveIntAt(afterId + 1, suffix, &afterSuf) || (afterSuf && afterSuf[0] != '\0')) return false;

        const CustomCardDef* def = FindCustomCard(cid);
        if (!def) return true;
        if (suffix == 1) {
            outVal = def->name;
            outFound = true;
        } else if (suffix == 2) {
            if (!def->flavor.empty()) {
                outVal = NormalizeGmlText(def->flavor);
                outFound = true;
            }
        } else if (suffix == 3) {
            if (!def->effectsUtf8.empty()) {
                outVal = NormalizeGmlText(def->effectsUtf8);
                outFound = true;
            }
        } else if (suffix == 4) {
            if (!def->encycloNotes.empty()) {
                outVal = NormalizeGmlText(def->encycloNotes);
                outFound = true;
            }
        }
        return true;
    }

    if (strcmp(section, "monster_names") == 0 && strncmp(key, "mnstr_name", 10) == 0) {
        const char* afterId = nullptr;
        int eid = -1;
        if (!ParsePositiveIntAt(key + 10, eid, &afterId) || (afterId && afterId[0] != '\0')) return false;
        if (eid < FIRST_CUSTOM_ENEMY_ID) return false;

        const CustomEnemyDef* def = FindCustomEnemy(eid);
        if (def) {
            outVal = def->name;
            outFound = true;
        }
        return true;
    }

    if (strcmp(section, "encyclopedia") == 0) {
        if (strncmp(key, "encyclo_tile", 12) == 0) {
            const char* afterId = nullptr;
            int cid = -1;
            if (!ParsePositiveIntAt(key + 12, cid, &afterId)) return false;
            if (cid < FIRST_CUSTOM_CARD_ID || !afterId || afterId[0] != '_') return false;
            int idx = -1;
            const char* afterIdx = nullptr;
            if (!ParsePositiveIntAt(afterId + 1, idx, &afterIdx) || (afterIdx && afterIdx[0] != '\0')) return false;

            const CustomCardDef* def = FindCustomCard(cid);
            if (def && idx >= 0 && static_cast<size_t>(idx) < def->lore.size()) {
                outVal = NormalizeGmlText(def->lore[static_cast<size_t>(idx)]);
                outFound = true;
            }
            return true;
        }

        if (strncmp(key, "encyclo_enemy", 13) == 0) {
            const char* afterId = nullptr;
            int eid = -1;
            if (!ParsePositiveIntAt(key + 13, eid, &afterId)) return false;
            if (eid < FIRST_CUSTOM_ENEMY_ID || !afterId) return false;

            if (afterId[0] == '\0') {
                const CustomEnemyDef* def = FindCustomEnemy(eid);
                if (def) {
                    if (!def->description.empty()) {
                        outVal = NormalizeGmlText(def->description);
                    } else if (!def->lore.empty()) {
                        outVal = NormalizeGmlText(def->lore[0]);
                    } else {
                        outVal = "A custom creature added by a mod pack.";
                    }
                    outFound = true;
                }
                return true;
            }

            if (afterId[0] == '_') {
                int idx = -1;
                const char* afterIdx = nullptr;
                if (!ParsePositiveIntAt(afterId + 1, idx, &afterIdx) || (afterIdx && afterIdx[0] != '\0')) return false;
                const CustomEnemyDef* def = FindCustomEnemy(eid);
                if (def && idx >= 0 && static_cast<size_t>(idx) < def->lore.size()) {
                    outVal = NormalizeGmlText(def->lore[static_cast<size_t>(idx)]);
                    outFound = true;
                }
                return true;
            }
        }
    }

    return false;
}

} // namespace

std::string NormalizeGmlText(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (char c : raw) {
        if (c == '\r') continue;
        if (c == '\n') out.push_back('#');
        else out.push_back(c);
    }
    return out;
}

void SyncEncyclopediaLists() {
    EnsureStatBuildCardListCoversCustomCards();
    EnsureEnemyStatListsCoverCustomEnemies();
    SyncCustomEnemiesInTypeLists();
    SyncCustomDialoguesOpenList();

    double type0List = YYTK::GetGlobalVar("encyclo_type0").AsDouble(-1.0);
    double type1List = YYTK::GetGlobalVar("encyclo_type1").AsDouble(-1.0);
    double pedia0    = GetPediaListId(0);
    double pedia1    = GetPediaListId(1);

    if (!g_LoggedEncycloStructure && (DsListExists(type0List) || DsListExists(type1List))) {
        g_LoggedEncycloStructure = true;
        LogEncycloListSample("encyclo_type0", type0List);
        LogEncycloListSample("encyclo_type1", type1List);
        double seenMap = YYTK::GetGlobalVar("pedia_seen").AsDouble(-1.0);
        int seenSz = DsMapExists(seenMap)
            ? YYTK::CallBuiltin("ds_map_size", {RValue::FromDouble(seenMap)}).AsInt(-1)
            : -1;
        YYTK::Log(CLR_AQUA, "[Encyclo] pedia_lists[0] size=%d, pedia_lists[1] size=%d, pedia_seen size=%d",
                  DsListExists(pedia0) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(pedia0)}).AsInt(-1) : -1,
                  DsListExists(pedia1) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(pedia1)}).AsInt(-1) : -1,
                  seenSz);
    }

    if (pedia0 >= 0.0 && !g_CustomCards.empty()) {
        int sz0 = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(pedia0)}).AsInt(0);
        if (g_OrigPediaList0Size < 0 && sz0 > 0) {
            g_OrigPediaList0Size = sz0;
            YYTK::Log(CLR_AQUA, "[Encyclo] Recorded vanilla pedia_lists[0] size = %d", sz0);
        }
        while (sz0 <= g_CustomCardMaxId) {
            YYTK::CallBuiltin("ds_list_add", {RValue::FromDouble(pedia0), RValue::FromDouble(0.0)});
            ++sz0;
        }
    }

    if (pedia1 >= 0.0 && !g_CustomEnemies.empty()) {
        int sz1 = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(pedia1)}).AsInt(0);
        if (g_OrigPediaList1Size < 0 && sz1 > 0) {
            g_OrigPediaList1Size = sz1;
            YYTK::Log(CLR_AQUA, "[Encyclo] Recorded vanilla pedia_lists[1] size = %d", sz1);
        }
        while (sz1 <= g_CustomEnemyMaxId) {
            YYTK::CallBuiltin("ds_list_add", {RValue::FromDouble(pedia1), RValue::FromDouble(0.0)});
            ++sz1;
        }
    }

    double seenMap = YYTK::GetGlobalVar("pedia_seen").AsDouble(-1.0);
    bool hasSeenMap = DsMapExists(seenMap);

    for (const auto& def : g_CustomCards) {
        if (def.encycloHidden) continue;
        InsertIntoEncycloSection(type0List, CardEncycloSectionIndex(def.cardType), def.id);
        int maxLore = static_cast<int>(def.lore.size());
        int unlockedTexts = std::max(0, std::min(def.unlockedLoreCount, maxLore));
        if (pedia0 >= 0.0) {
            YYTK::CallBuiltin("ds_list_replace", {
                RValue::FromDouble(pedia0),
                RValue::FromDouble(static_cast<double>(def.id)),
                RValue::FromDouble(static_cast<double>(unlockedTexts))
            });
        }
        if (hasSeenMap) {
            RValue seenKey = MakePediaSeenKey(0, def.id);
            if (YYTK::CallBuiltin("ds_map_exists", {RValue::FromDouble(seenMap), seenKey}).AsDouble(0.0) < 0.5) {
                YYTK::CallBuiltin("ds_map_set", {RValue::FromDouble(seenMap), seenKey, RValue::FromBool(true)});
            }
        }
    }

    for (const auto& def : g_CustomEnemies) {
        if (def.encycloHidden) continue;
        InsertIntoEncycloSection(type1List, def.encycloSection, def.id);
        int maxLore = static_cast<int>(def.lore.size());
        int unlockedTexts = std::max(0, std::min(def.unlockedLoreCount, maxLore));
        if (pedia1 >= 0.0) {
            YYTK::CallBuiltin("ds_list_replace", {
                RValue::FromDouble(pedia1),
                RValue::FromDouble(static_cast<double>(def.id)),
                RValue::FromDouble(static_cast<double>(unlockedTexts))
            });
        }
        if (hasSeenMap) {
            RValue seenKey = MakePediaSeenKey(1, def.id);
            if (YYTK::CallBuiltin("ds_map_exists", {RValue::FromDouble(seenMap), seenKey}).AsDouble(0.0) < 0.5) {
                YYTK::CallBuiltin("ds_map_set", {RValue::FromDouble(seenMap), seenKey, RValue::FromBool(true)});
            }
        }
    }
}

void StripCustomEncyclopediaSaveData(EncycloSaveBackup& backup) {
    backup.trimmedPedia0Values.clear();
    backup.trimmedPedia1Values.clear();
    backup.strippedSeenStrKeys.clear();
    backup.strippedSeenNumKeys.clear();

    double pedia0 = GetPediaListId(0);
    if (pedia0 >= 0.0 && g_OrigPediaList0Size > 0) {
        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(pedia0)}).AsInt(0);
        for (int i = g_OrigPediaList0Size; i < sz; ++i) {
            double val = YYTK::CallBuiltin("ds_list_find_value", {
                RValue::FromDouble(pedia0),
                RValue::FromDouble(static_cast<double>(i))
            }).AsDouble(0.0);
            backup.trimmedPedia0Values.push_back(val);
        }
        for (int i = sz - 1; i >= g_OrigPediaList0Size; --i) {
            YYTK::CallBuiltin("ds_list_delete", {
                RValue::FromDouble(pedia0),
                RValue::FromDouble(static_cast<double>(i))
            });
        }
    }

    double pedia1 = GetPediaListId(1);
    if (pedia1 >= 0.0 && g_OrigPediaList1Size > 0) {
        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(pedia1)}).AsInt(0);
        for (int i = g_OrigPediaList1Size; i < sz; ++i) {
            double val = YYTK::CallBuiltin("ds_list_find_value", {
                RValue::FromDouble(pedia1),
                RValue::FromDouble(static_cast<double>(i))
            }).AsDouble(0.0);
            backup.trimmedPedia1Values.push_back(val);
        }
        for (int i = sz - 1; i >= g_OrigPediaList1Size; --i) {
            YYTK::CallBuiltin("ds_list_delete", {
                RValue::FromDouble(pedia1),
                RValue::FromDouble(static_cast<double>(i))
            });
        }
    }

    double seenMap = YYTK::GetGlobalVar("pedia_seen").AsDouble(-1.0);
    if (DsMapExists(seenMap)) {
        int mapSz = YYTK::CallBuiltin("ds_map_size", {RValue::FromDouble(seenMap)}).AsInt(0);
        if (mapSz > 0) {
            RValue key = YYTK::CallBuiltin("ds_map_find_first", {RValue::FromDouble(seenMap)});
            for (int guard = 0; guard < mapSz + 16; ++guard) {
                int kind = key.Kind & 0x0FFFFFF;
                if (kind == VALUE_UNDEFINED || kind == VALUE_UNSET) break;

                if (kind == VALUE_STRING) {
                    const char* cs = key.AsCStr();
                    std::string ks = cs ? cs : "";
                    if (IsCustomPediaSeenStrKey(ks)) {
                        double val = YYTK::CallBuiltin("ds_map_find_value", {
                            RValue::FromDouble(seenMap),
                            key
                        }).AsDouble(1.0);
                        backup.strippedSeenStrKeys.emplace_back(ks, val);
                    }
                } else if (kind == VALUE_REAL || kind == VALUE_INT32 || kind == VALUE_INT64) {
                    bool isInteger = false;
                    long long encoded = -1;
                    if (kind == VALUE_INT64) {
                        encoded = key.I64;
                        isInteger = true;
                    } else if (kind == VALUE_INT32) {
                        encoded = static_cast<long long>(key.I32);
                        isInteger = true;
                    } else if (std::isfinite(key.Real)) {
                        encoded = static_cast<long long>(llround(key.Real));
                        isInteger = (fabs(key.Real - static_cast<double>(encoded)) < 0.001);
                    }
                    if (isInteger && IsCustomPediaSeenEncodedKey(encoded)) {
                        double val = YYTK::CallBuiltin("ds_map_find_value", {
                            RValue::FromDouble(seenMap),
                            key
                        }).AsDouble(1.0);
                        StrippedPediaSeenNum entry;
                        entry.keyKind = kind;
                        entry.keyI64 = key.I64;
                        entry.keyI32 = key.I32;
                        entry.keyDouble = key.Real;
                        entry.val = val;
                        backup.strippedSeenNumKeys.push_back(entry);
                    }
                }

                key = YYTK::CallBuiltin("ds_map_find_next", {RValue::FromDouble(seenMap), key});
            }

            for (const auto& kv : backup.strippedSeenStrKeys) {
                YYTK::CallBuiltin("ds_map_delete", {
                    RValue::FromDouble(seenMap),
                    YYTK::MakeString(kv.first.c_str())
                });
            }
            for (const auto& entry : backup.strippedSeenNumKeys) {
                YYTK::CallBuiltin("ds_map_delete", {
                    RValue::FromDouble(seenMap),
                    ReconstructStrippedSeenNumKey(entry)
                });
            }
        }
    }

    StripCustomDialoguesOpen(backup);
}

void RestoreCustomEncyclopediaSaveData(const EncycloSaveBackup& backup) {
    double pedia0 = GetPediaListId(0);
    if (pedia0 >= 0.0) {
        for (double val : backup.trimmedPedia0Values) {
            YYTK::CallBuiltin("ds_list_add", {
                RValue::FromDouble(pedia0),
                RValue::FromDouble(val)
            });
        }
    }

    double pedia1 = GetPediaListId(1);
    if (pedia1 >= 0.0) {
        for (double val : backup.trimmedPedia1Values) {
            YYTK::CallBuiltin("ds_list_add", {
                RValue::FromDouble(pedia1),
                RValue::FromDouble(val)
            });
        }
    }

    double seenMap = YYTK::GetGlobalVar("pedia_seen").AsDouble(-1.0);
    if (DsMapExists(seenMap)) {
        for (const auto& kv : backup.strippedSeenStrKeys) {
            YYTK::CallBuiltin("ds_map_set", {
                RValue::FromDouble(seenMap),
                YYTK::MakeString(kv.first.c_str()),
                RValue::FromDouble(kv.second)
            });
        }
        for (const auto& entry : backup.strippedSeenNumKeys) {
            YYTK::CallBuiltin("ds_map_set", {
                RValue::FromDouble(seenMap),
                ReconstructStrippedSeenNumKey(entry),
                RValue::FromDouble(entry.val)
            });
        }
    }

    RestoreCustomDialoguesOpen(backup);
}

RValue* __cdecl HookFileIniKeyExists(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 3 && args && args[1] && args[2]) {
        const char* sec = args[1]->AsCStr();
        const char* key = args[2]->AsCStr();
        bool found = false;
        std::string val;
        if (MatchCustomEncycloIniKey(sec, key, found, val) ||
            MatchCustomDialogueIniKey(sec, key, found, val)) {
            if (!g_LoggedIniLookup) {
                g_LoggedIniLookup = true;
                YYTK::Log(CLR_AQUA, "[Encyclo] First custom file_ini_key_exists([%s] %s) -> %d",
                          sec ? sec : "", key ? key : "", found ? 1 : 0);
            }
            if (result) *result = RValue::FromDouble(found ? 1.0 : 0.0);
            return result;
        }
    }
    return OrigFileIniKeyExists(self, other, result, argc, args);
}

RValue* __cdecl HookFileIniReadString(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 3 && args && args[1] && args[2]) {
        const char* sec = args[1]->AsCStr();
        const char* key = args[2]->AsCStr();
        bool found = false;
        std::string val;
        if ((MatchCustomEncycloIniKey(sec, key, found, val) ||
             MatchCustomDialogueIniKey(sec, key, found, val)) && found) {
            if (result) *result = YYTK::MakeString(val.c_str());
            return result;
        }
    }
    return OrigFileIniReadString(self, other, result, argc, args);
}

RValue* __cdecl HookIsEntryUnlocked(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    int type = self ? YYTK::GetInstVar(self, "type").AsInt(-1) : -1;
    int num  = self ? YYTK::GetInstVar(self, "number").AsInt(-1) : -1;
    if (argc >= 2 && args && args[0] && args[1]) {
        int a0k = args[0]->Kind & 0x0FFFFFF;
        int a1k = args[1]->Kind & 0x0FFFFFF;
        if (a0k == VALUE_REAL || a0k == VALUE_INT32 || a0k == VALUE_INT64 || a0k == VALUE_BOOL) {
            type = args[0]->AsInt(type);
        }
        if (a1k == VALUE_REAL || a1k == VALUE_INT32 || a1k == VALUE_INT64 || a1k == VALUE_BOOL) {
            num = args[1]->AsInt(num);
        }
    }

    if (type == 0) {
        if (const CustomCardDef* def = FindCustomCard(num)) {
            if (!g_LoggedUnlockArgs) {
                g_LoggedUnlockArgs = true;
                YYTK::Log(CLR_AQUA, "[Encyclo] First custom ___is_entry_unlocked: argc=%d type=%d num=%d",
                          argc, type, num);
            }
            EnsureStatBuildCardListCoversCustomCards();
            int built = ReadStatListCount("stat_build_card_list", def->id);
            bool unlocked = def->encycloUnlocked || (built > 0);
            if (self) {
                YYTK::SetInstVar(self, "name",    YYTK::MakeString(unlocked ? def->name.c_str() : "???"));
                YYTK::SetInstVar(self, "howmany", RValue::FromDouble(static_cast<double>(built)));
                YYTK::SetInstVar(self, "notopen", RValue::FromDouble(unlocked ? 0.0 : 1.0));
            }
            if (result) *result = RValue::FromDouble(unlocked ? 1.0 : 0.0);
            return result;
        }
    } else if (type == 1) {
        if (const CustomEnemyDef* def = FindCustomEnemy(num)) {
            if (!g_LoggedUnlockArgs) {
                g_LoggedUnlockArgs = true;
                YYTK::Log(CLR_AQUA, "[Encyclo] First custom ___is_entry_unlocked: argc=%d type=%d num=%d",
                          argc, type, num);
            }
            EnsureEnemyStatListsCoverCustomEnemies();
            int kills = std::max(ReadStatListCount("stat_kill_list", def->id), def->killCount);
            bool unlocked = def->encycloUnlocked || (kills > 0) || (def->encycloUnlockOnEncounter && def->encounteredEver);
            if (self) {
                YYTK::SetInstVar(self, "name",    YYTK::MakeString(unlocked ? def->name.c_str() : "???"));
                YYTK::SetInstVar(self, "howmany", RValue::FromDouble(static_cast<double>(kills)));
                YYTK::SetInstVar(self, "notopen", RValue::FromDouble(unlocked ? 0.0 : 1.0));
            }
            if (result) *result = RValue::FromDouble(unlocked ? 1.0 : 0.0);
            return result;
        }
    }

    return OrigIsEntryUnlocked(self, other, result, argc, args);
}

void PostPatchEncycloButtonOther10(CInstance* self) {
    if (!self) return;
    int type = YYTK::GetInstVar(self, "type").AsInt(-1);
    int num  = YYTK::GetInstVar(self, "number").AsInt(-1);

    if (type == 0) {
        if (const CustomCardDef* def = FindCustomCard(num)) {
            int notOpen = YYTK::GetInstVar(self, "notopen").AsInt(0);
            if (notOpen == 0) {
                YYTK::SetInstVar(self, "name", YYTK::MakeString(def->name.c_str()));
            }
            double unlocked = static_cast<double>(std::max(0, std::min(def->unlockedLoreCount, static_cast<int>(def->lore.size()))));
            YYTK::SetInstVar(self, "max_texts", RValue::FromDouble(static_cast<double>(def->lore.size())));
            YYTK::SetInstVar(self, "num_texts", RValue::FromDouble(notOpen == 0 ? unlocked : 0.0));
            YYTK::SetInstVar(self, "is_new",    RValue::FromDouble(0.0));
            YYTK::SetInstVar(self, "star_show", RValue::FromDouble(0.0));
            return;
        }
    } else if (type == 1) {
        if (const CustomEnemyDef* def = FindCustomEnemy(num)) {
            int notOpen = YYTK::GetInstVar(self, "notopen").AsInt(0);
            if (notOpen == 0) {
                YYTK::SetInstVar(self, "name", YYTK::MakeString(def->name.c_str()));
            }
            double unlocked = static_cast<double>(std::max(0, std::min(def->unlockedLoreCount, static_cast<int>(def->lore.size()))));
            YYTK::SetInstVar(self, "max_texts", RValue::FromDouble(static_cast<double>(def->lore.size())));
            YYTK::SetInstVar(self, "num_texts", RValue::FromDouble(notOpen == 0 ? unlocked : 0.0));
            YYTK::SetInstVar(self, "is_new",    RValue::FromDouble(0.0));
            YYTK::SetInstVar(self, "star_show", RValue::FromDouble(0.0));
            return;
        }
    }

    // Vanilla buttons only initialize num_texts in Step_0; if spawned mid-frame, Draw_0 can run first and throw.
    RValue nt = YYTK::GetInstVar(self, "num_texts");
    int ntKind = nt.Kind & 0x0FFFFFF;
    if (ntKind != VALUE_REAL && ntKind != VALUE_INT32 && ntKind != VALUE_INT64) {
        double val = 0.0;
        double pList = GetPediaListId(type);
        if (pList >= 0.0 && num >= 0) {
            int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(pList)}).AsInt(0);
            if (num < sz) {
                RValue lv = YYTK::CallBuiltin("ds_list_find_value", {
                    RValue::FromDouble(pList),
                    RValue::FromDouble(static_cast<double>(num))
                });
                int lvk = lv.Kind & 0x0FFFFFF;
                if (lvk == VALUE_REAL || lvk == VALUE_INT32 || lvk == VALUE_INT64 || lvk == VALUE_BOOL) {
                    val = lv.AsDouble(0.0);
                }
            }
        }
        YYTK::SetInstVar(self, "num_texts", RValue::FromDouble(val));
    }
}

void PostPatchEncycloRazdelOpenOther10(CInstance* /*self*/) {
    int encCnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_CAMP_ENCYCLO))}).AsInt(0);
    if (encCnt <= 0) return;
    double encId = YYTK::CallBuiltin("instance_find", {
        RValue::FromDouble(static_cast<double>(OBJ_O_CAMP_ENCYCLO)),
        RValue::FromDouble(0.0)
    }).AsDouble(-1.0);
    if (encId <= 0.0) return;

    int type = YYTK::GetInstVar(encId, "type").AsInt(-1);
    int sel  = YYTK::GetInstVar(encId, "select").AsInt(-1);
    double pList = GetPediaListId(type);
    if (pList < 0.0 || sel < 0) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(pList)}).AsInt(0);
    if (sel >= sz) return;

    int newCount = YYTK::CallBuiltin("ds_list_find_value", {
        RValue::FromDouble(pList),
        RValue::FromDouble(static_cast<double>(sel))
    }).AsInt(0);

    if (type == 0) {
        if (CustomCardDef* def = FindCustomCard(sel)) {
            int maxLore = static_cast<int>(def->lore.size());
            int clamped = std::max(0, std::min(newCount, maxLore));
            if (clamped != def->unlockedLoreCount) {
                def->unlockedLoreCount = clamped;
                if (!g_AutoTestBlockDiskWrites) SaveConfig();
                YYTK::Log(CLR_GREEN, "[Encyclo] Unlocked lore article %d/%d for card '%s' (id=%d).",
                          clamped, maxLore, def->name.c_str(), def->id);
            }
        }
    } else if (type == 1) {
        if (CustomEnemyDef* def = FindCustomEnemy(sel)) {
            int maxLore = static_cast<int>(def->lore.size());
            int clamped = std::max(0, std::min(newCount, maxLore));
            if (clamped != def->unlockedLoreCount) {
                def->unlockedLoreCount = clamped;
                if (!g_AutoTestBlockDiskWrites) SaveConfig();
                YYTK::Log(CLR_GREEN, "[Encyclo] Unlocked lore article %d/%d for enemy '%s' (id=%d).",
                          clamped, maxLore, def->name.c_str(), def->id);
            }
        }
    }
}

RValue* __cdecl HookEncyclopediaDraw(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    int type = self ? YYTK::GetInstVar(self, "type").AsInt(-1) : -1;
    int sel  = self ? YYTK::GetInstVar(self, "select").AsInt(-1) : -1;

    if (type == 0 && FindCustomCard(sel) != nullptr) {
        EnsureStatBuildCardListCoversCustomCards();
        SyncCustomDialoguesOpenList();
        ++g_EncycloCustomCardDrawCount;
        if (!g_LoggedDrawArgs) {
            g_LoggedDrawArgs = true;
            YYTK::Log(CLR_AQUA, "[Encyclo] Delegating custom card id=%d to native ___encyclopedia_draw.", sel);
        }
    } else if (type == 1 && FindCustomEnemy(sel) != nullptr) {
        EnsureEnemyStatListsCoverCustomEnemies();
        SyncCustomEnemiesInTypeLists();
        SyncCustomDialoguesOpenList();
        ++g_EncycloCustomEnemyDrawCount;
        if (!g_LoggedDrawArgs) {
            g_LoggedDrawArgs = true;
            YYTK::Log(CLR_AQUA, "[Encyclo] Delegating custom enemy id=%d to native ___encyclopedia_draw.", sel);
        }
    }

    bool prevInEncDraw = g_InEncyclopediaDraw;
    g_InEncyclopediaDraw = true;
    RValue* ret = OrigEncyclopediaDraw(self, other, result, argc, args);
    g_InEncyclopediaDraw = prevInEncDraw;
    double argX = (argc >= 1 && args && args[0]) ? args[0]->AsDouble(199.0) : 199.0;
    double argY = (argc >= 2 && args && args[1]) ? args[1]->AsDouble(32.0) : 32.0;
    PostPatchEncyclopediaDialogues(self, argX, argY);
    return ret;
}

RValue* __cdecl HookEncyclopediaDrawEnemySprite(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    int obj = self ? YYTK::GetInstVar(self, "object_index").AsInt(-1) : -1;
    int eid = -1;
    if (obj == OBJ_O_CAMP_ENCYCLO_ENEMYSPRITE) {
        eid = YYTK::GetInstVar(self, "enemy").AsInt(-1);
    } else if (obj == OBJ_O_CAMP_ENCYCLO && YYTK::GetInstVar(self, "type").AsInt(-1) == 1) {
        eid = YYTK::GetInstVar(self, "select").AsInt(-1);
    }

    CustomEnemyDef* def = FindCustomEnemy(eid);
    if (!def || (def->encycloFrameSpr < 0 && def->encycloFrameW <= 0)) {
        return OrigEncyclopediaDrawEnemySprite(self, other, result, argc, args);
    }

    int frameSpr = EnsureCustomEnemyEncycloFrameSprite(*def);
    if (frameSpr < 0) {
        return OrigEncyclopediaDrawEnemySprite(self, other, result, argc, args);
    }

    double sprList = YYTK::GetInstVar(self, "spr_list").AsDouble(-1.0);
    int sprNum = YYTK::GetInstVar(self, "spr_num").AsInt(0);
    int curSpr = def->idleSpr;
    if (DsListExists(sprList)) {
        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(sprList)}).AsInt(0);
        if (sz > 0) {
            int idx = std::max(0, std::min(sprNum, sz - 1));
            curSpr = YYTK::CallBuiltin("ds_list_find_value", {
                RValue::FromDouble(sprList),
                RValue::FromDouble(static_cast<double>(idx))
            }).AsInt(def->idleSpr);
        }
    }

    double imgIdx = YYTK::GetInstVar(self, "image_index").AsDouble(0.0);
    double sxPos  = YYTK::GetInstVar(self, "x").AsDouble(0.0);
    double syPos  = YYTK::GetInstVar(self, "y").AsDouble(0.0);
    double ramx   = YYTK::GetInstVar(self, "ramx").AsDouble(0.0);
    double alpha  = YYTK::GetInstVar(self, "image_alpha").AsDouble(1.0);

    int fw = YYTK::CallBuiltin("sprite_get_width",  {RValue::FromDouble(static_cast<double>(frameSpr))}).AsInt(0);
    int fh = YYTK::CallBuiltin("sprite_get_height", {RValue::FromDouble(static_cast<double>(frameSpr))}).AsInt(0);
    double idleOx = YYTK::CallBuiltin("sprite_get_xoffset", {RValue::FromDouble(static_cast<double>(def->idleSpr))}).AsDouble(0.0);
    double idleOy = YYTK::CallBuiltin("sprite_get_yoffset", {RValue::FromDouble(static_cast<double>(def->idleSpr))}).AsDouble(0.0);
    double boxX = (ramx > 0.0) ? (ramx + 5.0) : (sxPos - 60.0);
    double boxY = syPos;

    static bool s_LoggedCustomFrame = false;
    if (!s_LoggedCustomFrame) {
        s_LoggedCustomFrame = true;
        YYTK::Log(CLR_AQUA,
                  "[Encyclo] Custom frame draw obj=%d eid=%d pos=(%.1f,%.1f) ramx=%.1f idleOff=(%.1f,%.1f) box=(%.1f,%.1f) size=%dx%d curSpr=%d",
                  obj, eid, sxPos, syPos, ramx, idleOx, idleOy, boxX, boxY, fw, fh, curSpr);
    }

    double prevCol = YYTK::CallBuiltin("draw_get_color", {}).AsDouble(16777215.0);
    double prevAlp = YYTK::CallBuiltin("draw_get_alpha", {}).AsDouble(1.0);
    YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(0.0)});
    YYTK::CallBuiltin("draw_set_alpha", {RValue::FromDouble(alpha)});
    YYTK::CallBuiltin("draw_rectangle", {
        RValue::FromDouble(boxX),
        RValue::FromDouble(boxY),
        RValue::FromDouble(boxX + static_cast<double>(fw) - 1.0),
        RValue::FromDouble(boxY + static_cast<double>(fh) - 1.0),
        RValue::FromBool(false)
    });
    YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(prevCol)});
    YYTK::CallBuiltin("draw_set_alpha", {RValue::FromDouble(prevAlp)});

    int cw = YYTK::CallBuiltin("sprite_get_width",  {RValue::FromDouble(static_cast<double>(curSpr))}).AsInt(fw);
    int ch = YYTK::CallBuiltin("sprite_get_height", {RValue::FromDouble(static_cast<double>(curSpr))}).AsInt(fh);
    double cox = YYTK::CallBuiltin("sprite_get_xoffset", {RValue::FromDouble(static_cast<double>(curSpr))}).AsDouble(0.0);
    double coy = YYTK::CallBuiltin("sprite_get_yoffset", {RValue::FromDouble(static_cast<double>(curSpr))}).AsDouble(0.0);
    double drawX = boxX + std::floor((static_cast<double>(fw) - static_cast<double>(cw)) * 0.5) + (static_cast<double>(cw) - cox);
    double drawY = boxY + std::floor((static_cast<double>(fh) - static_cast<double>(ch)) * 0.5) + coy;

    YYTK::CallBuiltin("draw_sprite_ext", {
        RValue::FromDouble(static_cast<double>(curSpr)),
        RValue::FromDouble(imgIdx),
        RValue::FromDouble(drawX),
        RValue::FromDouble(drawY),
        RValue::FromDouble(-1.0),
        RValue::FromDouble(1.0),
        RValue::FromDouble(0.0),
        RValue::FromDouble(16777215.0),
        RValue::FromDouble(alpha)
    });

    YYTK::CallBuiltin("draw_sprite_ext", {
        RValue::FromDouble(static_cast<double>(frameSpr)),
        RValue::FromDouble(0.0),
        RValue::FromDouble(boxX),
        RValue::FromDouble(boxY),
        RValue::FromDouble(1.0),
        RValue::FromDouble(1.0),
        RValue::FromDouble(0.0),
        RValue::FromDouble(16777215.0),
        RValue::FromDouble(alpha)
    });

    if (result) *result = RValue::FromDouble(0.0);
    return result;
}

} // namespace CustomCardMod
