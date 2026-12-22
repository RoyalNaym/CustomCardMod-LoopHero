#include "mod_state.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace CustomCardMod {

namespace {

std::string ToLowerEnemyAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

int LoadEnemyStripSprite(const char* fullPath, int frames, double xorig, double yorig, double playbackFps) {
    if (!fullPath || !fullPath[0]) return -1;

    int spr = YYTK::CallBuiltin("sprite_add", {
        YYTK::MakeString(fullPath),
        RValue::FromDouble(static_cast<double>(std::max(1, frames))),
        RValue::FromBool(false),
        RValue::FromBool(false),
        RValue::FromDouble(xorig),
        RValue::FromDouble(yorig)
    }).AsInt(-1);
    if (spr < 0) {
        YYTK::Log(CLR_RED, "Failed to load enemy sprite: %s", fullPath);
        return -1;
    }

    if (playbackFps > 0.0) {
        YYTK::CallBuiltin("sprite_set_speed", {
            RValue::FromDouble(static_cast<double>(spr)),
            RValue::FromDouble(playbackFps),
            RValue::FromDouble(0.0)
        });
    }

    int actualFrames = YYTK::CallBuiltin("sprite_get_number", {RValue::FromDouble(static_cast<double>(spr))}).AsInt(-1);
    if (actualFrames != frames) {
        YYTK::Log(CLR_YELLOW, "Enemy sprite %s frame count mismatch: got %d, expected %d", fullPath, actualFrames, frames);
    }
    YYTK::Log(CLR_GREEN, "Loaded enemy sprite %s -> spr=%d (frames=%d, orig=%.0f,%.0f, fps=%.0f)",
              fullPath, spr, actualFrames, xorig, yorig, playbackFps);
    return spr;
}

bool ResolveAndValidateEnemyFrames(const CustomEnemyDef& def,
                                   const char* slotName,
                                   const std::string& path,
                                   int& framesInOut,
                                   int expectedFrameW,
                                   int expectedFrameH) {
    if (path.empty()) return false;
    int w = 0, h = 0;
    if (!ReadPngDimensions(path.c_str(), w, h)) {
        YYTK::Log(CLR_RED, "Enemy '%s' %s sprite unreadable or not a valid PNG: %s",
                  def.key.c_str(), slotName, path.c_str());
        return false;
    }
    if (framesInOut <= 0) {
        if (w <= 0 || (w % expectedFrameW) != 0) {
            YYTK::Log(CLR_RED, "Enemy '%s' %s sprite '%s' is %dx%d; width must be a multiple of %d",
                      def.key.c_str(), slotName, path.c_str(), w, h, expectedFrameW);
            return false;
        }
        framesInOut = w / expectedFrameW;
        if (h != expectedFrameH) {
            YYTK::Log(CLR_YELLOW, "Enemy '%s' %s sprite '%s' height is %d (expected %d).",
                      def.key.c_str(), slotName, path.c_str(), h, expectedFrameH);
        }
        YYTK::Log(CLR_AQUA, "Enemy '%s' %s auto-inferred %d frame(s) from %dx%d PNG.",
                  def.key.c_str(), slotName, framesInOut, w, h);
    } else if (w <= 0 || (w % framesInOut) != 0) {
        YYTK::Log(CLR_YELLOW, "Enemy '%s' %s sprite '%s' width %d is not evenly divisible by explicit frames=%d.",
                  def.key.c_str(), slotName, path.c_str(), w, framesInOut);
    }
    return true;
}

bool IsAllowedEnemyTrait(const std::string& t) {
    static const char* const kAllowed[] = {
        "thorny", "thickhide", "poisonous", "truestrike", "dmgalldodge",
        "battlemaster", "lone_wolf", "ambush", "corrosive_hit", "cold_touch",
        "nocorpse", "badcorpse", "bony", "reckless", "chaotic",
        "fatalist", "impenetrable", "coward", "antimag"
    };
    for (const char* name : kAllowed) {
        if (t == name) return true;
    }
    return false;
}

void ApplyEnemyTypeFlag(CustomEnemyDef& def, const std::string& rawType) {
    std::string t = ToLowerEnemyAscii(rawType);
    if (t == "living")                           def.typeLiving = true;
    else if (t == "undead")                      def.typeUndead = true;
    else if (t == "vampire")                     def.typeVampire = true;
    else if (t == "swarm")                       def.typeSwarm = true;
    else if (t == "tree" || t == "plant")        def.typeTree = true;
    else if (t == "liquid")                      def.typeLiquid = true;
    else if (t == "thing" || t == "object")      def.typeThing = true;
    else if (t == "artificial")                  def.typeArtificial = true;
    else if (t == "cosmic")                      def.typeCosmic = true;
    else if (t == "magicdamage" || t == "mage")  def.typeMagicDamage = true;
    else if (t == "soul")                        def.typeSoul = true;
    else {
        YYTK::Log(CLR_YELLOW, "Unknown enemy type '%s' in %s; ignoring.", rawType.c_str(), def.key.c_str());
    }
}

void SyncOneTypeList(const char* listGlobalName, bool CustomEnemyDef::*flag) {
    double listId = YYTK::GetGlobalVar(listGlobalName).AsDouble(-1.0);
    if (!DsListExists(listId)) return;
    for (const auto& def : g_CustomEnemies) {
        if (def.*flag) {
            DsListEnsureContains(listId, def.id);
        }
    }
}

void PadOneEnemyStatList(const char* globalName, int& origSizeOut) {
    if (g_CustomEnemies.empty() || g_CustomEnemyMaxId < FIRST_CUSTOM_ENEMY_ID) return;
    double listId = YYTK::GetGlobalVar(globalName).AsDouble(-1.0);
    if (!DsListExists(listId)) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(listId)}).AsInt(-1);
    if (sz < 0) return;
    if (origSizeOut < 0 && sz > 0) {
        origSizeOut = sz;
        YYTK::Log(CLR_AQUA, "Vanilla %s size = %d", globalName, sz);
    }
    while (sz <= g_CustomEnemyMaxId) {
        YYTK::CallBuiltin("ds_list_add", {RValue::FromDouble(listId), RValue::FromDouble(0.0)});
        ++sz;
    }
}

void RestoreOneEnemyStatList(const char* globalName, int origSize) {
    if (origSize <= 0) return;
    double listId = YYTK::GetGlobalVar(globalName).AsDouble(-1.0);
    if (!DsListExists(listId)) return;
    for (int guard = 0; guard < 512; ++guard) {
        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(listId)}).AsInt(-1);
        if (sz <= origSize) break;
        YYTK::CallBuiltin("ds_list_delete", {RValue::FromDouble(listId), RValue::FromDouble(static_cast<double>(sz - 1))});
    }
}

} // namespace

CustomEnemyDef* FindCustomEnemy(int eid) {
    for (auto& def : g_CustomEnemies) {
        if (def.id == eid) return &def;
    }
    return nullptr;
}

CustomEnemyDef* FindCustomEnemyByKey(const std::string& key, const std::string& preferPackId) {
    if (key.empty()) return nullptr;
    size_t colon = key.find(':');
    if (colon != std::string::npos) {
        std::string pId = key.substr(0, colon);
        std::string k   = key.substr(colon + 1);
        for (auto& def : g_CustomEnemies) {
            if (def.packId == pId && def.key == k) return &def;
        }
        return nullptr;
    }
    if (!preferPackId.empty()) {
        for (auto& def : g_CustomEnemies) {
            if (def.packId == preferPackId && def.key == key) return &def;
        }
    }
    for (auto& def : g_CustomEnemies) {
        if (def.key == key) return &def;
    }
    return nullptr;
}

void LoadCustomEnemyDefs() {
    g_CustomEnemies.clear();
    g_CustomEnemyMaxId = FIRST_CUSTOM_ENEMY_ID - 1;
    g_EnemyAssetsLoaded = false;
    g_EnemyTypesSynced = false;

    std::unordered_set<int> usedIds;
    std::vector<CustomEnemyDef> pendingAutoId;

    for (const auto& pack : g_LoadedPacks) {
        std::string enemiesDir = pack.dirPath + "\\enemies";
        std::string searchPattern = enemiesDir + "\\*.json";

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
            std::string fullPath = enemiesDir + "\\" + fileName;

            JsonValue root;
            std::string err;
            if (!ParseJsonFile(fullPath.c_str(), root, err)) {
                YYTK::Log(CLR_RED, "Failed to parse enemy JSON %s\\%s: %s",
                          pack.id.c_str(), fileName.c_str(), err.c_str());
                continue;
            }
            if (!root.IsObject()) {
                YYTK::Log(CLR_RED, "Enemy JSON %s\\%s root is not an object; skipping.",
                          pack.id.c_str(), fileName.c_str());
                continue;
            }

            CustomEnemyDef def;
            def.packId = pack.id;
            def.key = root.GetString("key");
            if (def.key.empty()) {
                def.key = fileName;
                size_t dot = def.key.rfind('.');
                if (dot != std::string::npos) def.key.resize(dot);
            }
            def.name = root.GetString("name", def.key);

            const JsonValue* types = root.Find("types");
            if (types && types->IsArray()) {
                for (const auto& tv : types->arrVal) {
                    if (tv.IsString() && !tv.strVal.empty()) {
                        ApplyEnemyTypeFlag(def, tv.strVal);
                    }
                }
            }

            const JsonValue* stats = root.Find("stats");
            if (stats && stats->IsObject()) {
                def.hp              = stats->GetDouble("hp", def.hp);
                def.damage          = stats->GetDouble("damage", def.damage);
                def.defense         = stats->GetDouble("defense", def.defense);
                def.attackSpeed     = stats->GetDouble("attack_speed", def.attackSpeed);
                def.evasion         = stats->GetDouble("evasion", def.evasion);
                def.regen           = stats->GetDouble("regen", def.regen);
                def.magicHp         = stats->GetDouble("magic_hp", def.magicHp);
                def.counter         = stats->GetDouble("counter", def.counter);
                def.critChance      = stats->GetDouble("crit_chance", def.critChance);
                def.critDamage      = stats->GetDouble("crit_damage", def.critDamage);
                def.vampHealPercent = stats->GetDouble("vamp_heal_percent", def.vampHealPercent);
                def.xp              = stats->GetDouble("xp", def.xp);
            }

            const JsonValue* loot = root.Find("loot");
            if (loot && loot->IsObject()) {
                def.itemChance     = loot->GetDouble("item_chance", def.itemChance);
                def.itemMin        = std::max(0, loot->GetInt("min_items", def.itemMin));
                def.itemMax        = std::max(def.itemMin, loot->GetInt("max_items", def.itemMax));
                def.itemBonusLevel = loot->GetInt("bonus_level", def.itemBonusLevel);
                def.itemTier       = std::max(1, loot->GetInt("tier", def.itemTier));
            }

            const JsonValue* traits = root.Find("traits");
            if (traits && traits->IsArray()) {
                for (const auto& tr : traits->arrVal) {
                    if (!tr.IsString() || tr.strVal.empty()) continue;
                    std::string t = ToLowerEnemyAscii(tr.strVal);
                    if (t == "corpse_bad") t = "badcorpse";
                    if (IsAllowedEnemyTrait(t)) {
                        def.traits.push_back(t);
                    } else {
                        YYTK::Log(CLR_YELLOW, "Unknown/unsupported trait '%s' in enemy %s:%s; ignoring.",
                                  tr.strVal.c_str(), pack.id.c_str(), def.key.c_str());
                    }
                }
            }

            const JsonValue* sprites = root.Find("sprites");
            if (sprites && sprites->IsObject()) {
                def.mapIconFile = ResolvePackAssetPath(sprites->GetString("map_icon"), enemiesDir, pack.dirPath);
                if (sprites->Find("map_icon_frames")) def.mapIconFrames = std::max(1, sprites->GetInt("map_icon_frames", 0));
                def.idleFile    = ResolvePackAssetPath(sprites->GetString("idle"), enemiesDir, pack.dirPath);
                if (sprites->Find("idle_frames"))     def.idleFrames    = std::max(1, sprites->GetInt("idle_frames", 0));
                def.chargeFile  = ResolvePackAssetPath(sprites->GetString("charge"), enemiesDir, pack.dirPath);
                if (sprites->Find("charge_frames"))   def.chargeFrames  = std::max(1, sprites->GetInt("charge_frames", 0));
                def.attackFile  = ResolvePackAssetPath(sprites->GetString("attack"), enemiesDir, pack.dirPath);
                if (sprites->Find("attack_frames"))   def.attackFrames  = std::max(1, sprites->GetInt("attack_frames", 0));
                def.hurtFile    = ResolvePackAssetPath(sprites->GetString("hurt"), enemiesDir, pack.dirPath);
                if (sprites->Find("hurt_frames"))     def.hurtFrames    = std::max(1, sprites->GetInt("hurt_frames", 0));
                def.deathFile   = ResolvePackAssetPath(sprites->GetString("death"), enemiesDir, pack.dirPath);
                if (sprites->Find("death_frames"))    def.deathFrames   = std::max(1, sprites->GetInt("death_frames", 0));
            }

            const JsonValue* idVal = root.Find("id");
            if (idVal && idVal->IsNumber()) {
                int explicitId = static_cast<int>(llround(idVal->numVal));
                if (explicitId < FIRST_CUSTOM_ENEMY_ID) {
                    YYTK::Log(CLR_RED, "Enemy %s\\%s has invalid id=%d (must be >= %d); skipping.",
                              pack.id.c_str(), fileName.c_str(), explicitId, FIRST_CUSTOM_ENEMY_ID);
                    continue;
                }
                if (usedIds.find(explicitId) != usedIds.end()) {
                    YYTK::Log(CLR_RED, "Enemy %s\\%s duplicates id=%d; skipping.",
                              pack.id.c_str(), fileName.c_str(), explicitId);
                    continue;
                }
                def.id = explicitId;
                usedIds.insert(explicitId);
                g_CustomEnemies.push_back(std::move(def));
            } else {
                pendingAutoId.push_back(std::move(def));
            }
        }
    }

    int nextId = FIRST_CUSTOM_ENEMY_ID;
    for (auto& def : pendingAutoId) {
        while (usedIds.find(nextId) != usedIds.end()) ++nextId;
        def.id = nextId;
        usedIds.insert(nextId);
        ++nextId;
        g_CustomEnemies.push_back(std::move(def));
    }

    std::sort(g_CustomEnemies.begin(), g_CustomEnemies.end(), [](const CustomEnemyDef& a, const CustomEnemyDef& b) {
        return a.id < b.id;
    });

    if (!g_CustomEnemies.empty()) {
        g_CustomEnemyMaxId = g_CustomEnemies.back().id;
    }

    YYTK::Log(CLR_AQUA, "Loaded %d custom enemy definition(s) from %zu enabled pack(s) (maxId=%d).",
              static_cast<int>(g_CustomEnemies.size()), g_LoadedPacks.size(), g_CustomEnemyMaxId);
    for (const auto& def : g_CustomEnemies) {
        YYTK::Log(CLR_AQUA, "  Enemy id=%d [%s:%s] name=\"%s\" hp=%.1f dmg=%.1f spd=%.2f xp=%.0f",
                  def.id, def.packId.c_str(), def.key.c_str(), def.name.c_str(),
                  def.hp, def.damage, def.attackSpeed, def.xp);
    }
}

void LoadCustomEnemySprites() {
    if (g_EnemyAssetsLoaded) return;
    bool allOk = true;
    for (auto& def : g_CustomEnemies) {
        if (ResolveAndValidateEnemyFrames(def, "map_icon", def.mapIconFile, def.mapIconFrames, 13, 13)) {
            def.mapIconSpr = LoadEnemyStripSprite(def.mapIconFile.c_str(), def.mapIconFrames, 6.0, 6.0, 4.0);
        }
        if (ResolveAndValidateEnemyFrames(def, "idle", def.idleFile, def.idleFrames, 60, 38)) {
            def.idleSpr = LoadEnemyStripSprite(def.idleFile.c_str(), def.idleFrames, 0.0, 0.0, 10.0);
        }
        if (ResolveAndValidateEnemyFrames(def, "attack", def.attackFile, def.attackFrames, 60, 38)) {
            def.attackSpr = LoadEnemyStripSprite(def.attackFile.c_str(), def.attackFrames, 0.0, 0.0, 10.0);
        }
        if (ResolveAndValidateEnemyFrames(def, "death", def.deathFile, def.deathFrames, 60, 38)) {
            def.deathSpr = LoadEnemyStripSprite(def.deathFile.c_str(), def.deathFrames, 0.0, 0.0, 10.0);
        }

        if (!def.chargeFile.empty()) {
            if (ResolveAndValidateEnemyFrames(def, "charge", def.chargeFile, def.chargeFrames, 60, 38)) {
                def.chargeSpr = LoadEnemyStripSprite(def.chargeFile.c_str(), def.chargeFrames, 0.0, 0.0, 10.0);
            }
        }
        if (def.chargeSpr < 0) {
            def.chargeSpr = def.idleSpr;
        }

        if (!def.hurtFile.empty()) {
            if (ResolveAndValidateEnemyFrames(def, "hurt", def.hurtFile, def.hurtFrames, 60, 38)) {
                def.hurtSpr = LoadEnemyStripSprite(def.hurtFile.c_str(), def.hurtFrames, 0.0, 0.0, 10.0);
            }
        }
        if (def.hurtSpr < 0) {
            def.hurtSpr = def.idleSpr;
        }

        if (!def.HasRequiredSprites()) {
            allOk = false;
            YYTK::Log(CLR_RED, "Enemy %s:%s (id=%d) is missing required sprites.",
                      def.packId.c_str(), def.key.c_str(), def.id);
        }
    }
    g_EnemyAssetsLoaded = allOk;
}

void SyncCustomEnemiesInTypeLists() {
    if (g_CustomEnemies.empty()) return;
    double livingList = YYTK::GetGlobalVar("entype_living").AsDouble(-1.0);
    if (!DsListExists(livingList)) return;

    SyncOneTypeList("entype_living",      &CustomEnemyDef::typeLiving);
    SyncOneTypeList("entype_undead",      &CustomEnemyDef::typeUndead);
    SyncOneTypeList("entype_vampire",     &CustomEnemyDef::typeVampire);
    SyncOneTypeList("entype_swarm",       &CustomEnemyDef::typeSwarm);
    SyncOneTypeList("entype_tree",        &CustomEnemyDef::typeTree);
    SyncOneTypeList("entype_liquid",      &CustomEnemyDef::typeLiquid);
    SyncOneTypeList("entype_thing",       &CustomEnemyDef::typeThing);
    SyncOneTypeList("entype_artificial",  &CustomEnemyDef::typeArtificial);
    SyncOneTypeList("entype_cosmic",      &CustomEnemyDef::typeCosmic);
    SyncOneTypeList("entype_magicdamage", &CustomEnemyDef::typeMagicDamage);
    SyncOneTypeList("entype_soul",        &CustomEnemyDef::typeSoul);
    g_EnemyTypesSynced = true;
}

void EnsureEnemyStatListsCoverCustomEnemies() {
    PadOneEnemyStatList("stat_kill_list", g_OrigStatKillListSize);
    PadOneEnemyStatList("stat_death_enemy_list", g_OrigStatDeathEnemyListSize);
}

void RestoreEnemyStatListsOriginalSize() {
    RestoreOneEnemyStatList("stat_kill_list", g_OrigStatKillListSize);
    RestoreOneEnemyStatList("stat_death_enemy_list", g_OrigStatDeathEnemyListSize);
}

void ResolveCardEnemySpawners() {
    for (auto& card : g_CustomCards) {
        if (!card.spawnEnemyKey.empty()) {
            const CustomEnemyDef* edef = FindCustomEnemyByKey(card.spawnEnemyKey, card.packId);
            if (edef) {
                card.spawnEnemyId = edef->id;
                YYTK::Log(CLR_AQUA, "Card %s (id=%d) spawner resolved '%s' -> enemy id=%d",
                          card.configKey.c_str(), card.id, card.spawnEnemyKey.c_str(), card.spawnEnemyId);
            } else {
                YYTK::Log(CLR_YELLOW, "Card %s (id=%d) spawner could not find enemy key '%s'.",
                          card.configKey.c_str(), card.id, card.spawnEnemyKey.c_str());
            }
        }
    }
}

void ApplyCustomEnemyStats(CInstance* self, const CustomEnemyDef& def) {
    if (!self) return;

    // Assign battle animation strips (fallback to idle if optional sprites are unavailable)
    int idleSpr   = def.idleSpr;
    int chargeSpr = (def.chargeSpr >= 0) ? def.chargeSpr : idleSpr;
    int attackSpr = (def.attackSpr >= 0) ? def.attackSpr : idleSpr;
    int hurtSpr   = (def.hurtSpr >= 0)   ? def.hurtSpr   : idleSpr;
    int deathSpr  = (def.deathSpr >= 0)  ? def.deathSpr  : idleSpr;

    YYTK::SetInstVar(self, "idle",         RValue::FromDouble(static_cast<double>(idleSpr)));
    YYTK::SetInstVar(self, "charge",       RValue::FromDouble(static_cast<double>(chargeSpr)));
    YYTK::SetInstVar(self, "atack",        RValue::FromDouble(static_cast<double>(attackSpr)));
    YYTK::SetInstVar(self, "hurt",         RValue::FromDouble(static_cast<double>(hurtSpr)));
    YYTK::SetInstVar(self, "die",          RValue::FromDouble(static_cast<double>(deathSpr)));
    YYTK::SetInstVar(self, "sprite_index", RValue::FromDouble(static_cast<double>(idleSpr)));
    YYTK::SetInstVar(self, "image_index",  RValue::FromDouble(0.0));
    YYTK::SetInstVar(self, "orig",         RValue::FromDouble(0.0));

    YYTK::SetInstVar(self, "txt_name", YYTK::MakeString(def.name.c_str()));

    // Type flags for tooltips, perks, and native combat interactions
    YYTK::SetInstVar(self, "living",      RValue::FromDouble(def.typeLiving      ? 1.0 : 0.0));
    YYTK::SetInstVar(self, "undead",      RValue::FromDouble(def.typeUndead      ? 1.0 : 0.0));
    YYTK::SetInstVar(self, "vampire",     RValue::FromDouble(def.typeVampire     ? 1.0 : 0.0));
    YYTK::SetInstVar(self, "swarm",       RValue::FromDouble(def.typeSwarm       ? 1.0 : 0.0));
    YYTK::SetInstVar(self, "tree",        RValue::FromDouble(def.typeTree        ? 1.0 : 0.0));
    YYTK::SetInstVar(self, "liquid",      RValue::FromDouble(def.typeLiquid      ? 1.0 : 0.0));
    YYTK::SetInstVar(self, "thing",       RValue::FromDouble(def.typeThing       ? 1.0 : 0.0));
    YYTK::SetInstVar(self, "artificial",  RValue::FromDouble(def.typeArtificial  ? 1.0 : 0.0));
    YYTK::SetInstVar(self, "cosmic",      RValue::FromDouble(def.typeCosmic      ? 1.0 : 0.0));
    YYTK::SetInstVar(self, "magicdamage", RValue::FromDouble(def.typeMagicDamage ? 1.0 : 0.0));
    YYTK::SetInstVar(self, "soul",        RValue::FromDouble(def.typeSoul        ? 1.0 : 0.0));

    SyncCustomEnemiesInTypeLists();

    // Vanilla scaling factors (matches variables.ini [game] enemy_scale_* & round_buff_*)
    double globalCircle = YYTK::GetGlobalVar("circle_num").AsDouble(1.0);
    double circle = YYTK::GetInstVar(self, "lvl").AsDouble(globalCircle);
    if (circle < 1.0) circle = (globalCircle >= 1.0) ? globalCircle : 1.0;
    YYTK::SetInstVar(self, "lvl", RValue::FromDouble(circle));

    int diff = YYTK::GetGlobalVar("difficulty").AsInt(0);
    if (diff < 0) diff = 0;
    if (diff > 3) diff = 3;

    double enemyScale = (diff == 0) ? 0.95 : 1.0;
    double defaultRoundBuff = (diff == 0) ? 0.006 : ((diff == 1) ? 0.01 : 0.014);
    double roundBuff = YYTK::GetGlobalVar("INI_ROUNDBUFF").AsDouble(defaultRoundBuff);
    double loopFactor = circle * (1.0 + roundBuff * (circle - 1.0)) * enemyScale;

    double hpDesScale = YYTK::GetGlobalVar("HP_desscale").AsDouble(1.0);
    if (hpDesScale < 0.1) hpDesScale = 0.1;

    double oasisSpd = YYTK::GetGlobalVar("ATTSPDfoe_oasis").AsDouble(1.0);
    if (oasisSpd < 0.25) oasisSpd = 0.25;

    double questScale = (YYTK::GetInstVar(self, "quest").AsDouble(0.0) > 0.5) ? 1.15 : 1.0;

    double hpMax = std::max(1.0, def.hp * loopFactor * hpDesScale * questScale);
    double str   = std::max(0.5, def.damage * loopFactor * questScale);
    double defV  = std::max(0.0, def.defense * loopFactor);
    double spd   = std::max(0.1, def.attackSpeed * oasisSpd);
    double regen = def.regen * loopFactor;
    double hpMag = def.magicHp * loopFactor;
    double xp    = std::max(1.0, round(def.xp * (1.0 + 0.1 * (circle - 1.0))));

    YYTK::SetInstVar(self, "hp",              RValue::FromDouble(hpMax));
    YYTK::SetInstVar(self, "hpmax",           RValue::FromDouble(hpMax));
    YYTK::SetInstVar(self, "hp_disp",         RValue::FromDouble(hpMax));
    YYTK::SetInstVar(self, "base_hpmax",      RValue::FromDouble(hpMax));
    YYTK::SetInstVar(self, "str",             RValue::FromDouble(str));
    YYTK::SetInstVar(self, "base_str",        RValue::FromDouble(str));
    YYTK::SetInstVar(self, "def",             RValue::FromDouble(defV));
    YYTK::SetInstVar(self, "base_def",        RValue::FromDouble(defV));
    YYTK::SetInstVar(self, "spd",             RValue::FromDouble(spd));
    YYTK::SetInstVar(self, "base_spd",        RValue::FromDouble(spd));
    YYTK::SetInstVar(self, "evade",           RValue::FromDouble(def.evasion));
    YYTK::SetInstVar(self, "base_evd",        RValue::FromDouble(def.evasion));
    YYTK::SetInstVar(self, "regen",           RValue::FromDouble(regen));
    YYTK::SetInstVar(self, "hpmag",           RValue::FromDouble(hpMag));
    YYTK::SetInstVar(self, "hpmagmax",        RValue::FromDouble(hpMag));
    YYTK::SetInstVar(self, "counter",         RValue::FromDouble(def.counter));
    YYTK::SetInstVar(self, "critchan",        RValue::FromDouble(def.critChance));
    YYTK::SetInstVar(self, "critperc",        RValue::FromDouble(def.critDamage));
    YYTK::SetInstVar(self, "vamphealpercent", RValue::FromDouble(def.vampHealPercent));
    YYTK::SetInstVar(self, "xp_give",         RValue::FromDouble(xp));

    // Loot parameters
    YYTK::SetInstVar(self, "item_chance",            RValue::FromDouble(def.itemChance));
    YYTK::SetInstVar(self, "item_number_bottomline", RValue::FromDouble(static_cast<double>(def.itemMin)));
    YYTK::SetInstVar(self, "item_number_topline",    RValue::FromDouble(static_cast<double>(def.itemMax)));
    YYTK::SetInstVar(self, "item_bonuslevel",        RValue::FromDouble(static_cast<double>(def.itemBonusLevel)));
    YYTK::SetInstVar(self, "tier",                   RValue::FromDouble(static_cast<double>(def.itemTier)));

    // Optional boolean native traits
    for (const auto& trait : def.traits) {
        double val = (trait == "bony") ? 0.7 : 1.0;
        YYTK::SetInstVar(self, trait.c_str(), RValue::FromDouble(val));
    }

    // Tile modifier buffs (Lighthouse & Vampire Mansion)
    if (YYTK::GetInstVar(self, "light").AsDouble(0.0) > 0.5) {
        double curSpdBuff = YYTK::GetInstVar(self, "spd_buff").AsDouble(0.0);
        YYTK::SetInstVar(self, "spd_buff", RValue::FromDouble(curSpdBuff + 0.2));
    }
    if (YYTK::GetInstVar(self, "vamp").AsDouble(0.0) > 0.5 && !def.typeArtificial && !def.typeThing) {
        YYTK::SetInstVar(self, "vamp", RValue::FromDouble(1.0));
    }

    // Let Loop Hero compute native battle-start auras and buffs
    if (OrigNewUnitBuffs) {
        RValue dummy;
        OrigNewUnitBuffs(self, self, &dummy, 0, nullptr);
    }

    YYTK::Log(CLR_AQUA, "Applied custom enemy stats id=%d (%s) lvl=%.0f hp=%.1f str=%.1f spd=%.2f xp=%.0f",
              def.id, def.name.c_str(), circle, hpMax, str, spd, xp);
}

RValue* __cdecl HookEnemyStats(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    int eid = self ? YYTK::GetInstVar(self, "enemy").AsInt(-1) : -1;
    if (const CustomEnemyDef* def = FindCustomEnemy(eid)) {
        EnsureEnemyStatListsCoverCustomEnemies();
        ApplyCustomEnemyStats(self, *def);
        if (result) *result = RValue::FromDouble(0.0);
        return result;
    }
    return OrigEnemyStats(self, other, result, argc, args);
}

} // namespace CustomCardMod
