# PC Stats Display Pi

**v0.1.0-preview.6 – Touch input, four-point calibration and adaptive display layouts**

A small, standalone PC statistics monitor for Raspberry Pi. This is a new
hardware platform for the existing [PC Stats Display](https://github.com/eddwatts/PC-Stats-Display),
using its existing [PC Stats Sensor Service](https://github.com/eddwatts/PC-Stats-SensorService).
It runs directly on the Raspberry Pi, not inside a Linux desktop or browser.

## Raspberry Pi 3 Model B: graphical preview

Preview 1 has been built on Windows and booted on the owner's Pi 3B with
working Ethernet telemetry and HDMI. Preview 2 has also booted successfully on that Pi with the 1080p LVGL
dashboard, live readings, working USB mouse and history navigation. Preview 3
adds Wi-Fi and persistent configuration. Preview 4 adds persistent telemetry
logging and restores the original hardware colours without requiring Linux
or a browser.

- Adaptive HDMI dashboard (1080p default) with CPU/GPU temperature and utilization,
  RAM/VRAM utilization, cable temperature/fault indicators, CPU/GPU identity,
  and live network RX/TX rates.
- Circle's USB mouse adapter and cursor, including plug-and-play polling.
  Click a metric to open its history, use the range buttons, and click Back.
- Computer list: first live PC selected automatically, eight PCs per page,
  up to 16 distinct machine IDs. Compact displays have a separate paginated computer screen.
  Click or tap a different PC to switch the display.
  Its existing graph history is preserved. The ID suffix disambiguates names.
- 10 min / 30 min / 1 h / 3 h / 6 h / 12 h line graphs without per-reading
  circles; temperature bins retain peaks, usage bins retain latest readings.
  Empty bins are gaps, never zero readings. A stale PC does not silently switch
  to a different machine or show outdated measurements as live.
- C/F toggle changes display temperatures and graph scale, not raw history.
- Independent nominal 12-hour 1 Hz histories for all discovered PCs
  (~15.8 MiB reserved in RAM for the 16 slots, with shorter/no-history fallback).
  The screen graphs remain current-boot RAM history. Preview 4 independently
  records selected machines to the SD card for later CSV export.

The existing Sensor Service multicast protocol stays unchanged:
**239.255.77.77:47777** (IPv4 UDP). Use a trusted LAN with multicast enabled;
these packets are not authenticated. Ethernet/DHCP remains the default on a fresh card. The dashboard starts before
network initialization so settings remain available even without a network. The socket receive batch is bounded, graph redraws
occur only when viewing a graph, and the mouse is serviced between batches.

## New in preview 6

Preview 5 has been compiled and booted on the owner's Pi 3B; the web interface
works. Preview 6 keeps that firmware's telemetry, web, recording and settings
formats and adds independent touch input and responsive framebuffer layouts.

### Touchscreen setup

- HDMI/USB touch: connect HDMI for the image and the panel's USB data cable
  to the Pi. Circle must recognize its touch controller as a compatible USB
  HID touchscreen. Most generic drivers that require Linux or vendor
  software are outside this preview.
- The original official Raspberry Pi 7-inch, 800x480 DSI display has an
  experimental dedicated build (see below). Raspberry Pi Touch Display 2
  and vendor GPIO/SPI panels are **not** covered by this driver.
- With a supported touchscreen detected at boot or after plugging it in,
  the first run opens a four-point calibration wizard. Tap and release each
  highlighted corner target. Raw coordinate ranges, inverted axes, and
  swapped axes are supported. Tap **Touch** on the dashboard to recalibrate.
- Calibration is specific to framebuffer dimensions and retained in two
  CRC-checked `pcstats-touch0.cfg` / `pcstats-touch1.cfg` SD files. Changing
  resolution prompts new calibration. If the SD cannot be written, the
  current calibration remains in RAM until reboot.
- The existing USB mouse and physical keyboard remain supported; touch uses
  an independent LVGL pointer. If calibration fails, repeat the four taps
  without dragging. A mouse can cancel; after 60 seconds without progress
  the wizard closes, retaining the previous mapping if available.
- On small displays, tap an SSID, country or password field to open a
  full-screen keyboard. Tap **Done** to return. On the dashboard use **PCs**
  to select a computer, and tap a reading to view its graph.

### Display modes

Build on the same Pi 3B target using any of these options:

| Build option | Resolution / behavior |
|---|---|
| No option / `-VideoMode 1080p` | Existing fixed 1920x1080 HDMI at 60 Hz |
| `-VideoMode 720p` | Fixed 1280x720 HDMI at 60 Hz |
| `-VideoMode Auto` | Automatic framebuffer and HDMI/firmware detection |
| `-VideoMode 480x272` | Request 480x272 framebuffer |
| `-VideoMode 480x320` | Request 480x320 framebuffer |
| `-VideoMode 800x480` | Request 800x480 framebuffer |
| `-VideoMode 1024x600` | Request 1024x600 framebuffer |
| `-VideoMode 1024x768` | Request 1024x768 framebuffer |
| `-VideoMode 1280x800` | Request 1280x800 framebuffer |
| `-VideoMode DSI` | Experimental original official 7-inch panel, 800x480, with legacy touch driver |

For an HDMI touch panel, start with **Auto**. The nonstandard numerical
presets request the logical framebuffer; they do not override the physical
HDMI timing selected by the display firmware. Some vendor panels need
their own timing entries in config.txt. Use their documentation, not a
forced timing guessed from the dimensions. Switching modes requires a
reboot and replacing the generated boot files, not formatting the card.

The dashboard adapts to the actual detected framebuffer (minimum 320x272).
Large landscape displays keep the wide gauge/sidebar layout. Smaller screens
use a compact dashboard, separate computer selection, larger relative controls
and a full-screen keyboard. Portrait framebuffers use two columns; at the
smallest resolutions gauges become numeric cards to keep the readings legible.
On small screens some detailed diagnostics are omitted from the dashboard;
the web interface still contains full telemetry. Display rotation itself
depends on the physical panel/firmware; this preview does not rotate HDMI
output at runtime.

The application has its own input adapter for touch. The build generator
derives a disposable mouse-only CLVGL wrapper from the pinned GPL Circle
source, preserving the existing mouse/display callbacks and replacing only
its exclusive touch registration/polling. Upstream source in the dependency
checkout is never modified. Touch reports are queued from the driver and
processed on the main task, not in the USB callback.

Host tests cover the dashboard and all setup screens at 12 framebuffer sizes,
calibration and rotated/inverted axes, save/restore, fast taps, hot-removal,
reconnection and queue overflow. **Native preview 6 compilation and physical
touch/DSI/HDMI-panel tests are still required.**

## New in preview 5

Preview 4.1 now has confirmed Wi-Fi, working mouse/virtual keyboard and
vendor colours on the Pi 3B. SD recording and a physical USB keyboard remain
hardware tests. The two-argument `CNTPDaemon("pool.ntp.org", net)` constructor
matches the pinned Circle Step51.1.1 SDK; no downstream edit is required.

### Browser dashboard

1. On the Pi open **Network → Web access**.
2. Select Enabled and enter a unique password (8–63 printable ASCII characters)
   using the existing on-screen keyboard. Select Save web settings. There is
   no restart; web settings are separate from WLAN and recording settings.
3. On another device on the same trusted LAN, browse to the Pi's IP
   address shown there, e.g. `http://192.168.1.217/`. Login is `admin`
   and the password you chose. A blank password field on a subsequent save
   keeps the existing one. Disable web access locally any time.
4. Select any discovered computer, choose a metric and view its line graph
   (10 min to 12 h). Use the independent browser C/F toggle. This does not
   change the HDMI display selection, graph history, or unit setting.
5. In SD recordings, select Browse recordings, then a machine and day.
   Download CSV converts complete CRC-checked PSR rows in your browser;
   Download PSR retains the original binary recording. Invalid CSV rows are
   reported and skipped. Previously discovered but now offline machines
   can be exported too (the machine ID is shown if its name is unavailable).

The HTTP server is **off by default**. It uses HTTP Basic authentication over
unencrypted HTTP: use a trusted local network only, never expose port 80 to
the Internet, and do not reuse a Wi-Fi or Windows password. The password is
stored as a salted PBKDF2 verifier in two checksummed slots, not plaintext.
Keep `pcstats-web0.cfg` and `pcstats-web1.cfg` private and preserve them on
updates. A RAM-only derived verifier avoids the full KDF on repeated polling.
The web dashboard is read-only; changes to logging, network and web settings
must be made locally.

One cooperative TCP task handles one connection at a time with bounded
headers, chunked internal I/O, timeouts and no SD access from the web task.
SD read requests go through a mailbox serviced only by the main task, after
recording writes; directory scanning and file reads are bounded per loop.
Downloads snapshot the committed file length; samples still in RAM will
appear after flush. A browser pauses its own live polling during the download.
The server accepts no upload/delete or arbitrary file paths. Browser graphs
show the same current-boot RAM history as the screen, not past SD days.
The actual Pi network latency, concurrent SD throughput and UI responsiveness
still need hardware testing. A slow/failing card can still delay the UI;
other browser requests may wait during a download.

## Preview 4.1 – Wi-Fi keyboard hotfix

The Network page now uses a fixed, visible five-row keyboard made from
ordinary clickable LVGL controls rather than the default keyboard widget.
Mouse or supported touchscreen users can select SSID, password or country,
then type with the on-screen keys. Shift switches to uppercase and symbols;
Space, Backspace, Clear field and Next field are provided. Passwords remain
masked. The highlighted field and typing label show the destination.

USB keyboards are discovered at boot or hot-plugged. The setup page reports
whether a keyboard was detected; type into the highlighted field, using
Tab/Return to switch fields and Backspace to delete. Save & restart is still
an explicit button. Only the Network page accepts physical keyboard text.
No typed keys or credentials are logged to serial. The generated cmdline
includes `keymap=UK` (change to `keymap=US`, or another supported Circle map,
in cmdline.txt for a different physical keyboard). The on-screen layout is
independent of that file.

The pointer/keyboard implementation has passed host tests, including full
ASCII entry, hot-plug/removal, field bounds and password masking configuration.
Physical Pi keyboard and touchscreen testing remain required.

## New in preview 3

- **Network** opens a mouse-operated settings screen, with Auto, Ethernet and
  Wi-Fi modes, network scanning, manual SSID entry, a full on-screen keyboard
  and a masked WPA2 password field. Open networks are also supported.
- Auto prefers wired Ethernet at boot; if no wired link is detected and a
  saved WLAN exists, it attempts Wi-Fi. Only one interface runs IP networking
  at a time. Save & restart applies network changes; live Ethernet/Wi-Fi
  failover is not implemented.
- The dashboard remains usable while waiting for DHCP or multicast. Recover
  from incorrect Wi-Fi settings using the Network menu.
- Saves Celsius/Fahrenheit and your explicitly selected computer's machine ID
  on the SD card. A missing preferred PC is not overwritten by a fallback PC.
- Two checksummed settings slots allow recovery from an interrupted settings
  write; settings are written only when changed (or on explicit Save).
- Pi 3B is a 2.4 GHz Wi-Fi target. Use WPA2-Personal or an open network;
  WPA3-only and enterprise authentication are not supported in this preview.

### Connecting to Wi-Fi

1. Start with a successful preview 3 SD build, including the **firmware/**
   folder. On first boot Ethernet is the default.
2. Open **Network**, confirm your country code (GB by default) and click Scan.
   Choose your SSID from the results or type it manually for a hidden network.
3. Select WPA2 and enter the password using the on-screen keyboard (or choose
   Open for an open network). Select **Wi-Fi** for the initial test, even if
   Ethernet remains connected, then choose **Save & restart**.
4. Wait for a Wi-Fi IP address and the PC list. Verify readings and graphs.
   If association fails, return to Network and correct the settings.
5. After a successful test, try Auto both with and without Ethernet connected
   at boot. To scan again while Wi-Fi is active, first select Ethernet, save
   and restart; the scanner and active supplicant cannot share the scan queue.
   Manual SSID entry remains available while connected.

Settings files are `pcstats0.cfg`, `pcstats1.cfg` and
`wpa_supplicant.conf` at the SD root. The original Wi-Fi passphrase is not
saved; the derived WPA2 key is a usable network credential. Keep the SD card
and backups private, do not commit or share these files, and do not assume
Forget securely erases old SD sectors. Preserve settings when updating.
Use a reliable Pi power supply for tests involving SD writes.

## New in preview 4

### Vendor colours

The CPU temperature, CPU load and RAM gauges/graphs use the CPU vendor's
colour. GPU temperature, GPU load and VRAM use the GPU vendor. The colour
changes when you select a different computer. The Intel, AMD and NVIDIA
colours exactly match the original ESP32 display. Qualcomm/Snapdragon/Adreno
names received with an unknown vendor ID are recognized without changing
the existing service protocol.

| Hardware | Colour | Hex |
|---|---|---|
| Intel | Blue | #409CFF |
| AMD | Red | #F06464 |
| NVIDIA | Green | #76CF45 |
| Qualcomm / Adreno | Gold | #E4B84D |
| Unknown | Slate grey | #8797AA |

Cable temperature probes keep their independent amber colour. Fault text
remains visible. Missing measurements remain gaps, never zero values.

### SD recording

The **Logging** screen controls recording independently from the currently
displayed computer. Default: **Displayed PC**, 30 UTC days. Select Off,
Displayed PC, Selected PCs (up to eight machine IDs) or All PCs (up to 16).
Retention choices are 1, 7, 14, 30, 60 or 90 days. Save applies immediately,
without a restart. **Flush now** requests a write of all pending buffers.
The panel reports buffered, saved, dropped, errors, expired and clock status.
The ordinary live graphs remain independent, current-boot 12-hour RAM rings;
older SD logs are not yet reloaded into the local graph.

- Independent per-machine queues record at most one normal sample per second,
  retain sender session/sequence, PC name, eight metrics, faults and network
  rates, and capture telemetry loss/resume and cable fault changes.
- Flush after 60 seconds or immediately on a fault transition or a six-second
  telemetry timeout. A network-settings restart first requests a flush;
  if pending data cannot be written, restart is cancelled after five seconds
  (the settings have already been saved). Power loss cannot guarantee a flush.
- Maximum 3.2 KB per write step, with bounded RAM and retry backoff on failure.
  Short final writes recover on the next append; CRC protects the records.
  A full or failing card can still lose data; the drop/error counters indicate
  this. Do not remove the SD card while the Pi is powered.
- The Pi starts Circle's background NTP daemon after networking is ready.
  The pinned SDK uses pool.ntp.org as the NTP server. Sender UTC
  timestamps take precedence; valid Pi UTC is used otherwise. Without either,
  an undated record is retained rather than inventing a timestamp.
- Dated logs are pruned only with valid Pi UTC and only within the application
  log directory. Reducing retention deletes older recognized files while
  recording is enabled. If NTP is unavailable, dated pruning waits; undated
  files are never automatically removed. Each machine/day file is capped at
  16 MiB, including the undated file. Copy/delete undated files manually with
  the Pi powered off. A clock or disk error can limit retention.
- A normal row is 100 bytes, about 8.64 MB/day or 259 MB/30 days per PC at 1 Hz,
  plus event rows and filesystem overhead. Recording all 16 PCs for 30 days
  needs roughly 4.15 GB plus free space and overhead.

The settings are held in two checksummed `pcstats-rec0.cfg` and
`pcstats-rec1.cfg` files. These are separate from the preview 3 network
configuration. Logs live at `pcstats-log/<machine-id>/D<UTC-day>.psr`
(or `undated.psr`). Do not commit private logs or settings to GitHub.

### Exporting CSV on Windows

For a clean export, select Off and Save in Logging, use **Flush now**, and
wait for Buffered to reach zero (check errors). Power the Pi off, then insert
the SD card into the PC. Enable recording again afterwards. Replace E: with its actual drive:

```powershell
cd C:\pc-mini-ipmi\github\rel\PC-Stats-Display-Pi
.\Export-PCStatsPiCsv.ps1 -SdRoot 'E:\'
```

The read-only exporter creates one CSV per machine ID, including historical
friendly name, UTC timestamp and source, session/sequence, measurements in
Celsius, and telemetry/fault events. A torn or corrupt row is skipped and
reported; valid rows are still exported. Output is not written back to the
recording directory. An existing CSV is not overwritten. Use a new output
folder for another export. `-OutDir` and `-Machine` are optional.

## Building on Windows

The first hardware target is Pi 3B, 32-bit Circle (optimized Cortex-A53),
Ethernet/WLAN DHCP and 1920 x 1080 HDMI at 60 Hz. The firmware reports the
actual framebuffer dimensions on the diagnostic screen.

The default builder downloads **Circle Step51.1.1** into an ignored
`.build/` directory and uses the Pi boot firmware revision specified by that
Circle release. It never downloads to, formats, or writes an SD card, never
updates GitHub, and never marks an unsuccessful build as a new release.

**Validation status:** preview 2 HDMI, mouse and wired multicast, preview 4.1
Wi-Fi, virtual keyboard and colours, and preview 5 native build and web
interface are confirmed by the owner. Host regressions cover existing
recording, CSV, web, configuration, and preview 6 input/layout logic. Native
preview 6 compilation and physical multi-resolution/touch verification are
pending. No preview 6 binary is supplied. Do not publish incomplete builds.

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
| `-VideoMode 720p` | Fixed 1280x720 HDMI |
| `-VideoMode 800x480` (or other profile above) | Request smaller framebuffer |
| `-VideoMode DSI` | Experimental original official DSI panel |
| `-ArmToolchainBin 'C:\...\bin'` | Use an existing Arm Windows toolchain |
| `-MsysRoot 'D:\msys64'` | Use a different MSYS2 installation |

After the first build, `.\Build-Pi.ps1` is sufficient for later changes.
The first preview 3 or later build fetches the exact LVGL and WPA supplicant submodule
revisions pinned by Circle, enables 28/32/40/48-point Montserrat fonts, and
builds LVGL, SD/FatFs, WLAN and WPA supplicant libraries. It also obtains the
Pi 3B WLAN firmware from the pinned Circle firmware recipe. The configuration change automatically
cleans prior Circle library objects. The generated application is rebuilt each
time; unchanged Circle/LVGL libraries and verified cached boot firmware are
reused. Switching toolchains or build configuration triggers a library clean. The driver verifies the upstream tag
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
    firmware/
        brcmfmac43430-sdio.bin
        brcmfmac43430-sdio.txt
        brcmfmac43430-sdio.clm_blob
```

Copy **all contents of sdcard/** (including the firmware directory) onto a
FAT32 MicroSD card. For an existing Pi Stats card, replace the staged files
and keep the private settings files (including the new touch calibration slots)
and pcstats-log/ directory; do not format just to upgrade.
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
allow DHCP. Preview 3 brings up networking after the user interface.
Connect a standard USB mouse before boot for the initial test.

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
model, graph, UI test-double, preparation and staging tests. The driver tests simulate compile success and failure and verify actual directory generation, checksums, and cache integrity; they do not compile Circle. No ARM emulation or physical Pi use is implied.

On Pi 3B:
- Verify the graphical dashboard appears at 1920 x 1080 with an Ethernet DHCP IP.
- Boot without Ethernet and verify Network settings remain usable.
- Test scan, masked keyboard (all five rows visible), WPA2 Wi-Fi, DHCP, and multicast.
- Test a USB keyboard connected before boot and hot-plugged afterward.
  Select a field, type symbols, use Backspace/Tab, and check the connected label.
- Reboot and verify the network selection, C/F setting and preferred PC survive.
- Check a wrong password can be corrected without editing SD files.
- Test Ethernet mode and Auto at boot with and without a wired link.
- Check AMD/Intel CPU and NVIDIA/AMD/Intel GPU colours across both gauges and lines.
- Open Logging, monitor the 60-second flush, stop a sensor service and check
  the loss event and immediate flush; resume the service.
- Record two PCs in All mode, verify that changing the displayed PC does not
  alter their recordings. Repeat with Selected PCs and Off.
- Check NTP status and export CSV from the card; verify timestamps, samples,
  fault transitions and machine IDs. Restart and check settings persist.
- Move a wired USB mouse and click a metric, a graph range, Back, and C/F.
- Test disconnecting and reconnecting the mouse after the initial boot test.
- Confirm no clipped buttons/text and no console log text overwrites the GUI.
- Verify the Sensor Service friendly name and readings match the ESP32 display.
- With two PCs running the service, both should appear. Click between them
  and verify each PC keeps its own graph history. Test Previous/Next if there
  are more than eight PCs.
- Stop telemetry from the selected PC; it should become stale in about six
  seconds (plus up to one display refresh), without switching to another PC.
- Restart that service; it should reconnect to the selected machine by ID.
- Leave it running for 15 minutes; packets/history should increase without
  requiring a keyboard or mouse or losing the selected device; move the mouse
  over the graph and check telemetry still updates.
- Report any blank screen, DHCP failure, compile errors, missing multicast or
  unexpected packet counters.

If no Windows sender is convenient, a synthetic local multicast publisher is
provided; run `python3 tools/send_test_telemetry.py` on a separate PC on the same LAN.
It creates a new temporary test identity and exits on Ctrl+C. It does not change
your service or system configuration.

## Project layout

- `core/`: portable source copied from PC Stats Display v0.6.4-preview.6, plus the Pi model.
- `circle-app/`: bare-metal LVGL dashboard, WLAN, mouse, UDP and SD recording adapter.
- `reference/esp32-ui/`: original ESP32 LVGL dashboard and history graph; reference only, not compiled.
- `tests/`: portable regression and scaffold tests.
- `Build-Pi.ps1`: native Windows build entry point.
- `tools/`: Windows driver, safe Circle sample generator and synthetic telemetry publisher.
- `docs/PORTING.md`: architecture and roadmap.
- `docs/WINDOWS_BUILD.md`: native build details, troubleshooting and upstream references.
- `docs/SOURCE_PROVENANCE.md`: source origin and licensing considerations.

The Raspberry Pi build will use separate firmware from the ESP32 Web Flasher.
Do not upload Pi kernel images to its ESP32 flash catalog.
