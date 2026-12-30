# Windows build design and troubleshooting

See the main README for installation and build commands. The Windows PowerShell
wrapper uses MSYS2's native Windows toolchain (or your installed Arm GNU Windows
toolchain) and GNU Make through a Bash shim. The shared Python build driver
uses explicit subprocess exit-code checks and validates all boot files before
creating a new output folder. The application is compiled with the original
Circle Step51.1.1 TCP sample Makefile, generated under the ignored dependency
checkout. Original sample files are not modified. Preview 3 and later initialize the pinned LVGL and WLAN hostap submodules, verifies
their gitlinks and tracked source state, generates the LVGL font configuration,
and builds the SD, FatFs, LVGL, WLAN and WPA supplicant addons. The generated
app uses the upstream WLAN sample link order plus LVGL and input libraries.
The build manifest records the dependency revisions and LVGL config SHA-256.

## Build inputs

- Circle tag: Step51.1.1
- Pi firmware commit (from its boot Makefile): 0641c5bf25d185d5bf25d8dcafd1da6dc8fdbf68
- Circle configuration: AARCH=32, RASPPI=3, PREFIX=arm-none-eabi-
- LVGL 9.4-compatible addon, USB mouse plug-and-play, 16-bit framebuffer.
- Pinned WPA supplicant hostap gitlink: 966cab4a3bc958e7ff304a46d91a6172a1bfecaf.
- Pi 3B WLAN firmware recipe revision: c9d3ae6584ab79d19a4f94ccf701e888f9f87a53.
- WLAN resources staged in firmware/: brcmfmac43430-sdio.bin, .txt, .clm_blob.
- Target: Pi 3 Model B, Ethernet/WLAN, 1080p HDMI by default. Preview 6 also
  stages Auto, 720p and smaller framebuffer profiles, plus experimental DSI.
- USB touchscreen first detected: four-point calibration; choose Touch to redo.
  Use Auto for HDMI/USB touch panels, or DSI only for the original official
  7-inch panel. Physical touch and non-default HDMI timings are unverified.
- Required boot files: bootcode.bin, start.elf, fixup.dat, plus Broadcom licence.
- Files are fetched using TLS from the pinned GitHub firmware revision. Cache
  hashes and output SHA-256 sums detect subsequent local changes; they are not
  independent upstream signature verification.
- The builder only downloads dependencies and stages files locally. There is
  no flashing, card formatting, release tagging or publish step.

## Troubleshooting

- Missing MSYS2: install from msys2.org as instructed, or set -MsysRoot.
- Missing compiler: run -InstallDependencies after a full pacman update.
  Prefer the Arm 15.2.Rel1 official compiler if Circle rejects the newer
  rolling MSYS2 GCC release.
- Wrong target: supply the AArch32 arm-none-eabi compiler, not aarch64-none-elf
  or a Windows-native desktop compiler.
- Build stops: paste the actual first compiler error, not only the last
  PowerShell exception. Logs are in .build/logs.
- Missing/invalid boot files: ensure GitHub is reachable through your Windows
  internet connection; do not disable TLS verification.
- No image: verify FAT32 and the six boot assets plus licence are at the root
  (rather than inside an sdcard subdirectory); connect HDMI before power.
  Try -VideoMode Auto if necessary.
- LVGL compile fails: check the first compiler error in .build/logs. Verify
  the pinned submodule downloaded; do not manually replace it with LVGL master.
  If necessary retry with -Clean. The preview 1 SD image remains a rollback.
- Touch does not respond: check the USB data cable and Circle touchscreen
  compatibility. Native USB HID or the original DSI driver is needed. Try a
  mouse, tap Touch to recalibrate, or use Auto. If using a vendor HDMI panel,
  consult its documented timing requirements.
- Mouse does not respond: try a simple cabled USB mouse connected before power;
  report whether the cursor is absent or stationary, and try reconnecting.
- No network: verify selected mode, network link/association, DHCP server and
  router lease. The dashboard should still be usable. Keep multicast permitted.
- Wi-Fi keyboard: large layouts use the always-visible keyboard; compact
  layouts open a full-screen keyboard when the field is tapped. The app
  connects Circle cooked USB keyboard events to the active text field.
  Check the connected indicator and `keymap=UK` in cmdline.txt; try a basic
  USB keyboard or the on-screen keys.
- No Wi-Fi networks: verify firmware/ exists on SD (three matching files),
  country code and a 2.4 GHz network. Use Ethernet mode to scan before
  starting the Wi-Fi supplicant.
- Never include private pcstats0.cfg, pcstats1.cfg, wpa_supplicant.conf,
  pcstats-rec0.cfg, pcstats-rec1.cfg, pcstats-web0.cfg, pcstats-web1.cfg or pcstats-log/ in shared build output
  or Git commits. Preserve them when replacing boot files. Also keep
  pcstats-touch0.cfg and pcstats-touch1.cfg to retain calibration.
- Recording errors: check card free space and reliable power. Use Logging to
  check pending/dropped/error counts. Copy the card only with power off.
- If NTP is blocked, sender UTC still works; retention is paused until a valid
  Pi clock is available. pool.ntp.org is used for NTP (two-argument Step51.1.1 API).
- Web dashboard: enable it in Network → Web access, save an 8–63 character
  password, browse to the Pi IP using HTTP, and sign in as admin. Test only
  on a trusted LAN.
- No PCs: verify Windows Sensor Service multicast is enabled and that the
  service is sending to 239.255.77.77:47777. Try the synthetic sender if needed.

## Upstream references

- https://github.com/rsta2/circle/blob/Step51.1.1/addon/lvgl/lvgl.cpp
- https://github.com/rsta2/circle/blob/Step51.1.1/include/circle/usb/usbkeyboard.h

- https://circle-rpi.readthedocs.io/en/51.1/basic-system-services/time.html
- https://circle-rpi.readthedocs.io/en/51.1/subsystems/tcp-ip-networking.html

- https://github.com/rsta2/circle/tree/Step51.1.1/addon/wlan
- https://github.com/rsta2/circle/tree/Step51.1.1/addon/wlan/sample/hello_wlan
- https://github.com/rsta2/circle/tree/Step51.1.1/addon/wlan/firmware

- https://github.com/rsta2/circle/tree/Step51.1.1/addon/lvgl
- https://github.com/lvgl/lvgl/blob/v9.4.0/src/widgets/chart/lv_chart.h
- https://github.com/rsta2/circle/blob/Step51.1.1/doc/windows-build.txt
- https://github.com/rsta2/circle/blob/Step51.1.1/sample/20-tcpsimple/kernel.cpp
- https://github.com/rsta2/circle/blob/Step51.1.1/sample/20-tcpsimple/kernel.h
- https://github.com/rsta2/circle/blob/Step51.1.1/sample/20-tcpsimple/Makefile
- https://github.com/rsta2/circle/blob/Step51.1.1/boot/Makefile
- https://github.com/rsta2/circle/blob/Step51.1.1/boot/config32.txt
- https://github.com/rsta2/circle/blob/Step51.1.1/doc/cmdline.txt
- https://www.raspberrypi.com/documentation/computers/legacy_config_txt.html
- https://www.msys2.org/docs/updating/
