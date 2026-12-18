#!/system/bin/sh

# ================================================================================
# Protected source: @imguisource_bot
# Official channels: t.me/ImGui_Source_FIXNEY & t.me/il2cpp_src
# ================================================================================

# Запускать на ТЕЛЕФОНЕ (Termux): su -c "sh /sdcard/phone_enable.sh <PC_TAILSCALE_IP> [часы]"
# Включает ADB по сети на порту 5555 ТОЛЬКО для одного адреса (ваш Mac в Tailscale) и сам выключается через N часов.
PC_IP="$1"; HOURS="${2:-8}"; PORT=5555
[ "$(id -u)" = 0 ] || { echo "нужен root: su -c 'sh $0 <PC_IP> [часы]'"; exit 1; }
case "$PC_IP" in 100.*) ;; *) echo "укажите Tailscale-адрес Mac (100.x.x.x)"; exit 1;; esac
# сначала правила, потом открытие порта; повторный запуск не плодит дубли
iptables -D INPUT -p tcp --dport $PORT -s "$PC_IP" -j ACCEPT 2>/dev/null
iptables -D INPUT -p tcp --dport $PORT -j DROP 2>/dev/null
iptables -I INPUT 1 -p tcp --dport $PORT -j DROP
iptables -I INPUT 1 -p tcp --dport $PORT -s "$PC_IP" -j ACCEPT
setprop service.adb.tcp.port $PORT
stop adbd; start adbd
echo "ADB по сети включён для $PC_IP:$PORT на $HOURS ч. Ваш адрес телефона в Tailscale:"
ip -o -4 addr show | grep -o '100\.[0-9.]*' | head -1
# автоотключение
( sleep $((HOURS*3600)); sh "$(dirname "$0")/phone_disable.sh" ) >/dev/null 2>&1 &
