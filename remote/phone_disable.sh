#!/system/bin/sh

# ================================================================================
# TG Project: @imguisource_bot
# Main: @ImGui_Source_FIXNEY - ImGui Source
# Additional: @il2cpp_src - shit src 🧨
# ================================================================================

# На ТЕЛЕФОНЕ: su -c "sh /sdcard/phone_disable.sh" — выключает ADB по сети и убирает правила.
[ "$(id -u)" = 0 ] || { echo "нужен root"; exit 1; }
while iptables -D INPUT -p tcp --dport 5555 -j DROP 2>/dev/null; do :; done
for ip in $(iptables -S INPUT | grep -- '--dport 5555' | grep -o '\-s [0-9.]*' | cut -d' ' -f2); do iptables -D INPUT -p tcp --dport 5555 -s $ip -j ACCEPT 2>/dev/null; done
setprop service.adb.tcp.port -1
stop adbd; start adbd
echo "ADB по сети выключен."
