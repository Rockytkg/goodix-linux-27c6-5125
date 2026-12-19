# Goodix 27c6:5125 fingerprint driver for Linux

[简体中文](README.md) · English · [Firmware notes](firmware/README.en.md)

This driver lets fprintd capture fingerprints over USB and match them locally with SIGFM. It requires Linux with systemd and udev. Installation switches fprintd to a private build of libfprint that **supports only 27c6:5125**. Other fingerprint readers on the same computer may become unavailable through fprintd.

> **Keep password login enabled.** Device initialization may write firmware and pairing data, which can affect fingerprint use on dual-boot systems. Keep the device powered. Uninstalling the driver does not roll back firmware.

## Check the device and dependencies

Install GNU Make and usbutils, then run these commands from the repository root.

```sh
lsusb -d 27c6:5125
make deps
```

If lsusb prints nothing, check the USB ID and the fingerprint reader settings in your BIOS before continuing. `make deps` reads `/etc/os-release` and prints a package installation command. Review the package names and run the command yourself.

- **Arch Linux** — Run `sudo pacman -Syu` first. Install glib2-devel for glib-mkenums.
- **Debian / Ubuntu** — Run `sudo apt update` first. Ubuntu may require the universe repository.
- **Fedora** — Some releases provide zlib-devel through zlib-ng-compat-devel.
- **RHEL / Rocky / AlmaLinux** — You may need CodeReady Builder or CRB plus EPEL. Check availability with `dnf info mbedtls-devel opencv-devel libgusb-devel`.

These package hints have not been tested on every release. For a manual setup, install C11 and C++17 compilers, Meson ≥ 0.60, Ninja, pkg-config, fprintd and development packages for GLib, GUsb, libusb, OpenCV ≥ 4.5, mbed TLS, OpenSSL and zlib.

## Build and install

Build and run the offline tests as a regular user. Install only after both steps succeed.

```sh
make
make check
sudo make install
```

Installation reloads udev rules and restarts fprintd. The system library stays in place. The default installation writes three files.

- `/usr/local/lib/goodix-5125/libfprint-2.so.2`
- `/etc/systemd/system/fprintd.service.d/90-goodix-5125.conf`
- `/etc/udev/rules.d/70-goodix-5125.rules`

## Enroll and verify

Run these commands as the user who will sign in. Lift your finger fully between touches and vary its position slightly.

```sh
fprintd-enroll
fprintd-verify
```

Once verification succeeds, follow your distribution’s instructions for login authentication. The installer leaves PAM unchanged. This build uses SIGFM templates and cannot import NBIS templates.

## Troubleshooting

- **No device found** — Close any diagnostic tool using the reader. Run `systemctl cat fprintd.service` and look for 90-goodix-5125.conf.
- **Repeated enrollment retries** — Clean the sensor and hold your finger still during each touch. Read the current boot log with `journalctl -b -u fprintd.service --no-pager`.

When [reporting an issue](https://github.com/Rockytkg/goodix-linux-27c6-5125/issues), include your distribution and release, USB ID, firmware version if known, reproduction steps and redacted errors. Omit usernames, fingerprint images, templates, pairing keys and raw captures.

## Uninstall

```sh
sudo make uninstall
```

This removes the three installed files and restarts fprintd. Saved fingerprints remain on disk. The system driver may be unable to read SIGFM templates.

## Development and packaging

- `make clean-driver` and `make clean-tests` remove the respective build outputs.
- `make clean` removes all build outputs and legacy CLI artifacts. `make rebuild` cleans first and builds the default driver.
- `make install DESTDIR="$PWD/pkg"` stages files under `pkg/` and skips service operations.

## Credits and licensing

Most original code uses [GPL-2.0-or-later](LICENSE). The driver adapter uses LGPL-2.1-or-later. This repository includes a device-specific subset of [libfprint and SIGFM](https://github.com/goodix-fp-linux-dev/libfprint/tree/7ebe0c809b4d1df3400e84299a4ec4acdea84590). See [COPYING](licenses/libfprint/COPYING) and individual source headers. The device implementation draws on [sorguido/goodix-27c6-5125](https://github.com/sorguido/goodix-27c6-5125). The [vendor firmware and its embedded copy](firmware/README.en.md) fall outside these open-source licenses.
