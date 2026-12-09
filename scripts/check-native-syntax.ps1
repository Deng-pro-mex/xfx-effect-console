param([switch]$IncludeHarness)
$ErrorActionPreference='Stop'
# Syntax-only: no object/link/AEX output, no window/test execution, no AE access.
$root=Split-Path -Parent $PSScriptRoot
$vcvars='C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
$sdk=Join-Path $root 'vendor\ae-sdk\Examples'
$targets=@((Join-Path $root 'native\plugin\XFXNativeConsole.cpp'))
if($IncludeHarness){$targets+=Join-Path $root 'native\tests\native_ui_tests.cpp'}
foreach($source in $targets){
    $command="call `"$vcvars`" >nul && cl /nologo /Zs /utf-8 /std:c++20 /EHsc /W3 /bigobj /DWIN32 /D_WINDOWS /DUNICODE /D_UNICODE /DMSWindows /I`"$sdk\Headers`" /I`"$sdk\Headers\SP`" /I`"$sdk\Resources`" /I`"$sdk\Util`" `"$source`""
    cmd.exe /d /c $command
    if($LASTEXITCODE){throw "Syntax-only validation failed: $source ($LASTEXITCODE)"}
}
Write-Output 'PASS syntax only; no executable produced or executed, AE untouched'
