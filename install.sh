#!/usr/bin/env bash
# ESPerdu OS v1.0.0-rc1 — Installeur Simplifié 1-Clic (Linux / macOS)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

echo ""
echo "===================================================="
echo "   ESPerdu OS v1.0.0-rc1 — Installeur Simplifié     "
echo "===================================================="
echo "  [1] Version A : Slim HFR          (AMOLED 2.41\" · 2 boutons)"
echo "  [2] Mode Démo : Carte Waveshare nue (sans capteurs)"
echo "  [3] Version B : Enduro Armor      (AMOLED 2.41\" · 4 boutons · 5 Hz)"
echo "  [4] Version C : Ultra-Raid LoRa   (AMOLED 2.41\" · SX1262 + ANT+)"
echo "  [5] Version D : Top-Cap Round     (AMOLED 1.75\" rond · UI circulaire)"
echo "  [6] Préparer une carte MicroSD    (/config.json + GPX démo)"
echo ""
read -rp "Votre choix (1-6) : " CHOICE

if [[ "$CHOICE" == "6" ]]; then
  read -rp "Chemin montage MicroSD (ex: /media/user/SDCARD) : " SD_PATH
  read -rp "Indicatif Kiroule (défaut HFR-RIDER) : " CALLSIGN
  python3 "$SCRIPT_DIR/tools/prepare_sd.py" --out "$SD_PATH" --callsign "${CALLSIGN:-HFR-RIDER}"
  exit 0
fi

case "$CHOICE" in
  1) ENV_NAME="esperdu_slim" ;;
  2) ENV_NAME="esperdu_slim_demo" ;;
  3) ENV_NAME="esperdu_enduro" ;;
  4) ENV_NAME="esperdu_ultraraid" ;;
  5) ENV_NAME="esperdu_round" ;;
  *) echo "Choix invalide."; exit 1 ;;
esac

FW_DIR="$SCRIPT_DIR/web/firmware/$ENV_NAME"
BOOT_APP="$SCRIPT_DIR/web/firmware/boot_app0.bin"

if [[ ! -f "$FW_DIR/firmware.bin" ]]; then
  echo "Compilation et flash via PlatformIO..."
  pio run -d "$SCRIPT_DIR/firmware" -e "$ENV_NAME" -t upload
  exit 0
fi

read -rp "Port série (vide = auto, ex: /dev/ttyACM0) : " PORT
PORT_ARGS=()
[[ -n "$PORT" ]] && PORT_ARGS=(--port "$PORT")

python3 -m esptool "${PORT_ARGS[@]}" --chip esp32s3 --baud 921600 \
  --before default_reset --after hard_reset write_flash -z \
  --flash_mode dio --flash_freq 80m --flash_size 16MB \
  0x0 "$FW_DIR/bootloader.bin" \
  0x8000 "$FW_DIR/partitions.bin" \
  0xe000 "$BOOT_APP" \
  0x10000 "$FW_DIR/firmware.bin"

echo ""
echo "SUCCÈS ! ESPerdu OS ($ENV_NAME) est installé."
echo "Ouvrez Réglages -> Portail Wi-Fi puis scannez le QR Code (http://esperdu.local)."
