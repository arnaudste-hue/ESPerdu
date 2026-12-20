<#
.SYNOPSIS
    ESPerdu OS — Installeur Simplifié 1-Clic (Windows PowerShell)
.DESCRIPTION
    Flashe ESPerdu OS v1.0.0-rc1 sur votre carte Waveshare ESP32-S3 AMOLED en USB-C
    et prépare optionnellement votre carte MicroSD.
#>

$ErrorActionPreference = "Stop"
Write-Host ""
Write-Host "====================================================" -ForegroundColor Green
Write-Host "   ESPerdu OS v1.0.0-rc1 — Installeur Simplifie     " -ForegroundColor Green
Write-Host "====================================================" -ForegroundColor Green
Write-Host ""
Write-Host "Choisissez votre variante materielle :" -ForegroundColor Cyan
Write-Host "  [1] Version A : Slim HFR          (AMOLED 2.41"" · 2 boutons)"
Write-Host "  [2] Mode Demo : Carte Waveshare nue (animation sans capteurs)"
Write-Host "  [3] Version B : Enduro Armor      (AMOLED 2.41"" · 4 boutons · 5 Hz)"
Write-Host "  [4] Version C : Ultra-Raid LoRa   (AMOLED 2.41"" · SX1262 + ANT+)"
Write-Host "  [5] Version D : Top-Cap Round     (AMOLED 1.75"" rond · UI circulaire)"
Write-Host "  [6] Preparer une carte MicroSD    (/config.json + GPX demo)"
Write-Host ""

$choice = Read-Host "Votre choix (1-6)"

if ($choice -eq "6") {
    $sdPath = Read-Host "Lettre ou dossier de la carte MicroSD (ex: E:\)"
    $call   = Read-Host "Votre indicatif Kiroule (defaut: HFR-RIDER)"
    if ([string]::IsNullOrWhiteSpace($call)) { $call = "HFR-RIDER" }
    python "$PSScriptRoot\tools\prepare_sd.py" --out "$sdPath" --callsign "$call"
    exit 0
}

$map = @{
    "1" = "esperdu_slim"
    "2" = "esperdu_slim_demo"
    "3" = "esperdu_enduro"
    "4" = "esperdu_ultraraid"
    "5" = "esperdu_round"
}

if (-not $map.ContainsKey($choice)) {
    Write-Host "Choix invalide." -ForegroundColor Red
    exit 1
}

$envName = $map[$choice]
$fwDir   = Join-Path $PSScriptRoot "web\firmware\$envName"
$bootApp = Join-Path $PSScriptRoot "web\firmware\boot_app0.bin"

if (-not (Test-Path (Join-Path $fwDir "firmware.bin"))) {
    Write-Host "Binaires pre-compiles introuvables, compilation via PlatformIO..." -ForegroundColor Yellow
    $pio = if (Test-Path "$PSScriptRoot\.pio_venv\Scripts\pio.exe") { "$PSScriptRoot\.pio_venv\Scripts\pio.exe" } else { "pio" }
    & $pio run -d "$PSScriptRoot\firmware" -e $envName -t upload
    exit $LASTEXITCODE
}

Write-Host ""
Write-Host "Branchez la carte Waveshare en USB-C (maintenez BOOT si non detectee)..." -ForegroundColor Yellow
$port = Read-Host "Port COM (laissez vide pour auto-detection, ex: COM5)"

# Locate esptool (bundled or python -m esptool)
$esptoolArgs = @(
    "--chip", "esp32s3",
    "--baud", "921600",
    "--before", "default_reset",
    "--after", "hard_reset",
    "write_flash", "-z",
    "--flash_mode", "dio",
    "--flash_freq", "80m",
    "--flash_size", "16MB",
    "0x0",     (Join-Path $fwDir "bootloader.bin"),
    "0x8000",  (Join-Path $fwDir "partitions.bin"),
    "0xe000",  $bootApp,
    "0x10000", (Join-Path $fwDir "firmware.bin")
)
if (-not [string]::IsNullOrWhiteSpace($port)) {
    $esptoolArgs = @("--port", $port) + $esptoolArgs
}

Write-Host "Flashage de $envName en cours..." -ForegroundColor Green
$bundledEsptool = "$PSScriptRoot\.pio_core\packages\tool-esptoolpy\esptool.py"
if (Test-Path $bundledEsptool) {
    python $bundledEsptool @esptoolArgs
} else {
    python -m esptool @esptoolArgs
}

if ($LASTEXITCODE -eq 0) {
    Write-Host ""
    Write-Host "SUCCES ! ESPerdu OS ($envName) est installe." -ForegroundColor Green
    Write-Host "Ouvrez Reglages -> Portail Wi-Fi puis scannez le QR Code (http://esperdu.local)." -ForegroundColor Cyan
}
