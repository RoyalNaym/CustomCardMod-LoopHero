param(
    [ValidateSet("full", "smoke")]
    [string]$Suite = "full",
    [switch]$NoBuild,
    [switch]$NoDeploy,
    [switch]$NoScreenshots,
    [switch]$NoFreshExpedition,
    [int]$TimeoutSeconds = 120,
    [string]$LoopHeroDir = "C:\Program Files (x86)\Steam\steamapps\common\Loop Hero"
)

$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$AssetsDir = Join-Path $LoopHeroDir "Assets\CustomCard"
$AutoexecDir = Join-Path $LoopHeroDir "autoexec"
$UiDest = Join-Path $AssetsDir "ui"
$PacksDest = Join-Path $AssetsDir "packs"
$ExampleDest = Join-Path $PacksDest "example_pack"
$ReqPath = Join-Path $AssetsDir "autotest_request.json"
$ReportPath = Join-Path $AssetsDir "autotest_report.json"
$ScreensDir = Join-Path $AssetsDir "autotest_screens"
$LogPath = Join-Path $AssetsDir "custom_card.log"
$ExePath = Join-Path $LoopHeroDir "Loop Hero.exe"
$SaveDir = Join-Path $env:LOCALAPPDATA "Loop_Hero\76561198335626371"

# 1. Build
if (-not $NoBuild) {
    Write-Host "=== Building CustomCardMod ==="
    & powershell -ExecutionPolicy Bypass -File (Join-Path $Root "build.ps1")
    if ($LASTEXITCODE -ne 0) {
        throw "build.ps1 failed with exit code $LASTEXITCODE"
    }
}

# 2. Deploy
if (-not $NoDeploy) {
    Write-Host "=== Deploying to $LoopHeroDir ==="
    New-Item -ItemType Directory -Force -Path $AutoexecDir | Out-Null
    New-Item -ItemType Directory -Force -Path $AssetsDir | Out-Null
    New-Item -ItemType Directory -Force -Path $UiDest | Out-Null
    New-Item -ItemType Directory -Force -Path $PacksDest | Out-Null

    # Clean up legacy flat-layout files in Assets\CustomCard while preserving config.ini, wanderer_state.json, and user packs
    Get-ChildItem -Path $AssetsDir -File -Filter "*.png" -ErrorAction SilentlyContinue | Remove-Item -Force
    foreach ($legacyDir in @("cards", "enemies")) {
        $p = Join-Path $AssetsDir $legacyDir
        if (Test-Path $p) { Remove-Item -Recurse -Force $p }
    }

    Copy-Item -Force (Join-Path $Root "build\LH_CustomCard.dll") (Join-Path $AutoexecDir "LH_CustomCard.dll")
    Copy-Item -Force (Join-Path $Root "ui\*.png") $UiDest

    if (Test-Path $ExampleDest) {
        Remove-Item -Recurse -Force $ExampleDest
    }
    Copy-Item -Recurse -Force (Join-Path $Root "packs\example_pack") $ExampleDest
}

# Win32 helper to dismiss TinyModInjector #32770 dialog and keep Loop Hero focused
if (-not ("AutoTestWin32" -as [type])) {
    Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;

public static class AutoTestWin32 {
    public delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);

    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);
    [DllImport("user32.dll", CharSet = CharSet.Auto)] public static extern int GetClassName(IntPtr hWnd, StringBuilder lpClassName, int nMaxCount);
    [DllImport("user32.dll", CharSet = CharSet.Auto)] public static extern int GetWindowText(IntPtr hWnd, StringBuilder lpString, int nMaxCount);
    [DllImport("user32.dll", CharSet = CharSet.Auto)] public static extern IntPtr FindWindowEx(IntPtr hwndParent, IntPtr hwndChildAfter, string lpszClass, string lpszWindow);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint idAttach, uint idAttachTo, bool fAttach);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    [DllImport("user32.dll")] public static extern bool BringWindowToTop(IntPtr hWnd);
    [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);

    public const uint BM_CLICK = 0x00F5;

    public static string DismissInjectorDialog(uint targetPid) {
        string found = null;
        EnumWindows((hWnd, lParam) => {
            if (!IsWindowVisible(hWnd)) return true;
            uint pid;
            GetWindowThreadProcessId(hWnd, out pid);
            if (pid != targetPid) return true;
            var cls = new StringBuilder(64);
            GetClassName(hWnd, cls, cls.Capacity);
            if (cls.ToString() == "#32770") {
                var title = new StringBuilder(256);
                GetWindowText(hWnd, title, title.Capacity);
                string t = title.ToString();
                if (t.IndexOf("TinyModInjector", StringComparison.OrdinalIgnoreCase) >= 0) {
                    IntPtr btn = FindWindowEx(hWnd, IntPtr.Zero, "Button", null);
                    if (btn != IntPtr.Zero) {
                        PostMessage(btn, BM_CLICK, IntPtr.Zero, IntPtr.Zero);
                        found = "TINY";
                    }
                } else if (t.IndexOf("Fatal Error", StringComparison.OrdinalIgnoreCase) >= 0 ||
                           t.IndexOf("Error", StringComparison.OrdinalIgnoreCase) >= 0) {
                    var body = new StringBuilder();
                    IntPtr child = IntPtr.Zero;
                    while ((child = FindWindowEx(hWnd, child, "Static", null)) != IntPtr.Zero) {
                        var st = new StringBuilder(2048);
                        GetWindowText(child, st, st.Capacity);
                        string s = st.ToString().Trim();
                        if (s.Length > 0) {
                            if (body.Length > 0) body.Append(" | ");
                            body.Append(s);
                        }
                    }
                    found = "ERROR:" + t + (body.Length > 0 ? " | " + body.ToString() : "");
                }
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }

    public static bool FocusGameWindow(uint targetPid) {
        bool focused = false;
        EnumWindows((hWnd, lParam) => {
            if (!IsWindowVisible(hWnd)) return true;
            uint pid;
            uint targetTid = GetWindowThreadProcessId(hWnd, out pid);
            if (pid != targetPid) return true;
            var cls = new StringBuilder(64);
            GetClassName(hWnd, cls, cls.Capacity);
            if (cls.ToString() == "YYGameMakerYY") {
                IntPtr fg = GetForegroundWindow();
                if (fg != hWnd) {
                    uint fgPid;
                    uint fgTid = (fg != IntPtr.Zero) ? GetWindowThreadProcessId(fg, out fgPid) : 0;
                    uint curTid = GetCurrentThreadId();
                    bool attachedFg = false;
                    bool attachedTarget = false;
                    try {
                        if (fgTid != 0 && fgTid != curTid) attachedFg = AttachThreadInput(curTid, fgTid, true);
                        if (targetTid != 0 && targetTid != curTid && targetTid != fgTid) attachedTarget = AttachThreadInput(curTid, targetTid, true);
                        ShowWindow(hWnd, 9);
                        BringWindowToTop(hWnd);
                        SetForegroundWindow(hWnd);
                    } finally {
                        if (attachedTarget) AttachThreadInput(curTid, targetTid, false);
                        if (attachedFg) AttachThreadInput(curTid, fgTid, false);
                    }
                }
                focused = (GetForegroundWindow() == hWnd);
                return false;
            }
            return true;
        }, IntPtr.Zero);
        return focused;
    }
}
"@
}

function Get-FileSnapshot {
    $map = @{}
    $targets = @()
    $saveRoot = Join-Path $env:LOCALAPPDATA "Loop_Hero"
    if (Test-Path $saveRoot) {
        $targets += Get-ChildItem -File $saveRoot | Select-Object -ExpandProperty FullName
    }
    if (Test-Path $SaveDir) {
        $targets += Get-ChildItem -File $SaveDir | Select-Object -ExpandProperty FullName
    }
    $cfgPath = Join-Path $AssetsDir "config.ini"
    if (Test-Path $cfgPath) { $targets += $cfgPath }
    $wPath = Join-Path $AssetsDir "wanderer_state.json"
    if (Test-Path $wPath) { $targets += $wPath }

    foreach ($p in $targets) {
        $h = Get-FileHash -Algorithm SHA256 -Path $p
        $map[$p] = $h.Hash
    }
    return $map
}

function Compare-FileSnapshots($before, $after) {
    $diffs = @()
    foreach ($k in $before.Keys) {
        if (-not $after.ContainsKey($k)) {
            $diffs += "DELETED: $k"
        } elseif ($before[$k] -ne $after[$k]) {
            $diffs += "MODIFIED: $k"
        }
    }
    foreach ($k in $after.Keys) {
        if (-not $before.ContainsKey($k)) {
            $diffs += "CREATED: $k"
        }
    }
    return $diffs
}

# 3. Clean stale runtime artifacts & snapshot saves
if (Test-Path $ReportPath) { Remove-Item -Force $ReportPath }
if (Test-Path $ScreensDir) { Remove-Item -Force (Join-Path $ScreensDir "*.png") -ErrorAction SilentlyContinue }
New-Item -ItemType Directory -Force -Path $AssetsDir | Out-Null

$snapBefore = Get-FileSnapshot

# Ensure no stray Loop Hero is already running
$existing = Get-Process -Name "Loop Hero" -ErrorAction SilentlyContinue
if ($existing) {
    throw "Loop Hero.exe is already running (PID $($existing.Id -join ', ')). Please close it before running autotest."
}

# 4. Write autotest request
$captureFlag = (-not $NoScreenshots)
$freshFlag = (-not $NoFreshExpedition)
$reqObj = [ordered]@{
    suite = $Suite
    fresh_expedition = $freshFlag
    capture_screenshots = $captureFlag
    timeout_frames = 3600
}
($reqObj | ConvertTo-Json) | Set-Content -Path $ReqPath -Encoding UTF8

$proc = $null
$timedOut = $false
$integrityDiffs = @()
$maxAttempts = 3
try {
    for ($attempt = 1; $attempt -le $maxAttempts; $attempt++) {
        if (-not (Test-Path $ReqPath)) {
            ($reqObj | ConvertTo-Json) | Set-Content -Path $ReqPath -Encoding UTF8
        }
        $timedOut = $false
        $errorDialogSeen = $null
        Write-Host "=== Launching Loop Hero ($Suite suite, attempt $attempt/$maxAttempts, timeout ${TimeoutSeconds}s) ==="
        $proc = Start-Process -FilePath $ExePath -WorkingDirectory $LoopHeroDir -PassThru
        $launchTime = Get-Date
        $deadline = $launchTime.AddSeconds($TimeoutSeconds)
        $dialogClicked = $false
        $focusLogged = $false
        $lastFocus = [DateTime]::MinValue

        while (-not $proc.HasExited) {
            if ((Get-Date) -gt $deadline) {
                $timedOut = $true
                break
            }
            $dlg = [AutoTestWin32]::DismissInjectorDialog([uint32]$proc.Id)
            if ($dlg -eq "TINY" -and -not $dialogClicked) {
                $dialogClicked = $true
                Write-Host "Dismissed TinyModInjector dialog."
            } elseif ($dlg -and $dlg.StartsWith("ERROR:")) {
                $errorDialogSeen = $dlg
                Write-Host "Detected error dialog: $dlg" -ForegroundColor Red
                $fgHwnd = [AutoTestWin32]::GetForegroundWindow()
                $fgCls = New-Object System.Text.StringBuilder 64
                if ($fgHwnd -ne [IntPtr]::Zero) { [void][AutoTestWin32]::GetClassName($fgHwnd, $fgCls, $fgCls.Capacity) }
                Write-Host ("Foreground window at error time: hwnd={0} class='{1}'" -f $fgHwnd, $fgCls.ToString()) -ForegroundColor Yellow
                break
            }
            if (((Get-Date) - $launchTime).TotalSeconds -lt 10 -and ((Get-Date) - $lastFocus).TotalMilliseconds -ge 50) {
                if ([AutoTestWin32]::FocusGameWindow([uint32]$proc.Id)) {
                    if (-not $focusLogged) {
                        $focusLogged = $true
                        Write-Host "Focused YYGameMakerYY window."
                    }
                }
                $lastFocus = Get-Date
            }
            if (((Get-Date) - $launchTime).TotalSeconds -lt 10) {
                Start-Sleep -Milliseconds 50
            } else {
                Start-Sleep -Milliseconds 100
            }
        }

        if ($errorDialogSeen -and $errorDialogSeen.IndexOf("D3D11Hooker.cpp", [StringComparison]::OrdinalIgnoreCase) -ge 0 -and $attempt -lt $maxAttempts) {
            Write-Host "Transient YYToolkit D3D11Hooker race detected; terminating PID $($proc.Id) and retrying..." -ForegroundColor Yellow
            if ($proc -and (-not $proc.HasExited)) {
                Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
            }
            $proc = $null
            Start-Sleep -Milliseconds 1000
            continue
        }
        break
    }
} finally {
    if (Test-Path $ReqPath) {
        Remove-Item -Force $ReqPath -ErrorAction SilentlyContinue
    }
    if ($proc -and (-not $proc.HasExited)) {
        Write-Host "Killing Loop Hero (PID $($proc.Id)) due to timeout..."
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 500
    }
    $snapAfter = Get-FileSnapshot
    $integrityDiffs = Compare-FileSnapshots $snapBefore $snapAfter
}

Write-Host ""
Write-Host "=== Save & Config Integrity ==="
if ($integrityDiffs.Count -eq 0) {
    Write-Host "OK: 0 save/config files changed."
} else {
    Write-Host "FAIL: Save/config mutations detected:" -ForegroundColor Red
    foreach ($d in $integrityDiffs) { Write-Host "  $d" -ForegroundColor Red }
}

if ($timedOut) {
    Write-Host "FAIL: Timed out after ${TimeoutSeconds}s." -ForegroundColor Red
}

if (-not (Test-Path $ReportPath)) {
    Write-Host "FAIL: autotest_report.json was not produced." -ForegroundColor Red
    if (Test-Path $LogPath) {
        Write-Host "--- custom_card.log tail ---"
        Get-Content $LogPath -Tail 40
    }
    exit 1
}

$report = Get-Content $ReportPath -Raw | ConvertFrom-Json
Write-Host ""
Write-Host "=== AutoTest Report ($($report.suite), entry=$($report.entry_mode), frames=$($report.frames)) ==="
Write-Host "Passed: $($report.passed)  Failed: $($report.failed)  Skipped: $($report.skipped)  YYErrors: $($report.yy_errors)"
foreach ($c in $report.checks) {
    $color = "Green"
    if ($c.status -eq "FAIL") { $color = "Red" }
    elseif ($c.status -eq "SKIP") { $color = "Yellow" }
    Write-Host ("  [{0,-4}] {1,-36} {2}" -f $c.status, $c.name, $c.detail) -ForegroundColor $color
}

if ($report.screenshots -and $report.screenshots.Count -gt 0) {
    Write-Host ""
    Write-Host "=== Screenshots ==="
    foreach ($s in $report.screenshots) {
        Write-Host "  $(Join-Path $ScreensDir $s)"
    }
}

if ($timedOut -or $integrityDiffs.Count -gt 0 -or $report.failed -gt 0 -or $report.yy_errors -gt 0) {
    exit 1
}
exit 0
