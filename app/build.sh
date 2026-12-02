#!/bin/bash
# Builds the robot firmware and the customer downloads into release/:
#   DeskPet-Mac.zip              "Desk Pet Setup.app" (Apple Silicon + Intel in one)
#   DeskPet-Setup-Windows.exe
#   DeskPet-Linux-x64 / DeskPet-Linux-arm64
set -euo pipefail
cd "$(dirname "$0")"
LD="-s -w"

# 1) the robot firmware that goes inside deskpet (it updates robots with an older version)
FQBN="esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=4M,PartitionScheme=huge_app,UploadSpeed=921600"
FWBUILD="$(mktemp -d)"
arduino-cli compile --library ../firmware/libraries/RoboEyes --fqbn "$FQBN" --output-dir "$FWBUILD" ../firmware/desk-pet | grep "Sketch uses"
mkdir -p firmware
cp "$FWBUILD/desk-pet.ino.bin" firmware/desk-pet.bin
grep -E '^#define FW_VERSION' ../firmware/desk-pet/fw_version.h | awk '{print $3}' > firmware/version.txt
rm -rf "$FWBUILD"
echo "robot firmware version $(cat firmware/version.txt) ($(wc -c < firmware/desk-pet.bin | tr -d ' ') bytes)"

# 2) the app for every system
rm -rf release dist && mkdir -p release dist
CGO_ENABLED=1 GOOS=darwin GOARCH=arm64 go build -trimpath -ldflags "$LD" -o dist/deskpet-darwin-arm64 .
CGO_ENABLED=1 GOOS=darwin GOARCH=amd64 CC="clang -arch x86_64" go build -trimpath -ldflags "$LD" -o dist/deskpet-darwin-amd64 .
CGO_ENABLED=0 GOOS=linux GOARCH=amd64 go build -trimpath -ldflags "$LD" -o dist/deskpet-linux-amd64 .
CGO_ENABLED=0 GOOS=linux GOARCH=arm64 go build -trimpath -ldflags "$LD" -o dist/deskpet-linux-arm64 .
CGO_ENABLED=0 GOOS=windows GOARCH=amd64 go build -trimpath -ldflags "$LD -H windowsgui" -o dist/deskpet-windows-amd64.exe .

APP="release/Desk Pet Setup.app"
mkdir -p "$APP/Contents/MacOS"
lipo -create -output "$APP/Contents/MacOS/deskpet" dist/deskpet-darwin-arm64 dist/deskpet-darwin-amd64
cat > "$APP/Contents/Info.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleName</key><string>Desk Pet Setup</string>
  <key>CFBundleIdentifier</key><string>com.deskpet.setup</string>
  <key>CFBundleExecutable</key><string>deskpet</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>$(grep 'const version' main.go | cut -d'"' -f2)</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
  <key>LSUIElement</key><true/>
</dict></plist>
PL
codesign --force --deep -s - "$APP"     # ad-hoc; a Developer ID signature + notarization removes the first-open warning
(cd release && ditto -c -k --keepParent "Desk Pet Setup.app" DeskPet-Mac.zip && rm -rf "Desk Pet Setup.app")
cp dist/deskpet-windows-amd64.exe release/DeskPet-Setup-Windows.exe
cp dist/deskpet-linux-amd64 release/DeskPet-Linux-x64
cp dist/deskpet-linux-arm64 release/DeskPet-Linux-arm64
ls -lh release
