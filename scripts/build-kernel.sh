#!/bin/bash
# Build kernel, device tree and initramfs. Does not touch the tablet.
#   out/boot.img      for the "boot" partition (header v0: LK takes the DTBO from the dtbo partition)
#   out/recovery.img  for "recovery" (header v1: LK wants the stock DTBO inside the image)
. "$(dirname "$0")/common.sh"
need make bc bison flex aarch64-linux-gnu-gcc cpio python3
[ -e "$KERNEL/.tb7305x-patched" ] || die "run scripts/fetch-sources.sh first"
[ -s "$PRIVATE/firmware/WIFI_RAM_CODE_6755" ] && [ -s "$PRIVATE/firmware/powervr/rogue_22.49.21.16_ddk110.fw" ] &&
	[ -s "$PRIVATE/stock-recovery.img" ] || die "run scripts/extract-firmware.sh first"
B=$WORK/kernel-build; mkdir -p "$B" "$OUT"
export KBUILD_BUILD_USER=build KBUILD_BUILD_HOST=tb7305x   # do not put your user and PC names in the kernel
km() { make -s -C "$KERNEL" O="$B" ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- LOCALVERSION= -j"$(nproc)" "$@"; }

echo "== configuration"
cp "$ROOT/config/tb7305x.config" "$KERNEL/arch/arm64/configs/tb7305x.config"
km allnoconfig >/dev/null; km tb7305x.config >/dev/null
missing=0   # every option we ask for must really be there
while read -r r; do
	case $r in
	'# CONFIG_'*' is not set') s=${r#\# }; ! grep -q "^${s%% *}=" "$B/.config" || { echo "still enabled: $r"; missing=1; };;
	CONFIG_*) grep -qxF -- "$r" "$B/.config" || { echo "not applied: $r"; missing=1; };;
	esac
done < "$ROOT/config/tb7305x.config"
[ $missing = 0 ] || die "kernel configuration incomplete"

echo "== kernel (10 to 30 minutes; one "chosen_node_is_root" warning is expected)"
km Image.gz "mediatek/$BOARD.dtb"

echo "== initramfs"
A=$WORK/alpine-aarch64
[ -x "$A/bin/busybox.static" ] || "$APK" --root "$A" --initdb --usermode --arch aarch64 --no-scripts \
	--keys-dir "$ROOT/keys/alpine" -X "$ALPINE_MIRROR/$ALPINE/main" --update-cache add busybox-static wireless-regdb
R=$(mktemp -d); trap 'rm -rf "$R"' EXIT
mkdir -p "$R/bin" "$R/lib/firmware"
install -m755 "$A/bin/busybox.static" "$R/bin/busybox"
install -m755 "$ROOT/initramfs/init" "$R/init"
aarch64-linux-gnu-gcc -Os -static -nostdlib -fno-stack-protector -o "$R/bin/reboot-to" "$ROOT/src/reboot-to.c"
cp -r "$PRIVATE"/firmware/* "$R/lib/firmware/"
cp "$A"/lib/firmware/regulatory.db* "$R/lib/firmware/"
chmod -R go+rX "$R"
(cd "$R" && find . | sort | cpio -o -H newc --owner=0:0 --reproducible 2>/dev/null | gzip -9n) > "$WORK/initramfs.cpio.gz"

echo "== images"
python3 "$ROOT/scripts/mkboot.py" --kernel "$B/arch/arm64/boot/Image.gz" \
	--dtb "$B/arch/arm64/boot/dts/mediatek/$BOARD.dtb" --ramdisk "$WORK/initramfs.cpio.gz" -o "$OUT/boot.img"
python3 "$ROOT/scripts/mkrecovery.py" "$OUT/boot.img" "$PRIVATE/stock-recovery.img" "$OUT/recovery.img"
[ "$(stat -c%s "$OUT/boot.img")" -le $((16*1024*1024)) ] || die "boot.img is larger than the partition"
[ "$(stat -c%s "$OUT/recovery.img")" -le $((24*1024*1024)) ] || die "recovery.img is larger than the partition"
ls -l "$OUT"/*.img
echo "These images contain YOUR tablet's calibration and MAC address: do not share them."
