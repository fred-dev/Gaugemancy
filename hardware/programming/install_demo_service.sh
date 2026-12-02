#!/usr/bin/env bash
# Build the C++ demo and make it start automatically at boot.
# Run ON THE PI after copying the project:  scp -r cpp pi pi@<ip>:~/i2cui/
#   bash ~/i2cui/pi/install_demo_service.sh
set -euo pipefail
APP=~/i2cui
SRC=$(cd "$(dirname "$0")" && pwd)

echo "== build"
make -C "$APP/cpp"

echo "== install service"
sudo cp "$SRC/hw787-demo.service" /etc/systemd/system/hw787-demo.service
sudo systemctl daemon-reload
sudo systemctl enable hw787-demo.service
pkill -x hw787_demo 2>/dev/null || true      # stop any hand-started copy
sudo systemctl restart hw787-demo.service
sleep 4
systemctl --no-pager --lines=5 status hw787-demo.service || true
