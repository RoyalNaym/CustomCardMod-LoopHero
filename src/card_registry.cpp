#include "mod_state.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace CustomCardMod {

std::string ToLowerAscii(std::string s);

// ---------------------------------------------------------------------------
// Pack discovery & path resolution
// ---------------------------------------------------------------------------
namespace {

bool FileExistsRegular(const std::string& path) {
    if (path.empty()) return false;
    DWORD attr = GetFileAttributesA(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

std::string NormalizeSlashes(std::string s) {
    for (char& c : s) {
        if (c == '/') c = '\\';
    }
    return s;
}

void GetConfigPathLocal(char* out, size_t cap) {
    snprintf(out, cap, "%s\\Assets\\CustomCard\\config.ini", YYTK::g_ExeDir);
}

struct TempFileCleaner {
    std::vector<std::string> paths;
    void Track(const std::string& p) {
        if (!p.empty()) paths.push_back(p);
    }
    ~TempFileCleaner() {
        for (const auto& p : paths) {
            DeleteFileA(p.c_str());
        }
    }
};

void ApplyPlacementRule(CustomCardDef& def, const std::string& rawRule) {
    std::string r = ToLowerAscii(rawRule);
    if (r == "road") {
        def.swapPlaceId = CEMETERY_CARD_ID;
        def.placeObjId  = OBJ_O_ROAD;
    } else if (r == "roadside" || r == "adjacent_road") {
        def.swapPlaceId = VAMPIRE_MANSION_CARD_ID;
        def.placeObjId  = OBJ_O_NOT_ROAD;
    } else if (r == "landscape" || r == "any" || r == "not_road") {
        def.swapPlaceId = MEADOW_CARD_ID;
        def.placeObjId  = OBJ_O_NOT_ROAD;
    } else {
        YYTK::Log(CLR_YELLOW, "Card %s has unknown placement rule '%s'; keeping default.",
                  def.key.c_str(), rawRule.c_str());
    }
}

int ParseSoundCardId(const JsonValue* v, int defaultId) {
    if (!v) return defaultId;
    if (v->IsNumber()) return static_cast<int>(llround(v->numVal));
    if (v->IsString()) {
        std::string s = ToLowerAscii(v->strVal);
        if (s == "water" || s == "river")                  return RIVER_CARD_ID;
        if (s == "stone" || s == "crystal" || s == "chrono") return CHRONO_CARD_ID;
        if (s == "rock")                                   return ROCK_CARD_ID;
        if (s == "meadow" || s == "grass")                 return MEADOW_CARD_ID;
        if (s == "road" || s == "cemetery")                return CEMETERY_CARD_ID;
        if (s == "vampire" || s == "building")             return VAMPIRE_MANSION_CARD_ID;
    }
    return defaultId;
}

int FindParsedCardIndexByKey(const std::vector<CustomCardDef>& cards,
                             const std::string& ref,
                             const std::string& preferPackId) {
    if (ref.empty()) return -1;
    size_t colon = ref.find(':');
    if (colon != std::string::npos) {
        std::string pId = ref.substr(0, colon);
        std::string k   = ref.substr(colon + 1);
        for (size_t i = 0; i < cards.size(); ++i) {
            if (cards[i].packId == pId && cards[i].key == k) return static_cast<int>(i);
        }
        return -1;
    }
    if (!preferPackId.empty()) {
        for (size_t i = 0; i < cards.size(); ++i) {
            if (cards[i].packId == preferPackId && cards[i].key == ref) return static_cast<int>(i);
        }
    }
    for (size_t i = 0; i < cards.size(); ++i) {
        if (cards[i].key == ref) return static_cast<int>(i);
    }
    return -1;
}

} // namespace

void DiscoverEnabledPacks() {
    g_LoadedPacks.clear();

    char customRoot[MAX_PATH];
    snprintf(customRoot, sizeof(customRoot), "%s\\Assets\\CustomCard", YYTK::g_ExeDir);
    CreateDirectoryA(customRoot, nullptr);

    char packsRoot[MAX_PATH];
    snprintf(packsRoot, sizeof(packsRoot), "%s\\Assets\\CustomCard\\packs", YYTK::g_ExeDir);
    CreateDirectoryA(packsRoot, nullptr);

    char cfgPath[MAX_PATH];
    GetConfigPathLocal(cfgPath, sizeof(cfgPath));

    char searchPattern[MAX_PATH];
    snprintf(searchPattern, sizeof(searchPattern), "%s\\*", packsRoot);

    std::vector<std::string> packDirs;
    WIN32_FIND_DATAA fd{};
    HANDLE hFind = FindFirstFileA(searchPattern, &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) continue;
            if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
            packDirs.emplace_back(fd.cFileName);
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }

    std::sort(packDirs.begin(), packDirs.end());

    for (const auto& packId : packDirs) {
        LoadedPackInfo info;
        info.id = packId;
        info.name = packId;
        info.dirPath = std::string(packsRoot) + "\\" + packId;
        info.enabled = true;

        std::string manifestPath = info.dirPath + "\\pack.json";
        if (FileExistsRegular(manifestPath)) {
            JsonValue root;
            std::string err;
            if (ParseJsonFile(manifestPath.c_str(), root, err) && root.IsObject()) {
                std::string n = root.GetString("name");
                if (!n.empty()) info.name = n;
                info.author = root.GetString("author");
                info.version = root.GetString("version");
                info.description = root.GetString("description");
                info.enabled = root.GetBool("enabled", true);
            } else {
                YYTK::Log(CLR_YELLOW, "Failed to parse %s: %s (using defaults).", manifestPath.c_str(), err.c_str());
            }
        }

        int cfgOverride = GetPrivateProfileIntA("Packs", packId.c_str(), -1, cfgPath);
        if (cfgOverride == 0) info.enabled = false;
        else if (cfgOverride == 1) info.enabled = true;

        if (info.enabled) {
            YYTK::Log(CLR_AQUA, "Discovered pack '%s' (%s%s%s) -> %s",
                      info.id.c_str(),
                      info.name.c_str(),
                      info.version.empty() ? "" : " v",
                      info.version.c_str(),
                      info.dirPath.c_str());
            g_LoadedPacks.push_back(std::move(info));
        } else {
            YYTK::Log(CLR_YELLOW, "Skipping disabled pack '%s' (%s).", info.id.c_str(), info.name.c_str());
        }
    }

    YYTK::Log(CLR_GREEN, "Discovered %zu enabled pack(s) in Assets\\CustomCard\\packs.", g_LoadedPacks.size());
}

std::string ResolvePackAssetPath(const std::string& relFile,
                                 const std::string& jsonDir,
                                 const std::string& packDir) {
    if (relFile.empty()) return std::string();
    std::string rel = NormalizeSlashes(relFile);
    if (rel.size() >= 2 && rel[1] == ':') return rel;

    if (!jsonDir.empty()) {
        std::string p = jsonDir + "\\" + rel;
        if (FileExistsRegular(p)) return p;
    }
    if (!packDir.empty()) {
        std::string pSprites = packDir + "\\sprites\\" + rel;
        if (FileExistsRegular(pSprites)) return pSprites;

        std::string pRoot = packDir + "\\" + rel;
        if (FileExistsRegular(pRoot)) return pRoot;

        return pSprites;
    }
    return rel;
}

// ---------------------------------------------------------------------------
// Card registry & config persistence (keeps vanilla save files clean)
// ---------------------------------------------------------------------------
CustomCardDef* FindCustomCard(int cid) {
    for (auto& def : g_CustomCards) {
        if (def.id == cid) return &def;
    }
    return nullptr;
}

CustomCardDef* FindCustomCardByKey(const std::string& key, const std::string& preferPackId) {
    if (key.empty()) return nullptr;
    size_t colon = key.find(':');
    if (colon != std::string::npos) {
        std::string pId = key.substr(0, colon);
        std::string k   = key.substr(colon + 1);
        for (auto& def : g_CustomCards) {
            if (def.packId == pId && def.key == k) return &def;
        }
        return nullptr;
    }
    if (!preferPackId.empty()) {
        for (auto& def : g_CustomCards) {
            if (def.packId == preferPackId && def.key == key) return &def;
        }
    }
    for (auto& def : g_CustomCards) {
        if (def.key == key) return &def;
    }
    return nullptr;
}

bool IsPaddingCardId(int cid) {
    return g_OrigCardFaceCount > 0 &&
           cid >= g_OrigCardFaceCount &&
           cid <= g_CustomCardMaxId &&
           FindCustomCard(cid) == nullptr;
}

std::string ToLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

int ParseCategory(const JsonValue* v, bool& ok) {
    ok = true;
    if (!v) return CARD_TYPE_LANDSCAPE;
    if (v->IsNumber()) {
        int cat = static_cast<int>(llround(v->numVal));
        if (cat >= 0 && cat <= 4) return cat;
        ok = false;
        return CARD_TYPE_LANDSCAPE;
    }
    if (v->IsString()) {
        std::string s = ToLowerAscii(v->strVal);
        if (s == "road")      return CARD_TYPE_ROAD;
        if (s == "roadside")  return CARD_TYPE_ROADSIDE;
        if (s == "special")   return CARD_TYPE_SPECIAL;
        if (s == "landscape") return CARD_TYPE_LANDSCAPE;
        if (s == "golden")    return CARD_TYPE_GOLDEN;
        ok = false;
        return CARD_TYPE_LANDSCAPE;
    }
    ok = false;
    return CARD_TYPE_LANDSCAPE;
}

int ParsePlaceObject(const JsonValue* v, int defaultObj) {
    if (!v) return defaultObj;
    if (v->IsNumber()) return static_cast<int>(llround(v->numVal));
    if (v->IsString()) {
        std::string s = ToLowerAscii(v->strVal);
        if (s == "road" || s == "o_road") return OBJ_O_ROAD;
        if (s == "not_road" || s == "o_not_road") return OBJ_O_NOT_ROAD;
    }
    return defaultObj;
}

int ParseHotkeyVk(const JsonValue* v) {
    if (!v || v->IsNull()) return 0;
    if (v->IsNumber()) return static_cast<int>(llround(v->numVal));
    if (v->IsString()) {
        std::string s = ToLowerAscii(v->strVal);
        if (s.empty()) return 0;
        if (s[0] == 'f' && s.size() >= 2 && s.size() <= 3) {
            bool digits = true;
            for (size_t i = 1; i < s.size(); ++i) {
                if (!isdigit(static_cast<unsigned char>(s[i]))) digits = false;
            }
            if (digits) {
                int n = atoi(s.c_str() + 1);
                if (n >= 1 && n <= 12) return VK_F1 + (n - 1);
            }
        }
        if (s.size() == 1) {
            unsigned char ch = static_cast<unsigned char>(s[0]);
            if (ch >= 'a' && ch <= 'z') return 'A' + (ch - 'a');
            if (ch >= '0' && ch <= '9') return ch;
        }
    }
    return 0;
}

void ApplyCategoryDefaults(CustomCardDef& def) {
    switch (def.cardType) {
        case CARD_TYPE_ROAD:
            def.backind     = BACKIND_ROAD;
            def.swapPlaceId = CEMETERY_CARD_ID;
            def.placeObjId  = OBJ_O_ROAD;
            def.soundCardId = CHRONO_CARD_ID;
            break;
        case CARD_TYPE_ROADSIDE:
            def.backind     = BACKIND_ROADSIDE;
            def.swapPlaceId = VAMPIRE_MANSION_CARD_ID;
            def.placeObjId  = OBJ_O_NOT_ROAD;
            def.soundCardId = CHRONO_CARD_ID;
            break;
        case CARD_TYPE_SPECIAL:
            def.backind     = BACKIND_SPECIAL;
            def.swapPlaceId = MEADOW_CARD_ID;
            def.placeObjId  = OBJ_O_NOT_ROAD;
            def.soundCardId = RIVER_CARD_ID;
            break;
        case CARD_TYPE_GOLDEN:
            def.backind     = BACKIND_GOLDEN;
            def.swapPlaceId = MEADOW_CARD_ID;
            def.placeObjId  = OBJ_O_NOT_ROAD;
            def.soundCardId = RIVER_CARD_ID;
            break;
        case CARD_TYPE_LANDSCAPE:
        default:
            def.backind     = BACKIND_LANDSCAPE;
            def.swapPlaceId = MEADOW_CARD_ID;
            def.placeObjId  = OBJ_O_NOT_ROAD;
            def.soundCardId = RIVER_CARD_ID;
            break;
    }
}

void LoadCustomCardDefs() {
    g_CustomCards.clear();
    g_PrevHotkeyDown.clear();
    g_CustomCardMinId = FIRST_CUSTOM_CARD_ID;
    g_CustomCardMaxId = FIRST_CUSTOM_CARD_ID - 1;

    std::unordered_set<int> usedIds;
    std::vector<CustomCardDef> parsed;

    for (const auto& pack : g_LoadedPacks) {
        std::string cardsDir = pack.dirPath + "\\cards";
        std::string searchPattern = cardsDir + "\\*.json";

        std::vector<std::string> files;
        WIN32_FIND_DATAA fd{};
        HANDLE hFind = FindFirstFileA(searchPattern.c_str(), &fd);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
                    files.emplace_back(fd.cFileName);
                }
            } while (FindNextFileA(hFind, &fd));
            FindClose(hFind);
        }

        std::sort(files.begin(), files.end());

        for (const auto& fileName : files) {
            std::string fullPath = cardsDir + "\\" + fileName;

            JsonValue root;
            std::string err;
            if (!ParseJsonFile(fullPath.c_str(), root, err)) {
                YYTK::Log(CLR_RED, "Failed to parse card JSON %s\\%s: %s",
                          pack.id.c_str(), fileName.c_str(), err.c_str());
                continue;
            }
            if (!root.IsObject()) {
                YYTK::Log(CLR_RED, "Card JSON %s\\%s root must be an object; skipping.",
                          pack.id.c_str(), fileName.c_str());
                continue;
            }

            CustomCardDef def;
            def.packId = pack.id;
            def.key = root.GetString("key");
            if (def.key.empty()) {
                def.key = fileName;
                size_t dot = def.key.rfind('.');
                if (dot != std::string::npos) def.key.resize(dot);
            }
            def.configKey = def.packId + ":" + def.key;

            bool catOk = false;
            def.cardType = ParseCategory(root.Find("category"), catOk);
            if (!catOk) {
                YYTK::Log(CLR_YELLOW, "Card %s:%s has unknown category; defaulting to landscape.",
                          pack.id.c_str(), fileName.c_str());
            }
            ApplyCategoryDefaults(def);

            def.isTransformedOnly = root.GetBool("transformed_only", false);
            def.deckWeight = root.GetInt("deck_weight", 0);
            if (def.deckWeight < 0) def.deckWeight = 0;
            def.hotkeyVk = ParseHotkeyVk(root.Find("hotkey"));
            def.inDeck = !def.isTransformedOnly;
            def.pairedCardKey = root.GetString("paired_card_key");
            if (root.Find("paired_card_id")) {
                def.pairedCardId = root.GetInt("paired_card_id", -1);
            }

            def.name = root.GetString("name", def.key);
            def.flavor = root.GetString("flavor", "");

            const JsonValue* effText = root.Find("effects_text");
            if (effText && effText->IsArray()) {
                for (size_t i = 0; i < effText->arrVal.size(); ++i) {
                    if (i > 0) def.effectsUtf8.push_back('#');
                    if (effText->arrVal[i].IsString()) {
                        def.effectsUtf8 += effText->arrVal[i].strVal;
                    }
                }
            } else if (effText && effText->IsString()) {
                def.effectsUtf8 = effText->strVal;
            }

            if (const JsonValue* topSound = root.Find("sound")) {
                def.soundCardId = ParseSoundCardId(topSound, def.soundCardId);
            }

            const JsonValue* placement = root.Find("placement");
            if (placement && placement->IsString()) {
                ApplyPlacementRule(def, placement->strVal);
            } else if (placement && placement->IsObject()) {
                if (const JsonValue* rule = placement->Find("rule"); rule && rule->IsString()) {
                    ApplyPlacementRule(def, rule->strVal);
                }
                if (const JsonValue* snd = placement->Find("sound")) {
                    def.soundCardId = ParseSoundCardId(snd, def.soundCardId);
                }
                if (placement->Find("backind"))       def.backind = placement->GetInt("backind", def.backind);
                if (placement->Find("swap_place_id")) def.swapPlaceId = placement->GetInt("swap_place_id", def.swapPlaceId);
                if (placement->Find("place_object"))  def.placeObjId = ParsePlaceObject(placement->Find("place_object"), def.placeObjId);
                if (placement->Find("sound_card_id")) def.soundCardId = placement->GetInt("sound_card_id", def.soundCardId);
            }

            const JsonValue* sprites = root.Find("sprites");
            if (sprites && sprites->IsObject()) {
                def.faceFile              = ResolvePackAssetPath(sprites->GetString("face"), cardsDir, pack.dirPath);
                def.landFile              = ResolvePackAssetPath(sprites->GetString("land"), cardsDir, pack.dirPath);
                def.buildFile             = ResolvePackAssetPath(sprites->GetString("build"), cardsDir, pack.dirPath);
                def.glowFile              = ResolvePackAssetPath(sprites->GetString("glow"), cardsDir, pack.dirPath);
                def.roadNormalFile        = ResolvePackAssetPath(sprites->GetString("road_normal"), cardsDir, pack.dirPath);
                def.roadBuildFile         = ResolvePackAssetPath(sprites->GetString("road_build"), cardsDir, pack.dirPath);
                def.roadGlowFile          = ResolvePackAssetPath(sprites->GetString("road_glow"), cardsDir, pack.dirPath);
                def.megaNormalFile        = ResolvePackAssetPath(sprites->GetString("mega_normal"), cardsDir, pack.dirPath);
                def.megaBuildFile         = ResolvePackAssetPath(sprites->GetString("mega_build"), cardsDir, pack.dirPath);
                def.megaGlowFile          = ResolvePackAssetPath(sprites->GetString("mega_glow"), cardsDir, pack.dirPath);
                def.battleBackdropFile    = ResolvePackAssetPath(sprites->GetString("battle_backdrop"), cardsDir, pack.dirPath);
                def.battleBackdropFrames  = std::max(1, sprites->GetInt("battle_backdrop_frames", 1));
                def.battleBackdropFps     = sprites->GetDouble("battle_backdrop_fps", 4.0);
                def.battleBackdropYOffset = sprites->GetDouble("battle_backdrop_y_offset", 0.0);
            }

            const JsonValue* effects = root.Find("effects");
            if (effects && effects->IsObject()) {
                def.effMaxHp           = effects->GetDouble("max_hp", 0.0);
                def.effMaxHpPercent    = effects->GetDouble("max_hp_percent", 0.0);
                def.effPureDamage      = effects->GetDouble("pure_damage", 0.0);
                def.effDailyHeal       = effects->GetDouble("daily_heal", 0.0);
                def.effEnemySlow       = effects->GetDouble("enemy_slow", 0.0);
                def.effXpBonus         = effects->GetDouble("xp_bonus", 0.0);
                def.effAttack          = effects->GetDouble("attack", 0.0);
                def.effMagicDamage     = effects->GetDouble("magic_damage", 0.0);
                def.effDamageToAll     = effects->GetDouble("damage_to_all", 0.0);
                def.effDefense         = effects->GetDouble("defense", 0.0);
                def.effMagicHp         = effects->GetDouble("magic_hp", 0.0);
                def.effRetaliation     = effects->GetDouble("retaliation", 0.0);
                def.effRegen           = effects->GetDouble("regen", 0.0);
                def.effVampirism       = effects->GetDouble("vampirism", 0.0);
                def.effEvasion         = effects->GetDouble("evasion", 0.0);
                def.effCounter         = effects->GetDouble("counter", 0.0);
                def.effAttackSpeed     = effects->GetDouble("attack_speed", 0.0);
                def.effCritChance      = effects->GetDouble("crit_chance", 0.0);
                def.effCritDamage      = effects->GetDouble("crit_damage", 0.0);
                def.effMaxSkeletons    = effects->GetDouble("max_skeletons", 0.0);
                def.effSkeletonLevel   = effects->GetDouble("skeleton_level", 0.0);
                def.effSkeletonQuality = effects->GetDouble("skeleton_quality", 0.0);
                def.effLootLevel       = effects->GetDouble("loot_level", 0.0);
                def.effRiverDoubling   = effects->GetBool("river_doubling", false);
                def.effBattleBackdropAdjacent = effects->GetBool("battle_backdrop_adjacent", false);
                def.effPassHeal        = effects->GetDouble("pass_heal", 0.0);

                const JsonValue* adjHeal = effects->Find("daily_adjacent_heal");
                if (adjHeal && adjHeal->IsObject()) {
                    def.effDailyAdjHeal = adjHeal->GetDouble("amount", 0.0);
                    const JsonValue* nids = adjHeal->Find("neighbor_ids");
                    if (nids && nids->IsArray()) {
                        for (const auto& iv : nids->arrVal) {
                            if (iv.IsNumber()) {
                                def.effDailyAdjNeighborIds.push_back(static_cast<int>(llround(iv.numVal)));
                            }
                        }
                    }
                    const JsonValue* nkeys = adjHeal->Find("neighbor_keys");
                    if (nkeys && nkeys->IsArray()) {
                        for (const auto& kv : nkeys->arrVal) {
                            if (kv.IsString() && !kv.strVal.empty()) {
                                def.dailyAdjNeighborKeys.push_back(kv.strVal);
                            }
                        }
                    }
                }

                const JsonValue* cluster = effects->Find("cluster_3x3");
                if (cluster && cluster->IsObject()) {
                    def.clusterResultKey = cluster->GetString("result_key");
                    if (cluster->Find("result_id")) {
                        def.clusterResultId = cluster->GetInt("result_id", -1);
                    }
                }

                const JsonValue* convert = effects->Find("on_place_convert_adjacent");
                if (convert && convert->IsObject()) {
                    def.convertResultKey = convert->GetString("result_key");
                    if (convert->Find("result_id")) {
                        def.convertResultId = convert->GetInt("result_id", -1);
                    }
                    def.convertIncludeDiagonals = convert->GetBool("include_diagonals", false);
                    def.convertIncludeRoad      = convert->GetBool("include_road", true);
                    def.convertOccupiedOnly     = convert->GetBool("occupied_only", true);
                }

                const JsonValue* wander = effects->Find("wander_daily");
                if (wander && wander->IsObject()) {
                    def.effWanderDaily          = true;
                    def.wanderIncludeDiagonals  = wander->GetBool("include_diagonals", false);
                    def.wanderAllowRoad         = wander->GetBool("allow_road", true);
                    def.wanderAllowEmpty        = wander->GetBool("allow_empty", true);
                    def.wanderAllowOccupied     = wander->GetBool("allow_occupied", true);
                    def.wanderRestoreOnLeave    = wander->GetBool("restore_on_leave", true);
                    def.wanderRestoreOnOblivion = wander->GetBool("restore_on_oblivion", true);
                }

                const JsonValue* spawner = effects->Find("spawn_enemy");
                if (spawner && spawner->IsObject()) {
                    def.spawnEnemyKey       = spawner->GetString("enemy_key");
                    if (spawner->Find("enemy_id")) {
                        def.spawnEnemyId = spawner->GetInt("enemy_id", -1);
                    }
                    def.spawnIntervalDays   = std::max(1, spawner->GetInt("interval_days", 1));
                    def.spawnChance         = spawner->GetDouble("chance", 1.0);
                    def.spawnMaxPerTile     = std::max(1, std::min(4, spawner->GetInt("max_per_tile", 4)));
                    def.spawnOnPlace        = spawner->GetBool("spawn_on_place", false);
                    def.spawnOnAdjacentRoad = spawner->GetBool("on_adjacent_road", false);
                }
            }

            const JsonValue* idVal = root.Find("id");
            if (idVal && idVal->IsNumber()) {
                int explicitId = static_cast<int>(llround(idVal->numVal));
                if (explicitId < FIRST_CUSTOM_CARD_ID) {
                    YYTK::Log(CLR_RED, "Card %s\\%s has invalid id=%d (must be >= %d); skipping.",
                              pack.id.c_str(), fileName.c_str(), explicitId, FIRST_CUSTOM_CARD_ID);
                    continue;
                }
                if (usedIds.find(explicitId) != usedIds.end()) {
                    YYTK::Log(CLR_RED, "Card %s\\%s duplicates id=%d; skipping.",
                              pack.id.c_str(), fileName.c_str(), explicitId);
                    continue;
                }
                def.id = explicitId;
                usedIds.insert(explicitId);
            }

            parsed.push_back(std::move(def));
        }
    }

    // Pre-pass: keep paired_card_key pairs consecutive during auto-ID assignment
    std::vector<int> pairTargetIdx(parsed.size(), -1);
    std::vector<bool> isPairSecondaryAuto(parsed.size(), false);
    for (size_t i = 0; i < parsed.size(); ++i) {
        if (parsed[i].pairedCardKey.empty()) continue;
        int j = FindParsedCardIndexByKey(parsed, parsed[i].pairedCardKey, parsed[i].packId);
        if (j < 0 || static_cast<size_t>(j) == i) continue;
        if (parsed[i].isTransformedOnly || parsed[j].isTransformedOnly) continue;
        if (parsed[i].cardType != parsed[j].cardType) continue;
        if (isPairSecondaryAuto[static_cast<size_t>(j)]) continue;

        int idA = parsed[i].id;
        int idB = parsed[j].id;
        if (idA >= 0 && idB < 0) {
            if (usedIds.find(idA + 1) == usedIds.end()) {
                parsed[j].id = idA + 1;
                usedIds.insert(idA + 1);
            }
        } else if (idA < 0 && idB >= 0) {
            if (idB - 1 >= FIRST_CUSTOM_CARD_ID && usedIds.find(idB - 1) == usedIds.end()) {
                parsed[i].id = idB - 1;
                usedIds.insert(idB - 1);
            }
        } else if (idA < 0 && idB < 0) {
            pairTargetIdx[i] = j;
            isPairSecondaryAuto[static_cast<size_t>(j)] = true;
        }
    }

    // Assign auto IDs (allocating two consecutive free slots for paired cards)
    for (size_t i = 0; i < parsed.size(); ++i) {
        if (parsed[i].id >= 0 || isPairSecondaryAuto[i]) continue;
        if (pairTargetIdx[i] >= 0) {
            int cand = FIRST_CUSTOM_CARD_ID;
            while (usedIds.find(cand) != usedIds.end() || usedIds.find(cand + 1) != usedIds.end()) {
                ++cand;
            }
            parsed[i].id = cand;
            parsed[static_cast<size_t>(pairTargetIdx[i])].id = cand + 1;
            usedIds.insert(cand);
            usedIds.insert(cand + 1);
        } else {
            int cand = FIRST_CUSTOM_CARD_ID;
            while (usedIds.find(cand) != usedIds.end()) ++cand;
            parsed[i].id = cand;
            usedIds.insert(cand);
        }
    }

    g_CustomCards = std::move(parsed);
    std::sort(g_CustomCards.begin(), g_CustomCards.end(), [](const CustomCardDef& a, const CustomCardDef& b) {
        return a.id < b.id;
    });

    if (!g_CustomCards.empty()) {
        g_CustomCardMinId = g_CustomCards.front().id;
        g_CustomCardMaxId = g_CustomCards.back().id;
    }
    g_PrevHotkeyDown.assign(g_CustomCards.size(), false);

    // Second pass: resolve cross-card references by key (same pack preferred)
    for (auto& def : g_CustomCards) {
        if (!def.clusterResultKey.empty()) {
            if (const CustomCardDef* target = FindCustomCardByKey(def.clusterResultKey, def.packId)) {
                def.clusterResultId = target->id;
            } else {
                YYTK::Log(CLR_YELLOW, "Card %s cluster_3x3 references unknown result_key '%s'",
                          def.configKey.c_str(), def.clusterResultKey.c_str());
            }
        }
        if (!def.convertResultKey.empty()) {
            if (const CustomCardDef* target = FindCustomCardByKey(def.convertResultKey, def.packId)) {
                def.convertResultId = target->id;
            } else {
                YYTK::Log(CLR_YELLOW, "Card %s on_place_convert_adjacent references unknown result_key '%s'",
                          def.configKey.c_str(), def.convertResultKey.c_str());
            }
        }
        for (const auto& nkey : def.dailyAdjNeighborKeys) {
            if (const CustomCardDef* target = FindCustomCardByKey(nkey, def.packId)) {
                def.effDailyAdjNeighborIds.push_back(target->id);
            } else {
                YYTK::Log(CLR_YELLOW, "Card %s daily_adjacent_heal references unknown neighbor_key '%s'",
                          def.configKey.c_str(), nkey.c_str());
            }
        }
        if (!def.pairedCardKey.empty()) {
            CustomCardDef* target = FindCustomCardByKey(def.pairedCardKey, def.packId);
            if (!target) {
                YYTK::Log(CLR_YELLOW, "Card %s paired_card_key references unknown card '%s'",
                          def.configKey.c_str(), def.pairedCardKey.c_str());
            } else if (target->id == def.id) {
                YYTK::Log(CLR_YELLOW, "Card %s cannot pair with itself.", def.configKey.c_str());
            } else if (target->isTransformedOnly) {
                YYTK::Log(CLR_YELLOW, "Card %s cannot pair with transformed-only card %s.",
                          def.configKey.c_str(), target->configKey.c_str());
            } else if (target->cardType != def.cardType) {
                YYTK::Log(CLR_YELLOW, "Card %s (type=%d) cannot pair with %s (type=%d): categories must match.",
                          def.configKey.c_str(), def.cardType, target->configKey.c_str(), target->cardType);
            } else if (target->id != def.id + 1) {
                YYTK::Log(CLR_YELLOW, "Card %s (id=%d) cannot pair with %s (id=%d): Loop Hero's native card_double requires consecutive IDs (secondary.id == primary.id + 1).",
                          def.configKey.c_str(), def.id, target->configKey.c_str(), target->id);
            } else {
                def.pairedCardId = target->id;
                target->isPairedSecondary = true;
                YYTK::Log(CLR_AQUA, "Card %s (id=%d) paired with %s (id=%d).",
                          def.configKey.c_str(), def.id, target->configKey.c_str(), target->id);
            }
        } else if (def.pairedCardId >= 0) {
            CustomCardDef* target = FindCustomCard(def.pairedCardId);
            if (target && target->id == def.id + 1 && !target->isTransformedOnly && target->cardType == def.cardType) {
                target->isPairedSecondary = true;
                YYTK::Log(CLR_AQUA, "Card %s (id=%d) paired with %s (id=%d).",
                          def.configKey.c_str(), def.id, target->configKey.c_str(), target->id);
            } else {
                def.pairedCardId = -1;
            }
        }
    }

    YYTK::Log(CLR_GREEN, "Loaded %zu custom card(s) from %zu enabled pack(s) (id range %d..%d).",
              g_CustomCards.size(), g_LoadedPacks.size(), g_CustomCardMinId, g_CustomCardMaxId);
}

int DeckMenuGroupForCardType(int ctype) {
    switch (ctype) {
        case CARD_TYPE_ROAD:      return 0;
        case CARD_TYPE_ROADSIDE:  return 1;
        case CARD_TYPE_LANDSCAPE: return 2;
        case CARD_TYPE_SPECIAL:   return 3;
        case CARD_TYPE_GOLDEN:    return 4;
        default:                  return -1;
    }
}

int DeckMenuTypeKeyForGroup(int grp) {
    switch (grp) {
        case 0: return CARD_TYPE_ROAD;      // 0
        case 1: return CARD_TYPE_ROADSIDE;  // 1
        case 2: return CARD_TYPE_LANDSCAPE; // 3
        case 3: return CARD_TYPE_SPECIAL;   // 2
        default: return -1;                 // Golden has no vanilla counter array entry
    }
}

double GmlRgb(int r, int g, int b) {
    return static_cast<double>((r & 0xFF) | ((g & 0xFF) << 8) | ((b & 0xFF) << 16));
}

void GetConfigPath(char* out, size_t cap) {
    snprintf(out, cap, "%s\\Assets\\CustomCard\\config.ini", YYTK::g_ExeDir);
}

void LoadConfig() {
    char path[MAX_PATH];
    GetConfigPath(path, sizeof(path));
    for (auto& def : g_CustomCards) {
        if (def.isTransformedOnly || def.configKey.empty()) {
            def.inDeck = false;
            continue;
        }
        int val = GetPrivateProfileIntA(def.configKey.c_str(), "in_deck", -1, path);
        if (val == -1) {
            def.inDeck = true;
            if (!g_AutoTestBlockDiskWrites) {
                WritePrivateProfileStringA(def.configKey.c_str(), "in_deck", "1", path);
            }
        } else {
            def.inDeck = (val != 0);
        }
    }
    // Keep every paired secondary card synchronized with its primary card
    for (const auto& def : g_CustomCards) {
        if (def.pairedCardId >= 0) {
            if (CustomCardDef* secondary = FindCustomCard(def.pairedCardId)) {
                secondary->inDeck = def.inDeck;
            }
        }
    }
    int perRow = GetPrivateProfileIntA("DeckMenu", "cards_per_row", -1, path);
    if (perRow == -1) {
        g_DeckCardsPerRow = 9;
        if (!g_AutoTestBlockDiskWrites) {
            WritePrivateProfileStringA("DeckMenu", "cards_per_row", "9", path);
        }
    } else {
        if (perRow < 6) perRow = 6;
        if (perRow > 9) perRow = 9;
        g_DeckCardsPerRow = perRow;
    }
}

void SaveConfig() {
    if (g_AutoTestBlockDiskWrites) return;
    char path[MAX_PATH];
    GetConfigPath(path, sizeof(path));
    for (const auto& def : g_CustomCards) {
        if (def.isTransformedOnly || def.configKey.empty()) continue;
        bool saveEnabled = def.inDeck;
        if (def.isPairedSecondary) {
            for (const auto& other : g_CustomCards) {
                if (other.pairedCardId == def.id) {
                    saveEnabled = other.inDeck;
                    break;
                }
            }
        }
        WritePrivateProfileStringA(def.configKey.c_str(), "in_deck", saveEnabled ? "1" : "0", path);
    }
    char numBuf[16];
    snprintf(numBuf, sizeof(numBuf), "%d", g_DeckCardsPerRow);
    WritePrivateProfileStringA("DeckMenu", "cards_per_row", numBuf, path);
}

// ---------------------------------------------------------------------------
// GML helpers (verified GMS2 ds_type values: ds_type_list=2, ds_type_grid=5)
// ---------------------------------------------------------------------------
RValue BuildCardTextArray(const CustomCardDef& def) {
    RValue arr = YYTK::CallBuiltin("array_create", {RValue::FromDouble(4.0), YYTK::MakeString("")});
    if ((arr.Kind & 0x0FFFFFF) != VALUE_ARRAY) {
        YYTK::Log(CLR_RED, "BuildCardTextArray: array_create returned Kind=0x%X", arr.Kind);
        return arr;
    }
    YYTK::CallBuiltin("array_set", {arr, RValue::FromDouble(0.0), YYTK::MakeString(def.name.c_str())});
    YYTK::CallBuiltin("array_set", {arr, RValue::FromDouble(1.0), YYTK::MakeString(def.flavor.c_str())});
    YYTK::CallBuiltin("array_set", {arr, RValue::FromDouble(2.0), YYTK::MakeString(def.effectsUtf8.c_str())});
    YYTK::CallBuiltin("array_set", {arr, RValue::FromDouble(3.0), YYTK::MakeString("")});
    return arr;
}

void ApplyCardFieldsToInstance(CInstance* inst, const CustomCardDef& def) {
    if (!inst) return;
    RValue textArr = BuildCardTextArray(def);
    YYTK::SetInstVar(inst, "name", YYTK::MakeString(def.name.c_str()));
    YYTK::SetInstVar(inst, "text", textArr);
    YYTK::SetInstVar(inst, "backind", RValue::FromDouble(static_cast<double>(def.backind)));
    YYTK::SetInstVar(inst, "card_type", RValue::FromDouble(static_cast<double>(def.cardType)));
}

void ApplyCardFieldsToTileId(double tileId, const CustomCardDef& def) {
    if (tileId <= 0.0) return;
    RValue textArr = BuildCardTextArray(def);
    YYTK::SetInstVar(tileId, "name", YYTK::MakeString(def.name.c_str()));
    YYTK::SetInstVar(tileId, "text", textArr);
}

bool DsListExists(double listId) {
    if (listId < 0.0) return false;
    return YYTK::CallBuiltin("ds_exists", {RValue::FromDouble(listId), RValue::FromDouble(2.0)}).AsDouble() > 0.5;
}

bool DsGridExists(double gridId) {
    if (gridId < 0.0) return false;
    return YYTK::CallBuiltin("ds_exists", {RValue::FromDouble(gridId), RValue::FromDouble(5.0)}).AsDouble() > 0.5;
}

int DsListFindCard(double listId, int cardId) {
    if (!DsListExists(listId)) return -1;
    return YYTK::CallBuiltin("ds_list_find_index", {RValue::FromDouble(listId), RValue::FromDouble(static_cast<double>(cardId))}).AsInt(-1);
}

void DsListEnsureContains(double listId, int cardId) {
    if (!DsListExists(listId)) return;
    if (DsListFindCard(listId, cardId) < 0) {
        YYTK::CallBuiltin("ds_list_add", {RValue::FromDouble(listId), RValue::FromDouble(static_cast<double>(cardId))});
    }
}

void DsListRemoveAllCard(double listId, int cardId) {
    if (!DsListExists(listId)) return;
    for (int guard = 0; guard < 128; ++guard) {
        int idx = DsListFindCard(listId, cardId);
        if (idx < 0) break;
        YYTK::CallBuiltin("ds_list_delete", {RValue::FromDouble(listId), RValue::FromDouble(static_cast<double>(idx))});
    }
}

void EnsureCampListCoversCustomCards() {
    if (g_CustomCards.empty() || g_CustomCardMaxId < g_OrigCardFaceCount) return;
    double campList = YYTK::GetGlobalVar("camp_list").AsDouble(-1.0);
    if (!DsListExists(campList)) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(campList)}).AsInt(-1);
    if (sz < 0) return;
    if (g_OrigCampListSize < 0 && sz > 0) {
        g_OrigCampListSize = sz;
        YYTK::Log(CLR_AQUA, "Vanilla camp_list size = %d", sz);
    }
    while (sz <= g_CustomCardMaxId) {
        YYTK::CallBuiltin("ds_list_add", {RValue::FromDouble(campList), RValue::FromDouble(0.0)});
        ++sz;
    }
}

void RestoreCampListOriginalSize() {
    if (g_OrigCampListSize <= 0) return;
    double campList = YYTK::GetGlobalVar("camp_list").AsDouble(-1.0);
    if (!DsListExists(campList)) return;
    for (int guard = 0; guard < 256; ++guard) {
        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(campList)}).AsInt(-1);
        if (sz <= g_OrigCampListSize) break;
        YYTK::CallBuiltin("ds_list_delete", {RValue::FromDouble(campList), RValue::FromDouble(static_cast<double>(sz - 1))});
    }
}

void EnsureCardDeckCoversCustomCards() {
    if (g_CustomCards.empty() || g_CustomCardMaxId < g_OrigCardFaceCount) return;
    double deckList = YYTK::GetGlobalVar("card_deck").AsDouble(-1.0);
    if (!DsListExists(deckList)) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckList)}).AsInt(-1);
    if (sz < 0) return;
    if (g_OrigCardDeckSize < 0 && sz > 0) {
        g_OrigCardDeckSize = (sz > g_OrigCardFaceCount) ? g_OrigCardFaceCount : sz;
        YYTK::Log(CLR_AQUA, "Vanilla card_deck size = %d (raw=%d)", g_OrigCardDeckSize, sz);
    }
    while (sz <= g_CustomCardMaxId) {
        double fillVal = (sz < g_OrigCardFaceCount || IsPaddingCardId(sz)) ? -1.0 : 0.0;
        YYTK::CallBuiltin("ds_list_add", {RValue::FromDouble(deckList), RValue::FromDouble(fillVal)});
        ++sz;
    }
    for (int pid = g_OrigCardFaceCount; pid <= g_CustomCardMaxId; ++pid) {
        if (!IsPaddingCardId(pid)) continue;
        YYTK::CallBuiltin("ds_list_replace", {
            RValue::FromDouble(deckList),
            RValue::FromDouble(static_cast<double>(pid)),
            RValue::FromDouble(-1.0)
        });
    }
}

static void TrimDsListToMaxSize(double listId, int maxSize) {
    if (maxSize <= 0 || !DsListExists(listId)) return;
    for (int guard = 0; guard < 512; ++guard) {
        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(listId)}).AsInt(-1);
        if (sz <= maxSize) break;
        YYTK::CallBuiltin("ds_list_delete", {RValue::FromDouble(listId), RValue::FromDouble(static_cast<double>(sz - 1))});
    }
}

void RestoreCardDeckOriginalSize() {
    if (g_OrigCardFaceCount <= 0) return;
    int targetSz = (g_OrigCardDeckSize > 0 && g_OrigCardDeckSize <= g_OrigCardFaceCount)
                       ? g_OrigCardDeckSize
                       : g_OrigCardFaceCount;
    TrimDsListToMaxSize(YYTK::GetGlobalVar("card_deck").AsDouble(-1.0), targetSz);
    TrimDsListToMaxSize(YYTK::GetGlobalVar("card_deck_last").AsDouble(-1.0), g_OrigCardFaceCount);

    RValue decksArr = YYTK::GetGlobalVar("carddeck");
    if ((decksArr.Kind & 0x0FFFFFF) == VALUE_ARRAY) {
        int len = YYTK::CallBuiltin("array_length", {decksArr}).AsInt(0);
        for (int i = 0; i < len; ++i) {
            double listId = YYTK::CallBuiltin("array_get", {decksArr, RValue::FromDouble(static_cast<double>(i))}).AsDouble(-1.0);
            TrimDsListToMaxSize(listId, g_OrigCardFaceCount);
        }
    }
}

void EnsureStatBuildCardListCoversCustomCards() {
    if (g_CustomCards.empty() || g_CustomCardMaxId < g_OrigCardFaceCount) return;
    double statList = YYTK::GetGlobalVar("stat_build_card_list").AsDouble(-1.0);
    if (!DsListExists(statList)) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(statList)}).AsInt(-1);
    if (sz < 0) return;
    if (g_OrigStatBuildCardListSize < 0 && sz > 0) {
        g_OrigStatBuildCardListSize = sz;
        YYTK::Log(CLR_AQUA, "Vanilla stat_build_card_list size = %d", sz);
    }
    while (sz <= g_CustomCardMaxId) {
        YYTK::CallBuiltin("ds_list_add", {RValue::FromDouble(statList), RValue::FromDouble(0.0)});
        ++sz;
    }
}

void RestoreStatBuildCardListOriginalSize() {
    if (g_OrigStatBuildCardListSize <= 0) return;
    double statList = YYTK::GetGlobalVar("stat_build_card_list").AsDouble(-1.0);
    if (!DsListExists(statList)) return;
    for (int guard = 0; guard < 256; ++guard) {
        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(statList)}).AsInt(-1);
        if (sz <= g_OrigStatBuildCardListSize) break;
        YYTK::CallBuiltin("ds_list_delete", {RValue::FromDouble(statList), RValue::FromDouble(static_cast<double>(sz - 1))});
    }
}

void SyncCustomCardInGlobalDeck(const CustomCardDef& def) {
    EnsureCardDeckCoversCustomCards();
    double deckList = YYTK::GetGlobalVar("card_deck").AsDouble(-1.0);
    if (!DsListExists(deckList)) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckList)}).AsInt(0);
    if (def.id >= 0 && def.id < sz) {
        double val = def.isTransformedOnly ? -1.0 : (def.inDeck ? 1.0 : 0.0);
        YYTK::CallBuiltin("ds_list_replace", {
            RValue::FromDouble(deckList),
            RValue::FromDouble(static_cast<double>(def.id)),
            RValue::FromDouble(val)
        });
    }
}

void SyncAllCustomCardsInGlobalDeck() {
    EnsureCardDeckCoversCustomCards();
    for (const auto& def : g_CustomCards) {
        SyncCustomCardInGlobalDeck(def);
    }
}

void StripCustomAndPaddingIdsFromList(double listId) {
    if (!DsListExists(listId)) return;
    for (const auto& def : g_CustomCards) {
        DsListRemoveAllCard(listId, def.id);
    }
    for (int pid = g_OrigCardFaceCount; pid <= g_CustomCardMaxId; ++pid) {
        if (IsPaddingCardId(pid)) {
            DsListRemoveAllCard(listId, pid);
        }
    }
}

void StripCustomIdsFromCardsOpened(std::vector<double>* removedOut) {
    if (g_OrigCardFaceCount <= 0) return;
    double openedList = YYTK::GetGlobalVar("cards_opened").AsDouble(-1.0);
    if (!DsListExists(openedList)) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(openedList)}).AsInt(0);
    for (int i = sz - 1; i >= 0; --i) {
        double val = YYTK::CallBuiltin("ds_list_find_value", {
            RValue::FromDouble(openedList),
            RValue::FromDouble(static_cast<double>(i))
        }).AsDouble(-1.0);
        if (val >= static_cast<double>(g_OrigCardFaceCount)) {
            if (removedOut) removedOut->push_back(val);
            YYTK::CallBuiltin("ds_list_delete", {
                RValue::FromDouble(openedList),
                RValue::FromDouble(static_cast<double>(i))
            });
        }
    }
}

void RestoreIdsToCardsOpened(const std::vector<double>& ids) {
    if (ids.empty()) return;
    double openedList = YYTK::GetGlobalVar("cards_opened").AsDouble(-1.0);
    if (!DsListExists(openedList)) return;
    for (double val : ids) {
        DsListEnsureContains(openedList, static_cast<int>(llround(val)));
    }
}

void EnsureCustomCardsInCardsOpened() {
    double openedList = YYTK::GetGlobalVar("cards_opened").AsDouble(-1.0);
    if (!DsListExists(openedList)) return;
    for (const auto& def : g_CustomCards) {
        if (def.isTransformedOnly) continue;
        DsListEnsureContains(openedList, def.id);
    }
}

// ---------------------------------------------------------------------------
// Sprite loading & merging (auto-generates *_build, *_glow, and road_land)
// ---------------------------------------------------------------------------
bool BatchMergeCustomFrames(int targetSpr, int blankW, int blankH,
                            const std::vector<std::string>& pathsByCardIdx) {
    if (g_CustomCards.empty() || g_CustomCardMaxId < g_OrigCardFaceCount) return true;

    int curCount = YYTK::CallBuiltin("sprite_get_number", {RValue::FromDouble(static_cast<double>(targetSpr))}).AsInt(-1);
    if (curCount <= 0) {
        YYTK::Log(CLR_RED, "sprite_get_number(%d) failed (%d)", targetSpr, curCount);
        return false;
    }

    if (curCount > g_CustomCardMaxId) {
        YYTK::Log(CLR_YELLOW, "Sprite %d already has %d frames (> %d); skipping batch merge.", targetSpr, curCount, g_CustomCardMaxId);
        return true;
    }

    double xoff = YYTK::CallBuiltin("sprite_get_xoffset", {RValue::FromDouble(static_cast<double>(targetSpr))}).AsDouble(0.0);
    double yoff = YYTK::CallBuiltin("sprite_get_yoffset", {RValue::FromDouble(static_cast<double>(targetSpr))}).AsDouble(0.0);

    // GMS2 sprite_merge requires both sprites to be dynamic (sprite_duplicate creates a dynamic copy).
    int dupSpr = YYTK::CallBuiltin("sprite_duplicate", {RValue::FromDouble(static_cast<double>(targetSpr))}).AsInt(-1);
    if (dupSpr < 0) {
        YYTK::Log(CLR_RED, "sprite_duplicate(%d) failed", targetSpr);
        return false;
    }

    int blankSpr = -1;
    auto ensureBlank = [&]() -> bool {
        if (blankSpr >= 0) return true;
        std::string blankPath;
        if (!WriteTransparentTempPng(blankW, blankH, blankPath)) {
            YYTK::Log(CLR_RED, "Failed to create temporary blank %dx%d sprite.", blankW, blankH);
            return false;
        }
        blankSpr = YYTK::CallBuiltin("sprite_add", {
            YYTK::MakeString(blankPath.c_str()),
            RValue::FromDouble(1.0),
            RValue::FromBool(false),
            RValue::FromBool(false),
            RValue::FromDouble(0.0),
            RValue::FromDouble(0.0)
        }).AsInt(-1);
        DeleteFileA(blankPath.c_str());
        if (blankSpr < 0) {
            YYTK::Log(CLR_RED, "Failed to load generated blank %dx%d sprite.", blankW, blankH);
            return false;
        }
        return true;
    };

    for (size_t i = 0; i < g_CustomCards.size(); ++i) {
        const auto& def = g_CustomCards[i];
        if (curCount > def.id) continue;

        while (curCount < def.id) {
            if (!ensureBlank()) {
                YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(dupSpr))});
                return false;
            }
            YYTK::CallBuiltin("sprite_merge", {
                RValue::FromDouble(static_cast<double>(dupSpr)),
                RValue::FromDouble(static_cast<double>(blankSpr))
            });
            ++curCount;
        }

        const std::string& assetPath = (i < pathsByCardIdx.size()) ? pathsByCardIdx[i] : std::string();
        if (assetPath.empty()) {
            // Pad empty card slots (e.g. transformed-only mega monuments) so sprite always covers g_CustomCardMaxId
            if (!ensureBlank()) {
                YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(dupSpr))});
                return false;
            }
            YYTK::CallBuiltin("sprite_merge", {
                RValue::FromDouble(static_cast<double>(dupSpr)),
                RValue::FromDouble(static_cast<double>(blankSpr))
            });
            ++curCount;
            continue;
        }

        int customSpr = YYTK::CallBuiltin("sprite_add", {
            YYTK::MakeString(assetPath.c_str()),
            RValue::FromDouble(1.0),
            RValue::FromBool(false),
            RValue::FromBool(false),
            RValue::FromDouble(0.0),
            RValue::FromDouble(0.0)
        }).AsInt(-1);
        if (customSpr < 0) {
            YYTK::Log(CLR_RED, "Failed to load sprite: %s", assetPath.c_str());
            if (blankSpr >= 0) {
                YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(blankSpr))});
            }
            YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(dupSpr))});
            return false;
        }

        YYTK::CallBuiltin("sprite_merge", {
            RValue::FromDouble(static_cast<double>(dupSpr)),
            RValue::FromDouble(static_cast<double>(customSpr))
        });
        YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(customSpr))});
        ++curCount;
    }

    if (blankSpr >= 0) {
        YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(blankSpr))});
    }

    YYTK::CallBuiltin("sprite_assign", {
        RValue::FromDouble(static_cast<double>(targetSpr)),
        RValue::FromDouble(static_cast<double>(dupSpr))
    });
    YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(dupSpr))});
    YYTK::CallBuiltin("sprite_set_offset", {
        RValue::FromDouble(static_cast<double>(targetSpr)),
        RValue::FromDouble(xoff),
        RValue::FromDouble(yoff)
    });

    int afterCount = YYTK::CallBuiltin("sprite_get_number", {RValue::FromDouble(static_cast<double>(targetSpr))}).AsInt(-1);
    YYTK::Log(CLR_GREEN, "Batched merge onto sprite %d -> frames=%d (target=%d)", targetSpr, afterCount, g_CustomCardMaxId);
    return afterCount > g_CustomCardMaxId;
}

int LoadStripSprite(const char* fullPath, int frames, double xorig, double yorig) {
    if (!fullPath || !fullPath[0]) return -1;

    int spr = YYTK::CallBuiltin("sprite_add", {
        YYTK::MakeString(fullPath),
        RValue::FromDouble(static_cast<double>(frames)),
        RValue::FromBool(false),
        RValue::FromBool(false),
        RValue::FromDouble(xorig),
        RValue::FromDouble(yorig)
    }).AsInt(-1);
    if (spr < 0) {
        YYTK::Log(CLR_RED, "Failed to load multi-frame strip: %s", fullPath);
        return -1;
    }

    int actualFrames = YYTK::CallBuiltin("sprite_get_number", {RValue::FromDouble(static_cast<double>(spr))}).AsInt(-1);
    if (actualFrames != frames) {
        YYTK::Log(CLR_RED, "Unexpected frame count for %s: got %d, expected %d", fullPath, actualFrames, frames);
        return -1;
    }
    YYTK::Log(CLR_GREEN, "Loaded strip %s -> spr=%d (frames=%d)", fullPath, spr, actualFrames);
    return spr;
}

void LoadCustomSprites() {
    if (g_AssetsLoaded) return;
    int origFace = YYTK::CallBuiltin("sprite_get_number", {RValue::FromDouble(static_cast<double>(SPR_S_CARD_FACE))}).AsInt(-1);
    if (origFace > 0 && origFace <= g_CustomCardMinId) {
        g_OrigCardFaceCount = origFace;
    }
    YYTK::Log(CLR_AQUA, "Vanilla s_card_face frame count = %d", origFace);

    TempFileCleaner tempFiles;

    const size_t n = g_CustomCards.size();
    std::vector<std::string> effFace(n), effLand(n), effBuild(n), effGlow(n);
    std::vector<std::string> effRoadBuild(n), effRoadGlow(n);
    std::vector<std::string> effMegaBuild(n), effMegaGlow(n);

    bool allOk = true;
    int autoGenCount = 0;

    for (size_t i = 0; i < n; ++i) {
        const auto& def = g_CustomCards[i];
        effFace[i]      = def.faceFile;
        effLand[i]      = def.landFile;
        effBuild[i]     = def.buildFile;
        effGlow[i]      = def.glowFile;
        effRoadBuild[i] = def.roadBuildFile;
        effRoadGlow[i]  = def.roadGlowFile;
        effMegaBuild[i] = def.megaBuildFile;
        effMegaGlow[i]  = def.megaGlowFile;

        std::vector<uint8_t> roadRgba;
        int roadW = 0, roadH = 0;
        bool roadDecoded = false;

        std::vector<uint8_t> landRgba;
        int landW = 0, landH = 0;

        // If a card has a 6-frame road strip and no explicit land sprite, lift frame 0 to 25x35
        if (effLand[i].empty() && !def.roadNormalFile.empty()) {
            if (DecodePngToRgba(def.roadNormalFile.c_str(), roadW, roadH, roadRgba)) {
                roadDecoded = true;
                if (LiftRoadFrame0ToLand25x35(roadRgba, roadW, roadH, landRgba)) {
                    landW = 25;
                    landH = 35;
                    std::string tmpPath = CreateTempPngPath("road_land");
                    if (WriteRgbaPngFile(tmpPath.c_str(), landW, landH, landRgba.data())) {
                        tempFiles.Track(tmpPath);
                        effLand[i] = tmpPath;
                        ++autoGenCount;
                    }
                } else {
                    YYTK::Log(CLR_RED, "Card %s road_normal %dx%d is invalid for auto road_land (expected 150x25).",
                              def.configKey.c_str(), roadW, roadH);
                    allOk = false;
                }
            } else {
                YYTK::Log(CLR_RED, "Failed to decode road_normal for card %s: %s",
                          def.configKey.c_str(), def.roadNormalFile.c_str());
                allOk = false;
            }
        } else if (!effLand[i].empty() && (effBuild[i].empty() || effGlow[i].empty())) {
            if (!DecodePngToRgba(effLand[i].c_str(), landW, landH, landRgba)) {
                YYTK::Log(CLR_RED, "Failed to decode land sprite for auto build/glow (%s): %s",
                          def.configKey.c_str(), effLand[i].c_str());
                allOk = false;
            }
        }

        if (!landRgba.empty() && (effBuild[i].empty() || effGlow[i].empty())) {
            std::vector<uint8_t> bRgba, gRgba;
            MakeBuildAndGlowRgba(landRgba, landW, landH, bRgba, gRgba);
            if (effBuild[i].empty()) {
                std::string tmpPath = CreateTempPngPath("land_build");
                if (WriteRgbaPngFile(tmpPath.c_str(), landW, landH, bRgba.data())) {
                    tempFiles.Track(tmpPath);
                    effBuild[i] = tmpPath;
                    ++autoGenCount;
                } else {
                    allOk = false;
                }
            }
            if (effGlow[i].empty()) {
                std::string tmpPath = CreateTempPngPath("land_glow");
                if (WriteRgbaPngFile(tmpPath.c_str(), landW, landH, gRgba.data())) {
                    tempFiles.Track(tmpPath);
                    effGlow[i] = tmpPath;
                    ++autoGenCount;
                } else {
                    allOk = false;
                }
            }
        }

        // Auto-generate missing road_build / road_glow from road_normal
        if (!def.roadNormalFile.empty() && (effRoadBuild[i].empty() || effRoadGlow[i].empty())) {
            if (!roadDecoded) {
                if (DecodePngToRgba(def.roadNormalFile.c_str(), roadW, roadH, roadRgba)) {
                    roadDecoded = true;
                } else {
                    YYTK::Log(CLR_RED, "Failed to decode road_normal for auto build/glow (%s): %s",
                              def.configKey.c_str(), def.roadNormalFile.c_str());
                    allOk = false;
                }
            }
            if (roadDecoded) {
                std::vector<uint8_t> bRgba, gRgba;
                MakeBuildAndGlowRgba(roadRgba, roadW, roadH, bRgba, gRgba);
                if (effRoadBuild[i].empty()) {
                    std::string tmpPath = CreateTempPngPath("road_build");
                    if (WriteRgbaPngFile(tmpPath.c_str(), roadW, roadH, bRgba.data())) {
                        tempFiles.Track(tmpPath);
                        effRoadBuild[i] = tmpPath;
                        ++autoGenCount;
                    } else {
                        allOk = false;
                    }
                }
                if (effRoadGlow[i].empty()) {
                    std::string tmpPath = CreateTempPngPath("road_glow");
                    if (WriteRgbaPngFile(tmpPath.c_str(), roadW, roadH, gRgba.data())) {
                        tempFiles.Track(tmpPath);
                        effRoadGlow[i] = tmpPath;
                        ++autoGenCount;
                    } else {
                        allOk = false;
                    }
                }
            }
        }

        // Auto-generate missing mega_build / mega_glow from mega_normal
        if (!def.megaNormalFile.empty() && (effMegaBuild[i].empty() || effMegaGlow[i].empty())) {
            std::vector<uint8_t> megaRgba;
            int megaW = 0, megaH = 0;
            if (DecodePngToRgba(def.megaNormalFile.c_str(), megaW, megaH, megaRgba)) {
                std::vector<uint8_t> bRgba, gRgba;
                MakeBuildAndGlowRgba(megaRgba, megaW, megaH, bRgba, gRgba);
                if (effMegaBuild[i].empty()) {
                    std::string tmpPath = CreateTempPngPath("mega_build");
                    if (WriteRgbaPngFile(tmpPath.c_str(), megaW, megaH, bRgba.data())) {
                        tempFiles.Track(tmpPath);
                        effMegaBuild[i] = tmpPath;
                        ++autoGenCount;
                    } else {
                        allOk = false;
                    }
                }
                if (effMegaGlow[i].empty()) {
                    std::string tmpPath = CreateTempPngPath("mega_glow");
                    if (WriteRgbaPngFile(tmpPath.c_str(), megaW, megaH, gRgba.data())) {
                        tempFiles.Track(tmpPath);
                        effMegaGlow[i] = tmpPath;
                        ++autoGenCount;
                    } else {
                        allOk = false;
                    }
                }
            } else {
                YYTK::Log(CLR_RED, "Failed to decode mega_normal for auto build/glow (%s): %s",
                          def.configKey.c_str(), def.megaNormalFile.c_str());
                allOk = false;
            }
        }
    }

    if (autoGenCount > 0) {
        YYTK::Log(CLR_AQUA, "Auto-generated %d derived card sprite(s) (*_build / *_glow / road_land).", autoGenCount);
    }

    if (!BatchMergeCustomFrames(SPR_S_CARD_FACE,   29, 29, effFace))  allOk = false;
    if (!BatchMergeCustomFrames(SPR_S_LANDS,       25, 35, effLand))  allOk = false;
    if (!BatchMergeCustomFrames(SPR_S_LANDS_BUILD, 25, 35, effBuild)) allOk = false;
    if (!BatchMergeCustomFrames(SPR_S_LANDS_GLOW,  25, 35, effGlow))  allOk = false;

    for (size_t i = 0; i < n; ++i) {
        auto& def = g_CustomCards[i];
        if (!def.roadNormalFile.empty()) {
            def.roadNormalSpr = LoadStripSprite(def.roadNormalFile.c_str(), 6, 0.0, 0.0);
            if (def.roadNormalSpr < 0) allOk = false;
        }
        if (!effRoadBuild[i].empty()) {
            def.roadBuildSpr = LoadStripSprite(effRoadBuild[i].c_str(), 6, 0.0, 0.0);
            if (def.roadBuildSpr < 0) allOk = false;
        }
        if (!effRoadGlow[i].empty()) {
            def.roadGlowSpr = LoadStripSprite(effRoadGlow[i].c_str(), 6, 0.0, 0.0);
            if (def.roadGlowSpr < 0) allOk = false;
        }
        if (!def.megaNormalFile.empty()) {
            def.megaNormalSpr = LoadStripSprite(def.megaNormalFile.c_str(), 9, 0.0, 10.0);
            if (def.megaNormalSpr < 0) allOk = false;
        }
        if (!effMegaBuild[i].empty()) {
            def.megaBuildSpr = LoadStripSprite(effMegaBuild[i].c_str(), 9, 0.0, 10.0);
            if (def.megaBuildSpr < 0) allOk = false;
        }
        if (!effMegaGlow[i].empty()) {
            def.megaGlowSpr = LoadStripSprite(effMegaGlow[i].c_str(), 9, 0.0, 10.0);
            if (def.megaGlowSpr < 0) allOk = false;
        }
        if (!def.battleBackdropFile.empty()) {
            def.battleBackdropSpr = LoadStripSprite(def.battleBackdropFile.c_str(), def.battleBackdropFrames, 0.0, 0.0);
            if (def.battleBackdropSpr < 0) allOk = false;
        }
    }

    auto loadUiPng = [](const char* fileName) -> int {
        char p[MAX_PATH];
        snprintf(p, sizeof(p), "%s\\Assets\\CustomCard\\ui\\%s", YYTK::g_ExeDir, fileName);
        int spr = YYTK::CallBuiltin("sprite_add", {
            YYTK::MakeString(p),
            RValue::FromDouble(1.0),
            RValue::FromBool(false),
            RValue::FromBool(false),
            RValue::FromDouble(0.0),
            RValue::FromDouble(0.0)
        }).AsInt(-1);
        if (spr >= 0) {
            YYTK::Log(CLR_GREEN, "Loaded ui\\%s -> spr=%d", fileName, spr);
        } else {
            YYTK::Log(CLR_YELLOW, "ui\\%s not found; using monochrome procedural fallback.", fileName);
        }
        return spr;
    };

    g_GoldenCounterSpr = loadUiPng("golden_counter.png");
    g_ExtenderTopSpr   = loadUiPng("extender_top.png");
    g_ExtenderMidSpr   = loadUiPng("extender_mid.png");
    g_ExtenderBotSpr   = loadUiPng("extender_bot.png");

    g_AssetsLoaded = allOk;
}

} // namespace CustomCardMod
