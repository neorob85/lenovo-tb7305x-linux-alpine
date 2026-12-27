#!/bin/bash
# Give the PC side of the USB network its address (needs sudo). Waits up to 60 s for the tablet.
. "$(dirname "$0")/common.sh"
I=
for _ in $(seq 60); do
	for a in /sys/class/net/*/address; do [ "$(cat "$a" 2>/dev/null)" = $USB_HOST_MAC ] && I=$(basename "$(dirname "$a")"); done
	[ -n "$I" ] && break; sleep 1
done
[ -n "$I" ] || die "the tablet's USB network did not appear"
ip -4 addr show "$I" | grep -q "$PC_IP/" && exit 0
command -v nmcli >/dev/null && sudo nmcli dev set "$I" managed no || true   # NetworkManager would remove the address
sudo ip addr replace "$PC_IP/24" dev "$I"; sudo ip link set "$I" up; sleep 1
