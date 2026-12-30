#!/bin/bash
# Build the Alpine Linux armv7 system: out/rootfs.tar.gz. Does not touch the tablet and needs no root.
# There is no password: root is locked, you log in with an SSH key or from the USB serial port.
#   SSH_KEY=~/.ssh/other.pub  public key to install (default: private/authorized_keys)
#   TIMEZONE=Europe/Rome      default UTC
#   MESA=no                   leave out the GPU libraries (default: out/mesa-pvr-armv7.tar.gz)
#   EXTRA_PACKAGES="htop vim" more Alpine packages
. "$(dirname "$0")/common.sh"
if [ "$(id -u)" != 0 ]; then
	need aarch64-linux-gnu-gcc unshare newuidmap
	# user namespace with all the IDs mapped: files get the right owners without sudo
	exec unshare --map-root-user --map-auto "$0" "$@"
fi
KEY=${SSH_KEY:-$PRIVATE/authorized_keys}; TIMEZONE=${TIMEZONE:-UTC}
[ -s "$KEY" ] || die "no SSH public key: cp ~/.ssh/id_ed25519.pub private/authorized_keys"
! grep -q 'PRIVATE KEY' "$KEY" || die "$KEY is a PRIVATE key: use the .pub file"
[ -x "$APK" ] || die "run scripts/fetch-sources.sh first"
[ -s "$PRIVATE/firmware/WIFI_RAM_CODE_6755" ] || die "run scripts/extract-firmware.sh first"
MESA=${MESA:-yes}; M=$OUT/mesa-pvr-armv7.tar.gz
[ "$MESA" = no ] || [ -s "$M" ] || die "run scripts/build-mesa.sh first, or use MESA=no for a system without GPU"
umask 022; mkdir -p "$OUT"; R=$(mktemp -d "$WORK/rootfs-XXXXXX"); chmod 755 "$R"; trap 'rm -rf "$R"' EXIT
PKG="alpine-base openrc busybox-openrc eudev udev-init-scripts-openrc dbus iwd iwd-openrc bluez bluez-openrc openresolv wireless-regdb
 openssh-server openssh-server-common-openrc tzdata ca-certificates e2fsprogs f2fs-tools i2c-tools evtest alsa-utils ffmpeg"
# libraries that our Mesa uses
[ "$MESA" = no ] || PKG="$PKG vulkan-loader libdrm libexpat zstd-libs wayland-libs-client libstdc++ libgcc"
"$APK" --root "$R" --initdb --arch armv7 --keys-dir "$ROOT/keys/alpine" \
	-X "$ALPINE_MIRROR/$ALPINE/main" -X "$ALPINE_MIRROR/$ALPINE/community" --update-cache add $PKG ${EXTRA_PACKAGES:-}
printf '%s\n' "https://dl-cdn.alpinelinux.org/alpine/$ALPINE/main" "https://dl-cdn.alpinelinux.org/alpine/$ALPINE/community" > "$R/etc/apk/repositories"

echo tb7305x > "$R/etc/hostname"
printf '127.0.0.1\tlocalhost tb7305x\n' > "$R/etc/hosts"
# Bluetooth name (by default BlueZ calls itself "BlueZ <version>")
sed -i 's/^#Name = BlueZ$/Name = tb7305x/' "$R/etc/bluetooth/main.conf"
grep -qx 'Name = tb7305x' "$R/etc/bluetooth/main.conf" || die "cannot set the Bluetooth name in main.conf"
[ -e "$R/usr/share/zoneinfo/$TIMEZONE" ] || die "unknown time zone: $TIMEZONE"
ln -sf "/usr/share/zoneinfo/$TIMEZONE" "$R/etc/localtime"; echo "$TIMEZONE" > "$R/etc/timezone"
cp -r "$ROOT"/rootfs/. "$R/"
chmod 755 "$R/etc/init.d/usb-charge-limit" "$R/usr/local/sbin/usb-charge-limit" "$R/usr/local/sbin/usb-serial-shell"
mkdir -p "$R/root/.ssh"; chmod 700 "$R/root" "$R/root/.ssh"; install -m600 "$KEY" "$R/root/.ssh/authorized_keys"
mkdir -p "$R/lib/firmware"; cp -r "$PRIVATE"/firmware/* "$R/lib/firmware/"
[ "$MESA" = no ] || tar --no-same-owner -xzf "$M" -C "$R"
aarch64-linux-gnu-gcc -Os -static -nostdlib -fno-stack-protector -o "$R/usr/local/sbin/reboot-to" "$ROOT/src/reboot-to.c"
rm -f "$R/etc/machine-id"   # created on first boot

env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin HOME=/root /usr/sbin/chroot "$R" /bin/sh -e <<'C' || die "setup inside Alpine failed (if armv7 programs do not run: install qemu-user-static and binfmt-support)"
sed -i 's/^root:[^:]*:/root:*:/' /etc/shadow
for s in devfs dmesg udev udev-trigger; do rc-update -q add $s sysinit; done
for s in hostname bootmisc sysctl networking loopback syslog; do [ -e /etc/init.d/$s ] && rc-update -q add $s boot; done
for s in dbus iwd bluetooth sshd ntpd usb-charge-limit; do rc-update -q add $s default; done
for s in mount-ro killprocs savecache; do rc-update -q add $s shutdown; done
# checks: FFmpeg can use the H.264 decoder of the kernel, and Mesa finds all its libraries
ffmpeg -hide_banner -decoders 2>/dev/null | grep -q h264_v4l2m2m || { echo "FFmpeg has no h264_v4l2m2m"; exit 1; }
[ ! -e /opt/mesa-pvr/env ] || {
	. /opt/mesa-pvr/env
	for l in /opt/mesa-pvr/lib/*.so /opt/mesa-pvr/lib/gbm/*.so /usr/lib/libvulkan.so.1; do
		if ldd "$l" 2>&1 | grep -iE "error (loading|relocating)|not found|no such file"; then echo "cannot load $l"; exit 1; fi
	done
}
C
tar -C "$R" --numeric-owner -czf "$OUT/rootfs.tar.gz" .
ls -l "$OUT/rootfs.tar.gz"
