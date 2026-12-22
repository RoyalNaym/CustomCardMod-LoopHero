#include "mod_state.hpp"

namespace CustomCardMod {

std::vector<LoadedPackInfo> g_LoadedPacks;
std::vector<CustomCardDef> g_CustomCards;
int g_CustomCardMinId = FIRST_CUSTOM_CARD_ID;
int g_CustomCardMaxId = FIRST_CUSTOM_CARD_ID - 1;

std::vector<CustomEnemyDef> g_CustomEnemies;
int g_CustomEnemyMaxId = FIRST_CUSTOM_ENEMY_ID - 1;
bool g_EnemyAssetsLoaded = false;
bool g_EnemyTypesSynced = false;
int g_OrigStatKillListSize = -1;
int g_OrigStatDeathEnemyListSize = -1;
std::unordered_map<int, int> g_SpawnerTileDayCounter;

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
int  g_DeckCardsPerRow     = 9;
std::vector<bool> g_PrevHotkeyDown;
int  g_LastHeroRoadActive  = -1;
bool g_SeededCurrentCardBag = false;
bool g_LoggedFirstShuffle   = false;
std::unordered_map<int, int> g_MegaTileCardId;
std::unordered_map<int, double> g_MegaFlashAlpha;
std::unordered_set<int> g_CheckedTileRemembers;
double g_AppliedFlatHpBonus = 0.0;

std::unordered_map<int, TileFlashEntry> g_TileFlashAlpha;
std::unordered_map<int, ActiveWanderer> g_WandererSavedUnder;
BoardGridInfo g_BoardGrid;
bool g_LoggedBoardGrid = false;
GridCellValues g_EmptyNotRoadGridVals;
GridCellValues g_OccupiedNotRoadGridVals;
double g_PrevDayTimer = -1.0;
bool g_ExpeditionRehydrated = false;
bool g_WandererDiskCleanInCamp = false;
std::mt19937 g_WanderRng(0x57414E44u);

DeckGroupLayout g_DeckGroups[DECK_GROUP_COUNT];
bool   g_DeckLayoutReady = false;
bool   g_DeckMenuActive = false;
double g_DeckScrollY = 0.0;
double g_DeckTargetScrollY = 0.0;
double g_DeckContentHeight = 288.0;
double g_DeckMaxScrollY = 0.0;
bool   g_DeckVScrollDragging = false;
double g_DeckDragGrabOffset = 0.0;
int    g_DeckScrollSurf = -1;
bool   g_DeckCardTargetPushed = false;
int    g_DeckVisibleCardCount = 0;
int    g_DeckCardsDrawnThisFrame = 0;
bool   g_DeckSurfaceBlittedThisFrame = false;
int    g_DeckTypeMax[DECK_GROUP_COUNT] = {};
int    g_DeckTypeTake[DECK_GROUP_COUNT] = {};
int    g_DeckTypeMin[DECK_GROUP_COUNT] = {};
int    g_DeckCardMin = 7;
int    g_DeckSum = 0;
int    g_DeckCardMax = 15;
double g_DeckMenuX = 12.0;
double g_DeckMenuY = 10.0;
int    g_GoldenCounterSpr = -1;
int    g_ExtenderTopSpr = -1;
int    g_ExtenderMidSpr = -1;
int    g_ExtenderBotSpr = -1;
int    g_BottomBadgeSpr = -1;
bool   g_BottomBadgeAttempted = false;
int    g_BottomBadgeLiveSurf = -1;
bool   g_BottomBadgeCapturedThisFrame = false;
bool   g_LoggedBadgeLiveCapture = false;
bool   g_LoggedDeckMenuGeom = false;
bool   g_LoggedDeckCounters = false;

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
PFUNC_YYGMLScript OrigItemRecount      = nullptr;
PFUNC_YYGMLScript OrigEnemyStats       = nullptr;
PFUNC_YYGMLScript OrigNewUnitBuffs     = nullptr;
PFUNC_YYGMLScript OrigEnemyGetTypes    = nullptr;
bool g_SuppressCustomItemStats         = false;
bool g_InItemRecount                   = false;

FNYYErrorShowDialog OrigYYErrorShowDialog = nullptr;

bool g_AutoTestActive = false;
bool g_AutoTestBlockDiskWrites = false;
int  g_AutoTestYYErrorCount = 0;

int  g_BattleBackdropDrawnCount = 0;
int  g_LastBattleBackdropCardId = -1;
bool g_BattleBackdropDirty = true;
bool g_LoggedFightWinGeom = false;

// ---------------------------------------------------------------------------
// YYToolkit Initialization Completion Check
// ---------------------------------------------------------------------------
namespace {

struct FindGameWindowCtx {
    DWORD pid;
    HWND  hwnd;
};

BOOL CALLBACK EnumGameWindowProc(HWND hwnd, LPARAM lParam) {
    auto* ctx = reinterpret_cast<FindGameWindowCtx*>(lParam);
    DWORD winPid = 0;
    GetWindowThreadProcessId(hwnd, &winPid);
    if (winPid != ctx->pid) return TRUE;
    char cls[64] = {};
    if (GetClassNameA(hwnd, cls, static_cast<int>(sizeof(cls))) > 0 &&
        strcmp(cls, "YYGameMakerYY") == 0) {
        ctx->hwnd = hwnd;
        return FALSE;
    }
    return TRUE;
}

HWND FindGameWindowForCurrentProcess() {
    static HWND s_CachedGameHwnd = nullptr;
    if (s_CachedGameHwnd && IsWindow(s_CachedGameHwnd)) {
        return s_CachedGameHwnd;
    }
    s_CachedGameHwnd = nullptr;
    FindGameWindowCtx ctx{GetCurrentProcessId(), nullptr};
    EnumWindows(EnumGameWindowProc, reinterpret_cast<LPARAM>(&ctx));
    if (ctx.hwnd) {
        s_CachedGameHwnd = ctx.hwnd;
    }
    return s_CachedGameHwnd;
}

} // namespace

bool IsYYToolkitInitComplete() {
    HMODULE hYYTK = GetModuleHandleA("YYToolkit.dll");
    if (!hYYTK) return false;
    HWND hwnd = FindGameWindowForCurrentProcess();
    if (!hwnd) return false;
    LONG_PTR wndProc = GetWindowLongPtrW(hwnd, GWLP_WNDPROC);
    if (!wndProc) return false;
    HMODULE hProcMod = nullptr;
    if (!GetModuleHandleExA(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCSTR>(wndProc),
            &hProcMod)) {
        return false;
    }
    return hProcMod == hYYTK;
}

// ---------------------------------------------------------------------------
// One-time Main-Thread Init
// ---------------------------------------------------------------------------
void InitOnMainThread(const char* triggerEvent) {
    if (g_MainInitAttempted) return;
    g_MainInitAttempted = true;
    g_WanderRng.seed(GetTickCount());
    YYTK::Log(CLR_AQUA, "InitOnMainThread triggered on %s", triggerEvent ? triggerEvent : "<null>");

    AutoTestEarlyDetect();
    DiscoverEnabledPacks();
    LoadCustomEnemyDefs();
    LoadCustomCardDefs();
    ResolveCardEnemySpawners();
    LoadConfig();
    LoadCustomSprites();
    LoadCustomEnemySprites();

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
        {"gml_Script___item_recount",      reinterpret_cast<void*>(HookItemRecount),     reinterpret_cast<void**>(&OrigItemRecount)},
        {"gml_Script___card_deck_shuffle", reinterpret_cast<void*>(HookCardDeckShuffle), reinterpret_cast<void**>(&OrigCardDeckShuffle)},
        {"gml_Script___calc_deck",         reinterpret_cast<void*>(HookCalcDeck),        reinterpret_cast<void**>(&OrigCalcDeck)},
        {"gml_Script___savegame",          reinterpret_cast<void*>(HookSaveGame),        reinterpret_cast<void**>(&OrigSaveGame)},
        {"gml_Script___snd_crd",           reinterpret_cast<void*>(HookSndCrd),          reinterpret_cast<void**>(&OrigSndCrd)},
        {"gml_Script___get_tile_normal",   reinterpret_cast<void*>(HookGetTileNormal),   reinterpret_cast<void**>(&OrigGetTileNormal)},
        {"gml_Script___get_tile_chebe",    reinterpret_cast<void*>(HookGetTileChebe),    reinterpret_cast<void**>(&OrigGetTileChebe)},
        {"gml_Script___get_tile_glow",     reinterpret_cast<void*>(HookGetTileGlow),     reinterpret_cast<void**>(&OrigGetTileGlow)},
        {"gml_Script___enemy_stats",       reinterpret_cast<void*>(HookEnemyStats),      reinterpret_cast<void**>(&OrigEnemyStats)},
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
    OrigNewUnitBuffs  = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Script___new_unit_buffs"));
    OrigEnemyGetTypes = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Script___enemy_get_types"));

    constexpr int totalSpecs = static_cast<int>(sizeof(specs) / sizeof(specs[0]));
    g_HooksInstalled = (installed == totalSpecs);
    YYTK::Log(g_HooksInstalled ? CLR_GREEN : CLR_YELLOW,
              "Init complete: packs=%d, sprites=%s, enemySprites=%s, detours=%d/%d, yyErrHook=%s, HPmax=%p, QuickHeal=%p, customCards=%d, customEnemies=%d, cardsPerRow=%d",
              static_cast<int>(g_LoadedPacks.size()),
              g_AssetsLoaded ? "OK" : "FAIL",
              g_EnemyAssetsLoaded ? "OK" : "FAIL",
              installed,
              totalSpecs,
              yyErrHookOk ? "OK" : "FAIL",
              reinterpret_cast<void*>(OrigHPmax),
              reinterpret_cast<void*>(OrigHeroQuickHeal),
              static_cast<int>(g_CustomCards.size()),
              static_cast<int>(g_CustomEnemies.size()),
              g_DeckCardsPerRow);

    AutoTestInit();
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
    g_DeckScrollSurf = -1;
    g_BottomBadgeSpr = -1;
    g_DeckCardTargetPushed = false;
    Detour::RemoveAll();
    if (YYTK::g_LogFile) {
        fclose(YYTK::g_LogFile);
        YYTK::g_LogFile = nullptr;
    }
    return YYTK_OK;
}

} // namespace CustomCardMod

extern "C" __declspec(dllexport) const char* __PluginGetSDKVersion() {
    return "2.2.1";
}

extern "C" __declspec(dllexport) YYTKStatus PluginEntry(YYTKPlugin* pluginObject) {
    CustomCardMod::g_PluginObject = pluginObject;
    if (CustomCardMod::g_PluginObject) {
        CustomCardMod::g_PluginObject->PluginUnload = CustomCardMod::PluginUnload;
    }

    if (!YYTK::ResolveYYTKExports()) {
        return YYTK_FAIL;
    }

    YYTK::Log(CLR_GOLD, "Custom Card Mod (Template Placeholders) loaded.");
    HANDLE th = CreateThread(nullptr, 0, CustomCardMod::ResolveCoreThread, nullptr, 0, nullptr);
    if (th) CloseHandle(th);
    return YYTK_OK;
}
