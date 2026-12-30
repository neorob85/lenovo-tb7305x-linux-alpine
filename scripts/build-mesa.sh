#!/bin/bash
# Build Mesa for the tablet's GPU: out/mesa-pvr-armv7.tar.gz, which build-rootfs.sh installs in /opt/mesa-pvr.
# Everything happens in an Alpine x86_64 system under work/: it does not touch the PC or the tablet and needs no root.
#   JOBS=2   fewer compilers at the same time, if the PC runs out of memory
. "$(dirname "$0")/common.sh"
if [ "$(id -u)" != 0 ]; then
	need git unshare newuidmap
	[ -x "$APK" ] || die "run scripts/fetch-sources.sh first"
	mkdir -p "$OUT"
	echo "== Mesa sources"
	checkout "$MESA_REPO" "$MESA_COMMIT" "$WORK/mesa"
	SUM=$(sha256sum < "$ROOT/mesa/pvr-ge8100.patch")
	if [ "$(cat "$WORK/mesa/.tb7305x-patched" 2>/dev/null || true)" != "$SUM" ]; then
		git -C "$WORK/mesa" checkout -q -f HEAD
		git -C "$WORK/mesa" clean -fdq
		git -C "$WORK/mesa" apply --whitespace=nowarn "$ROOT/mesa/pvr-ge8100.patch"
		echo "$SUM" > "$WORK/mesa/.tb7305x-patched"
	fi
	# user namespace with all the IDs mapped, and private mounts that disappear at the end
	exec unshare --map-root-user --map-auto --mount "$0" "$@"
fi
umask 022
JOBS=${JOBS:-$(nproc)}; H=$WORK/mesa-host; T=$WORK/mesa-target
apk_add() { # directory, architecture, options and packages
	local d=$1 a=$2; shift 2
	"$APK" --root "$d" --initdb --arch "$a" --keys-dir "$ROOT/keys/alpine" \
		-X "$ALPINE_MIRROR/$ALPINE/main" -X "$ALPINE_MIRROR/$ALPINE/community" --update-cache add "$@"
}

echo "== build system (2.5 GB on disk)"
apk_add "$H" x86_64 alpine-base bash bison flex clang clang-dev clang-static lld llvm-dev llvm-static gcc g++ musl-dev \
	elfutils-dev expat-dev git glslang libclc-dev libdrm-dev meson ninja-build pkgconf python3 py3-mako py3-packaging py3-yaml \
	spirv-llvm-translator-dev spirv-tools spirv-tools-dev wayland-dev zlib-dev zstd-dev
echo "== armv7 libraries"
apk_add "$T" armv7 --no-scripts gcc g++ musl-dev linux-headers eudev-dev expat-dev libdrm-dev libxkbcommon-dev vulkan-headers \
	vulkan-loader-dev wayland-dev wayland-protocols zlib-dev zstd-dev

# stack-size: musl gives threads 128 KiB, too little for the shader compiler
cat > "$WORK/mesa-armv7.ini" <<'I'
[binaries]
c = ['clang', '--target=armv7-alpine-linux-musleabihf', '--sysroot=/w/mesa-target']
cpp = ['clang++', '--target=armv7-alpine-linux-musleabihf', '--sysroot=/w/mesa-target', '-stdlib=libstdc++']
c_ld = 'lld'
cpp_ld = 'lld'
ar = 'llvm-ar'
strip = 'llvm-strip'
pkg-config = 'pkg-config'
mesa_clc = '/usr/local/bin/mesa_clc'
pco_clc = '/usr/local/bin/pco_clc'
vtn_bindgen2 = '/usr/local/bin/vtn_bindgen2'
[built-in options]
c_args = ['-march=armv7-a', '-mtune=cortex-a53', '-mfpu=neon-vfpv4', '-mthumb']
cpp_args = ['-march=armv7-a', '-mtune=cortex-a53', '-mfpu=neon-vfpv4', '-mthumb']
c_link_args = ['-Wl,-z,stack-size=2097152']
cpp_link_args = ['-Wl,-z,stack-size=2097152']
[properties]
sys_root = '/w/mesa-target'
pkg_config_libdir = '/w/mesa-target/usr/lib/pkgconfig:/w/mesa-target/usr/share/pkgconfig'
needs_exe_wrapper = true
[host_machine]
system = 'linux'
cpu_family = 'arm'
cpu = 'armv7'
endian = 'little'
I

rm -rf "$WORK/mesa-native" "$WORK/mesa-armv7" "$WORK/mesa-install"
mkdir -p "$H/w" "$H/dev" "$H/proc" "$H/usr/local/bin"
mount --bind "$WORK" "$H/w"; mount --rbind /dev "$H/dev"; mount --rbind /proc "$H/proc"
env -i PATH=/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin HOME=/root JOBS="$JOBS" /usr/sbin/chroot "$H" /bin/sh -e <<'C'
PATH=$PATH:$(ls -d /usr/lib/llvm*/bin | tail -1)
cd /w/mesa
common="--buildtype=release -Dglx=disabled -Dgles1=disabled -Dvideo-codecs="
echo "== shader compilers for the PC"
meson setup /w/mesa-native --prefix=/usr/local $common -Dgallium-drivers= -Dvulkan-drivers=imagination -Dplatforms= \
	-Degl=disabled -Dgbm=disabled -Dopengl=false -Dgles2=disabled -Dllvm=enabled -Dzstd=enabled \
	-Dmesa-clc=enabled -Dinstall-mesa-clc=true -Dprecomp-compiler=enabled -Dinstall-precomp-compiler=true
tools=$(ninja -C /w/mesa-native -t targets all | sed 's/: .*//' | grep -E '(^|/)(mesa_clc|pco_clc|vtn_bindgen2)$')
ninja -C /w/mesa-native -j "$JOBS" $tools
for t in $tools; do cp "/w/mesa-native/$t" /usr/local/bin/; done
echo "== Mesa for the tablet"
meson setup /w/mesa-armv7 --cross-file /w/mesa-armv7.ini --prefix=/usr --libdir=lib -Dstrip=true $common \
	-Dgallium-drivers=zink -Dvulkan-drivers=imagination -Dplatforms=wayland -Degl=enabled -Dgbm=enabled -Dopengl=true \
	-Dgles2=enabled -Dllvm=disabled -Ddraw-use-llvm=false -Dmesa-clc=system -Dprecomp-compiler=system -Dglvnd=disabled \
	-Dshared-glapi=enabled -Dvulkan-layers= -Dgallium-va=disabled -Dxmlconfig=disabled -Dtools=
ninja -C /w/mesa-armv7 src/git_sha1.h   # the PowerVR driver uses it, but Mesa does not declare the dependency
ninja -C /w/mesa-armv7 -j "$JOBS"
DESTDIR=/w/mesa-install meson install -C /w/mesa-armv7 --no-rebuild
C

echo "== package"
P=$WORK/mesa-install/opt/mesa-pvr; mkdir -p "$P"
cp -a "$WORK/mesa-install/usr/lib" "$P/"; rm -rf "$P/lib/pkgconfig"
sed 's#"library_path": *"[^"]*"#"library_path": "/opt/mesa-pvr/lib/libvulkan_powervr_mesa.so"#' \
	"$WORK"/mesa-install/usr/share/vulkan/icd.d/powervr_mesa_icd.*.json > "$P/icd.json"
grep -q '"/opt/mesa-pvr/lib/libvulkan_powervr_mesa.so"' "$P/icd.json" || die "wrong path in icd.json"
cat > "$P/env" <<'V'
export LD_LIBRARY_PATH=/opt/mesa-pvr/lib GBM_BACKENDS_PATH=/opt/mesa-pvr/lib/gbm LIBGL_DRIVERS_PATH=/opt/mesa-pvr/lib/dri
export VK_ICD_FILENAMES=/opt/mesa-pvr/icd.json PVR_I_WANT_A_BROKEN_VULKAN_DRIVER=1 PVR_FAST_SHADERS=1
V
tar -C "$WORK/mesa-install" --numeric-owner -czf "$OUT/mesa-pvr-armv7.tar.gz" opt/mesa-pvr
ls -l "$OUT/mesa-pvr-armv7.tar.gz"
