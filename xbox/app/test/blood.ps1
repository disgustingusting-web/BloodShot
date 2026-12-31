# Build the Blood core from blood/ and run the shadow parity test on a PC: the ys_core.dll C ABI (the DLL the launcher
# links) called next to the C++ functions it mirrors. Also runs the Blood workspace's own check, lint and tests.
#     powershell -ExecutionPolicy Bypass -File xbox\app\test\blood.ps1 [-Blood <blood.exe>]
param(
    [string]$Blood = ''
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\common.ps1')
Enter-VsEnv
$here = $PSScriptRoot
$bloodExe = Get-BloodExe -Blood $Blood
Push-Location (Join-Path $RepoRoot 'blood')
try {
    & $bloodExe check
    if ($LASTEXITCODE) { throw "blood check failed ($LASTEXITCODE)" }
    & $bloodExe lint
    if ($LASTEXITCODE) { throw "blood lint failed ($LASTEXITCODE)" }
    & $bloodExe test
    if ($LASTEXITCODE) { throw "blood test failed ($LASTEXITCODE)" }
} finally {
    Pop-Location
}
$bloodOut = Build-BloodCore $bloodExe
$out = Join-Path $XboxOut 'app-test'
New-Item -ItemType Directory -Force $out | Out-Null
$src = (Join-Path $here 'blood_shadow_test.cpp'), (Join-Path $here '..\blood_shadow.cpp'), (Join-Path $here '..\profiles.cpp')
cl /nologo /std:c++20 /EHsc /O2 /W4 /MT /utf-8 "/I$bloodOut" /Fo"$out\\" $src /link /OUT:"$out\blood_shadow_test.exe" "$bloodOut\ys_core.lib"
if ($LASTEXITCODE) { throw 'blood_shadow_test.exe did not build (cl)' }
Copy-Item (Join-Path $bloodOut 'ys_core.dll') $out -Force
# (ys_core.dll links the C runtime statically: remove any old app-local copy from an earlier dynamic-CRT test)
Get-ChildItem $out -Filter 'vcruntime140*.dll' -File -ErrorAction SilentlyContinue | Remove-Item -Force
& (Join-Path $out 'blood_shadow_test.exe')
exit $LASTEXITCODE
