#!/bin/bash
# Take the Wi-Fi/Bluetooth and GPU firmware, YOUR tablet's calibration and the stock recovery from the backup.
# Usage: extract-firmware.sh [directory with vendor.bin, nvdata.bin and recovery.bin]
. "$(dirname "$0")/common.sh"
need debugfs
umask 077
SRC=${1:-$PRIVATE/backup/partitions}; F=$PRIVATE/firmware
for f in vendor nvdata recovery; do [ -s "$SRC/$f.bin" ] || die "$SRC/$f.bin not found"; done
mkdir -p "$F"
get() { # image, path inside it, name of the output file
	rm -f "$F/$3"
	PATH=$PATH:/usr/sbin:/sbin debugfs -R "dump $2 $F/$3" "$SRC/$1.bin" 2>/dev/null
	[ -s "$F/$3" ] || die "$2 not found in $1.bin"
	echo "  $3"
}
get vendor /firmware/ROMv2_lm_patch_1_0_hdr.bin ROMv2_lm_patch_1_0_hdr.bin
get vendor /firmware/ROMv2_lm_patch_1_1_hdr.bin ROMv2_lm_patch_1_1_hdr.bin
get vendor /firmware/WIFI_RAM_CODE_6755 WIFI_RAM_CODE_6755
mkdir -p "$F/powervr"
get vendor /firmware/rgx.fw.signed powervr/rogue_22.49.21.16_ddk110.fw
get nvdata /APCFG/APRDEB/WIFI mt6739-wlan-nvram.bin
get nvdata /APCFG/APRDEB/BT_Addr mt6739-bt-nvram.bin
cp "$SRC/recovery.bin" "$PRIVATE/stock-recovery.img"
echo "firmware ready in $F"
