param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Release',
    [int]$Jobs = 4
)

$ErrorActionPreference = 'Stop'
$pszRoot = Split-Path $PSScriptRoot -Parent
$szPreset = 'windows-sdl-' + $Configuration.ToLowerInvariant()
$pszBuild = Join-Path $pszRoot "dist\$szPreset"
$pszInstall = Join-Path $pszRoot "dist\$szPreset-portable"
if (!$env:VCToolsInstallDir -or !$env:VCPKG_ROOT) {
    throw 'Open a Visual Studio x64 Developer PowerShell and configure vcpkg as described in docs/WINDOWS-SDL3.md.'
}

Push-Location $pszRoot
try {
    & cmake --preset $szPreset
    if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed.' }
    & cmake --build --preset $szPreset --parallel $Jobs
    if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
    & cmake --install $pszBuild --prefix $pszInstall --component StarsRuntime
    if ($LASTEXITCODE -ne 0) { throw 'Runtime packaging failed.' }
} finally { Pop-Location }

Write-Host "Built native Windows SDL client: $pszInstall\bin\stars-sdl.exe"
