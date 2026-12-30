[CmdletBinding()]
param(
    [string]$MsysRoot = 'C:\msys64',
    [string]$ArmToolchainBin = '',
    [ValidateRange(1,64)][int]$Jobs = 4,
    [ValidateSet('1080p','720p','Auto','480x272','480x320','800x480','1024x600','1024x768','1280x800','DSI')][string]$VideoMode = '1080p',
    [switch]$InstallDependencies,
    [switch]$Check,
    [switch]$Clean
)
$ErrorActionPreference = 'Stop'
$bash = Join-Path $MsysRoot 'usr\bin\bash.exe'
if (-not (Test-Path -LiteralPath $bash -PathType Leaf)) {
    throw "MSYS2 not found at $MsysRoot. Install MSYS2 from https://www.msys2.org/ or pass -MsysRoot."
}
# Prefer an already-installed ARM GNU toolchain on Windows PATH.
if (-not $ArmToolchainBin) {
    $compiler = Get-Command arm-none-eabi-g++.exe -ErrorAction SilentlyContinue
    if ($compiler) { $ArmToolchainBin = Split-Path -Parent $compiler.Source }
}
if ($ArmToolchainBin) {
    $ArmToolchainBin = (Resolve-Path -LiteralPath $ArmToolchainBin).Path
    if (-not (Test-Path -LiteralPath (Join-Path $ArmToolchainBin 'arm-none-eabi-g++.exe') -PathType Leaf)) {
        throw "arm-none-eabi-g++.exe not found in $ArmToolchainBin"
    }
}
$driver = (Join-Path $PSScriptRoot 'tools\build_pi_windows.sh').Replace('\','/')
$driverArgs = @('--jobs', "$Jobs", '--video-mode', $VideoMode)
if ($ArmToolchainBin) { $driverArgs += @('--arm-bin', $ArmToolchainBin.Replace('\','/')) }
if ($InstallDependencies) { $driverArgs += '--install-dependencies' }
if ($Check) { $driverArgs += '--check' }
if ($Clean) { $driverArgs += '--clean' }

# Do not inherit Git for Windows' Bash, GNU utilities or another MSYS runtime.
# Use the selected MSYS2 installation and its UCRT64 environment explicitly.
$oldMsystem = $env:MSYSTEM
$oldPathType = $env:MSYS2_PATH_TYPE
try {
    $env:MSYSTEM = 'UCRT64'
    $env:MSYS2_PATH_TYPE = 'strict'
    & $bash --noprofile --norc $driver @driverArgs
    if ($LASTEXITCODE -ne 0) {
        throw "Pi build stopped (exit $LASTEXITCODE). Do not copy incomplete binaries to SD. Review the output."
    }
} finally {
    $env:MSYSTEM = $oldMsystem
    $env:MSYS2_PATH_TYPE = $oldPathType
}
