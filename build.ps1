#requires -Version 7.0
[CmdletBinding()]
param(
    [string]$Zig = 'zig',
    [string]$Out = (Join-Path $PSScriptRoot 'build\DT清单.exe')
)

$ErrorActionPreference = 'Stop'
$compiler = (Get-Command $Zig -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$outputFile = [IO.Path]::GetFullPath($Out, (Get-Location).Path)
$resources = Join-Path $PSScriptRoot 'build\app.res'
$null = New-Item -ItemType Directory -Force -Path (Split-Path $outputFile -Parent), (Split-Path $resources -Parent)

Push-Location -LiteralPath (Join-Path $PSScriptRoot 'src')
try {
    & $compiler rc /fo $resources app.rc
    if ($LASTEXITCODE) { throw "Resource compilation failed ($LASTEXITCODE)." }
    $options = @(
        'cc', 'dt.cpp', $resources, '-std=c++17', '-target', 'x86_64-windows-gnu',
        '-Os', '-municode', '-Wl,--subsystem,windows', '-fno-exceptions', '-fno-rtti',
        '-nostdlib++', '-s', '-Wall', '-Wextra', '-Wno-unused-parameter', '-o', $outputFile,
        '-lgdiplus', '-lgdi32', '-luser32', '-lshell32', '-lcomctl32',
        '-limm32', '-ldwmapi', '-ladvapi32', '-lcomdlg32', '-lole32'
    )
    & $compiler @options
    if ($LASTEXITCODE) { throw "Compilation failed ($LASTEXITCODE)." }
    Get-Item -LiteralPath $outputFile | Select-Object FullName, Length
} finally {
    Pop-Location
}
