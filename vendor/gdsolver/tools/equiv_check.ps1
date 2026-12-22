
[CmdletBinding()]
param(


    [string]$OldExe,
    [string]$NewExe = 'build\dp\RelWithDebInfo\leveldp.exe',
    [string]$OutDir = "$env:TEMP\gdsolver-equiv",

    [string]$Data = 'data',

    [string]$LevelData = $(python -c "import sys; sys.path.insert(0, 'py'); from gdtas.paths import LEVEL_DATA; print(LEVEL_DATA)"),
    [int[]]$ReplayLevels = @(1, 16, 18, 20, 22),
    [int[]]$ColdLevels = @(1..22),
    [int]$ColdHorizon = 3000
)
$ErrorActionPreference = 'Stop'
if (-not $OldExe) { throw 'Pass -OldExe: the frozen build to compare against.' }
foreach ($e in @($OldExe, $NewExe)) { if (-not (Test-Path $e)) { throw "not found: $e" } }
New-Item -ItemType Directory -Force $OutDir | Out-Null

function LevelArgs([int]$lv) {
    $a = @()
    $trig = "$LevelData\triggers_lv$lv.txt"
    $grp = "$LevelData\objgroups_lv$lv.txt"
    $obb = "$LevelData\obb_lv$lv.txt"
    if ((Test-Path $trig) -and (Test-Path $grp)) { $a += @('--triggers', $trig, '--objgroups', $grp) }
    if (Test-Path $obb) { $a += @('--obb', $obb) }
    return $a
}
function GroupsArgs([string]$plan) {


    $a = @()
    foreach ($suf in '.groups.txt', '.groups.deep.txt', '.groups.live.txt', '.groups.bank.txt') {
        $p = "$plan$suf"
        if ((Test-Path $p) -and ((Get-Item $p).Length -gt 0)) { $a += @('--groups', $p) }
    }
    return $a
}
function RunCase([string]$name, [string[]]$argsTemplate) {
    $res = @{}
    foreach ($side in 'old', 'new') {
        $exe = if ($side -eq 'old') { $OldExe } else { $NewExe }
        $out = "$OutDir\$name.$side"
        $args = $argsTemplate | ForEach-Object { $_ -replace '@OUT@', $out }
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $stdout = & $exe @args 2>&1 | Out-String
        $sw.Stop()
        Set-Content -Path "$out.stdout.txt" -Value $stdout -Encoding utf8
        $res[$side] = @{ out = $out; secs = [math]::Round($sw.Elapsed.TotalSeconds, 1) }
    }
    $verdict = @()
    $ok = $true
    foreach ($suf in '', '.trace.csv', '.bands.txt') {
        $o = $res.old.out + $suf; $n = $res.new.out + $suf
        if (-not (Test-Path $o) -and -not (Test-Path $n)) { continue }
        if (-not (Test-Path $o) -or -not (Test-Path $n)) { $verdict += "MISSING$suf"; $ok = $false; continue }
        if ((Get-FileHash $o -Algorithm MD5).Hash -eq (Get-FileHash $n -Algorithm MD5).Hash) {
            $verdict += "SAME$suf"
        } else { $verdict += "DIFF$suf"; $ok = $false }
    }



    $skip = '\bsec\b|\bms\b|elapsed|wall'
    $norm = {
        param($line, $base)
        ($line -replace [regex]::Escape($base), '<OUT>') -replace '(?i)[^\s]*leveldp[^\s]*\.exe', '<EXE>'
    }
    $so = Get-Content "$($res.old.out).stdout.txt" |
          Where-Object { $_ -notmatch $skip } |
          ForEach-Object { & $norm $_ $res.old.out }
    $sn = Get-Content "$($res.new.out).stdout.txt" |
          Where-Object { $_ -notmatch $skip } |
          ForEach-Object { & $norm $_ $res.new.out }
    $d = @(Compare-Object -ReferenceObject @($so) -DifferenceObject @($sn))
    if ($d.Count) { $ok = $false }
    $verdict += "stdout_diff=$($d.Count)"
    Write-Host ("{0,-14} old {1,6}s new {2,6}s  {3}" -f $name, $res.old.secs,
                $res.new.secs, ($verdict -join ' '))
    return $ok
}

$fail = 0
foreach ($lv in $ReplayLevels) {
    $plan = "$Data\solution_lv${lv}_dp.txt"
    if (-not (Test-Path $plan)) { "replay lv${lv}: no solution, skipped"; continue }
    $a = @("$LevelData\objrects_lv$lv.txt", '--replay', $plan, '--out', '@OUT@') +
         (LevelArgs $lv) + (GroupsArgs $plan)
    if (-not (RunCase "replay_lv$lv" $a)) { $fail++ }
}
foreach ($lv in $ColdLevels) {
    $obj = "$LevelData\objrects_lv$lv.txt"
    if (-not (Test-Path $obj)) { "cold lv${lv}: no level dump, skipped"; continue }
    $a = @($obj, '--out', '@OUT@', '--cap', '2000', '--shipyq', '0.25', '--shipvq', '1',
           '--threads', '8') + (LevelArgs $lv) +
         @('--needtrig-unseen', '--bands', '@OUT@.bands.txt', '--horizon', "$ColdHorizon")
    if (-not (RunCase "cold_lv$lv" $a)) { $fail++ }
}
if ($fail) { Write-Host "$fail case(s) differ" -ForegroundColor Red; exit 1 }
Write-Host 'identical' -ForegroundColor Green
