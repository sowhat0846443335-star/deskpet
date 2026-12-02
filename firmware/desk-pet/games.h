// Game menu: tap the head 4 times. Tap = next game, hold = play.
// Each game leaves by itself after 12 s without a touch; the menu does too.
#pragma once
#include "hop_game.h"
#include "fly_game.h"
#include "stack_game.h"
#include "react_game.h"
#include "fish_game.h"

enum GameId : uint8_t { GM_NONE, GM_MENU, GM_HOP, GM_FLY, GM_STACK, GM_REACT, GM_FISH };
struct GameInfo { const char *name, *line, *key; uint16_t accent; bool lowIsBest; const char *unit; };
static const GameInfo GAMES[] = {
  {"HOP!",  "jump over the bugs",     "hop",  RGB565(0, 220, 255),   false, ""},
  {"FLY!",  "fly through the gaps",   "fly",  RGB565(190, 150, 255), false, ""},
  {"STACK", "build the tallest tower","stk",  RGB565(255, 150, 60),  false, ""},
  {"QUICK!","how fast are you?",      "rx",   RGB565(40, 210, 110),  true,  " ms"},
  {"FISH",  "catch the biggest fish", "fish", RGB565(40, 200, 220),  false, " cm"},
};
static const uint8_t GM_COUNT = sizeof(GAMES) / sizeof(GAMES[0]);
static GameId gmActive = GM_NONE;
static uint8_t gmSel = 0;
static uint16_t gmBest[GM_COUNT];                 // read once when the menu opens
static uint32_t gmPressAt = 0, gmLastTouch = 0, gmOpenedAt = 0, gmSlideAt = 0;
static int8_t gmSlideFrom = -1;
static bool gmWasHeld = false, gmHoldUsed = false;
#define gameOn() (gmActive != GM_NONE)

static void gameEnter() {                         // open the menu
  gmActive = GM_MENU;
  gmOpenedAt = gmLastTouch = millis();
  gmWasHeld = gmHoldUsed = false;
  gmPressAt = 0; gmSlideFrom = -1;
  for (int i = 0; i < GM_COUNT; i++) gmBest[i] = prefs.getUShort(GAMES[i].key, 0);
  Serial.println(F("event=game_menu"));
}
static void gamePlay(uint8_t which) {
  gmSel = which % GM_COUNT;
  gmActive = (GameId)(GM_HOP + gmSel);
  switch (gmActive) {
    case GM_HOP: hopEnter(); break;
    case GM_FLY: flyEnter(); break;
    case GM_STACK: stackEnter(); break;
    case GM_REACT: reactEnter(); break;
    case GM_FISH: fishEnter(); break;
    default: break;
  }
  bStart(); bNote(1047, 60); bNote(1568, 90); bPlay();
}
static void gameExit() {
  hopExit(); flyExit(); stackExit(); reactExit(); fishExit();
  if (gmActive == GM_MENU) Serial.println(F("event=game_close"));
  gmActive = GM_NONE;
}

// pressed: finger just touched; held: finger is down
static void gameTouch(bool pressed, bool held) {
  uint32_t now = millis();
  switch (gmActive) {
    case GM_HOP: hopTouch(pressed, held); return;
    case GM_FLY: flyTouch(pressed, held); return;
    case GM_STACK: stackTouch(pressed, held); return;
    case GM_REACT: reactTouch(pressed, held); return;
    case GM_FISH: fishTouch(pressed, held); return;
    default: break;
  }
  // menu
  if (pressed) { gmPressAt = now; gmHoldUsed = false; gmLastTouch = lastInteraction = now; }
  if (held && !gmHoldUsed && gmPressAt && now - gmPressAt > 600) {      // hold: play the chosen game
    gmHoldUsed = true;
    gamePlay(gmSel);
  } else if (!held && gmWasHeld && !gmHoldUsed && now - gmOpenedAt > 300) {   // short tap: next game
    gmSlideFrom = gmSel; gmSlideAt = now;
    gmSel = (gmSel + 1) % GM_COUNT;
    sndPoke();
  }
  if (!held) gmPressAt = 0;
  gmWasHeld = held;
}

static void gameTick() {
  if (!gameOn()) return;
  if (ccShown == CC_WAITING && !ccAcked) { gameExit(); buzOff(); return; }   // Claude needs you: stop the game
  switch (gmActive) {
    case GM_HOP: hopTick(); if (!hopOn()) gmActive = GM_NONE; return;
    case GM_FLY: flyTick(); if (!flyOn()) gmActive = GM_NONE; return;
    case GM_STACK: stackTick(); if (!stackOn()) gmActive = GM_NONE; return;
    case GM_REACT: reactTick(); if (!reactOn()) gmActive = GM_NONE; return;
    case GM_FISH: fishTick(); if (!fishOn()) gmActive = GM_NONE; return;
    default: break;
  }
  if (millis() - gmLastTouch > 12000) gameExit();
}

// little picture of each game, centred on (cx, cy)
static void gmIcon(uint8_t g, int cx, int cy, uint32_t now) {
  int b = (int)(3 * sinf(now / 200.0f));
  switch (g) {
    case 0:   // HOP!: robot jumping a bug
      canvas->drawFastHLine(cx - 40, cy + 14, 80, RGB565(120, 130, 170));
      canvas->fillRoundRect(cx - 28, cy - 4 - abs(b) * 3, 20, 17, 5, RGB565(0, 200, 240));
      canvas->fillRoundRect(cx + 10, cy + 4, 20, 10, 5, RGB565(255, 70, 60));
      break;
    case 1:   // FLY!: robot with propeller between towers
      canvas->fillRect(cx + 14, cy - 22, 16, 14, RGB565(120, 70, 220));
      canvas->fillRect(cx + 14, cy + 6, 16, 16, RGB565(120, 70, 220));
      canvas->fillRoundRect(cx - 24, cy - 6 + b, 18, 15, 4, RGB565(0, 200, 240));
      canvas->fillRect(cx - 23, cy - 10 + b, 16, 2, RGB565(255, 200, 60));
      break;
    case 2:   // STACK: tower of blocks
      for (int i = 0; i < 4; i++) canvas->fillRect(cx - 30 + i * 4 + (i == 3 ? b * 2 : 0), cy + 12 - i * 9, 60 - i * 8, 8, sColor(i));
      break;
    case 3:   // QUICK!: red -> green light
      canvas->fillCircle(cx - 16, cy, 12, RGB565(190, 30, 40));
      canvas->fillCircle(cx + 16, cy, 12, (now / 600) % 2 ? RGB565(20, 190, 80) : RGB565(20, 70, 40));
      break;
    case 4:   // FISH: fish under waves
      for (int x = cx - 40; x < cx + 40; x += 4) canvas->fillRect(x, cy - 12 + (int)(2 * sinf(x / 8.0f + now / 300.0f)), 4, 2, RGB565(60, 130, 200));
      hDrawFish(cx + b * 2, cy + 6, 34, RGB565(255, 190, 40));
      break;
  }
}

static bool drawGameScreen() {
  switch (gmActive) {
    case GM_HOP: return drawHopScreen();
    case GM_FLY: return drawFlyScreen();
    case GM_STACK: return drawStackScreen();
    case GM_REACT: return drawReactScreen();
    case GM_FISH: return drawFishScreen();
    case GM_MENU: break;
    default: return false;
  }
  uint32_t now = millis();
  canvas->fillScreen(RGB565(8, 10, 20));
  const GameInfo &g = GAMES[gmSel];
  // card slides in from the right after a tap
  int slide = 0;
  if (gmSlideFrom >= 0 && now - gmSlideAt < 180) slide = (int)(60 * (1.0f - (now - gmSlideAt) / 180.0f));
  int x0 = 40 + slide, w = SCR_W - 80;
  canvas->fillRoundRect(x0, 8, w, 128, 12, RGB565(22, 26, 46));
  canvas->drawRoundRect(x0, 8, w, 128, 12, g.accent);
  canvas->drawRoundRect(x0 + 1, 9, w - 2, 126, 11, g.accent);
  gmIcon(gmSel, x0 + w / 2, 40, now);
  canvas->setTextSize(3);
  canvas->setTextColor(g.accent);
  canvas->setCursor(x0 + (w - (int)strlen(g.name) * 18) / 2, 70);
  canvas->print(g.name);
  canvas->setTextSize(1);
  canvas->setTextColor(RGB565(200, 205, 220));
  canvas->setCursor(x0 + (w - (int)strlen(g.line) * 6) / 2, 98);
  canvas->print(g.line);
  char buf[24];
  if (gmBest[gmSel]) snprintf(buf, sizeof(buf), "Best %u%s", gmBest[gmSel], g.unit);
  else snprintf(buf, sizeof(buf), "Best --");
  canvas->setTextColor(RGB565(255, 220, 60));
  canvas->setCursor(x0 + (w - (int)strlen(buf) * 6) / 2, 114);
  canvas->print(buf);
  // arrow hint on the right + page dots
  canvas->fillTriangle(SCR_W - 22, 64, SCR_W - 22, 80, SCR_W - 12, 72, RGB565(120, 125, 145));
  int dx = SCR_W / 2 - (GM_COUNT - 1) * 7;
  for (int i = 0; i < GM_COUNT; i++) canvas->fillCircle(dx + i * 14, 146, i == gmSel ? 4 : 2, i == gmSel ? g.accent : RGB565(90, 95, 115));
  gCenter("Tap = next game     Hold = play", 158, 1, RGB565(170, 175, 190));
  if (gmWasHeld && !gmHoldUsed && gmPressAt) {      // fills up while holding
    int fw = (int)(min(1.0f, (now - gmPressAt) / 600.0f) * (w - 24));
    canvas->fillRoundRect(x0 + 12, 128, fw, 4, 2, RGB565(40, 210, 110));
  }
  return true;
}
