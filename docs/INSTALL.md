# Build and install, step by step

You need:

- a **Lenovo TB-7305X** with Android working, charged to **at least 50%**;
- a **USB data cable**. If the connection drops, try another cable or port first;
- an **x86_64 PC with Debian 13 or Ubuntu 24.04 or later** and about 20 GB of free disk space.

> ⚠️ **Read the whole page before you start.** Unlocking erases everything on the tablet. Do not skip
> the backup: some partitions (IMEI, calibration) are unique and nobody can give them back to you.

> **Status.** On 30 December 2026 steps 2, 5, 6, 8, 9 and 10 were done again on a real tablet, from a new
> clone of this repository. The tablet already had Linux, so steps 3 and 4 were not repeated (the backup
> was an existing one) and rescue mode was started from `boot`, not from `recovery` as in step 7. In
> step 10, Wi-Fi found the networks but was not connected to one. Reports are welcome.

| Step | Tablet |
|---|---|
| 1–2. Prepare the PC, download the sources | not needed |
| 3. Unlock the bootloader | **erases your data** |
| 4. Back up the eMMC | read only |
| 5–6. Build | not needed |
| 7. Start Linux from recovery | writes `recovery` |
| 8. Install Alpine | **erases `userdata`** |
| 9. Install the kernel | writes `boot` |
| 10. First start | |

Run all the commands on the PC, from the directory of this repository, as a normal user.

## 1. Prepare the PC

```
sudo apt install git curl build-essential bc bison flex libssl-dev libelf-dev \
  gcc-aarch64-linux-gnu device-tree-compiler cpio python3 python3-venv \
  e2fsprogs uidmap qemu-user-static binfmt-support \
  adb fastboot netcat-openbsd openssh-client iproute2 usbutils
```

Let your user talk to the tablet in all its modes:

```
sudo tee /etc/udev/rules.d/52-mediatek.rules <<'EOF'
SUBSYSTEM=="usb", ATTR{idVendor}=="0e8d", MODE="0660", GROUP="plugdev", TAG+="uaccess", ENV{ID_MM_DEVICE_IGNORE}="1"
SUBSYSTEM=="tty", ATTRS{idVendor}=="0e8d", ENV{ID_MM_DEVICE_IGNORE}="1"
EOF
sudo udevadm control --reload
sudo usermod -aG plugdev,dialout "$USER"
```

Log out and back in, so that the new groups apply.

## 2. Download the sources

```
git clone https://github.com/neorob85/lenovo-tb7305x-linux-alpine.git
cd lenovo-tb7305x-linux-alpine
scripts/fetch-sources.sh
```

This downloads the kernel at a fixed commit and applies the patches. It also downloads Alpine's
package tool and `mtkclient`.

## 3. Unlock the bootloader

> ⚠️ **This erases all your data on the tablet.** Save what you need first.

1. In Android, open **Settings → System → About tablet** and tap **Build number** seven times.
2. In **Developer options**, turn on **OEM unlocking** and **USB debugging**.
3. Connect the cable, accept the debugging request on the tablet, then:

   ```
   adb devices                     # must show one device, "device"
   adb shell getprop ro.product.model   # must say Lenovo TB-7305X
   adb reboot bootloader
   fastboot devices                # must show one device
   fastboot flashing unlock
   ```

4. Read the question on the tablet's screen and confirm with the volume key it names.
5. Check it, then let Android start once:

   ```
   fastboot getvar unlocked        # unlocked: yes
   fastboot reboot
   ```

From now on the bootloader may show a warning at every start. That is normal.

## 4. Back up the eMMC

Set up `mtkclient`:

```
sudo apt install libfuse2t64
python3 -m venv work/venv-mtk
work/venv-mtk/bin/pip install -r work/mtkclient/requirements.txt
```

Then:

1. **Turn the tablet off** from the Android menu and unplug the cable.
2. Start `scripts/backup-emmc.sh`. It waits for the tablet.
3. Hold **volume up + volume down**, plug in the cable, release the keys after about 5 seconds.
4. Wait for `BACKUP OK`. It takes a few minutes and about 2.7 GB. The screen stays black.
5. Unplug the cable and hold **power for about 15 seconds** to leave this mode.

If it stops halfway: unplug, hold power for 15 seconds, let Android start, turn it off from the menu,
rename `private/backup` and try again.

The script only reads. It reads the unique partitions twice and compares them. **Copy
`private/backup` to another disk and keep it private**: it contains your IMEI and serial number.

## 5. Build the kernel

```
scripts/extract-firmware.sh
scripts/build-kernel.sh
```

The first command takes the Wi-Fi and GPU firmware, your calibration and the stock recovery from the backup.
The second takes 10 to 30 minutes and creates `out/boot.img` and `out/recovery.img`. One warning about
`chosen_node_is_root` is expected.

## 6. Build Alpine

There are **no passwords**: you log in with an SSH key. If you have none, run `ssh-keygen -t ed25519`
first. Then copy the **public** key, the file ending in `.pub`:

```
cp ~/.ssh/id_ed25519.pub private/authorized_keys
scripts/build-mesa.sh
TIMEZONE=Europe/London scripts/build-rootfs.sh
```

`build-mesa.sh` builds the [GPU libraries](GPU.md) in about 15 minutes (4 cores) and needs 3.5 GB of disk space. If the PC runs
out of memory: `JOBS=2 scripts/build-mesa.sh`. To do without the GPU, skip it and add `MESA=no` to the next command.

`TIMEZONE` is optional (default UTC). FFmpeg is included. To add packages: `EXTRA_PACKAGES="htop vim" scripts/build-rootfs.sh`.
The result is `out/rootfs.tar.gz`.

## 7. Start Linux from recovery

This writes only the `recovery` partition. Android is still installed.

With Android running and the cable connected:

```
adb reboot bootloader
fastboot flash recovery out/recovery.img
fastboot oem reboot-recovery
```

Do not start Android between the two `fastboot` commands: it can put its own recovery back.

After about 15 seconds the tablet shows kernel messages and **rescue mode**. Check that it answers:

```
scripts/serial.py 'uname -r'       # 7.2.9-tb7305x
```

Now copy Alpine to the tablet's RAM and start it from there. Nothing is written to the eMMC:

```
scripts/boot-from-ram.sh
```

Scripts that use the USB network ask for your `sudo` password, to give the PC the address 172.16.42.2.

This is the moment to **try the hardware**, before you erase Android:

```
scripts/ssh.sh 'iwctl station wlan0 scan; sleep 5; iwctl station wlan0 get-networks'
scripts/ssh.sh 'timeout 10 evtest /dev/input/event2'     # touch the screen
```

To go back to Android at this point, hold power for about 15 seconds and start the tablet normally.

## 8. Install Alpine

> ⚠️ **This formats `userdata`.** Android will no longer have its data.

```
scripts/install-alpine.sh
```

It finds the partition by name, asks you to type `ERASE`, formats it, copies the system and checks it.

## 9. Install the kernel

```
scripts/ssh.sh 'sync; reboot-to bootloader'
fastboot devices                   # repeat until it shows the tablet
fastboot flash boot out/boot.img
fastboot flash recovery private/stock-recovery.img
fastboot reboot
```

The second `flash` puts the original recovery back.

> ⚠️ Never choose "wipe data/factory reset" in the original recovery: it would erase Alpine.

## 10. First start

The tablet now starts Linux by itself. After about 25 seconds:

```
scripts/ssh.sh
```

Connect it to Wi-Fi, from the tablet's shell:

```
iwctl station wlan0 scan
iwctl station wlan0 get-networks
iwctl station wlan0 connect "Your network"
ip addr show wlan0
```

The network is remembered. From then on you can use `ssh root@<address>` over Wi-Fi. Alpine packages
are installed with `apk add`.

To pair a Bluetooth device, put it in pairing mode and run `bluetoothctl`:

```
scan on
scan off                   # when the device appears
pair <address>
trust <address>            # so that it can reconnect by itself
connect <address>
```

Useful to know:

- `echo 60 > /sys/class/backlight/backlight/brightness` sets the brightness (0–255).
- `reboot-to bootloader` goes to fastboot.
- Anyone with a USB cable gets a **root shell without a password** on the serial port. To turn it off,
  remove the `usb-serial-shell` line from `/etc/inittab`.

## Updating the kernel

```
git pull
scripts/fetch-sources.sh
scripts/build-kernel.sh
scripts/ssh.sh 'sync; reboot-to bootloader'
fastboot flash boot out/boot.img
fastboot reboot
```

Alpine stays as it is.

## If something goes wrong

| Problem | What to do |
|---|---|
| `fastboot devices` or `adb devices` is empty | other cable or port; check step 1 and log in again |
| Kernel messages, then "rescue mode" | the kernel works but found no Alpine: go on from `boot-from-ram.sh` in step 7 |
| `boot-from-ram.sh` stops while copying | run it again; if it still fails, restart the tablet into recovery first |
| Black screen, nothing on USB | hold power for 15 seconds. Then write back `boot` or `recovery` from the backup, with fastboot or `mtkclient` |
| Fastboot does not start either | `mtkclient` (step 4) works even without a bootloader: `work/venv-mtk/bin/python mtk.py w boot boot.bin`, from `work/mtkclient` |
| No Wi-Fi | `dmesg \| grep -iE 'wlan\|consys'`; check that `private/firmware` has five files and the folder `powervr`, then build again |
| SSH refuses the key | use the key you put in `private/authorized_keys`: `SSH_ID=~/.ssh/key scripts/ssh.sh` |

## Going back to Android

This **erases Alpine**. The procedure has **not been tested**.

```
scripts/ssh.sh 'sync; reboot-to bootloader'
fastboot flash boot private/backup/partitions/boot.bin
fastboot flash recovery private/backup/partitions/recovery.bin
fastboot erase userdata
fastboot reboot
```
