# DeskPet wiring / การต่อสาย

DeskPet uses one board with a built-in screen and only **two extra parts**: a touch sensor and a small speaker.
DeskPet ใช้บอร์ดที่มีจอในตัว และต่ออุปกรณ์เพิ่มแค่ **2 ชิ้น** คือ เซนเซอร์สัมผัส และลำโพงเล็ก

## Parts / อุปกรณ์

| Part / ชิ้นส่วน | Details / รายละเอียด |
|---|---|
| **Waveshare ESP32-C6-LCD-1.47** | ESP32-C6, 1.47" ST7789 172×320 LCD, onboard RGB LED, USB-C, microSD slot |
| **TTP223 touch module** | capacitive touch, 3.3 V, output HIGH while touched (default jumper setting) |
| **Passive buzzer, 2 pins** | e.g. 12 mm 3–5 V *passive* type (the firmware plays tones with PWM) |
| USB-C **data** cable | charge-only cables do not work / สายชาร์จอย่างเดียวใช้ไม่ได้ |
| Wires, M3×5×4 heat-set inserts | for the 3D-printed case in `case/` |

## Connections / การต่อขา

| From / จาก | To board pin / ต่อเข้าขาบอร์ด | Notes / หมายเหตุ |
|---|---|---|
| TTP223 **VCC** | **3V3** | 3.3 V only / ใช้ไฟ 3.3 V |
| TTP223 **GND** | **GND** | |
| TTP223 **I/O** (SIG) | **GPIO 4** | ⚠️ GPIO 4 is also the microSD card CS line: **keep the microSD slot empty** / ขานี้ใช้ร่วมกับช่องการ์ด microSD ห้ามเสียบการ์ด |
| Buzzer **+** | **GPIO 3** | PWM tone output / ขาส่งเสียง |
| Buzzer **−** | **GND** | |

```
 Waveshare ESP32-C6-LCD-1.47                TTP223 touch
 ┌───────────────────────┐                 ┌──────────┐
 │                   3V3 ├─────────────────┤ VCC      │
 │                   GND ├──────┬──────────┤ GND      │
 │                GPIO 4 ├──────┼──────────┤ I/O      │
 │                       │      │          └──────────┘
 │                GPIO 3 ├────┐ │           Passive buzzer
 │                       │    └─┼──────────(+)
 │                       │      └──────────(−)
 │   [ LCD 1.47" ]  USB-C│
 └───────────────────────┘
```

**Louder sound (optional) / อยากให้เสียงดังขึ้น:** drive the buzzer through an NPN transistor
(2N2222 / S8050): GPIO 3 → 1 kΩ → base, emitter → GND, buzzer between 5V (VBUS) and collector.
The firmware's volume steps stay the same.

## Pins used by the board itself / ขาที่บอร์ดใช้เอง (do not reuse / ห้ามใช้ซ้ำ)

From `firmware/desk-pet/c6_slab_pins.h`:

| Function | GPIO |
|---|---|
| LCD MOSI | 6 |
| LCD SCLK | 7 |
| LCD CS | 14 |
| LCD DC | 15 |
| LCD RST | 21 |
| LCD backlight (PWM) | 22 |
| Onboard RGB LED (WS2812) | 8 |
| microSD MISO / MOSI / SCLK / CS | 5 / 6 / 7 / **4** (CS shared with touch) |
| BOOT button | 9 |
| USB (Serial/JTAG) | built in, used for the computer link and firmware updates |

Changing pins: edit `TOUCH_PIN` and `BUZZER_PIN` near the top of `firmware/desk-pet/desk-pet.ino`.
ถ้าจะย้ายขา แก้ `TOUCH_PIN` และ `BUZZER_PIN` ที่ต้นไฟล์ `desk-pet.ino`

## Notes / ข้อควรรู้

- Don't touch the sensor during the first half second after power-on: the TTP223 calibrates then.
  ตอนเสียบไฟ อย่าแตะเซนเซอร์ในครึ่งวินาทีแรก เพราะเซนเซอร์กำลังปรับตัว
- The BOOT and RESET buttons are not reachable once the case is closed. Everything a user needs works
  with the touch sensor; firmware updates go over USB without BOOT (see `docs/BUILD.md`).
- If the board ever stops showing up on USB (broken firmware), hold **BOOT** while plugging it in to force
  download mode, then flash again.
