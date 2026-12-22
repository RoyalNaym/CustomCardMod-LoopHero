#include "mod_state.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_set>
#include <vector>

namespace CustomCardMod {

namespace {

enum class AutoTestPhase {
    Inactive = 0,
    WaitTitle,
    WaitTitleClickContinue,
    WaitAfterContinue,
    ExpeditionWaitBattleEnd,
    ExpeditionTriggerRetreat,
    ExpeditionConfirmRetreat,
    WaitCampAfterRetreat,
    CampOpenExpMenu,
    CampOpenDeckMenu,
    CampVerifyDeckMenu,
    CampPairedHoverShot,
    CampScrollBottomShot,
    CampSwitchDecksTest,
    CampCloseDeckMenu,
    CampStartExpedition,
    WaitExpeditionFromCamp,
    ExpeditionPrepare,
    ExpeditionRunCore,
    ExpeditionAllStatsSpawn,
    ExpeditionAllStatsWaitShot,
    ExpeditionAllStatsVerify,
    ExpeditionClusterSpawn,
    ExpeditionClusterWaitShot,
    ExpeditionClusterVerifyAndCleanup,
    ExpeditionCleanWaitShot,
    ExpeditionBattleBackdropSetup,
    ExpeditionBattleBackdropRoadWait,
    ExpeditionBattleBackdropAdjSetup,
    ExpeditionBattleBackdropAdjWait,
    ExpeditionBattleBackdropCleanup,
    ExpeditionCustomEnemyWaitIdle,
    ExpeditionCustomEnemySetup,
    ExpeditionCustomEnemyMapWait,
    ExpeditionCustomEnemyWalkWait,
    ExpeditionCustomEnemyBattleVerify,
    ExpeditionCustomEnemyFightWait,
    Finish,
    Done
};

struct AutoTestCheck {
    std::string name;
    std::string status; // "PASS", "FAIL", "SKIP"
    std::string detail;
};

struct StatSnapshot {
    double suplBonusHp = 0.0;
    double hpMax = 0.0;
    double hpBonus = 1.0;
    double attMag = 0.0;
    double meadowHeal = 0.0;
    double xpBonus = 0.0;
    double attSpdFoeOasis = 1.0;
    double attSpdBonus = 0.0;
    double itmAtt = 0.0;
    double itmDmg = 0.0;
    double itemDmgAll = 0.0;
    double itmDef = 0.0;
    double defTotal = 0.0;
    double itmHpMag = 0.0;
    double itmReturnDmg = 0.0;
    double itemRegen = 0.0;
    double itmVamp = 0.0;
    double itemEvade = 0.0;
    double itmEvade = 0.0;
    double itemCounter = 0.0;
    double itmCritChan = 0.0;
    double itmCritPerc = 0.0;
    double itmSkelMax = 0.0;
    double itmSkelPower = 0.0;
    double itmSkelProf = 0.0;
    double itmLvlPlus = 0.0;
};

struct SpawnedTestTile {
    double tid = -1.0;
    int gx = 0;
    int gy = 0;
};

AutoTestPhase g_ATPhase = AutoTestPhase::Inactive;
std::string g_ATSuite = "full";
std::string g_ATEntryMode = "unknown";
bool g_ATCaptureScreenshots = true;
bool g_ATFreshExpedition = true;
int g_ATTimeoutFrames = 3600;
int g_ATTotalFrames = 0;
int g_ATPhaseFrames = 0;
bool g_ATReportWritten = false;
bool g_ATGameEndCalled = false;

int g_IntroSkipTick = 0;
bool g_SpaceHeld = false;
bool g_LoggedBattleWait = false;
int g_RetreatMethodTried = 0;
int g_RetreatFallbackWait = 0;
double g_RetreatDeadBtnId = -1.0;
CInstance* g_RetreatDeadBtnInst = nullptr;
bool g_DeadBtnAlarm11Tried = false;
CInstance* g_CampGameBtnInst = nullptr;
double g_CampGameBtnId = -1.0;
bool g_CampGameAlarm0Tried = false;
CInstance* g_CachedContinueInst = nullptr;

std::vector<AutoTestCheck> g_ATChecks;
std::vector<std::string> g_ATScreenshots;

// Button event pointers resolved in AutoTestInit
PFUNC_YYGMLScript FnContinueOther10 = nullptr;
PFUNC_YYGMLScript FnRetreatMouse7 = nullptr;
PFUNC_YYGMLScript FnDeadButtonOther10 = nullptr;
PFUNC_YYGMLScript FnDeadButtonAlarm11 = nullptr;
PFUNC_YYGMLScript FnMenuOpenOther10 = nullptr;
PFUNC_YYGMLScript FnSaveMenuRetreat10 = nullptr;
PFUNC_YYGMLScript FnCampGameMouse4 = nullptr;
PFUNC_YYGMLScript FnCampGameAlarm0 = nullptr;
PFUNC_YYGMLScript FnDeckBtnOther10 = nullptr;
PFUNC_YYGMLScript FnMenuCloseOther10 = nullptr;
PFUNC_YYGMLScript FnCampExpStartOther10 = nullptr;
PFUNC_YYGMLScript FnSwapDeck = nullptr;

// Cluster test state across rendered frames
StatSnapshot g_ClusterBaseStats{};
std::vector<SpawnedTestTile> g_ClusterTiles;
bool g_ClusterFormed = false;
int g_ClusterCardId = -1;
int g_MegaCardId = -1;
std::string g_PendingShotName;
bool g_LoggedShotDiag = false;
int g_LastIntroNum = -1;

// All-stats test state across rendered frames
CustomCardDef g_SavedCard65{};
bool g_AllStatsCardSaved = false;
StatSnapshot g_AllStatsBase{};
StatSnapshot g_AllStatsSingle{};
double g_AllStatsLandTid = -1.0;
int g_AllStatsGx = 0;
int g_AllStatsGy = 0;

// Battle backdrop test state
double g_BBFightWinId = -1.0;
double g_BBTargetTileId = -1.0;
int g_BBTargetGx = 0;
int g_BBTargetGy = 0;
int g_BBOrigWinRidx = 0;
SavedTileState g_BBSavedTarget{};
bool g_BBTargetSaved = false;
double g_BBAdjTileTid = -1.0;
int g_BBAdjGx = 0;
int g_BBAdjGy = 0;
bool g_BBRoadOk = false;
int g_BBRoadDraws = 0;
int g_BBRoadCardId = -1;

// Custom enemy & spawner test state
double g_CETargetRoadTid = -1.0;
double g_CESpawnerTid = -1.0;
int g_CESpawnerGx = 0;
int g_CESpawnerGy = 0;
double g_CEMapEnemyId = -1.0;
bool g_CEMapOk = false;
int g_CEMapListCount = 0;
int g_CEMapSprActual = -1;
int g_CEBattleSettle = 0;
bool g_CEBattleOk = false;
std::string g_CEBattleDetail;
double g_CEXpBefore = 0.0;
double g_CEKillsBefore = 0.0;
int g_CENewPerkBefore = 0;
int g_CEWaitFrames = 0;
double g_PairedHoverInstId = -1.0;
int g_BBWaitFrames = 0;

// ---------------------------------------------------------------------------
// Path & JSON helpers
// ---------------------------------------------------------------------------
void GetAutoTestPath(char* out, size_t cap, const char* relName) {
    snprintf(out, cap, "%s\\Assets\\CustomCard\\%s", YYTK::g_ExeDir, relName);
}

void AppendJsonEscapedAT(std::string& out, const std::string& s) {
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
}

void RecordCheck(const char* name, const char* status, const std::string& detail) {
    AutoTestCheck c;
    c.name = name ? name : "";
    c.status = status ? status : "FAIL";
    c.detail = detail;
    g_ATChecks.push_back(c);

    YYTKColor col = CLR_GREEN;
    if (c.status == "FAIL") col = CLR_RED;
    else if (c.status == "SKIP") col = CLR_YELLOW;
    YYTK::Log(col, "[AutoTest] %s %s: %s", c.status.c_str(), c.name.c_str(), c.detail.c_str());
}

void RecordBool(const char* name, bool ok, const std::string& detail) {
    RecordCheck(name, ok ? "PASS" : "FAIL", detail);
}

void WriteAutoTestReport() {
    if (g_ATReportWritten) return;
    g_ATReportWritten = true;

    int passed = 0;
    int failed = 0;
    int skipped = 0;
    for (const auto& c : g_ATChecks) {
        if (c.status == "PASS") ++passed;
        else if (c.status == "FAIL") ++failed;
        else ++skipped;
    }

    std::string json;
    json.reserve(4096);
    json += "{\n";
    json += "  \"suite\": "; AppendJsonEscapedAT(json, g_ATSuite); json += ",\n";
    json += "  \"entry_mode\": "; AppendJsonEscapedAT(json, g_ATEntryMode); json += ",\n";
    json += "  \"passed\": " + std::to_string(passed) + ",\n";
    json += "  \"failed\": " + std::to_string(failed) + ",\n";
    json += "  \"skipped\": " + std::to_string(skipped) + ",\n";
    json += "  \"yy_errors\": " + std::to_string(g_AutoTestYYErrorCount) + ",\n";
    json += "  \"frames\": " + std::to_string(g_ATTotalFrames) + ",\n";

    json += "  \"screenshots\": [";
    for (size_t i = 0; i < g_ATScreenshots.size(); ++i) {
        if (i > 0) json += ", ";
        AppendJsonEscapedAT(json, g_ATScreenshots[i]);
    }
    json += "],\n";

    json += "  \"checks\": [\n";
    for (size_t i = 0; i < g_ATChecks.size(); ++i) {
        const auto& c = g_ATChecks[i];
        json += "    {\"name\": ";
        AppendJsonEscapedAT(json, c.name);
        json += ", \"status\": ";
        AppendJsonEscapedAT(json, c.status);
        json += ", \"detail\": ";
        AppendJsonEscapedAT(json, c.detail);
        json += "}";
        if (i + 1 < g_ATChecks.size()) json += ",";
        json += "\n";
    }
    json += "  ]\n";
    json += "}\n";

    char reportPath[MAX_PATH];
    char tmpPath[MAX_PATH];
    GetAutoTestPath(reportPath, sizeof(reportPath), "autotest_report.json");
    snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", reportPath);

    FILE* f = fopen(tmpPath, "wb");
    if (!f) {
        YYTK::Log(CLR_RED, "[AutoTest] Failed to open %s for writing.", tmpPath);
        return;
    }
    size_t written = fwrite(json.data(), 1, json.size(), f);
    fclose(f);
    if (written != json.size()) {
        DeleteFileA(tmpPath);
        YYTK::Log(CLR_RED, "[AutoTest] Short write on %s.", tmpPath);
        return;
    }
    if (!MoveFileExA(tmpPath, reportPath, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileA(tmpPath);
        YYTK::Log(CLR_RED, "[AutoTest] MoveFileExA failed for %s (err=%lu).",
                  reportPath, static_cast<unsigned long>(GetLastError()));
        return;
    }
    YYTK::Log(CLR_AQUA, "[AutoTest] Wrote report: %s (pass=%d, fail=%d, skip=%d, yy_errors=%d)",
              reportPath, passed, failed, skipped, g_AutoTestYYErrorCount);
}

// Minimal PNG writer moved to sprite_gen.cpp (WriteRgbaPngFile)

bool CaptureGameScreenshotNow(const char* fileName) {
    if (!g_ATCaptureScreenshots || !fileName || !fileName[0]) return false;

    int targetSurf = YYTK::CallBuiltin("surface_get_target", {}).AsInt(-1);
    RValue appRv = YYTK::GetGlobalVar("application_surface");
    int appSurf = appRv.AsInt(-1);
    bool targetOk = (targetSurf >= 0) &&
                    (YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(static_cast<double>(targetSurf))}).AsDouble() > 0.5);
    bool appOk = (appSurf >= 0) &&
                 (YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(static_cast<double>(appSurf))}).AsDouble() > 0.5);
    bool s0Ok = (YYTK::CallBuiltin("surface_exists", {RValue::FromDouble(0.0)}).AsDouble() > 0.5);

    if (!g_LoggedShotDiag) {
        YYTK::Log(CLR_AQUA, "[AutoTest] Surface diag: target=%d(ok=%d) app=%d(kind=0x%X,ok=%d) s0(ok=%d)",
                  targetSurf, targetOk ? 1 : 0, appSurf, appRv.Kind, appOk ? 1 : 0, s0Ok ? 1 : 0);
        g_LoggedShotDiag = true;
    }

    int surf = -1;
    if (targetOk) surf = targetSurf;
    else if (appOk) surf = appSurf;
    else if (s0Ok) surf = 0;

    if (surf < 0) {
        // Fallback: capture client area from the Loop Hero window via Win32 GDI BitBlt
        RValue hwndRv = YYTK::CallBuiltin("window_handle", {});
        HWND hwnd = nullptr;
        if ((hwndRv.Kind & 0x0FFFFFF) == VALUE_PTR) hwnd = static_cast<HWND>(hwndRv.Pointer);
        else hwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(hwndRv.AsInt(0)));
        if (!hwnd || !IsWindow(hwnd)) {
            hwnd = FindWindowA("YYGameMakerYY", nullptr);
        }
        if (hwnd && IsWindow(hwnd)) {
            RECT rc{};
            if (GetClientRect(hwnd, &rc)) {
                int w = rc.right - rc.left;
                int h = rc.bottom - rc.top;
                if (w > 0 && h > 0 && w <= 4096 && h <= 4096) {
                    HDC hdcWin = GetDC(hwnd);
                    HDC hdcMem = CreateCompatibleDC(hdcWin);
                    BITMAPINFO bmi{};
                    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                    bmi.bmiHeader.biWidth = w;
                    bmi.bmiHeader.biHeight = -h; // top-down
                    bmi.bmiHeader.biPlanes = 1;
                    bmi.bmiHeader.biBitCount = 32;
                    bmi.bmiHeader.biCompression = BI_RGB;
                    void* bits = nullptr;
                    HBITMAP hbm = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
                    if (hbm && bits) {
                        HGDIOBJ oldObj = SelectObject(hdcMem, hbm);
                        BOOL bltOk = BitBlt(hdcMem, 0, 0, w, h, hdcWin, 0, 0, SRCCOPY);
                        SelectObject(hdcMem, oldObj);
                        if (bltOk) {
                            const size_t pxCount = static_cast<size_t>(w) * static_cast<size_t>(h);
                            std::vector<uint8_t> rgba(pxCount * 4u);
                            const uint8_t* src = static_cast<const uint8_t*>(bits);
                            for (size_t i = 0; i < pxCount; ++i) {
                                rgba[i * 4u + 0u] = src[i * 4u + 2u]; // R
                                rgba[i * 4u + 1u] = src[i * 4u + 1u]; // G
                                rgba[i * 4u + 2u] = src[i * 4u + 0u]; // B
                                rgba[i * 4u + 3u] = 255u;
                            }
                            char outPath[MAX_PATH];
                            snprintf(outPath, sizeof(outPath), "%s\\Assets\\CustomCard\\autotest_screens\\%s", YYTK::g_ExeDir, fileName);
                            bool wrote = WriteRgbaPngFile(outPath, w, h, rgba.data());
                            DeleteObject(hbm);
                            DeleteDC(hdcMem);
                            ReleaseDC(hwnd, hdcWin);
                            if (wrote) {
                                g_ATScreenshots.emplace_back(fileName);
                                YYTK::Log(CLR_AQUA, "[AutoTest] Captured screenshot via BitBlt %s (%dx%d).", fileName, w, h);
                                return true;
                            }
                        } else {
                            YYTK::Log(CLR_YELLOW, "[AutoTest] BitBlt failed for %s (hwnd=%p, %dx%d, err=%lu).",
                                      fileName, static_cast<void*>(hwnd), w, h, static_cast<unsigned long>(GetLastError()));
                            DeleteObject(hbm);
                        }
                    }
                    DeleteDC(hdcMem);
                    ReleaseDC(hwnd, hdcWin);
                } else {
                    YYTK::Log(CLR_YELLOW, "[AutoTest] BitBlt skipped for %s: invalid rect %dx%d (hwnd=%p).",
                              fileName, w, h, static_cast<void*>(hwnd));
                }
            }
        } else {
            YYTK::Log(CLR_YELLOW, "[AutoTest] BitBlt skipped for %s: hwnd invalid (%p).", fileName, static_cast<void*>(hwnd));
        }
        YYTK::Log(CLR_YELLOW, "[AutoTest] Screenshot skipped (%s): no surface or window capture available.", fileName);
        return false;
    }

    int w = YYTK::CallBuiltin("surface_get_width",  {RValue::FromDouble(static_cast<double>(surf))}).AsInt(0);
    int h = YYTK::CallBuiltin("surface_get_height", {RValue::FromDouble(static_cast<double>(surf))}).AsInt(0);
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096) {
        YYTK::Log(CLR_YELLOW, "[AutoTest] Screenshot skipped (%s): invalid surface size %dx%d.", fileName, w, h);
        return false;
    }

    size_t totalBytes = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
    int buf = YYTK::CallBuiltin("buffer_create", {
        RValue::FromDouble(static_cast<double>(totalBytes)),
        RValue::FromDouble(0.0), // buffer_fixed
        RValue::FromDouble(1.0)  // alignment 1
    }).AsInt(-1);
    if (buf < 0) {
        YYTK::Log(CLR_YELLOW, "[AutoTest] Screenshot skipped (%s): buffer_create failed.", fileName);
        return false;
    }

    YYTK::CallBuiltin("buffer_get_surface", {
        RValue::FromDouble(static_cast<double>(buf)),
        RValue::FromDouble(static_cast<double>(surf)),
        RValue::FromDouble(0.0)
    });

    std::vector<uint8_t> pixels;
    const uint8_t* ptr = nullptr;
    RValue addr = YYTK::CallBuiltin("buffer_get_address", {RValue::FromDouble(static_cast<double>(buf))});
    if ((addr.Kind & 0x0FFFFFF) == VALUE_PTR && addr.Pointer) {
        ptr = static_cast<const uint8_t*>(addr.Pointer);
    } else {
        pixels.resize(totalBytes, 0);
        for (size_t i = 0; i < totalBytes; ++i) {
            pixels[i] = static_cast<uint8_t>(
                YYTK::CallBuiltin("buffer_peek", {
                    RValue::FromDouble(static_cast<double>(buf)),
                    RValue::FromDouble(static_cast<double>(i)),
                    RValue::FromDouble(1.0) // buffer_u8
                }).AsInt(0) & 0xFF
            );
        }
        ptr = pixels.data();
    }

    char outPath[MAX_PATH];
    snprintf(outPath, sizeof(outPath), "%s\\Assets\\CustomCard\\autotest_screens\\%s", YYTK::g_ExeDir, fileName);
    bool ok = WriteRgbaPngFile(outPath, w, h, ptr);

    YYTK::CallBuiltin("buffer_delete", {RValue::FromDouble(static_cast<double>(buf))});

    if (ok) {
        g_ATScreenshots.emplace_back(fileName);
        YYTK::Log(CLR_AQUA, "[AutoTest] Captured screenshot %s (surf=%d, %dx%d).", fileName, surf, w, h);
    } else {
        YYTK::Log(CLR_RED, "[AutoTest] Failed to write screenshot %s.", outPath);
    }
    return ok;
}

bool CaptureGameScreenshot(const char* fileName) {
    if (!g_ATCaptureScreenshots || !fileName || !fileName[0]) return false;
    g_PendingShotName = fileName;
    return true;
}

// ---------------------------------------------------------------------------
// Stat & Board Test Helpers
// ---------------------------------------------------------------------------
StatSnapshot TakeStatSnapshot() {
    StatSnapshot s;
    s.suplBonusHp    = YYTK::GetGlobalVar("supl_38_bonusHP").AsDouble(0.0);
    s.hpMax          = YYTK::GetGlobalVar("HPmax").AsDouble(0.0);
    s.hpBonus        = YYTK::GetGlobalVar("HPbonus").AsDouble(1.0);
    s.attMag         = YYTK::GetGlobalVar("ATTmagbonus").AsDouble(0.0);
    s.meadowHeal     = YYTK::GetGlobalVar("meadow_heal").AsDouble(0.0);
    s.xpBonus        = YYTK::GetGlobalVar("XPbonus").AsDouble(0.0);
    s.attSpdFoeOasis = YYTK::GetGlobalVar("ATTSPDfoe_oasis").AsDouble(1.0);
    s.attSpdBonus    = YYTK::GetGlobalVar("ATTSPDbonus").AsDouble(0.0);
    s.itmAtt         = YYTK::GetGlobalVar("ITM_ATT").AsDouble(0.0);
    s.itmDmg         = YYTK::GetGlobalVar("ITM_DMG").AsDouble(0.0);
    s.itemDmgAll     = YYTK::GetGlobalVar("ITEM_DMGALL").AsDouble(0.0);
    s.itmDef         = YYTK::GetGlobalVar("ITM_DEF").AsDouble(0.0);
    s.defTotal       = YYTK::GetGlobalVar("DEF").AsDouble(0.0);
    s.itmHpMag       = YYTK::GetGlobalVar("ITM_HPmag").AsDouble(0.0);
    s.itmReturnDmg   = YYTK::GetGlobalVar("ITM_RETURNDMG").AsDouble(0.0);
    s.itemRegen      = YYTK::GetGlobalVar("ITEM_REGEN").AsDouble(0.0);
    s.itmVamp        = YYTK::GetGlobalVar("ITM_VAMP").AsDouble(0.0);
    s.itemEvade      = YYTK::GetGlobalVar("ITEM_EVADE").AsDouble(0.0);
    s.itmEvade       = YYTK::GetGlobalVar("ITM_EVADE").AsDouble(0.0);
    s.itemCounter    = YYTK::GetGlobalVar("ITEM_COUNTER").AsDouble(0.0);
    s.itmCritChan    = YYTK::GetGlobalVar("ITM_CRITCHAN").AsDouble(0.0);
    s.itmCritPerc    = YYTK::GetGlobalVar("ITM_CRITPERC").AsDouble(0.0);
    s.itmSkelMax     = YYTK::GetGlobalVar("ITM_SKELMAX").AsDouble(0.0);
    s.itmSkelPower   = YYTK::GetGlobalVar("ITM_SKELPOWER").AsDouble(0.0);
    s.itmSkelProf    = YYTK::GetGlobalVar("ITM_SKELPROF").AsDouble(0.0);
    s.itmLvlPlus     = YYTK::GetGlobalVar("ITM_LVLPLUS").AsDouble(0.0);
    return s;
}

bool NearEq(double a, double b, double eps = 1e-4) {
    return fabs(a - b) <= eps;
}

std::string FormatStatDelta(const StatSnapshot& base, const StatSnapshot& cur) {
    char buf[256];
    snprintf(buf, sizeof(buf),
             "dSuplHP=%+.2f dHPmax=%+.2f(hpBonus=%.2f) dMag=%+.2f dHeal=%+.2f dXp=%+.2f dFoeSpd=%+.3f",
             cur.suplBonusHp - base.suplBonusHp,
             cur.hpMax - base.hpMax,
             cur.hpBonus,
             cur.attMag - base.attMag,
             cur.meadowHeal - base.meadowHeal,
             cur.xpBonus - base.xpBonus,
             cur.attSpdFoeOasis - base.attSpdFoeOasis);
    return std::string(buf);
}

bool StatsMatch(const StatSnapshot& a, const StatSnapshot& b) {
    return NearEq(a.suplBonusHp, b.suplBonusHp) &&
           NearEq(a.hpBonus, b.hpBonus) &&
           NearEq(a.attMag, b.attMag) &&
           NearEq(a.meadowHeal, b.meadowHeal) &&
           NearEq(a.xpBonus, b.xpBonus) &&
           NearEq(a.attSpdFoeOasis, b.attSpdFoeOasis) &&
           NearEq(a.attSpdBonus, b.attSpdBonus) &&
           NearEq(a.itmAtt, b.itmAtt) &&
           NearEq(a.itmDmg, b.itmDmg) &&
           NearEq(a.itemDmgAll, b.itemDmgAll) &&
           NearEq(a.itmDef, b.itmDef) &&
           NearEq(a.defTotal, b.defTotal) &&
           NearEq(a.itmHpMag, b.itmHpMag) &&
           NearEq(a.itmReturnDmg, b.itmReturnDmg) &&
           NearEq(a.itemRegen, b.itemRegen) &&
           NearEq(a.itmVamp, b.itmVamp) &&
           NearEq(a.itemEvade, b.itemEvade) &&
           NearEq(a.itmEvade, b.itmEvade) &&
           NearEq(a.itemCounter, b.itemCounter) &&
           NearEq(a.itmCritChan, b.itmCritChan) &&
           NearEq(a.itmCritPerc, b.itmCritPerc) &&
           NearEq(a.itmSkelMax, b.itmSkelMax) &&
           NearEq(a.itmSkelPower, b.itmSkelPower) &&
           NearEq(a.itmSkelProf, b.itmSkelProf) &&
           NearEq(a.itmLvlPlus, b.itmLvlPlus) &&
           NearEq(a.hpMax, b.hpMax, 1.0);
}

bool FindFreeEmptyRegion(int w, int h, int& outGx, int& outGy) {
    if (!g_BoardGrid.valid) return false;
    std::vector<BoardTile> tiles = CollectBoardTiles(true, true);
    std::unordered_set<long long> occ;
    occ.reserve(tiles.size() * 2 + 1);
    for (const auto& t : tiles) {
        occ.insert(TileGridKey(t.gx, t.gy));
    }

    int maxX = g_BoardGrid.width - w;
    int maxY = g_BoardGrid.height - h;
    // Prefer rows >= 2 so spawned test tiles (like the 3x3 Mega Feature) sit clear of the top HUD bar.
    int startGyPref = std::max(g_BoardGrid.minGy, 2);
    for (int pass = 0; pass < 2; ++pass) {
        int minRow = (pass == 0) ? startGyPref : g_BoardGrid.minGy;
        for (int gy = minRow; gy <= maxY; ++gy) {
            for (int gx = 1; gx <= maxX; ++gx) {
                bool freeAll = true;
                for (int dy = 0; dy < h && freeAll; ++dy) {
                    for (int dx = 0; dx < w; ++dx) {
                        if (occ.find(TileGridKey(gx + dx, gy + dy)) != occ.end()) {
                            freeAll = false;
                            break;
                        }
                    }
                }
                if (freeAll) {
                    outGx = gx;
                    outGy = gy;
                    return true;
                }
            }
        }
    }
    return false;
}

double SpawnTestNotRoadTile(int gx, int gy, int cardId) {
    double wx = static_cast<double>(gx) * 25.0;
    double wy = static_cast<double>(gy) * 25.0;
    double depth = g_BoardGrid.valid ? g_BoardGrid.DepthForY(wy) : -wy;

    double tid = YYTK::CallBuiltin("instance_create_depth", {
        RValue::FromDouble(wx),
        RValue::FromDouble(wy),
        RValue::FromDouble(depth),
        RValue::FromDouble(static_cast<double>(OBJ_O_NOT_ROAD))
    }).AsDouble(-1.0);
    if (tid <= 0.0) return -1.0;

    YYTK::SetInstVar(tid, "road_scale",   RValue::FromDouble(1.0));
    YYTK::SetInstVar(tid, "appear_timer", RValue::FromDouble(0.0));
    YYTK::SetInstVar(tid, "image_index",  RValue::FromDouble(0.0));

    if (const CustomCardDef* def = FindCustomCard(cardId)) {
        ApplyCustomTileVars(tid, *def);
        YYTK::SetInstVar(tid, "transform", RValue::FromDouble(static_cast<double>(def->id)));
    } else {
        YYTK::SetInstVar(tid, "road_index",   RValue::FromDouble(static_cast<double>(cardId)));
        YYTK::SetInstVar(tid, "img",          RValue::FromDouble(static_cast<double>(cardId)));
        YYTK::SetInstVar(tid, "transform",    RValue::FromDouble(static_cast<double>(cardId)));
        YYTK::SetInstVar(tid, "roaddraw",     RValue::FromDouble(-1.0));
        YYTK::SetInstVar(tid, "sprite_index", RValue::FromDouble(static_cast<double>(SPR_S_LANDS)));
        YYTK::SetInstVar(tid, "spr_glow",     RValue::FromDouble(static_cast<double>(SPR_S_LANDS_GLOW)));
        YYTK::SetInstVar(tid, "spr_chb",      RValue::FromDouble(static_cast<double>(SPR_S_LANDS_BUILD)));
    }

    SetOccupancyGridAt(gx, gy, static_cast<double>(cardId));
    return tid;
}

void DestroyTestNotRoadTile(double tid, int gx, int gy) {
    if (tid > 0.0) {
        int intTid = static_cast<int>(tid);
        g_MegaTileCardId.erase(intTid);
        g_MegaFlashAlpha.erase(intTid);
        g_TileFlashAlpha.erase(intTid);
        if (YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(tid)}).AsDouble() > 0.5) {
            YYTK::CallBuiltin("instance_destroy", {RValue::FromDouble(tid), RValue::FromBool(false)});
        }
    }
    SetOccupancyGridAt(gx, gy, -1.0, true, 0.0);
}

void SetPhase(AutoTestPhase p) {
    g_ATPhase = p;
    g_ATPhaseFrames = 0;
}

void RunExpeditionCoreTests(CInstance* selfInst) {
    // 1. save_list_trim_and_restore
    {
        EnsureCampListCoversCustomCards();
        EnsureStatBuildCardListCoversCustomCards();
        EnsureCardDeckCoversCustomCards();

        double campList = YYTK::GetGlobalVar("camp_list").AsDouble(-1.0);
        double deckList = YYTK::GetGlobalVar("card_deck").AsDouble(-1.0);
        double statList = YYTK::GetGlobalVar("stat_build_card_list").AsDouble(-1.0);

        RestoreStatBuildCardListOriginalSize();
        RestoreCardDeckOriginalSize();
        RestoreCampListOriginalSize();
        std::vector<double> strippedOpened;
        StripCustomIdsFromCardsOpened(&strippedOpened);

        int trimmedCamp = DsListExists(campList) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(campList)}).AsInt(-1) : -1;
        int trimmedDeck = DsListExists(deckList) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckList)}).AsInt(-1) : -1;
        int trimmedStat = DsListExists(statList) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(statList)}).AsInt(-1) : -1;

        double deckLastList = YYTK::GetGlobalVar("card_deck_last").AsDouble(-1.0);
        int trimmedLast = DsListExists(deckLastList) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckLastList)}).AsInt(-1) : -1;
        bool lastOk = (!DsListExists(deckLastList) || trimmedLast <= g_OrigCardFaceCount);

        bool carddeckOk = true;
        int maxCarddeckSz = -1;
        RValue decksArr = YYTK::GetGlobalVar("carddeck");
        if ((decksArr.Kind & 0x0FFFFFF) == VALUE_ARRAY) {
            int len = YYTK::CallBuiltin("array_length", {decksArr}).AsInt(0);
            for (int i = 0; i < len; ++i) {
                double dl = YYTK::CallBuiltin("array_get", {decksArr, RValue::FromDouble(static_cast<double>(i))}).AsDouble(-1.0);
                if (DsListExists(dl)) {
                    int dsz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(dl)}).AsInt(-1);
                    if (dsz > maxCarddeckSz) maxCarddeckSz = dsz;
                    if (dsz > g_OrigCardFaceCount) carddeckOk = false;
                }
            }
        }

        double openedList = YYTK::GetGlobalVar("cards_opened").AsDouble(-1.0);
        int openedLeaked = 0;
        if (DsListExists(openedList)) {
            int osz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(openedList)}).AsInt(0);
            for (int i = 0; i < osz; ++i) {
                double val = YYTK::CallBuiltin("ds_list_find_value", {
                    RValue::FromDouble(openedList),
                    RValue::FromDouble(static_cast<double>(i))
                }).AsDouble(-1.0);
                if (val >= static_cast<double>(g_OrigCardFaceCount)) ++openedLeaked;
            }
        }

        RestoreIdsToCardsOpened(strippedOpened);
        EnsureCampListCoversCustomCards();
        EnsureStatBuildCardListCoversCustomCards();
        SyncAllCustomCardsInGlobalDeck();

        int expCamp = DsListExists(campList) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(campList)}).AsInt(-1) : -1;
        int expDeck = DsListExists(deckList) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckList)}).AsInt(-1) : -1;
        int expStat = DsListExists(statList) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(statList)}).AsInt(-1) : -1;

        bool trimOk = (!DsListExists(campList) || (g_OrigCampListSize > 0 && trimmedCamp == g_OrigCampListSize)) &&
                      (!DsListExists(deckList) || (g_OrigCardDeckSize > 0 && trimmedDeck == g_OrigCardDeckSize)) &&
                      (!DsListExists(statList) || (g_OrigStatBuildCardListSize > 0 && trimmedStat == g_OrigStatBuildCardListSize)) &&
                      lastOk && carddeckOk && (openedLeaked == 0);
        bool expOk  = (!DsListExists(campList) || expCamp > g_CustomCardMaxId) &&
                      (!DsListExists(deckList) || expDeck > g_CustomCardMaxId) &&
                      (!DsListExists(statList) || expStat > g_CustomCardMaxId);

        char detail[288];
        snprintf(detail, sizeof(detail),
                 "camp=%d->%d(orig=%d) deck=%d->%d(orig=%d) stat=%d->%d(orig=%d) last=%d carddeckMax=%d openedLeak=%d maxId=%d",
                 trimmedCamp, expCamp, g_OrigCampListSize,
                 trimmedDeck, expDeck, g_OrigCardDeckSize,
                 trimmedStat, expStat, g_OrigStatBuildCardListSize,
                 trimmedLast, maxCarddeckSz, openedLeaked,
                 g_CustomCardMaxId);
        RecordBool("save_list_trim_and_restore", trimOk && expOk, detail);
    }

    // 2. deck_bag_seeding
    {
        double deckList = YYTK::GetGlobalVar("card_deck").AsDouble(-1.0);
        double bagList  = YYTK::GetGlobalVar("_card_list").AsDouble(-1.0);
        bool ok = true;
        std::string reason;

        if (!DsListExists(deckList)) {
            ok = false;
            reason = "card_deck list missing";
        } else {
            SyncAllCustomCardsInGlobalDeck();
            int deckSz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckList)}).AsInt(0);
            int enabledCount = 0;
            int transformedDisabled = 0;
            for (const auto& def : g_CustomCards) {
                double v = (def.id < deckSz) ? YYTK::CallBuiltin("ds_list_find_value", {
                    RValue::FromDouble(deckList), RValue::FromDouble(static_cast<double>(def.id))
                }).AsDouble(0.0) : -1.0;
                if (def.isTransformedOnly) {
                    if (v >= 0.5) {
                        ok = false;
                        reason += "transformed card enabled in card_deck: " + def.name + "; ";
                    } else {
                        ++transformedDisabled;
                    }
                } else if (def.inDeck) {
                    if (v < 0.5) {
                        ok = false;
                        reason += "enabled card missing from card_deck: " + def.name + "; ";
                    } else {
                        ++enabledCount;
                    }
                }
            }

            bool bagChecked = false;
            if (DsListExists(bagList)) {
                bagChecked = true;
                if (!g_SeededCurrentCardBag && OrigCardDeckShuffle) {
                    RValue dummy;
                    HookCardDeckShuffle(selfInst, selfInst, &dummy, 0, nullptr);
                }
                for (const auto& def : g_CustomCards) {
                    if (def.isTransformedOnly && DsListFindCard(bagList, def.id) >= 0) {
                        ok = false;
                        reason += "transformed card found in _card_list: " + def.name + "; ";
                    }
                }
            }

            char buf[256];
            snprintf(buf, sizeof(buf), "enabledInDeck=%d transformedHidden=%d bagChecked=%d %s",
                     enabledCount, transformedDisabled, bagChecked ? 1 : 0, reason.c_str());
            RecordBool("deck_bag_seeding", ok, buf);
        }
        if (!DsListExists(deckList)) {
            RecordBool("deck_bag_seeding", false, reason);
        }
    }

    // 3. landscape_stats_and_river_doubling
    {
        const CustomCardDef* landDef = FindCustomCardByKey("LandscapeTile", "example_pack");
        int gx = 0, gy = 0;
        if (!landDef) {
            RecordCheck("landscape_stats_and_river_doubling", "SKIP", "LandscapeTile not loaded");
        } else if (!FindFreeEmptyRegion(2, 1, gx, gy)) {
            RecordCheck("landscape_stats_and_river_doubling", "SKIP", "No free 2x1 region");
        } else {
            TriggerBoardStatRecalc(selfInst);
            StatSnapshot base = TakeStatSnapshot();

            double tidLand = SpawnTestNotRoadTile(gx, gy, landDef->id);
            TriggerBoardStatRecalc(selfInst);
            StatSnapshot s1 = TakeStatSnapshot();

            double tidRiver = SpawnTestNotRoadTile(gx + 1, gy, RIVER_CARD_ID);
            TriggerBoardStatRecalc(selfInst);
            StatSnapshot s2 = TakeStatSnapshot();

            DestroyTestNotRoadTile(tidRiver, gx + 1, gy);
            DestroyTestNotRoadTile(tidLand, gx, gy);
            TriggerBoardStatRecalc(selfInst);
            StatSnapshot back = TakeStatSnapshot();

            bool ok1 = NearEq(s1.suplBonusHp - base.suplBonusHp, landDef->effMaxHp) &&
                       NearEq(s1.attMag - base.attMag, landDef->effPureDamage) &&
                       NearEq(s1.meadowHeal - base.meadowHeal, landDef->effDailyHeal) &&
                       (s1.hpMax > base.hpMax);
            double mult2 = landDef->effRiverDoubling ? 2.0 : 1.0;
            bool ok2 = NearEq(s2.suplBonusHp - base.suplBonusHp, landDef->effMaxHp * mult2) &&
                       NearEq(s2.attMag - base.attMag, landDef->effPureDamage * mult2) &&
                       NearEq(s2.meadowHeal - base.meadowHeal, landDef->effDailyHeal * mult2) &&
                       (s2.hpMax > s1.hpMax);
            bool okBack = StatsMatch(base, back);

            std::string detail = "single[" + FormatStatDelta(base, s1) + "] river[" +
                                 FormatStatDelta(base, s2) + "] revert[" +
                                 FormatStatDelta(base, back) + "]";
            RecordBool("landscape_stats_and_river_doubling", ok1 && ok2 && okBack, detail);
        }
    }

    // 4. road_tile_stats
    {
        const CustomCardDef* roadDef = FindCustomCardByKey("RoadTile", "example_pack");
        if (!roadDef) {
            RecordCheck("road_tile_stats", "SKIP", "RoadTile not loaded");
        } else {
            double heroTile = GetHeroCurrentRoadTileId();
            std::vector<BoardTile> tiles = CollectBoardTiles(true, false);
            BoardTile target{};
            bool found = false;
            for (const auto& t : tiles) {
                if (t.isRoad && t.ridx == 0 && t.tid != heroTile) {
                    target = t;
                    found = true;
                    break;
                }
            }
            if (!found) {
                RecordCheck("road_tile_stats", "SKIP", "No empty Wasteland road tile found");
            } else {
                TriggerBoardStatRecalc(selfInst);
                StatSnapshot base = TakeStatSnapshot();

                SavedTileState saved = SnapshotTileState(target.tid, target.gx, target.gy, true);
                ApplyCustomTileVars(target.tid, *roadDef);
                TriggerBoardStatRecalc(selfInst);
                StatSnapshot s1 = TakeStatSnapshot();

                RValue arg = RValue::FromDouble(static_cast<double>(roadDef->id));
                RValue* argPtr = &arg;
                RValue sprRes;
                HookGetTileNormal(nullptr, nullptr, &sprRes, 1, &argPtr);
                int returnedSpr = sprRes.AsInt(-1);
                bool sprOk = (returnedSpr == roadDef->roadNormalSpr && roadDef->roadNormalSpr >= 0);

                RestoreTileState(target.tid, saved, target.gx, target.gy);
                TriggerBoardStatRecalc(selfInst);
                StatSnapshot back = TakeStatSnapshot();

                double expectedFoeSpd = std::max(0.25, base.attSpdFoeOasis - roadDef->effEnemySlow);
                bool ok1 = NearEq(s1.xpBonus - base.xpBonus, roadDef->effXpBonus) &&
                           NearEq(s1.attSpdFoeOasis, expectedFoeSpd);
                bool okBack = StatsMatch(base, back);

                char sprBuf[64];
                snprintf(sprBuf, sizeof(sprBuf), " spr=%d(exp=%d)", returnedSpr, roadDef->roadNormalSpr);
                std::string detail = "road[" + FormatStatDelta(base, s1) + sprBuf +
                                     "] revert[" + FormatStatDelta(base, back) + "]";
                RecordBool("road_tile_stats", ok1 && sprOk && okBack, detail);
            }
        }
    }

    // 5. converter_adjacent
    {
        const CustomCardDef* convDef = FindCustomCardByKey("ConverterTile", "example_pack");
        const CustomCardDef* dstDef  = FindCustomCardByKey("ConvertedTile", "example_pack");
        int gx = 0, gy = 0;
        if (!convDef || !dstDef) {
            RecordCheck("converter_adjacent", "SKIP", "ConverterTile/ConvertedTile not loaded");
        } else if (!FindFreeEmptyRegion(2, 1, gx, gy)) {
            RecordCheck("converter_adjacent", "SKIP", "No free 2x1 region");
        } else {
            TriggerBoardStatRecalc(selfInst);
            StatSnapshot base = TakeStatSnapshot();

            double tidNb   = SpawnTestNotRoadTile(gx + 1, gy, MEADOW_CARD_ID);
            double tidConv = SpawnTestNotRoadTile(gx, gy, convDef->id);
            bool converted = TriggerOnPlaceConvertAdjacent(tidConv, *convDef, selfInst);
            int nbRidxAfter = YYTK::GetInstVar(tidNb, "road_index").AsInt(-1);
            TriggerBoardStatRecalc(selfInst);
            StatSnapshot s1 = TakeStatSnapshot();

            DestroyTestNotRoadTile(tidNb, gx + 1, gy);
            DestroyTestNotRoadTile(tidConv, gx, gy);
            TriggerBoardStatRecalc(selfInst);
            StatSnapshot back = TakeStatSnapshot();

            double expHp  = convDef->effMaxHp + dstDef->effMaxHp;
            double expMag = convDef->effPureDamage + dstDef->effPureDamage;
            bool ok = converted && (nbRidxAfter == dstDef->id) &&
                      NearEq(s1.suplBonusHp - base.suplBonusHp, expHp) &&
                      NearEq(s1.attMag - base.attMag, expMag) &&
                      StatsMatch(base, back);

            char head[96];
            snprintf(head, sizeof(head), "converted=%d nbRidx=%d(exp=%d) ", converted ? 1 : 0, nbRidxAfter, dstDef->id);
            RecordBool("converter_adjacent", ok,
                       std::string(head) + "after[" + FormatStatDelta(base, s1) +
                       "] revert[" + FormatStatDelta(base, back) + "]");
        }
    }

    // 6. hand_spawn_and_cleanup
    {
        const CustomCardDef* landDef = FindCustomCardByKey("LandscapeTile", "example_pack");
        int handBefore = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_CARD))}).AsInt(0);
        int maxCards = YYTK::GetGlobalVar("max_cards").AsInt(12);
        if (!landDef) {
            RecordCheck("hand_spawn_and_cleanup", "SKIP", "LandscapeTile not loaded");
        } else if (handBefore >= maxCards) {
            RecordCheck("hand_spawn_and_cleanup", "SKIP", "Hand already full");
        } else {
            std::unordered_set<int> prevIds;
            for (int i = 0; i < handBefore; ++i) {
                double cid = YYTK::CallBuiltin("instance_find", {
                    RValue::FromDouble(static_cast<double>(OBJ_O_CARD)),
                    RValue::FromDouble(static_cast<double>(i))
                }).AsDouble(-1.0);
                if (cid > 0.0) prevIds.insert(static_cast<int>(cid));
            }
            SpawnCustomCardInHand(*landDef);
            int handAfter = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_CARD))}).AsInt(0);
            double createdId = -1.0;
            for (int i = 0; i < handAfter; ++i) {
                double cid = YYTK::CallBuiltin("instance_find", {
                    RValue::FromDouble(static_cast<double>(OBJ_O_CARD)),
                    RValue::FromDouble(static_cast<double>(i))
                }).AsDouble(-1.0);
                if (cid > 0.0 && prevIds.find(static_cast<int>(cid)) == prevIds.end()) {
                    createdId = cid;
                    break;
                }
            }
            int spawnedCardIdx = (createdId > 0.0) ? YYTK::GetInstVar(createdId, "card_index").AsInt(-1) : -1;
            if (createdId > 0.0) {
                YYTK::CallBuiltin("instance_destroy", {RValue::FromDouble(createdId), RValue::FromBool(false)});
            }
            int handClean = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_CARD))}).AsInt(0);
            bool ok = (handAfter == handBefore + 1) && (spawnedCardIdx == landDef->id) && (handClean == handBefore);
            char detail[160];
            snprintf(detail, sizeof(detail), "hand=%d->%d->%d card_index=%d(exp=%d)",
                     handBefore, handAfter, handClean, spawnedCardIdx, landDef->id);
            RecordBool("hand_spawn_and_cleanup", ok, detail);
        }
    }

    // 7. wanderer_daily_move_and_restore
    {
        const CustomCardDef* wDef = FindCustomCardByKey("WandererTile", "example_pack");
        int gx = 0, gy = 0;
        if (!wDef || !wDef->effWanderDaily) {
            RecordCheck("wanderer_daily_move_and_restore", "SKIP", "WandererTile not loaded");
        } else if (!FindFreeEmptyRegion(1, 1, gx, gy)) {
            RecordCheck("wanderer_daily_move_and_restore", "SKIP", "No free 1x1 cell");
        } else {
            // Find a cell that has at least one orthogonal valid neighbor (avoiding hero tile)
            std::vector<BoardTile> allTiles = CollectBoardTiles(true, true);
            std::unordered_map<long long, BoardTile> gridMap;
            for (const auto& t : allTiles) gridMap[TileGridKey(t.gx, t.gy)] = t;
            double heroTile = GetHeroCurrentRoadTileId();
            bool foundCell = false;
            const int dirs4[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
            for (int y = g_BoardGrid.minGy; y < g_BoardGrid.height && !foundCell; ++y) {
                for (int x = 1; x < g_BoardGrid.width - 1 && !foundCell; ++x) {
                    if (gridMap.find(TileGridKey(x, y)) != gridMap.end()) continue;
                    for (const auto& d : dirs4) {
                        int nx = x + d[0];
                        int ny = y + d[1];
                        if (nx < 0 || nx >= g_BoardGrid.width || ny < g_BoardGrid.minGy || ny >= g_BoardGrid.height) continue;
                        auto it = gridMap.find(TileGridKey(nx, ny));
                        if (it == gridMap.end()) { gx = x; gy = y; foundCell = true; break; }
                        const BoardTile& nb = it->second;
                        if (nb.tid == heroTile || nb.ridx >= 1000 || nb.ridx == 44) continue;
                        if (nb.isRoad && !wDef->HasRoadSprites()) continue;
                        gx = x; gy = y; foundCell = true; break;
                    }
                }
            }
            if (!foundCell) {
                RecordCheck("wanderer_daily_move_and_restore", "SKIP", "No empty cell with valid neighbor");
            } else {
                TriggerBoardStatRecalc(selfInst);
                StatSnapshot base = TakeStatSnapshot();

                // Isolate test wanderer from any pre-existing wanderers on the save
                // by temporarily masking their road_index synchronously during ProcessDailyWanderers.
                std::unordered_map<int, ActiveWanderer> savedExisting = std::move(g_WandererSavedUnder);
                g_WandererSavedUnder.clear();
                std::vector<std::pair<double, int>> maskedWanderers;
                for (const auto& t : allTiles) {
                    const CustomCardDef* td = FindCustomCard(t.ridx);
                    if (td && td->effWanderDaily) {
                        maskedWanderers.emplace_back(t.tid, t.ridx);
                        YYTK::SetInstVar(t.tid, "road_index", RValue::FromDouble(-999.0));
                    }
                }

                GridCellValues origBefore = ReadAllGridsAt(gx, gy);
                bool origRoadValid = origBefore.hasRoadGrid &&
                                     (origBefore.roadGridVal == 1.0 || origBefore.roadGridVal == 2.0);

                double tidW = SpawnTestNotRoadTile(gx, gy, wDef->id);
                int wInt = static_cast<int>(tidW);
                ActiveWanderer aw{};
                aw.wanderCardId   = wDef->id;
                aw.hasUnder       = false;
                aw.under.isRoad   = false;
                aw.under.gx       = gx;
                aw.under.gy       = gy;
                aw.under.x        = static_cast<double>(gx) * 25.0;
                aw.under.y        = static_cast<double>(gy) * 25.0;
                aw.under.depth    = g_BoardGrid.DepthForY(aw.under.y);
                aw.under.gridVals = origBefore;
                aw.under.gridVals.valid = true;
                aw.under.gridVals.hasMapGrid = true;
                aw.under.gridVals.mapGridVal = -1.0;
                aw.under.gridVals.hasRememberGrid = true;
                aw.under.gridVals.rememberGridVal = 0.0;
                g_WandererSavedUnder[wInt] = aw;

                ProcessDailyWanderers(selfInst);

                // Unmask pre-existing wanderers immediately (same frame, no render in between)
                for (const auto& m : maskedWanderers) {
                    YYTK::SetInstVar(m.first, "road_index", RValue::FromDouble(static_cast<double>(m.second)));
                }

                bool moved = false;
                int newTidInt = -1;
                int nx = -1, ny = -1;
                bool hadUnder = false;
                bool underWasRoad = false;
                SavedTileState underSaved{};

                if (!g_WandererSavedUnder.empty()) {
                    auto it = g_WandererSavedUnder.begin();
                    newTidInt = it->first;
                    hadUnder = it->second.hasUnder;
                    underWasRoad = it->second.under.isRoad;
                    underSaved = it->second.under;
                    double nwx = YYTK::GetInstVar(static_cast<double>(newTidInt), "x").AsDouble(-999.0);
                    double nwy = YYTK::GetInstVar(static_cast<double>(newTidInt), "y").AsDouble(-999.0);
                    nx = static_cast<int>(lround((nwx - g_BoardGrid.originX) / 25.0));
                    ny = static_cast<int>(lround((nwy - g_BoardGrid.originY) / 25.0));
                    int dist = abs(nx - gx) + abs(ny - gy);
                    moved = (dist == 1);
                }

                GridCellValues origAfter = ReadAllGridsAt(gx, gy);
                GridCellValues dstAfter  = (nx >= 0 && ny >= 0) ? ReadAllGridsAt(nx, ny) : GridCellValues{};
                bool emptyCacheOk = (!g_EmptyNotRoadGridVals.valid ||
                                     g_EmptyNotRoadGridVals.roadGridVal == 1.0 ||
                                     g_EmptyNotRoadGridVals.roadGridVal == 2.0);
                bool gridOk = moved &&
                              origAfter.hasMapGrid && origAfter.mapGridVal == -1.0 &&
                              origAfter.hasRoadGrid && origAfter.roadGridVal == origBefore.roadGridVal &&
                              origAfter.hasRoadImgGrid && origAfter.roadImgGridVal == origBefore.roadImgGridVal &&
                              dstAfter.hasRoadGrid && (dstAfter.roadGridVal == 0.0 || dstAfter.roadGridVal == 1.0 || dstAfter.roadGridVal == 2.0) &&
                              dstAfter.hasMapGrid && dstAfter.mapGridVal == static_cast<double>(wDef->id) &&
                              emptyCacheOk;

                // Simulate Oblivion on the moved wanderer and confirm restoration/cleanup
                bool restoreOk = false;
                if (newTidInt > 0) {
                    if (hadUnder && underWasRoad) {
                        YYTK::SetInstVar(static_cast<double>(newTidInt), "road_index", RValue::FromDouble(0.0));
                        ReconcileOblivionedWanderers(selfInst);
                        int restoredRidx = YYTK::GetInstVar(static_cast<double>(newTidInt), "road_index").AsInt(-1);
                        restoreOk = g_WandererSavedUnder.empty() && (restoredRidx == underSaved.roadIndex);
                    } else if (hadUnder && !underWasRoad) {
                        g_TileFlashAlpha.erase(newTidInt);
                        YYTK::CallBuiltin("instance_destroy", {RValue::FromDouble(static_cast<double>(newTidInt)), RValue::FromBool(false)});
                        ReconcileOblivionedWanderers(selfInst);
                        restoreOk = g_WandererSavedUnder.empty();
                        // Remove the recreated overtaken tile so the save board stays clean
                        std::vector<BoardTile> after = CollectBoardTiles(false, true);
                        for (const auto& t : after) {
                            if (t.gx == nx && t.gy == ny) {
                                DestroyTestNotRoadTile(t.tid, nx, ny);
                            }
                        }
                    } else {
                        DestroyTestNotRoadTile(static_cast<double>(newTidInt), nx, ny);
                        ReconcileOblivionedWanderers(selfInst);
                        restoreOk = g_WandererSavedUnder.empty();
                    }
                }

                GridCellValues dstClean = (nx >= 0 && ny >= 0) ? ReadAllGridsAt(nx, ny) : GridCellValues{};
                bool cleanGridOk = dstClean.hasRoadGrid &&
                                   (dstClean.roadGridVal == 0.0 || dstClean.roadGridVal == 1.0 || dstClean.roadGridVal == 2.0) &&
                                   (hadUnder || (dstClean.hasMapGrid && dstClean.mapGridVal == -1.0));

                g_WandererSavedUnder = std::move(savedExisting);
                TriggerBoardStatRecalc(selfInst);
                StatSnapshot back = TakeStatSnapshot();

                bool okBack = StatsMatch(base, back);
                char detail[288];
                snprintf(detail, sizeof(detail),
                         "from=(%d,%d) to=(%d,%d) moved=%d under=%d(road=%d) origRoad=%.0f->%.0f origMap=%.0f dstRoad=%.0f->%.0f gridOk=%d cleanGridOk=%d restoreOk=%d revertOk=%d",
                         gx, gy, nx, ny, moved ? 1 : 0, hadUnder ? 1 : 0, underWasRoad ? 1 : 0,
                         origBefore.roadGridVal, origAfter.roadGridVal, origAfter.mapGridVal,
                         dstAfter.roadGridVal, dstClean.roadGridVal,
                         gridOk ? 1 : 0, cleanGridOk ? 1 : 0,
                         restoreOk ? 1 : 0, okBack ? 1 : 0);
                RecordBool("wanderer_daily_move_and_restore",
                           origRoadValid && moved && gridOk && cleanGridOk && restoreOk && okBack,
                           detail);
            }
        }
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Public AutoTest Entry Points
// ---------------------------------------------------------------------------
void AutoTestEarlyDetect() {
    char reqPath[MAX_PATH];
    GetAutoTestPath(reqPath, sizeof(reqPath), "autotest_request.json");
    if (GetFileAttributesA(reqPath) == INVALID_FILE_ATTRIBUTES) {
        g_AutoTestActive = false;
        g_AutoTestBlockDiskWrites = false;
        g_ATPhase = AutoTestPhase::Inactive;
        return;
    }

    JsonValue root;
    std::string err;
    if (!ParseJsonFile(reqPath, root, err)) {
        YYTK::Log(CLR_RED, "[AutoTest] Failed to parse %s: %s", reqPath, err.c_str());
        g_AutoTestActive = false;
        g_AutoTestBlockDiskWrites = false;
        g_ATPhase = AutoTestPhase::Inactive;
        return;
    }

    g_ATSuite = root.GetString("suite", "full");
    g_ATCaptureScreenshots = root.GetBool("capture_screenshots", true);
    g_ATFreshExpedition = root.GetBool("fresh_expedition", true);
    g_ATTimeoutFrames = root.GetInt("timeout_frames", 3600);
    if (g_ATTimeoutFrames < 120) g_ATTimeoutFrames = 120;

    g_AutoTestActive = true;
    g_AutoTestBlockDiskWrites = true;
    g_AutoTestYYErrorCount = 0;
    g_ATPhase = AutoTestPhase::WaitTitle;
    g_ATEntryMode = (g_ATSuite == "smoke") ? "smoke" : "unknown";
    g_ATTotalFrames = 0;
    g_ATPhaseFrames = 0;
    g_ATReportWritten = false;
    g_ATGameEndCalled = false;
    g_IntroSkipTick = 0;
    g_SpaceHeld = false;
    g_LastIntroNum = -1;
    g_AllStatsCardSaved = false;
    g_AllStatsLandTid = -1.0;
    g_BBFightWinId = -1.0;
    g_BBTargetTileId = -1.0;
    g_BBTargetSaved = false;
    g_BBAdjTileTid = -1.0;
    g_BBRoadOk = false;
    g_BBRoadDraws = 0;
    g_BBRoadCardId = -1;
    g_CETargetRoadTid = -1.0;
    g_CESpawnerTid = -1.0;
    g_CESpawnerGx = 0;
    g_CESpawnerGy = 0;
    g_CEMapEnemyId = -1.0;
    g_CEMapOk = false;
    g_CEMapListCount = 0;
    g_CEMapSprActual = -1;
    g_CEBattleSettle = 0;
    g_CEBattleOk = false;
    g_CEBattleDetail.clear();
    g_CEXpBefore = 0.0;
    g_CEKillsBefore = 0.0;
    g_CENewPerkBefore = 0;
    g_CEWaitFrames = 0;
    g_PairedHoverInstId = -1.0;
    g_BBWaitFrames = 0;
    g_LoggedBattleWait = false;
    g_RetreatMethodTried = 0;
    g_RetreatFallbackWait = 0;
    g_RetreatDeadBtnId = -1.0;
    g_RetreatDeadBtnInst = nullptr;
    g_DeadBtnAlarm11Tried = false;
    g_CampGameBtnInst = nullptr;
    g_CampGameBtnId = -1.0;
    g_CampGameAlarm0Tried = false;
    g_CachedContinueInst = nullptr;
    g_ATChecks.clear();
    g_ATScreenshots.clear();

    if (g_ATCaptureScreenshots) {
        char screensDir[MAX_PATH];
        GetAutoTestPath(screensDir, sizeof(screensDir), "autotest_screens");
        CreateDirectoryA(screensDir, nullptr);
    }

    YYTK::Log(CLR_GOLD, "[AutoTest] Activated (suite=%s, fresh=%d, screenshots=%d, timeoutFrames=%d, diskWritesBlocked=1).",
              g_ATSuite.c_str(), g_ATFreshExpedition ? 1 : 0, g_ATCaptureScreenshots ? 1 : 0, g_ATTimeoutFrames);
}

void AutoTestInit() {
    if (!g_AutoTestActive) return;

    RecordBool("init_sprites_ok", g_AssetsLoaded, g_AssetsLoaded ? "sprites merged and strips loaded" : "sprite load failed");
    RecordBool("init_hooks_ok", g_HooksInstalled, g_HooksInstalled ? "14/14 GML detours installed" : "one or more detours failed");
    RecordBool("init_yyerr_hook", OrigYYErrorShowDialog != nullptr, OrigYYErrorShowDialog ? "5-byte hook active" : "hook missing");

    char cardsBuf[96];
    snprintf(cardsBuf, sizeof(cardsBuf), "customCards=%d origFaceCount=%d",
             static_cast<int>(g_CustomCards.size()), g_OrigCardFaceCount);
    RecordBool("init_cards_loaded", g_CustomCards.size() >= 14 && g_OrigCardFaceCount == 64, cardsBuf);

    const CustomEnemyDef* fiendDef = FindCustomEnemyByKey("PlaceholderFiend", "example_pack");
    double mapSpd = -1.0;
    int mapType = -1;
    double atkSpd = -1.0;
    int atkType = -1;
    bool speedsOk = false;
    if (fiendDef && fiendDef->HasRequiredSprites()) {
        mapSpd  = YYTK::CallBuiltin("sprite_get_speed",      {RValue::FromDouble(static_cast<double>(fiendDef->mapIconSpr))}).AsDouble(-1.0);
        mapType = YYTK::CallBuiltin("sprite_get_speed_type", {RValue::FromDouble(static_cast<double>(fiendDef->mapIconSpr))}).AsInt(-1);
        atkSpd  = YYTK::CallBuiltin("sprite_get_speed",      {RValue::FromDouble(static_cast<double>(fiendDef->attackSpr))}).AsDouble(-1.0);
        atkType = YYTK::CallBuiltin("sprite_get_speed_type", {RValue::FromDouble(static_cast<double>(fiendDef->attackSpr))}).AsInt(-1);
        speedsOk = (mapSpd == 4.0 && mapType == 0 && atkSpd == 10.0 && atkType == 0);
    }
    char enemyBuf[192];
    snprintf(enemyBuf, sizeof(enemyBuf), "customEnemies=%d enemyAssets=%d fiend=%d(spr=%d) mapFps=%.0f(t=%d) atkFps=%.0f(t=%d)",
             static_cast<int>(g_CustomEnemies.size()), g_EnemyAssetsLoaded ? 1 : 0,
             fiendDef ? 1 : 0, (fiendDef && fiendDef->HasRequiredSprites()) ? 1 : 0,
             mapSpd, mapType, atkSpd, atkType);
    RecordBool("init_enemies_loaded", g_EnemyAssetsLoaded && fiendDef != nullptr && fiendDef->HasRequiredSprites() && speedsOk, enemyBuf);

    bool hasExamplePack = false;
    for (const auto& p : g_LoadedPacks) {
        if (p.id == "example_pack") hasExamplePack = true;
    }
    const CustomCardDef* l2Def      = FindCustomCardByKey("Landscape2", "example_pack");
    const CustomCardDef* l3Def      = FindCustomCardByKey("Landscape3", "example_pack");
    const CustomCardDef* spawnerDef = FindCustomCardByKey("SpawnerTile", "example_pack");
    const CustomCardDef* roadDef    = FindCustomCardByKey("RoadTile", "example_pack");
    const CustomCardDef* megaDef    = FindCustomCardByKey("MegaFeature", "example_pack");
    bool pairIdsOk = (l2Def && l3Def && l3Def->id == l2Def->id + 1);
    bool spawnerDefaultOk = (spawnerDef && spawnerDef->swapPlaceId == VAMPIRE_MANSION_CARD_ID);
    bool autogenSprOk = (roadDef && roadDef->roadBuildSpr >= 0 && roadDef->roadGlowSpr >= 0 &&
                         megaDef && megaDef->megaBuildSpr >= 0 && megaDef->megaGlowSpr >= 0);
    bool enemyFramesOk = (fiendDef &&
                          fiendDef->mapIconFrames == 2 &&
                          fiendDef->idleFrames == 1 &&
                          fiendDef->chargeFrames == 1 &&
                          fiendDef->attackFrames == 4 &&
                          fiendDef->hurtFrames == 4 &&
                          fiendDef->deathFrames == 5);
    char packBuf[256];
    snprintf(packBuf, sizeof(packBuf),
             "example_pack=%d pairIds=%d(%d,%d) spawnerSwap=%d autogenSpr=%d enemyFrames=%d",
             hasExamplePack ? 1 : 0,
             pairIdsOk ? 1 : 0,
             l2Def ? l2Def->id : -1, l3Def ? l3Def->id : -1,
             spawnerDef ? spawnerDef->swapPlaceId : -1,
             autogenSprOk ? 1 : 0,
             enemyFramesOk ? 1 : 0);
    RecordBool("init_pack_and_autogen",
               hasExamplePack && pairIdsOk && spawnerDefaultOk && autogenSprOk && enemyFramesOk,
               packBuf);

    const char* reqBuiltins[] = {
        "game_end", "buffer_get_address", "buffer_get_surface",
        "surface_get_width", "surface_get_height",
        "instance_create_depth", "instance_destroy"
    };
    std::string missing;
    for (const char* b : reqBuiltins) {
        if (!YYTK::LookupBuiltin(b)) {
            if (!missing.empty()) missing += ", ";
            missing += b;
        }
    }
    RecordBool("init_builtins_present", missing.empty(), missing.empty() ? "all required builtins resolved" : ("missing: " + missing));

    FnContinueOther10     = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_continue_button_Other_10"));
    FnRetreatMouse7       = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_retreat_Mouse_7"));
    FnDeadButtonOther10   = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_dead_button_Other_10"));
    FnDeadButtonAlarm11   = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_dead_button_Alarm_11"));
    FnMenuOpenOther10     = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_menuopen_button_Other_10"));
    FnSaveMenuRetreat10   = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_menu_savemenu_retreat_button_Other_10"));
    FnCampGameMouse4      = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_camp_game_button_Mouse_4"));
    FnCampGameAlarm0      = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_camp_game_button_Alarm_0"));
    FnDeckBtnOther10      = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_deck_button_Other_10"));
    FnMenuCloseOther10    = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_menu_close_button_Other_10"));
    FnCampExpStartOther10 = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Object_o_camp_expstart_button_Other_10"));
    FnSwapDeck            = reinterpret_cast<PFUNC_YYGMLScript>(YYTK::FindGmlScript("gml_Script___swap_deck"));

    YYTK::Log(CLR_AQUA, "[AutoTest] UI funcs: cont=%p retreat=%p deadBtn=%p menuOpen=%p saveRetr=%p campGame=%p deckBtn=%p close=%p expStart=%p",
              reinterpret_cast<void*>(FnContinueOther10),
              reinterpret_cast<void*>(FnRetreatMouse7),
              reinterpret_cast<void*>(FnDeadButtonOther10),
              reinterpret_cast<void*>(FnMenuOpenOther10),
              reinterpret_cast<void*>(FnSaveMenuRetreat10),
              reinterpret_cast<void*>(FnCampGameMouse4),
              reinterpret_cast<void*>(FnDeckBtnOther10),
              reinterpret_cast<void*>(FnMenuCloseOther10),
              reinterpret_cast<void*>(FnCampExpStartOther10));
}

void AutoTestOnEvent(const char* eventName, CInstance* selfInst) {
    if (!g_AutoTestActive || !eventName || g_ATPhase == AutoTestPhase::Done || g_ATGameEndCalled) {
        return;
    }

    if (!g_PendingShotName.empty() &&
        (strcmp(eventName, "gml_Object_o_menu_Draw_77") == 0 ||
         strcmp(eventName, "gml_Object_o_controller_Draw_64") == 0 ||
         strcmp(eventName, "gml_Object_o_camp_controller_Draw_64") == 0 ||
         strcmp(eventName, "gml_Object_o_menu_Draw_64") == 0)) {
        std::string shot = std::move(g_PendingShotName);
        g_PendingShotName.clear();
        CaptureGameScreenshotNow(shot.c_str());
    }

    bool isMainStep = (strcmp(eventName, "gml_Object_o_menu_Step_0") == 0 ||
                       strcmp(eventName, "gml_Object_o_camp_controller_Step_0") == 0 ||
                       strcmp(eventName, "gml_Object_o_controller_Step_0") == 0);
    if (isMainStep) {
        ++g_ATTotalFrames;
        if (g_ATPhase != AutoTestPhase::Finish && g_ATTotalFrames > g_ATTimeoutFrames) {
            char buf[96];
            snprintf(buf, sizeof(buf), "Timed out at phase=%d after %d frames",
                     static_cast<int>(g_ATPhase), g_ATTotalFrames);
            RecordCheck("autotest_timeout", "FAIL", buf);
            SetPhase(AutoTestPhase::Finish);
        }
    }

    switch (g_ATPhase) {
        case AutoTestPhase::WaitTitle: {
            if (strcmp(eventName, "gml_Object_o_intro_controller_Step_0") == 0 && selfInst) {
                ++g_IntroSkipTick;
                int introNum    = YYTK::GetInstVar(selfInst, "intro_number").AsInt(-1);
                double curAlpha = YYTK::GetInstVar(selfInst, "alpha").AsDouble(0.0);
                double curClick = YYTK::GetInstVar(selfInst, "click").AsDouble(0.0);
                if (introNum != g_LastIntroNum) {
                    YYTK::Log(CLR_AQUA, "[AutoTest] Intro splash intro_number=%d (frame=%d, alpha=%.2f)",
                              introNum, g_IntroSkipTick, curAlpha);
                    g_LastIntroNum = introNum;
                }
                YYTK::SetInstVar(selfInst, "alpha_speed", RValue::FromDouble(0.25));
                if (curAlpha >= 0.85 && curClick < 0.5) {
                    YYTK::SetInstVar(selfInst, "click", RValue::FromDouble(1.0));
                }
                break;
            }
            if (strcmp(eventName, "gml_Object_o_piramidka_Step_0") == 0) {
                ++g_IntroSkipTick;
                if (g_SpaceHeld) {
                    YYTK::CallBuiltin("keyboard_key_release", {RValue::FromDouble(32.0)});
                    g_SpaceHeld = false;
                } else if ((g_IntroSkipTick % 4) == 1) {
                    YYTK::CallBuiltin("keyboard_key_press", {RValue::FromDouble(32.0)});
                    g_SpaceHeld = true;
                    HWND hwnd = FindWindowA("YYGameMakerYY", nullptr);
                    if (hwnd && IsWindow(hwnd)) {
                        LPARAM lp = MAKELPARAM(320, 180);
                        PostMessageA(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, lp);
                        PostMessageA(hwnd, WM_LBUTTONUP, 0, lp);
                    }
                }
                break;
            }
            if (g_ATSuite == "smoke") {
                if (strcmp(eventName, "gml_Object_o_menu_Step_0") == 0) {
                    if (g_SpaceHeld) {
                        YYTK::CallBuiltin("keyboard_key_release", {RValue::FromDouble(32.0)});
                        g_SpaceHeld = false;
                    }
                    if (++g_ATPhaseFrames >= 10) {
                        CaptureGameScreenshot("01_title.png");
                        SetPhase(AutoTestPhase::Finish);
                    }
                }
            } else if (strcmp(eventName, "gml_Object_o_continue_button_Step_2") == 0 && selfInst) {
                if (g_SpaceHeld) {
                    YYTK::CallBuiltin("keyboard_key_release", {RValue::FromDouble(32.0)});
                    g_SpaceHeld = false;
                }
                g_CachedContinueInst = selfInst;
                if (++g_ATPhaseFrames >= 8) {
                    CaptureGameScreenshot("01_title.png");
                    SetPhase(AutoTestPhase::WaitTitleClickContinue);
                }
            }
            break;
        }

        case AutoTestPhase::WaitTitleClickContinue: {
            if (strcmp(eventName, "gml_Object_o_continue_button_Step_2") == 0 && selfInst && g_PendingShotName.empty()) {
                if (FnContinueOther10) {
                    RValue dummy;
                    YYTK::Log(CLR_AQUA, "[AutoTest] Clicking Continue button...");
                    FnContinueOther10(selfInst, selfInst, &dummy, 0, nullptr);
                    SetPhase(AutoTestPhase::WaitAfterContinue);
                } else {
                    RecordCheck("ui_continue_button", "FAIL", "o_continue_button_Other_10 not found");
                    SetPhase(AutoTestPhase::Finish);
                }
            }
            break;
        }

        case AutoTestPhase::WaitAfterContinue: {
            if (strcmp(eventName, "gml_Object_o_camp_controller_Step_0") == 0) {
                int heroCount = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0);
                if (heroCount == 0) {
                    g_ATEntryMode = "camp";
                    YYTK::Log(CLR_AQUA, "[AutoTest] Entered Camp.");
                    SetPhase(AutoTestPhase::CampOpenExpMenu);
                }
            } else if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                int heroCount = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0);
                if (heroCount > 0 && g_ExpeditionRehydrated && g_BoardGrid.valid) {
                    if (g_ATFreshExpedition) {
                        g_ATEntryMode = "expedition_retreated_to_camp";
                        YYTK::Log(CLR_AQUA, "[AutoTest] Resumed active Expedition; preparing to exit battle/retreat to Camp for clean run.");
                        SetPhase(AutoTestPhase::ExpeditionWaitBattleEnd);
                    } else {
                        g_ATEntryMode = "expedition";
                        RecordCheck("deck_menu_suite", "SKIP", "fresh_expedition=false; resumed active expedition");
                        YYTK::Log(CLR_AQUA, "[AutoTest] Resumed active Expedition.");
                        SetPhase(AutoTestPhase::ExpeditionPrepare);
                    }
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionWaitBattleEnd: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                YYTK::SetGlobalVar("road_pause", RValue::FromDouble(1.0));
                YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(0.0));
                int deadMenu = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DEAD_MENU))}).AsInt(0);
                if (deadMenu > 0) {
                    YYTK::Log(CLR_AQUA, "[AutoTest] Dead/retreat menu already open.");
                    SetPhase(AutoTestPhase::ExpeditionConfirmRetreat);
                    break;
                }
                int fights = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_WINDOW))}).AsInt(0);
                if (fights > 0) {
                    g_ATPhaseFrames = 0;
                    if (!g_LoggedBattleWait) {
                        YYTK::Log(CLR_AQUA, "[AutoTest] Waiting for active battle to finish before retreating...");
                        g_LoggedBattleWait = true;
                    }
                } else {
                    if (++g_ATPhaseFrames >= 20) {
                        YYTK::Log(CLR_AQUA, "[AutoTest] Out of battle; triggering retreat to Camp...");
                        g_RetreatMethodTried = 0;
                        g_RetreatFallbackWait = 0;
                        SetPhase(AutoTestPhase::ExpeditionTriggerRetreat);
                    }
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionTriggerRetreat: {
            int deadMenu = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DEAD_MENU))}).AsInt(0);
            int deadBtn  = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DEAD_BUTTON))}).AsInt(0);
            if (deadMenu > 0 || deadBtn > 0) {
                SetPhase(AutoTestPhase::ExpeditionConfirmRetreat);
                break;
            }
            if (g_RetreatMethodTried == 0 && strcmp(eventName, "gml_Object_o_retreat_Step_0") == 0 && selfInst) {
                if (++g_ATPhaseFrames >= 10) {
                    g_RetreatMethodTried = 1;
                    g_RetreatFallbackWait = 0;
                    if (FnRetreatMouse7) {
                        RValue dummy;
                        YYTK::Log(CLR_AQUA, "[AutoTest] Invoking o_retreat_Mouse_7...");
                        FnRetreatMouse7(selfInst, selfInst, &dummy, 0, nullptr);
                    }
                }
            } else if (g_RetreatMethodTried == 1 && strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                if (++g_RetreatFallbackWait >= 60) {
                    YYTK::Log(CLR_YELLOW, "[AutoTest] o_retreat_Mouse_7 did not open retreat menu; falling back to pause menu retreat...");
                    g_RetreatMethodTried = 2;
                }
            } else if (g_RetreatMethodTried == 2 && strcmp(eventName, "gml_Object_o_menuopen_button_Step_0") == 0 && selfInst) {
                g_RetreatMethodTried = 3;
                if (FnMenuOpenOther10) {
                    RValue dummy;
                    YYTK::Log(CLR_AQUA, "[AutoTest] Opening pause menu via o_menuopen_button_Other_10...");
                    FnMenuOpenOther10(selfInst, selfInst, &dummy, 0, nullptr);
                }
            } else if (g_RetreatMethodTried == 3 && strcmp(eventName, "gml_Object_o_menu_savemenu_retreat_button_Step_0") == 0 && selfInst) {
                g_RetreatMethodTried = 4;
                if (FnSaveMenuRetreat10) {
                    RValue dummy;
                    YYTK::Log(CLR_AQUA, "[AutoTest] Clicking o_menu_savemenu_retreat_button_Other_10...");
                    FnSaveMenuRetreat10(selfInst, selfInst, &dummy, 0, nullptr);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionConfirmRetreat: {
            if (strcmp(eventName, "gml_Object_o_dead_button_Draw_0") == 0 && selfInst) {
                int selfType = YYTK::GetInstVar(selfInst, "type").AsInt(-999);
                if (g_ATPhaseFrames == 0) {
                    int nBtns = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_DEAD_BUTTON))}).AsInt(0);
                    YYTK::Log(CLR_AQUA, "[AutoTest] o_dead_button count=%d", nBtns);
                    for (int i = 0; i < nBtns; ++i) {
                        double bid = YYTK::CallBuiltin("instance_find", {
                            RValue::FromDouble(static_cast<double>(OBJ_O_DEAD_BUTTON)),
                            RValue::FromDouble(static_cast<double>(i))
                        }).AsDouble(-1.0);
                        int typeV = YYTK::GetInstVar(bid, "type").AsInt(-999);
                        RValue txtRv = YYTK::GetInstVar(bid, "text");
                        const char* txt = txtRv.AsCStr() ? txtRv.AsCStr() : "<non-str>";
                        YYTK::Log(CLR_AQUA, "[AutoTest]   dead_btn[%d] id=%.0f type=%d text='%s'", i, bid, typeV, txt);
                    }
                }
                if (selfType != 0) break;
                g_RetreatDeadBtnId = static_cast<double>(::GetInstanceId(selfInst));
                g_RetreatDeadBtnInst = selfInst;
                if (++g_ATPhaseFrames >= 45) {
                    if (FnDeadButtonOther10) {
                        RValue dummy;
                        YYTK::Log(CLR_AQUA, "[AutoTest] Confirming retreat to Camp via o_dead_button_Other_10 (id=%.0f, type=%d)...",
                                  g_RetreatDeadBtnId, selfType);
                        FnDeadButtonOther10(selfInst, selfInst, &dummy, 0, nullptr);
                        g_DeadBtnAlarm11Tried = false;
                        SetPhase(AutoTestPhase::WaitCampAfterRetreat);
                    } else {
                        RecordCheck("expedition_retreat_to_camp", "FAIL", "o_dead_button_Other_10 not found");
                        SetPhase(AutoTestPhase::Finish);
                    }
                }
            }
            break;
        }

        case AutoTestPhase::WaitCampAfterRetreat: {
            if (strcmp(eventName, "gml_Object_o_camp_controller_Step_0") == 0) {
                int heroCount = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0);
                if (heroCount == 0 && ++g_ATPhaseFrames >= 30) {
                    RecordCheck("expedition_retreat_to_camp", "PASS", "Retreated from active expedition to Camp cleanly");
                    SetPhase(AutoTestPhase::CampOpenExpMenu);
                }
            } else if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                ++g_ATPhaseFrames;
                if (g_ATPhaseFrames == 60 && !g_DeadBtnAlarm11Tried && FnDeadButtonAlarm11 && g_RetreatDeadBtnId > 0.0 &&
                    YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(g_RetreatDeadBtnId)}).AsDouble() > 0.5 &&
                    g_RetreatDeadBtnInst) {
                    g_DeadBtnAlarm11Tried = true;
                    RValue dummy;
                    YYTK::Log(CLR_AQUA, "[AutoTest] Invoking o_dead_button_Alarm_11 on Retreat button (id=%.0f)...", g_RetreatDeadBtnId);
                    FnDeadButtonAlarm11(g_RetreatDeadBtnInst, g_RetreatDeadBtnInst, &dummy, 0, nullptr);
                } else if (g_ATPhaseFrames >= 240) {
                    RecordCheck("expedition_retreat_to_camp", "FAIL", "Did not enter Camp within 240 frames after retreat");
                    SetPhase(AutoTestPhase::Finish);
                }
            }
            break;
        }

        case AutoTestPhase::CampOpenExpMenu: {
            if (strcmp(eventName, "gml_Object_o_camp_game_button_Draw_0") == 0 && selfInst) {
                g_CampGameBtnInst = selfInst;
                g_CampGameBtnId = static_cast<double>(::GetInstanceId(selfInst));
                if (++g_ATPhaseFrames >= 20) {
                    if (FnCampGameMouse4) {
                        RValue dummy;
                        YYTK::Log(CLR_AQUA, "[AutoTest] Opening Expedition menu via o_camp_game_button_Mouse_4 (id=%.0f)...", g_CampGameBtnId);
                        FnCampGameMouse4(selfInst, selfInst, &dummy, 0, nullptr);
                        g_CampGameAlarm0Tried = false;
                        SetPhase(AutoTestPhase::CampOpenDeckMenu);
                    } else {
                        RecordCheck("deck_menu_suite", "FAIL", "o_camp_game_button_Mouse_4 not found");
                        SetPhase(AutoTestPhase::Finish);
                    }
                }
            }
            break;
        }

        case AutoTestPhase::CampOpenDeckMenu: {
            if (strcmp(eventName, "gml_Object_o_deck_button_Step_0") == 0 && selfInst) {
                if (++g_ATPhaseFrames >= 15) {
                    if (FnDeckBtnOther10) {
                        RValue dummy;
                        YYTK::Log(CLR_AQUA, "[AutoTest] Opening Deck Building Menu...");
                        FnDeckBtnOther10(selfInst, selfInst, &dummy, 0, nullptr);
                        SetPhase(AutoTestPhase::CampVerifyDeckMenu);
                    } else {
                        RecordCheck("deck_menu_suite", "FAIL", "o_deck_button_Other_10 not found");
                        SetPhase(AutoTestPhase::CampStartExpedition);
                    }
                }
            } else if (strcmp(eventName, "gml_Object_o_camp_controller_Step_0") == 0) {
                int expMenuCnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(131.0)}).AsInt(0);
                if (expMenuCnt == 0) {
                    if (!g_CampGameAlarm0Tried && ++g_ATPhaseFrames >= 45 && FnCampGameAlarm0 && g_CampGameBtnInst &&
                        g_CampGameBtnId > 0.0 &&
                        YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(g_CampGameBtnId)}).AsDouble() > 0.5) {
                        g_CampGameAlarm0Tried = true;
                        RValue dummy;
                        YYTK::Log(CLR_AQUA, "[AutoTest] o_camp_expmenu not open yet; invoking o_camp_game_button_Alarm_0 (id=%.0f)...", g_CampGameBtnId);
                        FnCampGameAlarm0(g_CampGameBtnInst, g_CampGameBtnInst, &dummy, 0, nullptr);
                    } else if (g_ATPhaseFrames >= 180) {
                        int deckBtnCnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(134.0)}).AsInt(0);
                        YYTK::Log(CLR_YELLOW, "[AutoTest] Timeout waiting for o_deck_button (expMenu=%d deckBtn=%d).", expMenuCnt, deckBtnCnt);
                        RecordCheck("deck_menu_suite", "FAIL", "o_camp_expmenu / o_deck_button did not open");
                        SetPhase(AutoTestPhase::Finish);
                    }
                }
            }
            break;
        }

        case AutoTestPhase::CampVerifyDeckMenu: {
            if (strcmp(eventName, "gml_Object_o_camp_deck_menu_Step_0") == 0 && g_DeckMenuActive && g_DeckLayoutReady) {
                if (++g_ATPhaseFrames >= 75) {
                    std::unordered_set<int> presentIds;
                    for (int g = 0; g < DECK_GROUP_COUNT; ++g) {
                        for (const auto& entry : g_DeckGroups[g].cards) {
                            presentIds.insert(entry.cid);
                        }
                    }

                    std::string missing;
                    std::string leaked;
                    int newAnimCount = 0;
                    const CustomCardDef* l2Def = FindCustomCardByKey("Landscape2", "example_pack");
                    const CustomCardDef* l3Def = FindCustomCardByKey("Landscape3", "example_pack");
                    int l2Id = l2Def ? l2Def->id : -1;
                    int l3Id = l3Def ? l3Def->id : -1;
                    double l2Inst = -1.0;
                    double rockInst = -1.0;
                    for (int g = 0; g < DECK_GROUP_COUNT; ++g) {
                        for (const auto& entry : g_DeckGroups[g].cards) {
                            if (l2Id >= 0 && entry.cid == l2Id) l2Inst = entry.instId;
                            if (entry.cid == ROCK_CARD_ID) rockInst = entry.instId;
                            if (FindCustomCard(entry.cid) != nullptr && entry.instId > 0.0) {
                                if (YYTK::GetInstVar(entry.instId, "card_new").AsDouble(0.0) >= 0.5) {
                                    ++newAnimCount;
                                }
                            }
                        }
                    }
                    for (const auto& def : g_CustomCards) {
                        bool found = (presentIds.find(def.id) != presentIds.end());
                        if (def.isTransformedOnly || def.isPairedSecondary) {
                            if (found) leaked += std::to_string(def.id) + " ";
                        } else {
                            if (!found) missing += std::to_string(def.id) + " ";
                        }
                    }
                    bool padLeaked = (presentIds.find(64) != presentIds.end());
                    if (padLeaked) leaked += "64(pad) ";

                    char presentDetail[160];
                    if (missing.empty()) {
                        snprintf(presentDetail, sizeof(presentDetail),
                                 "all selectable custom cards present, newAnimCount=%d", newAnimCount);
                    } else {
                        snprintf(presentDetail, sizeof(presentDetail),
                                 "missing: %s(newAnimCount=%d)", missing.c_str(), newAnimCount);
                    }
                    RecordBool("deck_menu_custom_cards_present",
                               missing.empty() && newAnimCount == 0,
                               presentDetail);
                    RecordBool("deck_menu_transformed_hidden", leaked.empty(),
                               leaked.empty() ? "no transformed-only, paired-secondary, or padding cards shown" : ("leaked: " + leaked));

                    int l2Double = (l2Inst > 0.0) ? YYTK::GetInstVar(l2Inst, "card_double").AsInt(-1) : -1;
                    int rockDouble = (rockInst > 0.0) ? YYTK::GetInstVar(rockInst, "card_double").AsInt(-1) : -1;
                    RValue l2DubRv = (l2Inst > 0.0) ? YYTK::GetInstVar(l2Inst, "name_dub") : RValue();
                    std::string l2DubName = l2DubRv.AsCStr() ? l2DubRv.AsCStr() : "";
                    bool l3Standalone = (l3Id >= 0 && presentIds.find(l3Id) != presentIds.end());
                    int landMax = g_DeckTypeMax[2];
                    int sumTake = g_DeckTypeTake[0] + g_DeckTypeTake[1] + g_DeckTypeTake[2] + g_DeckTypeTake[3];
                    int deckValid = selfInst ? YYTK::GetInstVar(selfInst, "deck_valid").AsInt(-1) : -1;
                    bool expectedValid = (g_DeckSum <= g_DeckCardMax);
                    for (int g = 0; g < 4; ++g) {
                        if (g_DeckTypeTake[g] < g_DeckTypeMin[g]) expectedValid = false;
                    }
                    bool pairOk = (l2Inst > 0.0) && (l2Double == 1) && (l2Double == rockDouble) &&
                                  (l2DubName == "Landscape 3") && !l3Standalone && (landMax == 11) &&
                                  (g_DeckSum == sumTake) && (deckValid == (expectedValid ? 1 : 0));
                    char pbuf[256];
                    snprintf(pbuf, sizeof(pbuf), "l2Double=%d(rock=%d,exp=1) name_dub=\"%s\" l3Standalone=%d landMax=%d(exp=11) deckSum=%d(sumTake=%d) deckValid=%d(exp=%d)",
                             l2Double, rockDouble, l2DubName.c_str(), l3Standalone ? 1 : 0, landMax, g_DeckSum, sumTake,
                             deckValid, expectedValid ? 1 : 0);
                    RecordBool("deck_menu_paired_cards", pairOk, pbuf);

                    char sbuf[96];
                    snprintf(sbuf, sizeof(sbuf), "contentH=%.1f vpH=%.1f maxScroll=%.1f",
                             g_DeckContentHeight, DECK_VP_H, g_DeckMaxScrollY);
                    RecordBool("deck_menu_scroll_bounds", g_DeckContentHeight > DECK_VP_H && g_DeckMaxScrollY > 0.0, sbuf);

                    CaptureGameScreenshot("02_deck_menu_top.png");
                    g_PairedHoverInstId = l2Inst;
                    SetPhase(AutoTestPhase::CampPairedHoverShot);
                }
            }
            break;
        }

        case AutoTestPhase::CampPairedHoverShot: {
            if (g_PairedHoverInstId > 0.0 &&
                strcmp(eventName, "gml_Object_o_deck_card_Step_0") == 0 && selfInst &&
                ::GetInstanceId(selfInst) == static_cast<int>(g_PairedHoverInstId)) {
                YYTK::SetInstVar(g_PairedHoverInstId, "double_shift", RValue::FromDouble(32.0));
            } else if (strcmp(eventName, "gml_Object_o_camp_deck_menu_Step_0") == 0 && g_PendingShotName.empty()) {
                if (g_PairedHoverInstId > 0.0 &&
                    YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(g_PairedHoverInstId)}).AsDouble() > 0.5) {
                    YYTK::SetInstVar(g_PairedHoverInstId, "double_shift", RValue::FromDouble(32.0));
                }
                if (++g_ATPhaseFrames >= 3) {
                    CaptureGameScreenshot("02b_deck_menu_paired_hover.png");
                    SetPhase(AutoTestPhase::CampScrollBottomShot);
                }
            }
            break;
        }

        case AutoTestPhase::CampScrollBottomShot: {
            if (strcmp(eventName, "gml_Object_o_camp_deck_menu_Step_0") == 0 && g_PendingShotName.empty()) {
                if (g_PairedHoverInstId > 0.0 &&
                    YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(g_PairedHoverInstId)}).AsDouble() > 0.5) {
                    YYTK::SetInstVar(g_PairedHoverInstId, "double_shift", RValue::FromDouble(0.0));
                    g_PairedHoverInstId = -1.0;
                }
                g_DeckTargetScrollY = g_DeckMaxScrollY;
                g_DeckScrollY = g_DeckMaxScrollY;
                if (++g_ATPhaseFrames >= 12) {
                    CaptureGameScreenshot("03_deck_menu_bottom.png");
                    SetPhase(AutoTestPhase::CampSwitchDecksTest);
                }
            }
            break;
        }

        case AutoTestPhase::CampSwitchDecksTest: {
            if (strcmp(eventName, "gml_Object_o_camp_deck_menu_Step_0") == 0 && g_PendingShotName.empty()) {
                if (!FnSwapDeck) {
                    RecordCheck("deck_menu_switch_all_decks", "FAIL", "gml_Script___swap_deck not found");
                    SetPhase(AutoTestPhase::CampCloseDeckMenu);
                    break;
                }
                int origDeck = YYTK::GetGlobalVar("deck_select").AsInt(0);
                if (origDeck < 0 || origDeck > 3) origDeck = 0;
                const int order[4] = {
                    (origDeck + 1) % 4,
                    (origDeck + 2) % 4,
                    (origDeck + 3) % 4,
                    origDeck
                };

                int yyBefore = g_AutoTestYYErrorCount;
                double deck0Slot59 = 999.0;
                bool deck0Slot59Ok = false;
                bool deck0NoVanillaLeak = true;
                bool deck0CustomPresent = true;
                bool allFourSwitched = true;

                for (int d : order) {
                    RValue arg = RValue::FromDouble(static_cast<double>(d));
                    RValue* argv[1] = {&arg};
                    RValue dummy;
                    FnSwapDeck(selfInst, selfInst, &dummy, 1, argv);
                    if (YYTK::GetGlobalVar("deck_select").AsInt(-1) != d) {
                        allFourSwitched = false;
                    }
                    if (d == 0) {
                        double deckList = YYTK::GetGlobalVar("card_deck").AsDouble(-1.0);
                        if (DsListExists(deckList) &&
                            YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(deckList)}).AsInt(0) > 59) {
                            deck0Slot59 = YYTK::CallBuiltin("ds_list_find_value", {
                                RValue::FromDouble(deckList),
                                RValue::FromDouble(59.0)
                            }).AsDouble(999.0);
                            deck0Slot59Ok = (deck0Slot59 < -0.5);
                        }
                        std::unordered_set<int> presentIds;
                        for (int g = 0; g < DECK_GROUP_COUNT; ++g) {
                            for (const auto& entry : g_DeckGroups[g].cards) {
                                presentIds.insert(entry.cid);
                                if (entry.cid >= 54 && entry.cid <= 64) {
                                    deck0NoVanillaLeak = false;
                                }
                            }
                        }
                        for (const auto& def : g_CustomCards) {
                            if (def.isTransformedOnly || def.isPairedSecondary) continue;
                            if (presentIds.find(def.id) == presentIds.end()) {
                                deck0CustomPresent = false;
                            }
                        }
                    }
                }

                int yyDelta = g_AutoTestYYErrorCount - yyBefore;
                bool restoredDeck = (YYTK::GetGlobalVar("deck_select").AsInt(-1) == origDeck);
                bool ok = allFourSwitched && restoredDeck && deck0Slot59Ok &&
                          deck0NoVanillaLeak && deck0CustomPresent && (yyDelta == 0);
                char buf[192];
                snprintf(buf, sizeof(buf),
                         "orig=%d deck0_slot59=%.0f leak=%d customOk=%d yyErr=%d",
                         origDeck, deck0Slot59, deck0NoVanillaLeak ? 0 : 1,
                         deck0CustomPresent ? 1 : 0, yyDelta);
                RecordBool("deck_menu_switch_all_decks", ok, buf);
                SetPhase(AutoTestPhase::CampCloseDeckMenu);
            }
            break;
        }

        case AutoTestPhase::CampCloseDeckMenu: {
            if (strcmp(eventName, "gml_Object_o_menu_close_button_Draw_0") == 0 && selfInst && g_PendingShotName.empty()) {
                if (++g_ATPhaseFrames >= 5) {
                    if (FnMenuCloseOther10) {
                        RValue dummy;
                        YYTK::Log(CLR_AQUA, "[AutoTest] Closing Deck Building Menu...");
                        FnMenuCloseOther10(selfInst, selfInst, &dummy, 0, nullptr);
                    }
                    SetPhase(AutoTestPhase::CampStartExpedition);
                }
            }
            break;
        }

        case AutoTestPhase::CampStartExpedition: {
            if (strcmp(eventName, "gml_Object_o_camp_expstart_button_Step_0") == 0 && selfInst) {
                if (++g_ATPhaseFrames >= 15) {
                    if (FnCampExpStartOther10) {
                        RValue dummy;
                        YYTK::Log(CLR_AQUA, "[AutoTest] Starting fresh Expedition from Camp...");
                        FnCampExpStartOther10(selfInst, selfInst, &dummy, 0, nullptr);
                        SetPhase(AutoTestPhase::WaitExpeditionFromCamp);
                    } else {
                        RecordCheck("expedition_suite", "FAIL", "o_camp_expstart_button_Other_10 not found");
                        SetPhase(AutoTestPhase::Finish);
                    }
                }
            }
            break;
        }

        case AutoTestPhase::WaitExpeditionFromCamp: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                int heroCount = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_HERO))}).AsInt(0);
                if (heroCount > 0 && g_ExpeditionRehydrated && g_BoardGrid.valid) {
                    YYTK::Log(CLR_AQUA, "[AutoTest] Entered fresh Expedition.");
                    SetPhase(AutoTestPhase::ExpeditionPrepare);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionPrepare: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                YYTK::SetGlobalVar("road_pause", RValue::FromDouble(1.0));
                if (++g_ATPhaseFrames >= 120) {
                    CaptureGameScreenshot("04_expedition_start.png");
                    SetPhase(AutoTestPhase::ExpeditionRunCore);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionRunCore: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                if (g_PendingShotName.empty()) {
                    RunExpeditionCoreTests(selfInst);
                    SetPhase(AutoTestPhase::ExpeditionAllStatsSpawn);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionAllStatsSpawn: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                CustomCardDef* landDef = FindCustomCardByKey("LandscapeTile", "example_pack");
                if (!landDef) {
                    RecordCheck("all_native_stats_and_revert", "SKIP", "LandscapeTile not loaded");
                    SetPhase(AutoTestPhase::ExpeditionClusterSpawn);
                } else if (!FindFreeEmptyRegion(2, 1, g_AllStatsGx, g_AllStatsGy)) {
                    RecordCheck("all_native_stats_and_revert", "SKIP", "No free 2x1 region");
                    SetPhase(AutoTestPhase::ExpeditionClusterSpawn);
                } else {
                    g_SavedCard65 = *landDef;
                    g_AllStatsCardSaved = true;

                    TriggerBoardStatRecalc(selfInst);
                    g_AllStatsBase = TakeStatSnapshot();

                    // Temporarily augment LandscapeTile with all 18 new native Hero stats
                    landDef->effMaxHpPercent    = 0.10;
                    landDef->effAttack          = 4.0;
                    landDef->effMagicDamage     = 3.0;
                    landDef->effDamageToAll     = 2.0;
                    landDef->effDefense         = 5.0;
                    landDef->effMagicHp         = 20.0;
                    landDef->effRetaliation     = 3.0;
                    landDef->effRegen           = 1.5;
                    landDef->effVampirism       = 6.0;
                    landDef->effEvasion         = 7.0;
                    landDef->effCounter         = 8.0;
                    landDef->effAttackSpeed     = 0.12;
                    landDef->effCritChance      = 9.0;
                    landDef->effCritDamage      = 25.0;
                    landDef->effMaxSkeletons    = 1.0;
                    landDef->effSkeletonLevel   = 0.5;
                    landDef->effSkeletonQuality = 15.0;
                    landDef->effLootLevel       = 0.5;

                    g_AllStatsLandTid = SpawnTestNotRoadTile(g_AllStatsGx, g_AllStatsGy, landDef->id);
                    TriggerBoardStatRecalc(selfInst);
                    g_AllStatsSingle = TakeStatSnapshot();
                    SetPhase(AutoTestPhase::ExpeditionAllStatsWaitShot);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionAllStatsWaitShot: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                if (++g_ATPhaseFrames >= 30) {
                    CaptureGameScreenshot("04b_stats_hud.png");
                    SetPhase(AutoTestPhase::ExpeditionAllStatsVerify);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionAllStatsVerify: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0 && g_PendingShotName.empty()) {
                CustomCardDef* landDef = FindCustomCardByKey("LandscapeTile", "example_pack");
                const StatSnapshot& b  = g_AllStatsBase;
                const StatSnapshot& s1 = g_AllStatsSingle;

                auto checkAll = [&](const StatSnapshot& s, double m, std::string& errs, const char* tag) {
                    auto chk = [&](const char* label, double actual, double expected) {
                        if (!NearEq(actual, expected, 1e-3)) {
                            char buf[96];
                            snprintf(buf, sizeof(buf), "%s:%s=%.3f(exp=%.3f) ", tag, label, actual, expected);
                            errs += buf;
                        }
                    };
                    chk("suplHP",    s.suplBonusHp - b.suplBonusHp,       landDef->effMaxHp * m);
                    chk("hpBonus",   s.hpBonus - b.hpBonus,               landDef->effMaxHpPercent * m);
                    chk("mag",       s.attMag - b.attMag,                 landDef->effPureDamage * m);
                    chk("heal",      s.meadowHeal - b.meadowHeal,         landDef->effDailyHeal * m);
                    chk("spdBonus",  s.attSpdBonus - b.attSpdBonus,       landDef->effAttackSpeed * m);
                    chk("att",       s.itmAtt - b.itmAtt,                 landDef->effAttack * m);
                    chk("dmg",       s.itmDmg - b.itmDmg,                 landDef->effMagicDamage * m);
                    chk("dmgAll",    s.itemDmgAll - b.itemDmgAll,         landDef->effDamageToAll * m);
                    chk("itmDef",    s.itmDef - b.itmDef,                 landDef->effDefense * m);
                    chk("hpMag",     s.itmHpMag - b.itmHpMag,             landDef->effMagicHp * m);
                    chk("retDmg",    s.itmReturnDmg - b.itmReturnDmg,     landDef->effRetaliation * m);
                    chk("regen",     s.itemRegen - b.itemRegen,           landDef->effRegen * m);
                    chk("vamp",      s.itmVamp - b.itmVamp,               landDef->effVampirism * m);
                    chk("evd1",      s.itemEvade - b.itemEvade,           landDef->effEvasion * m);
                    chk("counter",   s.itemCounter - b.itemCounter,       landDef->effCounter * m);
                    chk("critCh",    s.itmCritChan - b.itmCritChan,       landDef->effCritChance * m);
                    chk("critDmg",   s.itmCritPerc - b.itmCritPerc,       landDef->effCritDamage * m);
                    chk("skelMax",   s.itmSkelMax - b.itmSkelMax,         landDef->effMaxSkeletons * m);
                    chk("skelPwr",   s.itmSkelPower - b.itmSkelPower,     landDef->effSkeletonLevel * m);
                    chk("skelProf",  s.itmSkelProf - b.itmSkelProf,       landDef->effSkeletonQuality * m);
                    chk("lvlPlus",   s.itmLvlPlus - b.itmLvlPlus,         landDef->effLootLevel * m);
                    if (!(s.hpMax > b.hpMax)) {
                        errs += std::string(tag) + ":hpMaxDidNotRise ";
                    }
                };

                std::string errs;
                checkAll(s1, 1.0, errs, "1x");

                // Test River doubling (2x) on ALL 23 stats
                double riverTid = SpawnTestNotRoadTile(g_AllStatsGx + 1, g_AllStatsGy, RIVER_CARD_ID);
                TriggerBoardStatRecalc(selfInst);
                StatSnapshot s2 = TakeStatSnapshot();
                checkAll(s2, 2.0, errs, "2x");

                // Test HookSaveGame stat-strip & restore path (disk writes remain blocked)
                RValue saveRes;
                HookSaveGame(selfInst, selfInst, &saveRes, 0, nullptr);
                StatSnapshot sAfterSave = TakeStatSnapshot();
                checkAll(sAfterSave, 2.0, errs, "postSave");

                // Cleanup and restore Card 65
                DestroyTestNotRoadTile(riverTid, g_AllStatsGx + 1, g_AllStatsGy);
                DestroyTestNotRoadTile(g_AllStatsLandTid, g_AllStatsGx, g_AllStatsGy);
                g_AllStatsLandTid = -1.0;
                if (g_AllStatsCardSaved) {
                    *landDef = g_SavedCard65;
                    g_AllStatsCardSaved = false;
                }
                TriggerBoardStatRecalc(selfInst);
                StatSnapshot back = TakeStatSnapshot();
                bool revertOk = StatsMatch(b, back);
                if (!revertOk) {
                    errs += "revertMismatch ";
                }

                char okBuf[160];
                snprintf(okBuf, sizeof(okBuf),
                         "23 stats 1x/2x/postSave/revert OK (HP %.0f->%.0f->%.0f->%.0f, DEF %.0f->%.0f->%.0f->%.0f, spdBonus=+%.2f)",
                         b.hpMax, s1.hpMax, s2.hpMax, back.hpMax,
                         b.defTotal, s1.defTotal, s2.defTotal, back.defTotal,
                         s1.attSpdBonus - b.attSpdBonus);
                RecordBool("all_native_stats_and_revert", errs.empty(), errs.empty() ? okBuf : errs);
                SetPhase(AutoTestPhase::ExpeditionClusterSpawn);
            }
            break;
        }

        case AutoTestPhase::ExpeditionClusterSpawn: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                const CustomCardDef* srcDef  = FindCustomCardByKey("ClusterTile", "example_pack");
                const CustomCardDef* megaDef = FindCustomCardByKey("MegaFeature", "example_pack");
                int bx = 0, by = 0;
                if (!srcDef || !megaDef) {
                    RecordCheck("cluster_3x3_mega_feature", "SKIP", "ClusterTile/MegaFeature not loaded");
                    SetPhase(AutoTestPhase::Finish);
                } else if (!FindFreeEmptyRegion(3, 3, bx, by)) {
                    RecordCheck("cluster_3x3_mega_feature", "SKIP", "No free 3x3 region");
                    SetPhase(AutoTestPhase::Finish);
                } else {
                    g_ClusterCardId = srcDef->id;
                    g_MegaCardId = megaDef->id;
                    g_ClusterTiles.clear();
                    TriggerBoardStatRecalc(selfInst);
                    g_ClusterBaseStats = TakeStatSnapshot();

                    for (int dy = 0; dy < 3; ++dy) {
                        for (int dx = 0; dx < 3; ++dx) {
                            int gx = bx + dx;
                            int gy = by + dy;
                            double tid = SpawnTestNotRoadTile(gx, gy, srcDef->id);
                            SpawnedTestTile st{tid, gx, gy};
                            g_ClusterTiles.push_back(st);
                        }
                    }
                    g_ClusterFormed = CheckAndFormMegaFeatures(selfInst);
                    SetPhase(AutoTestPhase::ExpeditionClusterWaitShot);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionClusterWaitShot: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                if (++g_ATPhaseFrames >= 12) {
                    CaptureGameScreenshot("05_expedition_mega.png");
                    SetPhase(AutoTestPhase::ExpeditionClusterVerifyAndCleanup);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionClusterVerifyAndCleanup: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0 && g_PendingShotName.empty()) {
                const CustomCardDef* megaDef = FindCustomCard(g_MegaCardId);
                StatSnapshot s1 = TakeStatSnapshot();

                int megaCount = 0;
                int stateMask = 0;
                for (const auto& st : g_ClusterTiles) {
                    int ridx = YYTK::GetInstVar(st.tid, "road_index").AsInt(-1);
                    int state = YYTK::GetInstVar(st.tid, "state").AsInt(-1);
                    if (ridx == g_MegaCardId && g_MegaTileCardId.find(static_cast<int>(st.tid)) != g_MegaTileCardId.end()) {
                        ++megaCount;
                        if (state >= 0 && state < 9) stateMask |= (1 << state);
                    }
                }

                for (const auto& st : g_ClusterTiles) {
                    DestroyTestNotRoadTile(st.tid, st.gx, st.gy);
                }
                g_ClusterTiles.clear();
                TriggerBoardStatRecalc(selfInst);
                StatSnapshot back = TakeStatSnapshot();

                bool statsOk = megaDef &&
                               NearEq(s1.suplBonusHp - g_ClusterBaseStats.suplBonusHp, megaDef->effMaxHp) &&
                               NearEq(s1.attMag - g_ClusterBaseStats.attMag, megaDef->effPureDamage) &&
                               NearEq(s1.meadowHeal - g_ClusterBaseStats.meadowHeal, megaDef->effDailyHeal);
                bool revertOk = StatsMatch(g_ClusterBaseStats, back);
                bool ok = g_ClusterFormed && (megaCount == 9) && (stateMask == 0x1FF) && statsOk && revertOk;

                char head[128];
                snprintf(head, sizeof(head), "formed=%d megaTiles=%d/9 stateMask=0x%X ",
                         g_ClusterFormed ? 1 : 0, megaCount, stateMask);
                RecordBool("cluster_3x3_mega_feature", ok,
                           std::string(head) + "mega[" + FormatStatDelta(g_ClusterBaseStats, s1) +
                           "] revert[" + FormatStatDelta(g_ClusterBaseStats, back) + "]");
                SetPhase(AutoTestPhase::ExpeditionCleanWaitShot);
            }
            break;
        }

        case AutoTestPhase::ExpeditionCleanWaitShot: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                if (++g_ATPhaseFrames >= 8) {
                    CaptureGameScreenshot("06_expedition_clean.png");
                    SetPhase(AutoTestPhase::ExpeditionBattleBackdropSetup);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionBattleBackdropSetup: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0 && g_PendingShotName.empty()) {
                int fights = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_WINDOW))}).AsInt(0);
                if (fights <= 0) {
                    YYTK::SetGlobalVar("road_pause", RValue::FromDouble(0.0));
                    YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(0.0));
                    if (++g_BBWaitFrames > 400) {
                        RecordCheck("battle_backdrop_on_tile_and_adjacent", "FAIL", "No battle started within 400 frames");
                        SetPhase(AutoTestPhase::Finish);
                    }
                    break;
                }

                double fwId = YYTK::CallBuiltin("instance_find", {
                    RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_WINDOW)),
                    RValue::FromDouble(0.0)
                }).AsDouble(-1.0);
                double ttId = (fwId > 0.0) ? YYTK::GetInstVar(fwId, "target_tile").AsDouble(-1.0) : -1.0;
                if (fwId <= 0.0 || ttId <= 0.0 ||
                    YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(ttId)}).AsDouble() < 0.5) {
                    RecordCheck("battle_backdrop_on_tile_and_adjacent", "FAIL", "o_fight_window or target_tile unavailable");
                    SetPhase(AutoTestPhase::Finish);
                    break;
                }

                const CustomCardDef* roadDef = FindCustomCardByKey("RoadTile", "example_pack");
                if (!roadDef || !roadDef->HasBattleBackdrop()) {
                    RecordCheck("battle_backdrop_on_tile_and_adjacent", "SKIP", "RoadTile battle backdrop not loaded");
                    SetPhase(AutoTestPhase::Finish);
                    break;
                }

                // Freeze battle so both backdrops render cleanly on the same fight
                YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(1.0));
                YYTK::SetGlobalVar("road_pause",  RValue::FromDouble(1.0));

                g_BBFightWinId   = fwId;
                g_BBTargetTileId = ttId;
                double txw = YYTK::GetInstVar(ttId, "x").AsDouble(0.0);
                double tyw = YYTK::GetInstVar(ttId, "y").AsDouble(0.0);
                g_BBTargetGx = static_cast<int>(lround((txw - g_BoardGrid.originX) / 25.0));
                g_BBTargetGy = static_cast<int>(lround((tyw - g_BoardGrid.originY) / 25.0));
                g_BBOrigWinRidx = YYTK::GetInstVar(fwId, "road_index").AsInt(0);
                g_BBSavedTarget = SnapshotTileState(ttId, g_BBTargetGx, g_BBTargetGy, true);
                g_BBTargetSaved = true;

                ApplyCustomTileVars(ttId, *roadDef);
                YYTK::SetInstVar(fwId, "road_index", RValue::FromDouble(static_cast<double>(roadDef->id)));
                g_BattleBackdropDrawnCount = 0;
                g_LastBattleBackdropCardId = -1;
                InvalidateBattleBackdropCache();
                SetPhase(AutoTestPhase::ExpeditionBattleBackdropRoadWait);
            }
            break;
        }

        case AutoTestPhase::ExpeditionBattleBackdropRoadWait: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                if (++g_ATPhaseFrames >= 8) {
                    g_BBRoadDraws = g_BattleBackdropDrawnCount;
                    g_BBRoadCardId = g_LastBattleBackdropCardId;
                    const CustomCardDef* roadDef = FindCustomCardByKey("RoadTile", "example_pack");
                    g_BBRoadOk = (roadDef && g_BBRoadDraws > 0 && g_BBRoadCardId == roadDef->id);
                    CaptureGameScreenshot("07_battle_backdrop_road.png");
                    SetPhase(AutoTestPhase::ExpeditionBattleBackdropAdjSetup);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionBattleBackdropAdjSetup: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0 && g_PendingShotName.empty()) {
                // Restore target_tile to vanilla Wasteland (0) so adjacent Landscape Tile takes effect
                if (g_BBTargetSaved && g_BBTargetTileId > 0.0 &&
                    YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(g_BBTargetTileId)}).AsDouble() > 0.5) {
                    RestoreTileState(g_BBTargetTileId, g_BBSavedTarget, g_BBTargetGx, g_BBTargetGy);
                }
                if (g_BBFightWinId > 0.0 &&
                    YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(g_BBFightWinId)}).AsDouble() > 0.5) {
                    YYTK::SetInstVar(g_BBFightWinId, "road_index", RValue::FromDouble(static_cast<double>(g_BBOrigWinRidx)));
                }

                const CustomCardDef* landDef = FindCustomCardByKey("LandscapeTile", "example_pack");
                if (!landDef || !landDef->HasBattleBackdrop() || !landDef->effBattleBackdropAdjacent) {
                    RecordBool("battle_backdrop_on_tile_and_adjacent", false, "LandscapeTile adjacent battle backdrop not configured");
                    YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(0.0));
                    SetPhase(AutoTestPhase::Finish);
                    break;
                }

                // Find an empty orthogonal neighbor beside target_tile
                std::vector<BoardTile> allTiles = CollectBoardTiles(true, true);
                std::unordered_set<long long> occ;
                for (const auto& t : allTiles) occ.insert(TileGridKey(t.gx, t.gy));

                const int dirs4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                bool foundAdj = false;
                for (const auto& d : dirs4) {
                    int nx = g_BBTargetGx + d[0];
                    int ny = g_BBTargetGy + d[1];
                    if (nx < 1 || nx >= g_BoardGrid.width - 1 || ny < g_BoardGrid.minGy || ny >= g_BoardGrid.height) continue;
                    if (occ.find(TileGridKey(nx, ny)) == occ.end()) {
                        g_BBAdjGx = nx;
                        g_BBAdjGy = ny;
                        foundAdj = true;
                        break;
                    }
                }
                if (!foundAdj) {
                    RecordBool("battle_backdrop_on_tile_and_adjacent", false, "No empty orthogonal neighbor beside fight tile");
                    YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(0.0));
                    SetPhase(AutoTestPhase::Finish);
                    break;
                }

                g_BBAdjTileTid = SpawnTestNotRoadTile(g_BBAdjGx, g_BBAdjGy, landDef->id);
                g_BattleBackdropDrawnCount = 0;
                g_LastBattleBackdropCardId = -1;
                InvalidateBattleBackdropCache();
                SetPhase(AutoTestPhase::ExpeditionBattleBackdropAdjWait);
            }
            break;
        }

        case AutoTestPhase::ExpeditionBattleBackdropAdjWait: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                if (++g_ATPhaseFrames >= 8) {
                    int adjDraws = g_BattleBackdropDrawnCount;
                    int adjCardId = g_LastBattleBackdropCardId;
                    const CustomCardDef* landDef = FindCustomCardByKey("LandscapeTile", "example_pack");
                    bool adjOk = (landDef && adjDraws > 0 && adjCardId == landDef->id);

                    char buf[160];
                    snprintf(buf, sizeof(buf),
                             "road(draws=%d,card=%d,ok=%d) adj(draws=%d,card=%d,ok=%d,pos=%d,%d)",
                             g_BBRoadDraws, g_BBRoadCardId, g_BBRoadOk ? 1 : 0,
                             adjDraws, adjCardId, adjOk ? 1 : 0, g_BBAdjGx, g_BBAdjGy);
                    RecordBool("battle_backdrop_on_tile_and_adjacent", g_BBRoadOk && adjOk, buf);

                    CaptureGameScreenshot("08_battle_backdrop_adjacent.png");
                    SetPhase(AutoTestPhase::ExpeditionBattleBackdropCleanup);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionBattleBackdropCleanup: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0 && g_PendingShotName.empty()) {
                if (g_BBAdjTileTid > 0.0) {
                    DestroyTestNotRoadTile(g_BBAdjTileTid, g_BBAdjGx, g_BBAdjGy);
                    g_BBAdjTileTid = -1.0;
                }
                InvalidateBattleBackdropCache();
                TriggerBoardStatRecalc(selfInst);
                YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(0.0));
                YYTK::SetGlobalVar("road_pause",  RValue::FromDouble(1.0));
                g_CEWaitFrames = 0;
                SetPhase(AutoTestPhase::ExpeditionCustomEnemyWaitIdle);
            }
            break;
        }

        case AutoTestPhase::ExpeditionCustomEnemyWaitIdle: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                int fights = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_WINDOW))}).AsInt(0);
                if (fights > 0) {
                    YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(0.0));
                    YYTK::SetGlobalVar("road_pause",  RValue::FromDouble(1.0));
                    YYTK::SetGlobalVar("opt_fspeed",  RValue::FromDouble(1.0));
                    if (++g_CEWaitFrames > 600) {
                        RecordCheck("custom_enemy_spawner_battle_and_kill", "FAIL", "Previous battle did not finish within 600 frames");
                        SetPhase(AutoTestPhase::Finish);
                    }
                } else {
                    g_CEWaitFrames = 0;
                    SetPhase(AutoTestPhase::ExpeditionCustomEnemySetup);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionCustomEnemySetup: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0 && g_PendingShotName.empty()) {
                const CustomEnemyDef* fiendDef = FindCustomEnemyByKey("PlaceholderFiend", "example_pack");
                const CustomCardDef* spawnerDef = FindCustomCardByKey("SpawnerTile", "example_pack");
                if (!fiendDef || !spawnerDef) {
                    RecordCheck("custom_enemy_spawner_battle_and_kill", "FAIL", "PlaceholderFiend or SpawnerTile missing");
                    SetPhase(AutoTestPhase::Finish);
                    break;
                }

                // Pause road movement while we stage the target tile ahead of the hero
                YYTK::SetGlobalVar("road_pause", RValue::FromDouble(1.0));
                YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(0.0));

                std::vector<BoardTile> allTiles = CollectBoardTiles(true, true);
                std::unordered_set<long long> occ;
                for (const auto& t : allTiles) occ.insert(TileGridKey(t.gx, t.gy));

                int heroRoadIdx = YYTK::GetGlobalVar("road_active").AsInt(-1);
                double roadList = YYTK::GetGlobalVar("road_list").AsDouble(-1.0);
                int roadLen = DsListExists(roadList) ? YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(roadList)}).AsInt(0) : 0;

                double pickedRoadTid = -1.0;
                int pickedAdjGx = 0, pickedAdjGy = 0;
                int pickedOff = 0;
                bool foundSpot = false;
                const int dirs4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

                if (heroRoadIdx >= 0 && roadLen > 1) {
                    for (int off = 1; off <= std::min(6, roadLen - 1) && !foundSpot; ++off) {
                        int idx = (heroRoadIdx + off) % roadLen;
                        double rtid = YYTK::CallBuiltin("ds_list_find_value", {
                            RValue::FromDouble(roadList),
                            RValue::FromDouble(static_cast<double>(idx))
                        }).AsDouble(-1.0);
                        if (rtid <= 0.0 || YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(rtid)}).AsDouble() < 0.5) continue;
                        if (YYTK::GetInstVar(rtid, "road_index").AsInt(-1) == 44) continue; // skip Camp

                        double rx = YYTK::GetInstVar(rtid, "x").AsDouble(0.0);
                        double ry = YYTK::GetInstVar(rtid, "y").AsDouble(0.0);
                        int rgx = static_cast<int>(lround((rx - g_BoardGrid.originX) / 25.0));
                        int rgy = static_cast<int>(lround((ry - g_BoardGrid.originY) / 25.0));
                        for (const auto& d : dirs4) {
                            int nx = rgx + d[0];
                            int ny = rgy + d[1];
                            if (nx < 1 || nx >= g_BoardGrid.width - 1 || ny < g_BoardGrid.minGy || ny >= g_BoardGrid.height) continue;
                            if (occ.find(TileGridKey(nx, ny)) == occ.end()) {
                                pickedRoadTid = rtid;
                                pickedAdjGx = nx;
                                pickedAdjGy = ny;
                                pickedOff = off;
                                foundSpot = true;
                                break;
                            }
                        }
                    }
                }

                if (!foundSpot) {
                    RecordCheck("custom_enemy_spawner_battle_and_kill", "FAIL", "No road tile ahead of hero with empty neighbor");
                    SetPhase(AutoTestPhase::Finish);
                    break;
                }

                // Clear any pre-existing enemies along heroRoadIdx+0 .. pickedOff so no Slime intercepts the hero
                for (int step = 0; step <= pickedOff; ++step) {
                    int idx = (heroRoadIdx + step) % roadLen;
                    double rtid = YYTK::CallBuiltin("ds_list_find_value", {
                        RValue::FromDouble(roadList),
                        RValue::FromDouble(static_cast<double>(idx))
                    }).AsDouble(-1.0);
                    if (rtid <= 0.0 || YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(rtid)}).AsDouble() < 0.5) continue;
                    double eList = YYTK::GetInstVar(rtid, "enemy_list").AsDouble(-1.0);
                    if (DsListExists(eList)) {
                        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(eList)}).AsInt(0);
                        for (int i = sz - 1; i >= 0; --i) {
                            double oldE = YYTK::CallBuiltin("ds_list_find_value", {
                                RValue::FromDouble(eList),
                                RValue::FromDouble(static_cast<double>(i))
                            }).AsDouble(-1.0);
                            if (oldE > 0.0 && YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(oldE)}).AsDouble() > 0.5) {
                                YYTK::CallBuiltin("instance_destroy", {RValue::FromDouble(oldE), RValue::FromBool(true)});
                            }
                        }
                        YYTK::CallBuiltin("ds_list_clear", {RValue::FromDouble(eList)});
                    }
                }

                g_CETargetRoadTid = pickedRoadTid;
                g_CESpawnerGx = pickedAdjGx;
                g_CESpawnerGy = pickedAdjGy;
                g_CESpawnerTid = SpawnTestNotRoadTile(pickedAdjGx, pickedAdjGy, spawnerDef->id);
                InvalidateBattleBackdropCache();

                g_CEMapEnemyId = SpawnEnemyOnRoadTile(pickedRoadTid, fiendDef->id, 4);
                g_CEWaitFrames = 0;
                SetPhase(AutoTestPhase::ExpeditionCustomEnemyMapWait);
            }
            break;
        }

        case AutoTestPhase::ExpeditionCustomEnemyMapWait: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                if (++g_ATPhaseFrames >= 8) {
                    const CustomEnemyDef* fiendDef = FindCustomEnemyByKey("PlaceholderFiend", "example_pack");
                    bool exists = (g_CEMapEnemyId > 0.0 &&
                                   YYTK::CallBuiltin("instance_exists", {RValue::FromDouble(g_CEMapEnemyId)}).AsDouble() > 0.5);
                    int eIdx = exists ? YYTK::GetInstVar(g_CEMapEnemyId, "enemy_index").AsInt(-1) : -1;
                    g_CEMapSprActual = exists ? YYTK::GetInstVar(g_CEMapEnemyId, "sprite_index").AsInt(-1) : -1;

                    g_CEMapListCount = 0;
                    double eList = YYTK::GetInstVar(g_CETargetRoadTid, "enemy_list").AsDouble(-1.0);
                    if (DsListExists(eList)) {
                        int sz = YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(eList)}).AsInt(0);
                        for (int i = 0; i < sz; ++i) {
                            double val = YYTK::CallBuiltin("ds_list_find_value", {
                                RValue::FromDouble(eList),
                                RValue::FromDouble(static_cast<double>(i))
                            }).AsDouble(-1.0);
                            if (fabs(val - g_CEMapEnemyId) < 0.5) ++g_CEMapListCount;
                        }
                    }

                    g_CEMapOk = exists && fiendDef && (eIdx == fiendDef->id) &&
                                (g_CEMapSprActual == fiendDef->mapIconSpr) &&
                                (g_CEMapListCount == 1);

                    CaptureGameScreenshot("09_custom_enemy_map.png");
                    g_CEWaitFrames = 0;
                    SetPhase(AutoTestPhase::ExpeditionCustomEnemyWalkWait);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionCustomEnemyWalkWait: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0 && g_PendingShotName.empty()) {
                int fights = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_WINDOW))}).AsInt(0);
                if (fights <= 0) {
                    YYTK::SetGlobalVar("road_pause", RValue::FromDouble(0.0));
                    YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(0.0));
                    if (++g_CEWaitFrames > 400) {
                        if (g_CESpawnerTid > 0.0) {
                            DestroyTestNotRoadTile(g_CESpawnerTid, g_CESpawnerGx, g_CESpawnerGy);
                            g_CESpawnerTid = -1.0;
                        }
                        RecordCheck("custom_enemy_spawner_battle_and_kill", "FAIL", "Hero did not reach custom enemy tile within 400 frames");
                        SetPhase(AutoTestPhase::Finish);
                    }
                } else {
                    g_CEBattleSettle = 0;
                    g_CEWaitFrames = 0;
                    g_BattleBackdropDrawnCount = 0;
                    g_LastBattleBackdropCardId = -1;
                    InvalidateBattleBackdropCache();
                    SetPhase(AutoTestPhase::ExpeditionCustomEnemyBattleVerify);
                }
            }
            break;
        }

        case AutoTestPhase::ExpeditionCustomEnemyBattleVerify: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0) {
                const CustomEnemyDef* fiendDef = FindCustomEnemyByKey("PlaceholderFiend", "example_pack");
                const CustomCardDef* spawnerDef = FindCustomCardByKey("SpawnerTile", "example_pack");
                int fiendId = fiendDef ? fiendDef->id : -1;
                double feId = -1.0;
                int feCnt = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_ENEMY))}).AsInt(0);
                for (int i = 0; i < feCnt; ++i) {
                    double cid = YYTK::CallBuiltin("instance_find", {
                        RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_ENEMY)),
                        RValue::FromDouble(static_cast<double>(i))
                    }).AsDouble(-1.0);
                    if (fiendId >= 0 && cid > 0.0 && YYTK::GetInstVar(cid, "enemy").AsInt(-1) == fiendId) {
                        feId = cid;
                        break;
                    }
                }

                if (feId <= 0.0) {
                    if (++g_CEWaitFrames > 90) {
                        if (g_CESpawnerTid > 0.0) {
                            DestroyTestNotRoadTile(g_CESpawnerTid, g_CESpawnerGx, g_CESpawnerGy);
                            g_CESpawnerTid = -1.0;
                        }
                        RecordCheck("custom_enemy_spawner_battle_and_kill", "FAIL", "o_fight_enemy for PlaceholderFiend did not spawn in battle");
                        SetPhase(AutoTestPhase::Finish);
                    }
                    break;
                }

                RValue tnameRv = YYTK::GetInstVar(feId, "txt_name");
                std::string tname = tnameRv.AsCStr() ? tnameRv.AsCStr() : "";
                if (tname.empty() && ++g_CEWaitFrames < 60) {
                    break;
                }

                YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(1.0));
                YYTK::SetGlobalVar("road_pause",  RValue::FromDouble(1.0));

                if (++g_CEBattleSettle < 35) {
                    break;
                }

                int idleS   = YYTK::GetInstVar(feId, "idle").AsInt(-1);
                int chargeS = YYTK::GetInstVar(feId, "charge").AsInt(-1);
                int attackS = YYTK::GetInstVar(feId, "atack").AsInt(-1);
                int hurtS   = YYTK::GetInstVar(feId, "hurt").AsInt(-1);
                int dieS    = YYTK::GetInstVar(feId, "die").AsInt(-1);
                double hpMax = YYTK::GetInstVar(feId, "hpmax").AsDouble(0.0);
                double str   = YYTK::GetInstVar(feId, "str").AsDouble(0.0);
                double spd   = YYTK::GetInstVar(feId, "spd").AsDouble(0.0);
                int undead   = YYTK::GetInstVar(feId, "undead").AsInt(0);
                int soul     = YYTK::GetInstVar(feId, "soul").AsInt(0);
                int bbCard   = g_LastBattleBackdropCardId;

                bool sprOk = fiendDef &&
                             (idleS == fiendDef->idleSpr) &&
                             (chargeS == fiendDef->chargeSpr) &&
                             (attackS == fiendDef->attackSpr) &&
                             (hurtS == fiendDef->hurtSpr) &&
                             (dieS == fiendDef->deathSpr);
                bool statsOk = (tname == "Placeholder Fiend") && (hpMax > 0.0) && (str > 0.0) && (spd > 0.0) &&
                               (undead == 1) && (soul == 1);
                bool bbOk = (spawnerDef && bbCard == spawnerDef->id);

                g_CEBattleOk = sprOk && statsOk && bbOk;

                char bbuf[256];
                snprintf(bbuf, sizeof(bbuf),
                         "name=\"%s\" hp=%.1f str=%.1f spd=%.2f undead=%d soul=%d sprOk=%d bb=%d",
                         tname.c_str(), hpMax, str, spd, undead, soul, sprOk ? 1 : 0, bbCard);
                g_CEBattleDetail = bbuf;

                g_CEXpBefore = YYTK::GetGlobalVar("XP").AsDouble(0.0);
                g_CENewPerkBefore = YYTK::GetGlobalVar("NEW_PERK").AsInt(0);
                double killList = YYTK::GetGlobalVar("stat_kill_list").AsDouble(-1.0);
                g_CEKillsBefore = (fiendId >= 0 && DsListExists(killList) &&
                                   YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(killList)}).AsInt(0) > fiendId)
                                ? YYTK::CallBuiltin("ds_list_find_value", {RValue::FromDouble(killList), RValue::FromDouble(static_cast<double>(fiendId))}).AsDouble(0.0)
                                : -1.0;

                CaptureGameScreenshot("10_custom_enemy_battle.png");
                g_CEWaitFrames = 0;
                SetPhase(AutoTestPhase::ExpeditionCustomEnemyFightWait);
            }
            break;
        }

        case AutoTestPhase::ExpeditionCustomEnemyFightWait: {
            if (strcmp(eventName, "gml_Object_o_controller_Step_0") == 0 && g_PendingShotName.empty()) {
                int fights = YYTK::CallBuiltin("instance_number", {RValue::FromDouble(static_cast<double>(OBJ_O_FIGHT_WINDOW))}).AsInt(0);
                if (fights > 0) {
                    YYTK::SetGlobalVar("fight_pause", RValue::FromDouble(0.0));
                    YYTK::SetGlobalVar("road_pause",  RValue::FromDouble(1.0));
                    YYTK::SetGlobalVar("opt_fspeed",  RValue::FromDouble(1.0));
                    if (++g_CEWaitFrames > 600) {
                        if (g_CESpawnerTid > 0.0) {
                            DestroyTestNotRoadTile(g_CESpawnerTid, g_CESpawnerGx, g_CESpawnerGy);
                            g_CESpawnerTid = -1.0;
                        }
                        RecordCheck("custom_enemy_spawner_battle_and_kill", "FAIL", "Custom enemy battle did not finish within 600 frames");
                        SetPhase(AutoTestPhase::Finish);
                    }
                    break;
                }

                const CustomEnemyDef* fiendDef = FindCustomEnemyByKey("PlaceholderFiend", "example_pack");
                int fiendId = fiendDef ? fiendDef->id : -1;
                double xpAfter = YYTK::GetGlobalVar("XP").AsDouble(0.0);
                int newPerkAfter = YYTK::GetGlobalVar("NEW_PERK").AsInt(0);
                double killList = YYTK::GetGlobalVar("stat_kill_list").AsDouble(-1.0);
                double killsAfter = (fiendId >= 0 && DsListExists(killList) &&
                                     YYTK::CallBuiltin("ds_list_size", {RValue::FromDouble(killList)}).AsInt(0) > fiendId)
                                  ? YYTK::CallBuiltin("ds_list_find_value", {RValue::FromDouble(killList), RValue::FromDouble(static_cast<double>(fiendId))}).AsDouble(0.0)
                                  : -1.0;

                bool killOk = (g_CEKillsBefore >= 0.0) && (killsAfter >= g_CEKillsBefore + 1.0);
                bool xpOk = (fabs(xpAfter - g_CEXpBefore) > 0.01) || (newPerkAfter > g_CENewPerkBefore);

                if (g_CESpawnerTid > 0.0) {
                    DestroyTestNotRoadTile(g_CESpawnerTid, g_CESpawnerGx, g_CESpawnerGy);
                    g_CESpawnerTid = -1.0;
                }
                InvalidateBattleBackdropCache();
                TriggerBoardStatRecalc(selfInst);

                char rbuf[384];
                snprintf(rbuf, sizeof(rbuf),
                         "map(ok=%d,spr=%d,listCnt=%d) battle[%s] kill(%.0f->%.0f,ok=%d) xp(%.0f->%.0f,perk=%d->%d,ok=%d)",
                         g_CEMapOk ? 1 : 0, g_CEMapSprActual, g_CEMapListCount,
                         g_CEBattleDetail.c_str(),
                         g_CEKillsBefore, killsAfter, killOk ? 1 : 0,
                         g_CEXpBefore, xpAfter, g_CENewPerkBefore, newPerkAfter, xpOk ? 1 : 0);
                RecordBool("custom_enemy_spawner_battle_and_kill",
                           g_CEMapOk && g_CEBattleOk && killOk && xpOk, rbuf);
                SetPhase(AutoTestPhase::Finish);
            }
            break;
        }

        case AutoTestPhase::Finish: {
            if (isMainStep && g_PendingShotName.empty()) {
                char errBuf[64];
                snprintf(errBuf, sizeof(errBuf), "yy_errors=%d", g_AutoTestYYErrorCount);
                RecordBool("zero_yy_errors", g_AutoTestYYErrorCount == 0, errBuf);
                WriteAutoTestReport();
                if (YYTK::g_LogFile) fflush(YYTK::g_LogFile);
                g_ATGameEndCalled = true;
                g_ATPhase = AutoTestPhase::Done;
                YYTK::CallBuiltin("game_end", {});
            }
            break;
        }

        case AutoTestPhase::Inactive:
        case AutoTestPhase::Done:
            break;
    }
}

} // namespace CustomCardMod
