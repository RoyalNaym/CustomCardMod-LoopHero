#include "mod_state.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace CustomCardMod {

static CInstance* g_FlippedDoubleShiftInst = nullptr;
static double g_SavedDoubleShift = 0.0;
static std::unordered_map<int, double> g_PairedCardBaseDepth;

void __cdecl HookYYErrorShowDialog(const char* msg, int bFatal, int a3) {
    YYTK::Log(CLR_RED, "GML YYError_ShowDialog (fatal=%d, a3=%d): %s", bFatal, a3, msg ? msg : "<null>");
    ++g_AutoTestYYErrorCount;
    if (OrigYYErrorShowDialog) {
        OrigYYErrorShowDialog(msg, bFatal, a3);
    }
}

// ---------------------------------------------------------------------------
// Detoured GML scripts
// ---------------------------------------------------------------------------
RValue* __cdecl HookTextsAll(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 2 && args && args[0] && args[1]) {
        const char* section = args[0]->AsCStr();
        const CustomCardDef* def = FindCustomCard(args[1]->AsInt(-9999));
        if (section && def) {
            if (strcmp(section, "card") == 0) {
                RValue nameVal = YYTK::MakeString(def->name.c_str());
                YYTK::SetInstVar(self, "name", nameVal);
                if (result) *result = nameVal;
                return result;
            }
            if (strcmp(section, "cardroad") == 0) {
                RValue textArr = BuildCardTextArray(*def);
                YYTK::SetInstVar(self, "text", textArr);
                if (result) *result = textArr;
                return result;
            }
        }
    }
    return OrigTextsAll(self, other, result, argc, args);
}

RValue* __cdecl HookCardName(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    int cid = self ? YYTK::GetInstVar(self, "card_index").AsInt(-1) : -1;
    if (const CustomCardDef* def = FindCustomCard(cid)) {
        ApplyCardFieldsToInstance(self, *def);
        if (def->isTransformedOnly) {
            double nonEx = self ? YYTK::GetInstVar(self, "cards_nonexistent").AsDouble(-1.0) : -1.0;
            DsListEnsureContains(nonEx, cid);
        }
        if (result) *result = RValue::FromDouble(0.0);
        return result;
    }
    if (IsPaddingCardId(cid)) {
        // Skip empty padding frame cleanly so vanilla never spawns a placeholder card
        double nonEx = self ? YYTK::GetInstVar(self, "cards_nonexistent").AsDouble(-1.0) : -1.0;
        DsListEnsureContains(nonEx, cid);
        if (result) *result = RValue::FromDouble(0.0);
        return result;
    }
    return OrigCardName(self, other, result, argc, args);
}

RValue* __cdecl HookGoodTile(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    bool swappedGlobal = false;
    int origGlobalId = -1;
    bool swappedArg = false;
    double origArgVal = 0.0;

    int handCid = YYTK::GetGlobalVar("card_in_hand").AsInt(-1);
    if (const CustomCardDef* def = FindCustomCard(handCid)) {
        origGlobalId = handCid;
        YYTK::SetGlobalVar("card_in_hand", RValue::FromDouble(static_cast<double>(def->swapPlaceId)));
        swappedGlobal = true;
    }
    if (argc >= 1 && args && args[0]) {
        int argCid = args[0]->AsInt(-1);
        if (const CustomCardDef* def = FindCustomCard(argCid)) {
            origArgVal = args[0]->AsDouble();
            *args[0] = RValue::FromDouble(static_cast<double>(def->swapPlaceId));
            swappedArg = true;
        }
    }

    RValue* ret = OrigGoodTile(self, other, result, argc, args);

    if (swappedArg) {
        *args[0] = RValue::FromDouble(origArgVal);
    }
    if (swappedGlobal) {
        YYTK::SetGlobalVar("card_in_hand", RValue::FromDouble(static_cast<double>(origGlobalId)));
    }
    return ret;
}

const CustomCardDef* ResolveCustomCardWithSwap(int cid) {
    if (const CustomCardDef* def = FindCustomCard(cid)) {
        return def;
    }
    if (g_SwappedMouseCard && g_SwappedDef && cid == g_SwappedDef->swapPlaceId) {
        return g_SwappedDef;
    }
    if (g_SwappedHandCard && cid == g_SwappedHandTmpId) {
        return FindCustomCard(g_SwappedHandOrigId);
    }
    return nullptr;
}

RValue* __cdecl HookGetTileNormal(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 1 && args && args[0]) {
        const CustomCardDef* def = ResolveCustomCardWithSwap(args[0]->AsInt(-1));
        if (def) {
            int spr = IsRoadContext(self, *def) ? def->roadNormalSpr : SPR_S_LANDS;
            if (result) *result = RValue::FromDouble(static_cast<double>(spr));
            return result;
        }
    }
    return OrigGetTileNormal(self, other, result, argc, args);
}

RValue* __cdecl HookGetTileChebe(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 1 && args && args[0]) {
        const CustomCardDef* def = ResolveCustomCardWithSwap(args[0]->AsInt(-1));
        if (def) {
            int spr = (IsRoadContext(self, *def) && def->roadBuildSpr >= 0) ? def->roadBuildSpr : SPR_S_LANDS_BUILD;
            if (result) *result = RValue::FromDouble(static_cast<double>(spr));
            return result;
        }
    }
    return OrigGetTileChebe(self, other, result, argc, args);
}

RValue* __cdecl HookGetTileGlow(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 1 && args && args[0]) {
        const CustomCardDef* def = ResolveCustomCardWithSwap(args[0]->AsInt(-1));
        if (def) {
            int spr = (IsRoadContext(self, *def) && def->roadGlowSpr >= 0) ? def->roadGlowSpr : SPR_S_LANDS_GLOW;
            if (result) *result = RValue::FromDouble(static_cast<double>(spr));
            return result;
        }
    }
    return OrigGetTileGlow(self, other, result, argc, args);
}

RValue* __cdecl HookTileAppear(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    const CustomCardDef* pendingDef = g_SwappedMouseCard ? g_SwappedDef
                                  : (g_SwappedHandCard ? FindCustomCard(g_SwappedHandOrigId) : nullptr);
    if (self && pendingDef) {
        double selfTid = static_cast<double>(::GetInstanceId(self));
        int ridx = YYTK::GetInstVar(self, "road_index").AsInt(-1);
        int trns = YYTK::GetInstVar(self, "transform").AsInt(-1);
        if (ridx == pendingDef->swapPlaceId || trns == pendingDef->swapPlaceId) {
            ApplyCustomTileVars(selfTid, *pendingDef);
        }
    }

    RValue* ret = OrigTileAppear(self, other, result, argc, args);
    if (self) {
        int ridx = YYTK::GetInstVar(self, "road_index").AsInt(-1);
        if (const CustomCardDef* def = FindCustomCard(ridx)) {
            ApplyCustomTileVars(static_cast<double>(::GetInstanceId(self)), *def);
        }
    }
    return ret;
}

CustomBoardStatTotals ComputeCustomBoardStatTotals() {
    CustomBoardStatTotals tot{};
    std::vector<BoardTile> tiles = CollectBoardTiles(true, true);

    std::unordered_map<long long, int> ridxMap;
    ridxMap.reserve(tiles.size() * 2 + 1);
    for (const auto& t : tiles) {
        ridxMap[TileGridKey(t.gx, t.gy)] = t.ridx;
    }

    // Data-driven passive / global stat modifiers contributed per placed tile.
    for (const auto& t : tiles) {
        const CustomCardDef* def = FindCustomCard(t.ridx);
        if (!def) continue;

        if (def->HasMegaSprites()) {
            g_MegaTileCardId[static_cast<int>(t.tid)] = def->id;
            // Count bonus once per 3x3 Mega Feature via its center tile (state == 4).
            if (t.state != 4) continue;
        }

        double mult = 1.0;
        if (def->effRiverDoubling) {
            int rivers = 0;
            const int dirs[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
            for (const auto& d : dirs) {
                auto it = ridxMap.find(TileGridKey(t.gx + d[0], t.gy + d[1]));
                if (it != ridxMap.end() && it->second == RIVER_CARD_ID) ++rivers;
            }
            mult = static_cast<double>(1 << (rivers > 4 ? 4 : rivers));
        }

        tot.maxHp           += def->effMaxHp           * mult;
        tot.maxHpPercent    += def->effMaxHpPercent    * mult;
        tot.pureDamage      += def->effPureDamage      * mult;
        tot.dailyHeal       += def->effDailyHeal       * mult;
        tot.enemySlow       += def->effEnemySlow       * mult;
        tot.xpBonus         += def->effXpBonus         * mult;
        tot.attack          += def->effAttack          * mult;
        tot.magicDamage     += def->effMagicDamage     * mult;
        tot.damageToAll     += def->effDamageToAll     * mult;
        tot.defense         += def->effDefense         * mult;
        tot.magicHp         += def->effMagicHp         * mult;
        tot.retaliation     += def->effRetaliation     * mult;
        tot.regen           += def->effRegen           * mult;
        tot.vampirism       += def->effVampirism       * mult;
        tot.evasion         += def->effEvasion         * mult;
        tot.counter         += def->effCounter         * mult;
        tot.attackSpeed     += def->effAttackSpeed     * mult;
        tot.critChance      += def->effCritChance      * mult;
        tot.critDamage      += def->effCritDamage      * mult;
        tot.maxSkeletons    += def->effMaxSkeletons    * mult;
        tot.skeletonLevel   += def->effSkeletonLevel   * mult;
        tot.skeletonQuality += def->effSkeletonQuality * mult;
        tot.lootLevel       += def->effLootLevel       * mult;
    }
    return tot;
}

static void AddGlobalStat(const char* name, double delta) {
    if (fabs(delta) <= 1e-9) return;
    double cur = YYTK::GetGlobalVar(name).AsDouble(0.0);
    YYTK::SetGlobalVar(name, RValue::FromDouble(cur + delta));
}

RValue* __cdecl HookItemRecount(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    RValue* ret = OrigItemRecount(self, other, result, argc, args);

    if (g_SuppressCustomItemStats) {
        return ret;
    }
    if (YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0) <= 0) {
        return ret;
    }

    CustomBoardStatTotals tot = ComputeCustomBoardStatTotals();
    AddGlobalStat("ITM_ATT",       tot.attack);
    AddGlobalStat("ITM_DMG",       tot.magicDamage);
    AddGlobalStat("ITEM_DMGALL",   tot.damageToAll);
    AddGlobalStat("ITM_DEF",       tot.defense);
    AddGlobalStat("ITM_HPmag",     tot.magicHp);
    AddGlobalStat("ITM_RETURNDMG", tot.retaliation);
    AddGlobalStat("ITEM_REGEN",    tot.regen);
    AddGlobalStat("ITM_VAMP",      tot.vampirism);
    AddGlobalStat("ITEM_EVADE",    tot.evasion);
    AddGlobalStat("ITEM_COUNTER",  tot.counter);
    AddGlobalStat("ITM_CRITCHAN",  tot.critChance);
    AddGlobalStat("ITM_CRITPERC",  tot.critDamage);
    AddGlobalStat("ITM_SKELMAX",   tot.maxSkeletons);
    AddGlobalStat("ITM_SKELPOWER", tot.skeletonLevel);
    AddGlobalStat("ITM_SKELPROF",  tot.skeletonQuality);
    AddGlobalStat("ITM_LVLPLUS",   tot.lootLevel);
    return ret;
}

RValue* __cdecl HookMountlightCheck(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    RValue* ret = OrigMountlightCheck(self, other, result, argc, args);

    if (YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0) <= 0) {
        return ret;
    }

    CustomBoardStatTotals tot = ComputeCustomBoardStatTotals();

    // OrigMountlightCheck resets ATTmagbonus, meadow_heal, XPbonus, ATTSPDbonus to 0.0,
    // HPbonus to 1.0, and ATTSPDfoe_oasis to 1.0; flat Max HP is added via global.supl_38_bonusHP.
    AddGlobalStat("ATTmagbonus", tot.pureDamage);
    AddGlobalStat("meadow_heal", tot.dailyHeal);
    AddGlobalStat("XPbonus",     tot.xpBonus);
    AddGlobalStat("ATTSPDbonus", tot.attackSpeed);

    if (fabs(tot.maxHpPercent) > 1e-9) {
        double curBonus = YYTK::GetGlobalVar("HPbonus").AsDouble(1.0);
        double newBonus = curBonus + tot.maxHpPercent;
        if (newBonus < 0.1) newBonus = 0.1;
        YYTK::SetGlobalVar("HPbonus", RValue::FromDouble(newBonus));
    }

    if (fabs(tot.enemySlow) > 1e-9) {
        double curSpd = YYTK::GetGlobalVar("ATTSPDfoe_oasis").AsDouble(1.0);
        double newSpd = curSpd - tot.enemySlow;
        if (newSpd < 0.25) newSpd = 0.25;
        YYTK::SetGlobalVar("ATTSPDfoe_oasis", RValue::FromDouble(newSpd));
    }

    if (OrigItemRecount && !g_InItemRecount) {
        CInstance* target = self ? self : YYTK::GlobalInst();
        if (target) {
            g_InItemRecount = true;
            RValue dummy;
            HookItemRecount(target, target, &dummy, 0, nullptr);
            g_InItemRecount = false;
        }
    }

    double dHp = tot.maxHp - g_AppliedFlatHpBonus;
    if (fabs(dHp) > 1e-6) {
        double newSupl = YYTK::GetGlobalVar("supl_38_bonusHP").AsDouble(0.0) + dHp;
        YYTK::SetGlobalVar("supl_38_bonusHP", RValue::FromDouble(newSupl));
        g_AppliedFlatHpBonus = tot.maxHp;
    }
    if (OrigHPmax) {
        CInstance* target = self ? self : YYTK::GlobalInst();
        if (target) {
            RValue dummy;
            OrigHPmax(target, target, &dummy, 0, nullptr);
        }
    }
    if (fabs(dHp) > 1e-6) {
        double curSupl = YYTK::GetGlobalVar("supl_38_bonusHP").AsDouble(0.0);
        double curMax  = YYTK::GetGlobalVar("HPmax").AsDouble(0.0);
        YYTK::Log(CLR_AQUA, "Custom flat HP bonus: total=+%.0f (supl_38_bonusHP=%.0f, HPmax=%.0f).",
                  g_AppliedFlatHpBonus, curSupl, curMax);
    }
    return ret;
}

RValue* __cdecl HookCardDeckShuffle(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    SyncAllCustomCardsInGlobalDeck();
    EnsureStatBuildCardListCoversCustomCards();

    double cardList = YYTK::GetGlobalVar("_card_list").AsDouble(-1.0);
    bool listExists = DsListExists(cardList);
    bool wasEmpty = listExists && (YYTK::CallBuiltin("ds_list_empty", {RValue::FromDouble(cardList)}).AsDouble() > 0.5);
    if (!g_LoggedFirstShuffle) {
        double deckList = YYTK::GetGlobalVar("card_deck").AsDouble(-1.0);
        YYTK::Log(CLR_AQUA, "HookCardDeckShuffle active: _card_list=%.0f (exists=%d, empty=%d), card_deck=%.0f",
                  cardList, listExists ? 1 : 0, wasEmpty ? 1 : 0, deckList);
        g_LoggedFirstShuffle = true;
    }

    RValue* ret = OrigCardDeckShuffle(self, other, result, argc, args);

    cardList = YYTK::GetGlobalVar("_card_list").AsDouble(-1.0);
    if (DsListExists(cardList) && (wasEmpty || !g_SeededCurrentCardBag)) {
        double deckList = YYTK::GetGlobalVar("card_deck").AsDouble(-1.0);
        int deckSz = DsListExists(deckList) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckList)}).AsInt(0) : 0;
        bool addedAny = false;

        for (const auto& def : g_CustomCards) {
            if (def.isTransformedOnly || def.deckWeight <= 0) continue;
            bool inDeck = def.inDeck;
            if (deckSz > def.id) {
                inDeck = YYTK::CallBuiltin("ds_list_find_value", {
                    RValue::FromDouble(deckList),
                    RValue::FromDouble(static_cast<double>(def.id))
                }).AsDouble(0.0) >= 0.5;
            }
            if (!inDeck) continue;
            if (DsListFindCard(cardList, def.id) >= 0) continue;

            for (int i = 0; i < def.deckWeight; ++i) {
                YYTK::CallBuiltin("ds_list_add", {
                    RValue::FromDouble(cardList),
                    RValue::FromDouble(static_cast<double>(def.id))
                });
            }
            addedAny = true;
            int bagSz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(cardList)}).AsInt(0);
            YYTK::Log(CLR_AQUA, "Added %d %s copies to _card_list (bag size=%d).", def.deckWeight, def.name.c_str(), bagSz);
        }
        if (addedAny) {
            YYTK::CallBuiltin("ds_list_shuffle", {RValue::FromDouble(cardList)});
        }
        g_SeededCurrentCardBag = true;
    }
    return ret;
}

RValue* __cdecl HookCalcDeck(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    EnsureCampListCoversCustomCards();
    EnsureStatBuildCardListCoversCustomCards();
    SyncAllCustomCardsInGlobalDeck();

    if (self) {
        double dupPre = YYTK::GetInstVar(self, "cards_dup").AsDouble(-1.0);
        if (DsListExists(dupPre)) {
            for (const auto& def : g_CustomCards) {
                if (def.isPairedSecondary) {
                    DsListEnsureContains(dupPre, def.id);
                }
            }
        }
    }

    RValue* ret = OrigCalcDeck(self, other, result, argc, args);

    if (self) {
        double nonEx = YYTK::GetInstVar(self, "cards_nonexistent").AsDouble(-1.0);
        if (DsListExists(nonEx)) {
            for (int pid = g_OrigCardFaceCount; pid <= g_CustomCardMaxId; ++pid) {
                if (IsPaddingCardId(pid)) {
                    DsListEnsureContains(nonEx, pid);
                }
            }
            for (const auto& def : g_CustomCards) {
                if (def.isTransformedOnly) {
                    DsListEnsureContains(nonEx, def.id);
                }
            }
        }
        double dupPost = YYTK::GetInstVar(self, "cards_dup").AsDouble(-1.0);
        RValue arrMax  = YYTK::GetInstVar(self, "type_card_max");
        RValue arrTake = YYTK::GetInstVar(self, "type_card_take");
        bool hasMax  = ((arrMax.Kind  & 0x0FFFFFF) == VALUE_ARRAY);
        bool hasTake = ((arrTake.Kind & 0x0FFFFFF) == VALUE_ARRAY);
        double deckList = YYTK::GetGlobalVar("card_deck").AsDouble(-1.0);
        int deckSz = DsListExists(deckList) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckList)}).AsInt(0) : 0;

        for (const auto& def : g_CustomCards) {
            if (!def.isPairedSecondary) continue;
            bool origSkipped = DsListExists(dupPost) && (DsListFindCard(dupPost, def.id) >= 0);
            if (DsListExists(dupPost)) {
                DsListEnsureContains(dupPost, def.id);
            }
            if (!origSkipped) {
                if (hasMax && def.cardType >= 0) {
                    int curMax = YYTK::CallBuiltin("array_get", {arrMax, RValue::FromDouble(static_cast<double>(def.cardType))}).AsInt(0);
                    if (curMax > 0) {
                        YYTK::CallBuiltin("array_set", {
                            arrMax,
                            RValue::FromDouble(static_cast<double>(def.cardType)),
                            RValue::FromDouble(static_cast<double>(curMax - 1))
                        });
                    }
                }
                if (def.id < deckSz) {
                    double inDeckVal = YYTK::CallBuiltin("ds_list_find_value", {
                        RValue::FromDouble(deckList),
                        RValue::FromDouble(static_cast<double>(def.id))
                    }).AsDouble(0.0);
                    if (inDeckVal >= 0.5) {
                        if (hasTake && def.cardType >= 0) {
                            int curTake = YYTK::CallBuiltin("array_get", {arrTake, RValue::FromDouble(static_cast<double>(def.cardType))}).AsInt(0);
                            if (curTake > 0) {
                                YYTK::CallBuiltin("array_set", {
                                    arrTake,
                                    RValue::FromDouble(static_cast<double>(def.cardType)),
                                    RValue::FromDouble(static_cast<double>(curTake - 1))
                                });
                            }
                        }
                        if (def.cardType >= 0 && def.cardType != CARD_TYPE_GOLDEN) {
                            int curSum = YYTK::GetInstVar(self, "deck_sum").AsInt(0);
                            if (curSum > 0) {
                                YYTK::SetInstVar(self, "deck_sum", RValue::FromDouble(static_cast<double>(curSum - 1)));
                            }
                        }
                    }
                }
            }
        }
        if (hasTake) {
            RValue arrMin = YYTK::GetInstVar(self, "type_card_min");
            int curSum    = YYTK::GetInstVar(self, "deck_sum").AsInt(0);
            int cardMax   = YYTK::GetInstVar(self, "card_max").AsInt(15);
            bool valid    = (curSum <= cardMax);
            if ((arrMin.Kind & 0x0FFFFFF) == VALUE_ARRAY) {
                for (int t = 0; t < 4; ++t) {
                    int takeVal = YYTK::CallBuiltin("array_get", {arrTake, RValue::FromDouble(static_cast<double>(t))}).AsInt(0);
                    int minVal  = YYTK::CallBuiltin("array_get", {arrMin,  RValue::FromDouble(static_cast<double>(t))}).AsInt(0);
                    if (takeVal < minVal) valid = false;
                }
            }
            YYTK::SetInstVar(self, "deck_valid", RValue::FromDouble(valid ? 1.0 : 0.0));
        }
    }
    return ret;
}

RValue* __cdecl HookSaveGame(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    RestoreStatBuildCardListOriginalSize();
    RestoreEnemyStatListsOriginalSize();
    RestoreCardDeckOriginalSize();
    RestoreCampListOriginalSize();
    std::vector<double> strippedOpened;
    StripCustomIdsFromCardsOpened(&strippedOpened);

    bool heroAlive = (YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0) > 0);
    CInstance* target = self ? self : YYTK::GlobalInst();
    if (heroAlive && OrigItemRecount && target) {
        // Strip custom item-stat bonuses so save files stay strictly vanilla
        g_SuppressCustomItemStats = true;
        RValue dummy;
        OrigItemRecount(target, target, &dummy, 0, nullptr);
    }

    RValue* ret = nullptr;
    if (g_AutoTestBlockDiskWrites) {
        if (result) *result = RValue::FromDouble(0.0);
        ret = result;
    } else {
        SaveConfig();
        if (heroAlive) {
            SaveWandererStateToDisk();
        }
        ret = OrigSaveGame(self, other, result, argc, args);
    }

    if (heroAlive && OrigItemRecount && target) {
        g_SuppressCustomItemStats = false;
        RValue dummy;
        g_InItemRecount = true;
        HookItemRecount(target, target, &dummy, 0, nullptr);
        g_InItemRecount = false;
        if (OrigHPmax) {
            OrigHPmax(target, target, &dummy, 0, nullptr);
        }
    }

    RestoreIdsToCardsOpened(strippedOpened);
    EnsureCampListCoversCustomCards();
    EnsureStatBuildCardListCoversCustomCards();
    EnsureEnemyStatListsCoverCustomEnemies();
    SyncAllCustomCardsInGlobalDeck();
    return ret;
}

RValue* __cdecl HookSndCrd(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 1 && args && args[0]) {
        int cid = args[0]->AsInt(-1);
        const CustomCardDef* def = FindCustomCard(cid);
        if (!def && g_SwappedMouseCard && g_SwappedDef && cid == g_SwappedDef->swapPlaceId) {
            def = g_SwappedDef;
        }
        if (def) {
            *args[0] = RValue::FromDouble(static_cast<double>(def->soundCardId));
            RValue* ret = OrigSndCrd(self, other, result, argc, args);
            *args[0] = RValue::FromDouble(static_cast<double>(cid));
            return ret;
        }
    }
    return OrigSndCrd(self, other, result, argc, args);
}

// ---------------------------------------------------------------------------
// CallbackCore Pre / Post Event Hooks
// ---------------------------------------------------------------------------
int CodePrePatch(void* rawEvent, void* rawCCAttr) {
    auto* ccAttr = static_cast<CallbackCoreAttributes*>(rawCCAttr);
    CCode* codeObj = GetEventCodeObj(rawEvent);
    const char* name = GetCodeName(codeObj);
    if (!name) return YYTK_OK;

    if (!g_MainInitAttempted) {
        bool isInitTrigger =
            (strcmp(name, "gml_Object_o_menu_Step_0") == 0 ||
             strcmp(name, "gml_Object_o_intro_controller_Step_0") == 0 ||
             strcmp(name, "gml_Object_o_camp_controller_Step_0") == 0 ||
             strcmp(name, "gml_Object_o_controller_Step_0") == 0);
        if (isInitTrigger) {
            static DWORD s_FirstInitTickMs = 0;
            static int   s_DeferredFrames  = 0;
            DWORD now = GetTickCount();
            if (s_FirstInitTickMs == 0) {
                s_FirstInitTickMs = now;
            }
            bool isUrgentRoom =
                (strcmp(name, "gml_Object_o_camp_controller_Step_0") == 0 ||
                 strcmp(name, "gml_Object_o_controller_Step_0") == 0);
            bool yytkReady = IsYYToolkitInitComplete();
            bool timedOut  = (static_cast<DWORD>(now - s_FirstInitTickMs) >= 2500u);
            if (yytkReady || timedOut || isUrgentRoom) {
                YYTK::Log(CLR_AQUA,
                          "Proceeding with InitOnMainThread after %d deferred tick(s) (%s).",
                          s_DeferredFrames,
                          yytkReady ? "YYToolkit WndProc ready" : (isUrgentRoom ? "urgent room" : "timeout fallback"));
                InitOnMainThread(name);
            } else {
                ++s_DeferredFrames;
                return YYTK_OK;
            }
        }
        if (!g_MainInitAttempted) {
            return YYTK_OK;
        }
    }

    CInstance* selfInst = GetEventSelfInst(rawEvent);

    if (strcmp(name, "gml_Object_o_camp_deck_menu_Other_10") == 0) {
        EnsureCampListCoversCustomCards();
        SyncAllCustomCardsInGlobalDeck();
        EnsureCustomCardsInCardsOpened();
    } else if (strcmp(name, "gml_Object_o_deck_card_Draw_0") == 0) {
        if (g_DeckMenuActive && g_DeckLayoutReady && selfInst) {
            double cardDouble = YYTK::GetInstVar(selfInst, "card_double").AsDouble(0.0);
            double dblShift   = YYTK::GetInstVar(selfInst, "double_shift").AsDouble(0.0);
            double cx         = YYTK::GetInstVar(selfInst, "x").AsDouble(0.0);
            // Flip paired hover slide to the left when the card sits against the right edge of the scroll viewport
            if (cardDouble >= 0.5 && dblShift > 0.01 && (cx + 41.0 + 32.0 > DECK_VP_X2)) {
                g_FlippedDoubleShiftInst = selfInst;
                g_SavedDoubleShift = dblShift;
                YYTK::SetInstVar(selfInst, "double_shift", RValue::FromDouble(-dblShift));
            }
        }
        if (g_DeckMenuActive && g_DeckLayoutReady && EnsureDeckScrollSurface()) {
            YYTK::CallBuiltin("surface_set_target", {RValue::FromDouble(static_cast<double>(g_DeckScrollSurf))});
            g_DeckCardTargetPushed = true;
        }
    } else if (strcmp(name, "gml_Object_o_deck_card_Mouse_4") == 0) {
        if (g_DeckMenuActive && g_DeckLayoutReady) {
            double mx = YYTK::CallBuiltin("device_mouse_x", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
            double my = YYTK::CallBuiltin("device_mouse_y", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
            bool inBadge = PointInRect(mx, my, DECK_BADGE_X, DECK_BADGE_Y + 8.0, DECK_BADGE_X + DECK_BADGE_W, DECK_BADGE_Y + DECK_BADGE_H) ||
                           PointInRect(mx, my, DECK_BADGE_X + 24.0, DECK_BADGE_Y, DECK_BADGE_X + 51.0, DECK_BADGE_Y + DECK_BADGE_H);
            if (g_DeckVScrollDragging || inBadge || !PointInRect(mx, my, DECK_VP_X1, DECK_VP_Y1, DeckViewportRight(), DECK_VP_Y2)) {
                if (ccAttr) ccAttr->call = CC_CALL_CANCELLED;
                return YYTK_OK;
            }
        }
    } else if (strcmp(name, "gml_Object_o_card_place_Alarm_0") == 0) {
        int handCid = YYTK::GetGlobalVar("card_in_hand").AsInt(-1);
        if (const CustomCardDef* def = FindCustomCard(handCid)) {
            g_SwappedHandOrigId = def->id;
            g_SwappedHandTmpId  = def->swapPlaceId;
            YYTK::SetGlobalVar("card_in_hand", RValue::FromDouble(static_cast<double>(def->swapPlaceId)));
            g_SwappedHandCard = true;
        }
    } else if (strcmp(name, "gml_Object_o_tile_remember_Step_0") == 0) {
        EnsureStatBuildCardListCoversCustomCards();
    } else if (strcmp(name, "gml_Object_o_tile_remember_Draw_0") == 0 && selfInst) {
        int selfIdInt = ::GetInstanceId(selfInst);
        if (g_CheckedTileRemembers.find(selfIdInt) == g_CheckedTileRemembers.end()) {
            double selfId = static_cast<double>(selfIdInt);
            double parentId = YYTK::GetInstVar(selfInst, "parent_id").AsDouble(-1.0);
            int resolvedCid = -1;
            if (parentId > 0.0 &&
                YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(parentId)}).AsDouble() > 0.5) {
                resolvedCid = YYTK::GetInstVar(parentId, "road_index").AsInt(-1);
            }
            if (!FindCustomCard(resolvedCid)) {
                resolvedCid = YYTK::GetInstVar(selfInst, "parent_roadin").AsInt(-1);
            }
            if (!FindCustomCard(resolvedCid)) {
                double rx = YYTK::GetInstVar(selfInst, "x").AsDouble(-9999.0);
                double ry = YYTK::GetInstVar(selfInst, "y").AsDouble(-9999.0);
                for (int objId : {OBJ_O_NOT_ROAD, OBJ_O_ROAD}) {
                    int cnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(objId))}).AsInt(0);
                    for (int i = 0; i < cnt; ++i) {
                        double tid = YYTK::CallBuiltin("instance_find", {
                            RValue::FromDouble(static_cast<double>(objId)),
                            RValue::FromDouble(static_cast<double>(i))
                        }).AsDouble(-1.0);
                        if (tid <= 0.0) continue;
                        double tx = YYTK::GetInstVar(tid, "x").AsDouble(0.0);
                        double ty = YYTK::GetInstVar(tid, "y").AsDouble(0.0);
                        if (fabs(tx - rx) < 2.0 && fabs(ty - ry) < 2.0) {
                            int tridx = YYTK::GetInstVar(tid, "road_index").AsInt(-1);
                            if (FindCustomCard(tridx)) {
                                resolvedCid = tridx;
                                break;
                            }
                        }
                    }
                    if (FindCustomCard(resolvedCid)) break;
                }
            }
            if (const CustomCardDef* def = FindCustomCard(resolvedCid)) {
                FixTileRememberInstance(selfId, *def);
                int imgAfter = YYTK::GetInstVar(selfId, "img").AsInt(-1);
                YYTK::Log(CLR_AQUA, "Fixed o_tile_remember id=%d for %s in Draw_0 (img=%d).",
                          selfIdInt, def->name.c_str(), imgAfter);
            }
            g_CheckedTileRemembers.insert(selfIdInt);
        }
    } else if (strcmp(name, "gml_Object_o_card_Mouse_56") == 0 && selfInst) {
        EnsureStatBuildCardListCoversCustomCards();
        int cid = YYTK::GetInstVar(selfInst, "card_index").AsInt(-1);
        if (const CustomCardDef* def = FindCustomCard(cid)) {
            g_PreSwapTiles.clear();
            int nTiles = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(def->placeObjId))}).AsInt(0);
            for (int i = 0; i < nTiles; ++i) {
                double tid = YYTK::CallBuiltin("instance_find", {
                    RValue::FromDouble(static_cast<double>(def->placeObjId)),
                    RValue::FromDouble(static_cast<double>(i))
                }).AsDouble(-1.0);
                if (tid > 0.0 && YYTK::GetInstVar(tid, "road_index").AsInt(-1) == def->swapPlaceId) {
                    g_PreSwapTiles.insert(static_cast<int>(tid));
                }
            }
            g_SwappedDef = def;
            g_MouseCardInst = selfInst;
            YYTK::SetInstVar(selfInst, "card_index", RValue::FromDouble(static_cast<double>(def->swapPlaceId)));
            g_SwappedMouseCard = true;
        }
    }
    return YYTK_OK;
}

int CodePostPatch(void* rawEvent, void* rawCCAttr) {
    auto* ccAttr = static_cast<CallbackCoreAttributes*>(rawCCAttr);
    if (ccAttr && ccAttr->call == CC_CALL_CANCELLED) {
        return YYTK_OK;
    }
    if (!g_MainInitAttempted) {
        return YYTK_OK;
    }

    CCode* codeObj = GetEventCodeObj(rawEvent);
    const char* name = GetCodeName(codeObj);
    if (!name) return YYTK_OK;

    CInstance* selfInst = GetEventSelfInst(rawEvent);

    if (g_SwappedHandCard && strcmp(name, "gml_Object_o_card_place_Alarm_0") == 0) {
        g_SwappedHandCard = false;
        if (YYTK::GetGlobalVar("card_in_hand").AsInt(-1) == g_SwappedHandTmpId) {
            YYTK::SetGlobalVar("card_in_hand", RValue::FromDouble(static_cast<double>(g_SwappedHandOrigId)));
        }
        g_SwappedHandOrigId = -1;
        g_SwappedHandTmpId  = -1;
    } else if (g_SwappedMouseCard && strcmp(name, "gml_Object_o_card_Mouse_56") == 0) {
        g_SwappedMouseCard = false;
        const CustomCardDef* def = g_SwappedDef;
        bool placedNow = false;
        double placedTid = -1.0;

        if (def) {
            int nTiles = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(def->placeObjId))}).AsInt(0);
            for (int i = 0; i < nTiles; ++i) {
                double tid = YYTK::CallBuiltin("instance_find", {
                    RValue::FromDouble(static_cast<double>(def->placeObjId)),
                    RValue::FromDouble(static_cast<double>(i))
                }).AsDouble(-1.0);
                if (tid <= 0.0) continue;
                int intTid = static_cast<int>(tid);
                int curRidx = YYTK::GetInstVar(tid, "road_index").AsInt(-1);
                int curTrns = YYTK::GetInstVar(tid, "transform").AsInt(-1);
                if (g_PreSwapTiles.find(intTid) == g_PreSwapTiles.end() &&
                    (curRidx == def->swapPlaceId || curTrns == def->swapPlaceId)) {
                    ApplyCustomTileVars(tid, *def);

                    // Sync map_grid_road and map_grid_road_img cell for this tile
                    SyncMapGridCellForTile(tid, *def);

                    // Sync titles_ind and titles_trans last entries if they recorded swapPlaceId
                    for (const char* listVar : {"titles_ind", "titles_trans"}) {
                        double listId = YYTK::GetGlobalVar(listVar).AsDouble(-1.0);
                        if (!DsListExists(listId)) continue;
                        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(listId)}).AsInt(0);
                        if (sz > 0) {
                            int lastVal = YYTK::CallBuiltin("ds_list_find_value", {
                                RValue::FromDouble(listId), RValue::FromDouble(static_cast<double>(sz - 1))
                            }).AsInt(-1);
                            if (lastVal == def->swapPlaceId) {
                                YYTK::CallBuiltin("ds_list_replace", {
                                    RValue::FromDouble(listId),
                                    RValue::FromDouble(static_cast<double>(sz - 1)),
                                    RValue::FromDouble(static_cast<double>(def->id))
                                });
                            }
                        }
                    }

                    // Also update any spawn animation o_tile_remember created during placement
                    double tx = YYTK::GetInstVar(tid, "x").AsDouble(-9999.0);
                    double ty = YYTK::GetInstVar(tid, "y").AsDouble(-9999.0);
                    int nRem = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_TILE_REMEMBER))}).AsInt(0);
                    for (int ri = 0; ri < nRem; ++ri) {
                        double remId = YYTK::CallBuiltin("instance_find", {
                            RValue::FromDouble(static_cast<double>(OBJ_O_TILE_REMEMBER)),
                            RValue::FromDouble(static_cast<double>(ri))
                        }).AsDouble(-1.0);
                        if (remId <= 0.0) continue;
                        int parentId = YYTK::GetInstVar(remId, "parent_id").AsInt(-1);
                        int parentRoadIn = YYTK::GetInstVar(remId, "parent_roadin").AsInt(-1);
                        double remX = YYTK::GetInstVar(remId, "x").AsDouble(0.0);
                        double remY = YYTK::GetInstVar(remId, "y").AsDouble(0.0);
                        if (parentId == intTid ||
                            (fabs(remX - tx) < 2.0 && fabs(remY - ty) < 2.0) ||
                            (parentId <= 0 && parentRoadIn == def->swapPlaceId)) {
                            FixTileRememberInstance(remId, *def);
                            int imgAfter = YYTK::GetInstVar(remId, "img").AsInt(-1);
                            YYTK::Log(CLR_AQUA, "Fixed o_tile_remember id=%d for %s (img=%d).",
                                      static_cast<int>(remId), def->name.c_str(), imgAfter);
                        }
                    }

                    placedNow = true;
                    placedTid = tid;
                    YYTK::Log(CLR_AQUA, "Placed %s on tile id=%d.", def->name.c_str(), intTid);
                    break;
                }
            }
            if (placedNow) {
                if (def->convertResultId >= 0 && placedTid > 0.0) {
                    TriggerOnPlaceConvertAdjacent(placedTid, *def, selfInst);
                }
                if (def->HasEnemySpawner() && def->spawnOnPlace && placedTid > 0.0) {
                    TriggerOnPlaceEnemySpawn(placedTid, *def);
                }
                if (def->effWanderDaily && placedTid > 0.0) {
                    std::vector<BoardTile> allTiles = CollectBoardTiles(true, true);
                    EnsureEmptyNotRoadGridVals(allTiles);
                    int placedInt = static_cast<int>(placedTid);
                    int px = 0, py = 0;
                    double pwx = YYTK::GetInstVar(placedTid, "x").AsDouble(0.0);
                    double pwy = YYTK::GetInstVar(placedTid, "y").AsDouble(0.0);
                    double pwd = YYTK::GetInstVar(placedTid, "depth").AsDouble(0.0);
                    for (const auto& t : allTiles) {
                        if (static_cast<int>(t.tid) == placedInt) {
                            px = t.gx;
                            py = t.gy;
                            break;
                        }
                    }
                    GridCellValues cellVals = ReadAllGridsAt(px, py);
                    if (cellVals.valid) {
                        g_OccupiedNotRoadGridVals = cellVals;
                        YYTK::Log(CLR_AQUA, "OccupiedGridVals at (%d,%d): map=%.0f road=%.0f img=%.0f rem=%.0f",
                                  px, py, cellVals.mapGridVal, cellVals.roadGridVal, cellVals.roadImgGridVal, cellVals.rememberGridVal);
                    }
                    ActiveWanderer aw{};
                    aw.wanderCardId   = def->id;
                    aw.hasUnder       = false;
                    aw.under.isRoad   = false;
                    aw.under.gx       = px;
                    aw.under.gy       = py;
                    aw.under.x        = pwx;
                    aw.under.y        = pwy;
                    aw.under.depth    = pwd;
                    aw.under.gridVals = cellVals;
                    aw.under.gridVals.valid = true;
                    aw.under.gridVals.hasMapGrid = true;
                    aw.under.gridVals.mapGridVal = -1.0;
                    aw.under.gridVals.hasRememberGrid = true;
                    aw.under.gridVals.rememberGridVal = 0.0;
                    g_WandererSavedUnder[placedInt] = std::move(aw);
                    SaveWandererStateToDisk();
                    YYTK::Log(CLR_AQUA, "Registered Wandering Tile id=%d (%s) at grid (%d,%d).", placedInt, def->name.c_str(), px, py);
                }
                bool formedMega = (def->clusterResultId >= 0) && CheckAndFormMegaFeatures(selfInst);
                if (!formedMega) {
                    TriggerBoardStatRecalc(selfInst);
                }
            }
            if (!placedNow && g_MouseCardInst) {
                int selfId = ::GetInstanceId(g_MouseCardInst);
                if (selfId > 0 && YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(static_cast<double>(selfId))}).AsDouble() > 0.5) {
                    YYTK::SetInstVar(g_MouseCardInst, "card_index", RValue::FromDouble(static_cast<double>(def->id)));
                }
            }
        }
        g_PreSwapTiles.clear();
        g_SwappedDef = nullptr;
        g_MouseCardInst = nullptr;
    } else if (strcmp(name, "gml_Object_o_card_Mouse_56") == 0) {
        if (!g_WandererSavedUnder.empty()) {
            ReconcileOblivionedWanderers(selfInst);
        }
    } else if (strcmp(name, "gml_Object_o_tile_forget_Other_7") == 0) {
        if (!g_WandererSavedUnder.empty()) {
            ReconcileOblivionedWanderers(selfInst);
        }
    } else if (strcmp(name, "gml_Object_o_road_Alarm_3") == 0 && selfInst) {
        int ridx = YYTK::GetInstVar(selfInst, "road_index").AsInt(-1);
        if (const CustomCardDef* def = FindCustomCard(ridx)) {
            int selfId = ::GetInstanceId(selfInst);
            int nRem = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_TILE_REMEMBER))}).AsInt(0);
            for (int ri = 0; ri < nRem; ++ri) {
                double remId = YYTK::CallBuiltin("instance_find", {
                    RValue::FromDouble(static_cast<double>(OBJ_O_TILE_REMEMBER)),
                    RValue::FromDouble(static_cast<double>(ri))
                }).AsDouble(-1.0);
                if (remId <= 0.0) continue;
                if (YYTK::GetInstVar(remId, "parent_id").AsInt(-1) == selfId) {
                    FixTileRememberInstance(remId, *def);
                }
            }
        }
    } else if (strcmp(name, "gml_Object_o_road_Alarm_2") == 0 && selfInst) {
        int ridx = YYTK::GetInstVar(selfInst, "road_index").AsInt(-1);
        if (const CustomCardDef* def = FindCustomCard(ridx)) {
            int selfId = ::GetInstanceId(selfInst);
            ApplyCustomTileVars(static_cast<double>(selfId), *def);
            if (def->clusterResultId >= 0) {
                CheckAndFormMegaFeatures(selfInst);
            } else if (def->HasMegaSprites()) {
                g_MegaTileCardId[selfId] = def->id;
            }
            if (OrigMountlightCheck) {
                RValue dummy;
                HookMountlightCheck(selfInst, selfInst, &dummy, 0, nullptr);
            }
            if (OrigHPmax) {
                RValue dummy;
                OrigHPmax(selfInst, selfInst, &dummy, 0, nullptr);
            }
        }
    } else if (strcmp(name, "gml_Object_o_road_Draw_0") == 0 && selfInst) {
        int selfId = ::GetInstanceId(selfInst);
        auto megaIt = g_MegaTileCardId.find(selfId);
        if (megaIt != g_MegaTileCardId.end()) {
            int expectedId = megaIt->second;
            const CustomCardDef* def = FindCustomCard(expectedId);
            if (!def || !def->HasMegaSprites() ||
                YYTK::GetInstVar(selfInst, "road_index").AsInt(-1) != expectedId) {
                g_MegaTileCardId.erase(megaIt);
                g_MegaFlashAlpha.erase(selfId);
            } else {
                int slice = YYTK::GetInstVar(selfInst, "state").AsInt(0);
                if (slice < 0) slice = 0;
                if (slice > 8) slice = 8;
                double tx = YYTK::GetInstVar(selfInst, "x").AsDouble(0.0);
                double ty = YYTK::GetInstVar(selfInst, "y").AsDouble(0.0);

                YYTK::CallBuiltin("draw_sprite_ext", {
                    RValue::FromDouble(static_cast<double>(def->megaNormalSpr)),
                    RValue::FromDouble(static_cast<double>(slice)),
                    RValue::FromDouble(tx),
                    RValue::FromDouble(ty),
                    RValue::FromDouble(1.0),
                    RValue::FromDouble(1.0),
                    RValue::FromDouble(0.0),
                    RValue::FromDouble(16777215.0),
                    RValue::FromDouble(1.0)
                }, selfInst, selfInst);

                auto flashIt = g_MegaFlashAlpha.find(selfId);
                if (flashIt != g_MegaFlashAlpha.end()) {
                    double alpha = flashIt->second;
                    if (alpha > 0.01 && def->megaBuildSpr >= 0) {
                        YYTK::CallBuiltin("draw_sprite_ext", {
                            RValue::FromDouble(static_cast<double>(def->megaBuildSpr)),
                            RValue::FromDouble(static_cast<double>(slice)),
                            RValue::FromDouble(tx),
                            RValue::FromDouble(ty),
                            RValue::FromDouble(1.0),
                            RValue::FromDouble(1.0),
                            RValue::FromDouble(0.0),
                            RValue::FromDouble(16777215.0),
                            RValue::FromDouble(alpha)
                        }, selfInst, selfInst);
                    }
                    flashIt->second -= 0.06;
                    if (flashIt->second <= 0.01) {
                        g_MegaFlashAlpha.erase(flashIt);
                    }
                }

                if (def->megaGlowSpr >= 0) {
                    double mx = YYTK::CallBuiltin("device_mouse_x", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
                    double my = YYTK::CallBuiltin("device_mouse_y", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
                    if (PointInRect(mx, my, tx, ty, tx + 24.0, ty + 24.0)) {
                        YYTK::CallBuiltin("draw_sprite_ext", {
                            RValue::FromDouble(static_cast<double>(def->megaGlowSpr)),
                            RValue::FromDouble(static_cast<double>(slice)),
                            RValue::FromDouble(tx),
                            RValue::FromDouble(ty),
                            RValue::FromDouble(1.0),
                            RValue::FromDouble(1.0),
                            RValue::FromDouble(0.0),
                            RValue::FromDouble(16777215.0),
                            RValue::FromDouble(1.0)
                        }, selfInst, selfInst);
                    }
                }
            }
        }
        if (!g_TileFlashAlpha.empty()) {
            auto tfIt = g_TileFlashAlpha.find(selfId);
            if (tfIt != g_TileFlashAlpha.end()) {
                double tx = YYTK::GetInstVar(selfInst, "x").AsDouble(0.0);
                double ty = YYTK::GetInstVar(selfInst, "y").AsDouble(0.0);
                if (tfIt->second.spr >= 0 && tfIt->second.alpha > 0.01) {
                    YYTK::CallBuiltin("draw_sprite_ext", {
                        RValue::FromDouble(static_cast<double>(tfIt->second.spr)),
                        RValue::FromDouble(static_cast<double>(tfIt->second.subimg)),
                        RValue::FromDouble(tx),
                        RValue::FromDouble(ty),
                        RValue::FromDouble(1.0),
                        RValue::FromDouble(1.0),
                        RValue::FromDouble(0.0),
                        RValue::FromDouble(16777215.0),
                        RValue::FromDouble(tfIt->second.alpha)
                    }, selfInst, selfInst);
                }
                tfIt->second.alpha -= 0.08;
                if (tfIt->second.alpha <= 0.01) {
                    g_TileFlashAlpha.erase(tfIt);
                }
            }
        }
    } else if (strcmp(name, "gml_Object_o_fight_window_Draw_0") == 0 && selfInst) {
        DrawCustomBattleBackdrop(selfInst);
    } else if (strcmp(name, "gml_Object_o_hero_Step_0") == 0 && selfInst) {
        double roadList = YYTK::GetGlobalVar("road_list").AsDouble(-1.0);
        if (!DsListExists(roadList)) {
            g_LastHeroRoadActive = -1;
        } else {
            int curRoadActive = YYTK::GetGlobalVar("road_active").AsInt(-1);
            if (curRoadActive >= 0 && curRoadActive != g_LastHeroRoadActive) {
                bool wasValid = (g_LastHeroRoadActive >= 0);
                g_LastHeroRoadActive = curRoadActive;
                if (wasValid) {
                    double tileId = YYTK::CallBuiltin("ds_list_find_value", {
                        RValue::FromDouble(roadList), RValue::FromDouble(static_cast<double>(curRoadActive))
                    }).AsDouble(-1.0);
                    if (tileId > 0.0 &&
                        YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(tileId)}).AsDouble() > 0.5) {
                        int tileRidx = YYTK::GetInstVar(tileId, "road_index").AsInt(-1);
                        if (const CustomCardDef* def = FindCustomCard(tileRidx)) {
                            if (def->effPassHeal > 0.0) {
                                TriggerQuickHeal(selfInst, def->effPassHeal);
                                YYTK::Log(CLR_AQUA, "%s pass-through heal: +%.0f HP.", def->name.c_str(), def->effPassHeal);
                            }
                        }
                    }
                }
            }
        }
    } else if (strcmp(name, "gml_Object_o_enemy_Alarm_0") == 0 && selfInst) {
        int eid = YYTK::GetInstVar(selfInst, "enemy_index").AsInt(-1);
        if (const CustomEnemyDef* def = FindCustomEnemy(eid)) {
            if (def->mapIconSpr >= 0) {
                YYTK::SetInstVar(selfInst, "sprite_index", RValue::FromDouble(static_cast<double>(def->mapIconSpr)));
            }
            double selfId = static_cast<double>(::GetInstanceId(selfInst));
            double ttId = YYTK::GetInstVar(selfInst, "target_tile").AsDouble(-1.0);
            if (ttId > 0.0 && YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(ttId)}).AsDouble() > 0.5) {
                double eList = YYTK::GetInstVar(ttId, "enemy_list").AsDouble(-1.0);
                if (DsListExists(eList)) {
                    // Ensure selfId appears exactly once in target_tile.enemy_list
                    int firstIdx = -1;
                    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(eList)}).AsInt(0);
                    for (int i = sz - 1; i >= 0; --i) {
                        double val = YYTK::CallBuiltin("ds_list_find_value", {
                            RValue::FromDouble(eList),
                            RValue::FromDouble(static_cast<double>(i))
                        }).AsDouble(-1.0);
                        if (fabs(val - selfId) < 0.5) {
                            if (firstIdx < 0) {
                                firstIdx = i;
                            } else {
                                YYTK::CallBuiltin("ds_list_delete", {
                                    RValue::FromDouble(eList),
                                    RValue::FromDouble(static_cast<double>(i))
                                });
                            }
                        }
                    }
                    if (firstIdx < 0) {
                        YYTK::CallBuiltin("ds_list_add", {RValue::FromDouble(eList), RValue::FromDouble(selfId)});
                    }
                    int finalIdx = YYTK::CallBuiltin("ds_list_find_index", {
                        RValue::FromDouble(eList),
                        RValue::FromDouble(selfId)
                    }).AsInt(0);
                    if (finalIdx >= 0) {
                        YYTK::SetInstVar(selfInst, "target_num", RValue::FromDouble(static_cast<double>(finalIdx)));
                    }
                }
            }
        }
    } else if (strcmp(name, "gml_Object_o_road_Alarm_1") == 0 && selfInst) {
        int selfRidx = YYTK::GetInstVar(selfInst, "road_index").AsInt(-1);
        if (const CustomCardDef* def = FindCustomCard(selfRidx)) {
            if (def->effDailyAdjHeal > 0.0 && !def->effDailyAdjNeighborIds.empty()) {
                double sx = YYTK::GetInstVar(selfInst, "x").AsDouble(0.0);
                double sy = YYTK::GetInstVar(selfInst, "y").AsDouble(0.0);
                int selfId = ::GetInstanceId(selfInst);
                int cnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_NOT_ROAD))}).AsInt(0);
                bool healed = false;
                for (int i = 0; i < cnt && !healed; ++i) {
                    double tid = YYTK::CallBuiltin("instance_find", {
                        RValue::FromDouble(static_cast<double>(OBJ_O_NOT_ROAD)),
                        RValue::FromDouble(static_cast<double>(i))
                    }).AsDouble(-1.0);
                    if (tid <= 0.0) continue;
                    double dx = fabs(YYTK::GetInstVar(tid, "x").AsDouble(0.0) - sx);
                    double dy = fabs(YYTK::GetInstVar(tid, "y").AsDouble(0.0) - sy);
                    if ((dx > 20.0 && dx < 30.0 && dy < 5.0) || (dy > 20.0 && dy < 30.0 && dx < 5.0)) {
                        int nridx = YYTK::GetInstVar(tid, "road_index").AsInt(-1);
                        for (int targetId : def->effDailyAdjNeighborIds) {
                            if (nridx == targetId) {
                                TriggerQuickHeal(selfInst, def->effDailyAdjHeal);
                                YYTK::Log(CLR_AQUA, "%s daily adjacency heal: +%.0f HP (tile %d).",
                                          def->name.c_str(), def->effDailyAdjHeal, selfId);
                                healed = true;
                                break;
                            }
                        }
                    }
                }
            }
        }
    } else if (strcmp(name, "gml_Object_o_camp_deck_menu_Other_10") == 0) {
        g_FlippedDoubleShiftInst = nullptr;
        g_SavedDoubleShift = 0.0;
        g_PairedCardBaseDepth.clear();
        g_LoggedDeckCounters = false;
        EnsureCustomDeckCardsInCampMenu();
        CaptureDeckMenuGroups();
    } else if (strcmp(name, "gml_Object_o_camp_deck_menu_Step_0") == 0) {
        g_DeckMenuActive = true;
        EnsureCustomDeckCardsInCampMenu();
        if (!g_DeckLayoutReady) {
            CaptureDeckMenuGroups();
        }
        UpdateDeckVerticalScrollInput();
    } else if (strcmp(name, "gml_Object_o_camp_deck_menu_Draw_0") == 0) {
        BeginDeckScrollSurfaceFrame(selfInst);
    } else if (strcmp(name, "gml_Object_o_deck_card_Draw_0") == 0) {
        if (g_FlippedDoubleShiftInst && g_FlippedDoubleShiftInst == selfInst) {
            YYTK::SetInstVar(selfInst, "double_shift", RValue::FromDouble(g_SavedDoubleShift));
            g_FlippedDoubleShiftInst = nullptr;
            g_SavedDoubleShift = 0.0;
        }
        if (g_DeckCardTargetPushed) {
            YYTK::CallBuiltin("surface_reset_target", {});
            g_DeckCardTargetPushed = false;
            ++g_DeckCardsDrawnThisFrame;
            if (!g_DeckSurfaceBlittedThisFrame && g_DeckCardsDrawnThisFrame >= g_DeckVisibleCardCount) {
                BlitDeckScrollViewportAndBar();
                g_DeckSurfaceBlittedThisFrame = true;
            }
        }
    } else if (strcmp(name, "gml_Object_o_camp_controller_Draw_64") == 0) {
        if (g_DeckMenuActive && !g_DeckSurfaceBlittedThisFrame) {
            BlitDeckScrollViewportAndBar();
            g_DeckSurfaceBlittedThisFrame = true;
        }
    } else if (strcmp(name, "gml_Object_o_deck_card_Step_0") == 0 && selfInst) {
        if (g_DeckMenuActive && g_DeckLayoutReady) {
            double cardDouble = YYTK::GetInstVar(selfInst, "card_double").AsDouble(0.0);
            if (cardDouble >= 0.5) {
                double dblShift = YYTK::GetInstVar(selfInst, "double_shift").AsDouble(0.0);
                int instId = ::GetInstanceId(selfInst);
                if (dblShift > 0.01) {
                    if (g_PairedCardBaseDepth.find(instId) == g_PairedCardBaseDepth.end()) {
                        g_PairedCardBaseDepth[instId] = YYTK::GetInstVar(selfInst, "depth").AsDouble(-100.0);
                    }
                    YYTK::SetInstVar(selfInst, "depth", RValue::FromDouble(g_PairedCardBaseDepth[instId] - 20.0));
                } else {
                    auto it = g_PairedCardBaseDepth.find(instId);
                    if (it != g_PairedCardBaseDepth.end()) {
                        YYTK::SetInstVar(selfInst, "depth", RValue::FromDouble(it->second));
                        g_PairedCardBaseDepth.erase(it);
                    }
                }
            }
        }
    } else if (strcmp(name, "gml_Object_o_camp_deck_menu_Destroy_0") == 0) {
        g_FlippedDoubleShiftInst = nullptr;
        g_SavedDoubleShift = 0.0;
        g_PairedCardBaseDepth.clear();
        ResetDeckVerticalScrollState();
    } else if (strcmp(name, "gml_Object_o_deck_card_Alarm_0") == 0 && selfInst) {
        int cid = YYTK::GetInstVar(selfInst, "card_index").AsInt(-1);
        if (const CustomCardDef* def = FindCustomCard(cid)) {
            YYTK::SetInstVar(selfInst, "activate", RValue::FromDouble(def->inDeck ? 1.0 : 0.0));
            YYTK::SetInstVar(selfInst, "card_new", RValue::FromDouble(0.0));
            YYTK::SetInstVar(selfInst, "appear",   RValue::FromDouble(1.0));
            ApplyCardFieldsToInstance(selfInst, *def);
            if (def->pairedCardId >= 0) {
                if (const CustomCardDef* paired = FindCustomCard(def->pairedCardId)) {
                    YYTK::SetInstVar(selfInst, "card_double", RValue::FromDouble(1.0));
                    YYTK::SetInstVar(selfInst, "name_dub", YYTK::MakeString(paired->name.c_str()));
                }
            }
            YYTK::SetInstVar(selfInst, "redraw", RValue::FromDouble(1.0));
        }
    } else if (strcmp(name, "gml_Object_o_deck_card_Mouse_4") == 0 && selfInst) {
        int cid = YYTK::GetInstVar(selfInst, "card_index").AsInt(-1);
        if (CustomCardDef* def = FindCustomCard(cid)) {
            def->inDeck = (YYTK::GetInstVar(selfInst, "activate").AsDouble(0.0) > 0.5);
            SyncCustomCardInGlobalDeck(*def);
            if (def->pairedCardId >= 0) {
                if (CustomCardDef* paired = FindCustomCard(def->pairedCardId)) {
                    paired->inDeck = def->inDeck;
                    SyncCustomCardInGlobalDeck(*paired);
                    YYTK::Log(CLR_AQUA, "Camp deck toggle (pair): %s + %s %s.",
                              def->name.c_str(), paired->name.c_str(), def->inDeck ? "ENABLED" : "DISABLED");
                } else {
                    YYTK::Log(CLR_AQUA, "Camp deck toggle: %s %s.", def->name.c_str(), def->inDeck ? "ENABLED" : "DISABLED");
                }
            } else {
                YYTK::Log(CLR_AQUA, "Camp deck toggle: %s %s.", def->name.c_str(), def->inDeck ? "ENABLED" : "DISABLED");
            }
            SaveConfig();
        }
    } else if (strcmp(name, "gml_Object_o_controller_Step_0") == 0) {
        for (size_t i = 0; i < g_CustomCards.size(); ++i) {
            if (g_CustomCards[i].hotkeyVk == 0) continue;
            bool down = (GetAsyncKeyState(g_CustomCards[i].hotkeyVk) & 0x8000) != 0;
            if (down && !g_PrevHotkeyDown[i]) {
                SpawnCustomCardInHand(g_CustomCards[i]);
            }
            g_PrevHotkeyDown[i] = down;
        }
        if (YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0) == 0) {
            g_LastHeroRoadActive = -1;
            g_SeededCurrentCardBag = false;
            g_MegaTileCardId.clear();
            g_MegaFlashAlpha.clear();
            g_TileFlashAlpha.clear();
            g_WandererSavedUnder.clear();
            g_SpawnerTileDayCounter.clear();
            g_BoardGrid = {};
            g_LoggedBoardGrid = false;
            g_EmptyNotRoadGridVals = {};
            g_OccupiedNotRoadGridVals = {};
            g_PrevDayTimer = -1.0;
            g_ExpeditionRehydrated = false;
            g_CheckedTileRemembers.clear();
            g_AppliedFlatHpBonus = 0.0;
            g_BattleBackdropDrawnCount = 0;
            g_LastBattleBackdropCardId = -1;
            g_BattleBackdropDirty = true;
            g_EnemyTypesSynced = false;
        } else {
            if (!g_ExpeditionRehydrated) {
                EnsureEnemyStatListsCoverCustomEnemies();
                SyncCustomEnemiesInTypeLists();
                RehydrateExpeditionOnLoad(selfInst);
            }
            if (!g_WandererSavedUnder.empty()) {
                ReconcileOblivionedWanderers(selfInst);
            }
            double curDayTimer = YYTK::GetGlobalVar("day_timer").AsDouble(-1.0);
            double dayMax      = YYTK::GetGlobalVar("day_timer_max").AsDouble(0.0);
            if (curDayTimer >= 0.0 && dayMax > 0.0) {
                if (g_PrevDayTimer >= 0.0 && curDayTimer < g_PrevDayTimer - dayMax * 0.25) {
                    if (!g_WandererSavedUnder.empty() || HasAnyWandererCardDef()) {
                        ProcessDailyWanderers(selfInst);
                    }
                    ProcessDailyEnemySpawners();
                }
                g_PrevDayTimer = curDayTimer;
            }
        }
    } else if (strcmp(name, "gml_Object_o_camp_controller_Step_0") == 0 ||
               strcmp(name, "gml_Object_o_menu_Step_0") == 0) {
        int heroCount = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0);
        if ((g_AppliedFlatHpBonus != 0.0 ||
             !g_MegaTileCardId.empty() || !g_MegaFlashAlpha.empty() ||
             !g_TileFlashAlpha.empty() || !g_WandererSavedUnder.empty() ||
             g_BoardGrid.valid || g_LoggedBoardGrid || g_PrevDayTimer >= 0.0 ||
             g_ExpeditionRehydrated ||
             !g_CheckedTileRemembers.empty() || g_SeededCurrentCardBag) &&
            heroCount == 0) {
            g_LastHeroRoadActive = -1;
            g_SeededCurrentCardBag = false;
            g_MegaTileCardId.clear();
            g_MegaFlashAlpha.clear();
            g_TileFlashAlpha.clear();
            g_WandererSavedUnder.clear();
            g_SpawnerTileDayCounter.clear();
            g_BoardGrid = {};
            g_LoggedBoardGrid = false;
            g_EmptyNotRoadGridVals = {};
            g_OccupiedNotRoadGridVals = {};
            g_PrevDayTimer = -1.0;
            g_ExpeditionRehydrated = false;
            g_CheckedTileRemembers.clear();
            g_AppliedFlatHpBonus = 0.0;
            g_BattleBackdropDrawnCount = 0;
            g_LastBattleBackdropCardId = -1;
            g_BattleBackdropDirty = true;
            g_EnemyTypesSynced = false;
        }
        if (strcmp(name, "gml_Object_o_camp_controller_Step_0") == 0 &&
            !g_WandererDiskCleanInCamp && heroCount == 0) {
            ClearWandererStateOnDisk();
        }
    }

    if (g_AutoTestActive) {
        AutoTestOnEvent(name, selfInst);
    }

    return YYTK_OK;
}

} // namespace CustomCardMod
