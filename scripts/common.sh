# Shared settings, sourced by the other scripts.
set -euo pipefail
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
WORK=$ROOT/work OUT=$ROOT/out PRIVATE=$ROOT/private

KERNEL_REPO=https://github.com/itsvic-dev/linux-mt6739
KERNEL_COMMIT=d9b733c86e2669d3ef66faaa0afcb43f7db02442
KERNEL=$WORK/linux
BOARD=mt6739-lenovo-tb7305x

MTKCLIENT_REPO=https://github.com/bkerler/mtkclient
MTKCLIENT_COMMIT=f591dcffa90684ea6e6973c373dd06a8a0a5c640

# Mesa for the GPU: build-mesa.sh applies mesa/pvr-ge8100.patch on top of this
MESA_REPO=https://github.com/itsvic-dev/mesa
MESA_COMMIT=67422666a47ffdcb9339e1707cadd772efd8b370

ALPINE=v3.25
ALPINE_MIRROR=${ALPINE_MIRROR:-https://dl-cdn.alpinelinux.org/alpine}
APK=$WORK/apk.static
APK_URL=https://gitlab.alpinelinux.org/api/v4/projects/5/packages/generic/v3.0.14/x86_64/apk.static
APK_SHA256=902685f072ab0f410e0755e7523566d3e7f9959c34c19b5ea98742c1b59d9bd4

# USB network: the PC side of the tablet's gadget always has this MAC address (see CONFIG_CMDLINE)
USB_HOST_MAC=02:73:05:00:00:02
TABLET_IP=172.16.42.1 PC_IP=172.16.42.2

die() { echo "error: $*" >&2; exit 1; }
need() { local c; for c; do command -v "$c" >/dev/null || PATH=$PATH:/usr/sbin:/sbin command -v "$c" >/dev/null || die "missing program: $c (see docs/INSTALL.md, step 1)"; done; }
checkout() { # repo commit directory
	[ -d "$3/.git" ] || git init -q "$3"
	[ "$(git -C "$3" rev-parse -q --verify HEAD || true)" = "$2" ] && return 0
	git -C "$3" fetch -q --depth 1 "$1" "$2"
	git -C "$3" -c advice.detachedHead=false checkout -q FETCH_HEAD
}
