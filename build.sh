#!/bin/bash
# Builds every desktop version of Iron Meridian from one Mac.
# Needs: blood 0.0.26, Xcode command line tools, and from Homebrew: llvm@22 (or LLVM_BIN), zig, mingw-w64, libx11 headers.
# usage: ./build.sh [mac] [windows] [linux]     (default: all three)
set -euo pipefail
cd "$(dirname "$0")"
VER=1.0.0
BLOOD=${BLOOD:-$HOME/.blood/bin/blood}
LLVM=${LLVM_BIN:-/opt/homebrew/opt/llvm@22/bin}
X11INC=${X11INC:-/opt/homebrew/include/X11}
OUT=${BUILD_DIR:-$(mktemp -d "${TMPDIR:-/tmp}/iron-build.XXXXXX")} # outside the package: blood refuses folders holding symlinks
DIST=${DIST_DIR:-dist}
mkdir -p "$OUT" "$DIST"
[ $# -gt 0 ] || set -- mac windows linux
export BLOOD_CPU=generic

ir() { # target name: compile the Blood code to LLVM IR for that system
  "$BLOOD" build --target "$1" --emit ir -o "$OUT/ir-$1" >"$OUT/ir-$1.log" 2>&1 || { cat "$OUT/ir-$1.log"; return 1; }
}
objs() { # target clang triple flags...
  local t=$1 cc=$2 triple=$3; shift 3
  mkdir -p "$OUT/o-$t"
  ls "$OUT/ir-$t"/*.ll | xargs -P 4 -I{} sh -c '
    f=$1; o=$2; cc=$3; shift 3; exec "$cc" "$@" -O3 -ffp-contract=off -Wno-override-module -ffunction-sections -fdata-sections -c "$f" -o "$o/$(basename "$f" .ll).o"' \
    _ {} "$OUT/o-$t" "$cc" --target="$triple" "$@"
}
icon() { # frame dump of the hangar, for the application icon
  [ -f assets/icon.png ] && return
  mkdir -p assets "$OUT/shot"
  BLOOD_CPU= "$BLOOD" build -o "$OUT/headless" >/dev/null 2>&1
  printf '5 m 300 200\n10 c 320 219\n20 c 480 282\n' >"$OUT/icon.txt"
  IRON_FRAMES=40 IRON_SCRIPT="$OUT/icon.txt" IRON_SHOTS=35 IRON_OUT="$OUT/shot" "$OUT/headless" 2>/dev/null
  python3 tools/icon.py "$OUT/shot/f000035.ppm" assets/icon.png 1024
  python3 tools/icon.py "$OUT/shot/f000035.ppm" assets/icon.ico 256
}
mac_arch() { # blood-target arch
  ir "$1"; objs "$1" clang "$2-apple-macosx15.0"
  clang -arch "$2" -mmacosx-version-min=15.0 -O2 -fobjc-arc -Wno-deprecated-declarations -o "$OUT/iron-$2" "$OUT/o-$1"/*.o plat/mac.m \
    -framework Cocoa -framework QuartzCore -framework AudioToolbox -Wl,-dead_strip
}
mac() {
  mac_arch macos-arm64 arm64 & local a=$!
  mac_arch macos-x64 x86_64 & local b=$!
  wait $a; wait $b
  local app="$OUT/Iron Meridian.app"
  mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" "$OUT/icon.iconset"
  lipo -create "$OUT/iron-arm64" "$OUT/iron-x86_64" -output "$app/Contents/MacOS/IronMeridian"
  for s in 16 32 128 256 512; do
    sips -z $s $s assets/icon.png --out "$OUT/icon.iconset/icon_${s}x$s.png" >/dev/null
    sips -z $((s * 2)) $((s * 2)) assets/icon.png --out "$OUT/icon.iconset/icon_${s}x$s@2x.png" >/dev/null
  done
  iconutil -c icns "$OUT/icon.iconset" -o "$app/Contents/Resources/icon.icns"
  cat >"$app/Contents/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>Iron Meridian</string>
<key>CFBundleIdentifier</key><string>game.ironmeridian</string>
<key>CFBundleExecutable</key><string>IronMeridian</string>
<key>CFBundleIconFile</key><string>icon</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>$VER</string>
<key>CFBundleVersion</key><string>$VER</string>
<key>LSMinimumSystemVersion</key><string>15.0</string>
<key>LSApplicationCategoryType</key><string>public.app-category.strategy-games</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
P
  codesign --force --sign - "$app" 2>/dev/null
  ditto -c -k --keepParent "$app" "$DIST/IronMeridian-$VER-macos-universal.zip"
  echo "built $DIST/IronMeridian-$VER-macos-universal.zip"
}
windows() {
  ir windows-x64; objs windows-x64 "$LLVM/clang" x86_64-pc-windows-msvc
  printf '1 ICON "assets/icon.ico"\n1 VERSIONINFO\nFILEVERSION 1,0,0,0\nBEGIN\nBLOCK "StringFileInfo"\nBEGIN\nBLOCK "040904b0"\nBEGIN\nVALUE "ProductName","Iron Meridian"\nVALUE "FileDescription","Iron Meridian"\nVALUE "ProductVersion","%s"\nEND\nEND\nEND\n' $VER >"$OUT/app.rc"
  x86_64-w64-mingw32-windres "$OUT/app.rc" -O coff -o "$OUT/app-res.o"
  x86_64-w64-mingw32-gcc -O2 -c plat/win.c -o "$OUT/win.o"
  x86_64-w64-mingw32-gcc -O2 -c plat/win_rt.c -o "$OUT/win_rt.o"
  mkdir -p "$OUT/IronMeridian-windows"
  # GNU ld warns about directives it does not know; win_rt.c supplies what they ask for
  x86_64-w64-mingw32-gcc -static -mwindows -s -o "$OUT/IronMeridian-windows/IronMeridian.exe" "$OUT/o-windows-x64"/*.o "$OUT/win.o" "$OUT/win_rt.o" "$OUT/app-res.o" \
    -lwinmm -lgdi32 -luser32 -lsynchronization -lntdll 2>&1 | grep -v 'corrupt .drectve' || true
  [ -s "$OUT/IronMeridian-windows/IronMeridian.exe" ]
  cp README.md "$OUT/IronMeridian-windows/README.txt"
  ditto -c -k --norsrc --noextattr --keepParent "$OUT/IronMeridian-windows" "$DIST/IronMeridian-$VER-windows-x64.zip"
  echo "built $DIST/IronMeridian-$VER-windows-x64.zip"
}
linux_arch() { # blood-target zig-arch label
  ir "$1"; objs "$1" "$LLVM/clang" "$2-unknown-linux-gnu"
  local d="$OUT/IronMeridian-$VER-linux-$3"; mkdir -p "$d" "$OUT/x11inc"
  [ -e "$OUT/x11inc/X11" ] || ln -s "$X11INC" "$OUT/x11inc/X11" 2>/dev/null || true
  zig cc -target "$2-linux-gnu.2.27" -O2 -s -idirafter "$OUT/x11inc" -o "$d/iron-meridian" "$OUT/o-$1"/*.o plat/linux.c -lm -ldl -lpthread
  cp README.md assets/icon.png "$d/"
  printf '[Desktop Entry]\nType=Application\nName=Iron Meridian\nExec=iron-meridian\nIcon=iron-meridian\nCategories=Game;StrategyGame;\n' >"$d/iron-meridian.desktop"
  COPYFILE_DISABLE=1 tar --no-xattrs -C "$OUT" -czf "$DIST/IronMeridian-$VER-linux-$3.tar.gz" "$(basename "$d")"
  echo "built $DIST/IronMeridian-$VER-linux-$3.tar.gz"
}
linux() {
  linux_arch linux-x64 x86_64 x86_64 & local a=$!
  linux_arch linux-arm64 aarch64 arm64 & local b=$!
  wait $a; wait $b
}
icon
pids=()
for t in "$@"; do "$t" & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done
echo "all done (intermediate files in $OUT)"
