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

enum class ResourceTrigger {
    OnPlace = 0,
    Daily,
    OnPass,
    OnLoop,
    OnTransform
};

struct ResourceDropSpec {
    ResourceTrigger trigger = ResourceTrigger::OnPlace;
    int resId = -1;            // 0..23 matching Loop Hero's [res] table
    std::string resPool;       // Optional vanilla random pool: "simple", "rare", "chunk"
    int amount = 1;
    double chance = 1.0;
    int intervalDays = 1;

    bool IsValid() const {
        return (resId >= 0 || !resPool.empty()) && amount > 0 && chance > 0.0;
    }
};

struct AdjacencyTransformRule {
    std::vector<int> neighborIds;
    std::vector<std::string> neighborKeys;
    bool anyOccupied = false;
    int minNeighbors = 1;
    bool includeDiagonals = false;
    int resultId = -1;
    std::string resultKey;
    int neighborResultId = -1;
    std::string neighborResultKey;
    bool transformAllMatchingNeighbors = false;
    bool hasResourceDrop = false;
    ResourceDropSpec resourceDrop;
    int soundCardId = -1;
};

struct RadiusAuraSpec {
    bool enabled = false;
    int radius = 1;
    bool square = true;
    int spawnCapReduction = 0;
    double heroMoveSpeed = 0.0;
    double heroAttackSpeed = 0.0;
    double heroDefense = 0.0;
    double heroAttack = 0.0;
    double heroMagicDamage = 0.0;
    double heroEvasion = 0.0;
    double heroCritChance = 0.0;
    double heroVampirism = 0.0;
    double heroRegen = 0.0;
    double enemyAttackSpeed = 0.0;
    double enemyDamageMult = 1.0;
    double enemyHpMult = 1.0;
    double enemyDefenseBonus = 0.0;
    bool hasAuraColor = false;
    double auraColorGml = 0.0;
};

struct BattleJoinSpec {
    bool enabled = false;
    int radius = 1;
    bool square = true;
    std::string enemyKey;
    int enemyId = -1;
    double chance = 1.0;
    int maxJoins = 1;

    bool IsValid() const {
        return enabled && enemyId >= 0 && radius >= 1 && chance > 0.0 && maxJoins >= 1;
    }
};

struct LoadedPackInfo {
    std::string id;
    std::string name;
    std::string author;
    std::string version;
    std::string description;
    std::string dirPath;
    std::string iconFile;
    int iconSpr = -1;
    bool enabled = true;        // loaded at startup
    bool pendingEnabled = true; // desired state saved to config.ini
    int cardCount = 0;
    int enemyCount = 0;
};

struct EnemyTraitSpec {
    std::string name;
    int minChapter = 1; // 1..4 (compared against global.difficulty + 1)
    double value = -1.0; // optional override (thickhide/bony value, or impenetrable incoming dmg multiplier)
};

struct CoinFlipEncounterSpec {
    bool enabled = false;
    double headsChance = 0.5;
    std::string firstHeadsDialogKey;
    std::string firstTailsDialogKey;
    std::string repeatHeadsDialogKey;
    std::string repeatTailsDialogKey;
    std::string afterFirstDialogKey;
    bool skipRepeatDialogue = false;
    std::string bystanderHoistFile;
    std::string bystanderHeadsFile;
    std::string bystanderTailsFile;
    int bystanderHoistSpr = -1;
    int bystanderHeadsSpr = -1;
    int bystanderTailsSpr = -1;
    int flipIdleFrames = 24;
    int flipHoistFrames = 30;
    int flipRevealFrames = 24;
    std::string headsEnemyKey;
    int headsEnemyId = -1;
    std::string headsDestroyTileCardKey;
    int headsDestroyTileCardId = -1;
    int tailsEnemyId = 7;
    int tailsCount = 3;
    int tailsAltEnemyId = 22;
    double tailsAltChance = 0.12;
    double tailsAltChanceCh4 = -1.0;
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

    // Optional native combat traits (optionally gated by chapter 1..4)
    std::vector<EnemyTraitSpec> traits;
    double customImpenetrableMult = -1.0; // <0 = vanilla variables.ini (0.2 = 80% DR); e.g. 0.8 = 20% DR

    // Optional ramping-crit / crit-linked alternate attack / splash mechanics
    double critGainPerHit = 0.0;
    bool   attackAltOnCrit = false;
    double critSplashRatio = 0.0;
    bool   critSplashOnEvade = true;
    std::string customSkillText;
    int customSkillMinChapter = 1;
    int customSkillIcon = 31; // s_buffs_skills frame (31 = Heavy Hitter)
    int customSkillId = -1;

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

    std::string appearFile;
    int appearFrames = 0;
    int appearSpr    = -1;
    double appearDropPx = 0.0;
    int appearFallTicks = 16;
    int appearLandTicks = 10;

    std::string attackFile;
    int attackFrames = 0;
    int attackSpr    = -1;

    std::string attackAltFile;
    int attackAltFrames = 0;
    int attackAltSpr    = -1;
    double attackAltChance = 0.25;

    int battleOriginX = 0;
    int battleOriginY = 0;
    bool centerWhenSolo = false;

    std::string hurtFile;
    int hurtFrames = 0;
    int hurtSpr    = -1;

    std::string deathFile;
    int deathFrames = 0;
    int deathSpr    = -1;

    // Optional custom .ogg or named vanilla audio references
    std::string appearSoundPath;
    std::string appearSoundVanillaName;
    int appearSndId = -1;
    std::string attackSoundPath;
    std::string attackSoundVanillaName;
    int attackSndId = -1;
    std::string attackAltSoundPath;
    std::string attackAltSoundVanillaName;
    int attackAltSndId = -1;
    std::string hurtSoundPath;
    std::string hurtSoundVanillaName;
    int hurtSndId = -1;
    std::string deathSoundPath;
    std::string deathSoundVanillaName;
    int deathSndId = -1;

    // Optional Encyclopedia / Bestiary metadata
    std::string description;
    std::vector<std::string> lore;
    std::string encycloIconFile;
    int encycloIconSpr = -1;
    int encycloIconOffsetX = 0;
    int encycloIconOffsetY = 0;
    std::string encycloFrameFile;
    int encycloFrameSpr = -1;
    int encycloFrameW = 0;
    int encycloFrameH = 0;
    int encycloSection = 0; // 0=Common enemies, 1=Bosses, 2=Secret bosses
    int encycloInitialArticles = 0;
    int unlockedLoreCount = 0;
    bool encycloUnlocked = true;
    bool encycloHidden = false;
    bool isBystander = false;
    bool encycloUnlockOnEncounter = false;
    bool encounteredEver = false;
    int killCount = 0;
    CoinFlipEncounterSpec coinFlip;

    bool HasRequiredSprites() const {
        return mapIconSpr >= 0 && idleSpr >= 0 && attackSpr >= 0 && deathSpr >= 0;
    }
    bool HasCoinFlipEncounter() const {
        return coinFlip.enabled && coinFlip.headsEnemyId >= 0;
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
    int landFrames = 0;          // 0 = auto-infer from PNG width / 25 when w > 25 && (w % 25) == 0 && h == 35
    double landFps = 4.0;
    bool landAnimOnWander = false;
    int landAnimNormalSpr = -1;
    int landAnimBuildSpr = -1;
    int landAnimGlowSpr = -1;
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
    std::string wanderOccupantEnemyKey;
    int    wanderOccupantEnemyId = -1;
    int    wanderOccupantReplenishDays = 4;
    bool   wanderOccupantReadyOnPlace = true;
    bool   effBattleBackdropAdjacent = false;

    // Optional enemy spawner effect (works for custom or vanilla enemy IDs)
    std::string spawnEnemyKey;
    int    spawnEnemyId = -1;
    int    spawnIntervalDays = 1;
    double spawnChance = 1.0;
    int    spawnMaxPerTile = 4;
    bool   spawnOnPlace = false;
    bool   spawnOnAdjacentRoad = false;

    // Resource drops, loop-completion heal, and adjacency transformations
    std::vector<ResourceDropSpec> resourceDrops;
    double effLoopHeal = 0.0;
    std::vector<AdjacencyTransformRule> adjacencyTransforms;

    // Custom .ogg or named vanilla placement sound, radius auras, and battle join
    std::string customSoundPath;
    std::string customSoundVanillaName;
    int customSoundId = -1;
    RadiusAuraSpec radiusAura;
    BattleJoinSpec battleJoin;

    // Optional Encyclopedia / Bestiary metadata
    std::string encycloNotes;
    std::vector<std::string> lore;
    int encycloInitialArticles = 0;
    int unlockedLoreCount = 0;
    bool encycloUnlocked = true;
    bool encycloHidden = false;

    bool HasAnimatedLand() const { return landAnimNormalSpr >= 0 && landFrames > 1; }
    bool HasRadiusAura() const { return radiusAura.enabled && radiusAura.radius >= 1; }
    bool HasBattleJoin() const { return battleJoin.IsValid(); }
    bool HasMegaSprites() const { return megaNormalSpr >= 0; }
    bool HasRoadSprites() const { return roadNormalSpr >= 0; }
    bool HasBattleBackdrop() const { return battleBackdropSpr >= 0; }
    bool HasEnemySpawner() const { return spawnEnemyId >= 0 && spawnIntervalDays >= 1 && spawnChance > 0.0; }
    bool HasWanderOccupant() const { return effWanderDaily && wanderOccupantEnemyId >= 0; }
};

// CallbackCore exports
using FNCoreReady = bool(*)();
using FNPatchCallback = int(*)(void* codeEvent, void* rawCCAttr);
using FNInstallPatch = void(*)(FNPatchCallback);

struct CallbackCoreAttributes {
    int call;
};
constexpr int CC_CALL_CANCELLED = 0;  // Set by CallbackCore in PostPatch when a PrePatch returned CC_RETURN_CANCEL
constexpr int CC_RETURN_CANCEL  = -1; // Return value from CodePrePatch that tells CallbackCore to skip CallOriginal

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
    bool occupantReady = true;
    int occupantCooldownDays = 0;
    int stepFrame = 0;
    double occupantInstId = -1.0; // Runtime only; not persisted to disk
};

struct ActiveCoinFlipBattle {
    bool active = false;
    int fightWinId = -1;
    double roadTileId = -1.0;
    int triggerEnemyId = -1;
    int sourceCardId = -1;
    bool isHeads = false;
    bool waitingForDialogToOpen = false;
    bool waitingForDialogToClose = false;
    int waitOpenFrames = 0;
    bool enemiesSpawned = false;
    bool headsEnemyKilled = false;
    int lastAliveEnemyCount = 0;
    int headsEnemyId = -1;
    int tailsEnemyId = 7;
    int tailsCount = 3;
    int tailsAltEnemyId = 22;
    double tailsAltChance = 0.12;
    std::string afterFirstDialogKey;
    std::string pendingDialogId;
    double bystanderInstId = -1.0;
    int bystanderHoistSpr = -1;
    int bystanderHeadsSpr = -1;
    int bystanderTailsSpr = -1;
    int flipPhase = 0;       // 0=none/dialog-driven, 1=idle_beat, 2=hoist_beat, 3=reveal_beat, 4=done
    int flipPhaseFrames = 0;
    int flipIdleFrames = 24;
    int flipHoistFrames = 30;
    int flipRevealFrames = 24;
    bool bystanderDying = false;
    bool bystanderTempHiddenForArcher = false;
    double bystanderTempHiddenListId = -1.0;
    bool bystanderMadeHostile = false;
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

// Header PACKS button (left of native X close button at 466..504) and full-window CARD PACKS overlay
constexpr double PACKS_BTN_X1     = 414.0;
constexpr double PACKS_BTN_Y1     = 14.0;
constexpr double PACKS_BTN_X2     = 461.0;
constexpr double PACKS_BTN_Y2     = 31.0;
constexpr double PACKS_LIST_X     = DECK_VP_X1;               // 21.0
constexpr double PACKS_LIST_Y     = DECK_VP_Y1;               // 36.0
constexpr double PACKS_LIST_W     = DECK_VP_X2 - DECK_VP_X1;  // 466.0
constexpr double PACKS_LIST_H     = DECK_VP_H;                // 287.0
constexpr double PACKS_ROW_H      = 54.0;
constexpr double PACKS_ROW_PITCH  = 60.0;
constexpr double PACKS_CLOSE_X1   = 466.0;
constexpr double PACKS_CLOSE_Y1   = 13.0;
constexpr double PACKS_CLOSE_X2   = 504.0;
constexpr double PACKS_CLOSE_Y2   = 32.0;
constexpr double PACKS_BACK_X1    = 206.0;
constexpr double PACKS_BACK_Y1    = 329.0;
constexpr double PACKS_BACK_X2    = 318.0;
constexpr double PACKS_BACK_Y2    = 346.0;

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

struct StrippedPediaSeenNum {
    int keyKind = VALUE_INT64;
    long long keyI64 = 0;
    int keyI32 = 0;
    double keyDouble = 0.0;
    double val = 1.0;
};

struct CustomSpeakerDef {
    std::string packId;
    std::string key;
    std::string portraitFile;
    int frames = 0;
    double fps = 6.0;
    int originX = 0;
    int originY = 0;
    int portraitSpr = -1;
    std::string talkSoundPath;
    std::string talkSoundVanillaName;
    int talkSndId = -1;
};

enum class DialogueTriggerType {
    Manual = 0,
    CardPlace,
    CardTransform,
    EnemyEncounter,
    EnemyKill,
    CampEnter,
    ExpeditionStart
};

struct CustomDialogueLine {
    int speakerIdx = 0;
    std::string text;
};

struct CustomDialogueDef {
    std::string packId;
    std::string key;
    std::string configKey;
    std::string dialogId;
    std::string title;
    std::vector<std::string> speakers;
    std::vector<CustomDialogueLine> lines;
    DialogueTriggerType triggerType = DialogueTriggerType::Manual;
    std::string triggerCardKey;
    std::string triggerEnemyKey;
    int triggerCardId = -1;
    int triggerEnemyId = -1;
    bool triggerOnce = true;
    int hotkeyVk = 0;
    bool seen = false;
    std::string encycloEnemyKey;
    std::string encycloCardKey;
    std::string encycloSlot; // "encounter", "kill", "alt_encounter", "alt_kill", "custom", ""
    int encycloEnemyId = -1;
    int encycloCardId = -1;
    bool encycloUnlockedByDefault = false;
    bool usesNativeEnemySlot = false;
    std::vector<std::string> alsoUnlockKeys;
};

struct EncycloSaveBackup {
    std::vector<double> trimmedPedia0Values;
    std::vector<double> trimmedPedia1Values;
    std::vector<std::pair<std::string, double>> strippedSeenStrKeys;
    std::vector<StrippedPediaSeenNum> strippedSeenNumKeys;
    std::vector<std::string> strippedDialoguesOpen;
};

using FNYYErrorShowDialog = void(__cdecl*)(const char* msg, int bFatal, int a3);

// Shared runtime globals (defined in main.cpp)
extern std::vector<LoadedPackInfo> g_AllDiscoveredPacks;
extern std::vector<LoadedPackInfo> g_LoadedPacks;
extern bool   g_PacksModalOpen;
extern double g_PacksScrollY;
extern double g_PacksTargetScrollY;
extern double g_PacksMaxScrollY;
extern int    g_PacksScrollSurf;
extern bool   g_PacksVScrollDragging;
extern double g_PacksDragGrabOffset;
extern int    g_PacksCloseCooldownFrames;
extern bool   g_PacksOverlayDrawnThisFrame;
extern int    g_PacksCursorPreDrawCount;
extern int    g_PacksBlockedEventCount;
extern int    g_PacksCancelledPostCount;
extern double g_DeckCloseBtnX;
extern double g_DeckCloseBtnY;
extern int    g_PacksHoveredControlId;
extern int    g_PacksPressedBtnId;
extern std::vector<CustomCardDef> g_CustomCards;
extern int g_CustomCardMinId;
extern int g_CustomCardMaxId;

extern std::vector<CustomEnemyDef> g_CustomEnemies;
extern int g_CustomEnemyMaxId;
extern bool g_EnemyAssetsLoaded;
extern bool g_EnemyTypesSynced;
extern int g_OrigStatKillListSize;
extern int g_OrigStatDeathEnemyListSize;
extern int g_OrigEncycloMonsterCount;
extern int g_OrigPediaList0Size;
extern int g_OrigPediaList1Size;
extern bool g_LoggedEncycloStructure;
extern int g_EncycloCustomCardDrawCount;
extern int g_EncycloCustomEnemyDrawCount;
extern bool g_InEncyclopediaDraw;
extern double g_ActiveCustomImpenetrableMult;
extern std::vector<CustomSpeakerDef> g_CustomSpeakers;
extern std::vector<CustomDialogueDef> g_CustomDialogues;
extern std::vector<bool> g_PrevDialogueHotkeyDown;
extern std::string g_QueuedDialogueId;
extern int g_QueuedDialogueDelayFrames;
extern std::unordered_set<int> g_DialogSeenFightWinIds;
extern std::unordered_set<int> g_DialogPendingKillEnemyIds;
extern bool g_CampEnterDialogueChecked;
extern bool g_ExpStartDialogueChecked;
extern int g_CampSettleFrames;
extern int g_ExpSettleFrames;
extern int g_CustomDialoguePlayedCount;
extern int g_CustomSpeakerFaceResolveCount;
extern CInstance* g_LastCreatedDialogInst;
extern std::unordered_map<int, int> g_SpawnerTileDayCounter;
extern std::unordered_map<int, int> g_DailyResourceDayCounter;
extern double g_AnimTileElapsedSec;
extern int g_BlankLandSpr;
extern int g_AnimTileDrawMask;
extern std::vector<int> g_LoadedAudioStreams;
extern double g_AppliedHeroMoveSpeedAura;
extern int g_LastJoinedFightWinId;
extern int g_LastBattleJoinedCount;
struct EnemyCritState {
    double trackedCritChan = 0.0; // Loop Hero native 0.0..1.0 fraction
    bool swingActive = false;
    bool swingIsCrit = false;
};

extern std::unordered_map<int, int> g_EnemyLastHurtCount;
extern std::unordered_set<int> g_EnemyPlayedDeathSnd;
extern std::unordered_map<int, EnemyCritState> g_EnemyCritState;
extern bool g_InCustomSplashDamage;
extern int g_CustomSplashTriggeredCount;
extern int g_CustomCritResetCount;
extern double g_LastCustomCritBaseDmg;
extern double g_LastCustomCritMult;
extern double g_LastCustomCritSplashDmg;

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
extern int    g_PacksBackFrameSpr;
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
extern PFUNC_YYGMLScript OrigResourceGet;
extern PFUNC_YYGMLScript OrigCampHeal;
extern PFUNC_YYGMLScript OrigEnemySpawnDirection;
extern PFUNC_YYGMLScript OrigEnemySummon;
extern PFUNC_YYGMLScript OrigRangeEnemyCreate;
extern PFUNC_YYGMLScript OrigIsEntryUnlocked;
extern PFUNC_YYGMLScript OrigEncyclopediaDraw;
extern PFUNC_YYGMLScript OrigEncyclopediaDrawEnemySprite;
extern PFUNC_YYGMLScript OrigDrawSetFont;
extern PFUNC_YYGMLScript OrigFileIniKeyExists;
extern PFUNC_YYGMLScript OrigFileIniReadString;
extern PFUNC_YYGMLScript OrigFileIniReadReal;
extern PFUNC_YYGMLScript OrigFileIniSectionExists;
extern PFUNC_YYGMLScript OrigDialogFaces;
extern PFUNC_YYGMLScript OrigDialog;
extern PFUNC_YYGMLScript OrigEncycloLineDraw;
extern PFUNC_YYGMLScript OrigHeroDamage;
extern PFUNC_YYGMLScript OrigEnemyDamage;
extern PFUNC_YYGMLScript OrigSkillText;
extern bool g_SuppressCustomItemStats;
extern bool g_InItemRecount;
extern FNYYErrorShowDialog OrigYYErrorShowDialog;

extern bool g_AutoTestActive;
extern bool g_AutoTestBlockDiskWrites;
extern int  g_AutoTestYYErrorCount;
extern int  g_AutoTestForceCoinFlip;
extern ActiveCoinFlipBattle g_ActiveCoinFlipBattle;

extern int  g_BattleBackdropDrawnCount;
extern int  g_LastBattleBackdropCardId;
extern bool g_BattleBackdropDirty;
extern bool g_LoggedFightWinGeom;

// Cross-module declarations: card_registry.cpp
void DiscoverEnabledPacks();
void LoadPackIconSprites();
void SavePackEnabledConfig(const LoadedPackInfo& pack);
bool HasPendingPackToggleChanges();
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
bool ResolveSoundReference(const std::string& raw, const std::string& jsonDir, const std::string& packDir,
                           std::string& outFilePath, std::string& outVanillaName);
int LoadCustomOrVanillaSound(const std::string& filePath, const std::string& vanillaName);
void PlayCustomOrVanillaSound(int sndId);
void UnloadCustomAudioStreams();
int ParseHotkeyVk(const JsonValue* v);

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
RValue* __cdecl HookSkillText(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
double ResolveCustomImpenetrableMultForInst(CInstance* self);
int EnsureCustomEnemyEncycloFrameSprite(CustomEnemyDef& def);
void ClearEnemyCritState();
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
double SpawnEnemyOnRoadTile(double roadTileId, int enemyId, int maxPerTile, bool ignoreSpawnCap = false);
void RemoveMapEnemyFromTile(double roadTileId, double enemyInstId);
void SyncWandererOccupantOnTile(int tileIntId, bool isRoad, const CustomCardDef& wDef, ActiveWanderer& aw);
void DestroyWandererTileAt(double roadTileId, CInstance* caller);
void OnBattleStartCoinFlip(CInstance* fightWin);
void TickActiveCoinFlipBattle(CInstance* caller);
void TriggerBystanderDeathOnHeadsKill();
bool IsCoinFlipBystanderHostile();
void HideBystanderDuringRangeAllyStep();
void RestoreBystanderAfterRangeAllyStep();
void ResetActiveCoinFlipBattle();
void StartCustomEnemyAppearAnim(CInstance* self, const CustomEnemyDef& def);
void TickCustomEnemyAppearAnims();
void ClearCustomEnemyAppearAnims();
int TriggerOnPlaceEnemySpawn(double tileId, const CustomCardDef& def);
void ProcessDailyEnemySpawners();
int ComputeAnimatedTileFrame(const CustomCardDef& def, int tileInstId = -1);
bool TriggerResourceDrop(CInstance* caller, const ResourceDropSpec& spec, double wx, double wy);
void ProcessResourceDropsForTile(CInstance* caller, double tid, const CustomCardDef& def, ResourceTrigger trigger);
void ProcessDailyResourceDrops(CInstance* caller);
void ProcessOnLoopCompleted(CInstance* caller);
bool ProcessAdjacencyTransforms(CInstance* caller);
bool TileWithinRadius(int gx1, int gy1, int gx2, int gy2, int radius, bool square);
int ComputeCustomSpawnCapReductionAt(int gx, int gy);
double ComputeHeroMoveSpeedAuraAt(int gx, int gy);
void SyncHeroMoveSpeedAura(bool forceStrip = false);
void ApplyBattleEnemyAuras(CInstance* fightEnemyInst);
int ProcessBattleJoinOnFightStart(CInstance* fightWinInst);
void UpdateFrameRoadAuraOverlay();
void ResetFrameRoadAuraOverlay();
void DrawCustomRoadAuraOverlay(CInstance* roadInst);

// Cross-module declarations: deck_menu.cpp
bool PointInRect(double px, double py, double x1, double y1, double x2, double y2);
double DeckViewportRight();
bool EnsureDeckScrollSurface();
void ResetDeckVerticalScrollState();
void CaptureDeckMenuGroups();
void UpdateDeckVerticalScrollInput();
void BeginDeckScrollSurfaceFrame(CInstance* menuInst);
void BlitDeckScrollViewportAndBar();
void DrawDeckPacksOverlay(bool drawToGui);
bool RequestCleanGameRestart();
void SyncDeckCloseButtonPos();
void GetPacksHeaderBtnRect(double& x1, double& y1, double& x2, double& y2);
void GetPacksCloseBtnRect(double& x1, double& y1, double& x2, double& y2);
bool PlayUiButtonSound(bool isClick);
void ApplyDeckVerticalPositions();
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
RValue* __cdecl HookCampHeal(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookEnemySpawnDirection(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookHeroDamage(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookEnemyDamage(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookFileIniReadReal(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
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
bool ExtractStripFrame0Rgba(const std::vector<uint8_t>& stripRgba, int stripW, int stripH,
                            int frameW, std::vector<uint8_t>& outFrame0);
bool FitRgbaIntoCanvas(const std::vector<uint8_t>& srcRgba, int srcW, int srcH,
                       int dstW, int dstH, std::vector<uint8_t>& outRgba);
void FlipRgbaHorizontal(std::vector<uint8_t>& rgba, int w, int h);
bool Crop1to1IntoCanvas(const std::vector<uint8_t>& srcRgba, int srcW, int srcH,
                        int dstW, int dstH, std::vector<uint8_t>& outRgba,
                        int cropOffsetX = 0, int cropOffsetY = 0);
std::string CreateTempPngPath(const char* tag);
bool WriteTransparentTempPng(int w, int h, std::string& outPath);

// Cross-module declarations: encyclopedia.cpp
void SyncEncyclopediaLists();
void StripCustomEncyclopediaSaveData(EncycloSaveBackup& backup);
void RestoreCustomEncyclopediaSaveData(const EncycloSaveBackup& backup);
RValue* __cdecl HookIsEntryUnlocked(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookEncyclopediaDraw(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookEncyclopediaDrawEnemySprite(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookFileIniKeyExists(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookFileIniReadString(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
void PostPatchEncycloButtonOther10(CInstance* self);
void PostPatchEncycloRazdelOpenOther10(CInstance* self);
std::string NormalizeGmlText(const std::string& raw);

// Cross-module declarations: dialogue.cpp
void LoadCustomSpeakerDefs();
void LoadCustomDialogueDefs();
void ResolveDialogueTargets();
void LoadCustomSpeakerAssets();
CustomSpeakerDef* FindCustomSpeaker(const std::string& tag);
CustomDialogueDef* FindCustomDialogueByDialogId(const std::string& dialogId);
CustomDialogueDef* FindCustomDialogueByKey(const std::string& key, const std::string& preferPackId = "");
bool MatchCustomDialogueIniSection(const char* section);
bool MatchCustomDialogueIniKey(const char* section, const char* key, bool& outFound, std::string& outVal);
RValue* __cdecl HookFileIniSectionExists(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
RValue* __cdecl HookDialogFaces(CInstance* self, CInstance* other, RValue* result, int argc, RValue** args);
void SyncCustomDialoguesOpenList();
void StripCustomDialoguesOpen(EncycloSaveBackup& backup);
void RestoreCustomDialoguesOpen(const EncycloSaveBackup& backup);
void QueueCustomDialogue(const std::string& dialogId, int delayFrames = 0);
void MarkCustomDialogueSeen(CustomDialogueDef& def, bool saveToDisk = true);
bool LaunchCustomDialogueNow(CustomDialogueDef& def);
void OnCardPlacedDialogue(int cardId);
void OnCardTransformedDialogue(int resultCardId);
void OnBattleStartDialogue(CInstance* fightWin);
void OnCustomEnemyDiedInBattle(int enemyId);
void OnCampTickDialogues();
void OnExpeditionTickDialogues();
void ResetExpeditionDialogueState();
void PostPatchEncyclopediaDialogues(CInstance* encycloSelf, double argX, double argY);

// Cross-module declarations: DevTools/autotest.cpp (compiled only when CUSTOMCARD_ENABLE_AUTOTEST is defined)
#ifdef CUSTOMCARD_ENABLE_AUTOTEST
void AutoTestEarlyDetect();
void AutoTestInit();
void AutoTestOnEvent(const char* eventName, CInstance* selfInst);
#else
inline void AutoTestEarlyDetect() {}
inline void AutoTestInit() {}
inline void AutoTestOnEvent(const char*, CInstance*) {}
#endif

// Cross-module declarations: main.cpp
bool IsYYToolkitInitComplete();
void InitOnMainThread(const char* triggerEvent);

} // namespace CustomCardMod
