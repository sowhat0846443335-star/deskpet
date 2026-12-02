// FISH - timing game. A needle swings along the bar; tap while it is in the green zone.
// The closer to the gold centre, the bigger the fish. 5 casts per round; score = total cm.
// Started from the game menu (games.h). Uses gCenter / gFlashUntil / gFlashColor from hop_game.h.
#pragma once

static GameState hState = G_OFF;              // h = "hook"
#define fishOn() (hState != G_OFF)

static const int H_CASTS = 5;
static const int H_BX = 20, H_BW = SCR_W - 40, H_BY = 30, H_BH = 16;   // the timing bar
enum HPhase : uint8_t { H_AIM, H_SHOW };
static HPhase hPhase = H_AIM;
static int hCast = 0, hZoneX = 0, hZoneW = 60;
static float hNeedle = 0, hT = 0, hSpeedHz = 0.55f;
static uint16_t hTotal = 0, hBest = 0, hLastCm = 0;
static int8_t hLastKind = -1;                  // -1 got away, else index in H_FISH
static bool hNewBest = false;
static uint32_t hStateAt = 0, hLastTouch = 0, hLastMs = 0, hPhaseAt = 0;

struct HFishType { const char *name; uint16_t color; uint8_t minCm, maxCm; };
static const HFishType H_FISH[] = {
  {"Minnow",     RGB565(160, 190, 210), 6, 14},
  {"Perch",      RGB565(120, 200, 120), 15, 28},
  {"Bass",       RGB565(70, 160, 110), 29, 42},
  {"Big Catfish",RGB565(170, 140, 110), 43, 58},
  {"Golden Koi", RGB565(255, 190, 40), 60, 80},
};

static void hNewCast() {
  hPhase = H_AIM;
  hZoneW = max(34, 70 - hCast * 7);                       // zone gets smaller each cast
  hZoneX = H_BX + 10 + random(0, H_BW - hZoneW - 20);
  hSpeedHz = 0.55f + hCast * 0.12f;                       // and the needle faster
  hT = random(0, 1000) / 1000.0f;
}
static void fishEnter() {
  hState = G_READY;
  hStateAt = hLastTouch = millis();
  hBest = prefs.getUShort("fish", 0);
  Serial.println(F("event=game_open fish"));
}
static void fishExit() {
  if (!fishOn()) return;
  hState = G_OFF;
  Serial.println(F("event=game_close"));
}
static void fishStart() {
  hState = G_PLAY;
  hStateAt = hLastMs = millis();
  hCast = 0; hTotal = 0; hNewBest = false;
  hNewCast();
}
static void fishOver() {
  hState = G_OVER;
  hStateAt = millis();
  if (hTotal > hBest) { hBest = hTotal; hNewBest = true; prefs.putUShort("fish", hBest); }
  bStart(); bNote(1047, 80); bNote(1319, 80); bNote(1568, 120);
  if (hNewBest) { bNote(0, 80); bNote(1568, 80); bNote(2093, 220); }
  bPlay();
  bump(+4, -1);
  Serial.printf("event=game_over fish total=%u best=%u\n", hTotal, hBest);
}

static void hStrike() {
  int nx = H_BX + (int)hNeedle;
  int zc = hZoneX + hZoneW / 2;
  int d = abs(nx - zc);
  uint32_t now = millis();
  hPhase = H_SHOW;
  hPhaseAt = now;
  if (d > hZoneW / 2) {                                   // outside the green zone
    hLastKind = -1; hLastCm = 0;
    bStart(); bGlide(700, 300, 220); bPlay();
  } else {
    float q = 1.0f - (float)d / (hZoneW / 2.0f);           // 1 = dead centre
    int kind = d <= 3 ? 4 : (q > 0.75f ? 3 : q > 0.45f ? 2 : q > 0.2f ? 1 : 0);
    const HFishType &f = H_FISH[kind];
    hLastKind = kind;
    hLastCm = f.minCm + (uint16_t)((f.maxCm - f.minCm) * (kind == 4 ? random(0, 100) / 100.0f : q));
    hTotal += hLastCm;
    gFlashUntil = now + 300; gFlashColor = kind == 4 ? RGB565(255, 200, 40) : RGB565(40, 200, 220);
    bStart(); bGlide(500, 1400, 90); bNote(0, 40); bNote(kind == 4 ? 2093 : 1568, 120); bPlay();
  }
}

static void fishTouch(bool pressed, bool held) {
  (void)held;
  if (!pressed) return;
  uint32_t now = millis();
  hLastTouch = lastInteraction = now;
  if (hState == G_READY) fishStart();
  else if (hState == G_PLAY) {
    if (hPhase == H_AIM) hStrike();
    else if (now - hPhaseAt > 500) {                     // tap to skip the catch screen
      if (++hCast >= H_CASTS) fishOver(); else hNewCast();
    }
  } else if (hState == G_OVER && now - hStateAt > 900) fishStart();
}

static void fishTick() {
  if (!fishOn()) return;
  uint32_t now = millis();
  float dt = (now - hLastMs) / 1000.0f;
  hLastMs = now;
  if (dt > 0.05f) dt = 0.05f;
  if (hState == G_PLAY) {
    if (hPhase == H_AIM) {
      hT += dt * hSpeedHz;
      hNeedle = (0.5f - 0.5f * cosf(hT * 2 * PI)) * (H_BW - 1);   // smooth back and forth
    } else if (now - hPhaseAt > 1800) {
      if (++hCast >= H_CASTS) fishOver(); else hNewCast();
    }
    return;
  }
  if (now - hLastTouch > 12000) fishExit();
}

static void hDrawFish(int cx, int cy, int len, uint16_t c) {
  int h = max(6, len / 3);
  canvas->fillEllipse(cx, cy, len / 2, h / 2, c);
  canvas->fillTriangle(cx - len / 2 + 2, cy, cx - len / 2 - h / 2 - 4, cy - h / 2, cx - len / 2 - h / 2 - 4, cy + h / 2, c);
  canvas->fillCircle(cx + len / 2 - 6, cy - 2, 2, RGB565(0, 0, 0));
}

static bool drawFishScreen() {
  if (!fishOn()) return false;
  uint32_t now = millis();
  char buf[40];
  canvas->fillScreen(RGB565(8, 14, 34));
  // water with gentle waves
  int wy = 70;
  canvas->fillRect(0, wy, SCR_W, SCR_H - wy, RGB565(10, 50, 100));
  for (int x = 0; x < SCR_W; x += 4) {
    int y = wy + (int)(2 * sinf(x / 18.0f + now / 400.0f));
    canvas->fillRect(x, y - 1, 4, 2, RGB565(60, 130, 200));
  }
  if (hState == G_READY) {
    gCenter("FISH", 14, 4, RGB565(40, 200, 220));
    gCenter("Tap when the needle is in the green", 78, 1, RGB565(220, 230, 240));
    gCenter("Gold centre = Golden Koi!  5 casts", 92, 1, RGB565(170, 190, 210));
    snprintf(buf, sizeof(buf), "Best %u cm", hBest);
    gCenter(buf, 110, 2, RGB565(255, 220, 60));
    hDrawFish(SCR_W / 2 + (int)(60 * sinf(now / 900.0f)), 148, 34, RGB565(255, 190, 40));
    return true;
  }
  if (hState == G_OVER) {
    gCenter(hNewBest ? "NEW BEST!" : "Nice catch!", 14, 3, hNewBest ? RGB565(255, 220, 60) : RGB565(40, 200, 220));
    snprintf(buf, sizeof(buf), "Total %u cm", hTotal);
    gCenter(buf, 44, 2, RGB565(255, 255, 255));
    snprintf(buf, sizeof(buf), "Best %u cm", hBest);
    gCenter(buf, 84, 2, RGB565(255, 220, 60));
    if (now - hStateAt > 900) gCenter("Tap to fish again", 120, 1, RGB565(220, 230, 240));
    return true;
  }
  // playing: bar on top
  canvas->fillRoundRect(H_BX, H_BY, H_BW, H_BH, 5, RGB565(40, 44, 60));
  canvas->fillRect(hZoneX, H_BY + 2, hZoneW, H_BH - 4, RGB565(40, 190, 90));
  canvas->fillRect(hZoneX + hZoneW / 2 - 3, H_BY + 2, 7, H_BH - 4, RGB565(255, 200, 40));
  int nx = H_BX + (int)hNeedle;
  canvas->fillRect(nx - 1, H_BY - 5, 3, H_BH + 10, RGB565(255, 255, 255));
  // casts left + total
  for (int i = 0; i < H_CASTS; i++)
    canvas->fillCircle(H_BX + 6 + i * 14, 14, 4, i < hCast ? RGB565(80, 90, 110) : (i == hCast ? RGB565(255, 255, 255) : RGB565(150, 160, 180)));
  snprintf(buf, sizeof(buf), "%u cm", hTotal);
  canvas->setTextSize(2);
  canvas->setTextColor(RGB565(255, 255, 255));
  canvas->setCursor(SCR_W - 20 - strlen(buf) * 12, 6);
  canvas->print(buf);
  // the line and bobber
  int bx = SCR_W / 2;
  canvas->drawLine(bx, H_BY + H_BH, bx, wy + 4, RGB565(200, 200, 210));
  if (hPhase == H_AIM) {
    int bob = (int)(2 * sinf(now / 250.0f));
    canvas->fillCircle(bx, wy + 2 + bob, 4, RGB565(255, 70, 60));
    gCenter("Tap in the green!", 150, 1, RGB565(220, 230, 240));
  } else if (hLastKind < 0) {
    gCenter("It got away...", 100, 2, RGB565(255, 120, 110));
  } else {
    const HFishType &f = H_FISH[hLastKind];
    int jump = (int)(18 * sinf(min(1.0f, (now - hPhaseAt) / 500.0f) * PI));
    hDrawFish(bx, 96 - jump, 24 + hLastCm / 2, f.color);
    snprintf(buf, sizeof(buf), "%s  %u cm", f.name, hLastCm);
    gCenter(buf, 140, 2, hLastKind == 4 ? RGB565(255, 220, 60) : RGB565(255, 255, 255));
  }
  if (now < gFlashUntil) canvas->drawRect(0, 0, SCR_W, SCR_H, gFlashColor), canvas->drawRect(1, 1, SCR_W - 2, SCR_H - 2, gFlashColor);
  return true;
}
