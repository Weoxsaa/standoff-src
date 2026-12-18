#!/bin/sh

# ================================================================================
# [TG] @imguisource_bot -> @ImGui_Source_FIXNEY (ImGui Source) -> @il2cpp_src (shit src 🧨)
# ================================================================================

# Выполнить ВАМ на сервере (от root), один раз:  sh server_setup.sh "<pub-ключ телефона>" "<pub-ключ Mac>"
# Создаёт пользователя tunnel без shell и пароля; ключи могут только пробрасывать порт 127.0.0.1:15555.
set -eu
PH="$1"; MAC="$2"; P=15555
id tunnel >/dev/null 2>&1 || useradd -m -s /usr/sbin/nologin tunnel
passwd -l tunnel >/dev/null
install -d -m 700 -o tunnel -g tunnel /home/tunnel/.ssh
{
 echo "restrict,port-forwarding,permitlisten=\"127.0.0.1:$P\" $PH"
 echo "restrict,port-forwarding,permitopen=\"127.0.0.1:$P\" $MAC"
} > /home/tunnel/.ssh/authorized_keys
chown tunnel:tunnel /home/tunnel/.ssh/authorized_keys; chmod 600 /home/tunnel/.ssh/authorized_keys
echo "Готово. Рекомендуется также: PasswordAuthentication no для sshd и смена пароля root."
