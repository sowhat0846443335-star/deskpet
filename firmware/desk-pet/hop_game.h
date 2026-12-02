// HOP - a one-button game for the touch sensor.
// The robot's little head runs along; tap to hop over the bugs on the ground,
// stay low under the flying bugs, grab sparks for bonus points. Hold the tap for a higher hop.
// Started from the game menu (games.h). Leaves after 12 s without a touch on the start / game-over screen.
#pragma once

enum GameState : uint8_t { G_OFF, G_READY, G_PLAY, G_OVER };
static GameState gState = G_OFF;
#define hopOn() (gState != G_OFF)

static const int G_GROUND = 148;            // y of the ground line
static const int G_PX = 46;                 // player x
static const int G_PW = 26, G_PH = 22;      // player size
static const float G_GRAV = 1500, G_GRAV_HOLD = 820, G_JUMP = 500;

struct GObj { float x; int8_t kind; int8_t w, h; int16_t y; bool scored; }; // kind 0 bug, 1 flyer, 2 spark
static GObj gObj[8];
static uint8_t gObjN = 0;
static float gY = 0, gVY = 0;               // player height above ground (px, up = +)
static bool gHeld = false, gOnGround = true;
static uint8_t gAirJumps = 0;               // 1 extra hop in the air (double jump)
static uint32_t gBufAt = 0;                 // tap just before landing: hop as soon as we land
static float gSpeed = 150, gDist = 0, gNextSpawn = 0;
static uint16_t gScore = 0, gBest = 0;
static bool gNewBest = false;
static uint32_t gLastMs = 0, gStateAt = 0, gLastTouch = 0, gFlashUntil = 0;
static uint16_t gFlashColor = 0;

static void gSndJump()  { bStart(); bGlide(520, 1150, 70); bPlay(); }
static void gSndSpark() { bStart(); bNote(1760, 50); bNote(2350, 90); bPlay(); }
static void gSndTick()  { bStart(); bNote(1400, 25); bPlay(); }

static void hopEnter() {
  gState = G_READY;
  gStateAt = gLastTouch = millis();
  gBest = prefs.getUShort("hop", 0);
  gY = gVY = 0; gOnGround = true; gObjN = 0;
  Serial.println(F("event=game_open hop"));
}
static void hopExit() {
  if (!hopOn()) return;
  gState = G_OFF;
  Serial.println(F("event=game_close"));
}
static void hopStart() {
  gState = G_PLAY;
  gStateAt = gLastMs = millis();
  gObjN = 0; gScore = 0; gNewBest = false;
  gSpeed = 150; gDist = 0; gNextSpawn = 220;
  gY = gVY = 0; gOnGround = true; gAirJumps = 0; gBufAt = 0;
}
static void hopOver() {
  gState = G_OVER;
  gStateAt = millis();
  gFlashUntil = millis() + 400; gFlashColor = RGB565(255, 40, 40);
  if (gScore > gBest) { gBest = gScore; gNewBest = true; prefs.putUShort("hop", gBest); }
  bStart(); bGlide(900, 180, 320);                    // crash...
  if (gNewBest) { bNote(0, 150); bNote(1047, 90); bNote(1319, 90); bNote(1568, 90); bNote(2093, 220); } // ...new best!
  bPlay();
  bump(+4, -2);                      // playing together makes the pet happy (and a bit tired)
  Serial.printf("event=game_over score=%u best=%u\n", gScore, gBest);
}

static void gJump() {
  if (gOnGround) {
    gVY = G_JUMP; gOnGround = false; gAirJumps = 0;
    gSndJump();
  } else if (gAirJumps < 1) {                         // second tap in the air: double jump
    gAirJumps++;
    gVY = G_JUMP * 0.85f;
    bStart(); bGlide(900, 1700, 60); bPlay();
  } else {
    gBufAt = millis();                                // remember it for the landing
  }
}

// pressed: the finger just touched; held: finger is down
static void hopTouch(bool pressed, bool held) {
  gHeld = held;
  if (!pressed) return;
  uint32_t now = millis();
  gLastTouch = lastInteraction = now;
  if (gState == G_READY) { hopStart(); gJump(); }
  else if (gState == G_PLAY) gJump();
  else if (gState == G_OVER && now - gStateAt > 700) { hopStart(); gJump(); }
}

static void gSpawn() {
  if (gObjN >= 8) return;
  GObj o = {};
  o.x = SCR_W + 10;
  int r = random(100);
  if (gScore >= 8 && r < 25) {                       // flying bug: stay low!
    o.kind = 1; o.w = 20; o.h = 12; o.y = G_GROUND - G_PH - 6 - o.h - random(0, 8);
  } else {
    o.kind = 0; o.w = 16 + random(0, 3) * 7; o.h = 13 + random(0, 2) * 4; o.y = G_GROUND - o.h;
  }
  gObj[gObjN++] = o;
  if (random(100) < 30 && gObjN < 8) {               // a spark above the obstacle
    GObj s = {};
    s.kind = 2; s.w = 12; s.h = 12; s.x = o.x + o.w / 2 - 6;
    s.y = G_GROUND - 70 - random(0, 30);
    if (o.kind == 1) s.x += 80;
    gObj[gObjN++] = s;
  }
  // next one: always reachable (the hop lasts ~0.7 s), shorter gaps as it speeds up
  float air = 2 * G_JUMP / G_GRAV * gSpeed;
  gNextSpawn = gDist + air + 40 + random(0, (int)(gSpeed * 1.1f));
}

static void hopTick() {
  if (!hopOn()) return;
  uint32_t now = millis();
  if (gState != G_PLAY) {
    if (now - gLastTouch > 12000) hopExit();
    return;
  }
  float dt = (now - gLastMs) / 1000.0f;
  gLastMs = now;
  if (dt > 0.05f) dt = 0.05f;

  // player
  if (!gOnGround) {
    float g = (gHeld && gVY > 0) ? G_GRAV_HOLD : G_GRAV;  // hold = higher hop
    gVY -= g * dt;
    gY += gVY * dt;
    if (gY <= 0 && gVY <= 0) {                          // land only while falling (a hop starts at y = 0)
      gY = 0; gVY = 0; gOnGround = true; gAirJumps = 0;
      if (gBufAt && now - gBufAt < 180) gJump();
      gBufAt = 0;
    }
  }
  // world
  float dx = gSpeed * dt;
  gDist += dx;
  if (gDist >= gNextSpawn) gSpawn();
  int pTop = G_GROUND - G_PH - (int)gY, pL = G_PX + 3, pR = G_PX + G_PW - 3, pB = pTop + G_PH - 2;
  for (int i = 0; i < gObjN; i++) {
    GObj &o = gObj[i];
    o.x -= dx;
    bool hit = pR > o.x + 2 && pL < o.x + o.w - 2 && pB > o.y + 2 && pTop + 3 < o.y + o.h;
    if (hit) {
      if (o.kind == 2) {
        gScore += 3; o.x = -100;
        gSndSpark();
        gFlashUntil = now + 250; gFlashColor = RGB565(255, 220, 60);
      } else { hopOver(); return; }
    }
    if (o.kind != 2 && !o.scored && o.x + o.w < G_PX) {
      o.scored = true; gScore++;
      if (gScore % 10 == 0) gSndTick();
      gSpeed = min(380.0f, 150 + gScore * 5.0f);
    }
  }
  int k = 0;                                          // drop what left the screen
  for (int i = 0; i < gObjN; i++) if (gObj[i].x + gObj[i].w > -2) gObj[k++] = gObj[i];
  gObjN = k;
}

// ---- drawing ----
static void gDrawPlayer(int x, int top, bool dead) {
  uint16_t body = RGB565(0, 200, 240), eye = RGB565(0, 0, 0);
  canvas->fillRoundRect(x, top, G_PW, G_PH, 6, body);
  canvas->fillRect(x + G_PW / 2 - 1, top - 5, 2, 5, body);          // antenna
  canvas->fillCircle(x + G_PW / 2, top - 6, 2, RGB565(255, 200, 60));
  if (dead) {                                                        // x x
    for (int e = 0; e < 2; e++) {
      int ex = x + 7 + e * 10, ey = top + 8;
      canvas->drawLine(ex - 2, ey - 2, ex + 2, ey + 2, eye);
      canvas->drawLine(ex - 2, ey + 2, ex + 2, ey - 2, eye);
    }
  } else {
    int look = gOnGround ? 0 : -2;                                   // looks up while hopping
    canvas->fillRoundRect(x + 6, top + 6 + look, 5, 8, 2, eye);
    canvas->fillRoundRect(x + 16, top + 6 + look, 5, 8, 2, eye);
  }
}
static void gDrawBug(const GObj &o, uint32_t now) {
  int x = (int)o.x;
  uint16_t shell = o.kind == 1 ? RGB565(200, 80, 255) : RGB565(255, 70, 60);
  bool step = (now / 120) % 2;
  if (o.kind == 0) {                                                 // walking bug: legs
    for (int i = 0; i < 3; i++) {
      int lx = x + 3 + i * (o.w - 6) / 2;
      canvas->drawLine(lx, o.y + o.h - 3, lx + (step ? -2 : 2), G_GROUND - 1, RGB565(120, 120, 130));
    }
    canvas->fillRoundRect(x, o.y, o.w, o.h - 3, 6, shell);
    canvas->drawFastVLine(x + o.w / 2, o.y + 2, o.h - 6, RGB565(120, 20, 20));
  } else {                                                           // flying bug: wings
    canvas->fillEllipse(x + o.w / 2, o.y - 1, 8, step ? 5 : 2, RGB565(200, 220, 255));
    canvas->fillRoundRect(x, o.y, o.w, o.h, 6, shell);
  }
  canvas->fillCircle(x + 4, o.y + 4, 2, RGB565(255, 255, 255));      // eye
}
static void gDrawSpark(const GObj &o, uint32_t now) {
  int cx = (int)o.x + 6, cy = o.y + 6, r = 5 + ((now / 150) % 2);
  uint16_t c = RGB565(255, 220, 60);
  canvas->fillTriangle(cx, cy - r - 2, cx - 3, cy, cx + 3, cy, c);
  canvas->fillTriangle(cx, cy + r + 2, cx - 3, cy, cx + 3, cy, c);
  canvas->fillTriangle(cx - r - 2, cy, cx, cy - 3, cx, cy + 3, c);
  canvas->fillTriangle(cx + r + 2, cy, cx, cy - 3, cx, cy + 3, c);
}
static void gCenter(const char *s, int y, int size, uint16_t c) {
  canvas->setTextSize(size);
  canvas->setTextColor(c);
  canvas->setCursor((SCR_W - (int)strlen(s) * 6 * size) / 2, y);
  canvas->print(s);
}

static bool drawHopScreen() {
  if (!hopOn()) return false;
  uint32_t now = millis();
  canvas->fillScreen(RGB565(10, 12, 24));
  // far hills / dots scroll slowly, ground dashes scroll with the world
  int off = (int)(gDist * 0.25f) % 80;
  for (int i = -1; i < 6; i++) canvas->fillCircle(i * 80 - off + 40, G_GROUND + 6, 34, RGB565(22, 26, 46));
  canvas->fillRect(0, G_GROUND, SCR_W, SCR_H - G_GROUND, RGB565(28, 32, 52));
  canvas->drawFastHLine(0, G_GROUND, SCR_W, RGB565(120, 130, 170));
  int goff = (int)gDist % 24;
  for (int x = -goff; x < SCR_W; x += 24) canvas->drawFastHLine(x, G_GROUND + 8, 8, RGB565(70, 78, 110));

  for (int i = 0; i < gObjN; i++) {
    if (gObj[i].kind == 2) gDrawSpark(gObj[i], now); else gDrawBug(gObj[i], now);
  }
  int bob = (gState == G_READY) ? (int)(3 * sinf(now / 220.0f)) : 0;
  gDrawPlayer(G_PX, G_GROUND - G_PH - (int)gY - bob, gState == G_OVER);

  char buf[32];
  if (gState == G_PLAY || gState == G_OVER) {
    snprintf(buf, sizeof(buf), "%u", gScore);
    canvas->setTextSize(3);
    canvas->setTextColor(RGB565(255, 255, 255));
    canvas->setCursor(SCR_W - 10 - strlen(buf) * 18, 8);
    canvas->print(buf);
  }
  if (gState == G_READY) {
    gCenter("HOP!", 28, 4, RGB565(0, 220, 255));
    gCenter("Tap to jump - tap again in the air: double jump", 72, 1, RGB565(200, 205, 220));
    gCenter("Hop over bugs, stay low under flyers", 86, 1, RGB565(140, 145, 165));
    snprintf(buf, sizeof(buf), "Best %u", gBest);
    gCenter(buf, 106, 2, RGB565(255, 220, 60));
  } else if (gState == G_OVER) {
    gCenter(gNewBest ? "NEW BEST!" : "OOPS!", 30, 3, gNewBest ? RGB565(255, 220, 60) : RGB565(255, 90, 80));
    snprintf(buf, sizeof(buf), "Score %u   Best %u", gScore, gBest);
    gCenter(buf, 66, 2, RGB565(235, 235, 240));
    if (now - gStateAt > 700) gCenter("Tap to play again", 94, 1, RGB565(170, 175, 190));
  }
  if (now < gFlashUntil) canvas->drawRect(0, 0, SCR_W, SCR_H, gFlashColor), canvas->drawRect(1, 1, SCR_W - 2, SCR_H - 2, gFlashColor);
  return true;
}
