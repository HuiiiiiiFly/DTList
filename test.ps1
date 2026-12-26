#requires -Version 7.0
[CmdletBinding()]
param(
    [string]$Python = 'python',
    [string]$Exe = (Join-Path $PSScriptRoot 'build\DT清单.exe')
)
$ErrorActionPreference = 'Stop'
$program = (Resolve-Path -LiteralPath $Exe).Path
$runner = (Get-Command $Python -CommandType Application | Select-Object -First 1).Source
$folder = Join-Path $PSScriptRoot 'test'
$null = New-Item -ItemType Directory -Force -Path $folder
if ((Get-Item -LiteralPath $folder).Attributes -band [IO.FileAttributes]::ReparsePoint) {
    throw 'The test output directory must not be a link.'
}
$copy = Join-Path $folder 'DT清单.exe'
if ($program -ne $copy) { Copy-Item -LiteralPath $program -Destination $copy }
Push-Location -LiteralPath $PSScriptRoot
try {
    foreach ($suite in @('regress','minimal','export','recovery','durability','stress')) {
        Write-Host "Testing $suite..."
        & $runner -X utf8 qa\isolate.py "qa\$suite.py"
        if ($LASTEXITCODE) { throw "$suite failed ($LASTEXITCODE)." }
    }
} finally {
    Pop-Location
}
