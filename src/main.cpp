#include "yytk_min.hpp"
#include "detour.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

constexpr int RIVER_CARD_ID    = 18;
constexpr int CHRONO_CARD_ID   = 33;
constexpr int MEADOW_CARD_ID   = 47;
constexpr int CEMETERY_CARD_ID = 1;

constexpr int CARD_TYPE_ROAD      = 0;
constexpr int CARD_TYPE_ROADSIDE  = 1;
constexpr int CARD_TYPE_SPECIAL   = 2;
constexpr int CARD_TYPE_LANDSCAPE = 3;

constexpr int BACKIND_ROAD      = 1;
constexpr int BACKIND_ROADSIDE  = 2;
constexpr int BACKIND_SPECIAL   = 3;
constexpr int BACKIND_LANDSCAPE = 3;

constexpr int LANDSCAPE_PLACEHOLDER_ID = 65;
constexpr int ROAD_PLACEHOLDER_ID      = 66;
constexpr int CLUSTER_CARD_ID          = 67;
constexpr int MEGA_FEATURE_ID          = 68;
constexpr int LANDSCAPE_2_ID           = 69;
constexpr int LANDSCAPE_3_ID           = 70;
constexpr int LANDSCAPE_4_ID           = 71;
constexpr int LANDSCAPE_5_ID           = 72;
constexpr int SPECIAL_1_ID             = 73;
constexpr int SPECIAL_2_ID             = 74;

// TEMPLATE: Add or customize cards in g_CustomCards[] below.
// Each entry registers a unique card_index (65+), its category, sprites, deck weight, and hotkey.
struct CustomCardDef {
    int id;
    int cardType;
    int backind;
    int swapPlaceId;
    int placeObjId;
    int soundCardId;
    int deckWeight;
    int hotkeyVk;
    const char* configSection;
    const char* name;
    const char* flavor;
    const char* effectsUtf8;
    const char* faceFile;
    const char* landFile;
    const char* buildFile;
    const char* glowFile;
    const char* roadNormalFile; // Optional 6-frame 25x25 strip (0=WE, 1=NS, 2=SE, 3=SW, 4=NE, 5=NW)
    const char* roadBuildFile;  // Optional 6-frame 25x25 build flash strip
    const char* roadGlowFile;   // Optional 6-frame 25x25 hover glow strip
    int roadNormalSpr;
    int roadBuildSpr;
    int roadGlowSpr;
    bool isTransformedOnly;
    bool inDeck;
};

// Note: use UTF-8 bullet "\xE2\x80\xA2" matching lang_eng.ini (UTF-8)!
CustomCardDef g_CustomCards[] = {
    {
        LANDSCAPE_PLACEHOLDER_ID,
        CARD_TYPE_LANDSCAPE,
        BACKIND_LANDSCAPE,
        MEADOW_CARD_ID,
        OBJ_O_NOT_ROAD,
        RIVER_CARD_ID,
        6,
        VK_F6,
        "LandscapeTile",
        "Landscape Tile",
        "Placeholder description for a custom Landscape tile.",
        "\xE2\x80\xA2 [Placeholder] +10 max HP.#"
        "\xE2\x80\xA2 [Placeholder] +1 pure damage.#"
        "\xE2\x80\xA2 [Placeholder] Heals 2 HP each day.#"
        "\xE2\x80\xA2 [Placeholder] Doubled per adjacent River.",
        "landscape_card_face.png",
        "landscape_land.png",
        "landscape_land_build.png",
        "landscape_land_glow.png",
        nullptr,
        nullptr,
        nullptr,
        -1,
        -1,
        -1,
        false,
        true,
    },
    {
        ROAD_PLACEHOLDER_ID,
        CARD_TYPE_ROAD,
        BACKIND_ROAD,
        CEMETERY_CARD_ID,
        OBJ_O_ROAD,
        CHRONO_CARD_ID,
        5,
        VK_F7,
        "RoadTile",
        "Road Tile",
        "Placeholder description for a custom Road tile.",
        "\xE2\x80\xA2 [Placeholder] Heals 10 HP when passing through.#"
        "\xE2\x80\xA2 [Placeholder] Slows enemies' attack speed by 2%.#"
        "\xE2\x80\xA2 [Placeholder] +1 XP per defeated enemy.#"
        "\xE2\x80\xA2 [Placeholder] Heals 2 HP daily next to River/Landscape.",
        "road_card_face.png",
        "road_land.png",
        "road_land_build.png",
        "road_land_glow.png",
        "road_tile_6frames.png",
        "road_build_6frames.png",
        "road_glow_6frames.png",
        -1,
        -1,
        -1,
        false,
        true,
    },
    {
        CLUSTER_CARD_ID,
        CARD_TYPE_LANDSCAPE,
        BACKIND_LANDSCAPE,
        MEADOW_CARD_ID,
        OBJ_O_NOT_ROAD,
        RIVER_CARD_ID,
        10,
        VK_F8,
        "ClusterTile",
        "Cluster Tile",
        "Placeholder Landscape card that combines in a 3x3 square.",
        "\xE2\x80\xA2 +5 max HP.#"
        "\xE2\x80\xA2 Surround 1 with 8 more Cluster Tiles (3x3) to form a Mega Feature.",
        "cluster_card_face.png",
        "cluster_land.png",
        "cluster_land_build.png",
        "cluster_land_glow.png",
        nullptr,
        nullptr,
        nullptr,
        -1,
        -1,
        -1,
        false,
        true,
    },
    {
        MEGA_FEATURE_ID,
        CARD_TYPE_LANDSCAPE,
        BACKIND_LANDSCAPE,
        MEADOW_CARD_ID,
        OBJ_O_NOT_ROAD,
        RIVER_CARD_ID,
        0,
        0,
        nullptr,
        "Mega Feature",
        "Placeholder 3x3 large feature formed from 9 Cluster Tiles.",
        "\xE2\x80\xA2 [Placeholder] +150 max HP.#"
        "\xE2\x80\xA2 +10 pure damage.#"
        "\xE2\x80\xA2 Heals 12 HP at the start of each day.",
        "mega_card_face.png",
        "blank_25x35.png",
        "blank_25x35.png",
        "blank_25x35.png",
        nullptr,
        nullptr,
        nullptr,
        -1,
        -1,
        -1,
        true,
        false,
    },
    {
        LANDSCAPE_2_ID,
        CARD_TYPE_LANDSCAPE,
        BACKIND_LANDSCAPE,
        MEADOW_CARD_ID,
        OBJ_O_NOT_ROAD,
        RIVER_CARD_ID,
        3,
        0,
        "Landscape2",
        "Landscape 2",
        "Stress-test placeholder Landscape card (L2).",
        "\xE2\x80\xA2 [Placeholder] +4 max HP.",
        "land2_card_face.png",
        "land2_land.png",
        "land2_land_build.png",
        "land2_land_glow.png",
        nullptr,
        nullptr,
        nullptr,
        -1,
        -1,
        -1,
        false,
        true,
    },
    {
        LANDSCAPE_3_ID,
        CARD_TYPE_LANDSCAPE,
        BACKIND_LANDSCAPE,
        MEADOW_CARD_ID,
        OBJ_O_NOT_ROAD,
        RIVER_CARD_ID,
        3,
        0,
        "Landscape3",
        "Landscape 3",
        "Stress-test placeholder Landscape card (L3).",
        "\xE2\x80\xA2 [Placeholder] +4 max HP.",
        "land3_card_face.png",
        "land3_land.png",
        "land3_land_build.png",
        "land3_land_glow.png",
        nullptr,
        nullptr,
        nullptr,
        -1,
        -1,
        -1,
        false,
        true,
    },
    {
        LANDSCAPE_4_ID,
        CARD_TYPE_LANDSCAPE,
        BACKIND_LANDSCAPE,
        MEADOW_CARD_ID,
        OBJ_O_NOT_ROAD,
        RIVER_CARD_ID,
        3,
        0,
        "Landscape4",
        "Landscape 4",
        "Stress-test placeholder Landscape card (L4).",
        "\xE2\x80\xA2 [Placeholder] +4 max HP.",
        "land4_card_face.png",
        "land4_land.png",
        "land4_land_build.png",
        "land4_land_glow.png",
        nullptr,
        nullptr,
        nullptr,
        -1,
        -1,
        -1,
        false,
        true,
    },
    {
        LANDSCAPE_5_ID,
        CARD_TYPE_LANDSCAPE,
        BACKIND_LANDSCAPE,
        MEADOW_CARD_ID,
        OBJ_O_NOT_ROAD,
        RIVER_CARD_ID,
        3,
        0,
        "Landscape5",
        "Landscape 5",
        "Stress-test placeholder Landscape card (L5).",
        "\xE2\x80\xA2 [Placeholder] +4 max HP.",
        "land5_card_face.png",
        "land5_land.png",
        "land5_land_build.png",
        "land5_land_glow.png",
        nullptr,
        nullptr,
        nullptr,
        -1,
        -1,
        -1,
        false,
        true,
    },
    {
        SPECIAL_1_ID,
        CARD_TYPE_SPECIAL,
        BACKIND_SPECIAL,
        MEADOW_CARD_ID,
        OBJ_O_NOT_ROAD,
        RIVER_CARD_ID,
        2,
        0,
        "SpecialTile1",
        "Special Tile 1",
        "Stress-test placeholder Special card (S1).",
        "\xE2\x80\xA2 [Placeholder] +6 max HP.",
        "spec1_card_face.png",
        "spec1_land.png",
        "spec1_land_build.png",
        "spec1_land_glow.png",
        nullptr,
        nullptr,
        nullptr,
        -1,
        -1,
        -1,
        false,
        true,
    },
    {
        SPECIAL_2_ID,
        CARD_TYPE_SPECIAL,
        BACKIND_SPECIAL,
        MEADOW_CARD_ID,
        OBJ_O_NOT_ROAD,
        RIVER_CARD_ID,
        2,
        0,
        "SpecialTile2",
        "Special Tile 2",
        "Stress-test placeholder Special card (S2).",
        "\xE2\x80\xA2 [Placeholder] +6 max HP.",
        "spec2_card_face.png",
        "spec2_land.png",
        "spec2_land_build.png",
        "spec2_land_glow.png",
        nullptr,
        nullptr,
        nullptr,
        -1,
        -1,
        -1,
        false,
        true,
    },
};

constexpr int CUSTOM_CARD_COUNT  = static_cast<int>(sizeof(g_CustomCards) / sizeof(g_CustomCards[0]));
constexpr int CUSTOM_CARD_MIN_ID = LANDSCAPE_PLACEHOLDER_ID;
constexpr int CUSTOM_CARD_MAX_ID = SPECIAL_2_ID;

// CallbackCore exports
using FNCoreReady = bool(*)();
using FNPatchCallback = int(*)(void* codeEvent, void* rawCCAttr);
using FNInstallPatch = void(*)(FNPatchCallback);

struct CallbackCoreAttributes {
    int call;
};
constexpr int CC_CALL_CANCELLED = 0;

YYTKPlugin* g_PluginObject = nullptr;
FNInstallPatch pInstallPrePatch = nullptr;
FNInstallPatch pInstallPostPatch = nullptr;

// Runtime state (main thread only after CoreReady)
bool g_MainInitAttempted   = false;
bool g_AssetsLoaded        = false;
bool g_HooksInstalled      = false;
int  g_OrigCardFaceCount   = 64;
int  g_OrigCampListSize    = -1;
int  g_OrigCardDeckSize    = -1;
int  g_OrigStatBuildCardListSize = -1;
int  g_MaxVisiblePerRow    = 8;
bool g_PrevHotkeyDown[CUSTOM_CARD_COUNT] = {};
int  g_LastHeroRoadActive  = -1;
bool g_SeededCurrentCardBag = false;
bool g_LoggedFirstShuffle   = false;
int  g_MegaNormalSpr        = -1;
int  g_MegaBuildSpr         = -1;
int  g_MegaGlowSpr          = -1;
std::unordered_set<int> g_MegaTileIds;
std::unordered_map<int, double> g_MegaFlashAlpha;
double g_AppliedFlatHpBonus = 0.0;

// Horizontal scrollbar state for the 5 Deck Building Menu rows
// (0=Road, 1=Roadside, 2=Landscape, 3=Special left, 4=Golden right)
constexpr int DECK_ROW_COUNT = 5;
struct DeckRowScrollState {
    std::vector<double> cardIds;
    double baseX = 67.0;
    double rowY = 98.0;
    double dxStep = 46.0;
    int visibleSlots = 8;
    int scrollOffset = 0;
    bool initialized = false;
};

DeckRowScrollState g_DeckRows[DECK_ROW_COUNT];
int g_DragScrollRow = -1;

// Pending state for single-frame card placement / hover
std::unordered_set<int> g_PreSwapTiles;
bool g_SwappedHandCard              = false;
int  g_SwappedHandOrigId            = -1;
int  g_SwappedHandTmpId             = -1;
bool g_SwappedMouseCard             = false;
const CustomCardDef* g_SwappedDef   = nullptr;
CInstance* g_MouseCardInst          = nullptr;

// Original YYC script pointers
PFUNC_YYGMLScript OrigTextsAll         = nullptr;
PFUNC_YYGMLScript OrigCardName         = nullptr;
PFUNC_YYGMLScript OrigGoodTile         = nullptr;
PFUNC_YYGMLScript OrigTileAppear       = nullptr;
PFUNC_YYGMLScript OrigMountlightCheck  = nullptr;
PFUNC_YYGMLScript OrigCardDeckShuffle  = nullptr;
PFUNC_YYGMLScript OrigCalcDeck         = nullptr;
PFUNC_YYGMLScript OrigSaveGame         = nullptr;
PFUNC_YYGMLScript OrigSndCrd           = nullptr;
PFUNC_YYGMLScript OrigGetTileNormal    = nullptr;
PFUNC_YYGMLScript OrigGetTileChebe     = nullptr;
PFUNC_YYGMLScript OrigGetTileGlow      = nullptr;
PFUNC_YYGMLScript OrigHPmax            = nullptr;
PFUNC_YYGMLScript OrigHeroQuickHeal    = nullptr;

using FNYYErrorShowDialog = void(__cdecl*)(const char* msg, int bFatal, int a3);
FNYYErrorShowDialog OrigYYErrorShowDialog = nullptr;

void __cdecl HookYYErrorShowDialog(const char* msg, int bFatal, int a3) {
    YYTK::Log(CLR_RED, "GML YYError_ShowDialog (fatal=%d, a3=%d): %s", bFatal, a3, msg ? msg : "<null>");
    if (OrigYYErrorShowDialog) {
        OrigYYErrorShowDialog(msg, bFatal, a3);
    }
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

bool IsPaddingCardId(int cid) {
    return g_OrigCardFaceCount > 0 &&
           cid >= g_OrigCardFaceCount &&
           cid < CUSTOM_CARD_MIN_ID &&
           FindCustomCard(cid) == nullptr;
}

int DeckMenuRowIndexForCardType(int ctype) {
    switch (ctype) {
        case CARD_TYPE_ROAD:      return 0;
        case CARD_TYPE_ROADSIDE:  return 1;
        case CARD_TYPE_LANDSCAPE: return 2;
        case CARD_TYPE_SPECIAL:   return 3;
        case 4:                   return 4;
        default:                  return -1;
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
        if (def.isTransformedOnly || !def.configSection) {
            def.inDeck = false;
            continue;
        }
        int val = GetPrivateProfileIntA(def.configSection, "in_deck", -1, path);
        if (val == -1) {
            def.inDeck = true;
            WritePrivateProfileStringA(def.configSection, "in_deck", "1", path);
        } else {
            def.inDeck = (val != 0);
        }
    }
    int maxVis = GetPrivateProfileIntA("DeckMenu", "max_visible_per_row", -1, path);
    if (maxVis == -1) {
        g_MaxVisiblePerRow = 8;
        WritePrivateProfileStringA("DeckMenu", "max_visible_per_row", "8", path);
    } else {
        if (maxVis < 5) maxVis = 5;
        if (maxVis > 9) maxVis = 9;
        g_MaxVisiblePerRow = maxVis;
    }
}

void SaveConfig() {
    char path[MAX_PATH];
    GetConfigPath(path, sizeof(path));
    for (const auto& def : g_CustomCards) {
        if (def.isTransformedOnly || !def.configSection) continue;
        WritePrivateProfileStringA(def.configSection, "in_deck", def.inDeck ? "1" : "0", path);
    }
    char numBuf[16];
    snprintf(numBuf, sizeof(numBuf), "%d", g_MaxVisiblePerRow);
    WritePrivateProfileStringA("DeckMenu", "max_visible_per_row", numBuf, path);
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
    YYTK::CallBuiltin("array_set", {arr, RValue::FromDouble(0.0), YYTK::MakeString(def.name)});
    YYTK::CallBuiltin("array_set", {arr, RValue::FromDouble(1.0), YYTK::MakeString(def.flavor)});
    YYTK::CallBuiltin("array_set", {arr, RValue::FromDouble(2.0), YYTK::MakeString(def.effectsUtf8)});
    YYTK::CallBuiltin("array_set", {arr, RValue::FromDouble(3.0), YYTK::MakeString("")});
    return arr;
}

void ApplyCardFieldsToInstance(CInstance* inst, const CustomCardDef& def) {
    if (!inst) return;
    RValue textArr = BuildCardTextArray(def);
    YYTK::SetInstVar(inst, "name", YYTK::MakeString(def.name));
    YYTK::SetInstVar(inst, "text", textArr);
    YYTK::SetInstVar(inst, "backind", RValue::FromDouble(static_cast<double>(def.backind)));
    YYTK::SetInstVar(inst, "card_type", RValue::FromDouble(static_cast<double>(def.cardType)));
}

void ApplyCardFieldsToTileId(double tileId, const CustomCardDef& def) {
    if (tileId <= 0.0) return;
    RValue textArr = BuildCardTextArray(def);
    YYTK::SetInstVar(tileId, "name", YYTK::MakeString(def.name));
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
    double campList = YYTK::GetGlobalVar("camp_list").AsDouble(-1.0);
    if (!DsListExists(campList)) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(campList)}).AsInt(-1);
    if (sz < 0) return;
    if (g_OrigCampListSize < 0 && sz > 0) {
        g_OrigCampListSize = sz;
        YYTK::Log(CLR_AQUA, "Vanilla camp_list size = %d", sz);
    }
    while (sz <= CUSTOM_CARD_MAX_ID) {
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
    double deckList = YYTK::GetGlobalVar("card_deck").AsDouble(-1.0);
    if (!DsListExists(deckList)) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckList)}).AsInt(-1);
    if (sz < 0) return;
    if (g_OrigCardDeckSize < 0 && sz > 0) {
        g_OrigCardDeckSize = sz;
        YYTK::Log(CLR_AQUA, "Vanilla card_deck size = %d", sz);
    }
    while (sz <= CUSTOM_CARD_MAX_ID) {
        YYTK::CallBuiltin("ds_list_add", {RValue::FromDouble(deckList), RValue::FromDouble(0.0)});
        ++sz;
    }
    for (int pid = g_OrigCardFaceCount; pid < CUSTOM_CARD_MIN_ID; ++pid) {
        YYTK::CallBuiltin("ds_list_replace", {
            RValue::FromDouble(deckList),
            RValue::FromDouble(static_cast<double>(pid)),
            RValue::FromDouble(0.0)
        });
    }
}

void RestoreCardDeckOriginalSize() {
    if (g_OrigCardDeckSize <= 0) return;
    double deckList = YYTK::GetGlobalVar("card_deck").AsDouble(-1.0);
    if (!DsListExists(deckList)) return;
    for (int guard = 0; guard < 256; ++guard) {
        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckList)}).AsInt(-1);
        if (sz <= g_OrigCardDeckSize) break;
        YYTK::CallBuiltin("ds_list_delete", {RValue::FromDouble(deckList), RValue::FromDouble(static_cast<double>(sz - 1))});
    }
}

void EnsureStatBuildCardListCoversCustomCards() {
    double statList = YYTK::GetGlobalVar("stat_build_card_list").AsDouble(-1.0);
    if (!DsListExists(statList)) return;
    int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(statList)}).AsInt(-1);
    if (sz < 0) return;
    if (g_OrigStatBuildCardListSize < 0 && sz > 0) {
        g_OrigStatBuildCardListSize = sz;
        YYTK::Log(CLR_AQUA, "Vanilla stat_build_card_list size = %d", sz);
    }
    while (sz <= CUSTOM_CARD_MAX_ID) {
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
        bool enabled = (!def.isTransformedOnly) && def.inDeck;
        YYTK::CallBuiltin("ds_list_replace", {
            RValue::FromDouble(deckList),
            RValue::FromDouble(static_cast<double>(def.id)),
            RValue::FromDouble(enabled ? 1.0 : 0.0)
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
    for (int pid = g_OrigCardFaceCount; pid < CUSTOM_CARD_MIN_ID; ++pid) {
        DsListRemoveAllCard(listId, pid);
    }
}

// ---------------------------------------------------------------------------
// Sprite loading & merging
// ---------------------------------------------------------------------------
bool BatchMergeCustomFrames(int targetSpr, const char* blankName, const char* CustomCardDef::*fileField) {
    char assetPath[MAX_PATH];
    char blankPath[MAX_PATH];
    snprintf(blankPath, sizeof(blankPath), "%s\\Assets\\CustomCard\\%s", YYTK::g_ExeDir, blankName);

    int curCount = YYTK::CallBuiltin("sprite_get_number", {RValue::FromDouble(static_cast<double>(targetSpr))}).AsInt(-1);
    if (curCount <= 0) {
        YYTK::Log(CLR_RED, "sprite_get_number(%d) failed (%d)", targetSpr, curCount);
        return false;
    }

    if (curCount > CUSTOM_CARD_MAX_ID) {
        YYTK::Log(CLR_YELLOW, "Sprite %d already has %d frames (> %d); skipping batch merge.", targetSpr, curCount, CUSTOM_CARD_MAX_ID);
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
    for (const auto& def : g_CustomCards) {
        const char* fileName = def.*fileField;
        if (!fileName) continue;
        if (curCount > def.id) continue;

        while (curCount < def.id) {
            if (blankSpr < 0) {
                blankSpr = YYTK::CallBuiltin("sprite_add", {
                    YYTK::MakeString(blankPath),
                    RValue::FromDouble(1.0),
                    RValue::FromBool(false),
                    RValue::FromBool(false),
                    RValue::FromDouble(0.0),
                    RValue::FromDouble(0.0)
                }).AsInt(-1);
                if (blankSpr < 0) {
                    YYTK::Log(CLR_RED, "Failed to load blank padding sprite: %s", blankPath);
                    YYTK::CallBuiltin("sprite_delete", {RValue::FromDouble(static_cast<double>(dupSpr))});
                    return false;
                }
            }
            YYTK::CallBuiltin("sprite_merge", {
                RValue::FromDouble(static_cast<double>(dupSpr)),
                RValue::FromDouble(static_cast<double>(blankSpr))
            });
            ++curCount;
        }

        snprintf(assetPath, sizeof(assetPath), "%s\\Assets\\CustomCard\\%s", YYTK::g_ExeDir, fileName);
        int customSpr = YYTK::CallBuiltin("sprite_add", {
            YYTK::MakeString(assetPath),
            RValue::FromDouble(1.0),
            RValue::FromBool(false),
            RValue::FromBool(false),
            RValue::FromDouble(0.0),
            RValue::FromDouble(0.0)
        }).AsInt(-1);
        if (customSpr < 0) {
            YYTK::Log(CLR_RED, "Failed to load sprite: %s", assetPath);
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
    YYTK::Log(CLR_GREEN, "Batched merge onto sprite %d -> frames=%d (target=%d)", targetSpr, afterCount, CUSTOM_CARD_MAX_ID);
    return afterCount > CUSTOM_CARD_MAX_ID;
}

int LoadStripSprite(const char* fileName, int frames, double xorig, double yorig) {
    if (!fileName) return -1;
    char assetPath[MAX_PATH];
    snprintf(assetPath, sizeof(assetPath), "%s\\Assets\\CustomCard\\%s", YYTK::g_ExeDir, fileName);

    int spr = YYTK::CallBuiltin("sprite_add", {
        YYTK::MakeString(assetPath),
        RValue::FromDouble(static_cast<double>(frames)),
        RValue::FromBool(false),
        RValue::FromBool(false),
        RValue::FromDouble(xorig),
        RValue::FromDouble(yorig)
    }).AsInt(-1);
    if (spr < 0) {
        YYTK::Log(CLR_RED, "Failed to load multi-frame strip: %s", assetPath);
        return -1;
    }

    int actualFrames = YYTK::CallBuiltin("sprite_get_number", {RValue::FromDouble(static_cast<double>(spr))}).AsInt(-1);
    if (actualFrames != frames) {
        YYTK::Log(CLR_RED, "Unexpected frame count for %s: got %d, expected %d", fileName, actualFrames, frames);
        return -1;
    }
    YYTK::Log(CLR_GREEN, "Loaded road strip %s -> spr=%d (frames=%d)", fileName, spr, actualFrames);
    return spr;
}

void LoadCustomSprites() {
    if (g_AssetsLoaded) return;
    int origFace = YYTK::CallBuiltin("sprite_get_number", {RValue::FromDouble(static_cast<double>(SPR_S_CARD_FACE))}).AsInt(-1);
    if (origFace > 0 && origFace < CUSTOM_CARD_MIN_ID) {
        g_OrigCardFaceCount = origFace;
    }
    YYTK::Log(CLR_AQUA, "Vanilla s_card_face frame count = %d", origFace);

    bool allOk = true;
    if (!BatchMergeCustomFrames(SPR_S_CARD_FACE,   "blank_29x29.png", &CustomCardDef::faceFile))  allOk = false;
    if (!BatchMergeCustomFrames(SPR_S_LANDS,       "blank_25x35.png", &CustomCardDef::landFile))  allOk = false;
    if (!BatchMergeCustomFrames(SPR_S_LANDS_BUILD, "blank_25x35.png", &CustomCardDef::buildFile)) allOk = false;
    if (!BatchMergeCustomFrames(SPR_S_LANDS_GLOW,  "blank_25x35.png", &CustomCardDef::glowFile))  allOk = false;

    for (auto& def : g_CustomCards) {
        if (def.roadNormalFile) {
            def.roadNormalSpr = LoadStripSprite(def.roadNormalFile, 6, 0.0, 0.0);
            if (def.roadNormalSpr < 0) allOk = false;
        }
        if (def.roadBuildFile) {
            def.roadBuildSpr = LoadStripSprite(def.roadBuildFile, 6, 0.0, 0.0);
            if (def.roadBuildSpr < 0) allOk = false;
        }
        if (def.roadGlowFile) {
            def.roadGlowSpr = LoadStripSprite(def.roadGlowFile, 6, 0.0, 0.0);
            if (def.roadGlowSpr < 0) allOk = false;
        }
    }

    g_MegaNormalSpr = LoadStripSprite("mega_feature_9frames.png", 9, 0.0, 10.0);
    g_MegaBuildSpr  = LoadStripSprite("mega_feature_build_9frames.png", 9, 0.0, 10.0);
    g_MegaGlowSpr   = LoadStripSprite("mega_feature_glow_9frames.png", 9, 0.0, 10.0);
    if (g_MegaNormalSpr < 0 || g_MegaBuildSpr < 0 || g_MegaGlowSpr < 0) {
        allOk = false;
    }

    g_AssetsLoaded = allOk;
}

// ---------------------------------------------------------------------------
// Gameplay & Tile Helpers
// ---------------------------------------------------------------------------
void ApplyCustomTileVars(double tid, const CustomCardDef& def) {
    if (tid <= 0.0) return;
    int glowSpr = (def.roadGlowSpr >= 0) ? def.roadGlowSpr : SPR_S_LANDS_GLOW;
    YYTK::SetInstVar(tid, "road_index", RValue::FromDouble(static_cast<double>(def.id)));
    YYTK::SetInstVar(tid, "img",        RValue::FromDouble(static_cast<double>(def.id)));
    YYTK::SetInstVar(tid, "spr_glow",   RValue::FromDouble(static_cast<double>(glowSpr)));
    if (YYTK::GetInstVar(tid, "transform").AsInt(-1) == def.swapPlaceId) {
        YYTK::SetInstVar(tid, "transform", RValue::FromDouble(static_cast<double>(def.id)));
    }
    if (def.cardType == CARD_TYPE_ROAD) {
        YYTK::SetInstVar(tid, "roaddraw",     RValue::FromDouble(-1.0));
        YYTK::SetInstVar(tid, "sprite_index", RValue::FromDouble(static_cast<double>(SPR_S_LANDS)));
    } else if (def.id != MEGA_FEATURE_ID) {
        YYTK::SetInstVar(tid, "sprite_index", RValue::FromDouble(static_cast<double>(SPR_S_LANDS)));
    }
    ApplyCardFieldsToTileId(tid, def);
}
void TriggerQuickHeal(CInstance* caller, double amount) {
    if (!OrigHeroQuickHeal || amount <= 0.0) return;
    CInstance* targetInst = caller ? caller : YYTK::GlobalInst();
    if (!targetInst) return;
    RValue arg = RValue::FromDouble(amount);
    RValue* argPtr = &arg;
    RValue res;
    OrigHeroQuickHeal(targetInst, targetInst, &res, 1, &argPtr);
}

struct BoardTile {
    double tid;
    int ridx;
    int state;
    double x;
    double y;
    int gx;
    int gy;
};

long long TileGridKey(int gx, int gy) {
    return (static_cast<long long>(gx) << 32) | static_cast<unsigned int>(gy);
}

std::vector<BoardTile> CollectBoardTiles(bool includeRoad, bool includeNotRoad) {
    std::vector<BoardTile> tiles;
    std::unordered_set<int> seenIds;
    double x0 = 0.0;
    double y0 = 0.0;
    bool hasAnchor = false;

    auto collectObj = [&](int objId) {
        int cnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(objId))}).AsInt(0);
        for (int i = 0; i < cnt; ++i) {
            double tid = YYTK::CallBuiltin("instance_find", {
                RValue::FromDouble(static_cast<double>(objId)),
                RValue::FromDouble(static_cast<double>(i))
            }).AsDouble(-1.0);
            if (tid <= 0.0) continue;
            int intTid = static_cast<int>(tid);
            if (!seenIds.insert(intTid).second) continue;
            double tx = YYTK::GetInstVar(tid, "x").AsDouble(0.0);
            double ty = YYTK::GetInstVar(tid, "y").AsDouble(0.0);
            if (!hasAnchor) {
                x0 = tx;
                y0 = ty;
                hasAnchor = true;
            }
            BoardTile bt{};
            bt.tid   = tid;
            bt.ridx  = YYTK::GetInstVar(tid, "road_index").AsInt(-999);
            bt.state = YYTK::GetInstVar(tid, "state").AsInt(0);
            bt.x     = tx;
            bt.y     = ty;
            bt.gx    = static_cast<int>(lround((tx - x0) / 25.0));
            bt.gy    = static_cast<int>(lround((ty - y0) / 25.0));
            tiles.push_back(bt);
        }
    };

    if (includeNotRoad) collectObj(OBJ_O_NOT_ROAD);
    if (includeRoad)    collectObj(OBJ_O_ROAD);
    return tiles;
}

// Forward-declare stat recalculation hooks used when a 3x3 Mega Feature forms
RValue* __cdecl HookMountlightCheck(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);

bool CheckAndFormMegaFeatures(CInstance* caller) {
    std::vector<BoardTile> notRoads = CollectBoardTiles(false, true);
    if (notRoads.size() < 9) return false;

    const CustomCardDef* megaDef = FindCustomCard(MEGA_FEATURE_ID);
    if (!megaDef) return false;

    std::unordered_map<long long, BoardTile> clusterMap;
    std::vector<std::pair<int, int>> coords;
    for (const auto& t : notRoads) {
        if (t.ridx != CLUSTER_CARD_ID) continue;
        clusterMap[TileGridKey(t.gx, t.gy)] = t;
        coords.emplace_back(t.gy, t.gx);
    }
    if (clusterMap.size() < 9) return false;

    std::sort(coords.begin(), coords.end());
    std::unordered_set<long long> claimed;
    bool formed = false;

    for (const auto& c : coords) {
        int by = c.first;
        int bx = c.second;

        bool allMatch = true;
        for (int dy = 0; dy < 3 && allMatch; ++dy) {
            for (int dx = 0; dx < 3; ++dx) {
                long long key = TileGridKey(bx + dx, by + dy);
                if (clusterMap.find(key) == clusterMap.end() || claimed.find(key) != claimed.end()) {
                    allMatch = false;
                    break;
                }
            }
        }
        if (!allMatch) continue;

        double anchorX = 0.0;
        double anchorY = 0.0;
        for (int dy = 0; dy < 3; ++dy) {
            for (int dx = 0; dx < 3; ++dx) {
                long long key = TileGridKey(bx + dx, by + dy);
                claimed.insert(key);
                const BoardTile& bt = clusterMap[key];
                if (dx == 0 && dy == 0) {
                    anchorX = bt.x;
                    anchorY = bt.y;
                }

                int sliceIdx = dy * 3 + dx;
                YYTK::SetInstVar(bt.tid, "road_index", RValue::FromDouble(static_cast<double>(MEGA_FEATURE_ID)));
                YYTK::SetInstVar(bt.tid, "img",        RValue::FromDouble(static_cast<double>(MEGA_FEATURE_ID)));
                YYTK::SetInstVar(bt.tid, "transform",  RValue::FromDouble(static_cast<double>(MEGA_FEATURE_ID)));
                YYTK::SetInstVar(bt.tid, "state",      RValue::FromDouble(static_cast<double>(sliceIdx)));
                YYTK::SetInstVar(bt.tid, "spr_glow",   RValue::FromDouble(static_cast<double>(SPR_S_LANDS_GLOW)));
                YYTK::SetInstVar(bt.tid, "sprite_index", RValue::FromDouble(static_cast<double>(SPR_S_LANDS)));
                ApplyCardFieldsToTileId(bt.tid, *megaDef);
                g_MegaTileIds.insert(static_cast<int>(bt.tid));
                g_MegaFlashAlpha[static_cast<int>(bt.tid)] = 1.0;
            }
        }
        formed = true;
        YYTK::Log(CLR_GOLD, "Formed 3x3 Mega Feature at grid (%d, %d) (px %.0f, %.0f) from 9 Cluster Tiles.", bx, by, anchorX, anchorY);
    }

    if (formed) {
        CInstance* target = caller ? caller : YYTK::GlobalInst();
        if (target) {
            RValue dummy;
            HookMountlightCheck(target, target, &dummy, 0, nullptr);
            if (OrigHPmax) {
                OrigHPmax(target, target, &dummy, 0, nullptr);
            }
        }
    }
    return formed;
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
                RValue nameVal = YYTK::MakeString(def->name);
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

RValue* __cdecl HookGetTileNormal(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 1 && args && args[0]) {
        const CustomCardDef* def = FindCustomCard(args[0]->AsInt(-1));
        if (def && def->roadNormalSpr >= 0) {
            if (result) *result = RValue::FromDouble(static_cast<double>(def->roadNormalSpr));
            return result;
        }
    }
    return OrigGetTileNormal(self, other, result, argc, args);
}

RValue* __cdecl HookGetTileChebe(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 1 && args && args[0]) {
        const CustomCardDef* def = FindCustomCard(args[0]->AsInt(-1));
        if (def && def->roadBuildSpr >= 0) {
            if (result) *result = RValue::FromDouble(static_cast<double>(def->roadBuildSpr));
            return result;
        }
    }
    return OrigGetTileChebe(self, other, result, argc, args);
}

RValue* __cdecl HookGetTileGlow(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    if (argc >= 1 && args && args[0]) {
        const CustomCardDef* def = FindCustomCard(args[0]->AsInt(-1));
        if (def && def->roadGlowSpr >= 0) {
            if (result) *result = RValue::FromDouble(static_cast<double>(def->roadGlowSpr));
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

RValue* __cdecl HookMountlightCheck(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    RValue* ret = OrigMountlightCheck(self, other, result, argc, args);

    if (YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0) <= 0) {
        return ret;
    }

    std::vector<BoardTile> tiles = CollectBoardTiles(true, true);

    std::unordered_map<long long, int> ridxMap;
    ridxMap.reserve(tiles.size() * 2 + 1);
    for (const auto& t : tiles) {
        ridxMap[TileGridKey(t.gx, t.gy)] = t.ridx;
    }

    double addHp      = 0.0;
    double addMag     = 0.0;
    double addHeal    = 0.0;
    double addFoeSlow = 0.0;
    double addXp      = 0.0;

    // TEMPLATE: Passive / global stat modifiers contributed per placed tile.
    for (const auto& t : tiles) {
        if (t.ridx == LANDSCAPE_PLACEHOLDER_ID) {
            int rivers = 0;
            const int dirs[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
            for (const auto& d : dirs) {
                auto it = ridxMap.find(TileGridKey(t.gx + d[0], t.gy + d[1]));
                if (it != ridxMap.end() && it->second == RIVER_CARD_ID) ++rivers;
            }

            int mult = 1 << (rivers > 4 ? 4 : rivers);
            addHp   += 10.0 * mult;
            addMag  += 1.0  * mult;
            addHeal += 2.0  * mult;
        } else if (t.ridx == ROAD_PLACEHOLDER_ID) {
            addFoeSlow += 0.02;
            addXp      += 1.0;
        } else if (t.ridx == CLUSTER_CARD_ID) {
            addHp += 5.0;
        } else if (t.ridx == MEGA_FEATURE_ID) {
            g_MegaTileIds.insert(static_cast<int>(t.tid));
            // Count bonus once per 3x3 Mega Feature via its center tile (state == 4).
            if (t.state == 4) {
                addHp   += 150.0;
                addMag  += 10.0;
                addHeal += 12.0;
            }
        } else if (t.ridx >= LANDSCAPE_2_ID && t.ridx <= LANDSCAPE_5_ID) {
            addHp += 4.0;
        } else if (t.ridx == SPECIAL_1_ID || t.ridx == SPECIAL_2_ID) {
            addHp += 6.0;
        }
    }

    // OrigMountlightCheck resets ATTmagbonus, meadow_heal, XPbonus to 0.0 and ATTSPDfoe_oasis to 1.0,
    // while HPbonus is a percentage multiplier so flat Max HP is added via global.supl_38_bonusHP.
    if (addMag > 0.0) {
        YYTK::SetGlobalVar("ATTmagbonus", RValue::FromDouble(YYTK::GetGlobalVar("ATTmagbonus").AsDouble(0.0) + addMag));
    }
    if (addHeal > 0.0) {
        YYTK::SetGlobalVar("meadow_heal", RValue::FromDouble(YYTK::GetGlobalVar("meadow_heal").AsDouble(0.0) + addHeal));
    }
    if (addXp > 0.0) {
        YYTK::SetGlobalVar("XPbonus", RValue::FromDouble(YYTK::GetGlobalVar("XPbonus").AsDouble(0.0) + addXp));
    }
    if (addFoeSlow > 0.0) {
        double curSpd = YYTK::GetGlobalVar("ATTSPDfoe_oasis").AsDouble(1.0);
        double newSpd = curSpd - addFoeSlow;
        if (newSpd < 0.25) newSpd = 0.25;
        YYTK::SetGlobalVar("ATTSPDfoe_oasis", RValue::FromDouble(newSpd));
    }

    double dHp = addHp - g_AppliedFlatHpBonus;
    if (fabs(dHp) > 1e-6) {
        double newSupl = YYTK::GetGlobalVar("supl_38_bonusHP").AsDouble(0.0) + dHp;
        YYTK::SetGlobalVar("supl_38_bonusHP", RValue::FromDouble(newSupl));
        g_AppliedFlatHpBonus = addHp;
        if (OrigHPmax) {
            CInstance* target = self ? self : YYTK::GlobalInst();
            if (target) {
                RValue dummy;
                OrigHPmax(target, target, &dummy, 0, nullptr);
            }
        }
        double curMax = YYTK::GetGlobalVar("HPmax").AsDouble(0.0);
        YYTK::Log(CLR_AQUA, "Custom flat HP bonus: total=+%.0f (supl_38_bonusHP=%.0f, HPmax=%.0f).",
                  g_AppliedFlatHpBonus, newSupl, curMax);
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
            YYTK::Log(CLR_AQUA, "Added %d %s copies to _card_list (bag size=%d).", def.deckWeight, def.name, bagSz);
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
    RValue* ret = OrigCalcDeck(self, other, result, argc, args);

    if (self) {
        double nonEx = YYTK::GetInstVar(self, "cards_nonexistent").AsDouble(-1.0);
        if (DsListExists(nonEx)) {
            for (int pid = g_OrigCardFaceCount; pid < CUSTOM_CARD_MIN_ID; ++pid) {
                DsListEnsureContains(nonEx, pid);
            }
            for (const auto& def : g_CustomCards) {
                if (def.isTransformedOnly) {
                    DsListEnsureContains(nonEx, def.id);
                }
            }
        }
    }
    return ret;
}

RValue* __cdecl HookSaveGame(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args) {
    RestoreStatBuildCardListOriginalSize();
    RestoreCardDeckOriginalSize();
    RestoreCampListOriginalSize();

    SaveConfig();
    RValue* ret = OrigSaveGame(self, other, result, argc, args);

    EnsureCampListCoversCustomCards();
    EnsureStatBuildCardListCoversCustomCards();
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
// Camp Deck Builder & Horizontal Scrollbar Helpers
// ---------------------------------------------------------------------------
void ResetDeckRowScrollState() {
    for (auto& r : g_DeckRows) {
        r.cardIds.clear();
        r.initialized = false;
        r.scrollOffset = 0;
    }
    g_DragScrollRow = -1;
}

void ApplyDeckRowScrollPositions() {
    for (auto& row : g_DeckRows) {
        if (!row.initialized) continue;
        int total = static_cast<int>(row.cardIds.size());
        if (total <= row.visibleSlots) continue;

        int maxScroll = total - row.visibleSlots;
        if (row.scrollOffset < 0) row.scrollOffset = 0;
        if (row.scrollOffset > maxScroll) row.scrollOffset = maxScroll;

        for (int i = 0; i < total; ++i) {
            double cid = row.cardIds[i];
            if (YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(cid)}).AsDouble() < 0.5) continue;

            if (i >= row.scrollOffset && i < row.scrollOffset + row.visibleSlots) {
                double tx = row.baseX + static_cast<double>(i - row.scrollOffset) * row.dxStep;
                YYTK::SetInstVar(cid, "visible", RValue::FromDouble(1.0));
                YYTK::SetInstVar(cid, "x", RValue::FromDouble(tx));
                YYTK::SetInstVar(cid, "y", RValue::FromDouble(row.rowY));
                YYTK::SetInstVar(cid, "xx", RValue::FromDouble(tx));
                YYTK::SetInstVar(cid, "yy", RValue::FromDouble(row.rowY));
            } else {
                YYTK::SetInstVar(cid, "visible", RValue::FromDouble(0.0));
                YYTK::SetInstVar(cid, "x", RValue::FromDouble(-500.0));
                YYTK::SetInstVar(cid, "y", RValue::FromDouble(row.rowY));
                YYTK::SetInstVar(cid, "xx", RValue::FromDouble(-500.0));
                YYTK::SetInstVar(cid, "yy", RValue::FromDouble(row.rowY));
            }
        }
    }
}

void CaptureDeckMenuRows() {
    ResetDeckRowScrollState();
    int count = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD))}).AsInt(0);
    if (count <= 0) return;

    struct CardPos {
        double instId;
        double xx;
        double yy;
        int cid;
    };
    std::vector<CardPos> rowCards[DECK_ROW_COUNT];

    for (int i = 0; i < count; ++i) {
        double instId = YYTK::CallBuiltin("instance_find", {
            RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD)),
            RValue::FromDouble(static_cast<double>(i))
        }).AsDouble(-1.0);
        if (instId <= 0.0) continue;

        int ctype = YYTK::GetInstVar(instId, "card_type").AsInt(-1);
        int rowIdx = DeckMenuRowIndexForCardType(ctype);
        if (rowIdx < 0 || rowIdx >= DECK_ROW_COUNT) continue;

        double xx = YYTK::GetInstVar(instId, "xx").AsDouble(-1.0);
        double yy = YYTK::GetInstVar(instId, "yy").AsDouble(-1.0);
        if (xx < 0.0) xx = YYTK::GetInstVar(instId, "x").AsDouble(0.0);
        if (yy < 0.0) yy = YYTK::GetInstVar(instId, "y").AsDouble(0.0);
        int cid = YYTK::GetInstVar(instId, "card_index").AsInt(-1);
        rowCards[rowIdx].push_back({instId, xx, yy, cid});
    }

    for (int r = 0; r < DECK_ROW_COUNT; ++r) {
        auto& vec = rowCards[r];
        if (vec.empty()) continue;

        std::sort(vec.begin(), vec.end(), [](const CardPos& a, const CardPos& b) {
            if (fabs(a.xx - b.xx) > 1.0) return a.xx < b.xx;
            return a.cid < b.cid;
        });

        DeckRowScrollState& dst = g_DeckRows[r];
        dst.baseX = vec.front().xx;
        dst.rowY  = vec.front().yy;

        double minStep = 1e9;
        for (size_t i = 1; i < vec.size(); ++i) {
            double d = vec[i].xx - vec[i - 1].xx;
            if (d > 20.0 && d < 80.0 && d < minStep) {
                minStep = d;
            }
        }
        dst.dxStep = (minStep < 100.0) ? minStep : 46.0;
        if (r == 3) {
            dst.visibleSlots = 5;
        } else if (r == 4) {
            dst.visibleSlots = 4;
        } else {
            dst.visibleSlots = g_MaxVisiblePerRow;
        }
        dst.scrollOffset = 0;
        dst.cardIds.reserve(vec.size());
        for (const auto& cp : vec) {
            dst.cardIds.push_back(cp.instId);
        }
        dst.initialized = true;
    }

    ApplyDeckRowScrollPositions();
}

struct RowScrollLayout {
    double rowLeft = 0.0;
    double rowRight = 0.0;
    double cardTop = 0.0;
    double cardBottom = 0.0;
    double trackLeft = 0.0;
    double trackRight = 0.0;
    double trackY1 = 0.0;
    double trackY2 = 0.0;
    double leftBtnX1 = 0.0;
    double leftBtnY1 = 0.0;
    double leftBtnX2 = 0.0;
    double leftBtnY2 = 0.0;
    double rightBtnX1 = 0.0;
    double rightBtnY1 = 0.0;
    double rightBtnX2 = 0.0;
    double rightBtnY2 = 0.0;
    bool sidePaddles = true;
};

RowScrollLayout GetRowScrollLayout(const DeckRowScrollState& row, int rowIdx) {
    RowScrollLayout l;
    // s_card_rubashka is 41x58 with orig=(-2, 55), so card top is rowY-55 and bottom is rowY+3.
    l.rowLeft    = row.baseX + 2.0;
    l.rowRight   = row.baseX + static_cast<double>(row.visibleSlots - 1) * row.dxStep + 41.0;
    l.cardTop    = row.rowY - 55.0;
    l.cardBottom = row.rowY + 3.0;
    l.trackY1    = row.rowY + 3.0;
    l.trackY2    = row.rowY + 8.0;

    // Row 4A (Special left) and 4B (Golden right) sit side by side, so keep their controls inline beneath each sub-row.
    if (rowIdx < 3 && l.rowRight <= 440.0) {
        l.sidePaddles = true;
        l.trackLeft  = l.rowLeft;
        l.trackRight = l.rowRight;
        l.leftBtnX1  = l.rowRight + 6.0;
        l.leftBtnX2  = l.rowRight + 22.0;
        l.rightBtnX1 = l.rowRight + 24.0;
        l.rightBtnX2 = l.rowRight + 40.0;
        l.leftBtnY1  = row.rowY - 37.0;
        l.leftBtnY2  = row.rowY - 15.0;
        l.rightBtnY1 = l.leftBtnY1;
        l.rightBtnY2 = l.leftBtnY2;
    } else {
        l.sidePaddles = false;
        l.leftBtnX1  = l.rowLeft;
        l.leftBtnX2  = l.rowLeft + 10.0;
        l.rightBtnX2 = l.rowRight;
        l.rightBtnX1 = l.rowRight - 10.0;
        l.trackLeft  = l.leftBtnX2 + 2.0;
        l.trackRight = l.rightBtnX1 - 2.0;
        l.leftBtnY1  = l.trackY1;
        l.leftBtnY2  = l.trackY2;
        l.rightBtnY1 = l.trackY1;
        l.rightBtnY2 = l.trackY2;
    }
    return l;
}

bool PointInRect(double px, double py, double x1, double y1, double x2, double y2) {
    return px >= x1 && px <= x2 && py >= y1 && py <= y2;
}

void UpdateDeckRowScrollInput() {
    double mx = YYTK::CallBuiltin("device_mouse_x", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
    double my = YYTK::CallBuiltin("device_mouse_y", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
    bool wheelUp   = YYTK::CallBuiltin("mouse_wheel_up",   {}).AsDouble() > 0.5;
    bool wheelDown = YYTK::CallBuiltin("mouse_wheel_down", {}).AsDouble() > 0.5;
    bool mbPressed = YYTK::CallBuiltin("mouse_check_button_pressed", {RValue::FromDouble(1.0)}).AsDouble() > 0.5;
    bool mbHeld    = YYTK::CallBuiltin("mouse_check_button",         {RValue::FromDouble(1.0)}).AsDouble() > 0.5;

    if (!mbHeld) {
        g_DragScrollRow = -1;
    }

    for (int r = 0; r < DECK_ROW_COUNT; ++r) {
        DeckRowScrollState& row = g_DeckRows[r];
        if (!row.initialized) continue;
        int total = static_cast<int>(row.cardIds.size());
        if (total <= row.visibleSlots) continue;
        int maxScroll = total - row.visibleSlots;

        RowScrollLayout lay = GetRowScrollLayout(row, r);
        double hitRight = std::max(lay.rowRight, lay.rightBtnX2);

        if ((wheelUp || wheelDown) &&
            PointInRect(mx, my, lay.rowLeft - 6.0, row.rowY - 56.0, hitRight + 6.0, row.rowY + 10.0)) {
            if (wheelUp && row.scrollOffset > 0) --row.scrollOffset;
            if (wheelDown && row.scrollOffset < maxScroll) ++row.scrollOffset;
        }

        if (mbPressed) {
            if (PointInRect(mx, my, lay.leftBtnX1 - 1.0, lay.leftBtnY1 - 1.0, lay.leftBtnX2 + 1.0, lay.leftBtnY2 + 1.0)) {
                if (row.scrollOffset > 0) --row.scrollOffset;
            } else if (PointInRect(mx, my, lay.rightBtnX1 - 1.0, lay.rightBtnY1 - 1.0, lay.rightBtnX2 + 1.0, lay.rightBtnY2 + 1.0)) {
                if (row.scrollOffset < maxScroll) ++row.scrollOffset;
            } else if (PointInRect(mx, my, lay.trackLeft, lay.trackY1 - 2.0, lay.trackRight, lay.trackY2 + 2.0)) {
                g_DragScrollRow = r;
            }
        }

        if (g_DragScrollRow == r && mbHeld) {
            double trackW = std::max(1.0, lay.trackRight - lay.trackLeft);
            double t = (mx - lay.trackLeft) / trackW;
            if (t < 0.0) t = 0.0;
            if (t > 1.0) t = 1.0;
            row.scrollOffset = static_cast<int>(lround(t * static_cast<double>(maxScroll)));
            if (row.scrollOffset < 0) row.scrollOffset = 0;
            if (row.scrollOffset > maxScroll) row.scrollOffset = maxScroll;
        }
    }

    ApplyDeckRowScrollPositions();
}

void DrawDeckRowScrollbars() {
    bool anyScrollable = false;
    for (const auto& row : g_DeckRows) {
        if (row.initialized && static_cast<int>(row.cardIds.size()) > row.visibleSlots) {
            anyScrollable = true;
            break;
        }
    }
    if (!anyScrollable) return;

    RValue prevColor = YYTK::CallBuiltin("draw_get_color", {});
    RValue prevAlpha = YYTK::CallBuiltin("draw_get_alpha", {});
    double mx = YYTK::CallBuiltin("device_mouse_x", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
    double my = YYTK::CallBuiltin("device_mouse_y", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);

    const double colShadow     = GmlRgb(14, 10, 12);
    const double colBg         = GmlRgb(24, 18, 20);
    const double colBorderHi   = GmlRgb(118, 108, 102);
    const double colBorderLo   = GmlRgb(54, 46, 48);
    const double colPlate      = GmlRgb(46, 42, 46);
    const double colPlateHot   = GmlRgb(66, 58, 56);
    const double colThumb      = GmlRgb(182, 166, 138);
    const double colThumbTop   = GmlRgb(219, 202, 168);
    const double colThumbGrip  = GmlRgb(116, 100, 82);
    const double colThumbHi    = GmlRgb(246, 222, 162);
    const double colThumbHiTop = GmlRgb(255, 245, 210);
    const double colArrow      = GmlRgb(226, 208, 168);
    const double colArrowDim   = GmlRgb(88, 78, 74);
    const double colArrowHi    = GmlRgb(255, 242, 198);

    auto drawRect = [](double x1, double y1, double x2, double y2, bool outline, double col) {
        YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(col)});
        YYTK::CallBuiltin("draw_rectangle", {
            RValue::FromDouble(x1), RValue::FromDouble(y1),
            RValue::FromDouble(x2), RValue::FromDouble(y2),
            RValue::FromBool(outline)
        });
    };

    auto drawButton = [&](double x1, double y1, double x2, double y2, bool pointLeft, bool enabled, bool hot) {
        drawRect(x1 - 1.0, y1 - 1.0, x2 + 1.0, y2 + 1.0, false, colShadow);
        drawRect(x1, y1, x2, y2, false, (enabled && hot) ? colPlateHot : colPlate);
        drawRect(x1, y1, x2, y2, true, (enabled && hot) ? colThumbHi : colBorderLo);
        drawRect(x1, y1, x2 - 1.0, y1, false, (enabled && hot) ? colThumbHiTop : colBorderHi);
        drawRect(x1, y1, x1, y2 - 1.0, false, (enabled && hot) ? colThumbHi : colBorderHi);

        double chevCol = !enabled ? colArrowDim : (hot ? colArrowHi : colArrow);
        YYTK::CallBuiltin("draw_set_color", {RValue::FromDouble(chevCol)});
        double cy = (y1 + y2) * 0.5;
        double padX = (x2 - x1 >= 14.0) ? 5.0 : 2.0;
        double halfH = std::max(1.5, ((y2 - y1) * 0.5) - 5.0);
        if (x2 - x1 < 14.0) {
            halfH = 1.5;
        }
        if (pointLeft) {
            YYTK::CallBuiltin("draw_triangle", {
                RValue::FromDouble(x1 + padX - 1.0), RValue::FromDouble(cy),
                RValue::FromDouble(x2 - padX),       RValue::FromDouble(cy - halfH),
                RValue::FromDouble(x2 - padX),       RValue::FromDouble(cy + halfH),
                RValue::FromBool(false)
            });
        } else {
            YYTK::CallBuiltin("draw_triangle", {
                RValue::FromDouble(x2 - padX + 1.0), RValue::FromDouble(cy),
                RValue::FromDouble(x1 + padX),       RValue::FromDouble(cy - halfH),
                RValue::FromDouble(x1 + padX),       RValue::FromDouble(cy + halfH),
                RValue::FromBool(false)
            });
        }
    };

    YYTK::CallBuiltin("draw_set_alpha", {RValue::FromDouble(1.0)});

    for (int r = 0; r < DECK_ROW_COUNT; ++r) {
        const DeckRowScrollState& row = g_DeckRows[r];
        if (!row.initialized) continue;
        int total = static_cast<int>(row.cardIds.size());
        if (total <= row.visibleSlots) continue;
        int maxScroll = total - row.visibleSlots;

        RowScrollLayout lay = GetRowScrollLayout(row, r);

        // Recessed iron scrollbar trough directly beneath this row's cards
        drawRect(lay.trackLeft - 1.0, lay.trackY1 - 1.0, lay.trackRight + 1.0, lay.trackY2 + 1.0, false, colShadow);
        drawRect(lay.trackLeft, lay.trackY1, lay.trackRight, lay.trackY2, false, colBg);
        drawRect(lay.trackLeft, lay.trackY1, lay.trackRight, lay.trackY2, true, colBorderLo);
        drawRect(lay.trackLeft, lay.trackY1, lay.trackRight, lay.trackY1, false, colBorderHi);

        // Scrollbar parchment thumb
        double trackW = std::max(16.0, lay.trackRight - lay.trackLeft);
        double thumbW = std::max(22.0, trackW * static_cast<double>(row.visibleSlots) / static_cast<double>(total));
        double frac   = (maxScroll > 0) ? (static_cast<double>(row.scrollOffset) / static_cast<double>(maxScroll)) : 0.0;
        double thumbX = lay.trackLeft + 1.0 + (trackW - thumbW - 2.0) * frac;
        bool thumbHot = (g_DragScrollRow == r) ||
                        PointInRect(mx, my, lay.trackLeft, lay.trackY1 - 2.0, lay.trackRight, lay.trackY2 + 2.0);
        drawRect(thumbX, lay.trackY1 + 1.0, thumbX + thumbW, lay.trackY2 - 1.0, false, thumbHot ? colThumbHi : colThumb);
        drawRect(thumbX, lay.trackY1 + 1.0, thumbX + thumbW, lay.trackY1 + 1.0, false, thumbHot ? colThumbHiTop : colThumbTop);
        if (thumbW >= 14.0) {
            double gx = thumbX + thumbW * 0.5;
            drawRect(gx - 2.0, lay.trackY1 + 2.0, gx - 2.0, lay.trackY2 - 2.0, false, colThumbGrip);
            drawRect(gx + 2.0, lay.trackY1 + 2.0, gx + 2.0, lay.trackY2 - 2.0, false, colThumbGrip);
        }

        bool leftHot  = PointInRect(mx, my, lay.leftBtnX1 - 1.0, lay.leftBtnY1 - 1.0, lay.leftBtnX2 + 1.0, lay.leftBtnY2 + 1.0);
        bool rightHot = PointInRect(mx, my, lay.rightBtnX1 - 1.0, lay.rightBtnY1 - 1.0, lay.rightBtnX2 + 1.0, lay.rightBtnY2 + 1.0);
        drawButton(lay.leftBtnX1, lay.leftBtnY1, lay.leftBtnX2, lay.leftBtnY2, true, row.scrollOffset > 0, leftHot);
        drawButton(lay.rightBtnX1, lay.rightBtnY1, lay.rightBtnX2, lay.rightBtnY2, false, row.scrollOffset < maxScroll, rightHot);

        // Position indicator pips beneath the side paddles
        if (lay.sidePaddles) {
            int pages = maxScroll + 1;
            double centerX = (lay.leftBtnX1 + lay.rightBtnX2) * 0.5;
            double pipY1 = lay.leftBtnY2 + 4.0;
            double pipY2 = pipY1 + 3.0;
            double spacing = (pages <= 6) ? 5.0 : 3.5;
            double span = static_cast<double>(pages - 1) * spacing;
            double startX = centerX - span * 0.5;
            for (int p = 0; p < pages; ++p) {
                double px = startX + static_cast<double>(p) * spacing;
                bool active = (p == row.scrollOffset);
                drawRect(px - 1.0, pipY1, px + 1.0, pipY2, false, active ? colThumbHi : colBorderLo);
            }
        }
    }

    YYTK::CallBuiltin("draw_set_color", {prevColor});
    YYTK::CallBuiltin("draw_set_alpha", {prevAlpha});
}

void EnsureCustomDeckCardsInCampMenu() {
    int count = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD))}).AsInt(0);
    if (count <= 0) return;

    for (const auto& def : g_CustomCards) {
        if (def.isTransformedOnly) continue;
        double existingInst = -1.0;
        double maxRowX      = -1.0;
        double rowY         = -1.0;
        double refDepth     = -100.0;
        int maxNum          = -1;
        std::vector<double> rowXs;

        for (int i = 0; i < count; ++i) {
            double instId = YYTK::CallBuiltin("instance_find", {
                RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD)),
                RValue::FromDouble(static_cast<double>(i))
            }).AsDouble(-1.0);
            if (instId <= 0.0) continue;

            int num = YYTK::GetInstVar(instId, "num").AsInt(-1);
            if (num > maxNum) maxNum = num;

            int cid = YYTK::GetInstVar(instId, "card_index").AsInt(-1);
            if (cid == def.id) {
                existingInst = instId;
            }

            int ctype = YYTK::GetInstVar(instId, "card_type").AsInt(-1);
            if (ctype == def.cardType && cid != def.id) {
                double xx = YYTK::GetInstVar(instId, "xx").AsDouble(-1.0);
                double yy = YYTK::GetInstVar(instId, "yy").AsDouble(-1.0);
                if (xx < 0.0) xx = YYTK::GetInstVar(instId, "x").AsDouble(0.0);
                if (yy < 0.0) yy = YYTK::GetInstVar(instId, "y").AsDouble(0.0);
                rowXs.push_back(xx);
                if (xx > maxRowX) {
                    maxRowX = xx;
                    rowY = yy;
                    refDepth = YYTK::GetInstVar(instId, "depth").AsDouble(-100.0);
                }
            }
        }

        if (maxRowX < 0.0 || rowXs.empty()) continue;

        std::sort(rowXs.begin(), rowXs.end());
        double dxStep = 46.0;
        double minStep = 1e9;
        for (size_t i = 1; i < rowXs.size(); ++i) {
            double d = rowXs[i] - rowXs[i - 1];
            if (d > 20.0 && d < 80.0 && d < minStep) {
                minStep = d;
            }
        }
        if (minStep < 100.0) {
            dxStep = minStep;
        }

        double newX = maxRowX + dxStep;
        double newY = rowY;

        if (existingInst > 0.0) {
            YYTK::SetInstVar(existingInst, "activate", RValue::FromDouble(def.inDeck ? 1.0 : 0.0));
            YYTK::SetInstVar(existingInst, "card_type", RValue::FromDouble(static_cast<double>(def.cardType)));
            YYTK::SetInstVar(existingInst, "backind", RValue::FromDouble(static_cast<double>(def.backind)));
            YYTK::SetInstVar(existingInst, "redraw", RValue::FromDouble(1.0));
            continue;
        }

        double newCard = YYTK::CallBuiltin("instance_create_depth", {
            RValue::FromDouble(newX),
            RValue::FromDouble(newY),
            RValue::FromDouble(refDepth),
            RValue::FromDouble(static_cast<double>(OBJ_O_DECK_CARD))
        }).AsDouble(-1.0);
        if (newCard <= 0.0) continue;

        YYTK::SetInstVar(newCard, "x", RValue::FromDouble(newX));
        YYTK::SetInstVar(newCard, "y", RValue::FromDouble(newY));
        YYTK::SetInstVar(newCard, "xx", RValue::FromDouble(newX));
        YYTK::SetInstVar(newCard, "yy", RValue::FromDouble(newY));
        YYTK::SetInstVar(newCard, "num", RValue::FromDouble(static_cast<double>(maxNum + 1)));
        YYTK::SetInstVar(newCard, "card_index", RValue::FromDouble(static_cast<double>(def.id)));
        YYTK::SetInstVar(newCard, "card_double", RValue::FromDouble(0.0));
        YYTK::SetInstVar(newCard, "locked", RValue::FromDouble(0.0));
        YYTK::SetInstVar(newCard, "card_new", RValue::FromDouble(0.0));
        YYTK::SetInstVar(newCard, "activate", RValue::FromDouble(def.inDeck ? 1.0 : 0.0));
        YYTK::SetInstVar(newCard, "appear", RValue::FromDouble(1.0));
        YYTK::SetInstVar(newCard, "sh_t", RValue::FromDouble(0.0));
        YYTK::SetInstVar(newCard, "sh_t_spd", RValue::FromDouble(0.08));
        YYTK::SetInstVar(newCard, "redraw", RValue::FromDouble(1.0));

        RValue textArr = BuildCardTextArray(def);
        YYTK::SetInstVar(newCard, "name", YYTK::MakeString(def.name));
        YYTK::SetInstVar(newCard, "name_dub", YYTK::MakeString(def.name));
        YYTK::SetInstVar(newCard, "text", textArr);
        YYTK::SetInstVar(newCard, "backind", RValue::FromDouble(static_cast<double>(def.backind)));
        YYTK::SetInstVar(newCard, "card_type", RValue::FromDouble(static_cast<double>(def.cardType)));
        ++count;

        YYTK::Log(CLR_GREEN, "Spawned %s o_deck_card (id=%.0f) at (%.0f, %.0f) [row type=%d]",
                  def.name, newCard, newX, newY, def.cardType);
    }

    SyncAllCustomCardsInGlobalDeck();
}

void SpawnCustomCardInHand(const CustomCardDef& def) {
    if (YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0) <= 0 ||
        !DsListExists(YYTK::GetGlobalVar("road_list").AsDouble(-1.0)) ||
        YYTK::GetGlobalVar("menu_open").AsDouble(0.0) > 0.5) {
        YYTK::Log(CLR_YELLOW, "Ignoring %s hotkey outside active expedition.", def.name);
        return;
    }

    int handCount = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_CARD))}).AsInt(0);
    int maxCards  = YYTK::GetGlobalVar("max_cards").AsInt(12);
    if (handCount >= maxCards) {
        YYTK::Log(CLR_YELLOW, "Hand is full (%d/%d), cannot deal %s.", handCount, maxCards, def.name);
        return;
    }

    YYTK::Log(CLR_AQUA, "Spawning %s into hand (cur=%d, max=%d)...", def.name, handCount, maxCards);
    double cardInst = YYTK::CallBuiltin("instance_create_depth", {
        RValue::FromDouble(0.0),
        RValue::FromDouble(400.0),
        RValue::FromDouble(-1000.0),
        RValue::FromDouble(static_cast<double>(OBJ_O_CARD))
    }).AsDouble(-1.0);
    if (cardInst <= 0.0) {
        YYTK::Log(CLR_RED, "instance_create_depth(o_card) failed (id=%.0f).", cardInst);
        return;
    }

    RValue textArr = BuildCardTextArray(def);
    YYTK::SetInstVar(cardInst, "card_index", RValue::FromDouble(static_cast<double>(def.id)));
    YYTK::SetInstVar(cardInst, "card_number", RValue::FromDouble(static_cast<double>(handCount)));
    YYTK::SetInstVar(cardInst, "name", YYTK::MakeString(def.name));
    YYTK::SetInstVar(cardInst, "text", textArr);
    YYTK::SetInstVar(cardInst, "backind", RValue::FromDouble(static_cast<double>(def.backind)));
    YYTK::SetInstVar(cardInst, "card_type", RValue::FromDouble(static_cast<double>(def.cardType)));
    YYTK::SetInstVar(cardInst, "redraw", RValue::FromDouble(1.0));
    YYTK::SetInstVar(cardInst, "appear", RValue::FromDouble(1.0));

    YYTK::Log(CLR_AQUA, "Dealt %s card into hand (slot %d, id=%.0f).", def.name, handCount, cardInst);
}

// ---------------------------------------------------------------------------
// One-time Main-Thread Init
// ---------------------------------------------------------------------------
void InitOnMainThread(const char* triggerEvent) {
    if (g_MainInitAttempted) return;
    g_MainInitAttempted = true;
    YYTK::Log(CLR_AQUA, "InitOnMainThread triggered on %s", triggerEvent ? triggerEvent : "<null>");

    LoadConfig();
    LoadCustomSprites();

    struct HookSpec {
        const char* name;
        void* detour;
        void** origOut;
    } specs[] = {
        {"gml_Script___texts_all",         reinterpret_cast<void*>(HookTextsAll),        reinterpret_cast<void**>(&OrigTextsAll)},
        {"gml_Script___card_name",         reinterpret_cast<void*>(HookCardName),        reinterpret_cast<void**>(&OrigCardName)},
        {"gml_Script___good_tile",         reinterpret_cast<void*>(HookGoodTile),        reinterpret_cast<void**>(&OrigGoodTile)},
        {"gml_Script___tile_appear",       reinterpret_cast<void*>(HookTileAppear),      reinterpret_cast<void**>(&OrigTileAppear)},
        {"gml_Script___mountlight_check",  reinterpret_cast<void*>(HookMountlightCheck), reinterpret_cast<void**>(&OrigMountlightCheck)},
        {"gml_Script___card_deck_shuffle", reinterpret_cast<void*>(HookCardDeckShuffle), reinterpret_cast<void**>(&OrigCardDeckShuffle)},
        {"gml_Script___calc_deck",         reinterpret_cast<void*>(HookCalcDeck),        reinterpret_cast<void**>(&OrigCalcDeck)},
        {"gml_Script___savegame",          reinterpret_cast<void*>(HookSaveGame),        reinterpret_cast<void**>(&OrigSaveGame)},
        {"gml_Script___snd_crd",           reinterpret_cast<void*>(HookSndCrd),          reinterpret_cast<void**>(&OrigSndCrd)},
        {"gml_Script___get_tile_normal",   reinterpret_cast<void*>(HookGetTileNormal),   reinterpret_cast<void**>(&OrigGetTileNormal)},
        {"gml_Script___get_tile_chebe",    reinterpret_cast<void*>(HookGetTileChebe),    reinterpret_cast<void**>(&OrigGetTileChebe)},
        {"gml_Script___get_tile_glow",     reinterpret_cast<void*>(HookGetTileGlow),     reinterpret_cast<void**>(&OrigGetTileGlow)},
    };

    int installed = 0;
    for (const auto& s : specs) {
        void* addr = YYTK::FindGmlScript(s.name);
        if (!addr) {
            YYTK::Log(CLR_RED, "Script not found in YYGMLFuncs: %s", s.name);
            continue;
        }
        if (Detour::Install6Byte(addr, reinterpret_cast<PFUNC_YYGMLScript>(s.detour), reinterpret_cast<PFUNC_YYGMLScript*>(s.origOut))) {
            ++installed;
        } else {
            YYTK::Log(CLR_RED, "Failed 6-byte detour on %s @ %p", s.name, addr);
        }
    }

    uintptr_t exeBase = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    const uint8_t yyErrPrologue[5] = {0x55, 0x8B, 0xEC, 0x6A, 0xFF};
    bool yyErrHookOk = Detour::Install5Byte(
        reinterpret_cast<void*>(exeBase + RVA_YYERROR_SHOWDIALOG),
        yyErrPrologue,
        HookYYErrorShowDialog,
        &OrigYYErrorShowDialog
    );
    if (!yyErrHookOk) {
        YYTK::Log(CLR_YELLOW, "Failed 5-byte detour on YYError_ShowDialog @ %p",
                  reinterpret_cast<void*>(exeBase + RVA_YYERROR_SHOWDIALOG));
    }

    OrigHPmax         = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Script___HPmax"));
    OrigHeroQuickHeal = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Script___hero_quickheal"));

    constexpr int totalSpecs = static_cast<int>(sizeof(specs) / sizeof(specs[0]));
    g_HooksInstalled = (installed == totalSpecs);
    YYTK::Log(g_HooksInstalled ? CLR_GREEN : CLR_YELLOW,
              "Init complete: sprites=%s, detours=%d/%d, yyErrHook=%s, HPmax=%p, QuickHeal=%p, customCards=%d, maxVis=%d",
              g_AssetsLoaded ? "OK" : "FAIL",
              installed,
              totalSpecs,
              yyErrHookOk ? "OK" : "FAIL",
              reinterpret_cast<void*>(OrigHPmax),
              reinterpret_cast<void*>(OrigHeroQuickHeal),
              CUSTOM_CARD_COUNT,
              g_MaxVisiblePerRow);
}

// ---------------------------------------------------------------------------
// CallbackCore Pre / Post Event Hooks
// ---------------------------------------------------------------------------
int CodePrePatch(void* rawEvent, void*) {
    CCode* codeObj = GetEventCodeObj(rawEvent);
    const char* name = GetCodeName(codeObj);
    if (!name) return YYTK_OK;

    if (!g_MainInitAttempted &&
        (strcmp(name, "gml_Object_o_menu_Step_0") == 0 ||
         strcmp(name, "gml_Object_o_intro_controller_Step_0") == 0 ||
         strcmp(name, "gml_Object_o_camp_controller_Step_0") == 0 ||
         strcmp(name, "gml_Object_o_controller_Step_0") == 0)) {
        InitOnMainThread(name);
    }

    CInstance* selfInst = GetEventSelfInst(rawEvent);

    if (strcmp(name, "gml_Object_o_camp_deck_menu_Other_10") == 0) {
        EnsureCampListCoversCustomCards();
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

                    // Sync map_grid_road at (gx, gy) if map_grid holds this tile
                    double gridId = YYTK::GetGlobalVar("map_grid").AsDouble(-1.0);
                    double roadGridId = YYTK::GetGlobalVar("map_grid_road").AsDouble(-1.0);
                    if (DsGridExists(gridId) && DsGridExists(roadGridId)) {
                        int gw = YYTK::CallBuiltin("ds_grid_width",  {RValue::FromDouble(gridId)}).AsInt(0);
                        int gh = YYTK::CallBuiltin("ds_grid_height", {RValue::FromDouble(gridId)}).AsInt(0);
                        for (int gx = 0; gx < gw; ++gx) {
                            for (int gy = 0; gy < gh; ++gy) {
                                double cell = YYTK::CallBuiltin("ds_grid_get", {
                                    RValue::FromDouble(gridId), RValue::FromDouble(gx), RValue::FromDouble(gy)
                                }).AsDouble(-1.0);
                                if (static_cast<int>(cell) == intTid) {
                                    if (YYTK::CallBuiltin("ds_grid_get", {
                                        RValue::FromDouble(roadGridId), RValue::FromDouble(gx), RValue::FromDouble(gy)
                                    }).AsInt(-1) == def->swapPlaceId) {
                                        YYTK::CallBuiltin("ds_grid_set", {
                                            RValue::FromDouble(roadGridId), RValue::FromDouble(gx), RValue::FromDouble(gy),
                                            RValue::FromDouble(static_cast<double>(def->id))
                                        });
                                    }
                                }
                            }
                        }
                    }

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
                    int nRem = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_TILE_REMEMBER))}).AsInt(0);
                    for (int ri = 0; ri < nRem; ++ri) {
                        double remId = YYTK::CallBuiltin("instance_find", {
                            RValue::FromDouble(static_cast<double>(OBJ_O_TILE_REMEMBER)),
                            RValue::FromDouble(static_cast<double>(ri))
                        }).AsDouble(-1.0);
                        if (remId <= 0.0) continue;
                        if (YYTK::GetInstVar(remId, "road_index").AsInt(-1) == def->swapPlaceId ||
                            YYTK::GetInstVar(remId, "img").AsInt(-1) == def->swapPlaceId) {
                            YYTK::SetInstVar(remId, "road_index", RValue::FromDouble(static_cast<double>(def->id)));
                            YYTK::SetInstVar(remId, "img",        RValue::FromDouble(static_cast<double>(def->id)));
                            if (def->cardType == CARD_TYPE_ROAD) {
                                YYTK::SetInstVar(remId, "roaddraw", RValue::FromDouble(-1.0));
                            }
                        }
                    }

                    placedNow = true;
                    YYTK::Log(CLR_AQUA, "Placed %s on tile id=%d.", def->name, intTid);
                    break;
                }
            }
            if (placedNow) {
                bool formedMega = (def->id == CLUSTER_CARD_ID) && CheckAndFormMegaFeatures(selfInst);
                if (!formedMega) {
                    CInstance* target = selfInst ? selfInst : YYTK::GlobalInst();
                    if (target) {
                        RValue dummy;
                        if (OrigMountlightCheck) {
                            HookMountlightCheck(target, target, &dummy, 0, nullptr);
                        }
                        if (OrigHPmax) {
                            OrigHPmax(target, target, &dummy, 0, nullptr);
                        }
                    }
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
    } else if (strcmp(name, "gml_Object_o_road_Alarm_2") == 0 && selfInst) {
        int ridx = YYTK::GetInstVar(selfInst, "road_index").AsInt(-1);
        if (const CustomCardDef* def = FindCustomCard(ridx)) {
            int selfId = ::GetInstanceId(selfInst);
            ApplyCustomTileVars(static_cast<double>(selfId), *def);
            if (def->id == CLUSTER_CARD_ID) {
                CheckAndFormMegaFeatures(selfInst);
            } else if (def->id == MEGA_FEATURE_ID) {
                g_MegaTileIds.insert(selfId);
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
        if (g_MegaNormalSpr >= 0 && !g_MegaTileIds.empty() && g_MegaTileIds.find(selfId) != g_MegaTileIds.end()) {
            if (YYTK::GetInstVar(selfInst, "road_index").AsInt(-1) != MEGA_FEATURE_ID) {
                g_MegaTileIds.erase(selfId);
                g_MegaFlashAlpha.erase(selfId);
            } else {
                int slice = YYTK::GetInstVar(selfInst, "state").AsInt(0);
                if (slice < 0) slice = 0;
                if (slice > 8) slice = 8;
                double tx = YYTK::GetInstVar(selfInst, "x").AsDouble(0.0);
                double ty = YYTK::GetInstVar(selfInst, "y").AsDouble(0.0);

                YYTK::CallBuiltin("draw_sprite_ext", {
                    RValue::FromDouble(static_cast<double>(g_MegaNormalSpr)),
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
                    if (alpha > 0.01 && g_MegaBuildSpr >= 0) {
                        YYTK::CallBuiltin("draw_sprite_ext", {
                            RValue::FromDouble(static_cast<double>(g_MegaBuildSpr)),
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

                if (g_MegaGlowSpr >= 0) {
                    double mx = YYTK::CallBuiltin("device_mouse_x", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
                    double my = YYTK::CallBuiltin("device_mouse_y", {RValue::FromDouble(0.0)}).AsDouble(-9999.0);
                    if (PointInRect(mx, my, tx, ty, tx + 24.0, ty + 24.0)) {
                        YYTK::CallBuiltin("draw_sprite_ext", {
                            RValue::FromDouble(static_cast<double>(g_MegaGlowSpr)),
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
                    // TEMPLATE: Pass-through trigger when the hero steps onto the Road Tile placeholder.
                    if (tileId > 0.0 &&
                        YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(tileId)}).AsDouble() > 0.5 &&
                        YYTK::GetInstVar(tileId, "road_index").AsInt(-1) == ROAD_PLACEHOLDER_ID) {
                        double healAmt = 10.0;
                        TriggerQuickHeal(selfInst, healAmt);
                        YYTK::Log(CLR_AQUA, "Road Tile placeholder pass-through heal: +%.0f HP.", healAmt);
                    }
                }
            }
        }
    } else if (strcmp(name, "gml_Object_o_road_Alarm_1") == 0 && selfInst) {
        // TEMPLATE: Daily trigger on the Road Tile placeholder when adjacent to River or Landscape Tile.
        if (YYTK::GetInstVar(selfInst, "road_index").AsInt(-1) == ROAD_PLACEHOLDER_ID) {
            double sx = YYTK::GetInstVar(selfInst, "x").AsDouble(0.0);
            double sy = YYTK::GetInstVar(selfInst, "y").AsDouble(0.0);
            int selfId = ::GetInstanceId(selfInst);
            int cnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_NOT_ROAD))}).AsInt(0);
            for (int i = 0; i < cnt; ++i) {
                double tid = YYTK::CallBuiltin("instance_find", {
                    RValue::FromDouble(static_cast<double>(OBJ_O_NOT_ROAD)),
                    RValue::FromDouble(static_cast<double>(i))
                }).AsDouble(-1.0);
                if (tid <= 0.0) continue;
                double dx = fabs(YYTK::GetInstVar(tid, "x").AsDouble(0.0) - sx);
                double dy = fabs(YYTK::GetInstVar(tid, "y").AsDouble(0.0) - sy);
                if ((dx > 20.0 && dx < 30.0 && dy < 5.0) || (dy > 20.0 && dy < 30.0 && dx < 5.0)) {
                    int nridx = YYTK::GetInstVar(tid, "road_index").AsInt(-1);
                    if (nridx == RIVER_CARD_ID || nridx == LANDSCAPE_PLACEHOLDER_ID) {
                        TriggerQuickHeal(selfInst, 2.0);
                        YYTK::Log(CLR_AQUA, "Road Tile placeholder daily adjacency heal: +2 HP (tile %d).", selfId);
                        break;
                    }
                }
            }
        }
    } else if (strcmp(name, "gml_Object_o_camp_deck_menu_Other_10") == 0) {
        EnsureCustomDeckCardsInCampMenu();
        CaptureDeckMenuRows();
    } else if (strcmp(name, "gml_Object_o_camp_deck_menu_Step_0") == 0) {
        EnsureCustomDeckCardsInCampMenu();
        bool needCapture = true;
        for (const auto& row : g_DeckRows) {
            if (row.initialized) {
                needCapture = false;
                break;
            }
        }
        if (needCapture) {
            CaptureDeckMenuRows();
        }
        UpdateDeckRowScrollInput();
    } else if (strcmp(name, "gml_Object_o_camp_deck_menu_Draw_0") == 0) {
        DrawDeckRowScrollbars();
    } else if (strcmp(name, "gml_Object_o_camp_deck_menu_Destroy_0") == 0) {
        ResetDeckRowScrollState();
    } else if (strcmp(name, "gml_Object_o_deck_card_Alarm_0") == 0 && selfInst) {
        int cid = YYTK::GetInstVar(selfInst, "card_index").AsInt(-1);
        if (const CustomCardDef* def = FindCustomCard(cid)) {
            YYTK::SetInstVar(selfInst, "activate", RValue::FromDouble(def->inDeck ? 1.0 : 0.0));
            ApplyCardFieldsToInstance(selfInst, *def);
            YYTK::SetInstVar(selfInst, "redraw", RValue::FromDouble(1.0));
        }
    } else if (strcmp(name, "gml_Object_o_deck_card_Mouse_4") == 0 && selfInst) {
        int cid = YYTK::GetInstVar(selfInst, "card_index").AsInt(-1);
        if (CustomCardDef* def = FindCustomCard(cid)) {
            def->inDeck = (YYTK::GetInstVar(selfInst, "activate").AsDouble(0.0) > 0.5);
            SyncCustomCardInGlobalDeck(*def);
            SaveConfig();
            YYTK::Log(CLR_AQUA, "Camp deck toggle: %s %s.", def->name, def->inDeck ? "ENABLED" : "DISABLED");
        }
    } else if (strcmp(name, "gml_Object_o_controller_Step_0") == 0) {
        for (int i = 0; i < CUSTOM_CARD_COUNT; ++i) {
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
            g_MegaTileIds.clear();
            g_MegaFlashAlpha.clear();
            g_AppliedFlatHpBonus = 0.0;
        }
    } else if (strcmp(name, "gml_Object_o_camp_controller_Step_0") == 0 ||
               strcmp(name, "gml_Object_o_menu_Step_0") == 0) {
        if ((g_AppliedFlatHpBonus != 0.0 ||
             !g_MegaTileIds.empty() || !g_MegaFlashAlpha.empty() || g_SeededCurrentCardBag) &&
            YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0) == 0) {
            g_LastHeroRoadActive = -1;
            g_SeededCurrentCardBag = false;
            g_MegaTileIds.clear();
            g_MegaFlashAlpha.clear();
            g_AppliedFlatHpBonus = 0.0;
        }
    }

    return YYTK_OK;
}

DWORD WINAPI ResolveCoreThread(LPVOID) {
    while (true) {
        Sleep(15);
        void* rawCoreReady = nullptr;
        if (!YYTK::pPmGetExported || YYTK::pPmGetExported("CoreReady", rawCoreReady) != YYTK_OK || !rawCoreReady) {
            continue;
        }
        auto pCoreReady = reinterpret_cast<FNCoreReady>(rawCoreReady);
        if (!pCoreReady()) continue;

        void* rawPre = nullptr;
        void* rawPost = nullptr;

        if (YYTK::pPmGetExported("API_InstallPrePatch", rawPre) == YYTK_OK && rawPre) {
            pInstallPrePatch = reinterpret_cast<FNInstallPatch>(rawPre);
        }
        if (YYTK::pPmGetExported("API_InstallPostPatch", rawPost) == YYTK_OK && rawPost) {
            pInstallPostPatch = reinterpret_cast<FNInstallPatch>(rawPost);
        }

        if (pInstallPrePatch && pInstallPostPatch) {
            pInstallPrePatch(CodePrePatch);
            pInstallPostPatch(CodePostPatch);
            YYTK::Log(CLR_GREEN, "Registered with LoopHeroCallbackCore; waiting for first main-thread tick.");
        } else {
            YYTK::Log(CLR_RED, "Failed to resolve CallbackCore patch installers.");
        }
        return 0;
    }
}

YYTKStatus PluginUnload() {
    Detour::RemoveAll();
    if (YYTK::g_LogFile) {
        fclose(YYTK::g_LogFile);
        YYTK::g_LogFile = nullptr;
    }
    return YYTK_OK;
}

} // namespace

extern "C" __declspec(dllexport) const char* __PluginGetSDKVersion() {
    return "2.2.1";
}

extern "C" __declspec(dllexport) YYTKStatus PluginEntry(YYTKPlugin* pluginObject) {
    g_PluginObject = pluginObject;
    if (g_PluginObject) {
        g_PluginObject->PluginUnload = PluginUnload;
    }

    if (!YYTK::ResolveYYTKExports()) {
        return YYTK_FAIL;
    }

    YYTK::Log(CLR_GOLD, "Custom Card Mod (Template Placeholders) loaded.");
    HANDLE th = CreateThread(nullptr, 0, ResolveCoreThread, nullptr, 0, nullptr);
    if (th) CloseHandle(th);
    return YYTK_OK;
}
