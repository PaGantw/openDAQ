# Renders the source-package documents (HTML) to PDF with Microsoft Edge (headless).
#   powershell -ExecutionPolicy Bypass -File build_docs.ps1 -OutDir <folder>
param([Parameter(Mandatory = $true)][string]$OutDir)
$ErrorActionPreference = "Stop"
$edge = @("${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe", "$env:ProgramFiles\Microsoft\Edge\Application\msedge.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $edge) { throw "Microsoft Edge was not found" }
New-Item -ItemType Directory -Force $OutDir | Out-Null
$docs = @{
    "setup_guide_zh-TW.html" = "openDAQ_Studio_Setup_Guide_zh-TW.pdf"
    "setup_guide_en.html"    = "openDAQ_Studio_Setup_Guide_en.pdf"
    "code_tour_zh-TW.html"   = "openDAQ_Studio_Code_Tour_zh-TW.pdf"
    "code_tour_en.html"      = "openDAQ_Studio_Code_Tour_en.pdf"
}
foreach ($src in $docs.Keys) {
    $in = Join-Path $PSScriptRoot $src
    $out = Join-Path (Resolve-Path $OutDir) $docs[$src]
    $p = Start-Process $edge -ArgumentList "--headless=new", "--disable-gpu", "--no-pdf-header-footer", "--user-data-dir=$env:TEMP\opendaq_docs_edge", "--print-to-pdf=`"$out`"", "`"file:///$($in -replace '\\','/')`"" -PassThru -Wait -WindowStyle Hidden
    if (-not (Test-Path $out)) { throw "PDF was not written: $out" }
    "{0}  {1:N0} KB" -f $docs[$src], ((Get-Item $out).Length / 1KB)
}