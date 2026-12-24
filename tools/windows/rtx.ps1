# Builds the game on a Windows machine with an NVIDIA GPU, from an ordinary prompt:
#   powershell -ExecutionPolicy Bypass -File tools\windows\rtx.ps1 build
# and measures the ray traced effects offscreen on both drivers: rtx.ps1 rays. all: the build, then the runs of
# scenarios\bench\rtx_full.txt and orbit.txt, and their captures. rays without -Scenario compares every effect (rtx.txt, longer).
# engine: builds the engine by itself and runs its tests, on both drivers where they need a GPU.
# look: opens the captures of the last runs side by side in the browser.
# play: the build, then copies the game to -Games and puts a shortcut to it on the desktop.
# Both repositories follow the branch named by -Branch. A checkout with local changes or unpushed commits is left alone.
param([ValidateSet('state', 'build', 'engine', 'rays', 'all', 'look', 'play')][string]$Task = 'state',
      [string]$Branch = 'main',
      [string]$Engine = 'C:\src\Quench',
      [string]$Out = 'C:\src\rtx',
      [string]$Games = 'C:\src\Cruiser-Saltbay',
      [string]$Size = '1920x1080',
      [string]$Scenario = 'rtx',
      [string]$Exe = 'cruiser.exe') # 'before.exe': the program kept for a comparison
$ErrorActionPreference = 'Stop'
$game = (Resolve-Path "$PSScriptRoot\..\..").Path
New-Item -ItemType Directory -Force -Path $Out | Out-Null

# One command with its output in a log of its own. Stops with the first errors when it fails.
function Step([string]$name, [string]$folder, [string]$command) {
    $log = "$Out\$name.log"
    $file = "$Out\$name.cmd"
    Set-Content -LiteralPath $file -Encoding ASCII -Value @('@echo off', "cd /d `"$folder`"", $command, 'exit /b %errorlevel%')
    $clock = [Diagnostics.Stopwatch]::StartNew()
    Write-Host ("{0:HH:mm:ss} {1} ..." -f (Get-Date), $name)
    cmd /c "`"$file`" > `"$log`" 2>&1"
    $code = $LASTEXITCODE
    Write-Host ("{0:HH:mm:ss} {1}: exit code {2}, {3:n0} s" -f (Get-Date), $name, $code, $clock.Elapsed.TotalSeconds)
    if ($code -ne 0) {
        $lines = Select-String -LiteralPath $log -Pattern ': (fatal )?error |: warning C|FAILED:|CMake Error|^fatal' | Select-Object -First 24
        if (-not $lines) { $lines = Get-Content -LiteralPath $log -Tail 14 }
        $lines | ForEach-Object { $t = if ($_.Line) { $_.Line } else { "$_" }; Write-Host $t.Substring(0, [Math]::Min(210, $t.Length)) }
        exit $code
    }
}

function Use-VisualStudio {
    if (Get-Command cl -ErrorAction SilentlyContinue) { return }
    $where = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $where -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw 'No Visual Studio with the C++ tools here.' }
    cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" > nul && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { Set-Item -LiteralPath "env:$($matches[1])" -Value $matches[2] }
    }
    Write-Host "Visual Studio: $vs"
}

function Show-State([string]$folder) {
    if (-not (Test-Path "$folder\.git")) { Write-Host "$folder is not there"; return }
    Write-Host ("{0}: {1}" -f $folder, (git -C $folder log -1 --format='%h %ad %s' --date=short))
    git -C $folder status --short --branch | Select-Object -First 6 | Write-Host
}

function Update-Checkout([string]$folder, [string]$name) {
    if (git -C $folder status --porcelain) { throw "$folder has local changes, not touched." }
    Step "$name-fetch" $folder "git fetch origin +refs/heads/${Branch}:refs/remotes/origin/${Branch}"
    if ((git -C $folder branch --list $Branch) -and (git -C $folder rev-list --max-count=1 "refs/remotes/origin/$Branch..refs/heads/$Branch")) {
        throw "$folder has commits on $Branch that were not pushed, not touched."
    }
    Step "$name-checkout" $folder "git checkout -B $Branch refs/remotes/origin/$Branch"
}

Show-State $game
Show-State $Engine
if ($Task -eq 'state') {
    $cache = "$game\build\win-pc\CMakeCache.txt"
    if (Test-Path $cache) { Select-String $cache -Pattern 'SOURCE_DIR_QUENCH|CMAKE_BUILD_TYPE:|CXX_COMPILER:|CMAKE_GENERATOR:' | ForEach-Object { Write-Host $_.Line } }
    Get-ChildItem C:\src | ForEach-Object { Write-Host $_.FullName }
    exit 0
}

# The end of the log of a run that failed, and the module Windows names for a crash.
function Show-Crash($log, [datetime]$since) {
    $log | Select-Object -Last 3 | ForEach-Object { Write-Host '   >' $_.Substring(0, [Math]::Min(150, $_.Length)) }
    Start-Sleep -Seconds 2 # the report is written after the program has gone
    Get-WinEvent -FilterHashtable @{ LogName = 'Application'; ProviderName = 'Application Error'; StartTime = $since } -MaxEvents 1 -ErrorAction SilentlyContinue |
        ForEach-Object { $_.Message -split "`n" | Where-Object { $_ -match 'module name|Exception code|offset' } | ForEach-Object { Write-Host '   >' $_.Trim() } }
}

# The scenario on both drivers, then the median frame time of every region side by side.
function Invoke-Scenario([string]$Scenario) {
    $table = [ordered]@{}
    $passes = @{} # GPU ms of every timed range of the views with all the light, where the driver has timestamps
    $failed = 0
    foreach ($driver in 'direct3d12', 'vulkan') {
        $dir = "$Out\$Scenario-$([IO.Path]::GetFileNameWithoutExtension($Exe))-$driver"
        New-Item -ItemType Directory -Force -Path $dir | Out-Null
        $env:QUENCH_DXR = $env:QUENCH_VKRT = '1'
        $clock = [Diagnostics.Stopwatch]::StartNew()
        $began = Get-Date
        Set-Location $game
        cmd /c "build\win-pc\$Exe --isles --offscreen --no-settings --audio-device null --gpu-driver $driver --frame-size $Size --user-dir $dir --script scenarios\bench\$Scenario.txt > $dir\log.txt 2>&1"
        $code = $LASTEXITCODE
        Write-Host ("{0}: exit code {1}, {2:n0} s, log {3}\log.txt" -f $driver, $code, $clock.Elapsed.TotalSeconds, $dir)
        $log = Get-Content -LiteralPath "$dir\log.txt"
        $log | Select-String -Pattern 'gpu: |FAIL|ray quer|passed|fatal|lost|removed' | Select-Object -First 9 | ForEach-Object { Write-Host '  ' $_.Line.Substring(0, [Math]::Min(150, $_.Line.Length)) }
        if ($code -ne 0) { $failed++; Show-Crash $log $began }
        foreach ($line in $log) {
            if ($line -match 'perf: (\w+): (\d+) frames; frame ms avg ([\d.]+) p10 [\d.]+ p50 ([\d.]+) p95 ([\d.]+).*?cpu ms avg [\d.]+ p50 ([\d.]+)') {
                if (-not $table.Contains($matches[1])) { $table[$matches[1]] = [ordered]@{ region = $matches[1] } }
                $row = $table[$matches[1]]
                $row["$driver p50"] = $matches[4]; $row["$driver p95"] = $matches[5]; $row["$driver cpu"] = $matches[6]
                if ($line -match 'gpu ms avg [\d.]+ min [\d.]+ p10 [\d.]+ p50 ([\d.]+)') { $row["$driver gpu"] = $matches[1] }
            }
            if ($line -match 'perf: (\w+)_full: GPU busy ms p50 per timed range: (.*?); top-level') {
                $view = $matches[1]
                foreach ($item in $matches[2] -split ', ') {
                    $name, $ms = $item -split ' '
                    if (-not $passes[$name]) { $passes[$name] = @{ pass = $name; most = 0.0 } }
                    $passes[$name][$view] = $ms
                    $passes[$name].most = [Math]::Max($passes[$name].most, [double]$ms)
                }
            }
        }
    }
    $table.Values | ForEach-Object { [pscustomobject]$_ } | Format-Table -AutoSize | Out-String -Width 160 | Tee-Object -FilePath "$Out\$Scenario-$([IO.Path]::GetFileNameWithoutExtension($Exe)).txt"
    $views = $passes.Values | ForEach-Object { $_.Keys } | Where-Object { $_ -notin 'pass', 'most' } | Sort-Object -Unique
    $passes.Values | Where-Object { $_.most -ge 0.15 } | Sort-Object { -$_.most } | ForEach-Object {
        $row = [ordered]@{ pass = $_.pass }
        foreach ($view in $views) { $row[$view] = $_[$view] }
        [pscustomobject]$row
    } | Format-Table -AutoSize | Out-String -Width 160 | Tee-Object -FilePath "$Out\$Scenario-$([IO.Path]::GetFileNameWithoutExtension($Exe))-passes.txt"
    if ($failed) { Write-Host "$failed of the runs failed" }
}
if ($Task -eq 'rays') { Invoke-Scenario $Scenario; exit 0 }

# Several runs at once, of which only the end counts: twice on Direct3D 12 and once on Vulkan.
function Test-Crashes([string]$Scenario) {
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $began = Get-Date
    $env:QUENCH_DXR = $env:QUENCH_VKRT = '1'
    $runs = foreach ($run in 'direct3d12', 'direct3d12-2', 'vulkan') {
        $dir = "$Out\$Scenario-$([IO.Path]::GetFileNameWithoutExtension($Exe))-$run"
        New-Item -ItemType Directory -Force -Path $dir | Out-Null
        $options = "--isles --offscreen --no-settings --audio-device null --gpu-driver $($run -replace '-2') --frame-size $Size --user-dir $dir --script scenarios\bench\$Scenario.txt"
        $process = Start-Process -FilePath "$game\build\win-pc\$Exe" -ArgumentList $options -WorkingDirectory $game -PassThru -NoNewWindow -RedirectStandardOutput "$dir\out.txt" -RedirectStandardError "$dir\log.txt"
        $null = $process.Handle # or the exit code is lost
        [pscustomobject]@{ name = $run; dir = $dir; process = $process }
    }
    foreach ($run in $runs) {
        $run.process.WaitForExit()
        $log = Get-Content -LiteralPath "$($run.dir)\log.txt"
        $end = $log | Select-String -Pattern 'passed' | Select-Object -Last 1
        Write-Host ("{0} {1}: exit code {2} after {3:n0} s  {4}" -f $Scenario, $run.name, $run.process.ExitCode, $clock.Elapsed.TotalSeconds, $end.Line)
        if ($run.process.ExitCode -ne 0) { Show-Crash $log $began }
    }
}

# The engine's own tests on this machine: the headless ones, and those of the GPU layer and the renderer on both
# drivers. None of them measures time, so they run at once.
function Test-Engine {
    $env:QUENCH_DXR = $env:QUENCH_VKRT = '1'
    $images = "$Out\images" # what a failed comparison saw, a folder for each run
    if (Test-Path $images) { Remove-Item -Recurse -LiteralPath $images }
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $tests = "$Engine\build\windows-release\tests"
    $runs = @([pscustomobject]@{ name = 'headless'; driver = 'direct3d12'; exe = 'ctest.exe'; options = '--preset windows-release -j4 --timeout 300 -L "^(core|physics|assets|audio|animation|navigation|weather|particles|water|ecs|net|assistant)$"' })
    foreach ($driver in 'direct3d12', 'vulkan') {
        foreach ($set in 'gpu_device', 'render') { $runs += [pscustomobject]@{ name = "$set-$driver"; driver = $driver; exe = "$tests\quench_${set}_tests.exe"; options = '' } }
    }
    $runs = foreach ($run in $runs) {
        $env:SDL_GPU_DRIVER = $env:QUENCH_TEST_GPU_DRIVER = $run.driver
        $env:QUENCH_TEST_IMAGES = "$images\$($run.name)"
        New-Item -ItemType Directory -Force -Path $env:QUENCH_TEST_IMAGES | Out-Null
        $more = if ($run.options) { @{ ArgumentList = $run.options } } else { @{} }
        $process = Start-Process -FilePath $run.exe @more -WorkingDirectory $Engine -PassThru -NoNewWindow -RedirectStandardOutput "$Out\test-$($run.name).txt" -RedirectStandardError "$Out\test-$($run.name)-errors.txt"
        $null = $process.Handle
        [pscustomobject]@{ name = $run.name; process = $process }
    }
    Remove-Item Env:SDL_GPU_DRIVER, Env:QUENCH_TEST_GPU_DRIVER
    foreach ($run in $runs) {
        $run.process.WaitForExit()
        $lines = Get-Content -LiteralPath "$Out\test-$($run.name).txt", "$Out\test-$($run.name)-errors.txt"
        Write-Host ("{0}: exit code {1} after {2:n0} s" -f $run.name, $run.process.ExitCode, $clock.Elapsed.TotalSeconds)
        $lines | Select-String -Pattern 'tests passed|cases: |^\s*FAIL|\*\*\*' | Select-Object -Last 12 | ForEach-Object { Write-Host '  ' $_.Line.Substring(0, [Math]::Min(170, $_.Line.Length)) }
    }
    Get-ChildItem $images -Recurse -Filter *.bmp | ForEach-Object { Start-Process msedge -ArgumentList "file:///$($_.FullName -replace '\\', '/')" }
}

# The captures of the last runs side by side in the browser.
function Show-Captures {
    $folders = Get-ChildItem $Out -Directory -Filter "*-$([IO.Path]::GetFileNameWithoutExtension($Exe))-*"
    $rows = $folders | ForEach-Object { Get-ChildItem $_.FullName -Filter *.png } | Group-Object Name | ForEach-Object {
        '<div>' + (-join ($_.Group | ForEach-Object { "<figure><img src='file:///$($_.FullName -replace '\\', '/')'><figcaption>$($_.Directory.Name) $($_.Name)</figcaption></figure>" })) + '</div>'
    }
    Set-Content -LiteralPath "$Out\look.html" -Encoding UTF8 -Value ("<style>body{margin:0;background:#111;color:#ccc;font:12px sans-serif}div{display:flex}figure{flex:1;margin:2px}img{width:100%}</style>" + (-join $rows))
    Start-Process msedge -ArgumentList '--new-window', "file:///$($Out -replace '\\', '/')/look.html"
}

if ($Task -eq 'look') { Show-Captures; exit 0 }
Use-VisualStudio
if (-not (Test-Path "$Engine\.git")) { Step 'engine-clone' 'C:\src' "git clone https://github.com/m-brtn/Quench.git `"$Engine`"" }
Update-Checkout $Engine 'engine'
Update-Checkout $game 'game'
if ($Task -eq 'engine') {
    Step 'engine-configure' $Engine 'cmake --preset windows-release'
    Step 'engine-build' $Engine 'cmake --build --preset windows-release -- -k 0'
    Test-Engine
    exit 0
}
Step 'game-lfs' $game 'git lfs pull'
Step 'game-configure' $game "cmake --preset release -B build/win-pc -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded `"-DFETCHCONTENT_SOURCE_DIR_QUENCH=$Engine`""
# The first program stays beside the later ones, for a comparison in one session (-Exe before.exe). Delete it to
# start from the program that is there now.
if ((Test-Path "$game\build\win-pc\cruiser.exe") -and -not (Test-Path "$game\build\win-pc\before.exe")) {
    Copy-Item -LiteralPath "$game\build\win-pc\cruiser.exe" -Destination "$game\build\win-pc\before.exe" -Force
}
Step 'game-build' $game 'cmake --build build/win-pc --target cruiser'
Get-Item "$game\build\win-pc\cruiser.exe" | ForEach-Object { Write-Host $_.FullName $_.Length $_.LastWriteTime }
if ($Task -eq 'all') { Invoke-Scenario 'rtx_full'; Test-Crashes 'orbit'; Show-Captures }
if ($Task -eq 'play') {
    & "$PSScriptRoot\package-release.ps1" -Output $Games | Out-Null
    $link = (New-Object -ComObject WScript.Shell).CreateShortcut("$([Environment]::GetFolderPath('Desktop'))\Cruiser Saltbay.lnk")
    $link.TargetPath = "$Games\cruiser.exe"
    $link.WorkingDirectory = $Games
    $link.Save()
    Get-ChildItem $Games | ForEach-Object { Write-Host $_.FullName }
}
