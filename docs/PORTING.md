# Porting plan

## Architecture

Keep the data protocol and runtime model platform-independent.

| Existing ESP32 component | Pi equivalent / plan |
|---|---|
| UDP multicast parser, machine-ID directory, timeout | Reused as-is in preview 1 |
| millis(), online/idle handling | Circle coarse timer, 10 ms granularity |
| 12-hour history, graph bins, temperatures / C-F | Reused portable modules; preview 2 uses an independent ring per machine |
| Fixed 480 x 272 LVGL dashboard | Scalable LVGL dashboard confirmed on Pi 3B in preview 2 |
| Arduino WiFi / lwIP sockets | Circle Ethernet + CNetSubSystem/CSocket; preview 3 WLAN driver and WPA supplicant |
| ESP32 touch controllers | Circle USB mouse / supported touchscreen via LVGL |
| PSRAM heap | Pi RAM; no need for ESP32 PSRAM workaround |
| ESP32 persistent flash / SD APIs | Preview 4: Circle FatFs, independent per-machine buffered CRC records |
| ESP32 web server | Circle HTTP adapter, then reuse web JSON and assets |
| NVS settings | Preview 3: two checksummed configuration slots on FAT partition |
| ESP32 USB CDC/HID | Not required for the wireless Pi monitor; keep multicast as first transport |
| ESP32 firmware flasher | Pi kernel image + boot SD; safe update flow to be designed separately |

Do not convert Arduino main.cpp wholesale. Use the shared data modules and
replace only the platform adapters. Consider extracting a common display-core
repository after both projects build reliably; do not create a fourth fork of
the protocol.

## Board support and targets

Circle itself lists Pi 1, Zero, Zero W, Pi 2, 3, 4 and 5 variants. That is
library support, not yet validation of this application.

| Board | Proposed Circle target | Networking plan |
|---|---|---|
| Pi 3 Model B (first test) | AArch32 RASPPI=3, kernel8-32.img | Built-in wired Ethernet + 2.4 GHz WLAN, DHCP |
| Pi Zero 2 W | AArch32 RASPPI=3, kernel8-32.img | Integrated 2.4 GHz WLAN; separate validation |
| Pi Zero W | AArch32 RASPPI=1, kernel.img | Integrated 2.4 GHz WLAN; separate lower-performance build |
| Pi 2 | AArch32 RASPPI=2, kernel7.img | Ethernet |
| Pi 4 | AArch32 RASPPI=4 or AArch64 | Ethernet/WLAN; separate boot files/build |
| Pi 5 | AArch64 only | Separate build; supported display/input drivers must be tested |

Verify the exact WLAN hardware revision; upstream notes uncertainty on WLAN
for a newer Zero 2 W revision. Pi Zero W and Zero 2 W require a mini-HDMI
adapter and a USB OTG adapter or hub for a mouse.

## Preview roadmap

1. **Boot, wired HDMI diagnostics, multicast (preview 1 boot confirmed).**
   Test timeouts, names, rates, cable alerts and stability on Pi 3B. Establish
   a reproducible cross build; do not provide an unverified binary.
2. **Graphical local UI (preview 2 boot and mouse confirmed):** Circle LVGL addon (check its pinned LVGL API against
   PC Stats Display's LVGL 9.6), USB mouse, scalable layout, selectable PC list, graph navigation and C/F
   toggle implemented for the 1080p test. Lower resolutions and touchscreens
   remain future hardware validation targets. Use framebuffer resolution rather than hardcoding
   480x272. Fit UI to a TV viewing distance; test mouse pointer. Persist last
   viewed machine by ID when settings storage is introduced.
3. **WLAN and configuration (preview 4.1 Wi-Fi and virtual keyboard confirmed):** Circle WLAN
   + WPA supplicant, scan/list networks and masked password entry, association
   and DHCP, reconnect, saved settings (mode, country, WLAN credential, C/F
   and preferred machine ID). Auto prefers Ethernet at boot. Circle uses a
   single networking subsystem, so mode changes require a restart and scanning
   is disabled during active WLAN operation. First test on Pi 3B; Zero 2 W and
   original Zero W remain separate build/hardware targets. WLAN depends on
   board revision and firmware. No persistent telemetry recording yet.
4. **Recording (preview 4 native build; SD hardware verification pending):**
   FatFs per-machine daily recordings (CRC-protected 100-byte rows),
   configurable retention, read-only Windows CSV exporter, 60-second
   buffer and emergency flush on telemetry loss/fault changes.
   Preserve receiver uptime, sender session/sequence and UTC source.
   Circle's cooperative NTP daemon supplies a fallback clock and retention
   reference. Only bounded writes/maintenance per loop; card latency can
   still affect responsiveness. Live graph windows remain 12-hour RAM rings.
   Vendor colours follow the original ESP32 palette plus Qualcomm gold.
   Loading historical SD data back into the live graph remains future work.
5. **Web access (preview 5 native build and web dashboard confirmed):** password-protected read-only HTTP dashboard,
   independent browser PC/graph selection, CRC-checked CSV and PSR downloads.
   Separate cooperative network task; SD requests serviced after recorder writes.
   Test overnight and on supported boards; physical web/SD concurrency
   tests pending. Boot image staging and checksums
   remain separate from ESP32 Web Flasher.
6. **Touch and adaptive layout (preview 6 source):** preserve Circle's mouse
   and display glue, independent IRQ-safe USB touch adapter, optional original
   Pi 3B official DSI driver, four-point calibration stored on SD, compact
   menus/keyboard and landscape/portrait layouts. Native build and physical
   panel tests still pending. Pi Zero 2 W and other Pi targets remain future
   builds, not validated by these host layout tests.

LVGL makes the eventual screen portable, but the original UI uses hardcoded
480x272 coordinates and millis(); it needs responsive layout and a platform
clock. A 1920x1080 RGB565 framebuffer is about 4 MiB; a 1280x720 one about
1.76 MiB, so begin with 720p on Zero-class boards and test redraw performance.
At 1 Hz a 12-hour history ring is 43,201 entries * 24 bytes = 1,036,824 bytes;
16 independent rings use about 15.8 MiB in preview 2. Allocation is from heap
with shorter-history and no-history fallbacks; RAM is not written to the SD card.

## References

- [Circle source and supported models](https://github.com/rsta2/circle)
- [Circle TCP/IP networking and WLAN](https://circle-rpi.readthedocs.io/en/latest/subsystems/tcp-ip-networking.html)
- [Circle boot preparation](https://github.com/rsta2/circle/blob/master/boot/README)
- [Circle LVGL addon](https://github.com/rsta2/circle/tree/master/addon/lvgl)
- [Circle documentation](https://circle-rpi.readthedocs.io/)
