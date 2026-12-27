#!/bin/bash
# Back up the tablet's eMMC with mtkclient. READ ONLY: nothing is written to the tablet.
# userdata and cache are skipped. The IMEI/calibration partitions are read twice and compared.
. "$(dirname "$0")/common.sh"
umask 077
PY=$WORK/venv-mtk/bin/python
[ -x "$PY" ] || die "set up mtkclient first (docs/INSTALL.md, step 4)"
UNIQUE="nvram nvdata nvcfg proinfo protect1 protect2"
DEST=$PRIVATE/backup
[ ! -e "$DEST" ] || die "$DEST already exists: rename it if you want a new backup"
mkdir -p "$DEST/partitions" "$DEST/second-read"

# Everything in ONE session ("multi"): mtkclient cannot reconnect between two commands.
C="gpt $DEST"
for p in $UNIQUE; do C="$C;r $p $DEST/partitions/$p.bin;r $p $DEST/second-read/$p.bin"; done
C="$C;rf $DEST/boot1.bin --parttype boot1;rf $DEST/boot2.bin --parttype boot2"
C="$C;rl $DEST/partitions --skip userdata,cache,${UNIQUE// /,}"

echo "Waiting for the tablet: it must be OFF. Hold volume up + volume down, plug in the USB cable,"
echo "release the keys after about 5 seconds."
(cd "$WORK/mtkclient" && "$PY" mtk.py multi "$C") 2>&1 | tee "$DEST/mtkclient.log"

echo "== checks"
for p in $UNIQUE; do
	[ -s "$DEST/partitions/$p.bin" ] || die "$p was not read"
	cmp "$DEST/partitions/$p.bin" "$DEST/second-read/$p.bin" || die "$p: the two reads differ"
done
size() { stat -c %s "$DEST/partitions/$1.bin" 2>/dev/null || echo 0; }
for e in boot:16777216 recovery:25165824 vendor:318767104 system:2181038080 lk:1048576 dtbo:8388608 nvdata:33554432; do
	[ "$(size "${e%:*}")" = "${e#*:}" ] || die "${e%:*}: $(size "${e%:*}") bytes instead of ${e#*:}"
done
(cd "$DEST" && find . -name '*.bin' -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS)
echo "BACKUP OK in $DEST ($(du -sh "$DEST" | cut -f1)). Copy it somewhere safe and keep it private."
