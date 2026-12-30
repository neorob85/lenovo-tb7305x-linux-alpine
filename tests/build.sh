#!/bin/bash
# Build the tests for the tablet in out/tests. Run scripts/build-mesa.sh first: this uses its compiler and libraries.
. "$(dirname "$0")/../scripts/common.sh"
H=$WORK/mesa-host
if [ "$(id -u)" != 0 ]; then
	need unshare newuidmap
	[ -x "$H/usr/bin/clang" ] && [ -e "$WORK/mesa-install/usr/lib/libEGL.so" ] || die "run scripts/build-mesa.sh first"
	exec unshare --map-root-user --map-auto --mount "$0" "$@"
fi
umask 022; mkdir -p "$OUT/tests" "$H/w" "$H/tests" "$H/out"
mount --rbind "$WORK" "$H/w"; mount --bind "$ROOT/tests" "$H/tests"; mount --bind "$OUT/tests" "$H/out"
env -i PATH=/usr/bin:/bin /usr/sbin/chroot "$H" /bin/sh -e <<'C'
PATH=$PATH:$(ls -d /usr/lib/llvm*/bin | tail -1); T=/w/mesa-target; M=/w/mesa-install/usr/lib
cc() { clang --target=armv7-alpine-linux-musleabihf --sysroot=$T -fuse-ld=lld -march=armv7-a -mfpu=neon -O2 "$@"; }
for t in pixels speed kms shaders; do
	cc -I/w/mesa/include -I/w/mesa/src/gbm/main -I$T/usr/include/libdrm -o /out/$t /tests/gpu/$t.c \
		-L$M -lEGL -lGLESv2 -lgbm -ldrm -lm -Wl,--allow-shlib-undefined
done
cc -o /out/vdtest /tests/h264/vdtest.c
cp /tests/h264/suite.sh /tests/h264/md5.py /out/
C
ls -l "$OUT/tests"
