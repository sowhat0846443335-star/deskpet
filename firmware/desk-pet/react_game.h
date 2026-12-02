// QUICK - reaction test. Wait while the screen is red, tap the moment it turns green.
// Shows your time in milliseconds; tapping too early loses. Best = fastest time.
// Started from the game menu (games.h). Uses gCenter from hop_game.h.
#pragma once

static GameState rState = G_OFF;
#define reactOn() (rState != G_OFF)

enum RPhase : uint8_t { R_WAIT, R_GO };
static RPhase rPhase = R_WAIT;
static uint32_t rGoAt = 0, rStateAt = 0, rLastTouch = 0;
static uint16_t rMs = 0, rBest = 0;            // rBest 0 = none yet
static uint8_t rResult = 0;                    // 0 time, 1 too soon, 2 too slow
static bool rNewBest = false;

static void reactEnter() {
  rState = G_READY;
  rStateAt = rLastTouch = millis();
  rBest = prefs.getUShort("rx", 0);
  Serial.println(F("event=game_open quick"));
}
static void reactExit() {
  if (!reactOn()) return;
  rState = G_OFF;
  Serial.println(F("event=game_close"));
}
static void reactStart() {
  rState = G_PLAY;
  rPhase = R_WAIT;
  rStateAt = millis();
  rGoAt = rStateAt + 1500 + random(0, 3000);   // 1.5 - 4.5 s, never predictable
}
static void reactOver(uint8_t result) {
  rState = G_OVER;
  rStateAt = millis();
  rResult = result;
  gFlashUntil = 0;
  rNewBest = false;
  if (result == 0) {
    if (!rBest || rMs < rBest) { rBest = rMs; rNewBest = true; prefs.putUShort("rx", rBest); }
    bStart(); bNote(1568, 60); bNote(2093, 90);
    if (rNewBest) { bNote(0, 80); bNote(1047, 80); bNote(1319, 80); bNote(1568, 80); bNote(2093, 200); }
    bPlay();
    bump(+3, -1);
  } else {
    bStart(); bGlide(500, 200, 250); bPlay();
  }
  Serial.printf("event=game_over quick ms=%u result=%u best=%u\n", rMs, result, rBest);
}

static void reactTouch(bool pressed, bool held) {
  (void)held;
  if (!pressed) return;
  uint32_t now = millis();
  rLastTouch = lastInteraction = now;
  if (rState == G_READY) reactStart();
  else if (rState == G_PLAY) {
    if (rPhase == R_WAIT) { rMs = 0; reactOver(1); }          // too soon
    else { rMs = (uint16_t)min<uint32_t>(now - rGoAt, 9999); reactOver(0); }
  } else if (rState == G_OVER && now - rStateAt > 900) reactStart();
}

static void reactTick() {
  if (!reactOn()) return;
  uint32_t now = millis();
  if (rState == G_PLAY) {
    if (rPhase == R_WAIT && now >= rGoAt) {
      rPhase = R_GO;
      rGoAt = now;
      gFlashUntil = now + 3000; gFlashColor = RGB565(20, 190, 80);   // LED goes green with the screen
    }
    if (rPhase == R_GO && now - rGoAt > 3000) { rMs = 0; reactOver(2); }   // too slow
    return;
  }
  if (now - rLastTouch > 12000) reactExit();
}

static const char *reactRating(uint16_t ms) {
  return ms < 200 ? "Lightning!" : ms < 260 ? "Super fast" : ms < 330 ? "Fast" : ms < 450 ? "Good" : "Sleepy?";
}

static bool drawReactScreen() {
  if (!reactOn()) return false;
  uint32_t now = millis();
  char buf[32];
  if (rState == G_PLAY) {
    bool go = rPhase == R_GO;
    canvas->fillScreen(go ? RGB565(20, 190, 80) : RGB565(190, 30, 40));
    gCenter(go ? "TAP!" : "Wait...", go ? 56 : 62, go ? 6 : 4, RGB565(255, 255, 255));
    if (!go) gCenter("tap when it turns green", 110, 1, RGB565(255, 210, 210));
    return true;
  }
  canvas->fillScreen(RGB565(10, 12, 24));
  if (rState == G_READY) {
    gCenter("QUICK!", 20, 4, RGB565(40, 210, 110));
    gCenter("Wait for green, then tap as fast as you can", 64, 1, RGB565(200, 205, 220));
    gCenter("Tapping on red = too soon", 78, 1, RGB565(140, 145, 165));
    if (rBest) snprintf(buf, sizeof(buf), "Best %u ms", rBest); else snprintf(buf, sizeof(buf), "Best --");
    gCenter(buf, 96, 2, RGB565(255, 220, 60));
    gCenter("Tap to start", 130, 1, RGB565(170, 175, 190));
  } else {
    if (rResult == 0) {
      snprintf(buf, sizeof(buf), "%u ms", rMs);
      gCenter(buf, 18, 5, RGB565(255, 255, 255));
      gCenter(rNewBest ? "NEW BEST!" : reactRating(rMs), 66, 2, rNewBest ? RGB565(255, 220, 60) : RGB565(40, 210, 110));
    } else {
      gCenter(rResult == 1 ? "Too soon!" : "Too slow!", 28, 4, RGB565(255, 90, 80));
      gCenter(rResult == 1 ? "wait for the green screen" : "tap when it turns green", 70, 1, RGB565(200, 205, 220));
    }
    if (rBest) { snprintf(buf, sizeof(buf), "Best %u ms", rBest); gCenter(buf, 96, 2, RGB565(255, 220, 60)); }
    if (now - rStateAt > 900) gCenter("Tap to try again", 128, 1, RGB565(170, 175, 190));
  }
  return true;
}
