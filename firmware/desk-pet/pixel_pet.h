// pixel_pet.h — original pixel-art characters for Claude mode (Mochi, Bitbot)
// Drawn at SCALE screen pixels per sprite pixel into the shared canvas.
#pragma once

enum Pose : uint8_t { P_IDLE, P_THINK, P_WORK, P_QUESTION, P_PERMISSION, P_DONE, P_FIRE, P_MAXED, P_SLEEP, P_COUNT };
static const char *POSE_NAMES[P_COUNT] = {"idle", "thinking", "working", "question", "permission", "done", "on fire", "maxed out", "sleeping"};

static const int PP_SCALE = 5;            // 30x26 sprite cell -> 150x130 px
static const int PP_CELL_W = 30, PP_CELL_H = 26;
static int ppX0 = (320 - PP_CELL_W * PP_SCALE) / 2, ppY0 = 2;

// ---------- sprites (20 x 16) ----------
static const char *MOCHI[16] = {
  ".........LL.........",
  "........LllL........",
  ".........OO.........",
  ".......OOOOOO.......",
  ".....OOBBBBBBOO.....",
  "....OBBHHBBBBBBO....",
  "...OBBHBBBBBBBBBO...",
  "...OBBBBBBBBBBBBO...",
  "..OBBBBBBBBBBBBBBO..",
  "..OBBBBBBBBBBBBBBO..",
  "..OBBBBBBBBBBBBBBO..",
  "..OBBBBBBBBBBBBBBO..",
  "..OSBBBBBBBBBBBBSO..",
  "...OSSBBBBBBBBSSO...",
  "....OOSSSSSSSSOO....",
  "......OO....OO......",
};
static const char *BITBOT[16] = {
  ".........a..........",
  ".........O..........",
  ".........O..........",
  "...OOOOOOOOOOOOOO...",
  "..OBBBBBBBBBBBBBBO..",
  "..OBDDDDDDDDDDDDBO..",
  "..OBDDDDDDDDDDDDBO..",
  "..OBDDDDDDDDDDDDBO..",
  "..OBDDDDDDDDDDDDBO..",
  "..OBDDDDDDDDDDDDBO..",
  "..OBBBBBBBBBBBBBBO..",
  "..OBBAABBBBBBAABBO..",
  "..OSBBBBBBBBBBBBSO..",
  "...OOOOOOOOOOOOOO...",
  ".....OSO....OSO.....",
  ".....OOO....OOO.....",
};

static uint16_t ppPal(uint8_t who, char k) {
  if (who == 0) switch (k) {               // Mochi
    case 'O': return RGB565(40, 22, 18);   case 'B': return RGB565(242, 140, 90);
    case 'H': return RGB565(255, 196, 150); case 'S': return RGB565(210, 105, 65);
    case 'L': return RGB565(80, 170, 80);  case 'l': return RGB565(130, 210, 110);
  } else switch (k) {                      // Bitbot
    case 'O': return RGB565(30, 32, 40);   case 'B': return RGB565(236, 228, 214);
    case 'H': return RGB565(255, 255, 250); case 'S': return RGB565(190, 182, 168);
    case 'D': return RGB565(24, 28, 44);   case 'A': return RGB565(60, 100, 230);
    case 'a': return RGB565(255, 110, 60);
  }
  return 0;
}

static void ppPx(int x, int y, uint16_t c) {
  if (x < 0 || y < 0 || x >= PP_CELL_W || y >= PP_CELL_H) return;
  canvas->fillRect(ppX0 + x * PP_SCALE, ppY0 + y * PP_SCALE, PP_SCALE, PP_SCALE, c);
}
static void ppRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) ppPx(x + i, y + j, c); }

static const char *GLYPH_Q[6] = {".OOO.", "O...O", "...O.", "..O..", ".....", "..O.."};
static const char *GLYPH_X[6] = {"..O..", "..O..", "..O..", "..O..", ".....", "..O.."};
static const char *GLYPH_Z[4] = {"OOOO", "..O.", ".O..", "OOOO"};
static void ppGlyph(const char **g, int rows, int x, int y, uint16_t c) {
  for (int j = 0; j < rows; j++) for (int i = 0; g[j][i]; i++) if (g[j][i] == 'O') ppPx(x + i, y + j, c);
}

enum PPEyes { E_OPEN, E_BLINK, E_HAPPY, E_SQUINT, E_WIDE, E_CROSS };
static void ppEyes(PPEyes e, int ox, int oy, uint16_t c, bool cheeks) {
  int L = ox + 6, R = ox + 12, y = oy + 8;
  uint16_t white = RGB565(255, 255, 255);
  switch (e) {
    case E_OPEN:   ppRect(L, y, 2, 2, c); ppRect(R, y, 2, 2, c); break;
    case E_WIDE:   ppRect(L, y - 1, 2, 3, c); ppRect(R, y - 1, 2, 3, c); ppPx(L, y - 1, white); ppPx(R, y - 1, white); break;
    case E_BLINK:  ppRect(L, y + 1, 2, 1, c); ppRect(R, y + 1, 2, 1, c); break;
    case E_SQUINT: ppRect(L, y + 1, 3, 1, c); ppRect(R - 1, y + 1, 3, 1, c); break;
    case E_HAPPY:  ppPx(L, y + 1, c); ppPx(L + 1, y, c); ppPx(L + 2, y + 1, c); ppPx(R - 1, y + 1, c); ppPx(R, y, c); ppPx(R + 1, y + 1, c); break;
    case E_CROSS:  ppPx(L, y - 1, c); ppPx(L + 1, y, c); ppPx(L, y + 1, c); ppPx(R + 1, y - 1, c); ppPx(R, y, c); ppPx(R + 1, y + 1, c); break;
  }
  if (cheeks) { uint16_t ck = RGB565(255, 120, 140); ppRect(ox + 4, oy + 10, 2, 1, ck); ppRect(ox + 14, oy + 10, 2, 1, ck); }
}

static void ppDesk(int ox, int oy, uint32_t t) {
  ppRect(ox + 1, oy + 15, 18, 2, RGB565(120, 78, 45));
  ppRect(ox + 2, oy + 17, 2, 5, RGB565(95, 60, 35)); ppRect(ox + 16, oy + 17, 2, 5, RGB565(95, 60, 35));
  ppRect(ox + 6, oy + 10, 9, 5, RGB565(70, 74, 86));
  ppRect(ox + 7, oy + 11, 7, 3, ((t / 250) % 2) ? RGB565(120, 200, 255) : RGB565(150, 220, 255));   // screen flicker
  for (int i = 0; i < 3; i++) if ((t / 120 + i) % 3 == 0) ppPx(ox + 8 + i * 2, oy + 12, RGB565(255, 255, 255)); // "typing" text
  ppRect(ox + 5, oy + 14, 11, 1, RGB565(150, 154, 166));
}

static void ppFlame(int ox, int oy, uint32_t t) {          // flickering flame hugging the head and sides
  static const uint8_t base[20] = {0, 1, 3, 4, 5, 6, 5, 7, 8, 9, 9, 8, 7, 5, 6, 5, 4, 3, 1, 0};
  uint16_t red = RGB565(230, 60, 20), org = RGB565(255, 140, 20), yel = RGB565(255, 225, 70);
  int f = t / 110;
  for (int x = 1; x < 19; x++) {
    int h = base[x] + ((x * 7 + f) % 3) - 1;
    if (h <= 0) continue;
    int top = oy + 4 - h;
    ppRect(ox + x, top, 1, h + 2, red);
    if (h > 2) ppRect(ox + x, top + 1, 1, h, org);
    if (h > 4) ppRect(ox + x, top + 3, 1, h - 3, yel);
  }
  for (int y = 6; y < 13; y++) {                           // side flames
    int w = 1 + ((y + f) % 2);
    ppRect(ox + 2 - w, oy + y, w, 1, (y + f) % 3 ? org : red);
    ppRect(ox + 18, oy + y, w, 1, (y + f + 1) % 3 ? org : red);
  }
}
static void ppSweat(int x, int y) { uint16_t b = RGB565(90, 170, 255); ppPx(x + 1, y, b); ppRect(x, y + 1, 3, 2, b); ppPx(x + 1, y + 3, b); }
static void ppSparkle(int x, int y, uint16_t c) { ppPx(x, y - 1, c); ppPx(x - 1, y, c); ppPx(x, y, c); ppPx(x + 1, y, c); ppPx(x, y + 1, c); }

// draws one animated frame of `pose` for character `who` (0 Mochi, 1 Bitbot)
static void drawPixelPet(uint8_t who, uint8_t pose, uint32_t t) {
  const char **body = who == 0 ? MOCHI : BITBOT;
  uint16_t eyeC = who == 0 ? RGB565(40, 22, 18) : RGB565(120, 220, 255);
  bool cheeks = who == 0;
  int ox = 5, oy = 7;
  bool breathe = (t / 700) % 2;
  bool blink = (t % 3200) < 150;
  switch (pose) {
    case P_IDLE: case P_THINK: case P_SLEEP: case P_MAXED: oy += breathe ? 1 : 0; break;
    case P_WORK: oy -= 1; oy += (t / 160) % 2; break;                              // typing bob
    case P_DONE: { int ph = (t / 90) % 10; static const int8_t j[10] = {0, -2, -4, -5, -5, -4, -2, 0, 0, 0}; oy += j[ph]; break; }
    default: break;
  }
  if (pose == P_FIRE) ppFlame(ox, oy, t);
  uint16_t bodyC = ppPal(who, 'B');
  // arm (raised / waving) drawn behind the body edge
  if (pose == P_QUESTION) { int up = (t / 400) % 2; ppRect(ox + 18, oy + 8 - up, 2, 3, bodyC); ppPx(ox + 20, oy + 8 - up, ppPal(who, 'O')); }
  if (pose == P_PERMISSION) { int w = (t / 180) % 2; ppRect(ox + 18 + w, oy + 5, 2, 3, bodyC); ppRect(ox + 18, oy + 8, 2, 2, bodyC); }
  for (int j = 0; j < 16; j++) for (int i = 0; body[j][i]; i++) { char k = body[j][i]; if (k != '.') ppPx(ox + i, oy + j, ppPal(who, k)); }
  switch (pose) {
    case P_IDLE:  ppEyes(blink ? E_BLINK : E_OPEN, ox, oy, eyeC, cheeks); break;
    case P_THINK: { ppEyes(blink ? E_BLINK : E_OPEN, ox, oy, eyeC, cheeks); int b = (t / 400) % 2;
                    ppGlyph(GLYPH_Q, 6, ox + 19, oy - 6 - b, RGB565(255, 230, 120)); break; }
    case P_WORK:  ppEyes(E_SQUINT, ox, oy, eyeC, cheeks); ppDesk(ox, oy + ((t / 160) % 2 ? -1 : 0) * 0, t); break;
    case P_QUESTION: ppEyes(E_WIDE, ox, oy, eyeC, cheeks); ppGlyph(GLYPH_Q, 6, ox + 20, oy - 7, RGB565(255, 200, 60)); break;
    case P_PERMISSION: ppEyes(E_WIDE, ox, oy, eyeC, cheeks);
                       if ((t / 300) % 2) ppGlyph(GLYPH_X, 6, ox + 21, oy - 7, RGB565(255, 70, 60)); break;
    case P_DONE:  ppEyes(E_HAPPY, ox, oy, eyeC, cheeks); { uint16_t y = RGB565(255, 230, 90); int s = (t / 200) % 2;
                    ppSparkle(ox - 1, oy + 3 + s, y); ppSparkle(ox + 21, oy + 5 - s, y); ppSparkle(ox + 19, oy - 2 + s, y); } break;
    case P_FIRE:  ppEyes(E_CROSS, ox, oy, eyeC, cheeks); break;
    case P_MAXED: { ppEyes(E_BLINK, ox, oy, eyeC, false); int d = (t / 150) % 8; ppSweat(ox + 17, oy + 1 + d / 2); ppSweat(ox, oy + 4 + (d + 4) % 8 / 2); break; }
    case P_SLEEP: { ppEyes(E_BLINK, ox, oy, eyeC, cheeks); int z = (t / 500) % 3;
                    ppGlyph(GLYPH_Z, 4, ox + 18, oy + 1 - z, RGB565(230, 230, 240)); ppGlyph(GLYPH_Z, 4, ox + 21, oy - 4 - z, RGB565(170, 170, 190)); break; }
  }
}
