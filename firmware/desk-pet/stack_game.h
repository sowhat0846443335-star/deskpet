// STACK - tap to drop the sliding block on the tower. What hangs over the edge is cut off,
// so the tower gets narrower. Land it (almost) exactly for a PERFECT: no cut.
// Started from the game menu (games.h). Uses gCenter / gFlashUntil / gFlashColor from hop_game.h.
#pragma once

static GameState sState = G_OFF;
#define stackOn() (sState != G_OFF)

static const int S_BH = 12;                 // block height
static const int S_MAX = 80;                // levels remembered
static int16_t sX[S_MAX], sW[S_MAX];        // placed levels (0 = base)
static int sN = 0;                          // levels placed incl. base
static float sMx = 0, sDir = 1, sSpeed = 110; // moving block
static int sMw = 0;
static float sCam = 0, sCamTo = 0;          // vertical scroll (px)
static struct { float x, y, vy; int w; bool on; uint16_t c; } sFall = {};
static uint16_t sScore = 0, sBest = 0, sStreak = 0;
static bool sNewBest = false;
static uint32_t sStateAt = 0, sLastTouch = 0, sLastMs = 0, sPerfectAt = 0;

static uint16_t sColor(int level) {         // calm rainbow up the tower
  static const uint16_t C[] = {RGB565(0, 200, 240), RGB565(40, 210, 160), RGB565(120, 210, 80), RGB565(230, 200, 60),
                               RGB565(255, 150, 60), RGB565(255, 90, 110), RGB565(200, 100, 230), RGB565(110, 120, 255)};
  return C[level % 8];
}

static void stackEnter() {
  sState = G_READY;
  sStateAt = sLastTouch = millis();
  sBest = prefs.getUShort("stk", 0);
  sN = 1; sX[0] = (SCR_W - 120) / 2; sW[0] = 120; sCam = sCamTo = 0; sFall.on = false;
  Serial.println(F("event=game_open stack"));
}
static void stackExit() {
  if (!stackOn()) return;
  sState = G_OFF;
  Serial.println(F("event=game_close"));
}
static void sNewBlock() {
  sMw = sW[sN - 1];
  sDir = random(2) ? 1 : -1;
  sMx = sDir > 0 ? -sMw : SCR_W;            // slides in from a side
  sSpeed = min(300.0f, 110 + sScore * 7.0f);
}
static void stackStart() {
  sState = G_PLAY;
  sStateAt = sLastMs = millis();
  sN = 1; sX[0] = (SCR_W - 120) / 2; sW[0] = 120;
  sScore = 0; sStreak = 0; sNewBest = false; sCam = sCamTo = 0; sFall.on = false;
  sNewBlock();
}
static void stackOver() {
  sState = G_OVER;
  sStateAt = millis();
  gFlashUntil = millis() + 400; gFlashColor = RGB565(255, 40, 40);
  if (sScore > sBest) { sBest = sScore; sNewBest = true; prefs.putUShort("stk", sBest); }
  bStart(); bGlide(700, 150, 380);
  if (sNewBest) { bNote(0, 150); bNote(1047, 90); bNote(1319, 90); bNote(1568, 90); bNote(2093, 220); }
  bPlay();
  bump(+4, -2);
  Serial.printf("event=game_over stack score=%u best=%u\n", sScore, sBest);
}

static void sDrop() {
  int px = sX[sN - 1], pw = sW[sN - 1];
  int mx = (int)sMx;
  if (abs(mx - px) <= 3) mx = px;                       // PERFECT: snap, nothing cut
  int l = max(mx, px), r = min(mx + sMw, px + pw);
  uint32_t now = millis();
  if (r - l <= 0) {                                     // missed the tower completely
    sFall = {(float)mx, 0, 0, sMw, true, sColor(sN)};
    sFall.y = -(float)(sN * S_BH);
    stackOver();
    return;
  }
  if (r - l < sMw) {                                    // cut the overhang, it falls
    int cx = mx < px ? mx : r, cw = sMw - (r - l);
    sFall = {(float)cx, -(float)(sN * S_BH), 0, cw, true, sColor(sN)};
    sStreak = 0;
    bStart(); bNote(880, 40); bPlay();
  } else {
    sStreak++;
    sPerfectAt = now;
    gFlashUntil = now + 200; gFlashColor = RGB565(255, 220, 60);
    bStart(); bNote(1319 + min((int)sStreak, 6) * 120, 50); bNote(1760 + min((int)sStreak, 6) * 120, 70); bPlay();
  }
  if (sN < S_MAX) { sX[sN] = l; sW[sN] = r - l; sN++; }
  else { memmove(sX, sX + 1, (S_MAX - 1) * 2); memmove(sW, sW + 1, (S_MAX - 1) * 2); sX[S_MAX - 1] = l; sW[S_MAX - 1] = r - l; }
  sScore++;
  sCamTo = max(0, (sN - 6) * S_BH);                     // keep the top in view
  sNewBlock();
}

static void stackTouch(bool pressed, bool held) {
  (void)held;
  if (!pressed) return;
  uint32_t now = millis();
  sLastTouch = lastInteraction = now;
  if (sState == G_READY) stackStart();
  else if (sState == G_PLAY) sDrop();
  else if (sState == G_OVER && now - sStateAt > 700) stackStart();
}

static void stackTick() {
  if (!stackOn()) return;
  uint32_t now = millis();
  float dt = (now - sLastMs) / 1000.0f;
  sLastMs = now;
  if (dt > 0.05f) dt = 0.05f;
  sCam += (sCamTo - sCam) * min(1.0f, dt * 6);
  if (sFall.on) { sFall.vy += 900 * dt; sFall.y += sFall.vy * dt; if (sFall.y > 60) sFall.on = false; }
  if (sState != G_PLAY) {
    if (now - sLastTouch > 12000) stackExit();
    return;
  }
  sMx += sDir * sSpeed * dt;                            // slide back and forth
  if (sMx > SCR_W - sMw && sDir > 0) { sMx = SCR_W - sMw; sDir = -1; }
  if (sMx < 0 && sDir < 0) { sMx = 0; sDir = 1; }
}

static bool drawStackScreen() {
  if (!stackOn()) return false;
  uint32_t now = millis();
  canvas->fillScreen(RGB565(10, 12, 26));
  int base = SCR_H - 8 + (int)sCam;                     // y of the bottom of level 0
  canvas->fillRect(0, base, SCR_W, SCR_H, RGB565(28, 32, 52));
  int first = max(0, sN - 16);
  for (int i = first; i < sN; i++) {
    int y = base - (i + 1) * S_BH;
    if (y > SCR_H || y + S_BH < 0) continue;
    canvas->fillRect(sX[i], y, sW[i], S_BH - 1, sColor(i));
    canvas->drawFastHLine(sX[i], y, sW[i], RGB565(255, 255, 255));
  }
  if (sState == G_PLAY) {
    int y = base - (sN + 1) * S_BH;
    canvas->fillRect((int)sMx, y, sMw, S_BH - 1, sColor(sN));
    canvas->drawFastHLine((int)sMx, y, sMw, RGB565(255, 255, 255));
  }
  if (sFall.on) {
    int y = base + (int)sFall.y - S_BH;
    canvas->fillRect((int)sFall.x, y, sFall.w, S_BH - 1, sFall.c);
  }
  char buf[32];
  if (sState != G_READY) {
    snprintf(buf, sizeof(buf), "%u", sScore);
    canvas->setTextSize(3);
    canvas->setTextColor(RGB565(255, 255, 255));
    canvas->setCursor(SCR_W - 10 - strlen(buf) * 18, 8);
    canvas->print(buf);
  }
  if (sState == G_PLAY && sPerfectAt && now - sPerfectAt < 700) {
    snprintf(buf, sizeof(buf), sStreak > 1 ? "PERFECT x%u" : "PERFECT", sStreak);
    canvas->setTextSize(2);
    canvas->setTextColor(RGB565(255, 220, 60));
    canvas->setCursor(10, 10);
    canvas->print(buf);
  }
  if (sState == G_READY) {
    gCenter("STACK", 20, 4, RGB565(255, 150, 60));
    gCenter("Tap to drop the block on the tower", 64, 1, RGB565(200, 205, 220));
    gCenter("Exact landing = PERFECT, no cut", 78, 1, RGB565(140, 145, 165));
    snprintf(buf, sizeof(buf), "Best %u", sBest);
    gCenter(buf, 96, 2, RGB565(255, 220, 60));
  } else if (sState == G_OVER) {
    gCenter(sNewBest ? "NEW BEST!" : "CRASH!", 26, 3, sNewBest ? RGB565(255, 220, 60) : RGB565(255, 90, 80));
    snprintf(buf, sizeof(buf), "Height %u   Best %u", sScore, sBest);
    gCenter(buf, 60, 2, RGB565(235, 235, 240));
    if (now - sStateAt > 700) gCenter("Tap to play again", 86, 1, RGB565(170, 175, 190));
  }
  if (now < gFlashUntil) canvas->drawRect(0, 0, SCR_W, SCR_H, gFlashColor), canvas->drawRect(1, 1, SCR_W - 2, SCR_H - 2, gFlashColor);
  return true;
}
