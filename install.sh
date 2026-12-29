#!/bin/bash
set -euo pipefail

if [[ $EUID -ne 0 ]]; then
    echo "This script must be run as root" >&2
    exit 1
fi

DAEMON_NAME="klimbxd"
FILE_SERVICE="$DAEMON_NAME.service"
FILE_RULES="99-klimblazex.rules"

cd "$(dirname "$(readlink -f "$0")")"

apt-get install -y build-essential pkg-config libusb-1.0-0-dev

make

systemctl stop "$FILE_SERVICE" 2>/dev/null || true

install -m 755 main "/bin/$DAEMON_NAME"
install -m 644 "$FILE_SERVICE" "/etc/systemd/system/$FILE_SERVICE"
install -m 644 "$FILE_RULES" "/etc/udev/rules.d/$FILE_RULES"
rm -f "/lib/systemd/system/$FILE_SERVICE"

udevadm control --reload-rules
systemctl daemon-reload
systemctl enable "$FILE_SERVICE"
systemctl restart "$FILE_SERVICE"

echo "$DAEMON_NAME installed"