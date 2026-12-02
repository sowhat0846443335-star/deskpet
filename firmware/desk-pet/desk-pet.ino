// Desk Pet — a living desk robot on Waveshare ESP32-C6-LCD-1.47
// Eyes: FluxGarage RoboEyes (adapted to the 320x172 colour LCD)
// Touch: TTP223 on GPIO 4 (HIGH while touched; keep microSD slot empty)   Sound: buzzer on GPIO 3
//
// Touch while awake:  1 tap = poke   2-3 taps = laugh   4-5 = annoyed   6+ = dizzy
//                     hold = petting (happy, hearts)   pet 6 s+ = falls asleep
// Touch while asleep: tap = stirs   hold 1.5 s or double tap = wakes up
// It gets lonely when ignored and sleepy when tired.
// BOOT (developer only, not reachable in the case): 1 press = next eye colour, 2 = usage, 3 = monitor, hold = volume
// Customers use touch only: 6 taps = volume screen
// Serial 115200: status | tap N | pet | sleep | wake | mute | happy N | energy N | sing <tune> | help
// Claude Code monitor: Wi-Fi (setup portal "DeskPet-Setup"), HTTP GET http://deskpet.local/cc?s=<state>&id=<session>&tool=<name>
//   states: thinking | working | waiting | done | idle   (eyes turn orange while Claude is active)
// Melodies: hello (boot), morning (wake), lullaby (sleep), happy (after a long pet),
//           victory (happiness hits 100), sad (lonely), level/bonus (hums when content) — all original 8-bit style

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include "qrcode.h"          // ESP-IDF QR encoder (espressif__qrcode)
#include "esp_mac.h"
#include "c6_slab_pins.h"

// Claude usage window (declared early so Arduino's auto-generated prototypes can use it)
struct UsageWin { bool has; float pct; uint32_t resetAt; char when[24]; };

// Connection to the computer: USB only (Wi-Fi code kept for later, switched off)
#define USE_WIFI 0

static const int TOUCH_PIN = 4;  // shares the TF card CS line — keep the microSD slot empty
static const int BUZZER_PIN = 3;

// ---------------- display ----------------
static Arduino_DataBus *bus = new Arduino_ESP32SPI(
    C6_LCD_DC_PIN, C6_LCD_CS_PIN, C6_LCD_SCLK_PIN, C6_LCD_MOSI_PIN, GFX_NOT_DEFINED);
static Arduino_GFX *lcd = new Arduino_ST7789(
    bus, C6_LCD_RST_PIN, 0, true /* IPS */, C6_LCD_W, C6_LCD_H, 34, 0, 34, 0);
static const int SCR_W = C6_LCD_H;  // 320 landscape
static const int SCR_H = C6_LCD_W;  // 172
static Arduino_Canvas *canvas = nullptr;
#include "pixel_pet.h"           // Claude-mode pixel characters (Mochi, Bitbot)

struct Palette { const char *name; uint16_t bg, fg; };
static const Palette PALETTES[] = {
  {"cyan",  RGB565(0, 0, 0),       RGB565(0, 220, 255)},
  {"white", RGB565(0, 0, 0),       RGB565(255, 255, 255)},
  {"green", RGB565(0, 0, 0),       RGB565(60, 255, 90)},
  {"pink",  RGB565(10, 0, 20),     RGB565(255, 80, 200)},
  {"amber", RGB565(0, 0, 0),       RGB565(255, 170, 0)},
  {"ink",   RGB565(240, 236, 226), RGB565(20, 24, 40)},
};
static const int PALETTE_COUNT = sizeof(PALETTES) / sizeof(PALETTES[0]);
static int paletteIndex = 0;
static bool ccColor = false;                       // Claude mode -> orange eyes
static const Palette CLAUDE_PAL = {"claude", RGB565(222, 115, 70), RGB565(0, 0, 0)};   // orange face, black eyes
static uint32_t demoStart = 0;                     // demo: cycle all Claude looks
static int8_t forceLook = -1;                      // "look N": hold one Claude look (screenshots / testing)
static const Palette CODEX_PAL = {"codex", RGB565(232, 234, 240), RGB565(0, 0, 0)};   // Codex CLI: light face, black eyes
static bool ccCodex = false;    // the agent on screen is Codex (hooks send src=codex)
#define curPal() ((ccColor || demoStart || forceLook >= 0) ? ((ccCodex && !demoStart) ? CODEX_PAL : CLAUDE_PAL) : PALETTES[paletteIndex])

static void drawOverlay();  // hearts / zzz drawn on top of the eyes each frame
static bool drawPetScreen(); // pixel character (only with the "pose" command)
static void drawEyeFx();     // Claude mode: ?, fire, code, sweat drawn inside / around the eyes
static bool drawSysScreen(); // monitor mode: this computer's CPU / RAM / GPU ...
static bool drawAppScreen();  // main menu, games, focus timer, settings, break reminder (tap 4 times)
static void appOverlay();     // "Welcome back!" over the eyes
static bool drawVolScreen();  // volume setting (tap 6 times)

class EyeDisplay {
 public:
  void clearDisplay() { canvas->fillScreen(curPal().bg); }
  void display() {
    if (!drawAppScreen() && !drawVolScreen()) { if (!drawPetScreen() && !drawSysScreen()) drawEyeFx(); drawOverlay(); appOverlay(); }
    canvas->flush();
  }
  void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t c) {
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    canvas->fillRoundRect(x, y, w, h, r, col(c));
  }
  void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t c) {
    canvas->fillTriangle(x0, y0, x1, y1, x2, y2, col(c));
  }
 private:
  uint16_t col(uint16_t c) { return c ? curPal().fg : curPal().bg; }
};
static EyeDisplay eyeDisplay;

#include <FluxGarage_RoboEyes.h>  // after GFX: it #defines N, E, S, W, DEFAULT, ON, OFF
static RoboEyes<EyeDisplay> eyes(eyeDisplay);

// ---------------- sound (non-blocking sequencer) ----------------
struct Note { uint16_t freq, ms; };
static Note seq[256];
static int seqLen = 0, seqPos = 0;
static uint32_t noteEnd = 0;
static bool muted = false;   // true when volume == 0
// Volume: PWM duty (10-bit) per level. Lower duty = quieter buzzer. 0 = mute.
static const uint16_t VOL_DUTY[] = {0, 12, 35, 80, 180, 512};
static const int VOL_MAX = 5;
static int volume = 3;
static Preferences prefs;
static bool seqQuiet = false, nextQuiet = false;   // quiet = 2 volume steps lower (sad sounds)
static void buzOn(uint16_t f) {
  int v = seqQuiet ? max(1, volume - 2) : volume;
  ledcChangeFrequency(BUZZER_PIN, f, 10);
  ledcWrite(BUZZER_PIN, VOL_DUTY[v]);
}
static void buzOff() { ledcWrite(BUZZER_PIN, 0); }
static void setVolume(int v, bool save) {
  volume = constrain(v, 0, VOL_MAX);
  muted = volume == 0;
  buzOff();
  if (save) prefs.putUChar("vol2", volume);
  Serial.printf("volume=%d/%d\n", volume, VOL_MAX);
}

static void playNotes(const Note *n, int count) {
  if (muted) { nextQuiet = false; return; }
  seqQuiet = nextQuiet;
  nextQuiet = false;
  seqLen = min(count, 256);
  memcpy(seq, n, seqLen * sizeof(Note));
  seqPos = 0;
  noteEnd = 0;
}
// glide from f1 to f2 over ms, appended to a build buffer
static Note buildBuf[256];
static int buildLen = 0;
static void bStart() { buildLen = 0; }
static void bNote(uint16_t f, uint16_t ms) { if (buildLen < 256) buildBuf[buildLen++] = {f, ms}; }
static void bGlide(uint16_t f1, uint16_t f2, uint16_t ms) {
  int steps = max(1, ms / 15);
  for (int i = 0; i < steps; i++) bNote(f1 + (int32_t)(f2 - f1) * i / steps, 15);
}
static void bPlay() { playNotes(buildBuf, buildLen); }

static void soundTick() {
  if (seqPos >= seqLen) return;
  if (millis() < noteEnd) return;
  if (seqPos < seqLen) {
    const Note &n = seq[seqPos++];
    if (n.freq) buzOn(n.freq); else buzOff();
    noteEnd = millis() + n.ms;
  }
  if (seqPos >= seqLen) { /* silence after last note */ }
}
static void soundStopIfDone() {
  if (seqPos >= seqLen && seqLen && millis() >= noteEnd) { buzOff(); seqLen = 0; }
}

static void sndHello()   { bStart(); bGlide(600, 1400, 150); bNote(0, 60); bGlide(1200, 2200, 120); bPlay(); }
static void sndPoke()    { bStart(); bGlide(700, 1900, 90); bPlay(); }                      // "jump"
static void sndLaugh()   { bStart(); for (int r = 0; r < 2; r++) { for (int i = 0; i < 4; i++) bNote(1500 + i * 320, 35); bNote(0, 60); } bPlay(); }  // blip-blip
static void sndAngry()   { bStart(); bNote(320, 60); bNote(0, 30); bNote(260, 60); bNote(0, 30); bGlide(240, 150, 180); bPlay(); }  // "hit"
static void sndDizzy()   { bStart(); for (int i = 0; i < 3; i++) { bGlide(1500, 700, 120); bGlide(700, 1500, 120); } bPlay(); }
static void sndLonely()  { bStart(); bGlide(1300, 800, 450); bNote(0, 120); bGlide(900, 700, 300); bPlay(); }
static void sndSleep()   { bStart(); bGlide(1200, 300, 700); bPlay(); }
static void sndWake()    { bStart(); bGlide(350, 1500, 350); bNote(0, 50); bNote(1800, 70); bPlay(); }
static void sndStir()    { bStart(); bGlide(500, 700, 150); bPlay(); }                     // sleepy "hm?"
static void sndSnore()   { bStart(); bGlide(260, 330, 400); bNote(0, 200); bGlide(330, 250, 500); bPlay(); }
static void sndPurr(int level) {                                                         // rises while petted
  uint16_t base = 900 + min(level, 20) * 40;
  bStart(); bGlide(base, base + 250, 90); bNote(0, 30); bPlay();
}

// ---------------- melodies ----------------
// Note frequencies (Hz). A small buzzer sounds best around 1-3 kHz, so tunes sit in octaves 5-7.
enum : uint16_t {
  R_ = 0,
  nC5 = 523, nD5 = 587, nE5 = 659, nF5 = 698, nG5 = 784, nA5 = 880, nB5 = 988,
  nC6 = 1047, nD6 = 1175, nE6 = 1319, nF6 = 1397, nG6 = 1568, nA6 = 1760, nB6 = 1976,
  nC7 = 2093, nD7 = 2349, nE7 = 2637, nG7 = 3136,
  nAS5 = 932, nDS6 = 1245, nGS5 = 831, nFS6 = 1480,
};
// Tunes are written in octaves 5-7 and shifted up so they land in the buzzer's
// loud, clear 2-4 kHz band. Set to 1 to play them at the written pitch.
static const uint16_t TUNE_OCTAVE_SHIFT = 2;
struct Tune { const char *name; const uint16_t *notes; const uint8_t *beats; int len; uint16_t beatMs; };

// Original 8-bit / retro-game style tunes (written for this robot)
static const uint16_t helloN[] = {nC5, nE5, nG5, nC6, nE6, nG6, R_, nE6, nC7};                 // power on
static const uint8_t  helloB[] = {1,   1,   1,   1,   1,   1,   1,  1,   4};
static const uint16_t happyN[] = {nC5, nE5, nG5, nC6, nD5, nF5, nA5, nD6, nE5, nG5, nB5, nE6, R_, nC7}; // power-up
static const uint8_t  happyB[] = {1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,   1,  5};
static const uint16_t morningN[] = {nG5, nG5, R_, nG5, nC6, R_, nE6, R_, nG6, nG6, nG6, nC7};    // stage start
static const uint8_t  morningB[] = {1,   1,   1,  1,   2,   1,  2,   1,  1,   1,   1,   4};
static const uint16_t sadN[] = {nG6, nFS6, nF6, nE6, R_, nDS6, nD6, nC6};                        // game over
static const uint8_t  sadB[] = {2,   2,    2,   3,   1,  2,    2,   6};
static const uint16_t victoryN[] = {nC6, nE6, nG6, nC7, nG6, nC7, R_, nE7, nE7, nG7};            // level clear
static const uint8_t  victoryB[] = {1,   1,   1,   2,   1,   2,   1,  1,   1,   5};
static const uint16_t levelN[] = {nC6, R_, nG5, R_, nC6, nE6, nG6, R_, nE6, nC6, nD6, R_, nG5, R_, nB5, nD6, nG6, R_, nD6, nB5, nC6}; // hum: overworld
static const uint8_t  levelB[] = {1,   1,  1,   1,  1,   1,   2,   1,  1,   1,   1,   1,  1,   1,  1,   1,   2,   1,  1,   1,   3};
static const uint16_t lullabyN[] = {nG6, nE6, nC6, R_, nF6, nD6, nB5, R_, nE6, nC6, nG5, nC6};  // 8-bit lullaby
static const uint8_t  lullabyB[] = {2,   2,   4,   1,  2,   2,   4,   1,  2,   2,   2,   6};
static const uint16_t bonusN[] = {nD6, nF6, nA6, nF6, nD6, nF6, nA6, nD7, nC6, nE6, nG6, nE6, nC6, nE6, nG6, nC7}; // hum: bonus round
static const uint8_t  bonusB[] = {1,   1,   1,   1,   1,   1,   1,   2,   1,   1,   1,   1,   1,   1,   1,   3};

#define TUNE(n, N_, B_, ms) {n, N_, B_, (int)(sizeof(N_) / sizeof(N_[0])), ms}
static const Tune TUNES[] = {
  TUNE("hello", helloN, helloB, 50),
  TUNE("happy", happyN, happyB, 40),
  TUNE("morning", morningN, morningB, 85),
  TUNE("sad", sadN, sadB, 120),
  TUNE("victory", victoryN, victoryB, 70),
  TUNE("level", levelN, levelB, 110),
  TUNE("lullaby", lullabyN, lullabyB, 150),
  TUNE("bonus", bonusN, bonusB, 70),
};
#include "custom_tune.h"
#include "fw_version.h"
// gap after each note, in % of the note length (Arduino-tutorial style tunes use 30)
#ifndef CUSTOM_GAP_PCT
#define CUSTOM_GAP_PCT 10
#endif
#ifdef CUSTOM_DIV
static_assert(sizeof(CUSTOM_NOTES) / sizeof(CUSTOM_NOTES[0]) == sizeof(CUSTOM_DIV) / sizeof(CUSTOM_DIV[0]),
              "custom_tune.h: notes and durations of tune 1 must have the same number of entries");
static uint16_t customMs(int i) { return CUSTOM_DIV[i] > 0 ? 1000 / CUSTOM_DIV[i] : 0; }
#else
static_assert(sizeof(CUSTOM_NOTES) / sizeof(CUSTOM_NOTES[0]) == sizeof(CUSTOM_MS) / sizeof(CUSTOM_MS[0]),
              "custom_tune.h: CUSTOM_NOTES and CUSTOM_MS must have the same number of entries");
static uint16_t customMs(int i) { return CUSTOM_MS[i]; }
#endif
static const int CUSTOM_LEN = sizeof(CUSTOM_NOTES) / sizeof(CUSTOM_NOTES[0]);

// generic player: notes at the written pitch, each followed by a gap of CUSTOM_GAP_PCT %
static void playNotesDiv(uint16_t (*noteOf)(int), int len, uint16_t (*msOf)(int), const __FlashStringHelper *name) {
  bStart();
  for (int i = 0; i < len && buildLen < 254; i++) {
    uint16_t ms = msOf(i);
    bNote(noteOf(i), ms);
    bNote(0, ms * CUSTOM_GAP_PCT / 100);
  }
  bPlay();
  Serial.print(F("sing=")); Serial.println(name);
}
static uint16_t customNote(int i) { return CUSTOM_NOTES[i]; }
static void playCustom() { playNotesDiv(customNote, CUSTOM_LEN, customMs, F("custom")); }

#ifdef CUSTOM2_NOTES
static_assert(sizeof(CUSTOM2_NOTES) / sizeof(CUSTOM2_NOTES[0]) == sizeof(CUSTOM2_DIV) / sizeof(CUSTOM2_DIV[0]),
              "custom_tune.h: notes and durations of tune 2 must have the same number of entries");
static uint16_t custom2Ms(int i) { return CUSTOM2_DIV[i] > 0 ? 1000 / CUSTOM2_DIV[i] : 0; }
static uint16_t custom2Note(int i) { return CUSTOM2_NOTES[i]; }
static void playCustom2() { playNotesDiv(custom2Note, sizeof(CUSTOM2_NOTES) / sizeof(CUSTOM2_NOTES[0]), custom2Ms, F("custom2")); }
#else
static void playCustom2() { Serial.println(F("custom2 not set")); }
#endif
static const int TUNE_COUNT = sizeof(TUNES) / sizeof(TUNES[0]);
enum { T_HELLO, T_HAPPY, T_MORNING, T_SAD, T_VICTORY, T_TWINKLE, T_LULLABY, T_ODE };
// beats are in eighth notes; each note sounds 75% and rests 25% so notes don't blur
static void sing(int idx) {
  const Tune &t = TUNES[idx];
  bStart();
  for (int i = 0; i < t.len; i++) {
    uint16_t ms = t.beats[i] * t.beatMs;
    uint16_t on = ms * 75 / 100;                       // short, separated notes read clearer on a buzzer
    bNote(t.notes[i] * TUNE_OCTAVE_SHIFT, on);
    bNote(0, ms - on);
  }
  bPlay();
  Serial.printf("sing=%s\n", t.name);
}


// ---------------- RGB LED ----------------
static void led(uint8_t r, uint8_t g, uint8_t b) { rgbLedWrite(C6_RGB_PIN, r, g, b); }
enum LedFx : uint8_t { FX_NONE, FX_POKE, FX_LAUGH, FX_ANGRY, FX_DIZZY, FX_LONELY, FX_SING };
static uint8_t ledFx = FX_NONE;
static uint32_t ledFxUntil = 0;
static void ledEffect(uint8_t fx, uint32_t ms) { ledFx = fx; ledFxUntil = millis() + ms; }

// ---------------- pet state ----------------
enum State { AWAKE, ASLEEP };
static State state = AWAKE;
static int happiness = 70;  // 0..100
static int energy = 80;     // 0..100
static uint32_t lastInteraction = 0;
static uint32_t exprUntil = 0;     // temporary expression active until
static uint32_t lookBackAt = 0;    // return gaze to centre / idle
static bool petting = false;
static uint32_t petStart = 0, nextPurr = 0;
static int petLevel = 0;
static uint32_t nextLonely = 0, nextSnore = 0;
static unsigned char baseMood = DEFAULT;

// Claude Code monitor state (filled by HTTP / serial, shown by ccTick)
enum CcState : uint8_t { CC_IDLE, CC_THINKING, CC_WORKING, CC_WAITING, CC_DONE };
static const char *CC_NAMES[] = {"idle", "thinking", "working", "waiting", "done"};
static uint8_t ccShown = CC_IDLE;
static uint32_t ccSince = 0;
static bool ccAcked = false;
static char ccTool[20] = "";
static bool portalOn = false;
static int batPct = -1;

// device identity + pairing
static char devId[5] = "0000";                   // last 2 bytes of the MAC, e.g. "3f2a"
static char apName[20] = "DeskPet-0000";         // setup Wi-Fi name
static char apPass[10] = "";                     // setup Wi-Fi password (random, stored)
static bool netUpFlag = false;
static bool pairing = false;                     // pairing mode: code shown on screen
static uint32_t pairUntil = 0;
static char pairCode[7] = "";
static int pairFails = 0;
static uint32_t pairLockUntil = 0;
static String pairedKeys;                        // comma-separated access keys
static uint32_t pairedFlashUntil = 0;
// QR bitmap for the setup screen
static uint8_t qrSize = 0;
static uint8_t qrBits[(57 * 57 + 7) / 8];

// Claude usage (sent by the Mac status-line script to /usage)
static UsageWin usage5 = {}, usage7 = {};          // 5-hour session, 7-day weekly
static int32_t epochOffset = 0;                    // unix time = millis()/1000 + epochOffset
static bool haveEpoch = false;
static uint32_t usageShowUntil = 0, usageShowAt = 0;
static uint32_t nowEpoch() { return haveEpoch ? millis() / 1000 + epochOffset : 0; }
static void showUsage(uint32_t ms) { usageShowAt = 0; usageShowUntil = millis() + ms; }
static uint32_t usageAt = 0;                       // millis() of the last usage update
static uint32_t usageMeasured = 0;                 // unix time the numbers were measured (may be older than usageAt)
static const uint32_t USAGE_STALE_MS = 15UL * 60 * 1000;
static uint32_t usageAgeSec() {
  if (usageMeasured && haveEpoch) { int32_t a = (int32_t)(nowEpoch() - usageMeasured); return a < 0 ? 0 : a; }
  return usageAt ? (millis() - usageAt) / 1000 : 0xFFFFFFFF;
}
static bool usageFresh() { return usageAt && usageAgeSec() * 1000UL < USAGE_STALE_MS; }
// share of a window that has already passed (0..1), from its reset time
static float windowElapsed(const UsageWin &u, uint32_t windowSec) {
  if (!haveEpoch || !u.resetAt) return -1;
  int32_t left = (int32_t)(u.resetAt - nowEpoch());
  if (left < 0) return 1;
  float e = 1.0f - (float)left / windowSec;
  return e < 0 ? 0 : (e > 1 ? 1 : e);
}
// usage mood: 0 = fine, 1 = using faster than the clock (ahead of pace), 2 = nearly out (>= 90%)
static int usageMood() {
  if (!usage5.has || !usageFresh()) return 0;
  if (usage5.pct >= 90) return 2;
  float e = windowElapsed(usage5, 5 * 3600);
  if (e >= 0 && usage5.pct >= 40 && usage5.pct > e * 100 + 15) return 1;
  return 0;
}
static void usageUpdated() { usageAt = millis(); }
// Claude "waiting" details
static char waitKind = 'w';                        // q = question, p = permission, w = waiting for input
static uint32_t waitSince = 0;
static bool waitEscalated = false;
static uint32_t busySince = 0, nextCheerAt = 0;    // long-work cheering
static char cheerMsg[24] = "";
static uint32_t cheerUntil = 0;
static uint32_t celebratedReset = 0;

// ---- monitor mode: stats of the computer, sent by deskpet every 2 s (@sys ...) ----
static bool sysMode = false;
struct SysStats { float cpu, ram, gpu, disk, up, dn, bat, chg, tc, idle; char clk[8]; uint32_t at; };   // idle = s since last keyboard/mouse
static SysStats sysv = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, "", 0};
static uint8_t cpuHist[64];
static uint8_t cpuHistN = 0;
static void setSysMode(bool on, bool save) {
  sysMode = on;
  (void)save;
  Serial.printf("sys=%s\n", on ? "on" : "off");
}

// ---- pixel character (Claude mode only) ----
static uint8_t petChar = 0;                        // 0 = Mochi, 1 = Bitbot
static int8_t forcedPose = -1;
static uint32_t forcedUntil = 0;
static int currentPose() {
  uint32_t now = millis();
  if (forcedPose >= 0 && now < forcedUntil) return forcedPose;   // "pose <name>" preview only
  return -1;
}
static bool drawPetScreen() {
  int p = currentPose();
  if (p < 0) return false;
  canvas->fillScreen(RGB565(20, 16, 16));
  drawPixelPet(petChar, p, millis());
  {                                                                  // preview label
    char buf[32];
    snprintf(buf, sizeof(buf), "%s: %s", petChar ? "Bitbot" : "Mochi", POSE_NAMES[p]);
    canvas->setTextSize(2);
    canvas->setTextColor(RGB565(200, 200, 200));
    canvas->setCursor((SCR_W - strlen(buf) * 12) / 2, SCR_H - 18);
    canvas->print(buf);
  }
  return true;
}

// ---- Claude-mode looks: the normal eyes on an orange face, with effects inside the eyes ----
enum Look : int8_t { L_NONE = -1, L_IDLE, L_THINK, L_WORK, L_QUESTION, L_PERMISSION, L_DONE, L_FIRE, L_MAXED, L_COUNT };
static const char *LOOK_NAMES[L_COUNT] = {"idle", "thinking", "working", "question", "permission", "done", "on fire", "maxed out"};
static int8_t lastLook = L_NONE;
static const uint32_t DEMO_STEP_MS = 3500;
static int currentLook() {
  uint32_t now = millis();
  if (forceLook >= 0 && forceLook < L_COUNT) return forceLook;
  if (demoStart) { uint32_t i = (now - demoStart) / DEMO_STEP_MS; if (i < L_COUNT) return i; demoStart = 0; }
  if (!ccColor) return L_NONE;                     // pet mode: normal eyes
  bool full = usage5.has && usageFresh() && usage5.pct >= 100;
  bool hot = usageMood() == 2;
  switch (ccShown) {
    case CC_THINKING: return full ? L_MAXED : hot ? L_FIRE : L_THINK;
    case CC_WORKING:  return full ? L_MAXED : hot ? L_FIRE : L_WORK;
    case CC_WAITING:  return waitKind == 'p' ? L_PERMISSION : waitKind == 'q' ? L_QUESTION : L_IDLE;
    case CC_DONE:     return L_DONE;
    default:          return L_IDLE;
  }
}

static int clampi(int v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }
static void bump(int dh, int de) { happiness = clampi(happiness + dh); energy = clampi(energy + de); }

static const char *moodName(unsigned char m) {
  switch (m) { case TIRED: return "tired"; case ANGRY: return "angry"; case HAPPY: return "happy"; default: return "default"; }
}

static void printStatus() {
  Serial.printf("state=%s happiness=%d energy=%d mood=%s petting=%d volume=%d color=%s\n",
                state == AWAKE ? "awake" : "asleep", happiness, energy, moodName(baseMood),
                petting, volume, PALETTES[paletteIndex].name);
}

static void setExpression(unsigned char mood, uint32_t ms) {
  eyes.setMood(mood);
  exprUntil = millis() + ms;
}

static void lookAt(unsigned char pos, uint32_t ms) {
  eyes.setIdleMode(OFF);
  eyes.setPosition(pos);
  lookBackAt = millis() + ms;
}

// fully dark while sleeping: screen backlight + LED off after SCREEN_OFF_AFTER_MS
static const uint32_t SCREEN_OFF_AFTER_MS = 2UL * 60 * 1000;
static const uint32_t IDLE_SLEEP_S = 10 * 60;           // fall asleep after 10 min with no touch / Claude work
static uint32_t darkAt = 0;
static bool screenDark = false;
static void goToSleep() {
  if (state == ASLEEP) return;
  state = ASLEEP;
  petting = false;
  eyes.setIdleMode(OFF);
  eyes.setAutoblinker(OFF);
  eyes.setHFlicker(OFF);
  eyes.setSweat(OFF);
  eyes.setMood(TIRED);
  eyes.setPosition(DEFAULT);
  eyes.close();
  sing(T_LULLABY);
  analogWrite(C6_LCD_BL_PIN, C6_BL_PWM / 6);       // dim the screen while asleep (saves battery)
  darkAt = millis() + SCREEN_OFF_AFTER_MS;          // then fully dark a little later
  screenDark = false;
  nextSnore = millis() + 4000;
  Serial.println(F("event=sleep"));
}

static bool quietWake = false;
static void wakeUp() {
  if (state == AWAKE) return;
  state = AWAKE;
  eyes.open();
  eyes.setAutoblinker(ON, 3, 2);
  eyes.setIdleMode(ON, 2, 3);
  eyes.setMood(DEFAULT);
  lastInteraction = millis();
  exprUntil = 0;
  analogWrite(C6_LCD_BL_PIN, C6_BL_PWM);
  screenDark = false;
  darkAt = 0;
  if (!quietWake) sing(T_MORNING);
  quietWake = false;
  Serial.println(F("event=wake"));
}

// ---------------- reactions ----------------
#include "apps.h"               // main menu: games, focus timer, settings; break reminder (touch only)

static uint32_t volScreenUntil = 0;               // volume screen open until (tap 6 times)
static void onTaps(int n) {
  lastInteraction = millis();
  if (breakShowing()) { breakDismiss(true); sndPoke(); return; }   // break reminder: OK, ask again in 10 min
  if (volScreenUntil && millis() < volScreenUntil) {   // volume screen: every tap = one step louder, wraps to mute
    setVolume((volume + n) % (VOL_MAX + 1), true);
    sndPoke();
    volScreenUntil = millis() + 5000;
    return;
  }
  if (ccShown != CC_IDLE && n == 3) {               // Claude mode: triple tap -> usage screen for 10 s
    if (ccShown == CC_WAITING) { ccAcked = true; buzOff(); seqLen = 0; }
    showUsage(10000);
    Serial.println(F("event=usage_screen"));
    return;
  }
  if (ccShown == CC_WAITING && !ccAcked) {          // "I saw it" -> stop calling
    ccAcked = true;
    buzOff(); seqLen = 0;
    eyes.setHFlicker(OFF);
    eyes.setSweat(OFF);
    eyes.blink();
    Serial.println(F("event=cc_ack"));
    return;
  }
  if (state == ASLEEP) {
    if (n >= 2) { wakeUp(); return; }
    // a touch lights the screen dimly for 5 s so you can see it is asleep
    analogWrite(C6_LCD_BL_PIN, C6_BL_PWM / 6);
    screenDark = false;
    darkAt = millis() + 5000;
    // stir: peek with one eye, mumble, close again
    eyes.open(true, false);
    sndStir();
    exprUntil = millis() + 900;  // used to close again
    Serial.println(F("event=stir"));
    return;
  }
  if (n == 4) { appEnter(); sndPoke(); return; }    // 4 taps: main menu
  if (n == 6) { volScreenUntil = millis() + 5000; sndPoke(); Serial.println(F("event=volume_screen")); return; }
  if (n == 2) {                                     // double tap: monitor mode on/off
    setSysMode(!sysMode, true);
    sndPoke();
    ledEffect(FX_POKE, 500);
    if (!sysMode) { eyes.blink(); setExpression(HAPPY, 1500); }
    return;
  }
  if (sysMode) return;                              // monitor on screen: other taps do nothing
  eyes.setHFlicker(OFF);
  eyes.setSweat(OFF);
  if (n == 1) {
    static const unsigned char dirs[] = {N, NE, E, SE, S, SW, W, NW};
    eyes.blink();
    eyes.setCuriosity(true);
    lookAt(dirs[random(8)], 1200);
    setExpression(DEFAULT, 1200);
    sndPoke();
    ledEffect(FX_POKE, 500);
    bump(+3, -1);
    Serial.println(F("event=poke"));
  } else if (n <= 3) {
    setExpression(HAPPY, 2500);
    eyes.anim_laugh();
    sndLaugh();
    ledEffect(FX_LAUGH, 2500);
    bump(+8, -2);
    Serial.println(F("event=laugh"));
  } else if (n <= 5) {
    setExpression(ANGRY, 3000);
    eyes.setHFlicker(ON, 3);
    lookAt(DEFAULT, 3000);
    sndAngry();
    ledEffect(FX_ANGRY, 3000);
    bump(-10, -2);
    Serial.println(F("event=annoyed"));
  } else {
    setExpression(TIRED, 3500);
    eyes.anim_confused();
    eyes.setSweat(ON);
    sndDizzy();
    ledEffect(FX_DIZZY, 3500);
    bump(-5, -4);
    Serial.println(F("event=dizzy"));
  }
}

static void petStartEv() {
  lastInteraction = millis();
  if (state == ASLEEP) return;
  petting = true;
  petStart = millis();
  petLevel = 0;
  nextPurr = 0;
  eyes.setHFlicker(OFF);
  eyes.setSweat(OFF);
  eyes.setMood(HAPPY);
  lookAt(DEFAULT, 600000);
  Serial.println(F("event=pet_start"));
}

static void petTick() {
  uint32_t now = millis();
  lastInteraction = now;
  if (now >= nextPurr) {
    nextPurr = now + 320;
    petLevel++;
    bump(+1, 0);
    sndPurr(petLevel);
  }
  if (now - petStart > 6000 && ccShown == CC_IDLE) {  // petted to sleep
    petting = false;
    goToSleep();
  }
}

static void petEnd() {
  if (!petting) return;
  petting = false;
  setExpression(HAPPY, 3000);
  if (millis() - petStart > 2500) sing(T_HAPPY);   // a good long pet earns a song
  lookBackAt = millis() + 500;
  Serial.println(F("event=pet_end"));
}

// ---------------- touch gesture detection ----------------
static bool wasDown = false;
static uint32_t pressAt = 0, lastTapAt = 0;
static int tapCount = 0;
static bool holdHandled = false;

static void touchTick() {
  uint32_t now = millis();
  bool down = digitalRead(TOUCH_PIN) == HIGH;
  if (appOn() || breakShowing()) {                  // menus / games / timer: react on touch-down, no tap counting
    appTouch(down && !wasDown, down);
    wasDown = down; tapCount = 0;
    return;
  }
  if (down && !wasDown) { pressAt = now; holdHandled = false; }
  if (down) {
    uint32_t dur = now - pressAt;
    if (state == AWAKE) {
      if (!petting && !holdHandled && dur > 700 && !sysMode) { holdHandled = true; tapCount = 0; petStartEv(); }
      if (petting) petTick();
    } else if (!holdHandled && dur > 1500) {
      holdHandled = true; tapCount = 0; wakeUp();
    }
  }
  if (!down && wasDown) {
    uint32_t dur = now - pressAt;
    if (petting) petEnd();
    else if (!holdHandled && dur > 25) { tapCount++; lastTapAt = now; }
  }
  if (tapCount && !down && now - lastTapAt > 380) { onTaps(tapCount); tapCount = 0; }
  wasDown = down;
}

// ---------------- life simulation ----------------
static void lifeTick() {
  uint32_t now = millis();
  static uint32_t lastSec = 0;
  if (now - lastSec < 1000) return;
  lastSec = now;
  static uint32_t secs = 0;
  secs++;

  if (appOn()) return;                               // menu / game / timer: no moods, no dozing off
  if (ccShown != CC_IDLE) return;                    // Claude mode: no lonely / hum / auto-sleep
  if (sysMode && state == AWAKE) return;             // monitor mode: stays on, no pet moods
  if (state == AWAKE) {
    uint32_t idleS = (now - lastInteraction) / 1000;
    if (secs % 25 == 0) bump(0, -1);                    // gets tired slowly
    if (idleS > 20 && secs % 15 == 0) bump(-1, 0);      // gets lonely when ignored
    if (energy <= 8 && !petting) { goToSleep(); return; }
    if (idleS >= IDLE_SLEEP_S && !petting) {          // nobody around for a while: doze off quietly
      nextQuiet = true;
      Serial.println(F("event=idle_sleep"));
      goToSleep();
      return;
    }

    // temporary expression finished -> back to the base mood
    if (exprUntil && now > exprUntil && !petting) {
      exprUntil = 0;
      eyes.setHFlicker(OFF);
      eyes.setSweat(OFF);
      eyes.setCuriosity(false);
    }
    unsigned char m = DEFAULT;
    if (energy < 25 || happiness < 30) m = TIRED;   // sleepy or sad
    int um = usageMood();
    if (um >= 1) m = TIRED;                          // usage running hot: looks worn out
    if (!exprUntil && !petting) eyes.setSweat(um == 2 ? ON : OFF);   // nearly out: sweating
    else if (happiness > 75) m = HAPPY;
    baseMood = m;
    if (!exprUntil && !petting) eyes.setMood(m);

    // lonely: look down, sigh and call out now and then
    // (every 4-7 min; only the first 3 times make a sound, and quietly)
    static int sadCalls = 0;
    if (happiness >= 30) sadCalls = 0;                 // cheered up: reset
    if (happiness < 30 && !petting && now > nextLonely) {
      nextLonely = now + 240000 + random(180000);
      lookAt(S, 2500);
      bool withSound = sadCalls < 3;
      if (withSound) {
        sadCalls++;
        nextQuiet = true;
        if (random(2)) sndLonely(); else sing(T_SAD);
      }
      ledEffect(FX_LONELY, 6000);
      Serial.printf("event=lonely sound=%d\n", withSound ? 1 : 0);
    }
    // content and left alone: hums a tune to itself now and then
    static uint32_t nextHum = 90000;
    if (happiness > 80 && energy > 30 && !petting && idleS > 30 && now > nextHum) {
      nextHum = now + 90000 + random(90000);
      static const int hums[] = {T_TWINKLE, T_ODE, T_HAPPY};
      sing(hums[random(3)]);
      ledEffect(FX_SING, 5000);
      setExpression(HAPPY, 4000);
    }
    // just reached full happiness: celebrate
    static bool wasFull = false;
    if (happiness >= 100 && !wasFull && !petting) { if (CUSTOM_PLAY_ON_FULL) playCustom(); else sing(T_VICTORY); eyes.anim_laugh(); ledEffect(FX_DIZZY, 2500); }
    wasFull = happiness >= 100;
    // sleepy: slow blinks / yawns
    if (energy < 25 && !petting && random(12) == 0) eyes.blink();
  } else {
    if (secs % 3 == 0) bump(0, +1);                    // recharge while asleep (silently)
    if (exprUntil && now > exprUntil) { exprUntil = 0; eyes.close(); }   // after stir

    // stays asleep until touched or Claude starts working (no waking up by itself at night)
  }
}

// LED mood colours. Reactions set a short-lived LED effect; otherwise the colour follows the base mood.
//   idle = cyan          happy = warm yellow     poke = white flash     laugh = yellow/orange flicker
//   pet = pink pulse     annoyed = red blink     dizzy = rainbow spin   lonely/sad = blue slow pulse
//   sleepy = dim violet  asleep = very dim purple, slow breathing

static void ledScaled(float r, float g, float b, float k) {
  led((uint8_t)constrain(r * k, 0, 255), (uint8_t)constrain(g * k, 0, 255), (uint8_t)constrain(b * k, 0, 255));
}
static void ledHue(float h, float k) {          // h 0..1
  float r = fabsf(h * 6 - 3) - 1, g = 2 - fabsf(h * 6 - 2), b = 2 - fabsf(h * 6 - 4);
  ledScaled(constrain(r, 0, 1) * 90, constrain(g, 0, 1) * 90, constrain(b, 0, 1) * 90, k);
}

static void ledTick() {
  uint32_t now = millis();
  static uint32_t last = 0;
  if (now - last < 30) return;
  last = now;
  float slow = 0.5f + 0.5f * sinf(now / 1400.0f);   // calm breathing
  float fast = 0.5f + 0.5f * sinf(now / 120.0f);    // lively flicker

  if (ledFx != FX_NONE && now > ledFxUntil) ledFx = FX_NONE;

  if (state == ASLEEP) {                                   // quiet night light, then fully dark
    if (screenDark) led(0, 0, 0); else ledScaled(10, 0, 18, 0.25f + 0.75f * slow);
    return;
  }
  { float r, g, b; if (appLed(now, r, g, b)) { ledScaled(r, g, b, 1); return; } }   // menus / games / timer / break
  if (petting)         { ledScaled(110, 12, 60, 0.55f + 0.45f * fast); return; }
  switch (ccShown) {
    case CC_THINKING: ledScaled(0, 45, 120, ((now / 700) % 2) ? 1.0f : 0.08f); return;      // light blue, slow blink
    case CC_WORKING:  ledScaled(0, 120, 25, 1); return;                                    // green
    case CC_WAITING:
      if (ccAcked)              { ledScaled(130, 95, 0, 0.25f + 0.3f * slow); return; }
      if (waitEscalated)        { ledScaled(140, 40, 0, ((now / 120) % 2) ? 1.0f : 0.05f); return; }   // fast orange
      if (waitKind == 'w')      { ledScaled(130, 95, 0, 0.15f + 0.85f * slow); return; }              // calm pulse
      if (waitKind == 'p')      { ledScaled(140, 70, 0, ((now / 220) % 2) ? 1.0f : 0.05f); return; }
      ledScaled(130, 95, 0, ((now / 300) % 2) ? 1.0f : 0.05f); return;                                // question

    case CC_DONE:     if (now - ccSince < 700) { ledScaled(0, 130, 30, 1); return; } break; // one green flash
    default: break;
  }
  switch (ledFx) {
    case FX_POKE:   ledScaled(90, 90, 90, 1); return;
    case FX_LAUGH:  ledScaled(110, 55 + 35 * fast, 0, 1); return;
    case FX_ANGRY:  ledScaled(120, 0, 0, ((now / 150) % 2) ? 1.0f : 0.15f); return;
    case FX_DIZZY:  ledHue((now % 900) / 900.0f, 1); return;
    case FX_LONELY: ledScaled(0, 15, 90, 0.2f + 0.8f * slow); return;
    case FX_SING:   ledHue(0.33f + 0.2f * fast, 0.8f); return;
    default: break;
  }
  if (sysMode && !ccColor && sysv.cpu >= 0) {             // monitor mode: LED = CPU load
    float c = sysv.cpu;
    if (c < 50)      ledScaled(0, 90, 30, 0.6f);
    else if (c < 80) ledScaled(110, 80, 0, 0.8f);
    else             ledScaled(130, 15, 0, 0.6f + 0.4f * fast);
    return;
  }
  int um = usageMood();
  if (um == 2)              { ledScaled(130, 25, 0, 0.3f + 0.7f * fast); return; }   // nearly out of usage
  if (um == 1)              { ledScaled(120, 70, 0, 0.4f + 0.6f * slow); return; }   // using faster than the clock
  if (energy < 25)          ledScaled(35, 0, 60, 0.5f + 0.3f * slow);   // sleepy
  else if (happiness < 30)  ledScaled(0, 15, 90, 0.3f + 0.5f * slow);   // sad
  else if (happiness > 75)  ledScaled(100, 65, 0, 1);                   // happy
  else                      ledScaled(0, 70, 80, 1);                    // idle
}

// ---------------- overlay: hearts & zzz ----------------
static void heart(int x, int y, int s, uint16_t c) {
  canvas->fillCircle(x - s / 2, y, s / 2, c);
  canvas->fillCircle(x + s / 2, y, s / 2, c);
  canvas->fillTriangle(x - s, y + s / 6, x + s, y + s / 6, x, y + s + s / 3, c);
}

static void eyeBox(int e, int &x, int &y, int &w, int &h) {
  if (e == 0) { x = eyes.eyeLx; y = eyes.eyeLy; w = eyes.eyeLwidthCurrent; h = eyes.eyeLheightCurrent; }
  else        { x = eyes.eyeRx; y = eyes.eyeRy; w = eyes.eyeRwidthCurrent; h = eyes.eyeRheightCurrent; }
}
static void drawDrop(int x, int y, uint16_t c) {
  canvas->fillCircle(x, y + 6, 5, c);
  canvas->fillTriangle(x - 5, y + 5, x + 5, y + 5, x, y - 4, c);
  canvas->fillRect(x - 2, y + 4, 2, 2, RGB565(220, 240, 255));
}
static void drawEyeFx() {
  int l = lastLook;
  if (l < 0) return;
  uint32_t t = millis();
  for (int e = 0; e < 2; e++) {
    int x, y, w, h;
    eyeBox(e, x, y, w, h);
    if (w < 24 || h < 24) continue;                      // blinking: nothing to show
    int ix = x + 8, iy = y + 8, iw = w - 16, ih = h - 16;
    if (l == L_THINK) {                                  // "?" cut out of the eye, follows it around
      int sz = ih >= 64 ? 7 : ih >= 44 ? 5 : 3;
      canvas->setTextSize(sz);
      canvas->setTextColor(curPal().bg);
      canvas->setCursor(x + (w - 5 * sz) / 2, y + (h - 7 * sz) / 2);
      canvas->print("?");
    } else if (l == L_FIRE) {                            // flickering flames inside the eye
      const int cw = 6;
      for (int cx = ix, k = 0; cx < ix + iw; cx += cw, k++) {
        float ph = 0.5f + 0.5f * sinf(t / 85.0f + k * 1.9f + e * 0.7f);
        float ph2 = 0.5f + 0.5f * sinf(t / 140.0f + k * 0.8f);
        int fh = (int)(ih * (0.30f + 0.45f * ph + 0.2f * ph2));
        if (fh > ih) fh = ih;
        int colw = min(cw, ix + iw - cx);
        canvas->fillRect(cx, iy + ih - fh, colw, fh, RGB565(225, 45, 20));
        int oh = fh * 3 / 4; canvas->fillRect(cx, iy + ih - oh, colw, oh, RGB565(255, 135, 20));
        int yh = fh * 2 / 5; canvas->fillRect(cx, iy + ih - yh, colw, yh, RGB565(255, 225, 70));
        if (((t / 70) + k) % 5 == 0 && fh + 6 < ih) canvas->fillRect(cx + 1, iy + ih - fh - 6, 3, 3, RGB565(255, 160, 40));
      }
    } else if (l == L_WORK) {                            // code scrolling up inside the eye
      const int lh = 10;
      int scroll = (t / 35) % lh;
      uint32_t base = t / (35 * lh);
      static const uint16_t cols[4] = {RGB565(90, 225, 120), RGB565(255, 150, 60), RGB565(225, 225, 225), RGB565(110, 170, 255)};
      for (int r = 0; r * lh - scroll < ih; r++) {
        int y0 = iy + r * lh - scroll;
        if (y0 < iy || y0 + 5 > iy + ih) continue;
        uint32_t k = base + r + e * 7;
        int indent = (int)((k * 7) % 4) * 6;
        int len = 10 + (int)((k * 37) % 5) * 9;
        if (indent + len > iw) len = iw - indent;
        if (len > 0) canvas->fillRect(ix + indent, y0, len, 5, cols[k % 4]);
        if ((k % 3) == 0 && indent + len + 14 < iw) canvas->fillRect(ix + indent + len + 4, y0, 10, 5, cols[(k + 2) % 4]);
      }
    }
  }
  if (l == L_MAXED) {                                    // sweat drops running down beside the eyes
    uint16_t blue = RGB565(70, 160, 255);
    float p1 = (t % 1400) / 1400.0f, p2 = ((t + 700) % 1400) / 1400.0f;
    drawDrop(eyes.eyeRx + eyes.eyeRwidthCurrent + 10, eyes.eyeRy + 4 + (int)(p1 * 50), blue);
    drawDrop(eyes.eyeLx - 12, eyes.eyeLy + 10 + (int)(p2 * 44), blue);
  }
  if (demoStart && l >= 0) {                             // demo label
    canvas->setTextSize(2);
    canvas->setTextColor(RGB565(0, 0, 0));
    int n = strlen(LOOK_NAMES[l]);
    canvas->setCursor((SCR_W - n * 12) / 2, SCR_H - 18);
    canvas->print(LOOK_NAMES[l]);
  }
}

static uint16_t loadColor(float v) {
  return v < 60 ? RGB565(40, 210, 110) : v < 85 ? RGB565(255, 160, 0) : RGB565(255, 60, 50);
}
static void fmtRate(char *out, size_t n, float bps) {
  if (bps < 0) snprintf(out, n, "--");
  else if (bps < 1024) snprintf(out, n, "%.0f B/s", bps);
  else if (bps < 1024 * 1024) snprintf(out, n, "%.0f KB/s", bps / 1024);
  else snprintf(out, n, "%.1f MB/s", bps / 1048576);
}
static void sysRow(int y, const char *label, float v) {
  canvas->setTextSize(2);
  canvas->setTextColor(RGB565(170, 175, 185));
  canvas->setCursor(8, y);
  canvas->print(label);
  int bx = 64, bw = 190, bh = 12, by = y + 2;
  canvas->drawRoundRect(bx, by, bw, bh, 4, RGB565(70, 74, 82));
  char buf[8];
  if (v < 0) { snprintf(buf, sizeof(buf), "n/a"); }
  else {
    int w = (int)((bw - 4) * constrain(v, 0.0f, 100.0f) / 100.0f);
    if (w > 0) canvas->fillRoundRect(bx + 2, by + 2, w, bh - 4, 3, loadColor(v));
    snprintf(buf, sizeof(buf), "%d%%", (int)(v + 0.5f));
  }
  canvas->setTextColor(RGB565(235, 235, 240));
  canvas->setCursor(SCR_W - 8 - strlen(buf) * 12, y);
  canvas->print(buf);
}
static bool drawSysScreen() {
  if (!sysMode || ccColor || demoStart || state != AWAKE) return false;
  canvas->fillScreen(RGB565(8, 10, 14));
  bool fresh = sysv.at && millis() - sysv.at < 6000;
  if (!fresh) {
    canvas->setTextSize(2);
    canvas->setTextColor(RGB565(170, 175, 185));
    canvas->setCursor(28, 64);  canvas->print("Waiting for computer...");
    canvas->setTextSize(1);
    canvas->setCursor(28, 92);  canvas->print("Make sure deskpet is installed and running.");
    canvas->setCursor(28, 106); canvas->print("Tap the head twice to go back to the pet.");
    return true;
  }
  // clock + battery / temperature
  canvas->setTextSize(3);
  canvas->setTextColor(RGB565(255, 255, 255));
  canvas->setCursor(8, 6);
  canvas->print(sysv.clk);
  canvas->setTextSize(1);
  canvas->setTextColor(RGB565(170, 175, 185));
  int ix = 8, iy = 32;
  if (sysv.bat >= 0) {
    uint16_t c = sysv.bat < 20 ? RGB565(255, 60, 50) : RGB565(170, 175, 185);
    canvas->drawRect(ix, iy, 20, 9, c); canvas->fillRect(ix + 20, iy + 2, 2, 5, c);
    canvas->fillRect(ix + 2, iy + 2, max(1, (int)(16 * sysv.bat / 100)), 5, sysv.chg > 0 ? RGB565(40, 210, 110) : c);
    canvas->setCursor(ix + 26, iy + 1);
    canvas->printf("%d%%%s", (int)sysv.bat, sysv.chg > 0 ? " +" : "");
    ix += 70;
  }
  if (sysv.tc >= 0) { canvas->setCursor(ix, iy + 1); canvas->printf("CPU %dC", (int)sysv.tc); }
  // CPU sparkline (last ~2 min)
  int gx = 150, gy = 6, gw = 162, gh = 34;
  canvas->drawRect(gx, gy, gw, gh, RGB565(40, 44, 52));
  for (int i = 0; i < cpuHistN; i++) {
    int h = cpuHist[i] * (gh - 2) / 100;
    int x = gx + gw - 1 - (cpuHistN - i) * 2 - 1;
    if (x > gx && h > 0) canvas->fillRect(x, gy + gh - 1 - h, 2, h, loadColor(cpuHist[i]));
  }
  canvas->setCursor(gx + 4, gy + 3);
  canvas->setTextColor(RGB565(120, 125, 135));
  canvas->print("CPU");
  // bars
  sysRow(48, "CPU", sysv.cpu);
  sysRow(72, "RAM", sysv.ram);
  sysRow(96, "GPU", sysv.gpu);
  sysRow(120, "DSK", sysv.disk);
  // network
  char up[16], dn[16];
  fmtRate(up, sizeof(up), sysv.up);
  fmtRate(dn, sizeof(dn), sysv.dn);
  canvas->setTextSize(1);
  canvas->setTextColor(RGB565(170, 175, 185));
  canvas->setCursor(8, 150);
  canvas->printf("NET  up %s   down %s", up, dn);
  return true;
}

static bool drawVolScreen() {
  if (!volScreenUntil) return false;
  if (millis() >= volScreenUntil) { volScreenUntil = 0; return false; }
  canvas->fillScreen(RGB565(8, 10, 14));
  canvas->setTextSize(3);
  canvas->setTextColor(RGB565(255, 255, 255));
  canvas->setCursor(16, 14);
  canvas->print(volume == 0 ? "Sound off" : "Volume");
  for (int i = 1; i <= VOL_MAX; i++) {               // 5 rising bars
    int w = 40, gap = 12, h = 14 + i * 14;
    int x = 16 + (i - 1) * (w + gap), y = 128 - h;
    uint16_t c = i <= volume ? RGB565(0, 200, 240) : RGB565(40, 44, 52);
    canvas->fillRoundRect(x, y, w, h, 5, c);
  }
  canvas->setTextSize(1);
  canvas->setTextColor(RGB565(170, 175, 185));
  canvas->setCursor(16, 146);
  canvas->print("Tap = louder (after 5 it turns off).  Wait 5 s to close.");
  return true;
}

static void drawStatusLine(const char *txt, uint16_t c) {
  canvas->setTextSize(2);
  canvas->setTextColor(c);
  int w = strlen(txt) * 12;
  canvas->setCursor((SCR_W - w) / 2, SCR_H - 18);
  canvas->print(txt);
}
static void fmtLeft(char *out, size_t n, int32_t secs) {
  if (secs < 0) secs = 0;
  if (secs >= 86400) snprintf(out, n, "%ldd %ldh", (long)(secs / 86400), (long)((secs % 86400) / 3600));
  else if (secs >= 3600) snprintf(out, n, "%ldh %ldm", (long)(secs / 3600), (long)((secs % 3600) / 60));
  else snprintf(out, n, "%ldm", (long)(secs / 60));
}
static void drawUsageRow(int y, const char *label, const UsageWin &u, uint32_t windowSec) {
  canvas->setTextSize(2);
  canvas->setTextColor(RGB565(200, 200, 200));
  canvas->setCursor(10, y);
  canvas->print(label);
  bool expired = u.has && haveEpoch && u.resetAt && nowEpoch() >= u.resetAt;
  char buf[40];
  if (!u.has) snprintf(buf, sizeof(buf), "--");
  else if (expired) snprintf(buf, sizeof(buf), "reset");
  else snprintf(buf, sizeof(buf), "%d%%", (int)(u.pct + 0.5f));
  canvas->setCursor(SCR_W - 10 - strlen(buf) * 12, y);
  canvas->print(buf);
  // bar
  int bx = 10, by = y + 20, bw = SCR_W - 20, bh = 14;
  canvas->drawRoundRect(bx, by, bw, bh, 4, RGB565(90, 90, 90));
  if (u.has && !expired) {
    float p = constrain(u.pct, 0.0f, 100.0f);
    // always bright colours; old numbers are flagged by the "Stale" text under the bar
    uint16_t c = p >= 90 ? RGB565(255, 40, 40) : p >= 70 ? RGB565(255, 150, 0) : RGB565(0, 230, 90);
    int w = (int)((bw - 4) * p / 100.0f);
    if (w > 0) canvas->fillRoundRect(bx + 2, by + 2, w, bh - 4, 3, c);
    // pace marker: how much of the window has passed
    float e = windowElapsed(u, windowSec);
    if (e >= 0) {
      int mx = bx + 2 + (int)((bw - 4) * e);
      canvas->fillRect(mx, by - 3, 2, bh + 6, RGB565(255, 255, 255));
    }
  }
  if (u.has && !expired) {
    canvas->setTextSize(1);
    canvas->setCursor(10, by + bh + 4);
    if (!usageFresh()) {
      char ago[16];
      fmtLeft(ago, sizeof(ago), (int32_t)usageAgeSec());
      canvas->setTextColor(RGB565(255, 170, 0));
      canvas->printf("Stale - updated %s ago", ago);
    } else {
      canvas->setTextColor(RGB565(150, 150, 150));
      char left[16] = "";
      if (haveEpoch && u.resetAt) fmtLeft(left, sizeof(left), (int32_t)(u.resetAt - nowEpoch()));
      if (u.when[0] && left[0]) canvas->printf("resets %s - in %s", u.when, left);
      else if (u.when[0]) canvas->printf("resets %s", u.when);
    }
  }
}
static void drawUsageScreen() {
  canvas->fillScreen(RGB565(0, 0, 0));
  canvas->setTextSize(2);
  canvas->setTextColor(RGB565(255, 120, 0));
  canvas->setCursor(10, 6);
  canvas->print("Claude usage");
  if (!usage5.has && !usage7.has) {
    canvas->setTextColor(RGB565(150, 150, 150));
    canvas->setCursor(10, 60);
    canvas->print("No usage data yet");
    canvas->setTextSize(1);
    canvas->setCursor(10, 92);
    canvas->print("Usage comes from Claude Code in a terminal.");
    canvas->setCursor(10, 106);
    canvas->print("Run  claude  once and it will appear here.");
    return;
  }
  drawUsageRow(34, "Session", usage5, 5UL * 3600);
  drawUsageRow(102, "Weekly", usage7, 7UL * 86400);
}
static bool qrModule(int x, int y) { int i = y * qrSize + x; return qrBits[i >> 3] & (1 << (i & 7)); }
static void drawSetupScreen() {
  canvas->fillScreen(RGB565(255, 255, 255));
  int scale = qrSize ? min(4, 150 / (qrSize + 4)) : 4;
  int qx = 8, qy = (SCR_H - (qrSize + 4) * scale) / 2;
  for (int y = 0; y < qrSize; y++)
    for (int x = 0; x < qrSize; x++)
      if (qrModule(x, y)) canvas->fillRect(qx + (x + 2) * scale, qy + (y + 2) * scale, scale, scale, RGB565(0, 0, 0));
  int tx = qx + (qrSize + 4) * scale + 8;
  canvas->setTextColor(RGB565(20, 20, 20));
  canvas->setTextSize(2);
  canvas->setCursor(tx, 12);  canvas->print("Wi-Fi setup");
  canvas->setTextSize(1);
  canvas->setCursor(tx, 40);  canvas->print("1. Scan with phone");
  canvas->setCursor(tx, 54);  canvas->print("2. Pick your Wi-Fi");
  canvas->setCursor(tx, 82);  canvas->print("or join manually:");
  canvas->setTextSize(2);
  canvas->setCursor(tx, 98);  canvas->print(apName);
  canvas->setTextSize(1);
  canvas->setCursor(tx, 124); canvas->print("password:");
  canvas->setTextSize(2);
  canvas->setCursor(tx, 136); canvas->print(apPass);
}
static void drawPairScreen() {
  canvas->fillScreen(RGB565(0, 0, 0));
  canvas->setTextColor(RGB565(255, 120, 0));
  canvas->setTextSize(2);
  canvas->setCursor(10, 8);
  canvas->print("Pair with your computer");
  char big[8];
  snprintf(big, sizeof(big), "%.3s %.3s", pairCode, pairCode + 3);
  canvas->setTextColor(RGB565(255, 255, 255));
  canvas->setTextSize(5);
  canvas->setCursor((SCR_W - 7 * 30) / 2, 50);
  canvas->print(big);
  canvas->setTextSize(1);
  canvas->setTextColor(RGB565(170, 170, 170));
  canvas->setCursor(10, 118);
  canvas->printf("Run on your computer:  deskpet pair %s", pairCode);
  canvas->setCursor(10, 134);
  canvas->printf("Robot: deskpet-%s  %s", devId, WiFi.localIP().toString().c_str());
  canvas->setCursor(10, 150);
  canvas->printf("Code expires in %lus", (unsigned long)((pairUntil - millis()) / 1000));
}
static void drawOverlay() {
  uint32_t now = millis();
  if (portalOn) { drawSetupScreen(); return; }
  if (pairing) { drawPairScreen(); return; }
  if (pairedFlashUntil && now < pairedFlashUntil) drawStatusLine("Paired!", RGB565(60, 220, 110));
  if (usageShowAt && now >= usageShowAt) showUsage(5000);
  if (usageShowUntil && now < usageShowUntil) { drawUsageScreen(); return; }
  if (ccShown != CC_IDLE) {
    char buf[32];
    switch (ccShown) {
      case CC_THINKING: snprintf(buf, sizeof(buf), "Thinking"); break;
      case CC_WORKING:  snprintf(buf, sizeof(buf), "%s", ccTool[0] ? ccTool : "working"); break;
      case CC_WAITING:  snprintf(buf, sizeof(buf), "%s", ccAcked ? "Waiting" :
                                 waitKind == 'q' ? "Question for you" : waitKind == 'p' ? "Permission needed!" : "Waiting for you"); break;
      default:          snprintf(buf, sizeof(buf), "Done!"); break;
    }
    if (demoStart) {}                                     // demo draws its own label
    else if (cheerUntil && now < cheerUntil) drawStatusLine(cheerMsg, RGB565(255, 255, 255));
    else drawStatusLine(buf, CLAUDE_PAL.fg);
  } else if (cheerUntil && now < cheerUntil) {
    drawStatusLine(cheerMsg, RGB565(120, 230, 140));
  } else if (netUpFlag && pairedKeys.length() == 0 && !(pairedFlashUntil && now < pairedFlashUntil)) {
    drawStatusLine("Not paired: press BOOT 3x", RGB565(150, 150, 150));
  }
  if (batPct >= 0) {                                 // battery icon (only when a battery is wired)
    uint16_t c = batPct < 15 ? RGB565(255, 40, 40) : RGB565(150, 150, 150);
    canvas->drawRect(SCR_W - 30, 4, 24, 11, c);
    canvas->fillRect(SCR_W - 6, 7, 2, 5, c);
    canvas->fillRect(SCR_W - 28, 6, max(1, 20 * batPct / 100), 7, c);
  }
  if (petting) {
    uint16_t pink = RGB565(255, 70, 140);
    for (int i = 0; i < 3; i++) {
      uint32_t t = (now - petStart + i * 600) % 1800;
      int y = SCR_H - 10 - (int)(t * (SCR_H - 20) / 1800);
      int x = 40 + i * 120 + (int)(8 * sinf((now + i * 400) / 200.0f));
      heart(x, y, 8 + (int)(t / 300), pink);
    }
  } else if (state == ASLEEP) {
    canvas->setTextColor(PALETTES[paletteIndex].fg);
    for (int i = 0; i < 3; i++) {
      uint32_t t = (now + i * 900) % 2700;
      int y = 70 - (int)(t * 60 / 2700);
      canvas->setTextSize(1 + i);
      canvas->setCursor(230 + i * 22, y);
      canvas->print("z");
    }
  }
}


// ================= Claude Code monitor =================
struct CcSession { char id[12]; uint8_t st; uint32_t at; uint32_t t; };   // t = sender timestamp (ignore older)
static CcSession ccSess[6];
static uint32_t ccNextCall = 0;
static int ccCalls = 0;
static bool ccFlip = false;
static uint32_t ccFlipAt = 0;
static const uint32_t CC_DONE_MS = 11000;                // done animation + song
static const uint32_t CC_STALE_MS = 10UL * 60 * 1000;    // thinking/working with no news -> idle
static const uint32_t CC_WAIT_STALE_MS = 30UL * 60 * 1000;

static void sndQuestion() { bStart(); bGlide(900, 1500, 120); bNote(0, 60); bGlide(1300, 2300, 160); bPlay(); }          // "hm?"
static void sndPermission() { bStart(); for (int i = 0; i < 3; i++) { bNote(2600, 90); bNote(0, 70); } bNote(0, 80); for (int i = 0; i < 3; i++) { bNote(2600, 90); bNote(0, 70); } bPlay(); }
static void sndSoftCall() { bStart(); bGlide(1400, 1800, 110); bPlay(); }
static void sndWaitCall() { if (waitKind == 'p') sndPermission(); else if (waitKind == 'q') sndQuestion(); else sndSoftCall(); }
static void sndCall() { bStart(); bNote(1800, 90); bNote(0, 60); bNote(2400, 160); bNote(0, 120); bNote(1800, 90); bNote(0, 60); bNote(2400, 160); bPlay(); }

static uint8_t ccParse(const String &s) {
  for (uint8_t i = 0; i < 5; i++) if (s.equalsIgnoreCase(CC_NAMES[i])) return i;
  return 255;
}

static void ccEvent(const String &id, const String &st, const String &tool, uint32_t t, const String &kind) {
  uint8_t s = ccParse(st);
  if (s == 255) return;
  String key = id.length() ? id.substring(0, 11) : String("default");
  int slot = -1, freeSlot = -1, oldest = 0;
  for (int i = 0; i < 6; i++) {
    if (ccSess[i].id[0] && key == ccSess[i].id) slot = i;
    if (!ccSess[i].id[0] && freeSlot < 0) freeSlot = i;
    if (ccSess[i].at < ccSess[oldest].at) oldest = i;
  }
  if (slot >= 0 && t && ccSess[slot].t && (int32_t)(t - ccSess[slot].t) < 0) return;   // arrived out of order
  if (slot < 0) { slot = freeSlot >= 0 ? freeSlot : oldest; ccSess[slot].t = 0; }
  if (t) ccSess[slot].t = t;
  strlcpy(ccSess[slot].id, key.c_str(), sizeof(ccSess[slot].id));
  ccSess[slot].st = s;
  ccSess[slot].at = millis();
  if (s == CC_WORKING && tool.length()) strlcpy(ccTool, tool.c_str(), sizeof(ccTool));
  if (s == CC_WAITING) {
    ccAcked = false; ccCalls = 0; waitSince = millis(); waitEscalated = false;
    waitKind = kind.length() ? kind[0] : 'w';
  }
  Serial.printf("cc=%s id=%s tool=%s kind=%s\n", CC_NAMES[s], key.c_str(), tool.c_str(), kind.c_str());
}

static uint8_t ccAggregate() {
  static const uint8_t prio[] = {0, 2, 3, 4, 1};        // idle < done < thinking < working < waiting
  uint32_t now = millis();
  uint8_t best = CC_IDLE;
  for (int i = 0; i < 6; i++) {
    CcSession &c = ccSess[i];
    if (!c.id[0] || c.st == CC_IDLE) continue;
    uint32_t age = now - c.at;
    if ((c.st == CC_DONE && age > CC_DONE_MS) ||
        ((c.st == CC_THINKING || c.st == CC_WORKING) && age > CC_STALE_MS) ||
        (c.st == CC_WAITING && age > CC_WAIT_STALE_MS)) { c.st = CC_IDLE; continue; }
    if (prio[c.st] > prio[best]) best = c.st;
  }
  return best;
}

// eye shape for a Claude look (no sounds)
static void applyLook(int l) {
  eyes.setHFlicker(OFF);
  eyes.setSweat(OFF);
  eyes.setCuriosity(false);
  eyes.setWidth(90, 90);
  eyes.setHeight(90, 90);
  eyes.setMood(DEFAULT);
  eyes.setAutoblinker(ON, 3, 2);
  eyes.setIdleMode(OFF);
  eyes.setPosition(DEFAULT);
  switch (l) {
    case L_THINK:      eyes.setIdleMode(ON, 1, 2); break;                 // eyes wander, the "?" rides along
    case L_WORK:       eyes.setHeight(72, 72); break;                     // focused; glances left/right
    case L_QUESTION:
    case L_PERMISSION: eyes.setWidth(104, 104); eyes.setHeight(112, 112); // big eyes, at you
                       if (!demoStart && waitEscalated && !ccAcked) { eyes.setHFlicker(ON, 2); eyes.setSweat(ON); }
                       break;
    case L_DONE:       eyes.setMood(HAPPY); break;
    case L_MAXED:      eyes.setMood(TIRED); eyes.setHeight(56, 56); break; // droopy, half-closed
    default: break;
  }
  lastLook = l;
}
// eyes for a Claude state — also used to restore after a touch reaction
static void ccVisual(uint8_t n) {
  if (n == CC_IDLE && !demoStart) {
    eyes.setHFlicker(OFF); eyes.setSweat(OFF); eyes.setCuriosity(false);
    eyes.setWidth(90, 90); eyes.setHeight(90, 90);
    lastLook = L_NONE;
    return;
  }
  applyLook(currentLook());
}

static void ccEnter(uint8_t n) {
  uint32_t now = millis();
  ccShown = n;
  ccSince = now;
  exprUntil = 0;
  lookBackAt = 0;
  if (n != CC_IDLE) {
    ccColor = true;
    if (state == ASLEEP) { quietWake = true; wakeUp(); }
  }
  bool busy = (n == CC_THINKING || n == CC_WORKING);
  if (busy && !busySince) { busySince = now; nextCheerAt = now + 3UL * 60 * 1000; }
  if (!busy) busySince = 0;
  if (n == CC_WAITING && !waitSince) waitSince = now;
  ccVisual(n);
  switch (n) {
    case CC_DONE:    eyes.anim_laugh(); sing(T_HAPPY);            // short "done" jingle (your tune plays only at power-on)
                     break;
    case CC_WAITING: ccNextCall = 0; break;
    case CC_IDLE:
      ccColor = false;
      ccTool[0] = 0;
      eyes.setMood(baseMood);
      eyes.setPosition(DEFAULT);
      eyes.setIdleMode(ON, 2, 3);
      lastInteraction = now;
      break;
  }
  Serial.printf("cc_show=%s\n", CC_NAMES[n]);
}

// keeps the Claude look in step with usage changes / the demo, and runs its motion
static void lookTick() {
  uint32_t now = millis();
  int l = currentLook();
  if (l != lastLook) {
    if (l >= 0) applyLook(l);
    else {                                                   // demo finished in pet mode: back to normal eyes
      lastLook = L_NONE;
      eyes.setWidth(90, 90); eyes.setHeight(90, 90); eyes.setHFlicker(OFF); eyes.setSweat(OFF);
      eyes.setMood(baseMood); eyes.setPosition(DEFAULT); eyes.setIdleMode(ON, 2, 3);
    }
  }
  if (l < 0 || exprUntil || petting) return;
  if (l == L_WORK && now > ccFlipAt) {                      // quick left-right glances while working
    ccFlipAt = now + 380;
    ccFlip = !ccFlip;
    eyes.setPosition(ccFlip ? W : E);
  }
  static uint32_t nextBreath = 0;
  static bool breathUp = false;
  if ((l == L_IDLE || l == L_MAXED) && now > nextBreath) {   // breathing: the face rises and falls
    nextBreath = now + 900;
    breathUp = !breathUp;
    eyes.setPosition(DEFAULT);
    eyes.eyeLyNext += breathUp ? 6 : 0;
  }
}

// asleep long enough: screen + LED fully dark (runs in every mode)
static void darkTick() {
  if (state != ASLEEP || screenDark || !darkAt || millis() < darkAt) return;
  screenDark = true;
  analogWrite(C6_LCD_BL_PIN, 0);
  Serial.println(F("event=screen_off"));
}

static void resetTick() {
  if (!usage5.has || !haveEpoch || !usage5.resetAt || celebratedReset == usage5.resetAt) return;
  if (nowEpoch() < usage5.resetAt) return;
  celebratedReset = usage5.resetAt;
  if (usageAgeSec() > 6UL * 3600) return;                // data too old to trust
  Serial.println(F("event=session_reset"));
  if (state != AWAKE) return;                             // don't wake anyone up at night
  setExpression(HAPPY, 4000);
  eyes.anim_laugh();
  sing(T_VICTORY);
  ledEffect(FX_DIZZY, 3000);
  strlcpy(cheerMsg, "Session reset!", sizeof(cheerMsg));
  cheerUntil = millis() + 4000;
}

static void ccTick() {
  uint32_t now = millis();
  uint8_t agg = ccAggregate();
  if (agg != ccShown) ccEnter(agg);
  if (ccShown == CC_IDLE) return;
  // a touch reaction finished -> back to the Claude face
  if (exprUntil && now > exprUntil && !petting) { exprUntil = 0; ccVisual(ccShown); }
  if (exprUntil || petting) return;
  if (ccShown == CC_WAITING && !ccAcked) {
    // call at 0 s and 20 s; if still unanswered, escalate at 2 min and call again at 5 min
    static const uint32_t sched[] = {0, 20000, 120000, 300000};
    uint32_t el = now - waitSince;
    int maxCalls = waitKind == 'w' ? 1 : 4;           // plain "waiting for input": one gentle chirp
    if (ccCalls < maxCalls && el >= sched[ccCalls]) { ccCalls++; sndWaitCall(); }
    if (waitKind != 'w' && !waitEscalated && el >= 120000) {
      waitEscalated = true;
      eyes.setHFlicker(ON, 2);
      eyes.setSweat(ON);
      Serial.println(F("event=cc_escalate"));
    }
  }
  // long stretch of work: a little cheer every 3 minutes
  if (busySince && now >= nextCheerAt) {
    static const char *cheers[] = {"Keep going!", "Nice work!", "You got this!", "Still on it!", "Good progress!"};
    nextCheerAt = now + 3UL * 60 * 1000;
    strlcpy(cheerMsg, cheers[random(5)], sizeof(cheerMsg));
    cheerUntil = now + 3000;
    setExpression(HAPPY, 1500);
    eyes.blink();
    ledEffect(FX_SING, 1500);
    bStart(); bNote(1600, 60); bNote(0, 40); bNote(2100, 90); bPlay();
    Serial.printf("event=cheer msg=%s\n", cheerMsg);
  }
}

// ================= Wi-Fi + pairing =================
static WiFiManager wm;
static WebServer *http = nullptr;
static bool netUp = false;

static void qrCapture(esp_qrcode_handle_t q) {
  qrSize = esp_qrcode_get_size(q);
  if (qrSize > 57) qrSize = 0;
  memset(qrBits, 0, sizeof(qrBits));
  for (int y = 0; y < qrSize; y++)
    for (int x = 0; x < qrSize; x++)
      if (esp_qrcode_get_module(q, x, y)) { int i = y * qrSize + x; qrBits[i >> 3] |= 1 << (i & 7); }
}

static void makeIdentity() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(devId, sizeof(devId), "%02x%02x", mac[4], mac[5]);
  snprintf(apName, sizeof(apName), "DeskPet-%02X%02X", mac[4], mac[5]);
  // Setup Wi-Fi password. Fixed so it is easy to type; set SETUP_PASS to "" for a random per-robot password.
  static const char SETUP_PASS[] = "12345678";
  String pw = SETUP_PASS[0] ? String(SETUP_PASS) : prefs.getString("appass", "");
  if (pw.length() < 8) {                                   // random setup password (when SETUP_PASS is empty)
    static const char cs[] = "abcdefghjkmnpqrstuvwxyz23456789";
    pw = "";
    for (int i = 0; i < 8; i++) pw += cs[esp_random() % (sizeof(cs) - 1)];
    prefs.putString("appass", pw);
  }
  strlcpy(apPass, pw.c_str(), sizeof(apPass));
  pairedKeys = prefs.getString("keys", "");
  char qr[80];
  snprintf(qr, sizeof(qr), "WIFI:T:WPA;S:%s;P:%s;;", apName, apPass);
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func = qrCapture;
  cfg.max_qrcode_version = 10;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
  esp_qrcode_generate(&cfg, qr);
}

static bool keyOk(const String &k) {
  if (k.length() < 16) return false;
  int from = 0;
  while (from < (int)pairedKeys.length()) {
    int comma = pairedKeys.indexOf(',', from);
    if (comma < 0) comma = pairedKeys.length();
    if (pairedKeys.substring(from, comma) == k) return true;
    from = comma + 1;
  }
  return false;
}

static void startPairing() {
  if (!netUp) { Serial.println(F("pair=need wifi first")); return; }
  snprintf(pairCode, sizeof(pairCode), "%06lu", (unsigned long)(esp_random() % 1000000));
  pairing = true;
  pairUntil = millis() + 120000;
  pairFails = 0;
  Serial.printf("pair=on code=%s\n", pairCode);
}
static void stopPairing() { pairing = false; pairCode[0] = 0; }

static void pairTick() {
  if (pairing && millis() > pairUntil) { stopPairing(); Serial.println(F("pair=expired")); }
}

static String addKey() {
  char k[17];
  for (int i = 0; i < 16; i += 8) snprintf(k + i, 9, "%08lx", (unsigned long)esp_random());
  // keep the 3 newest keys + this one (4 computers max)
  String keys = pairedKeys;
  int count = 0;
  for (char c : keys) if (c == ',') count++;
  if (keys.length()) count++;
  while (count >= 4) { int c = keys.indexOf(','); keys = c < 0 ? "" : keys.substring(c + 1); count--; }
  pairedKeys = keys.length() ? keys + "," + k : String(k);
  prefs.putString("keys", pairedKeys);
  return String(k);
}

static bool authed() {
  if (keyOk(http->arg("k"))) return true;
  http->send(401, "text/plain", "not paired");
  return false;
}

static void netStartServer() {
  char host[20];
  snprintf(host, sizeof(host), "deskpet-%s", devId);
  MDNS.begin(host);
  MDNS.addService("http", "tcp", 80);
  MDNS.addService("deskpet", "tcp", 80);
  MDNS.addServiceTxt("deskpet", "tcp", "id", String(devId));
  http = new WebServer(80);
  http->on("/pair", []() {
    uint32_t now = millis();
    if (now < pairLockUntil) { http->send(429, "text/plain", "too many tries, wait a minute"); return; }
    if (!pairing) { http->send(403, "text/plain", "press BOOT 3 times on the robot to show a pairing code"); return; }
    if (http->arg("code") != String(pairCode)) {
      if (++pairFails >= 5) { pairLockUntil = now + 60000; stopPairing(); }
      http->send(403, "text/plain", "wrong code");
      return;
    }
    String k = addKey();
    stopPairing();
    pairedFlashUntil = now + 4000;
    sndHello();
    http->send(200, "text/plain", "key=" + k + "\nid=" + String(devId) + "\n");
    Serial.println(F("pair=ok"));
  });
  http->on("/cc", []() {
    if (!authed()) return;
    ccEvent(http->arg("id"), http->arg("s"), http->arg("tool"), (uint32_t)strtoul(http->arg("t").c_str(), nullptr, 10), http->arg("kind"));
    http->send(200, "text/plain", "ok");
  });
  http->on("/usage", []() {
    if (!authed()) return;
    auto win = [](UsageWin &u, const char *pk, const char *rk, const char *tk) {
      if (!http->hasArg(pk) || http->arg(pk).length() == 0) return;
      u.has = true;
      u.pct = http->arg(pk).toFloat();
      u.resetAt = (uint32_t)strtoul(http->arg(rk).c_str(), nullptr, 10);
      strlcpy(u.when, http->arg(tk).c_str(), sizeof(u.when));
    };
    win(usage5, "s5", "r5", "t5");
    win(usage7, "s7", "r7", "t7");
    if (http->hasArg("now")) { epochOffset = (int32_t)(strtoul(http->arg("now").c_str(), nullptr, 10) - millis() / 1000); haveEpoch = true; }
    usageUpdated();
    http->send(200, "text/plain", "ok");
    Serial.printf("usage session=%.1f%% (%s) weekly=%.1f%% (%s)\n", usage5.pct, usage5.when, usage7.pct, usage7.when);
  });
  http->on("/", []() {                                  // public: no private data
    char buf[96];
    snprintf(buf, sizeof(buf), "deskpet ok\nid=%s\npaired=%d\npairing=%d\n", devId, pairedKeys.length() > 0, pairing);
    http->send(200, "text/plain", buf);
  });
  http->begin();
  netUp = true;
  netUpFlag = true;
  portalOn = false;
  Serial.printf("wifi=up ip=%s host=%s.local\n", WiFi.localIP().toString().c_str(), host);
  if (pairedKeys.length() == 0) startPairing();          // brand-new robot: show the pairing code right away
}

static void netSetup() {
  WiFi.mode(WIFI_STA);
  makeIdentity();
  char host[20];
  snprintf(host, sizeof(host), "deskpet-%s", devId);
  WiFi.setHostname(host);
  wm.setConfigPortalBlocking(false);
  wm.setConnectTimeout(12);
  wm.setTitle("Desk Pet");
  wm.setShowInfoUpdate(false);
  if (wm.autoConnect(apName, apPass)) netStartServer();
  else { portalOn = true; Serial.printf("wifi=setup ap=%s pass=%s\n", apName, apPass); }
}

static void netTick() {
  pairTick();
  if (!netUp) { if (wm.process()) netStartServer(); return; }
  http->handleClient();
}

// ================= battery (optional) =================
// Wire:  battery+ -> 100k -> BAT_ADC_PIN -> 100k -> GND   (a 1:2 divider), then set the pin (e.g. 1).
// -1 = no battery (USB power only).
#define BAT_ADC_PIN -1
static void batTick() {
  if (BAT_ADC_PIN < 0) return;
  static uint32_t last = 0;
  if (millis() - last < 10000 && batPct >= 0) return;
  last = millis();
  int mv = analogReadMilliVolts(BAT_ADC_PIN) * 2;
  batPct = constrain(map(mv, 3350, 4150, 0, 100), 0, 100);
  if (batPct < 8 && state == AWAKE && ccShown == CC_IDLE) goToSleep();   // very low: nap to save power
}

// ---------------- serial ----------------
static void printHelp() {
  Serial.println(F("Desk Pet on ESP32-C6-LCD-1.47"));
  Serial.println(F("  status | tap N | pet | sleep | wake | vol 0-5 | mute | happy N | energy N | sing <tune>"));
  Serial.println(F("  cc thinking|working|waiting|done|idle | wifi | wifi reset | pair | pair reset | usage"));
  Serial.println(F("Touch: tap=poke  2-3 taps=laugh  4-5=annoyed  6+=dizzy  hold=pet"));
}

// value of key=... in a wire line ("%20" = space, "%25" = %)
static String wireArg(const String &line, const char *key) {
  String k = String(" ") + key + "=";
  int i = line.indexOf(k);
  if (i < 0) return "";
  i += k.length();
  int e = line.indexOf(' ', i);
  String v = line.substring(i, e < 0 ? line.length() : e);
  v.replace("%20", " ");
  v.replace("%25", "%");
  return v;
}

static void handleWire(const String &line) {
  if (line.startsWith("@hello")) {
    Serial.printf("@deskpet id=%s fw=%d\n", devId, FW_VERSION);
  } else if (line.startsWith("@cc")) {
    String st = wireArg(line, "s");
    if (st != "idle") ccCodex = wireArg(line, "src") == "codex";   // Claude Code or Codex CLI
    ccEvent(wireArg(line, "id"), st, wireArg(line, "tool"), 0, wireArg(line, "kind"));
  } else if (line.startsWith("@sys")) {
    auto f = [&](const char *k) { String v = wireArg(line, k); return v.length() ? v.toFloat() : -1.0f; };
    sysv.cpu = f("cpu"); sysv.ram = f("ram"); sysv.gpu = f("gpu"); sysv.disk = f("disk");
    sysv.up = f("up"); sysv.dn = f("dn"); sysv.bat = f("bat"); sysv.chg = f("chg"); sysv.tc = f("tc"); sysv.idle = f("idle");
    strlcpy(sysv.clk, wireArg(line, "clk").c_str(), sizeof(sysv.clk));
    sysv.at = millis();
    if (sysv.cpu >= 0) {                                 // CPU history for the sparkline
      if (cpuHistN < 64) cpuHist[cpuHistN++] = (uint8_t)sysv.cpu;
      else { memmove(cpuHist, cpuHist + 1, 63); cpuHist[63] = (uint8_t)sysv.cpu; }
    }
  } else if (line.startsWith("@usage")) {
    auto win = [&](UsageWin &u, const char *pk, const char *rk, const char *tk) {
      String p = wireArg(line, pk);
      if (!p.length()) return;
      u.has = true;
      u.pct = p.toFloat();
      u.resetAt = (uint32_t)strtoul(wireArg(line, rk).c_str(), nullptr, 10);
      strlcpy(u.when, wireArg(line, tk).c_str(), sizeof(u.when));
    };
    win(usage5, "s5", "r5", "t5");
    win(usage7, "s7", "r7", "t7");
    String now = wireArg(line, "now");
    if (now.length()) { epochOffset = (int32_t)(strtoul(now.c_str(), nullptr, 10) - millis() / 1000); haveEpoch = true; }
    usageUpdated();
    String at = wireArg(line, "at");                        // when the numbers were measured (re-sent cache)
    usageMeasured = at.length() ? strtoul(at.c_str(), nullptr, 10) : nowEpoch();
    Serial.printf("usage session=%.1f%% (%s) weekly=%.1f%% (%s)\n", usage5.pct, usage5.when, usage7.pct, usage7.when);
  }
}

static void handleCommand(String line) {
  line.trim();
  if (line.startsWith("@")) { handleWire(line); return; }
  line.toLowerCase();
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  int arg = sp < 0 ? 0 : line.substring(sp + 1).toInt();
  if (cmd == "status") printStatus();
  else if (cmd == "sing") {
    String name = sp < 0 ? "" : line.substring(sp + 1);
    if (name == "custom") { playCustom(); return; }
    if (name == "custom2") { playCustom2(); return; }
    for (int i = 0; i < TUNE_COUNT; i++) if (name == TUNES[i].name) { sing(i); return; }
    Serial.print(F("tunes: custom custom2"));
    for (int i = 0; i < TUNE_COUNT; i++) Serial.printf(" %s", TUNES[i].name);
    Serial.println();
  }
  else if (cmd == "tap") onTaps(max(1, arg));
  else if (cmd == "cc") {                              // test: cc thinking | working | waiting | done | idle
    String st = sp < 0 ? "" : line.substring(sp + 1);
    String kind = "";
    if (st.startsWith("waiting ")) { kind = st.substring(8); st = "waiting"; }   // cc waiting q|p|w
    ccEvent("serial", st, st == "working" ? "Bash" : "", 0, kind);
  }
  else if (cmd == "pair") {
    if (line.endsWith("reset")) { pairedKeys = ""; prefs.putString("keys", ""); Serial.println(F("pair=reset (all computers unpaired)")); }
    else startPairing();
  }
  else if (cmd == "idle") { lastInteraction = millis() - (uint32_t)arg * 1000; Serial.printf("idle=%ds\n", arg); }   // test: pretend nobody touched it for N s
  else if (cmd == "sys") { setSysMode(line.endsWith("on") || (!line.endsWith("off") && !sysMode), true); }
  else if (cmd == "game") {                           // game | game off | game hop|fly|stack|quick|fish | game tap (testing)
    if (line.endsWith("off")) appExit();
    else if (line.endsWith("hop"))   { appExit(); apActive = AP_GAMES; gamePlay(0); }
    else if (line.endsWith("fly"))   { appExit(); apActive = AP_GAMES; gamePlay(1); }
    else if (line.endsWith("stack")) { appExit(); apActive = AP_GAMES; gamePlay(2); }
    else if (line.endsWith("quick")) { appExit(); apActive = AP_GAMES; gamePlay(3); }
    else if (line.endsWith("fish"))  { appExit(); apActive = AP_GAMES; gamePlay(4); }
    else if (line.endsWith("tap")) { if (!gameOn()) { apActive = AP_GAMES; gameEnter(); } gameTouch(true, true); gameTouch(false, false); }
    else { appExit(); apActive = AP_GAMES; gameEnter(); }
  }
  else if (cmd == "menu") appEnter();
  else if (cmd == "focus") { focusOpen(); if (arg > 0) { poFocusMs = arg * 1000UL; poBreakMs = arg * 500UL; } }   // focus [test seconds]
  else if (cmd == "settings") settingsOpen();
  else if (cmd == "breaknow") { prPresent = true; prActiveSince = millis() - 50UL * 60000; prNextBreak = millis(); }
  else if (cmd == "away") { sysv.idle = 600; sysv.at = millis(); }
  else if (cmd == "apptap") { appTouch(true, true); appTouch(false, false); }
  else if (cmd == "apphold") { appTouch(true, true); uint32_t t = millis(); while (millis() - t < 700) delay(10); appTouch(false, true); appTouch(false, false); }
  else if (cmd == "ccreset") {                       // forget every Claude / Codex session (screenshots / testing)
    memset(ccSess, 0, sizeof(ccSess));
    ccEvent("reset", "idle", "", 0, "");
    ccColor = false; ccCodex = false; forceLook = -1;
    usageShowAt = 0; usageShowUntil = 0;              // and close the usage screen
  }
  else if (cmd == "look") { forceLook = line.endsWith("off") ? -1 : (int8_t)constrain(arg, -1, L_COUNT - 1); }
  else if (cmd == "shotr") {                         // screenshot, run-length coded: [count][lo][hi]... (fast GIFs)
    static uint8_t rle[3 * 2048];
    uint16_t *fb = canvas->getFramebuffer();
    const uint32_t n = SCR_W * SCR_H;
    // first pass: size, so the host knows how much to read
    uint32_t len = 0;
    for (uint32_t i = 0; i < n;) { uint32_t j = i + 1; while (j < n && j - i < 255 && fb[j] == fb[i]) j++; len += 3; i = j; }
    Serial.printf("@shotr %d %d %lu\n", SCR_W, SCR_H, (unsigned long)len);
    uint32_t k = 0;
    for (uint32_t i = 0; i < n;) {
      uint32_t j = i + 1; while (j < n && j - i < 255 && fb[j] == fb[i]) j++;
      rle[k++] = (uint8_t)(j - i); rle[k++] = fb[i] & 0xFF; rle[k++] = fb[i] >> 8;
      if (k >= sizeof(rle)) { Serial.write(rle, k); k = 0; }
      i = j;
    }
    if (k) Serial.write(rle, k);
    Serial.println();
    Serial.println(F("@end"));
  }
  else if (cmd == "shot") {                          // screenshot: raw RGB565 frame for `deskpet capture`
    uint16_t *fb = canvas->getFramebuffer();
    Serial.printf("@shot %d %d\n", SCR_W, SCR_H);
    Serial.flush();
    Serial.write((const uint8_t *)fb, SCR_W * SCR_H * 2);
    Serial.flush();
    Serial.println();
    Serial.println(F("@end"));
  }
  else if (cmd == "demo") { demoStart = millis(); Serial.println(F("event=demo")); }
  else if (cmd == "char") {
    String w = sp < 0 ? "" : line.substring(sp + 1);
    if (w == "mochi" || w == "bitbot") { petChar = w == "bitbot"; prefs.putUChar("char", petChar); }
    forcedPose = P_IDLE; forcedUntil = millis() + 3000;
    Serial.printf("char=%s\n", petChar ? "bitbot" : "mochi");
  }
  else if (cmd == "pose") {
    String w = sp < 0 ? "" : line.substring(sp + 1);
    for (int i = 0; i < P_COUNT; i++) if (w == POSE_NAMES[i]) { forcedPose = i; forcedUntil = millis() + 10000; }
    Serial.printf("pose=%s\n", forcedPose >= 0 ? POSE_NAMES[forcedPose] : "?");
  }
  else if (cmd == "usage") {
    showUsage(8000);
    Serial.printf("usage session=%.1f%% (%s) weekly=%.1f%% (%s)\n", usage5.pct, usage5.when, usage7.pct, usage7.when);
  }
  else if (cmd == "wifi") {
    if (line.endsWith("reset")) { Serial.println(F("wifi=reset")); wm.resetSettings(); delay(300); ESP.restart(); }
    Serial.printf("wifi=%s ip=%s portal=%d\n", netUp ? "up" : "down", WiFi.localIP().toString().c_str(), portalOn);
  }
  else if (cmd == "pet") { petStartEv(); for (int i = 0; i < 4; i++) { nextPurr = 0; petTick(); } petEnd(); }
  else if (cmd == "sleep") goToSleep();
  else if (cmd == "led") { ledEffect((uint8_t)constrain(arg, 0, 6), 3000); Serial.printf("led_fx=%d\n", arg); }
  else if (cmd == "wake") wakeUp();
  else if (cmd == "mute") setVolume(0, true);
  else if (cmd == "vol") { setVolume(arg, true); sing(T_HELLO); }
  else if (cmd == "happy") { happiness = clampi(arg); printStatus(); }
  else if (cmd == "energy") { energy = clampi(arg); printStatus(); }
  else if (cmd.length()) printHelp();
}

// ---------------- setup / loop ----------------
void setup() {
  Serial.begin(115200);
  pinMode(TOUCH_PIN, INPUT);
  ledcAttach(BUZZER_PIN, 2000, 10);
  ledcWrite(BUZZER_PIN, 0);
  prefs.begin("deskpet", false);
  setVolume(prefs.getUChar("vol2", 3), false);
  petChar = prefs.getUChar("char", 0) ? 1 : 0;
  appSetup();                                       // saved settings: break reminder, welcome back, eye colour
  sysMode = false;                                 // always wake up as the pet (monitor is not remembered)
  prefs.remove("sys");
  pinMode(C6_BOOT_PIN, INPUT_PULLUP);
  pinMode(C6_LCD_BL_PIN, OUTPUT);
  analogWrite(C6_LCD_BL_PIN, C6_BL_PWM);

  if (!lcd->begin(40000000)) Serial.println(F("LCD init failed"));
  lcd->setRotation(1);
  canvas = new Arduino_Canvas(SCR_W, SCR_H, lcd);
  if (!canvas->begin(GFX_SKIP_OUTPUT_BEGIN)) Serial.println(F("canvas alloc failed"));

  eyes.begin(SCR_W, SCR_H, 50);
  eyes.setWidth(90, 90);
  eyes.setHeight(90, 90);
  eyes.setBorderradius(22, 22);
  eyes.setSpacebetween(30);
  eyes.setAutoblinker(ON, 3, 2);
  eyes.setIdleMode(ON, 2, 3);

  randomSeed(esp_random());
#if USE_WIFI
  netSetup();
#else
  { uint8_t mac[6]; esp_read_mac(mac, ESP_MAC_WIFI_STA); snprintf(devId, sizeof(devId), "%02x%02x", mac[4], mac[5]); }
#endif
  lastInteraction = millis();
  nextLonely = millis() + 30000;
  if (CUSTOM_PLAY_ON_BOOT) playCustom(); else sing(T_HELLO);
  printHelp();
}

void loop() {
  uint32_t now = millis();
  eyes.update();
  touchTick();
  appTick();
  lifeTick();
  soundTick();
  soundStopIfDone();
  ledTick();
  ccTick();
  resetTick();
  lookTick();
  darkTick();
#if USE_WIFI
  netTick();
#endif
  batTick();

  if (lookBackAt && now > lookBackAt && state == AWAKE && !petting) {
    lookBackAt = 0;
    if (ccShown != CC_IDLE) ccVisual(ccShown);
    else { eyes.setPosition(DEFAULT); eyes.setIdleMode(ON, 2, 3); }
  }

  static String line;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') { if (line.length()) handleCommand(line); line = ""; }
    else if (line.length() < 300) line += ch;
  }

  // BOOT: short = next colour, hold = next volume
  static uint32_t bootAt = 0;
  static bool bootHeld = false;
  bool b = digitalRead(C6_BOOT_PIN) == LOW;
  if (b && !bootAt) { bootAt = now; bootHeld = false; }
  if (b && bootAt && !bootHeld && now - bootAt > 700) {
    bootHeld = true;
    setVolume(volume >= VOL_MAX ? 0 : volume + 1, true);   // hold BOOT: next volume (wraps to mute)
    sndPoke();
  }
  static int bootPresses = 0;                       // short presses in a row
  static uint32_t bootDecideAt = 0;
  if (!b && bootAt) {
    if (!bootHeld && now - bootAt > 30) { bootPresses++; bootDecideAt = now + 400; }
    bootAt = 0;
  }
  if (bootPresses && !b && now > bootDecideAt) {
    if (bootPresses == 1) { paletteIndex = (paletteIndex + 1) % PALETTE_COUNT; prefs.putUChar("eye", paletteIndex); }
    else if (bootPresses == 2) { showUsage(8000); Serial.println(F("event=usage_screen")); }
    else {
#if USE_WIFI
      if (pairing) stopPairing(); else startPairing();
#else
      setSysMode(!sysMode, true);                       // 3 presses: monitor mode on/off
#endif
    }
    bootPresses = 0;
  }
}
