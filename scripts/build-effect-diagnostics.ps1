$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vcvars = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
$outDir = Join-Path $root 'native\build\diagnostics'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
Push-Location -LiteralPath $outDir
try {
    $compile = "call `"$vcvars`" >nul && cl /nologo /utf-8 /std:c++20 /EHsc /W4 /WX /O2 /MT /DUNICODE /D_UNICODE `"$root\native\tools\effect_console_diagnostics.cpp`" /Fe:EffectConsole-Diagnostics.exe"
    & cmd.exe /c $compile
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & '.\EffectConsole-Diagnostics.exe' --self-test
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
} finally { Pop-Location }
