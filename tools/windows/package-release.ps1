# Puts the built game with its assets and launchers into one folder. The game itself picks Direct3D 12 and traces
# rays on a discrete graphics card that can.
param([string]$Build = "$PSScriptRoot/../../build/win-pc",
      [string]$Output = "$PSScriptRoot/../../build/Cruiser-Saltbay-Windows")
$ErrorActionPreference = 'Stop'
$outDir = (New-Item -ItemType Directory -Force -Path $Output).FullName
Copy-Item -LiteralPath "$Build/cruiser.exe" -Destination $outDir -Force
Copy-Item -LiteralPath "$Build/assets" -Destination $outDir -Recurse -Force
$launchers = [ordered]@{
    'Cruiser Saltbay' = @('', '')
    'Cruiser Saltbay (Vulkan)' = @('', ' --gpu-driver vulkan')
    'Cruiser Saltbay (without ray tracing)' = @('set QUENCH_DXR=0', '')
}
foreach ($name in $launchers.Keys) {
    $first, $flags = $launchers[$name]
    $lines = @('@echo off', 'setlocal', 'cd /d "%~dp0"', $first, "start `"Cruiser: Saltbay`" `"%~dp0cruiser.exe`"$flags") | Where-Object { $_ }
    Set-Content -LiteralPath "$outDir/$name.cmd" -Value $lines -Encoding ASCII
}
Write-Output $outDir
