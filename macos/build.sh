#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

if [ "$(uname -s)" != Darwin ]; then
    echo "Build on macOS 13 or later with Xcode Command Line Tools installed." >&2
    exit 1
fi

mkdir -p build
work=$(mktemp -d build/.macos.XXXXXX)
trap 'rm -rf "$work"' EXIT
name="Bloody Browser.app"
app="$work/$name"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp macos/Info.plist "$app/Contents/"
ditto ui "$app/Contents/Resources/ui"

sdk=$(xcrun --sdk macosx --show-sdk-path)
for arch in arm64 x86_64; do
    xcrun --sdk macosx swiftc -swift-version 5 -parse-as-library -O -whole-module-optimization \
        -target "$arch-apple-macosx13.0" -sdk "$sdk" macos/*.swift -o "$work/$arch"
done
binary="$app/Contents/MacOS/BloodyBrowser"
xcrun lipo -create "$work/arm64" "$work/x86_64" -output "$binary"
xcrun lipo "$binary" -verify_arch arm64 x86_64

# Sign the local build after its resources and executable are in place.
codesign --force --sign - --entitlements macos/Browser.entitlements "$app"
codesign --verify --strict "$app"
rm -rf "build/$name"
mv "$app" build/
echo "Built build/$name"
