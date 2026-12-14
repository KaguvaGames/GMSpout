# Builds the GMSpout demo with Igor and runs its autotest (GMSPOUT_AUTOTEST=1). Must run in the desktop session (see task.ps1).
# -Build also builds the DLL first. -Ref runs the reference programs of tools\ref beside the game (build them with
# tools\windows\ref_build.ps1); -RefAdapter N makes them use that graphics card (0, 1...), -1 the default one.
param([string]$Root = (Resolve-Path "$PSScriptRoot\..\..").Path, [string]$Work = 'C:\gmx\gmspout\work', [switch]$Build, [switch]$Ref, [int]$RefAdapter = -1)
$ErrorActionPreference = 'Continue'
$proj = "$Root\source\GMSpout_gml\GMSpout.yyp"
$out = "$Work\out"
New-Item -ItemType Directory -Force $Work, $out | Out-Null
Get-ChildItem $out -File | Remove-Item -Force
$rtRoot = 'C:\ProgramData\GameMakerStudio2\Cache\runtimes'
$rt = (Get-ChildItem $rtRoot -Directory -Filter 'runtime-*' | Sort-Object { [version]($_.Name -replace 'runtime-', '') } -Descending | Select-Object -First 1).FullName
$igor = Join-Path $rt 'bin\igor\windows\x64\Igor.exe'
$runner = Join-Path $rt 'windows\x64\Runner.exe'
$uf = Get-ChildItem "$env:APPDATA\GameMakerStudio2" -Directory | Where-Object { Test-Path (Join-Path $_.FullName 'licence.plist') } | Select-Object -First 1
"runtime: $rt"
if ($Build) { & "$PSScriptRoot\build.ps1" -Root $Root }
if (-not (Test-Path "$Root\source\GMSpout_gml\extensions\GMSpout\GMSpout.dll")) { 'NO DLL: build it first'; exit 1 }
# a stale Igor cache runs old GML: always start clean
Remove-Item -Recurse -Force "$Work\cache", "$Work\temp", "$Work\game.zip" -ErrorAction SilentlyContinue
$bin = "$Work\bin"
Remove-Item -Recurse -Force $bin -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $bin | Out-Null
Push-Location $Work
& $igor -j=8 "--project=$proj" "--rp=$rt" "--uf=$($uf.FullName)" "--cache=$Work\cache" "--temp=$Work\temp" "--of=$bin\game.win" "--tf=$Work\game.zip" -r=VM -- windows PackageZip *> "$out\igor.log"
Pop-Location
if (-not (Test-Path "$Work\game.zip")) {
    'COMPILE FAILED'
    Select-String -Path "$out\igor.log" -Pattern 'error|Error' | ForEach-Object { $_.Line } | Select-Object -Unique -First 40
    Get-Content "$out\igor.log" -Tail 25
    exit 1
}
Expand-Archive "$Work\game.zip" -DestinationPath $bin -Force
"build ok: $((Get-ChildItem $bin -Filter *.dll | ForEach-Object { $_.Name }) -join ' ')"
$save = Join-Path $env:LOCALAPPDATA 'GMSpout'
Get-ChildItem $save -Filter 'gmspout_autotest_*' -ErrorAction SilentlyContinue | Remove-Item -Force
$env:GMSPOUT_AUTOTEST = '1'
$refs = @()
if ($Ref) {
    $env:GMSPOUT_REF = '1'
    $exe = "$Root\tools\ref\out\spout_ref.exe"
    if (-not (Test-Path $exe)) { "NO $exe"; exit 1 }
    $refs += Start-Process $exe -ArgumentList "send `"VS Ref Sender`" 320 180 150 $RefAdapter" -RedirectStandardOutput "$out\ref_send.txt" -WindowStyle Hidden -PassThru
    $refs += Start-Process $exe -ArgumentList "recv `"VS Ref Target`" 150 $RefAdapter" -RedirectStandardOutput "$out\ref_recv.txt" -WindowStyle Hidden -PassThru
}
$p = Start-Process -FilePath $runner -ArgumentList "-game `"$bin\data.win`" -debugoutput `"$out\runner.log`"" -WorkingDirectory $bin -PassThru
if (-not $p.WaitForExit(240000)) { $p.Kill(); 'TIMEOUT' }
"exit code: $($p.ExitCode)"
Start-Sleep -Seconds 1
foreach ($r in $refs) { if (-not $r.HasExited) { $r.Kill() } }
Get-ChildItem $save -Filter 'gmspout_autotest_*' -ErrorAction SilentlyContinue | Copy-Item -Destination $out
if (Test-Path "$out\gmspout_autotest_log.txt") { Get-Content "$out\gmspout_autotest_log.txt" } else { 'NO gmspout_autotest_log.txt' }
if (Test-Path "$out\gmspout_autotest_crash.txt") { Get-Content "$out\gmspout_autotest_crash.txt" }
if ($Ref) { 'reference sender:'; Get-Content "$out\ref_send.txt"; 'reference receiver:'; Get-Content "$out\ref_recv.txt" }
Select-String -Path "$out\runner.log" -Pattern 'ERROR|exception|Exception|not found|failed to load' | ForEach-Object { $_.Line } | Select-Object -First 30
