#!/bin/sh

# ================================================================================
# Оригинал опубликован в @imguisource_bot
# TG: ImGui Source - @ImGui_Source_FIXNEY
# TG: shit src 🧨 - @il2cpp_src
# ================================================================================

# На Mac: tools/remote/pc_connect.sh <TAILSCALE_IP_ТЕЛЕФОНА>
# Проверяет Tailscale, подключается по ADB, проверяет root и доступ к игре. Ничего не меняет на телефоне.
set -u
IP="${1:-}"; PORT=5555
[ -n "$IP" ] || { echo "usage: $0 <100.x.x.x телефона>"; exit 1; }
TS=/Applications/Tailscale.app/Contents/MacOS/Tailscale
command -v tailscale >/dev/null 2>&1 && TS=tailscale
if [ -x "$TS" ] || command -v tailscale >/dev/null 2>&1; then "$TS" status | head -5; else echo "Tailscale CLI не найден — установите приложение Tailscale"; fi
command -v adb >/dev/null || { echo "нет adb (brew install android-platform-tools)"; exit 1; }
"$TS" ping -c 2 "$IP" 2>&1 | tail -2
adb connect "$IP:$PORT"
adb -s "$IP:$PORT" get-state || { echo "телефон не отвечает; на нём ADB включён? (phone_enable.sh)"; exit 1; }
adb -s "$IP:$PORT" shell 'getprop ro.product.model; su -c id' 
adb -s "$IP:$PORT" shell 'pidof com.axlebolt.standoff2 || echo "игра не запущена"'
echo "OK. Дальше: adb -s $IP:$PORT ... (адрес запомнен в tools/remote/.device)"
echo "$IP:$PORT" > "$(dirname "$0")/.device"
