# Linux 7.2 + Alpine on the Lenovo Tab M7 (TB-7305X)

Replace Android on the **Lenovo Tab M7 TB-7305X** (MediaTek MT8765WB, MT6739 family) with a recent
kernel and a small [Alpine Linux](https://alpinelinux.org) system.

**→ [Step-by-step guide: build and install](docs/INSTALL.md)**

This repository has the kernel patches, the kernel configuration and the scripts that build
everything from source. The result is a minimal text system: Wi-Fi, Bluetooth, SSH and a console on the screen.
There is no desktop.

> ⚠️ **At your own risk.** Installing erases Android's user data, and a mistake can make the tablet
> unusable. Make the full backup in the guide before you flash anything. It was developed and tested
> on **one** tablet, the TB-7305X with firmware `TB-7305X_S100100_221219_ROW` (Android 9). Other Tab
> M7 models (such as TB-7305F or TB-7306) can have different hardware: **do not use it there**.

## What works

| Part | Status |
|---|---|
| Display (600×1024), backlight | ✅ the picture is set up by the bootloader, then a small KMS driver with page flips |
| Touch, volume and power keys | ✅ |
| eMMC (HS200) | ✅ |
| Wi-Fi | ✅ with the firmware from your own tablet |
| USB to a PC | ✅ serial + network, also when plugged in after boot |
| Charging, battery level | ✅ up to 4.20 V; 500 mA from a PC, 1.1 A from a wall charger |
| Clock | ✅ |
| Sound | ✅ built-in speaker, clean at low volume; full volume not tested |
| Microphone | ✅ hears a tone from the speaker; not tested with a voice. [Mixer settings](docs/HARDWARE.md#microphone) |
| Cameras | ✅ front and rear, 1600×1200, one at a time, [raw pictures](docs/HARDWARE.md#cameras) |
| Bluetooth | ✅ scan, pairing and data transfer tested with a PC. Keyboards, mice and remotes: enabled, not tested. Audio: not set up |
| Power off | ✅ |
| GPU | ⚠️ OpenGL ES 2.0 with a [patched Mesa](docs/GPU.md), built by a script; slow but correct in the tests |
| H.264 decoder | ✅ [V4L2, up to 1080p](docs/HARDWARE.md#h264-decoder), also interlaced; about 48 pictures per second at 1080p |
| CPU frequency | ✅ 299 to 1274 MHz, stock voltages, `schedutil` |
| CPU temperature | ✅ slows down at 80 °C, turns off at 110 °C (neither reached in the tests) |
| Suspend | ❌ disabled |
| Accelerometer, proximity, microSD | ❌ not described in the device tree |
| Modem, GPS, FM | ❌ |

About 700 MB of RAM are available: the bootloader reserves about 270 MB for the modem.

## What is not here

Some files belong to Lenovo and MediaTek, or are unique to each tablet, so they are not distributed.
The scripts take them from **your own backup**:

- Wi-Fi/Bluetooth and GPU firmware;
- Wi-Fi calibration and MAC addresses;
- the stock DTBO, which the bootloader needs.

They stay in `private/`, which git ignores. The images you build contain them too: **do not share
your `boot.img`, `recovery.img` or `rootfs.tar.gz`**.

## Contents

| Path | Contents |
|---|---|
| `patches/` | kernel patches, on top of [itsvic-dev/linux-mt6739](https://github.com/itsvic-dev/linux-mt6739) (commit in `scripts/common.sh`) |
| `config/tb7305x.config` | kernel options |
| `mesa/` | changes to Mesa for the GPU, built by `scripts/build-mesa.sh` |
| `initramfs/init` | finds Alpine, or starts rescue mode |
| `rootfs/` | files added to Alpine |
| `src/reboot-to.c` | reboot into fastboot or recovery |
| `scripts/` | download, backup, build and install |
| `tests/` | [tests](tests/README.md) for the GPU and the H.264 decoder |
| `keys/alpine/` | Alpine's public package signing keys |
| `docs/` | [installation](docs/INSTALL.md), [hardware notes](docs/HARDWARE.md) and [GPU](docs/GPU.md) |

## Credits

- [itsvic-dev/linux-mt6739](https://github.com/itsvic-dev/linux-mt6739) and
  [nixos-agm-m7](https://github.com/itsvic-dev/nixos-agm-m7): the MT6739 kernel port and `mkboot.py`
- [itsvic-dev/mesa](https://github.com/itsvic-dev/mesa): Mesa for this GPU, the base of `mesa/`
- [eabeukes/rufus-cuff](https://github.com/eabeukes/rufus-cuff): CONSYS and Bluetooth work, scanout registers
- [bkerler/mtkclient](https://github.com/bkerler/mtkclient): backup and recovery
- [mlm-games/android_kernel_lenovo_mt8765_P](https://github.com/mlm-games/android_kernel_lenovo_mt8765_P):
  Lenovo's 4.4 kernel, used as a reference

## License

GPL-2.0, see [LICENSE](LICENSE). Files with their own license header keep it. Not affiliated with
Lenovo or MediaTek.
