$ErrorActionPreference = 'Stop'

# Pure-core console test only. Never builds/loads the product, touches AE,
# creates a window, or registers a hotkey. Objects/exe stay in an isolated temp dir.
$root = Split-Path -Parent $PSScriptRoot
$vcvars = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path -LiteralPath $vcvars -PathType Leaf)) {
    throw "Installed MSVC environment not found: $vcvars"
}
$outDir = Join-Path ([System.IO.Path]::GetTempPath()) ('xfx-diagnostic-tests-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $outDir | Out-Null
$exe = Join-Path $outDir 'diagnostic_log_tests.exe'
$compile = "call `"$vcvars`" >nul && cl /nologo /utf-8 /std:c++20 /EHsc /W4 /WX /O2 /DUNICODE /D_UNICODE /I`"$root\native\src`" `"$root\native\tests\diagnostic_log_tests.cpp`" /Fe:`"$exe`""
Write-Host "Isolated pure-core diagnostics test directory: $outDir"
Push-Location $outDir
try {
    cmd.exe /c $compile
    if ($LASTEXITCODE -ne 0) { throw "Diagnostic core test compilation failed: $LASTEXITCODE" }
    & $exe
    if ($LASTEXITCODE -ne 0) { throw "Diagnostic core tests failed: $LASTEXITCODE" }
} finally {
    Pop-Location
    # Keep artifacts/evidence in this uniquely generated temp directory; no deletion
    # or cleanup can accidentally target the workspace or an AE installation.
}
