# Porting plan

## Architecture

Keep the data protocol and runtime model platform-independent.

| Existing ESP32 component | Pi equivalent / plan |
|---|---|
| UDP multicast parser, machine-ID directory, timeout | Reused as-is in preview 1 |
| millis(), online/idle handling | Circle coarse timer, 10 ms granularity |
| 12-hour history, graph bins, temperatures / C-F | Reused portable modules; only ring active in preview 1 |
| Fixed 480 x 272 LVGL dashboard | Adapt to scalable layout in preview 2; preserve graph behavior |
| Arduino WiFi / lwIP sockets | Circle Ethernet + CNetSubSystem/CSocket; WLAN driver and WPA supplicant later |
| ESP32 touch controllers | Circle USB mouse / supported touchscreen via LVGL |
| PSRAM heap | Pi RAM; no need for ESP32 PSRAM workaround |
| ESP32 persistent flash / SD APIs | Circle FatFs; adapt writer behind platform storage interface |
| ESP32 web server | Circle HTTP adapter, then reuse web JSON and assets |
| NVS settings | Small versioned config on FAT partition |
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
| Pi 3 Model B (first test) | AArch32 RASPPI=3, kernel8-32.img | Built-in wired Ethernet, DHCP |
| Pi Zero 2 W | AArch32 RASPPI=3, kernel8-32.img | Integrated 2.4 GHz WLAN; separate validation |
| Pi Zero W | AArch32 RASPPI=1, kernel.img | Integrated 2.4 GHz WLAN; separate lower-performance build |
| Pi 2 | AArch32 RASPPI=2, kernel7.img | Ethernet |
| Pi 4 | AArch32 RASPPI=4 or AArch64 | Ethernet/WLAN; separate boot files/build |
| Pi 5 | AArch64 only | Separate build; supported display/input drivers must be tested |

Verify the exact WLAN hardware revision; upstream notes uncertainty on WLAN
for a newer Zero 2 W revision. Pi Zero W and Zero 2 W require a mini-HDMI
adapter and a USB OTG adapter or hub for a mouse.

## Preview roadmap

1. **Boot, wired HDMI diagnostics, multicast (this source preview).**
   Test timeouts, names, rates, cable alerts and stability on Pi 3B. Establish
   a reproducible cross build; do not provide an unverified binary.
2. **Graphical local UI:** Circle LVGL addon (check its pinned LVGL API against
   PC Stats Display's LVGL 9.6), USB mouse, official touchscreen where
   supported, scalable 480p/720p/1080p layout, selectable PC list, graph
   navigation, C/F setting. Use framebuffer resolution rather than hardcoding
   480x272. Fit UI to a TV viewing distance; test mouse pointer. Persist last
   viewed machine by ID when settings storage is introduced.
3. **WLAN and configuration:** Circle WLAN + WPA supplicant, scan/list networks
   and masked password entry, pending versus associated states, DHCP
   and reconnect, with Ethernet preferred if present (avoid same-LAN double
   reception). Test Pi Zero 2 W then original Zero W. Pi WLAN needs its
   supported firmware/configuration and may depend on board revision.
4. **Recording:** FatFs SD-backed per-machine recordings, 12-hour in-memory
   graph windows, configurable retention (30 days as current default), CSV
   export, buffer writes for 60 seconds and emergency flush on 6-second
   telemetry loss / faults, and robust restart handling. Use small bounded
   write batches and give display/network tasks timely scheduler opportunities.
   Use source UTC anchors and NTP on Pi as appropriate. No claim that a power
   cut reliably permits an emergency flush.
5. **Web access and release:** port the existing graph web model, password
   settings, logs; keep the network dashboard responsive with bounded
   requests; test overnight and on all supported board variants. Boot image
   staging and checksums separate from ESP32 Web Flasher.

LVGL makes the eventual screen portable, but the original UI uses hardcoded
480x272 coordinates and millis(); it needs responsive layout and a platform
clock. A 1920x1080 RGB565 framebuffer is about 4 MiB; a 1280x720 one about
1.76 MiB, so begin with 720p on Zero-class boards and test redraw performance.
At 1 Hz a 12-hour history ring is 43,201 entries * 24 bytes = 1,036,824 bytes;
16 independent rings would be around 15.8 MiB. There is room to explore
all-PC history on 512 MiB devices, but avoid allocating it before required.

## References

- [Circle source and supported models](https://github.com/rsta2/circle)
- [Circle TCP/IP networking and WLAN](https://circle-rpi.readthedocs.io/en/latest/subsystems/tcp-ip-networking.html)
- [Circle boot preparation](https://github.com/rsta2/circle/blob/master/boot/README)
- [Circle LVGL addon](https://github.com/rsta2/circle/tree/master/addon/lvgl)
- [Circle documentation](https://circle-rpi.readthedocs.io/)
