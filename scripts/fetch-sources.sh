#!/bin/bash
# Download the kernel sources (pinned commit), apply our patches, download apk.static and mtkclient.
. "$(dirname "$0")/common.sh"
need git curl sha256sum
[ "$(uname -m)" = x86_64 ] || die "these scripts expect an x86_64 PC"
mkdir -p "$WORK"

checkout() { # repo commit directory
	[ -d "$3/.git" ] || git init -q "$3"
	[ "$(git -C "$3" rev-parse -q --verify HEAD || true)" = "$2" ] && return 0
	git -C "$3" fetch -q --depth 1 "$1" "$2"
	git -C "$3" -c advice.detachedHead=false checkout -q FETCH_HEAD
}

echo "== kernel (about 250 MB)"
checkout "$KERNEL_REPO" "$KERNEL_COMMIT" "$KERNEL"
if [ -e "$KERNEL/.tb7305x-patched" ]; then
	echo "patches already applied"
else
	for p in "$ROOT"/patches/*.patch; do echo "  $(basename "$p")"; git -C "$KERNEL" apply --whitespace=nowarn "$p"; done
	touch "$KERNEL/.tb7305x-patched"
fi

echo "== apk.static"
[ -e "$APK" ] || curl -fL --progress-bar -o "$APK" "$APK_URL"
echo "$APK_SHA256  $APK" | sha256sum -c - || die "wrong checksum: delete $APK and try again"
chmod 755 "$APK"

echo "== mtkclient (only for the backup)"
checkout "$MTKCLIENT_REPO" "$MTKCLIENT_COMMIT" "$WORK/mtkclient"
echo "sources ready in $WORK"
