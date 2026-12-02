// FLY! - one-button game: the little robot has a propeller.
// Touch (and hold) to fly up, let go to sink. Fly through the gaps between the crystal towers.
// Started from the game menu (games.h). Uses gFlashUntil / gFlashColor / gCenter / gDrawPlayer from hop_game.h.
#pragma once

static GameState fState = G_OFF;
#define flyOn() (fState != G_OFF)

static const int F_PX = 64, F_PW = 22, F_PH = 18;
static const int F_TOP = 0, F_FLOOR = 160;          // ceiling / ground
static const int F_TW = 30;                         // tower width

struct FTower { float x; int16_t gapY, gapH; bool scored; };
static FTower fTow[4];
static uint8_t fTowN = 0;
static float fY = 70, fVY = 0, fSpeed = 105, fDist = 0, fNext = 0;
static bool fHeld = false;
static uint16_t fScore = 0, fBest = 0;
static bool fNewBest = false;
static uint32_t fLastMs = 0, fStateAt = 0, fLastTouch = 0, fBuzzAt = 0;

static void flyEnter() {
  fState = G_READY;
  fStateAt = fLastTouch = millis();
  fBest = prefs.getUShort("fly", 0);
  fY = 70; fVY = 0; fTowN = 0; fDist = 0;
  Serial.println(F("event=game_open fly"));
}
static void flyExit() {
  if (!flyOn()) return;
  fState = G_OFF;
  Serial.println(F("event=game_close"));
}
static void flyStart() {
  fState = G_PLAY;
  fStateAt = fLastMs = millis();
  fTowN = 0; fScore = 0; fNewBest = false;
  fSpeed = 105; fDist = 0; fNext = 120;
  fY = 70; fVY = 0;
}
static void flyOver() {
  fState = G_OVER;
  fStateAt = millis();
  gFlashUntil = millis() + 400; gFlashColor = RGB565(255, 40, 40);
  if (fScore > fBest) { fBest = fScore; fNewBest = true; prefs.putUShort("fly", fBest); }
  bStart(); bGlide(900, 180, 320);
  if (fNewBest) { bNote(0, 150); bNote(1047, 90); bNote(1319, 90); bNote(1568, 90); bNote(2093, 220); }
  bPlay();
  bump(+4, -2);
  Serial.printf("event=game_over fly score=%u best=%u\n", fScore, fBest);
}

static void flyTouch(bool pressed, bool held) {
  fHeld = held;
  if (!pressed) return;
  uint32_t now = millis();
  fLastTouch = lastInteraction = now;
  if (fState == G_READY) flyStart();
  else if (fState == G_OVER) { if (now - fStateAt > 700) flyStart(); else return; }
  if (fState == G_PLAY) {
    fVY = min(fVY, -150.0f);                        // a little kick up on every touch
    bStart(); bGlide(600, 900, 40); bPlay();
  }
}

static void fSpawn() {
  if (fTowN >= 4) return;
  FTower t = {};
  t.x = SCR_W + 4;
  t.gapH = max(70, 98 - fScore / 2);                // wide gap, shrinks slowly (1 px per 2 towers)
  int prev = fTowN ? fTow[fTowN - 1].gapY + fTow[fTowN - 1].gapH / 2 : 80;
  int mid = constrain(prev + (int)random(-35, 36), 16 + t.gapH / 2, F_FLOOR - 12 - t.gapH / 2);
  t.gapY = mid - t.gapH / 2;
  fTow[fTowN++] = t;
  fNext = fDist + 210 + random(0, 50);              // room to line up between towers
}

static void flyTick() {
  if (!flyOn()) return;
  uint32_t now = millis();
  if (fState != G_PLAY) {
    if (now - fLastTouch > 12000) flyExit();
    return;
  }
  float dt = (now - fLastMs) / 1000.0f;
  fLastMs = now;
  if (dt > 0.05f) dt = 0.05f;

  // held = propeller lifts, released = gravity wins
  float acc = fHeld ? -1250.0f : 950.0f;
  fVY = constrain(fVY + acc * dt, -230.0f, 280.0f);
  fY += fVY * dt;
  if (fY < F_TOP + 6) { fY = F_TOP + 6; if (fVY < 0) fVY = 0; }
  if (fHeld && now - fBuzzAt > 140) {               // soft propeller buzz while flying up
    fBuzzAt = now;
    if (seqLen == 0) { bStart(); bNote(320 + random(0, 40), 25); bPlay(); }
  }
  if (fY + F_PH >= F_FLOOR) { fY = F_FLOOR - F_PH; flyOver(); return; }

  float dx = fSpeed * dt;
  fDist += dx;
  if (fDist >= fNext) fSpawn();
  int pT = (int)fY + 2, pB = (int)fY + F_PH - 2, pL = F_PX + 2, pR = F_PX + F_PW - 2;
  for (int i = 0; i < fTowN; i++) {
    FTower &t = fTow[i];
    t.x -= dx;
    if (pR > t.x && pL < t.x + F_TW && (pT < t.gapY || pB > t.gapY + t.gapH)) { flyOver(); return; }
    if (!t.scored && t.x + F_TW < F_PX) {
      t.scored = true; fScore++;
      bStart(); bNote(1568, 35); bNote(2093, 50); bPlay();
      fSpeed = min(175.0f, 105 + fScore * 3.0f);
    }
  }
  int k = 0;
  for (int i = 0; i < fTowN; i++) if (fTow[i].x + F_TW > -2) fTow[k++] = fTow[i];
  fTowN = k;
}

static void fDrawTower(const FTower &t) {
  int x = (int)t.x;
  uint16_t body = RGB565(120, 70, 220), edge = RGB565(200, 160, 255), dark = RGB565(70, 40, 140);
  int topH = t.gapY, botY = t.gapY + t.gapH;
  if (topH > 0) {
    canvas->fillRect(x, 0, F_TW, topH, body);
    canvas->fillRect(x - 3, topH - 8, F_TW + 6, 8, edge);
    for (int y = 6; y < topH - 10; y += 14) canvas->drawFastHLine(x + 4, y, F_TW - 8, dark);
  }
  canvas->fillRect(x, botY, F_TW, F_FLOOR - botY, body);
  canvas->fillRect(x - 3, botY, F_TW + 6, 8, edge);
  for (int y = botY + 14; y < F_FLOOR - 4; y += 14) canvas->drawFastHLine(x + 4, y, F_TW - 8, dark);
}
static void fDrawPlayer(int x, int y, bool dead, uint32_t now) {
  uint16_t body = RGB565(0, 200, 240), eye = RGB565(0, 0, 0), prop = RGB565(255, 200, 60);
  canvas->fillRoundRect(x, y, F_PW, F_PH, 5, body);
  canvas->fillRect(x + F_PW / 2 - 1, y - 4, 2, 4, body);                 // mast
  int w = (fHeld && !dead) ? ((now / 50) % 2 ? 10 : 3) : 7;            // spinning propeller
  canvas->fillRoundRect(x + F_PW / 2 - w, y - 6, w * 2, 3, 1, prop);
  if (dead) {
    for (int e = 0; e < 2; e++) {
      int ex = x + 6 + e * 9, ey = y + 7;
      canvas->drawLine(ex - 2, ey - 2, ex + 2, ey + 2, eye);
      canvas->drawLine(ex - 2, ey + 2, ex + 2, ey - 2, eye);
    }
  } else {
    int look = fVY < -40 ? -2 : (fVY > 120 ? 2 : 0);
    canvas->fillRoundRect(x + 5, y + 5 + look, 4, 7, 2, eye);
    canvas->fillRoundRect(x + 13, y + 5 + look, 4, 7, 2, eye);
  }
}

static bool drawFlyScreen() {
  if (!flyOn()) return false;
  uint32_t now = millis();
  canvas->fillScreen(RGB565(6, 8, 26));
  // stars drift slowly
  int so = (int)(fDist * 0.2f);
  for (int i = 0; i < 24; i++) {
    int sx = ((i * 97 + 13) - so) % (SCR_W + 20); if (sx < 0) sx += SCR_W + 20;
    int sy = (i * 53 + 7) % (F_FLOOR - 10);
    canvas->drawPixel(sx - 10, sy, i % 3 ? RGB565(90, 95, 140) : RGB565(200, 205, 255));
  }
  for (int i = 0; i < fTowN; i++) fDrawTower(fTow[i]);
  canvas->fillRect(0, F_FLOOR, SCR_W, SCR_H - F_FLOOR, RGB565(28, 32, 52));
  canvas->drawFastHLine(0, F_FLOOR, SCR_W, RGB565(120, 130, 170));
  int bob = fState == G_READY ? (int)(4 * sinf(now / 260.0f)) : 0;
  fDrawPlayer(F_PX, (int)fY + bob, fState == G_OVER, now);

  char buf[32];
  if (fState != G_READY) {
    snprintf(buf, sizeof(buf), "%u", fScore);
    canvas->setTextSize(3);
    canvas->setTextColor(RGB565(255, 255, 255));
    canvas->setCursor(SCR_W - 10 - strlen(buf) * 18, 8);
    canvas->print(buf);
  }
  if (fState == G_READY) {
    gCenter("FLY!", 24, 4, RGB565(190, 150, 255));
    gCenter("Hold to fly up - let go to sink", 70, 1, RGB565(200, 205, 220));
    gCenter("Fly through the gaps", 84, 1, RGB565(140, 145, 165));
    snprintf(buf, sizeof(buf), "Best %u", fBest);
    gCenter(buf, 104, 2, RGB565(255, 220, 60));
  } else if (fState == G_OVER) {
    gCenter(fNewBest ? "NEW BEST!" : "BONK!", 30, 3, fNewBest ? RGB565(255, 220, 60) : RGB565(255, 90, 80));
    snprintf(buf, sizeof(buf), "Score %u   Best %u", fScore, fBest);
    gCenter(buf, 66, 2, RGB565(235, 235, 240));
    if (now - fStateAt > 700) gCenter("Tap to play again", 94, 1, RGB565(170, 175, 190));
  }
  if (now < gFlashUntil) canvas->drawRect(0, 0, SCR_W, SCR_H, gFlashColor), canvas->drawRect(1, 1, SCR_W - 2, SCR_H - 2, gFlashColor);
  return true;
}
