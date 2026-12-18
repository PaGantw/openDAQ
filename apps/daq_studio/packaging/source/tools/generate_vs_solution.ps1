# Generates the Visual Studio solution build\openDAQStudio.sln for openDAQ Studio and opens it.
# Started by generate_vs_solution.bat (double-click). Optional: -QtDir C:\Qt\6.8.3\msvc2022_64  -NoOpen
param(
    [string]$QtDir = "",
    [switch]$NoOpen
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root "build"

function Say($zh, $en) { Write-Host "$zh" -ForegroundColor Cyan; Write-Host "  $en" -ForegroundColor DarkGray }
function Fail($zh, $en) {
    Write-Host ""
    Write-Host "錯誤：$zh" -ForegroundColor Red
    Write-Host "Error: $en" -ForegroundColor Red
    Write-Host ""
    Read-Host "按 Enter 結束 / Press Enter to close" | Out-Null
    exit 1
}

# ---- 1. Visual Studio --------------------------------------------------------------------------------------------------
Say "1/4 尋找 Visual Studio ..." "Looking for Visual Studio ..."
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    Fail "找不到 Visual Studio。請先安裝 Visual Studio 2022 或 2026，並勾選「使用 C++ 的桌面開發」。" `
         "Visual Studio was not found. Install Visual Studio 2022 or 2026 with the workload 'Desktop development with C++'."
}
$vsJson = & $vswhere -all -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json | ConvertFrom-Json
$vs = $vsJson | Where-Object { [int]($_.installationVersion.Split('.')[0]) -ge 17 } |
      Sort-Object { [version]$_.installationVersion } -Descending | Select-Object -First 1
if (-not $vs) {
    Fail "Visual Studio 沒有安裝 C++ 工具。請開啟 Visual Studio Installer，修改並勾選「使用 C++ 的桌面開發」。" `
         "Visual Studio has no C++ tools. In the Visual Studio Installer choose Modify and select 'Desktop development with C++'."
}
if ($vs.isComplete -eq $false) {
    Fail "Visual Studio 的安裝或更新還沒完成（$($vs.installationPath)）。請開啟 Visual Studio Installer，按「更新」或「繼續」讓它完成，再重新執行這個檔案。" `
         "The Visual Studio installation or update is not complete ($($vs.installationPath)). Open the Visual Studio Installer, let the update finish (Update / Resume), then run this file again."
}
$major = [int]($vs.installationVersion.Split('.')[0])
$generator = if ($major -ge 18) { "Visual Studio 18 2026" } else { "Visual Studio 17 2022" }
Write-Host "  $($vs.displayName)  ($($vs.installationPath))"

$cmake = Join-Path $vs.installationPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if (-not (Test-Path $cmake)) {
    $c = Get-Command cmake -ErrorAction SilentlyContinue
    if ($c) { $cmake = $c.Source } else {
        Fail "找不到 CMake。請在 Visual Studio Installer 勾選「C++ CMake tools for Windows」。" `
             "CMake was not found. In the Visual Studio Installer select 'C++ CMake tools for Windows'."
    }
}

# ---- 2. Qt -------------------------------------------------------------------------------------------------------------
Say "2/4 尋找 Qt 6 (MSVC 64 位元) ..." "Looking for Qt 6 (MSVC 64-bit) ..."
if (-not $QtDir) { $QtDir = $env:QT_DIR }
if (-not $QtDir) {
    $candidates = @()
    foreach ($base in @("C:\Qt", "D:\Qt", (Join-Path $env:USERPROFILE "Qt"))) {
        if (Test-Path $base) {
            $candidates += Get-ChildItem $base -Directory -ErrorAction SilentlyContinue |
                Where-Object { $_.Name -match '^6\.\d+' } |
                ForEach-Object { Get-ChildItem $_.FullName -Directory -Filter "msvc20*_64" -ErrorAction SilentlyContinue }
        }
    }
    $best = $candidates | Where-Object { Test-Path (Join-Path $_.FullName "lib\cmake\Qt6\Qt6Config.cmake") } |
            Sort-Object { [version]($_.Parent.Name) } -Descending | Select-Object -First 1
    if ($best) { $QtDir = $best.FullName }
}
if (-not $QtDir -or -not (Test-Path (Join-Path $QtDir "lib\cmake\Qt6\Qt6Config.cmake"))) {
    Fail "找不到 Qt 6。請安裝 Qt 6.5 以上的「MSVC 2022 64-bit」版本（例如 C:\Qt\6.8.3\msvc2022_64），或執行：generate_vs_solution.bat C:\你的Qt路徑\msvc2022_64" `
         "Qt 6 was not found. Install Qt 6.5 or newer, 'MSVC 2022 64-bit' (e.g. C:\Qt\6.8.3\msvc2022_64), or run: generate_vs_solution.bat C:\path\to\Qt\msvc2022_64"
}
$QtDir = (Resolve-Path $QtDir).Path
Write-Host "  $QtDir"

# ---- 3. CMake: generate the solution ----------------------------------------------------------------------------------
Say "3/4 產生 Visual Studio 方案 (build\openDAQStudio.sln / .slnx) ..." "Generating the Visual Studio solution (build\openDAQStudio.sln / .slnx) ..."
$cache = Join-Path $build "CMakeCache.txt"
if (Test-Path $cache) {
    $old = Select-String -Path $cache -Pattern '^CMAKE_GENERATOR:INTERNAL=(.*)$' | ForEach-Object { $_.Matches[0].Groups[1].Value }
    if ($old -and $old -ne $generator) { Remove-Item -Recurse -Force $build }
}
& $cmake -S $root -B $build -G $generator -A x64 "-DQT_DIR=$($QtDir -replace '\\','/')"
if ($LASTEXITCODE -ne 0) {
    Fail "CMake 產生方案失敗，請看上面的訊息。" "CMake could not generate the solution, see the messages above."
}

# ---- 4. open -----------------------------------------------------------------------------------------------------------
$sln = Join-Path $build "openDAQStudio.sln"
if (-not (Test-Path $sln)) { $sln = Join-Path $build "openDAQStudio.slnx" }
Say "4/4 完成：$sln" "Done: $sln"
Write-Host ""
Write-Host "在 Visual Studio 按「▶ 本機 Windows 偵錯工具」(F5) 即可建置並啟動 openDAQ Studio。" -ForegroundColor Green
Write-Host "In Visual Studio press 'Local Windows Debugger' (F5) to build and start openDAQ Studio." -ForegroundColor Green
if (-not $NoOpen) {
    Start-Process (Join-Path $vs.installationPath "Common7\IDE\devenv.exe") -ArgumentList "`"$sln`""
}
