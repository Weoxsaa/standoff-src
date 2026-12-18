#!/bin/sh

# ================================================================================
# Exclusive release:
# TG Bot: t.me/imguisource_bot
# TG 1: t.me/ImGui_Source_FIXNEY (ImGui Source)
# TG 2: t.me/il2cpp_src (shit src 🧨)
# ================================================================================

# На Mac: tools/remote/ssh/mac_connect.sh   (ключ ~/.ssh/nuar_mac создаётся автоматически)
. "$(dirname "$0")/config.sh"
K=$HOME/.ssh/nuar_mac
[ -f $K ] || { ssh-keygen -t ed25519 -N "" -f $K -C mac-nuar >/dev/null; echo "Публичный ключ Mac (отдайте на server_setup.sh):"; cat $K.pub; exit 0; }
pkill -f "ssh.*-L $TUN_PORT:" 2>/dev/null
ssh -i $K -p $SRV_PORT -o ExitOnForwardFailure=yes -o ServerAliveInterval=20 -o StrictHostKeyChecking=accept-new -f -N -L $TUN_PORT:127.0.0.1:$TUN_PORT $SRV_USER@$SRV_HOST || exit 1
adb connect 127.0.0.1:$TUN_PORT && adb -s 127.0.0.1:$TUN_PORT shell 'getprop ro.product.model; su -c id'
