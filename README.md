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

## Building on Windows

The first hardware target is Pi 3B, 32-bit Circle (optimized Cortex-A53),
wired Ethernet/DHCP and 1920 x 1080 HDMI at 60 Hz. The firmware reports the
actual framebuffer dimensions on the diagnostic screen.

The default builder downloads **Circle Step51.1.1** into an ignored
`.build/` directory and uses the Pi boot firmware revision specified by that
Circle release. It never downloads to, formats, or writes an SD card, never
updates GitHub, and never marks an unsuccessful build as a new release.

**Validation status:** the host tests, source generator and build/staging
failure paths have passed; the exact pinned upstream sample structure and
boot configuration have been inspected. No native Windows ARM compile or Pi
boot has been verified in the development environment. Run the following as
our first native test.

### One-time setup

Install [MSYS2](https://www.msys2.org/) on your Windows x64 PC (default
`C:\msys64`), for example from PowerShell:

```powershell
winget install --id MSYS2.MSYS2 -e
```

Open **MSYS2 UCRT64** from the Start menu and fully update its packages:

```bash
pacman -Syu
```

If asked to close the terminal, reopen MSYS2 UCRT64 and run `pacman -Syu`
again until the update finishes. Close the MSYS2 terminal afterwards. Do not
perform a database-only package refresh.

In normal PowerShell, go to the repository and run:

```powershell
cd C:\pc-mini-ipmi\github\rel\PC-Stats-Display-Pi
.\Build-Pi.ps1 -InstallDependencies -Check
.\Build-Pi.ps1
```

The first command installs the necessary MSYS2 packages and checks the toolchain.
If an existing Windows Arm GNU toolchain is on PATH, the script uses it; otherwise
it installs the MSYS2 UCRT64 ARM bare-metal compiler and binutils/newlib.
The recommended version for Circle 51.1.1 is Arm GNU Toolchain **15.2.Rel1**.
If the rolling MSYS2 compiler has a compatibility problem, use the official
[Arm Windows cross compiler](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
for `arm-none-eabi` and specify its `bin` path:

```powershell
.\Build-Pi.ps1 -InstallDependencies -Check -ArmToolchainBin 'C:\path\to\ArmToolchain\bin'
.\Build-Pi.ps1 -ArmToolchainBin 'C:\path\to\ArmToolchain\bin'
```

If MSYS2 is installed in another location, supply `-MsysRoot`. The builder
does not require WSL, Visual Studio, PlatformIO or Arduino. Avoid spaces in the
repository path if possible (some upstream Makefiles use relative paths).
MSYS2 itself provides Python 3.10+; no pip dependencies are needed.

Options:

| Option | Effect |
|---|---|
| `-InstallDependencies` | Install or check missing build dependencies with pacman after a complete MSYS2 update |
| `-Check` | Only validate the compiler and tools; no Circle clone or build |
| `-Jobs 8` | Change make parallelism (default 4) |
| `-Clean` | Rebuild Circle libraries as well as the application |
| `-VideoMode Auto` | Use EDID/automatic framebuffer resolution if fixed 1080p is unsuitable |
| `-ArmToolchainBin 'C:\...\bin'` | Use an existing Arm Windows toolchain |
| `-MsysRoot 'D:\msys64'` | Use a different MSYS2 installation |

After the first build, `.\Build-Pi.ps1` is sufficient for later changes.
The generated application is rebuilt each time; unchanged Circle libraries and
verified cached boot firmware are reused. Switching toolchains or build
configuration triggers a library clean. The driver verifies the upstream tag
and rejects modified tracked Circle sources. There is no automatic clone update.

### Preparing the MicroSD card

After **BUILD + STAGING COMPLETE**, the script prints the new folder:

```text
build/pi3b-1080p/<build-id>/sdcard/
    bootcode.bin
    start.elf
    fixup.dat
    LICENCE.broadcom
    kernel8-32.img
    config.txt
    cmdline.txt
```

Copy **only the contents of sdcard/** onto a spare, empty FAT32 MicroSD card.
The build folder also contains BUILD-INFO.json, SHA256SUMS.txt and build.log
for the source version, dependency revisions, compiler, and file digests.
These are not needed on the card. Use the latest successful build path printed
by the script, not a previous output after a failed build.

The fixed HDMI profile uses CEA group 1, mode 16 (1080p60), disables overscan,
and sets `width=1920 height=1080` on Circle's kernel command line. If the HDMI
sink cannot display this mode, build with `-VideoMode Auto` and use its separate
SD folder. This is a Pi 3B-specific configuration, not a Pi 4/5 boot image.

Connect HDMI and wired Ethernet before switching on the Pi. For the first test
connect the Pi to the same multicast-enabled LAN as the Sensor Service and
allow DHCP. The upstream TCP sample's initialization waits for networking.
The first preview is a text console, not our graphical LVGL dashboard yet.

### Linux / WSL alternative

The same Python build driver works with normal Linux tools and an ARM GNU
cross compiler on PATH (Python 3.10+). Run from the project directory:

```bash
sudo apt install git build-essential python3 curl gcc-arm-none-eabi
python3 tools/build_pi.py --check
python3 tools/build_pi.py --jobs 4
```

Use the Arm 15.2.Rel1 toolchain if the distribution compiler is incompatible.

## Testing

On a development machine, without any Pi:
```bash
cd PC-Stats-Display-Pi
./tests/run_tests.sh
```
This runs the copied portable ESP32 regression tests and new Pi-specific
model/preparation/staging tests. The driver tests simulate compile success and failure and verify actual directory generation, checksums, and cache integrity; they do not compile Circle. No ARM emulation or physical Pi use is implied.

On Pi 3B:
- Verify boot text appears, the framebuffer reports 1920 x 1080, and the display shows a DHCP IP address.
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
- `Build-Pi.ps1`: native Windows build entry point.
- `tools/`: Windows driver, safe Circle sample generator and synthetic telemetry publisher.
- `docs/PORTING.md`: architecture and roadmap.
- `docs/WINDOWS_BUILD.md`: native build details, troubleshooting and upstream references.
- `docs/SOURCE_PROVENANCE.md`: source origin and licensing considerations.

The Raspberry Pi build will use separate firmware from the ESP32 Web Flasher.
Do not upload Pi kernel images to its ESP32 flash catalog.
