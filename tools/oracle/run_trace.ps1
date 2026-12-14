# Runs tools/oracle/trace.lua in BizHawk once and waits for it to exit. The only way to run the oracle on the game.
# Usage: powershell -File tools/oracle/run_trace.ps1 -Name <run name> [-Frames 3600] [-InputFile local/oracle/x.inp]
#          [-Dumps "300,600"] [-ShotEvery 300] [-Scene "060a001c:4,060aa807:1"] [-Watch "..."] [-Disc local/x.chd]
# Output: local/oracle/<run name>/ (derived from the game; local/ is gitignored).
# -Scene: the game's own state words (trace.lua SPE_TRACE_SCENE), once the main loop is mapped.
# -Disc: default the first .chd in local/.
param(
    [Parameter(Mandatory = $true)][string]$Name,
    [int]$Frames = 3600,
    [string]$InputFile = "",  # not $Input: that name is PowerShell's automatic pipeline variable
    [string]$Dumps = "",
    [int]$ShotEvery = 0,
    [int]$ShotFrom = 0,    # shots only from this frame (a variant's shared prefix is already shot)
    [int]$ShotTo = 0,      # ... up to this one (0: to the end)
    [string]$SaveState = "",  # "21250,..." : state_<frame>.State in the out folder at these frames
    [string]$LoadState = "",  # a .State from -SaveState: the run starts there (its frame count, its save RAM)
    [string]$Inject = "",  # "<first>-<last>:<file>[;...]": probe files (tools/oracle/vdp1probe.py) written each frame
    [string]$Scene = "",
    [string]$Watch = "",   # "060a8c61:1,060aa994:2": watch.tsv logs each change of these work RAM-H values
    [string]$Disc = "",
    [string]$Autopilot = "",  # Daytona: trace.lua SPE_TRACE_AUTOPILOT ("sign=1,look=3,..."); writes autopilot.inp
    [int]$Live = -1,  # trace.lua SPE_TRACE_LIVE: from this frame a person plays (normal speed); writes live.inp
    [string]$SaveRam = "",  # another pinned save image instead of local/oracle/saveram/baseline.bin
    [string]$Exec = "",  # trace.lua SPE_TRACE_EXEC "addr,addr[@first-last]": exec.tsv logs the registers there
    [switch]$Pad3D  # port 1 is the 3D (analog) pad: BizHawk runs on a copy of its config (local/oracle/config_3dpad.ini)
)
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$out = "local/oracle/$Name"
New-Item -ItemType Directory -Force (Join-Path $repo $out) | Out-Null
Remove-Item (Join-Path $repo "$out/result.txt") -ErrorAction SilentlyContinue
$env:SPE_TRACE_OUT = $out
$env:SPE_TRACE_FRAMES = "$Frames"
$env:SPE_TRACE_INPUT = $InputFile
$env:SPE_TRACE_DUMPS = $Dumps
$env:SPE_TRACE_SHOT_EVERY = "$ShotEvery"
$env:SPE_TRACE_SHOT_FROM = "$ShotFrom"
$env:SPE_TRACE_SHOT_TO = "$ShotTo"
$env:SPE_TRACE_STATE_SAVE = $SaveState
$env:SPE_TRACE_STATE_LOAD = $LoadState
$env:SPE_TRACE_INJECT = $Inject
$env:SPE_TRACE_SCENE = $Scene
$env:SPE_TRACE_WATCH = $Watch
$env:SPE_TRACE_EXEC = $Exec
$env:SPE_TRACE_AUTOPILOT = $Autopilot
$env:SPE_TRACE_LIVE = if ($Live -ge 0) { "$Live" } else { "" }
if ($Disc -eq "") {
    $found = Get-ChildItem (Join-Path $repo "local") -Filter *.chd -File -ErrorAction SilentlyContinue | Sort-Object Name | Select-Object -First 1
    if (-not $found) { throw "no .chd in local/ (pass -Disc)" }
    $Disc = $found.FullName
} else {
    $Disc = (Resolve-Path $Disc).Path
}
# The game's save RAM is pinned: every run starts from local/oracle/saveram/baseline.bin (internal backup +
# cartridge as BizHawk stores them), the same image the port's backup library loads. Each game makes its own baseline
# once (docs/NEW_PORT.md, day 1) and never changes it afterwards.
$bizhawk = Join-Path $repo "local\tools\BizHawk-2.11.1"
$saveDir = Join-Path $bizhawk "Saturn\SaveRAM"
$baseline = Join-Path $repo "local\oracle\saveram\baseline.bin"
# A second pinned image (local/oracle/saveram/<name>.bin, made once and never changed, like the baseline) reaches the
# branches an empty save cannot (the horse cars' wins, a full backup memory).
if ($SaveRam -ne "") { $baseline = (Resolve-Path $SaveRam).Path }
if (-not (Test-Path $baseline)) { throw "missing $baseline (the pinned save RAM; docs/NEW_PORT.md)" }
$exe = Join-Path $bizhawk "EmuHawk.exe"
$lua = Join-Path $repo "tools\oracle\trace.lua"
# One oracle run at a time on this machine: BizHawk's save RAM file and config are shared, so a second EmuHawk
# could start from the first one's written-back saves. Waits for any other run_trace.ps1 (from any worktree or repo).
$lock = New-Object System.Threading.Mutex($false, "Global\SaturnPortOracleRun")
$t0 = Get-Date
try {
    try { [void]$lock.WaitOne() } catch [System.Threading.AbandonedMutexException] { }
    if (Get-Process EmuHawk -ErrorAction SilentlyContinue) { throw "an EmuHawk is already running outside run_trace.ps1" }
    New-Item -ItemType Directory -Force $saveDir | Out-Null
    # BizHawk names the save file after the image.
    $saveName = [System.IO.Path]::GetFileNameWithoutExtension($Disc) + ".SaveRAM"
    Copy-Item $baseline (Join-Path $saveDir $saveName) -Force
    $bizArgs = @("`"$Disc`"", "--lua=`"$lua`"")
    if ($Pad3D) {
        # The Saturn core's port devices are sync settings; the copy is made once from BizHawk's own config (so the
        # owner's pad bindings come along) and kept, so bindings set for the 3D pad in that window stay.
        $cfg3d = Join-Path $repo "local\oracle\config_3dpad.ini"
        if (-not (Test-Path $cfg3d)) {
            $c = Get-Content (Join-Path $bizhawk "config.ini") -Raw | ConvertFrom-Json
            $c.CoreSyncSettings."BizHawk.Emulation.Cores.Consoles.Sega.Saturn.Saturnus".PortDevices =
                [pscustomobject]@{ "0" = "3dpad" }
            $c | ConvertTo-Json -Depth 100 | Set-Content -Encoding utf8 $cfg3d
        }
        $bizArgs += "--config=`"$cfg3d`""
    }
    $p = Start-Process -FilePath $exe -ArgumentList $bizArgs -PassThru
    $p.WaitForExit()
    # The save RAM as the run left it (BizHawk writes it back on exit): saveram.bin, compared with the port's backup
    # library after the same script.
    $written = Join-Path $saveDir $saveName
    if (Test-Path $written) { Copy-Item $written (Join-Path $repo "$out/saveram.bin") -Force }
} finally {
    $lock.ReleaseMutex()
    $lock.Dispose()
}
$result = Get-Content (Join-Path $repo "$out/result.txt") -ErrorAction SilentlyContinue
"{0}: {1} in {2:n0} s" -f $Name, ($result -join " "), ((Get-Date) - $t0).TotalSeconds
