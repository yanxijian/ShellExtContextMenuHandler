param(
    [Parameter(Mandatory = $true)]
    [string]$BuildDir,

    [Parameter(Mandatory = $true)]
    [string]$OutputDir,

    [Parameter(Mandatory = $true)]
    [string]$Version,

    [Parameter(Mandatory = $true)]
    [ValidateSet("x64", "x86")]
    [string]$Arch
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$binDir = Join-Path $BuildDir "bin\Release"
$dllPath = Join-Path $binDir "CppShellExtContextMenuHandler.dll"
if (-not (Test-Path -LiteralPath $dllPath)) {
    throw "Cannot find $dllPath. Build the Release configuration first."
}

$stageName = "ShellExtContextMenuHandler-$Version-$Arch"
$stageDir = Join-Path $OutputDir $stageName
if (Test-Path -LiteralPath $stageDir) {
    Remove-Item -LiteralPath $stageDir -Recurse -Force
}
New-Item -ItemType Directory -Path $stageDir -Force | Out-Null

$binFiles = @(
    "CppShellExtContextMenuHandler.dll",
    "menu.json",
    "registration.json",
    "register.bat",
    "unregister.bat"
)
foreach ($file in $binFiles) {
    $source = Join-Path $binDir $file
    if (-not (Test-Path -LiteralPath $source)) {
        throw "Missing build output: $source"
    }
    Copy-Item -LiteralPath $source -Destination $stageDir -Force
}

$iconsSource = Join-Path $binDir "icons"
if (-not (Test-Path -LiteralPath $iconsSource)) {
    throw "Missing build output: $iconsSource"
}
Copy-Item -LiteralPath $iconsSource -Destination (Join-Path $stageDir "icons") -Recurse -Force

foreach ($file in @("LICENSE", "THIRD_PARTY_NOTICES.md")) {
    $source = Join-Path $repoRoot $file
    if (-not (Test-Path -LiteralPath $source)) {
        throw "Missing repository file: $source"
    }
    Copy-Item -LiteralPath $source -Destination $stageDir -Force
}

$zipPath = Join-Path $OutputDir "$stageName.zip"
if (Test-Path -LiteralPath $zipPath) {
    Remove-Item -LiteralPath $zipPath -Force
}
Compress-Archive -Path $stageDir -DestinationPath $zipPath -CompressionLevel Optimal
Remove-Item -LiteralPath $stageDir -Recurse -Force

$hash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
$hashLine = "$hash  $stageName.zip"
Set-Content -LiteralPath "$zipPath.sha256" -Value $hashLine -Encoding ASCII

Write-Host "Packaged $zipPath"
Write-Host $hashLine
