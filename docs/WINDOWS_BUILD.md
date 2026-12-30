# Windows build design and troubleshooting

See the main README for installation and build commands. The Windows PowerShell
wrapper uses MSYS2's native Windows toolchain (or your installed Arm GNU Windows
toolchain) and GNU Make through a Bash shim. The shared Python build driver
uses explicit subprocess exit-code checks and validates all boot files before
creating a new output folder. The application is compiled with the original
Circle Step51.1.1 TCP sample Makefile, generated under the ignored dependency
checkout. Original sample files are not modified.

## Build inputs

- Circle tag: Step51.1.1
- Pi firmware commit (from its boot Makefile): 0641c5bf25d185d5bf25d8dcafd1da6dc8fdbf68
- Circle configuration: AARCH=32, RASPPI=3, PREFIX=arm-none-eabi-
- Target: Pi 3 Model B, Ethernet, 1080p HDMI by default.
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
- No network: the inherited Circle DHCP initialization needs a wired link and
  DHCP server. Verify the Pi network activity and router lease. Keep multicast
  permitted on the same LAN.
- No PCs: verify Windows Sensor Service multicast is enabled and that the
  service is sending to 239.255.77.77:47777. Try the synthetic sender if needed.

## Upstream references

- https://github.com/rsta2/circle/blob/Step51.1.1/doc/windows-build.txt
- https://github.com/rsta2/circle/blob/Step51.1.1/sample/20-tcpsimple/kernel.cpp
- https://github.com/rsta2/circle/blob/Step51.1.1/sample/20-tcpsimple/kernel.h
- https://github.com/rsta2/circle/blob/Step51.1.1/sample/20-tcpsimple/Makefile
- https://github.com/rsta2/circle/blob/Step51.1.1/boot/Makefile
- https://github.com/rsta2/circle/blob/Step51.1.1/boot/config32.txt
- https://github.com/rsta2/circle/blob/Step51.1.1/doc/cmdline.txt
- https://www.raspberrypi.com/documentation/computers/legacy_config_txt.html
- https://www.msys2.org/docs/updating/
