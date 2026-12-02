# Building DeskPet / วิธีคอมไพล์

## 1. Robot firmware / เฟิร์มแวร์หุ่น

Tools (versions used during development):

| Tool | Version |
|---|---|
| [arduino-cli](https://arduino.github.io/arduino-cli/) | 1.x |
| ESP32 Arduino core (`esp32:esp32`) | 3.3.7 |
| GFX Library for Arduino (Arduino_GFX) | 1.6.9 |
| WiFiManager (tzapu) | 2.0.17 — only compiled in, Wi-Fi is off (`USE_WIFI 0`) |
| FluxGarage RoboEyes | included in `firmware/libraries/RoboEyes` (GPL-3.0) |

```bash
arduino-cli core install esp32:esp32@3.3.7
arduino-cli lib install "GFX Library for Arduino@1.6.9" "WiFiManager@2.0.17"

FQBN="esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=4M,PartitionScheme=huge_app,UploadSpeed=921600"
arduino-cli compile --library firmware/libraries/RoboEyes --fqbn "$FQBN" firmware/desk-pet
arduino-cli upload  -p /dev/cu.usbmodemXXXX --fqbn "$FQBN" firmware/desk-pet     # Windows: -p COM5
```

If the computer app is installed, stop it first so it lets go of the USB port: `deskpet stop` (then `deskpet start`).

**Raise `FW_VERSION` in `firmware/desk-pet/fw_version.h` for every firmware change** — the app updates robots
that report a lower number.
ทุกครั้งที่แก้เฟิร์มแวร์ ให้เพิ่มเลขใน `fw_version.h` แอปจะอัปเดตหุ่นที่มีเลขต่ำกว่าให้เอง

Settings worth knowing in `desk-pet.ino`: `TOUCH_PIN`, `BUZZER_PIN`, `IDLE_SLEEP_S` (fall asleep after 10 min),
`VOL_DUTY[]` (volume steps). Your own power-on melody goes in `custom_tune.h`.

## 2. Computer app `deskpet` / แอปบนคอมพิวเตอร์

Go 1.22 or newer. The app carries the robot firmware inside it (to update robots), so build it with the script,
which compiles the firmware first:

```bash
cd app
./build.sh        # -> release/DeskPet-Mac.zip, DeskPet-Setup-Windows.exe, DeskPet-Linux-x64, DeskPet-Linux-arm64
```

macOS builds need cgo (Xcode command line tools) for USB port discovery; Windows and Linux builds are pure Go.
The Mac build is ad-hoc signed only: users see a Gatekeeper warning until you sign and notarize it with an
Apple Developer ID.

Useful commands while developing:

```bash
go run . sysinfo                 # what this computer can report (CPU, RAM, GPU ...)
deskpet log 30                   # what the robot reported
deskpet send <line>              # pass a raw line to the robot (see docs/PROTOCOL.md)
deskpet update-robot [--force]   # flash the firmware inside the app onto the robot
deskpet capture <dir> [--gif]    # PNG / animated GIF screenshots of every look (firmware 5+)
python3 ../tools/make-screens-gallery.py <dir>   # one HTML page from the PNGs
```

## 3. Case / เคส 3D

`case/` has OpenSCAD sources (`*.scad`) and ready STLs for four designs (`stl`, `stl_v3`, `stl_mate`, `stl_retro`),
made for M3×5×4 heat-set inserts. See `case/README.md`.
