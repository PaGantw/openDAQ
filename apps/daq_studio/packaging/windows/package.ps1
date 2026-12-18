<#
 Packs a Release build of openDAQ Studio for customers: a folder and a zip that run without installing anything
 (Qt and openDAQ modules included), and - when Inno Setup 6 is installed - a Setup .exe.

 Usage (PowerShell, from the openDAQ folder, after building the Release configuration):
   apps\daq_studio\packaging\windows\package.ps1 -BuildDir build\x64\msvc-22\daq-studio
 Result: <BuildDir>\dist\openDAQ-Studio-<version>\, openDAQ-Studio-<version>-win64.zip and openDAQ-Studio-<version>-setup.exe
#>
param(
    [string]$BuildDir = "build\x64\msvc-22\daq-studio",
    [string]$Version = "",
    [string]$QtBin = ""   # folder with windeployqt.exe; found through PATH or CMAKE_PREFIX_PATH when empty
)
$ErrorActionPreference = "Stop"

$buildDir = (Resolve-Path $BuildDir).Path
$binDir = Join-Path $buildDir "bin\Release"
if (-not (Test-Path (Join-Path $binDir "opendaq_studio.exe"))) {
    $binDir = Join-Path $buildDir "bin"
}
if (-not (Test-Path (Join-Path $binDir "opendaq_studio.exe"))) {
    throw "opendaq_studio.exe not found in $buildDir - build the Release configuration first."
}

if (-not $Version) {
    $cmake = Get-Content (Join-Path $PSScriptRoot "..\..\CMakeLists.txt") -Raw
    if ($cmake -match 'set\(DAQ_STUDIO_VERSION "([^"]+)"\)') { $Version = $Matches[1] } else { $Version = "0.0.0" }
}

# windeployqt
$deploy = $null
if ($QtBin) { $deploy = Join-Path $QtBin "windeployqt.exe" }
if (-not $deploy -or -not (Test-Path $deploy)) {
    $found = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
    if ($found) { $deploy = $found.Source }
}
if ((-not $deploy -or -not (Test-Path $deploy)) -and $env:CMAKE_PREFIX_PATH) {
    foreach ($prefix in $env:CMAKE_PREFIX_PATH.Split(";")) {
        $candidate = Join-Path $prefix "bin\windeployqt.exe"
        if (Test-Path $candidate) { $deploy = $candidate; break }
    }
}
if (-not $deploy -or -not (Test-Path $deploy)) {
    throw "windeployqt.exe not found. Pass -QtBin D:\Qt\6.12.1\msvc2022_64\bin"
}

$name = "openDAQ-Studio-$Version"
$dist = Join-Path $buildDir "dist"
$stage = Join-Path $dist $name
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage | Out-Null

# the program, its libraries, the openDAQ modules and the programs that the help panel starts
Copy-Item (Join-Path $binDir "opendaq_studio.exe") $stage
Get-ChildItem $binDir -Filter *.dll | ForEach-Object { Copy-Item $_.FullName $stage }
Get-ChildItem $binDir -Filter "example_*.exe" | ForEach-Object { Copy-Item $_.FullName $stage }

$translations = Join-Path $binDir "translations"
if (Test-Path $translations) { Copy-Item $translations (Join-Path $stage "translations") -Recurse }

& $deploy --release --no-translations --no-system-d3d-compiler --no-opengl-sw (Join-Path $stage "opendaq_studio.exe")
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }

# The Microsoft Visual C++ runtime goes next to the program (app-local deployment), so that a customer PC that never
# had Visual Studio installed can start it. Taken from the Visual Studio redistributable folder, else from System32.
$runtimeNames = @("vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll", "msvcp140_1.dll", "msvcp140_2.dll", "concrt140.dll")
$runtimeFolders = @()
if ($env:VCToolsRedistDir) { $runtimeFolders += Get-ChildItem (Join-Path $env:VCToolsRedistDir "x64") -Directory -Filter "Microsoft.VC*.CRT" -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName } }
foreach ($root in @("${env:ProgramFiles}\Microsoft Visual Studio", "${env:ProgramFiles(x86)}\Microsoft Visual Studio")) {
    if (Test-Path $root) {
        $runtimeFolders += Get-ChildItem $root -Recurse -Directory -Filter "Microsoft.VC*.CRT" -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -match "\\x64\\" -and $_.FullName -notmatch "Onecore|debug" } | ForEach-Object { $_.FullName }
    }
}
$runtimeFolders += (Join-Path $env:SystemRoot "System32")
$copied = @()
foreach ($dll in $runtimeNames) {
    foreach ($folder in $runtimeFolders) {
        $source = Join-Path $folder $dll
        if (Test-Path $source) { Copy-Item $source $stage -Force; $copied += $dll; break }
    }
}
Write-Host "Visual C++ runtime copied: $($copied -join ', ')"
foreach ($required in @("vcruntime140.dll", "msvcp140.dll")) {
    if ($copied -notcontains $required) { Write-Warning "$required was not found: the package needs the Visual C++ Redistributable on the customer PC." }
}

$appDir = Join-Path $PSScriptRoot "..\.."
Copy-Item (Join-Path $appDir "README.md") $stage -ErrorAction SilentlyContinue
$docs = Join-Path $stage "docs"
New-Item -ItemType Directory -Path $docs | Out-Null
Get-ChildItem (Join-Path $appDir "docs") -Filter *.md | ForEach-Object { Copy-Item $_.FullName $docs }

# license texts of the program and of the libraries in it (Qt, HDF5, Boost, ...)
Copy-Item (Join-Path $appDir "packaging\licenses") (Join-Path $stage "licenses") -Recurse

# the manuals that the Help menu and the Start menu open
$manual = Join-Path $stage "manual"
New-Item -ItemType Directory -Path $manual | Out-Null
Get-ChildItem (Join-Path $appDir "docs\manual\dist") -Recurse -File -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName $manual }
foreach ($file in @("zh-TW.html", "zh-TW.pdf", "en.html", "en.pdf")) {
    if (-not (Test-Path (Join-Path $manual "openDAQ_Studio_Manual_$file"))) { Write-Warning "openDAQ_Studio_Manual_$file is missing: the package has no such manual." }
}

# a quick check that the packed program starts and finds its modules
$selfTest = & (Join-Path $stage "opendaq_studio.exe") --self-test 2>&1 | Out-String
Write-Host $selfTest
if ($LASTEXITCODE -ne 0) { Write-Warning "self-test of the packed program returned $LASTEXITCODE" }

$zip = Join-Path $dist "$name-win64.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $stage -DestinationPath $zip
Write-Host "Portable package: $zip"

# installer (optional)
$iscc = $null
foreach ($candidate in @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe", "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe")) {
    if ($candidate -and (Test-Path $candidate)) { $iscc = $candidate; break }
}
if ($iscc) {
    & $iscc "/DAppVersion=$Version" "/DSourceDir=$stage" "/DOutputDir=$dist" (Join-Path $PSScriptRoot "daq_studio.iss")
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed" }
    Write-Host "Installer: $(Join-Path $dist "$name-setup.exe")"
} else {
    Write-Host "Inno Setup 6 not found - only the zip was created. Install it from https://jrsoftware.org/isdl.php for a Setup.exe."
}
