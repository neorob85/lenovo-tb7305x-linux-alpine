# Hardware and boot notes

## Components

| Function | Part | Connection |
|---|---|---|
| SoC | MediaTek MT8765WB (MT6739 family, hw code `0x699`), 4× Cortex-A53 | |
| GPU | PowerVR GE8100, BVNC 22.49.21.16, 570 MHz | [notes](GPU.md) |
| H.264 decoder | at `0x17040000` | |
| RAM / eMMC | 1 GB / 16 GB | |
| PMIC, RTC, audio codec | MediaTek MT6357 | PWRAP |
| Display | 7" 600×1024, JD9364 controller | MIPI-DSI, video mode |
| Touch | FocalTech, chip id `0x5422` | I²C0 `0x38`, INT GPIO 6, reset GPIO 119 |
| Charger | TI BQ25601 | I²C1 `0x6b` |
| Speaker amplifier | enable on GPIO 24 | MT6357 line out |
| Accelerometer | mCube MC34xx | I²C1 `0x4c` (no driver here) |
| Proximity / SAR | Semtech SX9310 | I²C1 `0x28` (no driver here) |
| Cameras | two GalaxyCore GC2375H, 1600×1200 | I²C2 `0x17` (both), rear on CSI1, front on CSI0 |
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

## Display

The bootloader sets up panel and timings. `mt6739-scanout` keeps them, changes only the address of the
first layer at the vertical blanking (about 58.8 Hz) and sends page flip events. One mode, one plane,
XRGB8888. The console works on top of it.

## H.264 decoder

A stateful V4L2 decoder (`mt6739-vdec`), NV12 or tiled MM21 output; FFmpeg calls it `h264_v4l2m2m`
and does not choose it by itself: `ffmpeg -c:v h264_v4l2m2m -i video.mp4 ...`.
It needs no firmware. The node number can change: look for the name in
`/sys/class/video4linux/*/name`, because the cameras are there too.

- Baseline, Main and High, 8 bit 4:2:0, from 64×64 to 1920×1088, with frames, fields and MBAFF.
- 171 of the 175 JVT conformance streams that were tried come out identical to the reference. The
  other four use FMO/ASO or SP slices, which it does not do. It says nothing about them: no pictures,
  or wrong ones.
- 1080p: about 48 pictures per second, copy to memory included.
- Also tested: damaged streams, seeking, four streams at once, programs killed while decoding.
- FFmpeg 9.1 sometimes stops with `Assertion pkt failed` at the end of a file: its wrapper seems to
  hold back the last packet. A simple V4L2 program does not have this problem.
- 64 MB of memory are set aside for it (CMA); the system uses them when the decoder does not.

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

## Microphone

It is on the `AIN0` input of the MT6357. The mixer is not set at boot. `Mic Volume` 3 is 18 dB:

```
amixer cset name='Mic Type Mux' ACC
amixer cset name='PGA L Mux' AIN0
amixer cset name='PGA R Mux' AIN0
amixer cset name='Mic Volume' 3,3
amixer cset name='UL1_CH1 ADDA_UL_CH1' 1
amixer cset name='UL1_CH2 ADDA_UL_CH2' 1
arecord -D hw:0,2 -f S16_LE -r 48000 -c 2 -d 5 test.wav
```

## Cameras

The driver is `tb7305x-cam`, built into the kernel (`CONFIG_VIDEO_TB7305X_CAM`).

- `/dev/video0` is the rear camera (`MBRA`, red first), `/dev/video1` the front one (`MBBA`, blue first).
  They share clock, supplies and I²C address, so only one works at a time: the other gets `EBUSY`.
- The pictures are the raw data of the sensor: Bayer, 10 bit, MediaTek packing (4 points in 5 bytes, low bits
  first), 2000 bytes per row, black level 64. The kernel port has no driver for the MediaTek image
  processor: colours, white balance and automatic exposure are up to the program.
- V4L2 multi-planar API. Controls: exposure (lines of 22.9 µs; more than about 1240 slow the camera down),
  analogue gain (64 = 1×) and test pattern.
- Ask for the buffers with `V4L2_MEMORY_FLAG_NON_COHERENT`: the CPU reads them through the cache.
- 35 pictures/s from the rear camera and 32.6 from the front one, none incomplete or lost.
- Path: sensor → CSI receiver → SENINF (mux 2) → CAMSV → memory. After power on, larb2 sends its ports through
  the M4U, which nobody programs here: the driver turns that off, or the pictures would get lost.

Tested on the tablet with the `boot.img` built by these scripts: 40 starts out of 40.

## Known problems

- About 40 s after boot the Wi-Fi driver logs one kernel warning in `wlanPktStatusDebugDumpInfo`.
  It is a debug print; the system goes on.
- At full brightness the tablet uses more than a PC's USB port gives (500 mA) and the battery
  slowly discharges. With a wall charger (1.1 A) it charges.
