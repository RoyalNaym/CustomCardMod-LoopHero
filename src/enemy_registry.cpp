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
        "fatalist", "impenetrable", "coward", "antimag", "deathrow"
    };
    for (const char* name : kAllowed) {
        if (t == name) return true;
    }
    return false;
}

int TraitNameToVanillaSkillId(const std::string& t) {
    if (t == "corrosive_hit") return 0;
    if (t == "bony")          return 4;
    if (t == "battlemaster")  return 5;
    if (t == "dmgalldodge")   return 7;
    if (t == "thickhide")     return 8;
    if (t == "cold_touch")    return 15;
    if (t == "poisonous")     return 20;
    if (t == "deathrow")      return 30;
    if (t == "chaotic")       return 33;
    if (t == "ambush")        return 48;
    if (t == "coward")        return 61;
    if (t == "impenetrable")  return 66;
    if (t == "fatalist")      return 68;
    if (t == "thorny")        return 71;
    if (t == "antimag")       return 104;
    return -1;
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
    int nextCustomSkillId = 1000;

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
                double critChanRaw  = stats->GetDouble("crit_chance", def.critChance);
                if (critChanRaw > 1.0) critChanRaw /= 100.0;
                def.critChance      = std::max(0.0, std::min(1.0, critChanRaw));
                def.critDamage      = stats->GetDouble("crit_damage", def.critDamage);
                double critGainRaw  = stats->GetDouble("crit_gain_per_hit", def.critGainPerHit);
                if (critGainRaw > 1.0) critGainRaw /= 100.0;
                def.critGainPerHit  = std::max(0.0, std::min(1.0, critGainRaw));
                double splashRaw    = stats->GetDouble("crit_splash_ratio", def.critSplashRatio);
                if (splashRaw > 1.0) splashRaw /= 100.0;
                def.critSplashRatio = std::max(0.0, std::min(2.0, splashRaw));
                def.critSplashOnEvade = stats->GetBool("crit_splash_on_evade", def.critSplashOnEvade);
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
                    std::string rawName;
                    int minChap = 1;
                    double customVal = -1.0;
                    if (tr.IsString()) {
                        rawName = tr.strVal;
                    } else if (tr.IsObject()) {
                        rawName = tr.GetString("trait");
                        if (rawName.empty()) rawName = tr.GetString("name");
                        if (tr.Find("min_chapter")) {
                            minChap = tr.GetInt("min_chapter", 1);
                        } else if (tr.Find("chapter")) {
                            minChap = tr.GetInt("chapter", 1);
                        }
                        minChap = std::max(1, std::min(4, minChap));
                        if (tr.Find("reduction")) {
                            double red = tr.GetDouble("reduction", -1.0);
                            if (red > 1.0) red /= 100.0;
                            if (red >= 0.0 && red < 1.0) {
                                customVal = 1.0 - red;
                            }
                        } else if (tr.Find("value")) {
                            customVal = tr.GetDouble("value", -1.0);
                        }
                    } else {
                        continue;
                    }
                    if (rawName.empty()) continue;
                    std::string t = ToLowerEnemyAscii(rawName);
                    if (t == "corpse_bad") t = "badcorpse";
                    if (IsAllowedEnemyTrait(t)) {
                        if (t == "impenetrable" && customVal > 0.0 && customVal <= 1.0) {
                            def.customImpenetrableMult = customVal;
                        }
                        def.traits.push_back(EnemyTraitSpec{t, minChap, customVal});
                    } else {
                        YYTK::Log(CLR_YELLOW, "Unknown/unsupported trait '%s' in enemy %s:%s; ignoring.",
                                  rawName.c_str(), pack.id.c_str(), def.key.c_str());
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
                def.appearFile = ResolvePackAssetPath(sprites->GetString("appear"), enemiesDir, pack.dirPath);
                if (sprites->Find("appear_frames")) def.appearFrames = std::max(1, sprites->GetInt("appear_frames", 0));
                def.appearDropPx    = std::max(0.0, sprites->GetDouble("appear_drop_px", 0.0));
                def.appearFallTicks = std::max(1, sprites->GetInt("appear_fall_ticks", 16));
                def.appearLandTicks = std::max(0, sprites->GetInt("appear_land_ticks", 10));
                def.attackFile  = ResolvePackAssetPath(sprites->GetString("attack"), enemiesDir, pack.dirPath);
                if (sprites->Find("attack_frames"))   def.attackFrames  = std::max(1, sprites->GetInt("attack_frames", 0));
                def.attackAltFile = ResolvePackAssetPath(sprites->GetString("attack_alt"), enemiesDir, pack.dirPath);
                if (sprites->Find("attack_alt_frames")) def.attackAltFrames = std::max(1, sprites->GetInt("attack_alt_frames", 0));
                def.attackAltChance = std::max(0.0, std::min(1.0, sprites->GetDouble("attack_alt_chance", 0.25)));
                def.attackAltOnCrit = sprites->GetBool("attack_alt_on_crit", false);
                def.battleOriginX   = sprites->GetInt("origin_x", 0);
                def.battleOriginY   = sprites->GetInt("origin_y", 0);
                def.hurtFile    = ResolvePackAssetPath(sprites->GetString("hurt"), enemiesDir, pack.dirPath);
                if (sprites->Find("hurt_frames"))     def.hurtFrames    = std::max(1, sprites->GetInt("hurt_frames", 0));
                def.deathFile   = ResolvePackAssetPath(sprites->GetString("death"), enemiesDir, pack.dirPath);
                if (sprites->Find("death_frames"))    def.deathFrames   = std::max(1, sprites->GetInt("death_frames", 0));
                if (const JsonValue* ei = sprites->Find("encyclopedia_icon"); ei && ei->IsString() && !ei->strVal.empty()) {
                    def.encycloIconFile = ResolvePackAssetPath(ei->strVal, enemiesDir, pack.dirPath);
                }
                if (const JsonValue* ef = sprites->Find("encyclo_frame"); ef && ef->IsString() && !ef->strVal.empty()) {
                    def.encycloFrameFile = ResolvePackAssetPath(ef->strVal, enemiesDir, pack.dirPath);
                }
                if (sprites->Find("encyclo_icon_offset_x")) {
                    def.encycloIconOffsetX = sprites->GetInt("encyclo_icon_offset_x", 0);
                }
                if (sprites->Find("encyclo_icon_offset_y")) {
                    def.encycloIconOffsetY = sprites->GetInt("encyclo_icon_offset_y", 0);
                }
            }
            if (def.encycloIconFile.empty()) {
                if (const JsonValue* ei = root.Find("encyclopedia_icon"); ei && ei->IsString() && !ei->strVal.empty()) {
                    def.encycloIconFile = ResolvePackAssetPath(ei->strVal, enemiesDir, pack.dirPath);
                }
            }
            if (def.encycloIconOffsetX == 0 && root.Find("encyclo_icon_offset_x")) {
                def.encycloIconOffsetX = root.GetInt("encyclo_icon_offset_x", 0);
            }
            if (def.encycloIconOffsetY == 0 && root.Find("encyclo_icon_offset_y")) {
                def.encycloIconOffsetY = root.GetInt("encyclo_icon_offset_y", 0);
            }

            def.description = root.GetString("description", "");
            if (const JsonValue* loreVal = root.Find("lore")) {
                if (loreVal->IsString() && !loreVal->strVal.empty()) {
                    def.lore.push_back(loreVal->strVal);
                } else if (loreVal->IsArray()) {
                    for (const auto& entry : loreVal->arrVal) {
                        if (entry.IsString() && !entry.strVal.empty()) {
                            def.lore.push_back(entry.strVal);
                        }
                    }
                }
            }
            if (const JsonValue* secVal = root.Find("encyclopedia_section"); secVal && secVal->IsString()) {
                std::string s = ToLowerEnemyAscii(secVal->strVal);
                if (s == "boss" || s == "bosses") {
                    def.encycloSection = 1;
                } else if (s == "secret_boss" || s == "secret_bosses" || s == "secret") {
                    def.encycloSection = 2;
                } else {
                    def.encycloSection = 0;
                }
            } else {
                def.encycloSection = 0;
            }
            int maxArts = static_cast<int>(def.lore.size());
            int initArts = root.GetInt("encyclopedia_initial_articles", 0);
            def.encycloInitialArticles = std::max(0, std::min(initArts, maxArts));
            def.unlockedLoreCount = def.encycloInitialArticles;
            def.encycloUnlocked = root.GetBool("encyclopedia_unlocked", true);
            def.encycloHidden   = root.GetBool("encyclopedia_hidden", false);
            def.isBystander     = root.GetBool("bystander", false);
            def.centerWhenSolo  = root.GetBool("center_when_solo", false);
            def.encycloUnlockOnEncounter = root.GetBool("encyclopedia_unlock_on_encounter", false);

            if (const JsonValue* cs = root.Find("custom_skill")) {
                if (cs->IsString() && !cs->strVal.empty()) {
                    def.customSkillText = cs->strVal;
                    def.customSkillMinChapter = 1;
                    def.customSkillId = nextCustomSkillId++;
                } else if (cs->IsObject()) {
                    std::string text = cs->GetString("text", "");
                    if (text.empty()) {
                        std::string title = cs->GetString("title", "");
                        std::string desc  = cs->GetString("description", "");
                        if (!title.empty() && !desc.empty()) {
                            text = "^" + title + "^#" + desc;
                        } else if (!desc.empty()) {
                            text = desc;
                        }
                    }
                    if (!text.empty()) {
                        def.customSkillText = text;
                        int mc = cs->GetInt("min_chapter", cs->GetInt("chapter", 1));
                        def.customSkillMinChapter = std::max(1, std::min(4, mc));
                        def.customSkillIcon = cs->GetInt("icon", 31);
                        def.customSkillId = nextCustomSkillId++;
                    }
                }
            }

            if (const JsonValue* cf = root.Find("coin_flip_encounter"); cf && cf->IsObject()) {
                CoinFlipEncounterSpec& spec = def.coinFlip;
                spec.enabled                 = true;
                spec.headsChance             = std::max(0.0, std::min(1.0, cf->GetDouble("heads_chance", 0.5)));
                spec.firstHeadsDialogKey     = cf->GetString("first_heads_dialogue");
                spec.firstTailsDialogKey     = cf->GetString("first_tails_dialogue");
                spec.repeatHeadsDialogKey    = cf->GetString("repeat_heads_dialogue");
                spec.repeatTailsDialogKey    = cf->GetString("repeat_tails_dialogue");
                spec.afterFirstDialogKey     = cf->GetString("after_first_dialogue");
                spec.skipRepeatDialogue      = cf->GetBool("skip_repeat_dialogue", false);
                spec.bystanderHoistFile      = ResolvePackAssetPath(cf->GetString("bystander_hoist_sprite"), enemiesDir, pack.dirPath);
                spec.bystanderHeadsFile      = ResolvePackAssetPath(cf->GetString("bystander_heads_sprite"), enemiesDir, pack.dirPath);
                spec.bystanderTailsFile      = ResolvePackAssetPath(cf->GetString("bystander_tails_sprite"), enemiesDir, pack.dirPath);
                spec.flipIdleFrames          = std::max(1, cf->GetInt("flip_idle_frames", 24));
                spec.flipHoistFrames         = std::max(1, cf->GetInt("flip_hoist_frames", 30));
                spec.flipRevealFrames        = std::max(1, cf->GetInt("flip_reveal_frames", 24));
                spec.headsEnemyKey           = cf->GetString("heads_enemy_key");
                if (cf->Find("heads_enemy_id")) {
                    spec.headsEnemyId = cf->GetInt("heads_enemy_id", -1);
                }
                spec.headsDestroyTileCardKey = cf->GetString("heads_destroy_tile_card_key");
                if (cf->Find("heads_destroy_tile_card_id")) {
                    spec.headsDestroyTileCardId = cf->GetInt("heads_destroy_tile_card_id", -1);
                }
                spec.tailsEnemyId   = cf->GetInt("tails_enemy_id", 7);
                spec.tailsCount     = std::max(1, std::min(5, cf->GetInt("tails_count", 3)));
                spec.tailsAltEnemyId = cf->GetInt("tails_alt_enemy_id", 22);
                spec.tailsAltChance = std::max(0.0, std::min(1.0, cf->GetDouble("tails_alt_chance", 0.12)));
                if (cf->Find("tails_alt_chance_ch4")) {
                    spec.tailsAltChanceCh4 = std::max(0.0, std::min(1.0, cf->GetDouble("tails_alt_chance_ch4", spec.tailsAltChance)));
                }
            }

            const JsonValue* sounds = root.Find("sounds");
            if (sounds && sounds->IsObject()) {
                ResolveSoundReference(sounds->GetString("appear"), enemiesDir, pack.dirPath,
                                      def.appearSoundPath, def.appearSoundVanillaName);
                ResolveSoundReference(sounds->GetString("attack"), enemiesDir, pack.dirPath,
                                      def.attackSoundPath, def.attackSoundVanillaName);
                ResolveSoundReference(sounds->GetString("attack_alt"), enemiesDir, pack.dirPath,
                                      def.attackAltSoundPath, def.attackAltSoundVanillaName);
                ResolveSoundReference(sounds->GetString("hurt"), enemiesDir, pack.dirPath,
                                      def.hurtSoundPath, def.hurtSoundVanillaName);
                ResolveSoundReference(sounds->GetString("death"), enemiesDir, pack.dirPath,
                                      def.deathSoundPath, def.deathSoundVanillaName);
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
        double ox = static_cast<double>(def.battleOriginX);
        double oy = static_cast<double>(def.battleOriginY);
        if (ResolveAndValidateEnemyFrames(def, "idle", def.idleFile, def.idleFrames, 60, 38)) {
            def.idleSpr = LoadEnemyStripSprite(def.idleFile.c_str(), def.idleFrames, ox, oy, 10.0);
        }
        if (!def.appearFile.empty()) {
            if (ResolveAndValidateEnemyFrames(def, "appear", def.appearFile, def.appearFrames, 60, 38)) {
                def.appearSpr = LoadEnemyStripSprite(def.appearFile.c_str(), def.appearFrames, ox, oy, 10.0);
            }
        }
        if (ResolveAndValidateEnemyFrames(def, "attack", def.attackFile, def.attackFrames, 60, 38)) {
            def.attackSpr = LoadEnemyStripSprite(def.attackFile.c_str(), def.attackFrames, ox, oy, 10.0);
        }
        if (!def.attackAltFile.empty()) {
            if (ResolveAndValidateEnemyFrames(def, "attack_alt", def.attackAltFile, def.attackAltFrames, 60, 38)) {
                def.attackAltSpr = LoadEnemyStripSprite(def.attackAltFile.c_str(), def.attackAltFrames, ox, oy, 10.0);
            }
        }
        if (ResolveAndValidateEnemyFrames(def, "death", def.deathFile, def.deathFrames, 60, 38)) {
            def.deathSpr = LoadEnemyStripSprite(def.deathFile.c_str(), def.deathFrames, ox, oy, 10.0);
        }

        if (!def.chargeFile.empty()) {
            if (ResolveAndValidateEnemyFrames(def, "charge", def.chargeFile, def.chargeFrames, 60, 38)) {
                def.chargeSpr = LoadEnemyStripSprite(def.chargeFile.c_str(), def.chargeFrames, ox, oy, 10.0);
            }
        }
        if (def.chargeSpr < 0) {
            def.chargeSpr = def.idleSpr;
        }

        if (!def.hurtFile.empty()) {
            if (ResolveAndValidateEnemyFrames(def, "hurt", def.hurtFile, def.hurtFrames, 60, 38)) {
                def.hurtSpr = LoadEnemyStripSprite(def.hurtFile.c_str(), def.hurtFrames, ox, oy, 10.0);
            }
        }
        if (def.hurtSpr < 0) {
            def.hurtSpr = def.idleSpr;
        }

        if (def.coinFlip.enabled) {
            if (!def.coinFlip.bystanderHoistFile.empty()) {
                def.coinFlip.bystanderHoistSpr = LoadEnemyStripSprite(def.coinFlip.bystanderHoistFile.c_str(), 1, 0.0, 0.0, 10.0);
            }
            if (!def.coinFlip.bystanderHeadsFile.empty()) {
                def.coinFlip.bystanderHeadsSpr = LoadEnemyStripSprite(def.coinFlip.bystanderHeadsFile.c_str(), 1, 0.0, 0.0, 10.0);
            }
            if (!def.coinFlip.bystanderTailsFile.empty()) {
                def.coinFlip.bystanderTailsSpr = LoadEnemyStripSprite(def.coinFlip.bystanderTailsFile.c_str(), 1, 0.0, 0.0, 10.0);
            }
        }

        if (!def.encycloFrameFile.empty()) {
            def.encycloFrameSpr = LoadEnemyStripSprite(def.encycloFrameFile.c_str(), 1, 0.0, 0.0, 0.0);
            if (def.encycloFrameSpr >= 0) {
                def.encycloFrameW = YYTK::CallBuiltin("sprite_get_width", {RValue::FromDouble(static_cast<double>(def.encycloFrameSpr))}).AsInt(0);
                def.encycloFrameH = YYTK::CallBuiltin("sprite_get_height", {RValue::FromDouble(static_cast<double>(def.encycloFrameSpr))}).AsInt(0);
            }
        }
        if (def.encycloFrameSpr < 0 && def.idleSpr >= 0) {
            int iw = YYTK::CallBuiltin("sprite_get_width", {RValue::FromDouble(static_cast<double>(def.idleSpr))}).AsInt(0);
            int ih = YYTK::CallBuiltin("sprite_get_height", {RValue::FromDouble(static_cast<double>(def.idleSpr))}).AsInt(0);
            if (iw > 60 || ih > 38) {
                def.encycloFrameW = iw;
                def.encycloFrameH = ih;
            }
        }

        if (!def.HasRequiredSprites()) {
            allOk = false;
            YYTK::Log(CLR_RED, "Enemy %s:%s (id=%d) is missing required sprites.",
                      def.packId.c_str(), def.key.c_str(), def.id);
        }
        if (!def.appearSoundPath.empty() || !def.appearSoundVanillaName.empty()) {
            def.appearSndId = LoadCustomOrVanillaSound(def.appearSoundPath, def.appearSoundVanillaName);
        }
        if (!def.attackSoundPath.empty() || !def.attackSoundVanillaName.empty()) {
            def.attackSndId = LoadCustomOrVanillaSound(def.attackSoundPath, def.attackSoundVanillaName);
        }
        if (!def.attackAltSoundPath.empty() || !def.attackAltSoundVanillaName.empty()) {
            def.attackAltSndId = LoadCustomOrVanillaSound(def.attackAltSoundPath, def.attackAltSoundVanillaName);
        }
        if (!def.hurtSoundPath.empty() || !def.hurtSoundVanillaName.empty()) {
            def.hurtSndId = LoadCustomOrVanillaSound(def.hurtSoundPath, def.hurtSoundVanillaName);
        }
        if (!def.deathSoundPath.empty() || !def.deathSoundVanillaName.empty()) {
            def.deathSndId = LoadCustomOrVanillaSound(def.deathSoundPath, def.deathSoundVanillaName);
        }
    }

    // Merge custom enemy Bestiary portraits into SPR_S_ENCYCLOMONSTERS (39x29, origin 0,0) aligned by subimage == eid
    g_OrigEncycloMonsterCount = YYTK::CallBuiltin("sprite_get_number", {
        RValue::FromDouble(static_cast<double>(SPR_S_ENCYCLOMONSTERS))
    }).AsInt(59);

    if (!g_CustomEnemies.empty() && g_CustomEnemyMaxId >= FIRST_CUSTOM_ENEMY_ID) {
        constexpr int kEncW = 39;
        constexpr int kEncH = 29;
        std::string padPngPath;
        if (!WriteTransparentTempPng(kEncW, kEncH, padPngPath)) {
            YYTK::Log(CLR_YELLOW, "Failed to create transparent 39x29 pad PNG for s_encyclomonsters.");
        } else {
            double xoff = YYTK::CallBuiltin("sprite_get_xoffset", {RValue::FromDouble(static_cast<double>(SPR_S_ENCYCLOMONSTERS))}).AsDouble(0.0);
            double yoff = YYTK::CallBuiltin("sprite_get_yoffset", {RValue::FromDouble(static_cast<double>(SPR_S_ENCYCLOMONSTERS))}).AsDouble(0.0);
            int dupSpr = YYTK::CallBuiltin("sprite_duplicate", {RValue::FromDouble(static_cast<double>(SPR_S_ENCYCLOMONSTERS))}).AsInt(-1);
            if (dupSpr < 0) {
                YYTK::Log(CLR_RED, "Failed to duplicate s_encyclomonsters for portrait merge.");
                DeleteFileA(padPngPath.c_str());
            } else {
                auto MergeSingleFramePng = [dupSpr](const char* path) -> bool {
                    int tmp = YYTK::CallBuiltin("sprite_add", {
                        YYTK::MakeString(path),
                        RValue::FromDouble(1.0),
                        RValue::FromBool(false),
                        RValue::FromBool(false),
                        RValue::FromDouble(0.0),
                        RValue::FromDouble(0.0)
                    }).AsInt(-1);
                    if (tmp < 0) return false;
                    YYTK::CallBuiltin("sprite_merge", {
                        RValue::FromDouble(static_cast<double>(dupSpr)),
                        RValue::FromDouble(static_cast<double>(tmp))
                    });
                    YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(tmp))});
                    return true;
                };

                auto BuildPortraitFromFile = [](const std::string& path, int explicitFrames,
                                                int inferFrameW, bool flipH, std::vector<uint8_t>& outPortrait,
                                                int cropOffsetX = 0, int cropOffsetY = 0) -> bool {
                    if (path.empty()) return false;
                    int w = 0, h = 0;
                    std::vector<uint8_t> rgba;
                    if (!DecodePngToRgba(path.c_str(), w, h, rgba) || w <= 0 || h <= 0) return false;
                    int frames = explicitFrames;
                    if (frames <= 0) {
                        if (inferFrameW > 0 && w >= inferFrameW && (w % inferFrameW) == 0) {
                            frames = w / inferFrameW;
                        } else {
                            frames = 1;
                        }
                    }
                    int frameW = std::max(1, w / std::max(1, frames));
                    if (frames > 1) {
                        std::vector<uint8_t> f0;
                        if (!ExtractStripFrame0Rgba(rgba, w, h, frameW, f0)) return false;
                        if (flipH) FlipRgbaHorizontal(f0, frameW, h);
                        return Crop1to1IntoCanvas(f0, frameW, h, kEncW, kEncH, outPortrait, cropOffsetX, cropOffsetY);
                    }
                    if (flipH) FlipRgbaHorizontal(rgba, w, h);
                    return Crop1to1IntoCanvas(rgba, w, h, kEncW, kEncH, outPortrait, cropOffsetX, cropOffsetY);
                };

                int curCount = g_OrigEncycloMonsterCount;
                while (curCount < FIRST_CUSTOM_ENEMY_ID) {
                    if (!MergeSingleFramePng(padPngPath.c_str())) {
                        YYTK::Log(CLR_RED, "Failed padding s_encyclomonsters at slot %d.", curCount);
                        break;
                    }
                    ++curCount;
                }

                for (int eid = FIRST_CUSTOM_ENEMY_ID; eid <= g_CustomEnemyMaxId; ++eid) {
                    CustomEnemyDef* def = FindCustomEnemy(eid);
                    std::vector<uint8_t> portrait;
                    bool built = false;
                    if (def) {
                        if (!def->encycloIconFile.empty()) {
                            built = BuildPortraitFromFile(def->encycloIconFile, 1, 0, false, portrait,
                                                          def->encycloIconOffsetX, def->encycloIconOffsetY);
                        }
                        if (!built && !def->idleFile.empty()) {
                            built = BuildPortraitFromFile(def->idleFile, def->idleFrames, 60, true, portrait,
                                                          def->encycloIconOffsetX, def->encycloIconOffsetY);
                        }
                        if (!built && !def->mapIconFile.empty()) {
                            built = BuildPortraitFromFile(def->mapIconFile, def->mapIconFrames, 13, true, portrait,
                                                          def->encycloIconOffsetX, def->encycloIconOffsetY);
                        }
                    }

                    if (built && !portrait.empty()) {
                        char tag[32];
                        snprintf(tag, sizeof(tag), "enc_mon_%d", eid);
                        std::string tmpPath = CreateTempPngPath(tag);
                        if (WriteRgbaPngFile(tmpPath.c_str(), kEncW, kEncH, portrait.data())) {
                            MergeSingleFramePng(tmpPath.c_str());
                            DeleteFileA(tmpPath.c_str());
                        } else {
                            MergeSingleFramePng(padPngPath.c_str());
                        }
                    } else {
                        MergeSingleFramePng(padPngPath.c_str());
                    }
                }

                YYTK::CallBuiltin("sprite_assign", {
                    RValue::FromDouble(static_cast<double>(SPR_S_ENCYCLOMONSTERS)),
                    RValue::FromDouble(static_cast<double>(dupSpr))
                });
                YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(dupSpr))});
                YYTK::CallBuiltin("sprite_set_offset", {
                    RValue::FromDouble(static_cast<double>(SPR_S_ENCYCLOMONSTERS)),
                    RValue::FromDouble(xoff),
                    RValue::FromDouble(yoff)
                });

                DeleteFileA(padPngPath.c_str());
                int finalCount = YYTK::CallBuiltin("sprite_get_number", {
                    RValue::FromDouble(static_cast<double>(SPR_S_ENCYCLOMONSTERS))
                }).AsInt(-1);
                YYTK::Log(CLR_GREEN, "Merged custom enemy portraits into s_encyclomonsters: orig=%d -> final=%d (maxEnemyId=%d)",
                          g_OrigEncycloMonsterCount, finalCount, g_CustomEnemyMaxId);
            }
        }
    }

    int skillIconSpr = YYTK::CallBuiltin("asset_get_index", {YYTK::MakeString("s_buffs_skills")}).AsInt(-1);
    int skillIconFrames = (skillIconSpr >= 0)
        ? YYTK::CallBuiltin("sprite_get_number", {RValue::FromDouble(static_cast<double>(skillIconSpr))}).AsInt(0)
        : 0;
    if (skillIconFrames > 0) {
        int ord = 0;
        for (auto& def : g_CustomEnemies) {
            if (def.customSkillId >= 1000 && !def.customSkillText.empty()) {
                int iconFrame = ((def.customSkillIcon % skillIconFrames) + skillIconFrames) % skillIconFrames;
                int baseMul = std::max(10, (1000 / skillIconFrames) + 2) + ord;
                def.customSkillId = baseMul * skillIconFrames + iconFrame;
                ++ord;
                YYTK::Log(CLR_AQUA, "Assigned custom skill id=%d (s_buffs_skills frames=%d, icon=%d) for %s",
                          def.customSkillId, skillIconFrames, iconFrame, def.name.c_str());
            }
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
    double killList = YYTK::GetGlobalVar("stat_kill_list").AsDouble(-1.0);
    if (DsListExists(killList)) {
        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(killList)}).AsInt(0);
        for (const auto& def : g_CustomEnemies) {
            if (def.id < 0 || def.id >= sz || def.killCount <= 0) continue;
            double curVal = YYTK::CallBuiltin("ds_list_find_value", {
                RValue::FromDouble(killList),
                RValue::FromDouble(static_cast<double>(def.id))
            }).AsDouble(0.0);
            if (static_cast<double>(def.killCount) > curVal) {
                YYTK::CallBuiltin("ds_list_replace", {
                    RValue::FromDouble(killList),
                    RValue::FromDouble(static_cast<double>(def.id)),
                    RValue::FromDouble(static_cast<double>(def.killCount))
                });
            }
        }
    }
}

void RestoreEnemyStatListsOriginalSize() {
    double killList = YYTK::GetGlobalVar("stat_kill_list").AsDouble(-1.0);
    if (DsListExists(killList)) {
        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(killList)}).AsInt(0);
        for (auto& def : g_CustomEnemies) {
            if (def.id < 0 || def.id >= sz) continue;
            double val = YYTK::CallBuiltin("ds_list_find_value", {
                RValue::FromDouble(killList),
                RValue::FromDouble(static_cast<double>(def.id))
            }).AsDouble(0.0);
            int curKills = static_cast<int>(lround(val));
            if (curKills > def.killCount) {
                def.killCount = curKills;
            }
        }
    }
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
        if (card.battleJoin.enabled && !card.battleJoin.enemyKey.empty()) {
            const CustomEnemyDef* edef = FindCustomEnemyByKey(card.battleJoin.enemyKey, card.packId);
            if (edef) {
                card.battleJoin.enemyId = edef->id;
                YYTK::Log(CLR_AQUA, "Card %s (id=%d) battle join resolved '%s' -> enemy id=%d",
                          card.configKey.c_str(), card.id, card.battleJoin.enemyKey.c_str(), card.battleJoin.enemyId);
            } else {
                YYTK::Log(CLR_YELLOW, "Card %s (id=%d) battle join could not find enemy key '%s'.",
                          card.configKey.c_str(), card.id, card.battleJoin.enemyKey.c_str());
            }
        }
        if (!card.wanderOccupantEnemyKey.empty()) {
            const CustomEnemyDef* edef = FindCustomEnemyByKey(card.wanderOccupantEnemyKey, card.packId);
            if (edef) {
                card.wanderOccupantEnemyId = edef->id;
                YYTK::Log(CLR_AQUA, "Card %s (id=%d) wander occupant resolved '%s' -> enemy id=%d (replenish=%dd)",
                          card.configKey.c_str(), card.id, card.wanderOccupantEnemyKey.c_str(),
                          card.wanderOccupantEnemyId, card.wanderOccupantReplenishDays);
            } else {
                YYTK::Log(CLR_YELLOW, "Card %s (id=%d) wander occupant could not find enemy key '%s'.",
                          card.configKey.c_str(), card.id, card.wanderOccupantEnemyKey.c_str());
            }
        }
    }

    for (auto& edef : g_CustomEnemies) {
        if (!edef.coinFlip.enabled) continue;
        if (!edef.coinFlip.headsEnemyKey.empty()) {
            if (const CustomEnemyDef* hdef = FindCustomEnemyByKey(edef.coinFlip.headsEnemyKey, edef.packId)) {
                edef.coinFlip.headsEnemyId = hdef->id;
                YYTK::Log(CLR_AQUA, "Enemy %s (id=%d) coin_flip heads_enemy resolved '%s' -> enemy id=%d",
                          edef.key.c_str(), edef.id, edef.coinFlip.headsEnemyKey.c_str(), hdef->id);
            } else {
                YYTK::Log(CLR_YELLOW, "Enemy %s (id=%d) coin_flip could not find heads_enemy_key '%s'.",
                          edef.key.c_str(), edef.id, edef.coinFlip.headsEnemyKey.c_str());
            }
        }
        if (!edef.coinFlip.headsDestroyTileCardKey.empty()) {
            if (const CustomCardDef* cdef = FindCustomCardByKey(edef.coinFlip.headsDestroyTileCardKey, edef.packId)) {
                edef.coinFlip.headsDestroyTileCardId = cdef->id;
                YYTK::Log(CLR_AQUA, "Enemy %s (id=%d) coin_flip destroy tile card resolved '%s' -> card id=%d",
                          edef.key.c_str(), edef.id, edef.coinFlip.headsDestroyTileCardKey.c_str(), cdef->id);
            } else {
                YYTK::Log(CLR_YELLOW, "Enemy %s (id=%d) coin_flip could not find heads_destroy_tile_card_key '%s'.",
                          edef.key.c_str(), edef.id, edef.coinFlip.headsDestroyTileCardKey.c_str());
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
    if (def.attackAltSpr >= 0 && !def.attackAltOnCrit && def.attackAltChance > 0.0) {
        std::uniform_real_distribution<double> roll01(0.0, 1.0);
        if (roll01(g_WanderRng) < def.attackAltChance) {
            attackSpr = def.attackAltSpr;
        }
    }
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

    // Check whether this call is in a live battle or in Camp Bestiary preview
    int fightWinCnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_WINDOW))}).AsInt(0);
    double roadScale = 1.0;
    if (fightWinCnt > 0) {
        double fwId = YYTK::CallBuiltin("instance_find", {
            RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_WINDOW)),
            RValue::FromDouble(0.0)
        }).AsDouble(-1.0);
        if (fwId > 0.0 && YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(fwId)}).AsDouble() > 0.5) {
            double ttId = YYTK::GetInstVar(fwId, "target_tile").AsDouble(-1.0);
            if (ttId > 0.0 && YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(ttId)}).AsDouble() > 0.5) {
                double rs = YYTK::GetInstVar(ttId, "road_scale").AsDouble(1.0);
                if (rs > 0.01) roadScale = rs;
            }
        }
    }

    double enemyScale = (diff == 0) ? 0.95 : 1.0;
    double defaultRoundBuff = (diff == 0) ? 0.006 : ((diff == 1) ? 0.01 : 0.014);
    double roundBuff = YYTK::GetGlobalVar("INI_ROUNDBUFF").AsDouble(defaultRoundBuff);
    double loopFactor = circle * (1.0 + roundBuff * (circle - 1.0)) * enemyScale * roadScale;

    double hpDesScale = YYTK::GetGlobalVar("HP_desscale").AsDouble(1.0);
    if (hpDesScale < 0.1) hpDesScale = 0.1;

    double oasisSpd = YYTK::GetGlobalVar("ATTSPDfoe_oasis").AsDouble(1.0);
    if (oasisSpd < 0.25) oasisSpd = 0.25;

    double questScale = (YYTK::GetInstVar(self, "quest").AsDouble(0.0) > 0.5) ? 3.0 : 1.0;

    double hpMax = std::max(1.0, def.hp * loopFactor * hpDesScale * questScale);
    double str   = std::max(0.5, def.damage * loopFactor * questScale);
    double defV  = std::max(0.0, def.defense * loopFactor);
    double spd   = def.isBystander ? 0.0 : std::max(0.1, def.attackSpeed * oasisSpd);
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
    if (def.isBystander) {
        YYTK::SetInstVar(self, "turn",     RValue::FromDouble(0.0));
        YYTK::SetInstVar(self, "turn_max", RValue::FromDouble(100.0));
    }
    YYTK::SetInstVar(self, "evade",           RValue::FromDouble(def.evasion));
    YYTK::SetInstVar(self, "base_evd",        RValue::FromDouble(def.evasion));
    YYTK::SetInstVar(self, "regen",           RValue::FromDouble(regen));
    YYTK::SetInstVar(self, "hpmag",           RValue::FromDouble(hpMag));
    YYTK::SetInstVar(self, "hpmagmax",        RValue::FromDouble(hpMag));
    double critMult = def.critDamage;
    if (critMult > 10.0) critMult /= 100.0;
    else if (critMult <= 0.0) critMult = 2.0;

    YYTK::SetInstVar(self, "counter",         RValue::FromDouble(def.counter));
    YYTK::SetInstVar(self, "critchan",        RValue::FromDouble(def.critChance));
    YYTK::SetInstVar(self, "critperc",        RValue::FromDouble(critMult));
    YYTK::SetInstVar(self, "vamphealpercent", RValue::FromDouble(def.vampHealPercent));
    YYTK::SetInstVar(self, "xp_give",         RValue::FromDouble(xp));

    // Loot parameters
    YYTK::SetInstVar(self, "item_chance",            RValue::FromDouble(def.itemChance));
    YYTK::SetInstVar(self, "item_number_bottomline", RValue::FromDouble(static_cast<double>(def.itemMin)));
    YYTK::SetInstVar(self, "item_number_topline",    RValue::FromDouble(static_cast<double>(def.itemMax)));
    YYTK::SetInstVar(self, "item_bonuslevel",        RValue::FromDouble(static_cast<double>(def.itemBonusLevel)));
    YYTK::SetInstVar(self, "tier",                   RValue::FromDouble(static_cast<double>(def.itemTier)));

    // Determine chapter cap for traits (live battle vs Camp Bestiary preview)
    int curChapter = diff + 1;
    int bossKilled = YYTK::GetGlobalVar("BOSS_KILED").AsInt(0);
    int skillChapterCap = (fightWinCnt > 0)
                              ? curChapter
                              : std::max(1, std::min(4, std::max(curChapter, bossKilled + 1)));

    // Optional native traits (filtered by min_chapter; in Bestiary, enable unlocked-chapter traits so ___skill_text reads their values)
    for (const auto& ts : def.traits) {
        if (skillChapterCap < ts.minChapter) continue;
        double val = 1.0;
        if (ts.name == "bony")           val = (ts.value > 0.0) ? ts.value : 0.7;
        else if (ts.name == "thickhide") val = (ts.value > 0.0) ? ts.value : 0.3;
        YYTK::SetInstVar(self, ts.name.c_str(), RValue::FromDouble(val));
    }

    // Populate native _draw_skill_list so both battle hover tooltips and Bestiary Abilities And Notes show traits and custom skills
    double skillListId = YYTK::GetInstVar(self, "_draw_skill_list").AsDouble(-1.0);
    if (DsListExists(skillListId)) {
        YYTK::CallBuiltin("ds_list_clear", {RValue::FromDouble(skillListId)});
        struct PendingSkillEntry {
            int minChapter;
            int skillId;
        };
        std::vector<PendingSkillEntry> entries;
        if (def.customSkillId >= 1000 && !def.customSkillText.empty()) {
            entries.push_back({def.customSkillMinChapter, def.customSkillId});
        }
        for (const auto& ts : def.traits) {
            int sid = TraitNameToVanillaSkillId(ts.name);
            if (sid >= 0) {
                entries.push_back({ts.minChapter, sid});
            }
        }
        std::stable_sort(entries.begin(), entries.end(), [](const PendingSkillEntry& a, const PendingSkillEntry& b) {
            return a.minChapter < b.minChapter;
        });
        bool addedLockedMarker = false;
        for (const auto& e : entries) {
            if (e.minChapter <= skillChapterCap) {
                YYTK::CallBuiltin("ds_list_add", {
                    RValue::FromDouble(skillListId),
                    RValue::FromDouble(static_cast<double>(e.skillId))
                });
            } else if (fightWinCnt == 0 && !addedLockedMarker) {
                addedLockedMarker = true;
                YYTK::CallBuiltin("ds_list_add", {
                    RValue::FromDouble(skillListId),
                    RValue::FromDouble(-1.0)
                });
            }
        }
    }

    // Initialize live crit-slam tracker for battle instances
    if (fightWinCnt > 0 && (def.critGainPerHit > 0.0 || def.attackAltOnCrit || def.critSplashRatio > 0.0)) {
        int instId = ::GetInstanceId(self);
        if (instId > 0) {
            EnemyCritState st{};
            st.trackedCritChan = def.critChance;
            st.swingActive = false;
            st.swingIsCrit = false;
            g_EnemyCritState[instId] = st;
        }
    }

    // Tile modifier buffs (Lighthouse & Vampire Mansion)
    if (YYTK::GetInstVar(self, "light").AsDouble(0.0) > 0.5) {
        double curSpdBuff = YYTK::GetInstVar(self, "spd_buff").AsDouble(0.0);
        YYTK::SetInstVar(self, "spd_buff", RValue::FromDouble(curSpdBuff + 0.2));
    } else {
        YYTK::SetInstVar(self, "light", RValue::FromDouble(0.0));
    }
    if (YYTK::GetInstVar(self, "vamp").AsDouble(0.0) > 0.5 && !def.typeArtificial && !def.typeThing) {
        YYTK::SetInstVar(self, "vamp", RValue::FromDouble(1.0));
    } else {
        YYTK::SetInstVar(self, "vamp", RValue::FromDouble(0.0));
    }
    if (YYTK::GetInstVar(self, "ghost").AsDouble(0.0) <= 0.5) {
        YYTK::SetInstVar(self, "ghost", RValue::FromDouble(0.0));
    }
    if (YYTK::GetInstVar(self, "firefly").AsDouble(0.0) <= 0.5) {
        YYTK::SetInstVar(self, "firefly", RValue::FromDouble(0.0));
    }

    // Let Loop Hero compute native battle-start auras and buffs (only when a battle window exists;
    // o_camp_encyclo_enemysprite calls ___enemy_stats in Camp where o_fight_window does not exist!)
    if (OrigNewUnitBuffs && fightWinCnt > 0) {
        RValue dummy;
        OrigNewUnitBuffs(self, self, &dummy, 0, nullptr);
    }

    if (def.centerWhenSolo && fightWinCnt > 0) {
        int totalFe = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_ENEMY))}).AsInt(0);
        int meleeCnt = 0;
        for (int i = 0; i < totalFe; ++i) {
            double fid = YYTK::CallBuiltin("instance_find", {
                RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_ENEMY)),
                RValue::FromDouble(static_cast<double>(i))
            }).AsDouble(-1.0);
            if (fid > 0.0 && YYTK::GetInstVar(fid, "object_index").AsInt(-1) == OBJ_O_FIGHT_ENEMY) {
                ++meleeCnt;
            }
        }
        if (meleeCnt == 1) {
            double fwId = YYTK::CallBuiltin("instance_find", {
                RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_WINDOW)),
                RValue::FromDouble(0.0)
            }).AsDouble(-1.0);
            if (fwId > 0.0) {
                double fwX = YYTK::GetInstVar(fwId, "x").AsDouble(112.0);
                double fwY = YYTK::GetInstVar(fwId, "y").AsDouble(48.0);
                double origX = YYTK::GetInstVar(self, "x").AsDouble(0.0);
                double origY = YYTK::GetInstVar(self, "y").AsDouble(0.0);
                double cx = fwX + 186.0;
                double cy = fwY + 124.0;
                YYTK::SetInstVar(self, "x",      RValue::FromDouble(cx));
                YYTK::SetInstVar(self, "xstart", RValue::FromDouble(cx));
                YYTK::SetInstVar(self, "y",      RValue::FromDouble(cy));
                YYTK::SetInstVar(self, "ystart", RValue::FromDouble(cy));
                YYTK::Log(CLR_AQUA, "Centered solo enemy '%s' at (%.1f, %.1f) [fw=(%.1f, %.1f), orig=(%.1f, %.1f)]",
                          def.name.c_str(), cx, cy, fwX, fwY, origX, origY);
            }
        }
    }

    if (fightWinCnt > 0 && def.appearSpr >= 0) {
        StartCustomEnemyAppearAnim(self, def);
    }

    YYTK::Log(CLR_AQUA, "Applied custom enemy stats id=%d (%s) lvl=%.0f hp=%.1f str=%.1f spd=%.2f xp=%.0f",
              def.id, def.name.c_str(), circle, hpMax, str, spd, xp);
}

namespace {

struct ActiveEnemyAppear {
    int instId = -1;
    int appearSpr = -1;
    int appearFrames = 1;
    int idleSpr = -1;
    int landSndId = -1;
    double startY = 0.0;
    double targetY = 0.0;
    double dropPx = 0.0;
    double baseSpd = 0.0;
    int fallTicks = 16;
    int landTicks = 10;
    int tick = 0;
    bool landed = false;
};

std::unordered_map<int, ActiveEnemyAppear> g_ActiveEnemyAppears;

} // namespace

void ClearCustomEnemyAppearAnims() {
    g_ActiveEnemyAppears.clear();
}

void ClearEnemyCritState() {
    g_EnemyCritState.clear();
    g_InCustomSplashDamage = false;
}

void StartCustomEnemyAppearAnim(CInstance* self, const CustomEnemyDef& def) {
    if (!self || def.appearSpr < 0) return;
    int instId = ::GetInstanceId(self);
    if (instId <= 0) return;

    double targetY = YYTK::GetInstVar(self, "y").AsDouble(0.0);
    double baseSpd = YYTK::GetInstVar(self, "spd").AsDouble(def.attackSpeed);

    ActiveEnemyAppear a{};
    a.instId       = instId;
    a.appearSpr    = def.appearSpr;
    a.appearFrames = std::max(1, def.appearFrames);
    a.idleSpr      = def.idleSpr;
    a.landSndId    = def.appearSndId;
    a.targetY      = targetY;
    a.dropPx       = def.appearDropPx;
    a.startY       = targetY - def.appearDropPx;
    a.baseSpd      = baseSpd;
    a.fallTicks    = std::max(1, def.appearFallTicks);
    a.landTicks    = std::max(0, def.appearLandTicks);
    a.tick         = 0;
    a.landed       = false;

    YYTK::SetInstVar(self, "sprite_index", RValue::FromDouble(static_cast<double>(def.appearSpr)));
    YYTK::SetInstVar(self, "image_index",  RValue::FromDouble(0.0));
    YYTK::SetInstVar(self, "image_speed",  RValue::FromDouble(a.dropPx > 0.0 ? 0.0 : 1.0));
    YYTK::SetInstVar(self, "turn",         RValue::FromDouble(0.0));
    YYTK::SetInstVar(self, "spd",          RValue::FromDouble(0.0));

    if (a.dropPx > 0.0) {
        YYTK::SetInstVar(self, "y",      RValue::FromDouble(a.startY));
        YYTK::SetInstVar(self, "ystart", RValue::FromDouble(a.targetY));
    } else if (a.landSndId >= 0) {
        PlayCustomOrVanillaSound(a.landSndId);
    }

    g_ActiveEnemyAppears[instId] = a;
}

void TickCustomEnemyAppearAnims() {
    if (g_ActiveEnemyAppears.empty()) return;
    if (YYTK::GetGlobalVar("menu_open").AsDouble(0.0) >= 0.5 ||
        (!g_AutoTestActive && YYTK::GetGlobalVar("fight_pause").AsDouble(0.0) >= 0.5)) {
        return;
    }

    for (auto it = g_ActiveEnemyAppears.begin(); it != g_ActiveEnemyAppears.end(); ) {
        ActiveEnemyAppear& a = it->second;
        double idD = static_cast<double>(a.instId);
        if (YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(idD)}).AsDouble() < 0.5 ||
            YYTK::GetInstVar(idD, "hp").AsDouble(0.0) <= 0.0) {
            it = g_ActiveEnemyAppears.erase(it);
            continue;
        }

        YYTK::SetInstVar(idD, "turn", RValue::FromDouble(0.0));
        YYTK::SetInstVar(idD, "spd",  RValue::FromDouble(0.0));

        if (a.dropPx > 0.0) {
            if (a.tick < a.fallTicks) {
                double t = static_cast<double>(a.tick + 1) / static_cast<double>(a.fallTicks);
                double curY = a.startY + (a.targetY - a.startY) * (t * t);
                int f = (a.appearFrames >= 3) ? ((t < 0.45) ? 0 : 1) : 0;
                YYTK::SetInstVar(idD, "y",            RValue::FromDouble(curY));
                YYTK::SetInstVar(idD, "sprite_index", RValue::FromDouble(static_cast<double>(a.appearSpr)));
                YYTK::SetInstVar(idD, "image_index",  RValue::FromDouble(static_cast<double>(f)));
                YYTK::SetInstVar(idD, "image_speed",  RValue::FromDouble(0.0));
                ++a.tick;
                ++it;
            } else if (!a.landed) {
                a.landed = true;
                YYTK::SetInstVar(idD, "y",            RValue::FromDouble(a.targetY));
                YYTK::SetInstVar(idD, "ystart",       RValue::FromDouble(a.targetY));
                YYTK::SetInstVar(idD, "sprite_index", RValue::FromDouble(static_cast<double>(a.appearSpr)));
                YYTK::SetInstVar(idD, "image_index",  RValue::FromDouble(static_cast<double>(std::max(0, a.appearFrames - 1))));
                YYTK::SetInstVar(idD, "image_speed",  RValue::FromDouble(0.0));
                if (a.landSndId >= 0) {
                    PlayCustomOrVanillaSound(a.landSndId);
                }
                ++it;
            } else if (a.tick < a.fallTicks + a.landTicks) {
                YYTK::SetInstVar(idD, "y",            RValue::FromDouble(a.targetY));
                YYTK::SetInstVar(idD, "sprite_index", RValue::FromDouble(static_cast<double>(a.appearSpr)));
                YYTK::SetInstVar(idD, "image_index",  RValue::FromDouble(static_cast<double>(std::max(0, a.appearFrames - 1))));
                YYTK::SetInstVar(idD, "image_speed",  RValue::FromDouble(0.0));
                ++a.tick;
                ++it;
            } else {
                YYTK::SetInstVar(idD, "y",            RValue::FromDouble(a.targetY));
                YYTK::SetInstVar(idD, "ystart",       RValue::FromDouble(a.targetY));
                YYTK::SetInstVar(idD, "sprite_index", RValue::FromDouble(static_cast<double>(a.idleSpr)));
                YYTK::SetInstVar(idD, "image_index",  RValue::FromDouble(0.0));
                YYTK::SetInstVar(idD, "image_speed",  RValue::FromDouble(1.0));
                YYTK::SetInstVar(idD, "spd",          RValue::FromDouble(a.baseSpd));
                it = g_ActiveEnemyAppears.erase(it);
            }
        } else {
            ++a.tick;
            double imgIdx = YYTK::GetInstVar(idD, "image_index").AsDouble(0.0);
            if (imgIdx >= static_cast<double>(a.appearFrames - 1) || a.tick >= a.appearFrames * 6) {
                YYTK::SetInstVar(idD, "sprite_index", RValue::FromDouble(static_cast<double>(a.idleSpr)));
                YYTK::SetInstVar(idD, "image_index",  RValue::FromDouble(0.0));
                YYTK::SetInstVar(idD, "image_speed",  RValue::FromDouble(1.0));
                YYTK::SetInstVar(idD, "spd",          RValue::FromDouble(a.baseSpd));
                it = g_ActiveEnemyAppears.erase(it);
            } else {
                ++it;
            }
        }
    }
}

int EnsureCustomEnemyEncycloFrameSprite(CustomEnemyDef& def) {
    if (def.encycloFrameSpr >= 0) {
        return def.encycloFrameSpr;
    }
    if (def.encycloFrameW <= 0 || def.encycloFrameH <= 0) {
        return -1;
    }
    int fw = std::max(52, def.encycloFrameW);
    int fh = std::max(42, def.encycloFrameH);
    int surf = YYTK::CallBuiltin("surface_create", {
        RValue::FromDouble(static_cast<double>(fw)),
        RValue::FromDouble(static_cast<double>(fh))
    }).AsInt(-1);
    if (surf < 0) {
        YYTK::Log(CLR_YELLOW, "[Encyclo] surface_create(%d, %d) failed for '%s'.", fw, fh, def.name.c_str());
        return -1;
    }

    auto DrawPart = [](int left, int top, int width, int height, int dx, int dy) {
        if (width <= 0 || height <= 0) return;
        YYTK::CallBuiltin("draw_sprite_part", {
            RValue::FromDouble(static_cast<double>(SPR_S_BATTLEBOSSRAMKA)),
            RValue::FromDouble(0.0),
            RValue::FromDouble(static_cast<double>(left)),
            RValue::FromDouble(static_cast<double>(top)),
            RValue::FromDouble(static_cast<double>(width)),
            RValue::FromDouble(static_cast<double>(height)),
            RValue::FromDouble(static_cast<double>(dx)),
            RValue::FromDouble(static_cast<double>(dy))
        });
    };

    YYTK::CallBuiltin("surface_set_target", {RValue::FromDouble(static_cast<double>(surf))});
    YYTK::CallBuiltin("draw_clear_alpha", {RValue::FromDouble(0.0), RValue::FromDouble(0.0)});

    // Corners from vanilla s_battlebossramka (80x58)
    DrawPart(0,  0,  25, 20, 0,       0);
    DrawPart(55, 0,  25, 20, fw - 25, 0);
    DrawPart(0,  37, 25, 21, 0,       fh - 21);
    DrawPart(55, 37, 25, 21, fw - 25, fh - 21);

    // Top and bottom center flourishes
    if (fw >= 80) {
        DrawPart(25, 0,  30, 6, (fw - 30) / 2, 0);
        DrawPart(25, 52, 30, 6, (fw - 30) / 2, fh - 6);
    } else if (fw > 56) {
        int cw = std::min(30, fw - 50);
        DrawPart(25 + (30 - cw) / 2, 0,  cw, 6, (fw - cw) / 2, 0);
        DrawPart(25 + (30 - cw) / 2, 52, cw, 6, (fw - cw) / 2, fh - 6);
    }

    // Left and right middle ornaments
    DrawPart(0,  23, 5, 12, 0,      (fh - 12) / 2);
    DrawPart(75, 22, 5, 15, fw - 5, (fh - 15) / 2);

    YYTK::CallBuiltin("surface_reset_target", {});
    int spr = YYTK::CallBuiltin("sprite_create_from_surface", {
        RValue::FromDouble(static_cast<double>(surf)),
        RValue::FromDouble(0.0),
        RValue::FromDouble(0.0),
        RValue::FromDouble(static_cast<double>(fw)),
        RValue::FromDouble(static_cast<double>(fh)),
        RValue::FromBool(false),
        RValue::FromBool(false),
        RValue::FromDouble(0.0),
        RValue::FromDouble(0.0)
    }).AsInt(-1);
    YYTK::CallBuiltin("surface_free", {RValue::FromDouble(static_cast<double>(surf))});

    if (spr >= 0) {
        def.encycloFrameSpr = spr;
        def.encycloFrameW = fw;
        def.encycloFrameH = fh;
        YYTK::Log(CLR_GREEN, "[Encyclo] Synthesized %dx%d Bestiary frame spr=%d for '%s'.",
                  fw, fh, spr, def.name.c_str());
    }
    return spr;
}

double ResolveCustomImpenetrableMultForInst(CInstance* self) {
    if (g_ActiveCustomImpenetrableMult > 0.0) {
        return g_ActiveCustomImpenetrableMult;
    }
    int eid = -1;
    if (self) {
        int obj = YYTK::GetInstVar(self, "object_index").AsInt(-1);
        if (obj == OBJ_O_FIGHT_ENEMY || obj == OBJ_O_FIGHT_RANGE_ENEMY || obj == OBJ_O_CAMP_ENCYCLO_ENEMYSPRITE) {
            eid = YYTK::GetInstVar(self, "enemy").AsInt(-1);
        } else if (obj == OBJ_O_FIGHT_BUFFS) {
            double targ = YYTK::GetInstVar(self, "targ").AsDouble(-1.0);
            if (targ > 0.0 && YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(targ)}).AsDouble() > 0.5) {
                eid = YYTK::GetInstVar(targ, "enemy").AsInt(-1);
            }
        } else if (obj == OBJ_O_CAMP_ENCYCLO) {
            if (YYTK::GetInstVar(self, "type").AsInt(-1) == 1) {
                eid = YYTK::GetInstVar(self, "select").AsInt(-1);
            }
        }
    }
    if (eid < FIRST_CUSTOM_ENEMY_ID &&
        YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_CAMP_ENCYCLO))}).AsInt(0) > 0) {
        double encId = YYTK::CallBuiltin("instance_find", {
            RValue::FromDouble(static_cast<double>(OBJ_O_CAMP_ENCYCLO)), RValue::FromDouble(0.0)
        }).AsDouble(-1.0);
        if (encId > 0.0 && YYTK::GetInstVar(encId, "type").AsInt(-1) == 1) {
            eid = YYTK::GetInstVar(encId, "select").AsInt(-1);
        }
    }
    if (const CustomEnemyDef* def = FindCustomEnemy(eid)) {
        if (def->customImpenetrableMult > 0.0) {
            return def->customImpenetrableMult;
        }
    }
    return -1.0;
}

RValue* __cdecl HookSkillText(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    int sid = (argc >= 1 && args && args[0]) ? args[0]->AsInt(-1) : -1;
    if (sid >= 1000) {
        for (const auto& def : g_CustomEnemies) {
            if (def.customSkillId == sid && !def.customSkillText.empty()) {
                std::string out = NormalizeGmlText(def.customSkillText);
                for (char& c : out) {
                    if (c == '#') c = '\n';
                }
                if (result) *result = YYTK::MakeString(out.c_str());
                return result;
            }
        }
    }
    double prevMult = g_ActiveCustomImpenetrableMult;
    if (sid == 66) {
        double customMult = ResolveCustomImpenetrableMultForInst(self);
        if (customMult > 0.0) {
            g_ActiveCustomImpenetrableMult = customMult;
        }
    }
    RValue* ret = OrigSkillText(self, other, result, argc, args);
    g_ActiveCustomImpenetrableMult = prevMult;
    return ret;
}

RValue* __cdecl HookEnemyStats(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    int eid = self ? YYTK::GetInstVar(self, "enemy").AsInt(-1) : -1;
    RValue* ret = nullptr;
    if (const CustomEnemyDef* def = FindCustomEnemy(eid)) {
        EnsureEnemyStatListsCoverCustomEnemies();
        ApplyCustomEnemyStats(self, *def);
        if (result) *result = RValue::FromDouble(0.0);
        ret = result;
    } else {
        ret = OrigEnemyStats(self, other, result, argc, args);
        if (self && (eid == 7 || eid == 22) && g_ActiveCoinFlipBattle.active && !g_ActiveCoinFlipBattle.isHeads) {
            double curLvl  = YYTK::GetInstVar(self, "lvl").AsDouble(0.0);
            double curHp   = YYTK::GetInstVar(self, "hp").AsDouble(0.0);
            double curMax  = YYTK::GetInstVar(self, "hpmax").AsDouble(0.0);
            double curDisp = YYTK::GetInstVar(self, "hp_disp").AsDouble(0.0);
            double curOrig = YYTK::GetInstVar(self, "orig").AsDouble(0.0);
            double roadScale = 1.0;
            double fwId = static_cast<double>(g_ActiveCoinFlipBattle.fightWinId);
            if (fwId > 0.0 && YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(fwId)}).AsDouble() > 0.5) {
                double ttId = YYTK::GetInstVar(fwId, "target_tile").AsDouble(-1.0);
                if (ttId > 0.0 && YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(ttId)}).AsDouble() > 0.5) {
                    roadScale = YYTK::GetInstVar(ttId, "road_scale").AsDouble(1.0);
                }
            }
            YYTK::Log(CLR_AQUA, "[CoinFlip] Tails summon stats pre-fix: eid=%d lvl=%.0f hp=%.2f hpmax=%.2f hp_disp=%.2f orig=%.0f road_scale=%.2f",
                      eid, curLvl, curHp, curMax, curDisp, curOrig, roadScale);
            if (curMax > 0.0 && (curHp < curMax - 0.01 || curDisp < curMax - 0.01)) {
                YYTK::SetInstVar(self, "hp", RValue::FromDouble(curMax));
                YYTK::SetInstVar(self, "hp_disp", RValue::FromDouble(curMax));
                YYTK::Log(CLR_AQUA, "[CoinFlip] Restored Tails eid=%d hp/hp_disp to hpmax=%.2f (was hp=%.2f hp_disp=%.2f).",
                          eid, curMax, curHp, curDisp);
            }
        }
    }
    if (self) {
        ApplyBattleEnemyAuras(self);
    }
    return ret;
}

} // namespace CustomCardMod
