#!/bin/sh
set -eu

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
TC=$ROOT/.toolchain
PROTON=${PROTON:-$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files}
WINE=$PROTON/bin/wine
WINESERVER=$PROTON/bin/wineserver

VS_ISO=VS2008ExpressWithSP1ENUX1504728.iso
VS_URL=https://download.microsoft.com/download/E/8/E/E8EEB394-7F42-4963-A2D8-29559B738298/$VS_ISO
VS_SHA=6d3b5eedfa461969c5d645871b53002d162a2e238486900d2fdf71774d53fb91
SDK_ISO=GRMSDKX_EN_DVD.iso
SDK_URL=https://download.microsoft.com/download/F/1/0/F10113F5-B750-4969-A255-274341AC6BCE/$SDK_ISO
SDK_SHA=9f495e52f33d68125277cbca3565ce57904af7d506758a14691fa6e2479ad65c

for tool in curl sha256sum cabextract udisksctl findmnt; do
	if ! command -v "$tool" >/dev/null; then
		echo "missing tool: $tool" >&2
		exit 1
	fi
done
if [ ! -x "$WINE" ]; then
	echo "wine not found: $WINE (set PROTON=.../files)" >&2
	exit 1
fi
for d in vc9 sdk sdk71 wineprefix; do
	if [ -e "$TC/$d" ]; then
		echo "already there: $TC/$d (move .toolchain away to rebuild it)" >&2
		exit 1
	fi
done

mkdir -p "$TC"

fetch() {
	if [ ! -f "$TC/$1" ]; then
		curl -fL --retry 3 -o "$TC/$1.part" "$2"
		mv "$TC/$1.part" "$TC/$1"
	fi
	echo "$3  $TC/$1" | sha256sum -c -
}

fetch "$VS_ISO" "$VS_URL" "$VS_SHA"
fetch "$SDK_ISO" "$SDK_URL" "$SDK_SHA"

LOOPS=
cleanup() {
	for dev in $LOOPS; do
		udisksctl unmount -b "$dev" --no-user-interaction >/dev/null 2>&1 || true
		udisksctl loop-delete -b "$dev" --no-user-interaction >/dev/null 2>&1 || true
	done
}
trap cleanup EXIT

attach() {
	dev=$(udisksctl loop-setup -r -f "$1" --no-user-interaction | sed -n 's/^Mapped file .* as \(.*\)\.$/\1/p')
	[ -n "$dev" ] || { echo "loop-setup failed: $1" >&2; exit 1; }
	LOOPS="$LOOPS $dev"
	udisksctl mount -b "$dev" --no-user-interaction >/dev/null 2>&1 || true
	tries=0
	while [ -z "$(findmnt -n -o TARGET "$dev")" ] && [ $tries -lt 20 ]; do
		sleep 1
		tries=$((tries + 1))
	done
	MNT=$(findmnt -n -o TARGET "$dev")
	[ -n "$MNT" ] || { echo "mount failed: $dev" >&2; exit 1; }
}

export WINEPREFIX="$TC/wineprefix"
export WINEDEBUG=-all
export WINEDLLOVERRIDES='mscoree,mshtml=;winedbg.exe=d'

nomedia() {
	DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent "$WINE" "$@"
}

winpath() {
	nomedia winepath -w "$1" 2>/dev/null | tr -d '\r'
}

admin() {
	nomedia msiexec /a "$(winpath "$1")" /qn TARGETDIR="$(winpath "$2")"
	"$WINESERVER" -w
}

nomedia wineboot -i
"$WINESERVER" -w
mkdir -p "$TC/ddrive"
ln -sfn ../../ddrive "$WINEPREFIX/dosdevices/d:"

attach "$TC/$VS_ISO"
rm -rf "$TC/x"
mkdir -p "$TC/x"
cabextract -q -d "$TC/x/vc" "$MNT/VCExpress/Ixpvc.exe"
for sfx in WinSDK_Build WinSDK_ExpTools WinSDK_Exp32Tools; do
	cabextract -q -d "$TC/x/$sfx" "$MNT/VCExpress/WCU/WinSDK/$sfx.exe"
done

mkdir -p "$TC/vc9" "$TC/sdk" "$TC/sdk71"
admin "$TC/x/vc/vs_setup.msi" "$TC/vc9"
admin "$TC/x/WinSDK_Build/VistaClientHeadersLibs-x86.msi" "$TC/sdk"
admin "$TC/x/WinSDK_Exp32Tools/VistaClientExpressTools-x86.msi" "$TC/sdk"
admin "$TC/x/WinSDK_ExpTools/WinSDK_Exptoolsm_x86.msi" "$TC/sdk"

attach "$TC/$SDK_ISO"
for part in WinSDKBuild_amd64 WinSDKTools_amd64 WinSDKWin32Tools_amd64; do
	admin "$MNT/Setup/$part/$part.msi" "$TC/sdk71"
done

rm -rf "$TC/x"
for f in "$TC/vc9/Program Files/Microsoft Visual Studio 9.0/VC/bin/cl.exe" "$TC/sdk/Program Files/Microsoft SDKs/Windows/v6.0A/Include/Windows.h" "$TC/sdk71/Program Files/Microsoft SDKs/Windows/v7.1/Include/Windows.h"; do
	if [ ! -f "$f" ]; then
		echo "not extracted: $f" >&2
		exit 1
	fi
done
echo "toolchain ready in $TC"
