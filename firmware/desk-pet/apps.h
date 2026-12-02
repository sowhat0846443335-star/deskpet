// Main menu (tap the head 4 times): GAMES / FOCUS / SETTINGS.  Tap = next, hold = open.
// Also here: the break reminder and the "welcome back" greeting, which use how long the
// computer's keyboard and mouse have been idle (sent by deskpet in the @sys line as idle=).
#pragma once
#include "games.h"

static void drawStatusLine(const char *txt, uint16_t c);   // in desk-pet.ino

enum AppId : uint8_t { AP_NONE, AP_MENU, AP_GAMES, AP_FOCUS, AP_SETTINGS };
static AppId apActive = AP_NONE;
#define appOn() (apActive != AP_NONE)

// ---- one-button menus: short tap = next, hold 0.6 s = choose ----
struct HoldInput { uint32_t pressAt, openedAt; bool wasHeld, holdUsed; };
static const uint32_t HOLD_MS = 600;
static void holdReset(HoldInput &m) { m.pressAt = 0; m.openedAt = millis(); m.wasHeld = m.holdUsed = false; }
static int holdInput(HoldInput &m, bool pressed, bool held) {     // 0 nothing, 1 tap, 2 hold
  uint32_t now = millis();
  int r = 0;
  if (pressed) { m.pressAt = now; m.holdUsed = false; lastInteraction = now; }
  if (held && !m.holdUsed && m.pressAt && now - m.pressAt > HOLD_MS) { m.holdUsed = true; r = 2; }
  else if (!held && m.wasHeld && !m.holdUsed && now - m.openedAt > 300) r = 1;
  if (!held) m.pressAt = 0;
  m.wasHeld = held;
  return r;
}
static void holdBar(const HoldInput &m, int x, int y, int w, uint16_t c) {   // fills while holding
  if (!m.wasHeld || m.holdUsed || !m.pressAt) return;
  int fw = (int)(min(1.0f, (millis() - m.pressAt) / (float)HOLD_MS) * w);
  canvas->fillRoundRect(x, y, fw, 4, 2, c);
}

// ---- settings values (saved) ----
static const uint8_t BREAK_OPTS[] = {0, 30, 45, 50, 60};   // minutes, 0 = off
static uint8_t breakMin = 50;
static bool greetOn = true;
static void appSetup() {
  breakMin = prefs.getUChar("brk", 50);
  greetOn = prefs.getUChar("greet", 1) == 1;
  paletteIndex = prefs.getUChar("eye", 0) % PALETTE_COUNT;
}

// =====================================================================================
// FOCUS: a Pomodoro timer. 25 min focus, 5 min break (15 after every 4th focus).
// Tap = start / pause / resume, hold = stop.
// =====================================================================================
enum PoPhase : uint8_t { PO_READY, PO_FOCUS, PO_BREAK, PO_NEXT };
static PoPhase poPhase = PO_READY;
static bool poPaused = false;
static uint32_t poEndAt = 0, poLen = 0, poLeft = 0, poTouchAt = 0, poPhaseAt = 0;
static uint8_t poCount = 0;                        // focus sessions done (since power-up)
static uint32_t poFocusMs = 25UL * 60 * 1000, poBreakMs = 5UL * 60 * 1000, poLongMs = 15UL * 60 * 1000;
static HoldInput poIn;

static void poChime(bool toBreak) {
  bStart();
  if (toBreak) { bNote(1047, 120); bNote(1319, 120); bNote(1568, 160); bNote(0, 100); bNote(1568, 90); bNote(2093, 260); }
  else         { bNote(1568, 120); bNote(1319, 120); bNote(1047, 200); bNote(0, 120); bNote(1047, 90); bNote(1047, 160); }
  bPlay();
}
static void poBegin(PoPhase p, uint32_t len) {
  poPhase = p; poLen = len; poEndAt = millis() + len; poPaused = false; poPhaseAt = millis();
}
static void focusOpen() {
  apActive = AP_FOCUS;
  poPhase = PO_READY; poPaused = false;
  poTouchAt = poPhaseAt = millis();
  holdReset(poIn);
  Serial.println(F("event=focus_open"));
}
static void focusStop() {
  apActive = AP_NONE;
  poPhase = PO_READY;
  Serial.println(F("event=focus_stop"));
}
static uint32_t poRemaining() {
  if (poPhase != PO_FOCUS && poPhase != PO_BREAK) return 0;
  if (poPaused) return poLeft;
  uint32_t now = millis();
  return now >= poEndAt ? 0 : poEndAt - now;
}
static void focusTouch(bool pressed, bool held) {
  if (pressed) poTouchAt = millis();
  int a = holdInput(poIn, pressed, held);
  if (a == 2) { bStart(); bGlide(900, 400, 200); bPlay(); focusStop(); return; }
  if (a != 1) return;
  if (poPhase == PO_READY || poPhase == PO_NEXT) { poBegin(PO_FOCUS, poFocusMs); sndPoke(); Serial.println(F("event=focus_start")); }
  else if (poPaused) { poPaused = false; poEndAt = millis() + poLeft; sndPoke(); }
  else { poLeft = poRemaining(); poPaused = true; sndPoke(); }
}
static void focusTick() {
  uint32_t now = millis();
  if ((poPhase == PO_READY && now - poTouchAt > 15000) ||          // never started
      (poPhase == PO_NEXT && now - poPhaseAt > 10UL * 60 * 1000)) { focusStop(); return; }   // nobody came back
  if (poPaused || (poPhase != PO_FOCUS && poPhase != PO_BREAK)) return;
  if (now < poEndAt) return;
  if (poPhase == PO_FOCUS) {
    poCount++;
    poChime(true);
    gFlashUntil = now + 2500; gFlashColor = RGB565(40, 210, 110);
    poBegin(PO_BREAK, poCount % 4 == 0 ? poLongMs : poBreakMs);
    Serial.printf("event=focus_done count=%u\n", poCount);
  } else {
    poChime(false);
    gFlashUntil = now + 2500; gFlashColor = RGB565(255, 90, 60);
    poPhase = PO_NEXT; poPhaseAt = now;
    Serial.println(F("event=break_done"));
  }
}
static bool drawFocusScreen() {
  uint32_t now = millis();
  bool brk = poPhase == PO_BREAK;
  uint16_t accent = brk ? RGB565(40, 210, 110) : RGB565(255, 90, 60);
  canvas->fillScreen(RGB565(10, 10, 18));
  // progress ring on the left
  int cx = 86, cy = 86, r = 62;
  float prog = (poPhase == PO_FOCUS || poPhase == PO_BREAK) && poLen ? 1.0f - (float)poRemaining() / poLen : 0;
  for (int i = 0; i < 60; i++) {
    float a = -PI / 2 + i * (2 * PI / 60);
    int x = cx + (int)(r * cosf(a)), y = cy + (int)(r * sinf(a));
    if (i < (int)(prog * 60 + 0.5f)) canvas->fillCircle(x, y, 4, accent);
    else canvas->fillCircle(x, y, 2, RGB565(50, 54, 70));
  }
  char buf[24];
  uint32_t left = poRemaining();
  if (poPhase == PO_READY) snprintf(buf, sizeof(buf), "%02lu:00", (unsigned long)(poFocusMs / 60000));
  else if (poPhase == PO_NEXT) snprintf(buf, sizeof(buf), "00:00");
  else snprintf(buf, sizeof(buf), "%02lu:%02lu", (unsigned long)(left / 60000), (unsigned long)((left / 1000) % 60));
  bool blink = poPaused && (now / 500) % 2;
  canvas->setTextSize(3);
  canvas->setTextColor(blink ? RGB565(90, 90, 100) : RGB565(255, 255, 255));
  canvas->setCursor(cx - 45, cy - 10);
  canvas->print(buf);
  // right side: what is happening
  int tx = 172;
  canvas->setTextSize(2);
  canvas->setTextColor(accent);
  canvas->setCursor(tx, 22);
  canvas->print(poPhase == PO_READY ? "FOCUS" : poPhase == PO_FOCUS ? (poPaused ? "PAUSED" : "FOCUS") :
                poPhase == PO_BREAK ? (poPaused ? "PAUSED" : "BREAK") : "BREAK OVER");
  canvas->setTextSize(1);
  canvas->setTextColor(RGB565(200, 205, 220));
  const char *l1 = poPhase == PO_READY ? "25 min of work," : poPhase == PO_FOCUS ? "Stay on one task." :
                   poPhase == PO_BREAK ? "Stand up, stretch," : "Ready for the";
  const char *l2 = poPhase == PO_READY ? "then a 5 min break" : poPhase == PO_FOCUS ? "I'll call you for" :
                   poPhase == PO_BREAK ? "rest your eyes." : "next round?";
  const char *l3 = poPhase == PO_FOCUS ? "your break." : "";
  canvas->setCursor(tx, 48); canvas->print(l1);
  canvas->setCursor(tx, 60); canvas->print(l2);
  canvas->setCursor(tx, 72); canvas->print(l3);
  for (int i = 0; i < 4; i++)                                    // sessions done in this set of 4
    canvas->fillCircle(tx + 6 + i * 16, 96, 5, i < (poCount % 4 == 0 && poCount && poPhase == PO_BREAK ? 4 : poCount % 4) ? RGB565(255, 90, 60) : RGB565(50, 54, 70));
  snprintf(buf, sizeof(buf), "%u done", poCount);
  canvas->setCursor(tx + 70, 93); canvas->print(buf);
  canvas->setTextColor(RGB565(150, 155, 170));
  canvas->setCursor(tx, 128);
  canvas->print(poPhase == PO_READY || poPhase == PO_NEXT ? "Tap = start" : poPaused ? "Tap = resume" : "Tap = pause");
  canvas->setCursor(tx, 142); canvas->print("Hold = stop");
  holdBar(poIn, tx, 156, 130, RGB565(255, 90, 60));
  if (now < gFlashUntil) canvas->drawRect(0, 0, SCR_W, SCR_H, gFlashColor), canvas->drawRect(1, 1, SCR_W - 2, SCR_H - 2, gFlashColor);
  return true;
}

// =====================================================================================
// SETTINGS: tap = next line, hold = change it.
// =====================================================================================
static const char *ST_ITEMS[] = {"Volume", "Eye colour", "Break reminder", "Welcome back", "Reset game scores", "Back"};
static const uint8_t ST_N = 6;
static uint8_t stSel = 0;
static uint32_t stTouchAt = 0, stDoneAt = 0;
static HoldInput stIn;
static void settingsOpen() {
  apActive = AP_SETTINGS; stSel = 0; stTouchAt = millis(); stDoneAt = 0;
  holdReset(stIn);
  Serial.println(F("event=settings_open"));
}
static void appEnter();
static void settingsTouch(bool pressed, bool held) {
  if (pressed) stTouchAt = millis();
  int a = holdInput(stIn, pressed, held);
  if (a == 1) { stSel = (stSel + 1) % ST_N; sndPoke(); return; }
  if (a != 2) return;
  switch (stSel) {
    case 0: setVolume(volume >= VOL_MAX ? 0 : volume + 1, true); sndPoke(); break;
    case 1: paletteIndex = (paletteIndex + 1) % PALETTE_COUNT; prefs.putUChar("eye", paletteIndex); sndPoke(); break;
    case 2: {
      int i = 0; while (i < (int)sizeof(BREAK_OPTS) && BREAK_OPTS[i] != breakMin) i++;
      breakMin = BREAK_OPTS[(i + 1) % sizeof(BREAK_OPTS)]; prefs.putUChar("brk", breakMin); sndPoke(); break;
    }
    case 3: greetOn = !greetOn; prefs.putUChar("greet", greetOn ? 1 : 0); sndPoke(); break;
    case 4:
      for (int g = 0; g < GM_COUNT; g++) prefs.remove(GAMES[g].key);
      stDoneAt = millis(); bStart(); bNote(1568, 60); bNote(1047, 120); bPlay();
      Serial.println(F("event=scores_reset"));
      break;
    default: appEnter(); break;                                  // Back
  }
}
static void settingsTick() { if (millis() - stTouchAt > 15000) { apActive = AP_NONE; Serial.println(F("event=settings_close")); } }
static bool drawSettingsScreen() {
  uint32_t now = millis();
  canvas->fillScreen(RGB565(8, 10, 20));
  canvas->setTextSize(2);
  canvas->setTextColor(RGB565(255, 255, 255));
  canvas->setCursor(12, 6);
  canvas->print("SETTINGS");
  canvas->setTextSize(1);
  canvas->setTextColor(RGB565(150, 155, 170));
  canvas->setCursor(150, 10);
  canvas->print("Tap = next  Hold = change");
  for (int i = 0; i < ST_N; i++) {
    int y = 28 + i * 22;
    bool sel = i == stSel;
    if (sel) canvas->fillRoundRect(6, y - 3, SCR_W - 12, 20, 6, RGB565(30, 36, 60));
    canvas->setTextSize(1);
    canvas->setTextColor(sel ? RGB565(255, 255, 255) : RGB565(170, 175, 190));
    canvas->setCursor(16, y + 4);
    canvas->print(ST_ITEMS[i]);
    char v[24] = "";
    uint16_t vc = RGB565(0, 220, 255);
    switch (i) {
      case 0:
        for (int k = 1; k <= VOL_MAX; k++)                       // small volume bars
          canvas->fillRect(220 + k * 12, y + 12 - k * 2, 8, k * 2 + 2, k <= volume ? vc : RGB565(50, 54, 70));
        if (volume == 0) snprintf(v, sizeof(v), "off");
        break;
      case 1:
        canvas->fillRoundRect(282, y, 22, 14, 4, PALETTES[paletteIndex].fg);
        snprintf(v, sizeof(v), "%s", PALETTES[paletteIndex].name);
        break;
      case 2: if (breakMin) snprintf(v, sizeof(v), "every %u min", breakMin); else snprintf(v, sizeof(v), "off"); break;
      case 3: snprintf(v, sizeof(v), greetOn ? "on" : "off"); break;
      case 4: if (stDoneAt && now - stDoneAt < 2000) { snprintf(v, sizeof(v), "done!"); vc = RGB565(40, 210, 110); } break;
    }
    if (v[0]) {
      canvas->setTextColor(vc);
      int vx = (i == 0) ? 200 : (i == 1 ? 274 - (int)strlen(v) * 6 : SCR_W - 16 - (int)strlen(v) * 6);
      canvas->setCursor(vx, y + 4);
      canvas->print(v);
    }
    if (sel) holdBar(stIn, 16, y + 14, 120, RGB565(40, 210, 110));
  }
  return true;
}

// =====================================================================================
// Main menu
// =====================================================================================
struct AppInfo { const char *name, *line; uint16_t accent; };
static const AppInfo APPS[] = {
  {"GAMES",    "5 games to play",        RGB565(0, 220, 255)},
  {"FOCUS",    "25 min work timer",      RGB565(255, 90, 60)},
  {"SETTINGS", "sound, eyes, reminders", RGB565(200, 205, 220)},
};
static const uint8_t AP_COUNT = 3;
static uint8_t apSel = 0;
static uint32_t apTouchAt = 0, apSlideAt = 0;
static HoldInput apIn;
static void appEnter() {
  gameExit();
  apActive = AP_MENU; apTouchAt = millis(); apSlideAt = 0;
  holdReset(apIn);
  Serial.println(F("event=menu"));
}
static void appExit() { gameExit(); apActive = AP_NONE; }
static void menuTouch(bool pressed, bool held) {
  if (pressed) apTouchAt = millis();
  int a = holdInput(apIn, pressed, held);
  if (a == 1) { apSel = (apSel + 1) % AP_COUNT; apSlideAt = millis(); sndPoke(); }
  else if (a == 2) {
    bStart(); bNote(1047, 60); bNote(1568, 90); bPlay();
    if (apSel == 0) { apActive = AP_GAMES; gameEnter(); gmOpenedAt = millis(); gmWasHeld = held; gmHoldUsed = true; }
    else if (apSel == 1) { focusOpen(); poIn.wasHeld = held; poIn.holdUsed = true; }
    else { settingsOpen(); stIn.wasHeld = held; stIn.holdUsed = true; }
  }
}
static void apIcon(uint8_t i, int cx, int cy, uint32_t now) {
  int b = (int)(3 * sinf(now / 200.0f));
  if (i == 0) {                                            // game pad
    canvas->fillRoundRect(cx - 30, cy - 12 + b, 60, 26, 12, RGB565(0, 200, 240));
    canvas->fillRect(cx - 20, cy - 2 + b, 12, 4, RGB565(10, 12, 24));
    canvas->fillRect(cx - 16, cy - 6 + b, 4, 12, RGB565(10, 12, 24));
    canvas->fillCircle(cx + 12, cy - 2 + b, 3, RGB565(255, 70, 60));
    canvas->fillCircle(cx + 20, cy + 4 + b, 3, RGB565(255, 220, 60));
  } else if (i == 1) {                                     // timer ring
    for (int k = 0; k < 24; k++) {
      float a = -PI / 2 + k * (2 * PI / 24);
      canvas->fillCircle(cx + (int)(16 * cosf(a)), cy + (int)(16 * sinf(a)), 2, k < (int)((now / 120) % 25) ? RGB565(255, 90, 60) : RGB565(60, 60, 80));
    }
  } else {                                                 // sliders
    for (int k = 0; k < 3; k++) {
      int y = cy - 12 + k * 12;
      canvas->drawFastHLine(cx - 26, y, 52, RGB565(120, 125, 145));
      int kx = cx - 20 + ((k * 17 + (now / 40)) % 40);
      canvas->fillCircle(kx, y, 4, RGB565(200, 205, 220));
    }
  }
}
static bool drawMenuScreen() {
  uint32_t now = millis();
  canvas->fillScreen(RGB565(8, 10, 20));
  const AppInfo &g = APPS[apSel];
  int slide = (apSlideAt && now - apSlideAt < 180) ? (int)(60 * (1.0f - (now - apSlideAt) / 180.0f)) : 0;
  int x0 = 40 + slide, w = SCR_W - 80;
  canvas->fillRoundRect(x0, 8, w, 128, 12, RGB565(22, 26, 46));
  canvas->drawRoundRect(x0, 8, w, 128, 12, g.accent);
  canvas->drawRoundRect(x0 + 1, 9, w - 2, 126, 11, g.accent);
  apIcon(apSel, x0 + w / 2, 42, now);
  canvas->setTextSize(3);
  canvas->setTextColor(g.accent);
  canvas->setCursor(x0 + (w - (int)strlen(g.name) * 18) / 2, 74);
  canvas->print(g.name);
  canvas->setTextSize(1);
  canvas->setTextColor(RGB565(200, 205, 220));
  canvas->setCursor(x0 + (w - (int)strlen(g.line) * 6) / 2, 104);
  canvas->print(g.line);
  canvas->fillTriangle(SCR_W - 22, 64, SCR_W - 22, 80, SCR_W - 12, 72, RGB565(120, 125, 145));
  int dx = SCR_W / 2 - (AP_COUNT - 1) * 7;
  for (int i = 0; i < AP_COUNT; i++) canvas->fillCircle(dx + i * 14, 146, i == apSel ? 4 : 2, i == apSel ? g.accent : RGB565(90, 95, 115));
  gCenter("Tap = next     Hold = open", 158, 1, RGB565(170, 175, 190));
  holdBar(apIn, x0 + 12, 126, w - 24, RGB565(40, 210, 110));
  return true;
}

// =====================================================================================
// Break reminder + welcome back (computer keyboard / mouse activity from deskpet)
// =====================================================================================
static const float PR_ACTIVE_S = 60, PR_AWAY_S = 8 * 60;   // used in the last minute / gone for 8 min
static bool prPresent = false, prWasAway = false;
static uint32_t prActiveSince = 0, prNextBreak = 0, prSleepAt = 0;
static uint32_t brkShownAt = 0;                           // break screen visible since (0 = hidden)
static uint32_t prMsgUntil = 0;
static const char *prMsg = "";
static bool breakShowing() { return brkShownAt != 0; }
static void breakDismiss(bool snooze) {
  brkShownAt = 0;
  if (snooze) prNextBreak = millis() + 10UL * 60 * 1000;   // ask again in 10 min
}
static bool petIsFree() { return !appOn() && ccShown == CC_IDLE && !sysMode && !petting; }
static void prGreet() {
  if (!petIsFree()) return;
  if (state == ASLEEP) { quietWake = true; wakeUp(); }
  setExpression(HAPPY, 3000);
  eyes.anim_laugh();
  sndHello();
  prMsg = "Welcome back!"; prMsgUntil = millis() + 3000;
  Serial.println(F("event=welcome_back"));
}
static void prTick() {
  uint32_t now = millis();
  static uint32_t last = 0;
  if (now - last < 1000) return;
  last = now;
  if (prSleepAt && now >= prSleepAt) {                     // said bye: now doze off
    prSleepAt = 0;
    if (petIsFree() && state == AWAKE) { nextQuiet = true; goToSleep(); }
  }
  bool fresh = sysv.at && now - sysv.at < 10000 && sysv.idle >= 0;
  bool gone = false;
  if (!fresh) gone = prPresent && sysv.at && now - sysv.at > 60000;   // computer asleep / unplugged
  else if (sysv.idle >= PR_AWAY_S) gone = true;
  if (gone) {
    if (prPresent) {
      prPresent = false;
      if (breakShowing()) breakDismiss(false);
      Serial.println(F("event=owner_away"));
      if (greetOn && petIsFree() && state == AWAKE) { setExpression(TIRED, 3000); prSleepAt = now + 3000; }
    }
    prWasAway = true;
    return;
  }
  if (!fresh) return;
  if (!prPresent && sysv.idle < PR_ACTIVE_S) {             // somebody is using the computer
    prPresent = true;
    prActiveSince = now;
    prNextBreak = now + (uint32_t)breakMin * 60000UL;
    if (prWasAway && greetOn) prGreet();
    prWasAway = false;
  }
  if (prPresent && breakMin && now >= prNextBreak && !breakShowing()) {
    if (gameOn() || apActive == AP_FOCUS || (ccShown == CC_WAITING && !ccAcked)) { prNextBreak = now + 2UL * 60 * 1000; return; }   // not now
    brkShownAt = now;
    prNextBreak = now + 10UL * 60 * 1000;
    if (state == ASLEEP) { quietWake = true; wakeUp(); }
    bStart(); bNote(1319, 120); bNote(0, 60); bNote(1047, 120); bNote(0, 60); bNote(784, 240); bPlay();
    Serial.println(F("event=break_reminder"));
  }
  if (breakShowing() && now - brkShownAt > 60000) breakDismiss(false);   // hide after a minute, ask again later
}
static bool drawBreakScreen() {
  uint32_t now = millis();
  canvas->fillScreen(RGB565(10, 24, 20));
  // a little robot stretching its arms
  int cx = 64, cy = 92, up = (int)(6 * sinf(now / 300.0f));
  canvas->fillRoundRect(cx - 22, cy - 18, 44, 36, 10, RGB565(0, 200, 240));
  canvas->fillRoundRect(cx - 12, cy - 8, 7, 12, 3, RGB565(0, 0, 0));
  canvas->fillRoundRect(cx + 5, cy - 8, 7, 12, 3, RGB565(0, 0, 0));
  canvas->drawLine(cx - 22, cy, cx - 40, cy - 30 - up, RGB565(0, 200, 240));
  canvas->drawLine(cx - 21, cy + 1, cx - 39, cy - 29 - up, RGB565(0, 200, 240));
  canvas->drawLine(cx + 22, cy, cx + 40, cy - 30 - up, RGB565(0, 200, 240));
  canvas->drawLine(cx + 21, cy + 1, cx + 39, cy - 29 - up, RGB565(0, 200, 240));
  int tx = 124;
  canvas->setTextSize(2);
  canvas->setTextColor(RGB565(40, 230, 140));
  canvas->setCursor(tx, 30); canvas->print("Time for");
  canvas->setCursor(tx, 50); canvas->print("a break!");
  char buf[40];
  uint32_t mins = (now - prActiveSince) / 60000;
  snprintf(buf, sizeof(buf), "You've worked %lu min.", (unsigned long)mins);
  canvas->setTextSize(1);
  canvas->setTextColor(RGB565(220, 230, 225));
  canvas->setCursor(tx, 80); canvas->print(buf);
  canvas->setCursor(tx, 94); canvas->print("Stand up, stretch,");
  canvas->setCursor(tx, 106); canvas->print("look far away.");
  canvas->setTextColor(RGB565(150, 170, 160));
  canvas->setCursor(tx, 136); canvas->print("Tap = OK (again in 10 min)");
  return true;
}

// ---- glue used by desk-pet.ino ----
static void appTouch(bool pressed, bool held) {
  if (breakShowing() && !gameOn()) { if (pressed) { breakDismiss(true); sndPoke(); } return; }   // OK on the break screen
  switch (apActive) {
    case AP_MENU: menuTouch(pressed, held); break;
    case AP_GAMES: gameTouch(pressed, held); break;
    case AP_FOCUS: focusTouch(pressed, held); break;
    case AP_SETTINGS: settingsTouch(pressed, held); break;
    default: break;
  }
}
static void appTick() {
  prTick();
  if (!appOn()) return;
  bool claudeNeedsYou = ccShown == CC_WAITING && !ccAcked;
  switch (apActive) {
    case AP_MENU: if (claudeNeedsYou || millis() - apTouchAt > 12000) appExit(); break;
    case AP_GAMES: gameTick(); if (!gameOn()) apActive = AP_NONE; break;
    case AP_FOCUS: focusTick(); break;                       // keeps running while Claude asks something
    case AP_SETTINGS: if (claudeNeedsYou) apActive = AP_NONE; else settingsTick(); break;
    default: break;
  }
}
static bool drawAppScreen() {
  bool claudeNeedsYou = ccShown == CC_WAITING && !ccAcked;
  if (breakShowing() && !claudeNeedsYou && !gameOn()) return drawBreakScreen();
  switch (apActive) {
    case AP_MENU: return drawMenuScreen();
    case AP_GAMES: return drawGameScreen();
    case AP_FOCUS: return claudeNeedsYou ? false : drawFocusScreen();   // Claude's question shows on top
    case AP_SETTINGS: return drawSettingsScreen();
    default: return false;
  }
}
static void appOverlay() {                                   // short messages over the pet's eyes
  if (prMsgUntil && millis() < prMsgUntil) drawStatusLine(prMsg, RGB565(255, 220, 60));
}
// LED colour while an app / reminder is on screen; false = let the pet decide
static bool appLed(uint32_t now, float &r, float &g, float &b) {
  float slow = 0.5f + 0.5f * sinf(now / 1400.0f);
  if (now < gFlashUntil && (appOn() || breakShowing())) {
    r = ((gFlashColor >> 11) & 31) * 4.5f; g = ((gFlashColor >> 5) & 63) * 2.2f; b = (gFlashColor & 31) * 4.5f;
    return true;
  }
  if (breakShowing()) { r = 0; g = 110 * slow + 20; b = 50 * slow; return true; }
  if (apActive == AP_FOCUS) {
    if (poPhase == PO_FOCUS && !poPaused) { r = 60 * slow + 10; g = 8; b = 0; }
    else if (poPhase == PO_BREAK) { r = 0; g = 70 * slow + 10; b = 20; }
    else { r = 30; g = 30; b = 40; }
    return true;
  }
  if (appOn()) { r = 0; g = 60 * (0.4f + 0.2f * slow); b = 90 * (0.4f + 0.2f * slow); return true; }
  return false;
}
