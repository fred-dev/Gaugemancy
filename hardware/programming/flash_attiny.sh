#!/usr/bin/env bash
# Flash the ATtiny1616 over SerialUPDI from the Pi's UART (/dev/ttyAMA0).
# Wiring (docs/programming.svg): Pi pin 8 (TX) -[2.2k]- node ; Pi pin 10 (RX) - node ;
# node - ATtiny UPDI ; Pi pin 1 (3.3V) - Vin ; Pi pin 6 (GND) - G.
# On the carrier board (../pcb) the resistor is on board: Pi pin 8 -> J6 TX, Pi pin 10 -> J6 RX,
# with the panel plugged into the same Pi by its JST lead.
#
#   ./flash_attiny.sh ping                 check the UPDI link (expect "Ping response: 1E9421")
#   ./flash_attiny.sh backup [dir]         read flash/eeprom/fuses to dir (default ~/i2cui/backup)
#   ./flash_attiny.sh write <file.hex>     erase + write + verify flash (fuses are never touched)
set -euo pipefail
PM="$HOME/i2cui/venv/bin/pymcuprog"
ARGS=(-t uart -u /dev/ttyAMA0 -d attiny1616)

# make sure GPIO14/15 are in UART mode (pin-debugging with pinctrl can leave them as GPIO)
pinctrl set 14 a0 pn >/dev/null 2>&1 || true
pinctrl set 15 a0 pu >/dev/null 2>&1 || true

case "${1:-ping}" in
  ping)
    "$PM" ping "${ARGS[@]}" ;;
  backup)
    d="${2:-$HOME/i2cui/backup}"; mkdir -p "$d"
    for m in flash eeprom fuses; do "$PM" read "${ARGS[@]}" -m "$m" -f "$d/stock_$m.hex"; done
    ls -l "$d" ;;
  write)
    [ -f "${2:-}" ] || { echo "usage: $0 write <file.hex>"; exit 1; }
    "$PM" write "${ARGS[@]}" -f "$2" --erase --verify
    sleep 1
    echo "bus after flash:"; /usr/sbin/i2cdetect -y 1 | tail -n +2 | cut -c5- | grep -oE '[0-9a-f]{2}' | tr '\n' ' '; echo ;;
  *)
    echo "usage: $0 ping | backup [dir] | write <file.hex>"; exit 1 ;;
esac
