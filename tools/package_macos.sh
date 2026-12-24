#!/bin/bash
# Package the Release preset, then run the extracted game with a temporary user directory.
# --no-flight as the first argument leaves out the flight scenario. The start in the home lagoon always runs.
set -euo pipefail

flight=1
if [[ ${1:-} == --no-flight ]]; then
    flight=0
    shift
fi

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
build="$(cd "${1:-build/release}" && pwd)"
out="${2:-dist}"
mkdir -p "$out"
out="$(cd "$out" && pwd)"
version="$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build/CMakeCache.txt")"
rev="$(git rev-parse --short HEAD)"
title="Cruiser: Saltbay"
name="Cruiser-Saltbay-$version-$rev-macos"
archive="$out/$name.zip"
if [[ ! $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] ||
   ! grep -Fxq 'CMAKE_PROJECT_NAME:STATIC=Cruiser' "$build/CMakeCache.txt" ||
   ! grep -Fxq 'CMAKE_BUILD_TYPE:STRING=Release' "$build/CMakeCache.txt"; then
    echo "Expected a $title Release build in $build" >&2
    exit 1
fi
if [[ -e "$archive" || -e "$out/$name" ]]; then
    echo "Package already exists. Choose a new output directory." >&2
    exit 1
fi

work="$(mktemp -d "$out/.package.XXXXXXXX")"
trap 'rm -rf "$work"' EXIT
base="$work/$name"
app="$base/Cruiser Saltbay.app"
resources="$app/Contents/Resources"
mkdir -p "$app/Contents/MacOS" "$resources" "$work/Cruiser.iconset"
cp "$build/cruiser" "$app/Contents/MacOS/"
cp -R "$build/assets" "$resources/"
cp LICENSE PrivacyInfo.xcprivacy "$resources/"
cp LICENSE "$resources/assets/THIRD_PARTY_LICENSES" "docs/releases/v$version.md" "$base/"

for width in 16 32 128 256 512; do
    stem="$work/Cruiser.iconset/icon_${width}x${width}"
    sips -s format png -z "$width" "$width" icon/icon.png --out "$stem.png" >/dev/null
    sips -s format png -z "$((2*width))" "$((2*width))" icon/icon.png --out "$stem@2x.png" >/dev/null
done
iconutil -c icns "$work/Cruiser.iconset" -o "$resources/Cruiser.icns"

minimum="$(xcrun vtool -show-build "$build/cruiser" | awk '$1 == "minos" {print $2; exit}')"
[[ -n "$minimum" ]]
cat > "$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>Cruiser</string>
    <key>CFBundleDisplayName</key><string>$title</string>
    <key>CFBundleIdentifier</key><string>org.quench.demo.cruiser</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleExecutable</key><string>cruiser</string>
    <key>CFBundleIconFile</key><string>Cruiser.icns</string>
    <key>CFBundleVersion</key><string>$version</string>
    <key>CFBundleShortVersionString</key><string>$version</string>
    <key>LSApplicationCategoryType</key><string>public.app-category.games</string>
    <key>LSMinimumSystemVersion</key><string>$minimum</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
plutil -lint "$app/Contents/Info.plist" "$resources/PrivacyInfo.xcprivacy"
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
ditto -c -k --norsrc --keepParent "$base" "$work/$name.zip"
ditto -x -k "$work/$name.zip" "$work/unpacked"
cd "$work/unpacked"
game="$PWD/$name/Cruiser Saltbay.app"
codesign --verify --deep --strict "$game"
for item in LICENSE THIRD_PARTY_LICENSES "v$version.md"; do
    cmp "$base/$item" "$name/$item"
done
for item in aircraft/Cay172Flight{,-lod1,-lod2,-lod3}.qmodel aircraft/Cay172-Shutter.qmodel pages/dense-0.qmodel; do
    test -s "$game/Contents/Resources/assets/$item"
done
mkdir -p "$work/run"
cat > "$work/helm.txt" <<'QA'
windows off
until fleet_ready == 1 32
wait .5
expect rescue == 0
capture harbour.png
tap L
wait .5
expect rescue == 1
expect rescue_phase == 0
tap F
wait .5
expect rescue == 0
quit
QA
run_check() {
    local scenario="$1" log="$2"
    shift 2
    if ! "$game/Contents/MacOS/cruiser" --offscreen --window 1280x720 --no-audio --no-settings \
        --user-dir "$work/run" --script "$scenario" "$@" >"$log" 2>&1 ||
        grep -Fq 'FAIL line' "$log" || ! grep -Fq 'passed, 0 failed' "$log"; then
        tail -40 "$log" >&2
        exit 1
    fi
    grep -F 'passed, 0 failed' "$log" | tail -1
}
run_check "$work/helm.txt" "$work/helm.log" --helm
grep -Fq "app: Cruiser $version (" "$work/helm.log"
"$game/Contents/MacOS/cruiser" --help | grep -F "$title options:" > /dev/null
views=(harbour)
if [[ $flight == 1 ]]; then
    run_check "$root/scenarios/water_aerial.txt" "$work/cay.log"
    views+=(channel)
fi
for view in "${views[@]}"; do
    cp "$work/run/$view.png" "$out/$name-$view.png"
done
mv "$base" "$out/"
mv "$work/$name.zip" "$archive"
shasum -a 256 "$archive"
