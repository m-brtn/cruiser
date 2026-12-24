# Builds the game on a Windows machine with an NVIDIA GPU, from an ordinary prompt:
#   powershell -ExecutionPolicy Bypass -File tools\windows\rtx.ps1 build
# Both repositories follow the branch named by -Branch. A checkout with local changes is left alone.
param([ValidateSet('state', 'build', 'engine')][string]$Task = 'state',
      [string]$Branch = 'windows-rtx',
      [string]$Engine = 'C:\src\Quench',
      [string]$Out = 'C:\src\rtx')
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
        $lines = Select-String -LiteralPath $log -Pattern 'error|FAILED|fatal|Failed' | Select-Object -First 14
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
    Step "$name-fetch" $folder "git fetch origin +refs/heads/${Branch}:refs/remotes/origin/${Branch} && git checkout -B $Branch refs/remotes/origin/$Branch"
}

Show-State $game
Show-State $Engine
if ($Task -eq 'state') {
    $cache = "$game\build\win-pc\CMakeCache.txt"
    if (Test-Path $cache) { Select-String $cache -Pattern 'SOURCE_DIR_QUENCH|CMAKE_BUILD_TYPE:|CXX_COMPILER:|CMAKE_GENERATOR:' | ForEach-Object { Write-Host $_.Line } }
    Get-ChildItem C:\src | ForEach-Object { Write-Host $_.FullName }
    exit 0
}

Use-VisualStudio
if (-not (Test-Path "$Engine\.git")) { Step 'engine-clone' 'C:\src' "git clone https://github.com/m-brtn/Quench.git `"$Engine`"" }
Update-Checkout $Engine 'engine'
Update-Checkout $game 'game'
if ($Task -eq 'engine') {
    Step 'engine-configure' $Engine 'cmake --preset windows-release'
    Step 'engine-build' $Engine 'cmake --build --preset windows-release'
    exit 0
}
Step 'game-lfs' $game 'git lfs pull'
Step 'game-configure' $game "cmake --preset release -B build/win-pc -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded `"-DFETCHCONTENT_SOURCE_DIR_QUENCH=$Engine`""
Step 'game-build' $game 'cmake --build build/win-pc --target cruiser'
Get-Item "$game\build\win-pc\cruiser.exe" | ForEach-Object { Write-Host $_.FullName $_.Length $_.LastWriteTime }
