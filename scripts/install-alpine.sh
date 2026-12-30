#!/bin/bash
# With Alpine running from RAM: FORMAT the tablet's "userdata" partition and install Alpine there.
. "$(dirname "$0")/common.sh"
[ -s "$OUT/rootfs.tar.gz" ] || die "run scripts/build-rootfs.sh first"
t() { "$ROOT/scripts/ssh.sh" "$@"; }
t 'grep -q "^r / tmpfs" /proc/mounts' || die "Alpine is not running from RAM: run scripts/boot-from-ram.sh first"
P=$(t 'for p in /sys/block/mmcblk0/mmcblk0p*; do grep -qx PARTNAME=userdata $p/uevent && echo "$(basename $p) $(cat $p/size)"; done; true')
read -r DEV SECTORS <<< "$P"
[[ $DEV =~ ^mmcblk0p[0-9]+$ ]] && [ "$SECTORS" -gt 10000000 ] || die "userdata not found (got: $P)"
t "! grep -q '^/dev/$DEV ' /proc/mounts" || die "$DEV is mounted"
echo "This ERASES /dev/$DEV (userdata, $((SECTORS / 2097152)) GiB): all Android user data, or the Alpine already installed."
read -rp "Type ERASE to continue: " a; [ "$a" = ERASE ] || die "cancelled"
t "set -e; mkfs.ext4 -q -F -L alpine -m 1 /dev/$DEV; mkdir -p /mnt/a; mount -o noatime /dev/$DEV /mnt/a"
echo "copying the system..."
t 'tar xzp -C /mnt/a' < "$OUT/rootfs.tar.gz"
t "set -e; test -x /mnt/a/sbin/init; sync; umount /mnt/a; e2fsck -fn /dev/$DEV" || die "file system check failed"
echo "Alpine is installed. Next: flash out/boot.img (docs/INSTALL.md, step 9)."
