[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$SdRoot,
    [string]$OutDir = (Join-Path (Get-Location) ("PCStats-Pi-CSV-" + (Get-Date -Format "yyyyMMdd-HHmmss"))),
    [string]$Machine
)
$ErrorActionPreference = 'Stop'
$exportArgs = @((Join-Path $PSScriptRoot 'tools\export_pi_csv.py'), '--sd-root', $SdRoot, '--out-dir', $OutDir)
if ($Machine) { $exportArgs += @('--machine', $Machine) }
& py -3 @exportArgs
if ($LASTEXITCODE -ne 0) { throw "CSV export returned $LASTEXITCODE. Review output; validated rows may have been exported, and SD data was not changed." }
