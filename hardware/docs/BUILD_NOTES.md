# HW-787AB I2C UI + LSM6DS3TR-C: build guide and notes

An **HW-787AB** board (OLED + EC11 rotary encoder + CONFIRM/BACK buttons) and an **LSM6DS3TR-C**
6-DoF motion sensor run on a single **4-wire I2C bus** from the Pi (5V, GND, SDA, SCL). The ATtiny
regulates it down, so everything on the bus runs at 3.3V:

| Address | Device | Role |
|---|---|---|
| `0x3C` | HW-787AB OLED (SSD1306 128×64) | display |
| `0x49` | Adafruit ATtiny1616 seesaw breakout (#5690), custom firmware | encoder + PUSH/CONFIRM/BACK → I2C |
| `0x6A` | Adafruit LSM6DS3TR-C | accelerometer + gyroscope |

- The host polls the ATtiny (no interrupt line). The ATtiny keeps the encoder count itself, so
  nothing is lost between polls.
- The ATtiny is **programmed separately, once, on the bench** (section 4). After that it is just an
  I2C device.
- A **C++ demo** (section 6) shows everything working together: a settings menu driven by the knob,
  and live accel/gyro views on the OLED. Its drivers are plain C++17, ready for openFrameworks.

Status (2026-11-25): **all working.** The OLED runs at ~25–30 fps, the knob and three buttons
register cleanly, and the LSM6DS3TR-C reads correctly. The scripted demo run had 0 bus errors.

---

## 1. Parts

| Part | Notes |
|---|---|
| HW-787AB V0.0.1 | OLED is an **SSD1306 128×64 at 0x3C**. Listings say SH1106, but the SH1106 driver garbles it. Has its own pull-ups on the encoder/button lines. |
| Adafruit ATtiny1616 seesaw breakout (#5690) | I2C `0x49`; 10k I2C pull-ups to its logic rail. Logic rail = VIN as supplied; **set SJ1 to 3V** (section 2a). Onboard 3.3V regulator AP2127K. |
| Adafruit LSM6DS3TR-C 6-DoF | I2C `0x6A` (DO to 3.3V → `0x6B`); WHO_AM_I = `0x6A` |
| Raspberry Pi 3 Model B (test host) | Debian 13 (trixie), `pi@192.168.1.118`, hostname `i2c-test` |
| **2.2 kΩ resistor** | Programming rig only (1k–4.7k works). 2.2k = red-red-red. |
| Jumpers | Female–female for direct connections; a breadboard for the shared bus rows |
| Mac with `arduino-cli` | Builds the ATtiny firmware |

---

## 2. Main wiring

![Main wiring diagram](docs/wiring.svg)

**Power: the Pi supplies 5V, and everything on the bus runs at 3.3V.** The target Pi only exposes
5V, GND, SDA and SCL.
- The 5V goes **only** into the ATtiny's **VIN** pin.
- The ATtiny's own 3.3V regulator (AP2127K, 300 mA) then powers its logic, its I2C pull-ups, both
  STEMMA QT sockets (and so the LSM6DS3TR-C), and the **3V** pin that feeds the HW-787AB.
- Every pull-up on SDA/SCL therefore goes to 3.3V, which the Pi's 3.3V-only I2C pins need.
- The whole chain draws under 50 mA.

### 2a. One-time board change: ATtiny jumper SJ1 → 3V

As supplied, the ATtiny's logic voltage follows VIN, so at 5V its pull-ups and both STEMMA QT power
pins would be 5V. On the **back** of the board, move **SJ1** from VIN to 3V: cut the centre-to-VIN
link, then bridge the centre pad to the 3V pad. Do this **before** the board goes into the case.

| Step | Picture |
|---|---|
| 1. Find SJ1 on the back | [`docs/power_mod/1_attiny_back_jumper.png`](docs/power_mod/1_attiny_back_jumper.png) |
| 2. Cut, then bridge | [`docs/power_mod/2_jumper_before_after.png`](docs/power_mod/2_jumper_before_after.png) |
| 3–5. New power wiring + meter checks | [`docs/power_mod/3_power_wiring.png`](docs/power_mod/3_power_wiring.png) |

![SJ1 location](docs/power_mod/1_attiny_back_jumper.png)

- **No firmware change.** The firmware already runs at 10 MHz (`clock=10internal`, 20 MHz oscillator
  ÷ 2), which is within spec at 3.3V.
- After the change, **never put 5V into a STEMMA QT socket.** Its power pin is now the 3.3V rail.

### 2b. Power and bus connections

| Signal | From the Pi | ATtiny1616 | HW-787AB | LSM6DS3TR-C |
|---|---|---|---|---|
| **5V** | 5V | **VIN** (separate wire) | – | – |
| **3.3V** | – | **3V** pin (output) | **VCC** | via STEMMA QT |
| SDA | SDA (GPIO2, pin 3) | SDA | SDA | via STEMMA QT |
| SCL | SCL (GPIO3, pin 5) | SCL | SCL | via STEMMA QT |
| GND | GND | G | GND | via STEMMA QT |

- **In the case:** GND/SDA/SCL from the JST-XH go into the ATtiny's left STEMMA QT socket by a QT
  pigtail. **Cut the pigtail's red wire back and heat-shrink it.** 5V goes by its own wire to VIN.
- **LSM6DS3TR-C:** connects by a STEMMA QT cable to the ATtiny's other QT socket. Leave 3Vo, DO,
  CS, INT1 and INT2 unconnected.

**Meter check before connecting the Pi's SDA/SCL.** Power the chain with 5V on VIN + GND only:

| Measure to GND | Expect |
|---|---|
| SDA, SCL | about 3.3V. **Near 5V: stop.** |
| STEMMA QT power pin (red wire on the LSM cable) | about 3.3V |
| HW-787AB VCC | about 3.3V |
| ATtiny VIN pin | about 5V |

**Test Pi (bench):** feeding the Pi's **3.3V (pin 1)** into VIN also works, because the regulator passes
about 3.1V through. That's how the bench setup in sections 3–8 was run.

### 2c. Encoder and buttons → ATtiny

HW-787AB header, physical order, front view, left → right:

```
 CON   SDA   SCL   PSH   TRA   TRB   BAK   GND   VCC
```

| HW-787AB | ATtiny1616 pin | Function |
|---|---|---|
| TRA | **0** | encoder A |
| TRB | **1** | encoder B |
| PSH | **2** | encoder push |
| CON | **3** | CONFIRM button |
| BAK | **4** | BACK button |
| SDA / SCL / GND | SDA / SCL / GND | bus |
| VCC | **3V** (not VIN) | 3.3V supply |

Leave the other ATtiny pins unconnected. Grounding 12 or 13 changes its address.

### 2d. Pi header (bench test Pi)

```
              (SD-card end of the board)
  3.3V  [ 1] [ 2]  5V
  SDA   [ 3] [ 4]  5V
  SCL   [ 5] [ 6]  GND
```

Pin 1 has the square solder pad. The odd row is the inner row; the even row is along the board edge.
Use pin 2 or 4 (5V), or pin 1 (3.3V), into the ATtiny's VIN.

### Wiring lessons

- **Never join jumper to jumper.** Two dupont leads plugged into each other left the bus dead.
  Direct female–female jumpers, or real breadboard rows, fixed it at once.
- **The cheap breadboard caused intermittent faults.** Devices dropped off the bus, and once held
  SDA/SCL low. If a device comes and goes, suspect the contacts first.
- **Check the Pi supply.** `vcgencmd get_throttled` has reported `0x50000` (under-voltage) on every
  boot so far, and the Pi crashed once during wiring. Use a proper 5V 2.5A supply and a short cable.

---

## 3. Raspberry Pi setup

Everything is scripted in [`pi/setup_pi.sh`](pi/setup_pi.sh) (safe to re-run):

```bash
scp -r pi pi@192.168.1.118:~/i2cui-src
ssh pi@192.168.1.118 'bash ~/i2cui-src/setup_pi.sh && sudo reboot'
```

| Change | Why |
|---|---|
| `dtparam=i2c_arm=on,i2c_arm_baudrate=400000` | I2C bus 1 on GPIO2/3 at 400 kHz (OLED goes from 7 to ~30 fps) |
| `enable_uart=1`, `dtoverlay=disable-bt`, serial console removed, `hciuart` disabled | UART `/dev/ttyAMA0` on GPIO14/15 for programming the ATtiny. **Bluetooth is off.** Only needed on the Pi that does the programming. |
| `build-essential`, `i2c-tools` | g++/make for the C++ demo, `i2cdetect` |
| venv `~/i2cui/venv` with `luma.oled`, `pymcuprog`, `adafruit-blinka`, `adafruit-circuitpython-seesaw` | Python tests and the UPDI programmer |
| Boot-file backups `config.txt.bak-YYYYMMDD`, `cmdline.txt.bak-YYYYMMDD` | Undo by copying back |

Prerequisite (done once by hand): passwordless sudo for `pi`.

```bash
echo 'pi ALL=(ALL) NOPASSWD: ALL' | sudo tee /etc/sudoers.d/010_pi-nopasswd && sudo chmod 440 /etc/sudoers.d/010_pi-nopasswd
```

Remove `/etc/sudoers.d/010_pi-nopasswd` to undo.

Check, with everything wired: `ssh pi@192.168.1.118 '/usr/sbin/i2cdetect -y 1'` should show `3c 49 6a`.
`i2cdetect` lives in `/usr/sbin`, which isn't on `pi`'s PATH over SSH.

---

## 4. Programming the ATtiny1616 (separate bench step)

![Programming rig](docs/programming.svg)

The breakout is flashed **on its own**, before it goes into the main build. Nothing else needs to
be connected.

Once it is on the carrier board (`../pcb`), reprogramming needs no rig: the 2.2 kΩ resistor is
on the carrier (R1). With the panel plugged into the Pi, wire Pi pin 8 (TX) to J6 **TX** and Pi
pin 10 (RX) to J6 **RX**, and nothing else.

| Pi pin | Connects to |
|---|---|
| 1 (3.3V) | ATtiny **Vin** |
| 6 (GND) | ATtiny **G** |
| 8 (TXD) | **2.2 kΩ** → node |
| 10 (RXD) | node (direct, no resistor) |
| node | ATtiny **UPDI** |
| 3, 5 (SDA/SCL) | optional: lets you check it afterwards with `seesaw_test.py info` |

**Get the resistor right.** It goes only between TX and the node.
- TX and RX joined directly with the resistor going to UPDI swamps the chip's replies.
- A 47k/470k resistor makes the Pi lose its own echo.

Both make `pymcuprog` fail with "UPDI initialisation failed".

### Firmware

- Source: [`firmware/hw787_seesaw/hw787_seesaw.ino`](firmware/hw787_seesaw/hw787_seesaw.ino). This is
  Adafruit's seesaw peripheral firmware (`example_pid5690` config) with `CONFIG_ENCODER` on pins 0/1.
  NeoPixel is off. `PRODUCT_CODE 7870` tells it apart from stock (5690).
- Build on the Mac: [`firmware/build.sh`](firmware/build.sh). The first-time toolchain commands are
  in its header: megaTinyCore 2.6.11 + "Adafruit seesaw Peripheral" 2.0.0. FQBN
  `megaTinyCore:megaavr:atxy6:chip=1616,clock=10internal`. **10 MHz** is within spec at 3.3V.
- Ready-built: [`firmware/prebuilt/hw787_seesaw_attiny1616_10MHz.hex`](firmware/prebuilt/hw787_seesaw_attiny1616_10MHz.hex)
  (5.9 KB). A fresh build is byte-identical.

### Flash

Use [`pi/flash_attiny.sh`](pi/flash_attiny.sh):

```bash
scp firmware/prebuilt/hw787_seesaw_attiny1616_10MHz.hex pi@192.168.1.118:~/i2cui/
ssh pi@192.168.1.118
cd ~/i2cui
./flash_attiny.sh ping                     # → Ping response: 1E9421  (ATtiny1616 signature)
./flash_attiny.sh backup                   # first time on a new chip: save stock firmware
./flash_attiny.sh write hw787_seesaw_attiny1616_10MHz.hex   # erase + write + verify; fuses untouched
./venv/bin/python seesaw_test.py info      # (if SDA/SCL connected) → product 7870, LED blinks
```

The script puts GPIO14/15 back into UART mode first. Pin-debugging with `pinctrl` can leave them as
GPIO, which makes the UART silently fail.

### Stock firmware backup

[`firmware/stock_backup/`](firmware/stock_backup/) holds the original chip's flash, EEPROM and fuses
(fuses `00 00 02 FF 00 FF FF 00 00`, OSCCFG = 20 MHz). To restore: `./flash_attiny.sh write stock_flash.hex`.

---

## 5. Device notes

### ATtiny seesaw (knob + buttons), `0x49`

| Register | Use |
|---|---|
| Encoder 0 position (`0x11`/`0x30`), int32 big-endian | Running count, one step per detent |
| GPIO bulk (`0x01`/`0x04`), 32-bit mask | Pins 2/3/4 = PUSH/CONFIRM/BACK, **pressed = low** |
| Status HW ID / version | HW ID `0x88`; version >> 16 = product `7870` |

Seesaw reads are "write register, wait ~300 µs, read". Poll every 20–50 ms. Real button presses
measured 80–550 ms.

### LSM6DS3TR-C, `0x6A`

| Register | Setting |
|---|---|
| `CTRL1_XL` 0x10 | accel ODR (12.5 Hz–1.66 kHz) and range: 2g=00, **16g=01**, 4g=10, 8g=11 |
| `CTRL2_G` 0x11 | gyro ODR and range: 250=00, 500=01, 1000=10, 2000=11; 125 dps = FS_125 bit |
| `CTRL3_C` 0x12 | `0x44` = block data update + auto-increment (reset with `0x01`) |
| `CTRL8_XL` 0x17 | accel LPF2: off, or ODR/9, /50, /100, /400 |
| `0x20`… 14 bytes | temp, gyro XYZ, accel XYZ (little-endian int16), read in one burst |

Sensitivity: accel 0.061 / 0.122 / 0.244 / 0.488 mg/LSB; gyro 4.375 / 8.75 / 17.5 / 35 / 70 mdps/LSB.

Measured on the bench: |a| ≈ 1.01 g at rest. Gyro zero offset was about (+0.8, −3.0, −2.0) dps,
so zero the gyro at start-up. Noise is ±1–2 dps unfiltered.

---

## 6. C++ demo and drivers (`cpp/`)

![Demo screens](docs/demo_screens.png)

### Files

| File | What it is |
|---|---|
| [`cpp/src/I2CBus.h/.cpp`](cpp/src/I2CBus.h) | Linux `/dev/i2c-N` wrapper (`I2C_RDWR`), mutex-protected. **The only Linux-specific file.** |
| [`cpp/src/SSD1306.h/.cpp`](cpp/src/SSD1306.h) | OLED driver: 1-bit framebuffer, lines/rects/circles, 5×7 text (`Font5x7.h`), PBM snapshot |
| [`cpp/src/Seesaw.h/.cpp`](cpp/src/Seesaw.h) | Minimal seesaw client: status, GPIO bulk, encoder |
| [`cpp/src/HW787Input.h/.cpp`](cpp/src/HW787Input.h) | Knob + buttons → `InputEvents` (turns, press edges, held levels), optional reverse |
| [`cpp/src/LSM6DS3TRC.h/.cpp`](cpp/src/LSM6DS3TRC.h) | IMU driver: `Config` (range, rate, LPF) → `read(Sample)` in g and dps |
| [`cpp/demo/main.cpp`](cpp/demo/main.cpp) | The demo app (menu, views, settings file, scripted test input) |
| [`cpp/Makefile`](cpp/Makefile) | `make` → `hw787_demo` (g++ 14, C++17, no external libraries) |

### Build and run (on the Pi)

```bash
scp -r cpp pi@192.168.1.118:~/i2cui/
ssh pi@192.168.1.118 'cd ~/i2cui/cpp && make && ./hw787_demo'
```

- `--check` runs a one-shot hardware check: the result shows on the OLED and stdout; exit code 0 = PASS, 3 = FAIL.
- `--info` lists the devices found.
- `--seconds N` runs for N seconds then stops.
- `--quiet` stops the once-a-second terminal line.
- Ctrl-C stops it cleanly.

If it's installed as a service (below), stop the service first, or two copies will fight over the bus:
`sudo systemctl stop hw787-demo`.

### Auto-start at boot

The demo runs as a systemd service, [`pi/hw787-demo.service`](pi/hw787-demo.service). Install it with
[`pi/install_demo_service.sh`](pi/install_demo_service.sh), which builds, installs, enables and starts it:

```bash
scp -r cpp pi pi@192.168.1.118:~/i2cui/
ssh pi@192.168.1.118 'bash ~/i2cui/pi/install_demo_service.sh'
```

- It starts about 40 s after power-on on a Pi 3 (when the I2C bus exists) and runs as user `pi`.
- **Start-up hardware check** (below): shows OLED / KNOB / IMU status, the Pi's hostname and IP, then
  goes live after 3 s (any button skips).
- A missing knob board or IMU shows as **MISSING** in reverse video, and the check retries every
  second until it appears. You can fix a loose wire and watch it go OK.
- **KNOB `FW 5690?`** means the ATtiny still has Adafruit's stock firmware: flash it (section 4).
- If the OLED itself is missing, the program exits and systemd restarts it every 3 s.
- The menu has a **Hardware check** item that re-runs the check (useful if the network came up late).

![Hardware check screen](docs/check_screen.png)

| Task | Command |
|---|---|
| Stop now | `sudo systemctl stop hw787-demo` |
| Start / restart | `sudo systemctl restart hw787-demo` |
| Don't start at boot | `sudo systemctl disable hw787-demo` |
| Log (check results) | `journalctl -u hw787-demo -f` |

### Controls

| Where | Input | Action |
|---|---|---|
| Live | turn | next/previous view: **NUMBERS** (XYZ accel + gyro, \|a\|, temp, fps) → **BARS** (±full-scale) → **GRAPH** (scrolling, auto-scaled) → **TILT** (spirit level, roll/pitch/yaw) |
| Live | PUSH | zero the gyro (hold still ~0.6 s) |
| Live | CONFIRM | open settings |
| Live | BACK | pause / resume |
| Settings | turn / CONFIRM / BACK | move / edit or do / back to live (saves) |
| Editing | turn / CONFIRM or BACK | change value (applied live) / done |

### Settings menu

Saved to `~/.hw787_demo.conf`.

| Setting | Values | Effect |
|---|---|---|
| Accel range | 2g, **4g**, 8g, 16g | IMU full scale (`CTRL1_XL`) |
| Gyro range | 125, 250, **500**, 1000, 2000 dps | IMU full scale (`CTRL2_G`) |
| Data rate | 12.5 … **104** … 1660 Hz | IMU output data rate, accel + gyro |
| Accel LPF | **off**, ODR/9, /50, /100, /400 | IMU hardware low-pass (`CTRL8_XL`) |
| Smoothing | **off**, light, medium, heavy | software EMA (α 1 / 0.5 / 0.25 / 0.1) |
| Graph | accel X/Y/Z, gyro X/Y/**Z**, \|accel\| | channel shown in GRAPH view |
| Contrast | low, medium, **high**, max | OLED contrast |
| Knob dir | **normal**, reverse | encoder direction |
| Zero gyro now / Back to live | actions | |

TILT view uses a complementary filter: 98% gyro integration + 2% accelerometer tilt. Yaw is gyro
only (there's no magnetometer), so it drifts. Press PUSH to re-zero.

### Scripted test (no hands needed)

`--script` injects input. `--snap-dir` saves `snap_NN.pbm` screenshots at each `S`.

```bash
./hw787_demo --config /tmp/t.conf --snap-dir snaps \
  --script "W3500,S,R1,W1500,S,R1,W4500,S,R1,W1500,S,C,W300,S,R2,C,R1,W400,S,B,B,Q"
```

| Token | Meaning |
|---|---|
| `R±n` | turn the knob |
| `C`, `B`, `P` | CONFIRM, BACK, PUSH |
| `S` | take a snapshot |
| `Wms` | wait |
| `Q` | quit |

This exact run produced [`docs/demo_screens.png`](docs/demo_screens.png): 0 bus errors, 25–30 fps,
and the data rate was changed to 208 Hz and saved.

### Taking it into openFrameworks

- Copy `cpp/src/` into the OF project (`src/` or an addon). It has no dependencies beyond the C++17
  standard library and Linux `i2c-dev`, which a Pi OF build has.
- Make one `I2CBus` and give it to all three drivers; its methods are mutex-protected.
- Run input + IMU polling in an `ofThread` (~50–100 Hz) and hand samples to `update()` through a
  lock or queue. Leave `SSD1306::display()` at ≤30 fps, because a full frame takes ~25 ms of bus time.
- A seesaw read is two transactions (write, wait, read). Keep all seesaw access on one thread.
- For IMU rates above the poll rate, the chip's FIFO (not used yet) would collect every sample.

---

## 7. Python test and debug scripts (`pi/`, copied to `~/i2cui/` on the Pi)

| Script | What it does |
|---|---|
| [`oled_test.py`](pi/oled_test.py) | `frame` / `demo` / `clear`; `--driver ssd1306` (default) or `sh1106` |
| [`seesaw_test.py`](pi/seesaw_test.py) | `info` (chip ID, product, blinks LED); `pins [secs]` (live raw pins 0–4) |
| [`ui_test.py`](pi/ui_test.py) | Knob + button acceptance test on the OLED |
| [`flash_attiny.sh`](pi/flash_attiny.sh) | UPDI `ping` / `backup` / `write` |
| [`setup_pi.sh`](pi/setup_pi.sh) | Pi configuration (section 3) |
| [`install_demo_service.sh`](pi/install_demo_service.sh) + [`hw787-demo.service`](pi/hw787-demo.service) | Build the C++ demo and auto-start it at boot (section 6) |
| [`bbprobe.py`](pi/bbprobe.py) | Bit-banged slow I2C scan on GPIO2/3, both orientations (finds swapped SDA/SCL) |
| [`updi_raw.py`](pi/updi_raw.py) | Raw UPDI break + status read, shows the echo and reply bytes |

Quick bus watch (10 s):

```bash
ssh pi@192.168.1.118 'for i in $(seq 1 10); do /usr/sbin/i2cdetect -y 1 | tail -n +2 | cut -c5- | grep -oE "[0-9a-f]{2}" | tr "\n" " "; echo; sleep 1; done'
```

### Troubleshooting recipes

| Symptom | Check |
|---|---|
| Nothing on the bus, SDA/SCL read high (`pinctrl get 2,3`) | Device unpowered or wires not making contact. Run `bbprobe.py` to rule out swapped SDA/SCL: unbind `3f804000.i2c` from `/sys/bus/platform/drivers/i2c-bcm2835/`, run it with sudo, then rebind. |
| SDA/SCL stuck low | A device is holding the bus, usually from a bad contact or brown-out. Reseat, or power-cycle that board. |
| Wrong pin suspected | Set other GPIOs to `pinctrl set N ip pd`. Any that read `hi` are being pulled up by a board's I2C pull-ups, so a wire is on the wrong pin. |
| UPDI "initialisation failed", echo missing | Run `updi_raw.py`. With no echo, TX and RX aren't on one node, or GPIO14/15 aren't in `a0` mode. |
| UPDI echo present but no reply | Resistor on the wrong leg, or the RX/UPDI wire isn't on the UPDI pin |
| UPDI reply present but echo missing | Resistor value far too high (e.g. 47k/470k) |
| OLED garbled / an edge missing | Wrong driver. This board needs `ssd1306`. |

---

## 8. Bringing up a new copy (checklist)

1. **Flash the ATtiny** on the programming rig (section 4): `flash_attiny.sh ping` → `write`.
2. **Move the ATtiny's SJ1 jumper to 3V** (section 2a, on the back), and check it with a meter:
   centre↔3V connected, centre↔VIN open.
3. **Wire the main build** (section 2b/2c), power off:
   - Pi 5V → ATtiny **VIN** only.
   - HW-787AB VCC → ATtiny **3V**.
   - GND/SDA/SCL as the bus.
   - The 5 knob/button wires.
   - The LSM6DS3TR-C by STEMMA QT cable.
4. **Meter check** (section 2b) with 5V on VIN only: SDA, SCL, QT power and HW-787AB VCC all about 3.3V.
5. **New Pi only:**
   - Set up passwordless sudo (section 3).
   - `scp -r pi cpp pi@<ip>:~/i2cui/`
   - `bash ~/i2cui/pi/setup_pi.sh && sudo reboot`
   - `bash ~/i2cui/pi/install_demo_service.sh`
6. **Power on.** After ~40 s the OLED shows **HARDWARE CHECK**: all three rows must read OK.
7. **In the live view:**
   - Turn the knob: the view changes.
   - PUSH: zeros the gyro.
   - CONFIRM: opens the menu.
   - BACK: pauses.
   - Tilt the build: the TILT bubble and NUMBERS values follow.
8. **Over SSH:** `sudo systemctl stop hw787-demo && ~/i2cui/cpp/hw787_demo --check` prints PASS/FAIL.
   Restart the service afterwards.

## 9. Enclosure

The 3D-printed case (69.6 × 39.6 × 29.2 mm, PETG, mounts on 3 mm aluminium) is in
[`enclosure/`](enclosure/README.md). That folder holds the STLs, the perspex SVG, the drilling template,
the parametric Blender source, the renders and the assembly steps.

## 10. Next steps

- [ ] Port the drivers into the openFrameworks project (threaded polling, see section 6)
- [ ] Optional: LSM6DS3TR-C FIFO for full-rate capture
- [ ] Test-print the enclosure shell, confirm the assumptions in `enclosure/README.md`, then print the base
