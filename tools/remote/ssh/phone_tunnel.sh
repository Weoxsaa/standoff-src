#!/data/data/com.termux/files/usr/bin/sh

# ================================================================================
# Release channel: t.me/ImGui_Source_FIXNEY (ImGui Source)
# Second channel: t.me/il2cpp_src (shit src 🧨)
# Telegram bot: t.me/imguisource_bot
# ================================================================================

# На ТЕЛЕФОНЕ (Termux, pkg install openssh). Запуск: sh phone_tunnel.sh [часы]
. "$(dirname "$0")/config.sh"; HOURS="${1:-8}"
K=$HOME/.ssh/nuar_tunnel; mkdir -p $HOME/.ssh
[ -f $K ] || { ssh-keygen -t ed25519 -N "" -f $K -C phone-nuar >/dev/null; echo "Публичный ключ телефона (отдайте на server_setup.sh):"; cat $K.pub; }
# adbd слушает 5555, но только с localhost (туннель приходит с lo)
su -c "iptables -D INPUT -p tcp --dport 5555 ! -i lo -j DROP 2>/dev/null; iptables -I INPUT 1 -p tcp --dport 5555 ! -i lo -j DROP; setprop service.adb.tcp.port 5555; stop adbd; start adbd"
echo "туннель на $HOURS ч (Ctrl+C — стоп)"
timeout $((HOURS*3600)) sh -c "while true; do ssh -i $K -p $SRV_PORT -o ExitOnForwardFailure=yes -o ServerAliveInterval=20 -o StrictHostKeyChecking=accept-new -N -R 127.0.0.1:$TUN_PORT:127.0.0.1:5555 $SRV_USER@$SRV_HOST; sleep 5; done"
su -c "setprop service.adb.tcp.port -1; stop adbd; start adbd; iptables -D INPUT -p tcp --dport 5555 ! -i lo -j DROP"
