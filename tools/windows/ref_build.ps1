# Builds tools\ref\out\spout_ref.exe, the reference Spout program of the autotest, with the official Spout SDK.
# -Sdk: a checkout of https://github.com/leadedge/Spout2 (its SPOUTSDK folder is used)
param([string]$Root = (Resolve-Path "$PSScriptRoot\..\..").Path, [string]$Sdk = 'C:\SDKs\Spout2')
$vs = & 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe' -products * -latest -property installationPath
$gl = "$Sdk\SPOUTSDK\SpoutGL"; $dx = "$Sdk\SPOUTSDK\SpoutDirectX\SpoutDX"
if (-not (Test-Path "$dx\SpoutDX.cpp")) { "Spout SDK not found: $dx\SpoutDX.cpp"; exit 1 }
$out = "$Root\tools\ref\out"
New-Item -ItemType Directory -Force $out | Out-Null
$src = @("$Root\tools\ref\spout_ref.cpp", "$dx\SpoutDX.cpp") + ('SpoutCopy', 'SpoutDirectX', 'SpoutFrameCount', 'SpoutSenderNames', 'SpoutSharedMemory', 'SpoutUtils' | ForEach-Object { "$gl\$_.cpp" })
$list = ($src | ForEach-Object { "`"$_`"" }) -join ' '
$bat = "$out\build.cmd"
Set-Content $bat -Encoding ascii -Value "@call `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul`r`ncd /d `"$out`"`r`ncl /nologo /EHsc /O2 /MD /std:c++17 /I`"$gl`" /I`"$dx`" $list /Fe:spout_ref.exe /link d3d11.lib dxgi.lib user32.lib shell32.lib advapi32.lib gdi32.lib"
cmd /c "`"$bat`" 2>&1" | Select-String 'error|LNK' | Select-Object -First 20
Get-Item "$out\spout_ref.exe" | Select-Object Name, Length
