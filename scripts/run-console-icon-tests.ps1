# Component test: DirectWrite/GDI/GDI+ memory bitmaps only. No windows, host or SDK.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vcvars = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
$out = Join-Path $root 'artifacts\console-icon-tests'
New-Item -ItemType Directory -Force -Path $out | Out-Null
Push-Location $out
try {
    $cmd = "call `"$vcvars`" >nul && cl /nologo /utf-8 /std:c++20 /EHsc /W3 `"$root\native\tests\console_icon_tests.cpp`" `"$root\native\src\ui_theme.cpp`" /Fe:icons.exe user32.lib gdi32.lib gdiplus.lib ole32.lib"
    cmd.exe /c $cmd
    if ($LASTEXITCODE) { throw 'Icon test build failed' }
    & .\icons.exe styles-520.png styles-360.png
    if ($LASTEXITCODE) { throw 'Icon tests failed' }
} finally { Pop-Location }
