#pragma once

#include "yytk_min.hpp"
#include "detour.hpp"
#include "json_min.hpp"

#include <random>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace CustomCardMod {

constexpr int VAMPIRE_MANSION_CARD_ID = 5;
constexpr int ROCK_CARD_ID            = 10;
constexpr int RIVER_CARD_ID           = 18;
constexpr int CHRONO_CARD_ID          = 33;
constexpr int MEADOW_CARD_ID          = 47;
constexpr int CEMETERY_CARD_ID        = 1;

constexpr int CARD_TYPE_ROAD      = 0;
constexpr int CARD_TYPE_ROADSIDE  = 1;
constexpr int CARD_TYPE_SPECIAL   = 2;
constexpr int CARD_TYPE_LANDSCAPE = 3;
constexpr int CARD_TYPE_GOLDEN    = 4;

constexpr int BACKIND_ROAD      = 1;
constexpr int BACKIND_ROADSIDE  = 2;
constexpr int BACKIND_SPECIAL   = 3;
constexpr int BACKIND_LANDSCAPE = 3;
constexpr int BACKIND_GOLDEN    = 4;

constexpr int FIRST_CUSTOM_CARD_ID = 65;
constexpr int FIRST_CUSTOM_ENEMY_ID = 100;

struct LoadedPackInfo {
    std::string id;
    std::string name;
    std::string author;
    std::string version;
    std::string description;
    std::string dirPath;
    bool enabled = true;
};

struct CustomEnemyDef {
    int id = -1;
    std::string packId;
    std::string key;
    std::string name;

    // Native Loop Hero enemy type flags (mapped to global.entype_* and instance vars)
    bool typeLiving      = false;
    bool typeUndead      = false;
    bool typeVampire     = false;
    bool typeSwarm       = false;
    bool typeTree        = false;
    bool typeLiquid      = false;
    bool typeThing       = false;
    bool typeArtificial  = false;
    bool typeCosmic      = false;
    bool typeMagicDamage = false;
    bool typeSoul        = false;

    // Base stats (scaled by loop/chapter/desert/oasis in ApplyCustomEnemyStats)
    double hp              = 13.0;
    double damage          = 3.0;
    double defense         = 0.0;
    double attackSpeed     = 0.6;
    double evasion         = 0.0;
    double regen           = 0.0;
    double magicHp         = 0.0;
    double counter         = 0.0;
    double critChance      = 0.0;
    double critDamage      = 0.0;
    double vampHealPercent = 0.0;
    double xp              = 10.0;

    // Loot configuration
    double itemChance     = 35.0;
    int    itemMin        = 1;
    int    itemMax        = 2;
    int    itemBonusLevel = 0;
    int    itemTier       = 1;

    // Optional boolean native combat traits
    std::vector<std::string> traits;

    // Resolved sprite file paths, frame counts (0 = auto-infer from PNG width), and runtime sprite indices
    std::string mapIconFile;
    int mapIconFrames = 0;
    int mapIconSpr    = -1;

    std::string idleFile;
    int idleFrames = 0;
    int idleSpr    = -1;

    std::string chargeFile;
    int chargeFrames = 0;
    int chargeSpr    = -1;

    std::string attackFile;
    int attackFrames = 0;
    int attackSpr    = -1;

    std::string hurtFile;
    int hurtFrames = 0;
    int hurtSpr    = -1;

    std::string deathFile;
    int deathFrames = 0;
    int deathSpr    = -1;

    bool HasRequiredSprites() const {
        return mapIconSpr >= 0 && idleSpr >= 0 && attackSpr >= 0 && deathSpr >= 0;
    }
};

// TEMPLATE: Custom cards are loaded dynamically from <Loop Hero>\Assets\CustomCard\packs\<packId>\cards\*.json.
struct CustomCardDef {
    int id = -1;
    int cardType = CARD_TYPE_LANDSCAPE;
    int backind = BACKIND_LANDSCAPE;
    int swapPlaceId = MEADOW_CARD_ID;
    int placeObjId = OBJ_O_NOT_ROAD;
    int soundCardId = RIVER_CARD_ID;
    int deckWeight = 0;
    int hotkeyVk = 0;
    std::string packId;
    std::string configKey;
    std::string key;
    std::string name;
    std::string flavor;
    std::string effectsUtf8;
    // Resolved full sprite file paths inside the owning pack
    std::string faceFile;
    std::string landFile;
    std::string buildFile;
    std::string glowFile;
    std::string roadNormalFile; // Optional 6-frame 25x25 strip (0=WE, 1=NS, 2=SE, 3=SW, 4=NE, 5=NW)
    std::string roadBuildFile;  // Optional 6-frame 25x25 build flash strip
    std::string roadGlowFile;   // Optional 6-frame 25x25 hover glow strip
    std::string megaNormalFile; // Optional 9-frame 25x35 strip for 3x3 monolith
    std::string megaBuildFile;  // Optional 9-frame 25x35 build flash strip
    std::string megaGlowFile;   // Optional 9-frame 25x35 hover glow strip
    std::string battleBackdropFile; // Optional battle arena backdrop PNG (single or horizontal strip)
    int roadNormalSpr = -1;
    int roadBuildSpr = -1;
    int roadGlowSpr = -1;
    int megaNormalSpr = -1;
    int megaBuildSpr = -1;
    int megaGlowSpr = -1;
    int battleBackdropSpr = -1;
    int battleBackdropFrames = 1;
    double battleBackdropFps = 4.0;
    double battleBackdropYOffset = 0.0;
    bool isTransformedOnly = false;
    bool inDeck = true;

    // Optional native 2-card Deck Building Menu pairing (card_double)
    std::string pairedCardKey;
    int pairedCardId = -1;
    bool isPairedSecondary = false;

    // Declarative effects loaded from JSON
    double effMaxHp = 0.0;
    double effMaxHpPercent = 0.0;
    double effPureDamage = 0.0;
    double effDailyHeal = 0.0;
    double effEnemySlow = 0.0;
    double effXpBonus = 0.0;
    double effAttack = 0.0;
    double effMagicDamage = 0.0;
    double effDamageToAll = 0.0;
    double effDefense = 0.0;
    double effMagicHp = 0.0;
    double effRetaliation = 0.0;
    double effRegen = 0.0;
    double effVampirism = 0.0;
    double effEvasion = 0.0;
    double effCounter = 0.0;
    double effAttackSpeed = 0.0;
    double effCritChance = 0.0;
    double effCritDamage = 0.0;
    double effMaxSkeletons = 0.0;
    double effSkeletonLevel = 0.0;
    double effSkeletonQuality = 0.0;
    double effLootLevel = 0.0;
    bool   effRiverDoubling = false;
    double effPassHeal = 0.0;
    double effDailyAdjHeal = 0.0;
    std::vector<int> effDailyAdjNeighborIds;
    std::vector<std::string> dailyAdjNeighborKeys;
    int    clusterResultId = -1;
    std::string clusterResultKey;

    // On-place adjacent tile converter effect
    int    convertResultId = -1;
    std::string convertResultKey;
    bool   convertIncludeDiagonals = false;
    bool   convertIncludeRoad = true;
    bool   convertOccupiedOnly = true;

    // Daily wandering tile effect
    bool   effWanderDaily = false;
    bool   wanderIncludeDiagonals = false;
    bool   wanderAllowRoad = true;
    bool   wanderAllowEmpty = true;
    bool   wanderAllowOccupied = true;
    bool   wanderRestoreOnLeave = true;
    bool   wanderRestoreOnOblivion = true;
    bool   effBattleBackdropAdjacent = false;

    // Optional enemy spawner effect (works for custom or vanilla enemy IDs)
    std::string spawnEnemyKey;
    int    spawnEnemyId = -1;
    int    spawnIntervalDays = 1;
    double spawnChance = 1.0;
    int    spawnMaxPerTile = 4;
    bool   spawnOnPlace = false;
    bool   spawnOnAdjacentRoad = false;

    bool HasMegaSprites() const { return megaNormalSpr >= 0; }
    bool HasRoadSprites() const { return roadNormalSpr >= 0; }
    bool HasBattleBackdrop() const { return battleBackdropSpr >= 0; }
    bool HasEnemySpawner() const { return spawnEnemyId >= 0 && spawnIntervalDays >= 1 && spawnChance > 0.0; }
};

// CallbackCore exports
using FNCoreReady = bool(*)();
using FNPatchCallback = int(*)(void* codeEvent, void* rawCCAttr);
using FNInstallPatch = void(*)(FNPatchCallback);

struct CallbackCoreAttributes {
    int call;
};
constexpr int CC_CALL_CANCELLED = 0;

struct TileFlashEntry {
    int spr = -1;
    int subimg = 0;
    double alpha = 1.0;
};

struct GridCellValues {
    bool valid = false;
    bool hasMapGrid = false;
    double mapGridVal = 0.0;
    bool hasRoadGrid = false;
    double roadGridVal = 0.0;
    bool hasRoadImgGrid = false;
    double roadImgGridVal = 0.0;
    bool hasRememberGrid = false;
    double rememberGridVal = 0.0;
};

struct SavedTileState {
    bool isRoad = false;
    int gx = 0;
    int gy = 0;
    double x = 0.0;
    double y = 0.0;
    double depth = 0.0;
    int roadIndex = 0;
    int transform = 0;
    int img = 0;
    int state = 0;
    double roaddraw = -1.0;
    int spriteIndex = -1;
    int sprGlow = -1;
    int sprChb = -1;
    double imageIndex = 0.0;
    int roadImg = 0;
    bool hasName = false;
    std::string name;
    bool hasTextArr = false;
    std::vector<std::string> textLines;
    bool hasTextStr = false;
    std::string textStr;
    GridCellValues gridVals;
};

struct CustomBoardStatTotals {
    double maxHp = 0.0;
    double maxHpPercent = 0.0;
    double pureDamage = 0.0;
    double dailyHeal = 0.0;
    double enemySlow = 0.0;
    double xpBonus = 0.0;
    double attack = 0.0;
    double magicDamage = 0.0;
    double damageToAll = 0.0;
    double defense = 0.0;
    double magicHp = 0.0;
    double retaliation = 0.0;
    double regen = 0.0;
    double vampirism = 0.0;
    double evasion = 0.0;
    double counter = 0.0;
    double attackSpeed = 0.0;
    double critChance = 0.0;
    double critDamage = 0.0;
    double maxSkeletons = 0.0;
    double skeletonLevel = 0.0;
    double skeletonQuality = 0.0;
    double lootLevel = 0.0;
};

struct ActiveWanderer {
    int wanderCardId = -1;
    bool hasUnder = false;
    SavedTileState under;
};

struct BoardGridInfo {
    bool valid = false;
    double originX = 0.0;
    double originY = 0.0;
    int width = 21;
    int height = 13;
    int minGy = 1;
    double depthBase = 0.0;
    double depthSlope = 0.0;
    double refY = 0.0;
    double DepthForY(double y) const { return round(depthBase + depthSlope * (y - refY)); }
};

struct BoardTile {
    double tid;
    bool isRoad;
    int ridx;
    int state;
    double x;
    double y;
    int gx;
    int gy;
};

// Vertically scrolling multi-row state for the Deck Building Menu
// 5 full-width groups: 0=Road (type 0), 1=Roadside (type 1), 2=Landscape (type 3),
//                      3=Special (type 2), 4=Golden (type 4, golden star medallion).
constexpr int DECK_GROUP_COUNT    = 5;
constexpr double DECK_VP_X1       = 21.0;
constexpr double DECK_VP_Y1       = 36.0;
constexpr double DECK_VP_X2       = 487.0;
constexpr double DECK_VP_Y2       = 323.0;
constexpr double DECK_VP_H        = DECK_VP_Y2 - DECK_VP_Y1; // 287.0
constexpr double DECK_BASE_X      = 67.0;
constexpr double DECK_DX_STEP     = 46.0;
constexpr double DECK_TOP_Y       = 40.0;
constexpr double DECK_ROW_PITCH   = 64.0;
constexpr double DECK_GROUP_GAP   = 14.0;
constexpr double DECK_BOTTOM_PAD  = 20.0;
constexpr double DECK_MED_X       = 26.0;
constexpr double DECK_SB_X        = 487.0;
constexpr double DECK_SB_W        = 17.0;
constexpr double DECK_SB_THUMB_H  = 36.0;
constexpr double DECK_SB_TRACK_Y1 = 35.0;
constexpr double DECK_SB_TRACK_Y2 = 325.0;
constexpr double DECK_SURF_W      = 512.0;
constexpr double DECK_SURF_H      = 340.0;
constexpr double DECK_BADGE_X     = 224.0;
constexpr double DECK_BADGE_Y     = 301.0;
constexpr int    DECK_BADGE_W     = 75;
constexpr int    DECK_BADGE_H     = 25;

struct DeckCardEntry {
    double instId = -1.0;
    int cid = -1;
    double layoutX = 0.0;
    double layoutY = 0.0;
};

struct DeckGroupLayout {
    int cardTypeKey = 0; // index into type_card_max / take / min, or -1 for Golden
    double contentTopY = DECK_TOP_Y;
    double contentHeight = 67.0;
    double firstCardTop = DECK_TOP_Y + 4.0;
    double lastCardBot = DECK_TOP_Y + 61.0;
    int subRows = 1;
    std::vector<DeckCardEntry> cards;
};

using FNYYErrorShowDialog = void(__cdecl*)(const char* msg, int bFatal, int a3);

// Shared runtime globals (defined in main.cpp)
extern std::vector<LoadedPackInfo> g_LoadedPacks;
extern std::vector<CustomCardDef> g_CustomCards;
extern int g_CustomCardMinId;
extern int g_CustomCardMaxId;

extern std::vector<CustomEnemyDef> g_CustomEnemies;
extern int g_CustomEnemyMaxId;
extern bool g_EnemyAssetsLoaded;
extern bool g_EnemyTypesSynced;
extern int g_OrigStatKillListSize;
extern int g_OrigStatDeathEnemyListSize;
extern std::unordered_map<int, int> g_SpawnerTileDayCounter;

extern YYTKPlugin* g_PluginObject;
extern FNInstallPatch pInstallPrePatch;
extern FNInstallPatch pInstallPostPatch;

extern bool g_MainInitAttempted;
extern bool g_AssetsLoaded;
extern bool g_HooksInstalled;
extern int  g_OrigCardFaceCount;
extern int  g_OrigCampListSize;
extern int  g_OrigCardDeckSize;
extern int  g_OrigStatBuildCardListSize;
extern int  g_DeckCardsPerRow;
extern std::vector<bool> g_PrevHotkeyDown;
extern int  g_LastHeroRoadActive;
extern bool g_SeededCurrentCardBag;
extern bool g_LoggedFirstShuffle;
extern std::unordered_map<int, int> g_MegaTileCardId;
extern std::unordered_map<int, double> g_MegaFlashAlpha;
extern std::unordered_set<int> g_CheckedTileRemembers;
extern double g_AppliedFlatHpBonus;

extern std::unordered_map<int, TileFlashEntry> g_TileFlashAlpha;
extern std::unordered_map<int, ActiveWanderer> g_WandererSavedUnder;
extern BoardGridInfo g_BoardGrid;
extern bool g_LoggedBoardGrid;
extern GridCellValues g_EmptyNotRoadGridVals;
extern GridCellValues g_OccupiedNotRoadGridVals;
extern double g_PrevDayTimer;
extern bool g_ExpeditionRehydrated;
extern bool g_WandererDiskCleanInCamp;
extern std::mt19937 g_WanderRng;

extern DeckGroupLayout g_DeckGroups[DECK_GROUP_COUNT];
extern bool   g_DeckLayoutReady;
extern bool   g_DeckMenuActive;
extern double g_DeckScrollY;
extern double g_DeckTargetScrollY;
extern double g_DeckContentHeight;
extern double g_DeckMaxScrollY;
extern bool   g_DeckVScrollDragging;
extern double g_DeckDragGrabOffset;
extern int    g_DeckScrollSurf;
extern bool   g_DeckCardTargetPushed;
extern int    g_DeckVisibleCardCount;
extern int    g_DeckCardsDrawnThisFrame;
extern bool   g_DeckSurfaceBlittedThisFrame;
extern int    g_DeckTypeMax[DECK_GROUP_COUNT];
extern int    g_DeckTypeTake[DECK_GROUP_COUNT];
extern int    g_DeckTypeMin[DECK_GROUP_COUNT];
extern int    g_DeckCardMin;
extern int    g_DeckSum;
extern int    g_DeckCardMax;
extern double g_DeckMenuX;
extern double g_DeckMenuY;
extern int    g_GoldenCounterSpr;
extern int    g_ExtenderTopSpr;
extern int    g_ExtenderMidSpr;
extern int    g_ExtenderBotSpr;
extern int    g_BottomBadgeSpr;
extern bool   g_BottomBadgeAttempted;
extern int    g_BottomBadgeLiveSurf;
extern bool   g_BottomBadgeCapturedThisFrame;
extern bool   g_LoggedBadgeLiveCapture;
extern bool   g_LoggedDeckMenuGeom;
extern bool   g_LoggedDeckCounters;

extern std::unordered_set<int> g_PreSwapTiles;
extern bool g_SwappedHandCard;
extern int  g_SwappedHandOrigId;
extern int  g_SwappedHandTmpId;
extern bool g_SwappedMouseCard;
extern const CustomCardDef* g_SwappedDef;
extern CInstance* g_MouseCardInst;

extern PFUNC_YYGMLScript OrigTextsAll;
extern PFUNC_YYGMLScript OrigCardName;
extern PFUNC_YYGMLScript OrigGoodTile;
extern PFUNC_YYGMLScript OrigTileAppear;
extern PFUNC_YYGMLScript OrigMountlightCheck;
extern PFUNC_YYGMLScript OrigCardDeckShuffle;
extern PFUNC_YYGMLScript OrigCalcDeck;
extern PFUNC_YYGMLScript OrigSaveGame;
extern PFUNC_YYGMLScript OrigSndCrd;
extern PFUNC_YYGMLScript OrigGetTileNormal;
extern PFUNC_YYGMLScript OrigGetTileChebe;
extern PFUNC_YYGMLScript OrigGetTileGlow;
extern PFUNC_YYGMLScript OrigHPmax;
extern PFUNC_YYGMLScript OrigHeroQuickHeal;
extern PFUNC_YYGMLScript OrigItemRecount;
extern PFUNC_YYGMLScript OrigEnemyStats;
extern PFUNC_YYGMLScript OrigNewUnitBuffs;
extern PFUNC_YYGMLScript OrigEnemyGetTypes;
extern bool g_SuppressCustomItemStats;
extern bool g_InItemRecount;
extern FNYYErrorShowDialog OrigYYErrorShowDialog;

extern bool g_AutoTestActive;
extern bool g_AutoTestBlockDiskWrites;
extern int  g_AutoTestYYErrorCount;

extern int  g_BattleBackdropDrawnCount;
extern int  g_LastBattleBackdropCardId;
extern bool g_BattleBackdropDirty;
extern bool g_LoggedFightWinGeom;

// Cross-module declarations: card_registry.cpp
void DiscoverEnabledPacks();
std::string ResolvePackAssetPath(const std::string& relFile, const std::string& jsonDir, const std::string& packDir);
CustomCardDef* FindCustomCard(int cid);
CustomCardDef* FindCustomCardByKey(const std::string& key, const std::string& preferPackId = "");
bool IsPaddingCardId(int cid);
void LoadCustomCardDefs();
int DeckMenuGroupForCardType(int ctype);
int DeckMenuTypeKeyForGroup(int grp);
double GmlRgb(int r, int g, int b);
void LoadConfig();
void SaveConfig();
RValue BuildCardTextArray(const CustomCardDef& def);
void ApplyCardFieldsToInstance(CInstance* inst, const CustomCardDef& def);
void ApplyCardFieldsToTileId(double tileId, const CustomCardDef& def);
bool DsListExists(double listId);
bool DsGridExists(double gridId);
int DsListFindCard(double listId, int cardId);
void DsListEnsureContains(double listId, int cardId);
void DsListRemoveAllCard(double listId, int cardId);
void EnsureCampListCoversCustomCards();
void RestoreCampListOriginalSize();
void EnsureCardDeckCoversCustomCards();
void RestoreCardDeckOriginalSize();
void EnsureStatBuildCardListCoversCustomCards();
void RestoreStatBuildCardListOriginalSize();
void SyncCustomCardInGlobalDeck(const CustomCardDef& def);
void SyncAllCustomCardsInGlobalDeck();
void StripCustomAndPaddingIdsFromList(double listId);
void StripCustomIdsFromCardsOpened(std::vector<double>* removedOut);
void RestoreIdsToCardsOpened(const std::vector<double>& ids);
void EnsureCustomCardsInCardsOpened();
void LoadCustomSprites();

// Cross-module declarations: enemy_registry.cpp
CustomEnemyDef* FindCustomEnemy(int eid);
CustomEnemyDef* FindCustomEnemyByKey(const std::string& key, const std::string& preferPackId = "");
void LoadCustomEnemyDefs();
void LoadCustomEnemySprites();
void SyncCustomEnemiesInTypeLists();
void EnsureEnemyStatListsCoverCustomEnemies();
void RestoreEnemyStatListsOriginalSize();
void ApplyCustomEnemyStats(CInstance* self, const CustomEnemyDef& def);
RValue* __cdecl HookEnemyStats(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
void ResolveCardEnemySpawners();

// Cross-module declarations: tile_mechanics.cpp
bool IsRoadTileId(double tid);
bool IsRoadContext(CInstance* self, const CustomCardDef& def);
void ApplyCustomTileVars(double tid, const CustomCardDef& def);
void FixTileRememberInstance(double remId, const CustomCardDef& def);
void SyncMapGridCellForTile(double tid, const CustomCardDef& def);
void TriggerQuickHeal(CInstance* caller, double amount);
long long TileGridKey(int gx, int gy);
GridCellValues ReadAllGridsAt(int gx, int gy);
void WriteAllGridsAt(int gx, int gy, const GridCellValues& v, bool writeImg);
std::vector<BoardTile> CollectBoardTiles(bool includeRoad, bool includeNotRoad);
void EnsureEmptyNotRoadGridVals(const std::vector<BoardTile>& allTiles);
void SetOccupancyGridAt(int gx, int gy, double mapGridVal, bool updateRemember = false, double rememberVal = 0.0);
SavedTileState SnapshotTileState(double tid, int gx, int gy, bool isRoad);
void RestoreTileState(double tid, const SavedTileState& st, int gx, int gy);
double GetHeroCurrentRoadTileId();
void TriggerBoardStatRecalc(CInstance* caller);
void InvalidateBattleBackdropCache();
void DrawCustomBattleBackdrop(CInstance* fightWinInst);
bool TriggerOnPlaceConvertAdjacent(double placedTid, const CustomCardDef& srcDef, CInstance* caller);
bool HasAnyWandererCardDef();
void SaveWandererStateToDisk();
void ClearWandererStateOnDisk();
void RehydrateExpeditionOnLoad(CInstance* caller);
void ReconcileOblivionedWanderers(CInstance* caller);
void ProcessDailyWanderers(CInstance* caller);
bool CheckAndFormMegaFeatures(CInstance* caller);
double SpawnEnemyOnRoadTile(double roadTileId, int enemyId, int maxPerTile);
int TriggerOnPlaceEnemySpawn(double tileId, const CustomCardDef& def);
void ProcessDailyEnemySpawners();

// Cross-module declarations: deck_menu.cpp
bool PointInRect(double px, double py, double x1, double y1, double x2, double y2);
double DeckViewportRight();
bool EnsureDeckScrollSurface();
void ResetDeckVerticalScrollState();
void CaptureDeckMenuGroups();
void UpdateDeckVerticalScrollInput();
void BeginDeckScrollSurfaceFrame(CInstance* menuInst);
void BlitDeckScrollViewportAndBar();
void EnsureCustomDeckCardsInCampMenu();
void SpawnCustomCardInHand(const CustomCardDef& def);

// Cross-module declarations: hooks.cpp
void __cdecl HookYYErrorShowDialog(const char* msg, int bFatal, int a3);
RValue* __cdecl HookTextsAll(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookCardName(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookGoodTile(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookGetTileNormal(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookGetTileChebe(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookGetTileGlow(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookTileAppear(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookMountlightCheck(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookItemRecount(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
CustomBoardStatTotals ComputeCustomBoardStatTotals();
RValue* __cdecl HookCardDeckShuffle(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookCalcDeck(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookSaveGame(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookSndCrd(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
int CodePrePatch(void* rawEvent, void* rawCCAttr);
int CodePostPatch(void* rawEvent, void* rawCCAttr);

// Cross-module declarations: sprite_gen.cpp
bool WriteRgbaPngFile(const char* path, int w, int h, const uint8_t* rgba);
bool ReadPngDimensions(const char* path, int& outW, int& outH);
bool DecodePngToRgba(const char* path, int& outW, int& outH, std::vector<uint8_t>& outRgba);
void MakeBuildAndGlowRgba(const std::vector<uint8_t>& rgba, int w, int h,
                          std::vector<uint8_t>& outBuild, std::vector<uint8_t>& outGlow);
bool LiftRoadFrame0ToLand25x35(const std::vector<uint8_t>& roadRgba, int rw, int rh,
                               std::vector<uint8_t>& outLand);
std::string CreateTempPngPath(const char* tag);
bool WriteTransparentTempPng(int w, int h, std::string& outPath);

// Cross-module declarations: autotest.cpp
void AutoTestEarlyDetect();
void AutoTestInit();
void AutoTestOnEvent(const char* eventName, CInstance* selfInst);

// Cross-module declarations: main.cpp
bool IsYYToolkitInitComplete();
void InitOnMainThread(const char* triggerEvent);

} // namespace CustomCardMod
