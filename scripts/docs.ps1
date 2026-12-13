# Генерация документации классов из корня проекта по настройкам Doxyfile.
param(
    # Необязательный путь к уже установленному doxygen.exe.
    [string]$Doxygen = '',
    # Загрузка проверенного переносимого Doxygen только в игнорируемую папку build/tools.
    [switch]$InstallTools
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repoRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$toolRoot = Join-Path $repoRoot 'build\tools\doxygen'
$localDoxygen = Join-Path $toolRoot 'doxygen.exe'

if ($InstallTools -and -not (Test-Path -LiteralPath $localDoxygen)) {
    $archive = Join-Path $repoRoot 'build\tools\doxygen-1.18.0.zip'
    New-Item -ItemType Directory -Path (Split-Path -Parent $archive) -Force | Out-Null
    Invoke-WebRequest -Uri 'https://www.doxygen.nl/files/doxygen-1.18.0.windows.x64.bin.zip' -OutFile $archive
    # Контрольная сумма опубликована на официальной странице загрузки Doxygen.
    $expectedHash = 'E84F54CFD49EF06B0B16536056DBEC0C496323DE28ABCCE53A4269463DE35EAF'
    if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $expectedHash) {
        throw 'Doxygen archive SHA-256 mismatch'
    }
    Expand-Archive -LiteralPath $archive -DestinationPath $toolRoot -Force
}

if ([string]::IsNullOrWhiteSpace($Doxygen)) {
    if (Test-Path -LiteralPath $localDoxygen) { $Doxygen = $localDoxygen }
    else {
        $command = Get-Command doxygen -ErrorAction SilentlyContinue
        if ($null -eq $command) { throw 'Doxygen not found. Run scripts/docs.ps1 -InstallTools or pass -Doxygen path.' }
        $Doxygen = $command.Source
    }
}

# Относительные INPUT и OUTPUT_DIRECTORY в Doxyfile считаются от корня проекта.
Push-Location -LiteralPath $repoRoot
try {
    & $Doxygen 'Doxyfile'
    if ($LASTEXITCODE -ne 0) { throw "Doxygen failed with exit code $LASTEXITCODE" }
    $index = Join-Path $repoRoot 'docs\api\html\index.html'
    if (-not (Test-Path -LiteralPath $index)) { throw 'Doxygen did not produce HTML index' }
    Write-Output "Doxygen HTML: $index"
} finally {
    Pop-Location
}
