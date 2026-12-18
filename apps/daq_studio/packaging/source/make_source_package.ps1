# Builds the source package of openDAQ Studio: the application sources plus a prebuilt openDAQ SDK,
# so customers can open, build and debug openDAQ Studio in Visual Studio without building the SDK.
#
#   powershell -ExecutionPolicy Bypass -File make_source_package.ps1 -BuildDir C:\path\to\build [-OutDir dist]
#
# BuildDir is a Release build of the "x64/msvc-*/daq-studio" preset (it holds the SDK and the HDF5 build).
param(
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [string]$OutDir = "",
    [string]$Docs = ""          # optional folder with the tutorial PDFs and the architecture guide
)
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$app = (Resolve-Path (Join-Path $here "..\..")).Path
$repo = (Resolve-Path (Join-Path $app "..\..")).Path
$BuildDir = (Resolve-Path $BuildDir).Path
if (-not $OutDir) { $OutDir = Join-Path $BuildDir "dist" }
New-Item -ItemType Directory -Force $OutDir | Out-Null

$version = (Select-String -Path (Join-Path $app "CMakeLists.txt") -Pattern 'set\(DAQ_STUDIO_VERSION "([^"]+)"\)').Matches[0].Groups[1].Value
$name = "openDAQ-Studio-$version-source"
$stage = Join-Path $OutDir $name
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null
Write-Host "Package: $stage"

# 1. top level: CMake project, presets, solution generator
Copy-Item (Join-Path $here "CMakeLists.txt"), (Join-Path $here "CMakePresets.json"), (Join-Path $here "generate_vs_solution.bat") $stage
Copy-Item (Join-Path $here "tools") $stage -Recurse
foreach ($f in Get-ChildItem $here -Filter "README*.md") { Copy-Item $f.FullName $stage }

# 2. application sources (files tracked by git only: no build output)
$files = git -C $app ls-files --cached --others --exclude-standard -- .
foreach ($rel in $files) {
    if ($rel -like "packaging/source/*") { continue }
    $dst = Join-Path $stage ("app\" + $rel)
    New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
    Copy-Item (Join-Path $app $rel) $dst
}

# 3. prebuilt openDAQ SDK (cmake --install of the build)
$sdk = Join-Path $stage "sdk\opendaq"
$cmake = (Get-Command cmake).Source
& $cmake --install $BuildDir --prefix $sdk --config Release | Out-Null
if ($LASTEXITCODE -ne 0) { throw "cmake --install failed" }
foreach ($junk in @("bindings", "lib\pkgconfig\hdf5.pc", "lib\libhdf5.settings")) {
    $p = Join-Path $sdk $junk
    if (Test-Path $p) { Remove-Item -Recurse -Force $p }
}

# 4. prebuilt HDF5 (static library + public headers)
$hdf5 = Join-Path $stage "sdk\hdf5"
New-Item -ItemType Directory -Force (Join-Path $hdf5 "include"), (Join-Path $hdf5 "lib") | Out-Null
Move-Item (Join-Path $sdk "lib\libhdf5.lib") (Join-Path $hdf5 "lib\libhdf5.lib")
$h5src = Join-Path $BuildDir "_deps\daq_studio_hdf5-src"
$h5bld = Join-Path $BuildDir "_deps\daq_studio_hdf5-build"
Copy-Item (Join-Path $h5src "src\*.h") (Join-Path $hdf5 "include")
Copy-Item (Join-Path $h5src "src\H5FDsubfiling\*.h") (Join-Path $hdf5 "include")
Copy-Item (Join-Path $h5bld "src\*.h") (Join-Path $hdf5 "include")
Copy-Item (Join-Path $h5src "COPYING") (Join-Path $hdf5 "LICENSE.txt")

# 5. the openDAQ SDK source files that the help panel shows
$shown = Select-String -Path (Join-Path $app "learn\topics\*.md") -Pattern '^source: ([^#| ]+)' |
         ForEach-Object { $_.Matches[0].Groups[1].Value } | Sort-Object -Unique
foreach ($rel in $shown) {
    if (Test-Path (Join-Path $app $rel)) { continue }
    $dst = Join-Path $stage ("sdk\opendaq_sources\" + $rel)
    New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
    Copy-Item (Join-Path $repo $rel) $dst
}
Copy-Item (Join-Path $repo "LICENSE") (Join-Path $stage "sdk\opendaq_sources\LICENSE.txt")

# 6. documents
Copy-Item (Join-Path $repo "LICENSE") (Join-Path $stage "LICENSE-openDAQ.txt")
# setup guide and code tour, rendered from docs/source_package
& (Join-Path $app "docs\source_package\build_docs.ps1") -OutDir (Join-Path $stage "docs")
if ($Docs) { Copy-Item (Join-Path $Docs "*") (Join-Path $stage "docs") -Recurse }

# 7. zip
$zip = Join-Path $OutDir "$name.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $stage -DestinationPath $zip -CompressionLevel Optimal
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
"{0}  {1}" -f $hash, (Split-Path $zip -Leaf) | Set-Content (Join-Path $OutDir "$name.zip.sha256") -Encoding ascii
"{0:N1} MB  {1}" -f ((Get-Item $zip).Length / 1MB), $zip
"SHA256 $hash"
