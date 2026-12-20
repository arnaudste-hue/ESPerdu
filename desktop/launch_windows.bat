@echo off
title ESPerdu Manager (Windows)
cd /d "%~dp0"
python -c "import serial" 2>nul || pip install pyserial esptool pillow
python esperdu_manager.py
