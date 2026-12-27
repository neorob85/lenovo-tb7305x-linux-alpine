#!/bin/bash
# From rescue mode: copy out/rootfs.tar.gz to the tablet's RAM and start Alpine from there.
# Does not write to the eMMC.
. "$(dirname "$0")/common.sh"
need nc python3 ssh
[ -s "$OUT/rootfs.tar.gz" ] || die "run scripts/build-rootfs.sh first"
r() { python3 "$ROOT/scripts/serial.py" "$@"; }
"$ROOT/scripts/usb-network.sh"
ok=; for _ in $(seq 20); do r 'echo rea""dy' 4 2>/dev/null | grep -q '^ready' && { ok=1; break; }; sleep 1; done
[ -n "$ok" ] || die "no shell on the USB serial port"
r 'grep -q " /r tmpfs" /proc/mounts || mount -t tmpfs -o size=700m,mode=755 r /r' 5 >/dev/null
echo "copying the system to RAM..."
for i in 1 2 3; do
	r 'rm -f /tmp/ok; setsid sh -c "cd /r; nc -l -p 5002 </dev/null | tar xz && echo done > /tmp/ok" </dev/null >/dev/null 2>&1 &' 5 >/dev/null; sleep 1
	timeout 100 nc -N $TABLET_IP 5002 < "$OUT/rootfs.tar.gz" && break
	sleep 2; [ $i != 3 ] || die "copy failed"
done
ok=; for _ in $(seq 30); do r 'cat /tmp/ok' 4 | grep -q '^done' && { ok=1; break; }; sleep 1; done
[ -n "$ok" ] || die "the system was not unpacked completely"
r 'sed -i "/LABEL=alpine/d" /r/etc/fstab; touch /tmp/boot-ram' 6 >/dev/null
for _ in $(seq 30); do "$ROOT/scripts/ssh.sh" true 2>/dev/null && { echo "Alpine is running from RAM"; exit 0; }; sleep 2; done
die "SSH does not answer"
