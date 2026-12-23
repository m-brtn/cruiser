param([string]$Build = "$PSScriptRoot/../../build/win-pc",
      [string]$Output = "$PSScriptRoot/../../build/Cruiser-Saltmarsh-Windows")
$ErrorActionPreference = 'Stop'
$outDir = (New-Item -ItemType Directory -Force -Path $Output).FullName
Copy-Item -LiteralPath "$Build/cruiser.exe" -Destination $outDir -Force
Copy-Item -LiteralPath "$Build/assets" -Destination $outDir -Recurse -Force
foreach ($mode in @('D3D12', 'D3D12 RT', 'Vulkan', 'Vulkan RT')) {
    $driver = if ($mode.StartsWith('D3D12')) { 'direct3d12' } else { 'vulkan' }
    $variable = if ($driver -eq 'direct3d12') { 'QUENCH_DXR' } else { 'QUENCH_VKRT' }
    $rt = $mode.EndsWith(' RT')
    $flags = if ($rt) { ' --ray-shadows' } else { '' }
    $lines = @('@echo off', 'setlocal', 'cd /d "%~dp0"')
    if ($rt) { $lines += "set $variable=1" }
    $lines += "start `"Cruiser: Saltmarsh`" `"%~dp0cruiser.exe`" --gpu-driver $driver --saltmarsh$flags"
    Set-Content -LiteralPath "$outDir/Cruiser Saltmarsh $mode.cmd" -Value $lines -Encoding ASCII
}
Write-Output $outDir
