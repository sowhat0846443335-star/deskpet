# DeskPet

A little desk pet robot with feelings of its own. It reacts to touch, shows what **Claude Code** and **Codex**
are doing on your computer, displays CPU / RAM / GPU, reminds you to take breaks and has five one-button games.

หุ่นสัตว์เลี้ยงตั้งโต๊ะ ตอบสนองการแตะ แสดงสถานะ Claude Code / Codex แสดงค่า CPU / RAM / GPU เตือนพัก และมีเกมกดปุ่มเดียว 5 เกม

- Website & manual / เว็บและคู่มือ: https://sowhat0846443335-star.github.io/deskpet/
- Downloads (computer app) / ดาวน์โหลดแอป: [Releases](https://github.com/sowhat0846443335-star/deskpet/releases/latest)

## What's in this repository / ในนี้มีอะไร

| Folder | Contents |
|---|---|
| `firmware/desk-pet/` | robot firmware (Arduino, ESP32-C6) |
| `firmware/libraries/RoboEyes/` | FluxGarage RoboEyes eye-animation library (GPL-3.0) |
| `app/` | `deskpet` computer app for macOS / Windows / Linux (Go): installer, USB bridge, Claude Code & Codex hooks, system stats, firmware updater |
| `case/` | 3D-printable cases (OpenSCAD + STL) |
| `docs/WIRING.md` | **parts and pin connections** / อุปกรณ์และการต่อขา |
| `docs/BUILD.md` | how to build and flash / วิธีคอมไพล์และแฟลช |
| `docs/PROTOCOL.md` | serial protocol between robot and computer |
| `tools/` | helper scripts |
| `index.html`, `manual.html`, … | the website (GitHub Pages) |

## Hardware in one line / ฮาร์ดแวร์

Waveshare **ESP32-C6-LCD-1.47** + **TTP223** touch on **GPIO 4** + passive **buzzer** on **GPIO 3**. Details in
[docs/WIRING.md](docs/WIRING.md).

## Quick start for developers

```bash
# firmware
FQBN="esp32:esp32:esp32c6:CDCOnBoot=cdc,FlashSize=4M,PartitionScheme=huge_app,UploadSpeed=921600"
arduino-cli compile --library firmware/libraries/RoboEyes --fqbn "$FQBN" firmware/desk-pet
arduino-cli upload -p <port> --fqbn "$FQBN" firmware/desk-pet

# computer app (also embeds the firmware)
cd app && ./build.sh
```

## Features / ความสามารถ

- Pet mode: moods, petting, sleep, lonely calls, eye colours / โหมดสัตว์เลี้ยง
- Claude Code & Codex mode: thinking, working, questions, permission requests, done, usage warnings
- Monitor mode: clock, CPU (with graph), RAM, GPU, disk, network, battery
- Menu (4 taps): 5 games (HOP!, FLY!, STACK, QUICK!, FISH), Focus (Pomodoro) timer, settings
- Break reminder and "welcome back" from keyboard/mouse activity (only idle time is sent, never keystrokes)
- One-click install and update for the app **and** the robot firmware over USB

## License

GPL-3.0 (see `LICENSE`), because the firmware uses FluxGarage RoboEyes (GPL-3.0).
DeskPet is not an Anthropic or OpenAI product. Claude and Claude Code are trademarks of Anthropic;
Codex is a trademark of OpenAI.
