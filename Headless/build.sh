#!/bin/sh
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
SRC=$ROOT/CvGameCoreDLL_Expansion2
TC=${TC:-$ROOT/.toolchain}
PROTON=${PROTON:-$HOME/snap/steam/common/.local/share/Steam/steamapps/common/Proton 11.0/files}
WINE=$PROTON/bin/wine
OUT=${OUT:-$HERE/out}

if [ ! -x "$WINE" ]; then
	echo "wine not found: $WINE (set PROTON=.../files)" >&2
	exit 1
fi
for d in vc9 sdk sdk71 wineprefix; do
	if [ ! -d "$TC/$d" ]; then
		echo "toolchain missing: $TC/$d" >&2
		exit 1
	fi
done

export WINEPREFIX="$TC/wineprefix"
export WINEDEBUG=-all
export WINEDLLOVERRIDES='mscoree,mshtml=;winedbg.exe=d'

winpath() {
	"$WINE" winepath -w "$1" 2>/dev/null | tr -d '\r'
}

VC=$(winpath "$TC/vc9/Program Files/Microsoft Visual Studio 9.0")
SDK=$(winpath "$TC/sdk71/Program Files/Microsoft SDKs/Windows/v7.1")
FWSDK=$(winpath "$TC/sdk/Program Files/Microsoft SDKs/Windows/v6.0A")
WSRC=$(winpath "$SRC")
WHERE=$(winpath "$HERE")

export WINEPATH="$VC\\VC\\bin;$SDK\\Bin;$VC\\Common7\\IDE"
export INCLUDE="$VC\\VC\\include;$VC\\VC\\atlmfc\\include;$SDK\\Include;$FWSDK\\Include"
export LIB="$VC\\VC\\lib;$VC\\VC\\atlmfc\\lib;$SDK\\Lib;$FWSDK\\Lib"

mkdir -p "$OUT"
cd "$OUT"

cc() {
	"$WINE" cl.exe /c /nologo /W3 /O2 /Oy- /MD /GS- /EHsc /fp:strict /Zi /DWIN32 /DNDEBUG /D_CONSOLE /DFINAL_RELEASE /DFXS_IS_DLL \
		/D_CRT_SECURE_NO_WARNINGS /D_MBCS /Zc:wchar_t /Zc:forScope /Fdheadless.pdb \
		"/I$WHERE" "/I$WSRC" "/I$WSRC\\CvGameCoreDLLUtil\\include" "/I$WSRC\\CvGameDatabase\\include" "/I$WSRC\\CvLocalization\\include" \
		"/I$WSRC\\FirePlace\\include" "/I$WSRC\\FirePlace\\include\\FireWorks" "/I$WSRC\\ThirdPartyLibs\\Lua51\\include" \
		"/I$WSRC\\CvWorldBuilderMap\\include" "$@"
}

set --
for s in HostMain HostLua HostExports HostNet HostSave HostMemHook HostSaveFile HostFile; do
	if [ ! -f "$s.obj" ] || [ -n "$(find "$HERE" -maxdepth 1 \( -name "$s.cpp" -o -name '*.h' \) -newer "$s.obj")" ]; then
		echo "CC $s.cpp"
		cc "/Fo$s.obj" "$WHERE\\$s.cpp" > "$s.log" 2>&1 || { grep -v "^$s.cpp" "$s.log"; exit 1; }
		grep -i "warning\|error" "$s.log" || true
	fi
	set -- "$@" "$s.obj"
done

echo "LINK Headless.exe"
"$WINE" link.exe /nologo /OUT:Headless.exe /SUBSYSTEM:CONSOLE /MACHINE:X86 /DEBUG /PDB:Headless.pdb /LARGEADDRESSAWARE \
	/MANIFEST /MANIFESTFILE:Headless.exe.manifest "$@" \
	"$WSRC\\CvGameDatabase\\lib\\CvGameDatabaseWin32.lib" "$WSRC\\CvLocalization\\lib\\CvLocalizationWin32.lib" \
	"$WSRC\\ThirdPartyLibs\\Lua51\\lib\\lua51_Win32.lib" \
	"$WSRC\\CvGameCoreDLLUtil\\lib\\CvGameCoreDLLUtilWin32.lib" \
	kernel32.lib user32.lib advapi32.lib shell32.lib ole32.lib winmm.lib > link.log 2>&1 || { cat link.log; exit 1; }
"$WINE" mt.exe /nologo /manifest Headless.exe.manifest '/outputresource:Headless.exe;#1' > mt.log 2>&1 || { cat mt.log; exit 1; }
echo "built $OUT/Headless.exe"
