# Hardware and boot notes

## Components

| Function | Part | Connection |
|---|---|---|
| SoC | MediaTek MT8765WB (MT6739 family, hw code `0x699`), 4× Cortex-A53 | |
| GPU | PowerVR GE8100, BVNC 22.49.21.16 | |
| RAM / eMMC | 1 GB / 16 GB | |
| PMIC, RTC, audio codec | MediaTek MT6357 | PWRAP |
| Display | 7" 600×1024, JD9364 controller | MIPI-DSI, video mode |
| Touch | FocalTech, chip id `0x5422` | I²C0 `0x38`, INT GPIO 6, reset GPIO 119 |
| Charger | TI BQ25601 | I²C1 `0x6b` |
| Speaker amplifier | enable on GPIO 24 | MT6357 line out |
| Accelerometer | mCube MC34xx | I²C1 `0x4c` (no driver here) |
| Proximity / SAR | Semtech SX9310 | I²C1 `0x28` (no driver here) |
| Cameras | GalaxyCore GC2375H | I²C2 (no driver here) |
| Wi-Fi, BT, GPS, FM | CONSYS in the SoC + MT6627 radio | |

## Partitions that matter

| Partition | Number | Size | Use |
|---|---|---|---|
| `recovery` | 2 | 24 MiB | stock recovery; used only during installation |
| `nvcfg`, `nvdata`, `protect1`, `protect2`, `proinfo`, `nvram` | 6, 7, 9, 10, 13, 18 | | **IMEI, serial number, calibration. Unique: never write them** |
| `lk`, `lk2`, `tee1`, `tee2`, `loader_ext1/2`, boot0/boot1 | | | boot chain: never write them |
| `boot` | 23 | 16 MiB | our kernel |
| `dtbo` | 25 | 8 MiB | stock overlay, still used |
| `userdata` | 31 | 11.9 GiB | Alpine, ext4 with label `alpine` |

## What the bootloader (LK) wants

- The kernel is an Android boot image with the device tree appended to `Image.gz`.
- LK applies the **stock DTBO** to our device tree and stops if a label is missing. The empty nodes
  in `lk-odm-overlay-sink` are there for this.
- For `recovery` it reads the DTBO from the image itself (header **v1**); for `boot` from the `dtbo`
  partition (header **v0**). That is why there are two images with the same kernel.
- LK reserves the framebuffer by itself. If the device tree reserves it too, the kernel does not start.
- `fastboot boot` uses the device tree of the installed `boot` partition: **do not use it**.
- Only about 100 characters of the command line survive: the real one is built into the kernel.

## CPU frequency and temperature

- 16 steps from 299 MHz (0.95 V) to 1274 MHz (1.306 V): the vendor's "FY" table, the one the stock
  Android used on this tablet (efuse segment `0xed`). **Other tablets can have a different segment**:
  the vendor kernel limits segments `0xae` and `0x2e` to 1105 MHz. Read yours with
  `hexdump -s 124 -n 1 -e '1/1 "%02x\n"' "/proc/device-tree/chosen/atag,devinfo"` before you load
  the CPU heavily; if it is one of those, remove the steps above 1105 MHz from `cluster0_opp`.
- Four sensors, read through AUXADC channel 11 by the thermal controller at `0x1100b000`. The factory
  calibration is in efuse words 102 to 104, which LK passes in `/chosen/atag,devinfo`.
- Tested: each step, 9225 random changes under load, 6 minutes at full load with no errors. The
  highest temperature was 72 °C, out of a wall mount.
- Temperature in 1/1000 °C: `cat /sys/class/thermal/thermal_zone0/temp`.

## Speaker

Works: notes played from -30 to -14 dBFS with these mixer settings sound clean. Full volume is not
tested. The mixer is not set at boot, so run the `amixer` lines first; `speaker-test` is louder than
those notes.

```
amixer cset name='ADDA_DL_CH1 DL1_CH1' 1
amixer cset name='ADDA_DL_CH2 DL1_CH2' 1
amixer cset name='Line Out Source' Playback
amixer cset name='Lineout Volume' 8
speaker-test -D hw:0,0 -c 2 -r 48000 -F S16_LE -t sine -l 1
```

## Known problems

- About 40 s after boot the Wi-Fi driver logs one kernel warning in `wlanPktStatusDebugDumpInfo`.
  It is a debug print; the system goes on.
- At full brightness the tablet uses more than a PC's USB port gives (500 mA) and the battery
  slowly discharges. With a wall charger (1.1 A) it charges.
