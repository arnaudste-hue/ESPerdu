#!/usr/bin/env bash
cd "$(dirname "$0")"
python3 -c "import serial" 2>/dev/null || pip3 install pyserial esptool pillow
python3 esperdu_manager.py
