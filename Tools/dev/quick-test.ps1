# Builds one test target and runs only the cases of the feature being worked on.
# The full suite (ctest) takes many minutes; it is for closing a phase.
#
#   Tools/dev/quick-test.ps1 RealityRendererGpuTests '*RayTracing*'
#   Tools/dev/quick-test.ps1 RealityEditorTests
param(
    [Parameter(Mandatory = $true)][string]$Target,
    [string]$SourceFilter = '*',
    [string]$Preset = 'windows-debug',
    [string]$Configuration = 'Debug'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
Push-Location $root
try {
    cmake --build --preset $Preset --target $Target -- '-m' '-v:q' '-nologo'
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $exe = Get-ChildItem "build/$Preset/Tests" -Recurse -Filter "$Target.exe" |
        Where-Object { $_.Directory.Name -eq $Configuration } | Select-Object -First 1
    if (-not $exe) { throw "No $Target.exe in build/$Preset/Tests" }
    & $exe.FullName "-sf=$SourceFilter"
    exit $LASTEXITCODE
}
finally {
    Pop-Location
}
