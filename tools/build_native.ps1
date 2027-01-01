param(
    [string]$NdkRoot = $env:ANDROID_NDK_HOME,
    [string]$OutDir = (Join-Path $PSScriptRoot '..\build\libs')
)

$ErrorActionPreference = 'Stop'
if ([string]::IsNullOrWhiteSpace($NdkRoot)) {
    throw 'Set ANDROID_NDK_HOME or pass -NdkRoot to the Android NDK directory.'
}
if (-not (Test-Path -LiteralPath $NdkRoot)) {
    throw "NDK directory not found: $NdkRoot"
}

$clang = Get-ChildItem -Path (Join-Path $NdkRoot 'toolchains\llvm\prebuilt') -Recurse -File -Filter 'aarch64-linux-android26-clang.cmd' |
    Select-Object -First 1
if (-not $clang) {
    throw 'aarch64-linux-android26-clang.cmd was not found in this NDK.'
}

$toolchainBin = Split-Path -Parent $clang.FullName
$sysRootInclude = Join-Path $toolchainBin '..\sysroot\usr\include'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

& $clang.FullName -shared -fPIC -O2 -Wall -Wextra -I $sysRootInclude `
    -o (Join-Path $OutDir 'libMobileUtility.so') `
    (Join-Path $PSScriptRoot '..\native\mobileutility\mobileutility.c')
if ($LASTEXITCODE -ne 0) { throw 'libMobileUtility.so build failed.' }

& $clang.FullName -shared -fPIC -O2 -Wall -Wextra -I $sysRootInclude `
    -o (Join-Path $OutDir 'libstreamconfig.so') `
    (Join-Path $PSScriptRoot '..\native\streamconfig\streamconfig.c')
if ($LASTEXITCODE -ne 0) { throw 'libstreamconfig.so build failed.' }

Write-Output "Built libraries in: $((Resolve-Path $OutDir).Path)"
