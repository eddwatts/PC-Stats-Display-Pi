# PC Stats Display Pi

**v0.1.0-preview.1 – Circle bare-metal bring-up**

A small, standalone PC statistics monitor for Raspberry Pi. This is a new
hardware platform for the existing [PC Stats Display](https://github.com/eddwatts/PC-Stats-Display),
using its existing [PC Stats Sensor Service](https://github.com/eddwatts/PC-Stats-SensorService).
It runs directly on the Raspberry Pi, not inside a Linux desktop or browser.

## First hardware milestone: Raspberry Pi 3 Model B

Preview 1 is intentionally a diagnostic HDMI display, not the final graphical UI.
Connect wired Ethernet and a monitor, then boot a spare FAT32 microSD card.
The first live computer is selected; its friendly name, CPU/GPU identity, eight
telemetry channels (including cable faults), receive/transmit rates, packet counts,
sequence gaps and the first eight discovered hosts are shown. The directory can
track 16 distinct machine IDs. A host is marked stale after six seconds; its
stale readings are not displayed as current.

The exact existing multicast protocol is used: IPv4 group **239.255.77.77**,
UDP port **47777**. No changes are needed to the sensor service. Enable its
network telemetry and keep the PC and Pi on the same LAN with multicast permitted.
The sender/receiver protocol is unauthenticated; use a trusted LAN, not the internet.

The app retains up to 12 hours of the selected PC's nominal 1 Hz history in RAM
(about 1 MiB). The ring is not saved on reboot. Other PCs are tracked live but
not yet recorded. First-boot auto selection is intentional; saved selections,
mouse/touch selection, graphical dashboard, Wi-Fi and SD recording are later work.
No writes are made to the boot card by the app.

## Building

These instructions target the **32-bit optimized Pi 3 / Zero 2** Circle
configuration, starting with Pi 3B Ethernet. On Windows use WSL Ubuntu (see
[Circle's Windows notes](https://github.com/rsta2/circle/blob/master/doc/windows-build.txt)
if using native Windows). Keep Circle and this repo beside each other.

Native build is **not yet verified**. Circle upstream could not be downloaded
in the development environment. The host tests pass, and the adapter is written
against Circle's published networking and timing API. Report the first native
compile/boot output before publishing binaries.

1. Extract this archive. In WSL, from the parent directory containing
   `PC-Stats-Display-Pi`, install build tools and a suitable 32-bit ARM
   cross-compiler. Circle 51.1 recommends Arm GNU Toolchain 15.2.Rel1; install that
   release from Arm and add its `bin` to PATH. Ubuntu's package is an alternative
   if its version is compatible with the Circle version used.
   ```bash
   sudo apt update
   sudo apt install git build-essential python3 gcc-arm-none-eabi
   arm-none-eabi-g++ --version
   git clone https://github.com/rsta2/circle.git
   cd circle
   git rev-parse HEAD
   ```
   Record the Circle commit in your test notes. Prefer a stable 51.x release;
   check its README and tags before choosing.

2. Create Circle's ignored local configuration. Do this in a clean, dedicated
   Circle checkout (not one used for another Pi build). The target is intentionally
   `RASPPI = 3`, not 2. Numbers in kernel file names refer to Pi
   boot conventions, not AArch64.
   ```bash
   printf 'RASPPI = 3\nPREFIX = arm-none-eabi-\n' > Config.mk
   ./makeall
   ```

3. Prepare and build the application from Circle's existing TCP sample. The
   script copies the upstream sample **into a new directory**; it does not
   edit the original sample. It replaces the echo server Run body, uses DHCP,
   keeps upstream USB/network/HDMI initialization and linking, and copies the
   portable application code. An unexpected sample layout stops preparation.
   ```bash
   python3 ../PC-Stats-Display-Pi/tools/prepare_circle_app.py --circle .
   make -C sample/pcstats-display-pi
   ls -l sample/pcstats-display-pi/kernel8-32.img
   ```
   If the generator reports a mismatch, please send that error and
   `sample/20-tcpsimple/kernel.h` and `kernel.cpp`. Do not bypass the check.
   If regenerating after an edit, first rename the generated
   `sample/pcstats-display-pi` directory; leave the upstream TCP sample intact.

4. Get the Raspberry Pi boot firmware from Circle's supported method.
   ```bash
   make -C boot
   ```
   For Pi 3B, manually copy these files onto a **spare, empty FAT32 SD card**.
   Do not overwrite an existing Raspberry Pi OS card.

   | Source | Name at root of SD |
   |---|---|
   | `boot/bootcode.bin` | `bootcode.bin` |
   | `boot/start.elf` | `start.elf` |
   | `boot/fixup.dat` | `fixup.dat` |
   | `boot/config32.txt` | `config.txt` |
   | `sample/pcstats-display-pi/kernel8-32.img` | `kernel8-32.img` |

   Open the copied config.txt, retain Circle's defaults, and ensure a single
   active `arm_64bit=0` and `kernel=kernel8-32.img` in the applicable section
   (remove/replace conflicting active kernel settings). Do not use any Pi 4 or
   Pi 5 boot settings for Pi 3. Refer to Circle's boot README for the particular
   release. Safely eject the card. Connect HDMI and Ethernet before powering on.

## Testing

On a development machine, without any Pi:
```bash
cd PC-Stats-Display-Pi
./tests/run_tests.sh
```
This runs the copied portable ESP32 regression tests and new Pi-specific
model/preparation tests. No ARM emulation or physical Pi use is implied.

On Pi 3B:
- Verify boot text appears, and the display shows a DHCP IP address.
- Verify the Sensor Service friendly name and readings match the ESP32 display.
- With two PCs running the service, both should appear in the directory.
- Stop telemetry from the selected PC; it should become stale in about six
  seconds (plus up to one display refresh), without switching to another PC.
- Restart that service; it should reconnect to the selected machine by ID.
- Leave it running for 15 minutes; packets/history should increase without
  requiring a keyboard or mouse or losing the selected device.
- Report any blank screen, DHCP failure, compile errors, missing multicast or
  unexpected packet counters.

If no Windows sender is convenient, a synthetic local multicast publisher is
provided; run `python3 tools/send_test_telemetry.py` on a separate PC on the same LAN.
It creates a new temporary test identity and exits on Ctrl+C. It does not change
your service or system configuration.

## Project layout

- `core/`: portable source copied from PC Stats Display v0.6.4-preview.6, plus the Pi model.
- `circle-app/`: bare-metal adapter for HDMI and UDP.
- `reference/esp32-ui/`: original LVGL dashboard and history graph for the next porting stage; not compiled yet.
- `tests/`: portable regression and scaffold tests.
- `tools/`: safe Circle sample generator and synthetic telemetry publisher.
- `docs/PORTING.md`: architecture and roadmap.
- `docs/SOURCE_PROVENANCE.md`: source origin and licensing considerations.

The Raspberry Pi build will use separate firmware from the ESP32 Web Flasher.
Do not upload Pi kernel images to its ESP32 flash catalog.
