#include "scene.h"

#include <math.h>
#include <string.h>

#include "font5x7.h"

const char *const SCREEN_NAMES[SCR_COUNT] = {"Hangry",   "Fed",     "Sleepy", "Happy",   "Face", "Heart",
                                             "Sparkles", "Message", "Clock",  "Drawing", "Photo"};

Colors colorsFor(uint8_t screen, const Colors &user) {
  switch (screen) {
    case SCR_HANGRY: return {0xFF5A4F, 0x3A0610, 0xFFD166};
    case SCR_FED:    return {0xFFB3C7, 0x5A1533, 0xFF3D78};
    case SCR_SLEEPY: return {0x2B2A5A, 0xE7E3FF, 0x9AD0FF};
    case SCR_HAPPY:  return {0xFFD84D, 0x4A2C00, 0xFF7A59};
    default:         return user;
  }
}

uint32_t inkColor(uint8_t ink, const Colors &c) {
  switch (ink) {
    case BG:     return c.bg;
    case FG:     return c.fg;
    case ACCENT: return c.accent;
    case WHITE:  return 0xFFFFFF;
    case BLACK:  return 0x000000;
    case PINK:   return 0xFF8FB1;
    case RED:    return 0xF03A47;
    case ORANGE: return 0xFF9F1C;
    case YELLOW: return 0xFFE066;
    case GREEN:  return 0x4CC96B;
    case BLUE:   return 0x4D9DE0;
    case PURPLE: return 0xA66CFF;
    default:     return c.bg;
  }
}

// ---------- drawing helpers ----------

static void px(Grid &g, int x, int y, uint8_t ink) {
  if (x >= 0 && y >= 0 && x < g.w && y < g.h) g.c[y * g.w + x] = ink;
}

static void rect(Grid &g, int x, int y, int w, int h, uint8_t ink) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) px(g, x + i, y + j, ink);
}

// Draws rows of text art: '#' uses `ink`, 'o' uses `ink2`, anything else is skipped.
static void art(Grid &g, int x, int y, const char *const *rows, int n, uint8_t ink, uint8_t ink2 = WHITE,
                bool mirror = false) {
  for (int j = 0; j < n; j++) {
    int len = (int)strlen(rows[j]);
    for (int i = 0; i < len; i++) {
      char ch = rows[j][mirror ? len - 1 - i : i];
      if (ch == '#') px(g, x + i, y + j, ink);
      if (ch == 'o') px(g, x + i, y + j, ink2);
    }
  }
}
#define ART(g, x, y, rows, ...) art(g, x, y, rows, (int)(sizeof(rows) / sizeof(rows[0])), __VA_ARGS__)

static int textWidth(int chars, int scale) { return chars > 0 ? (chars * 6 - 1) * scale : 0; }

static void drawText(Grid &g, int x, int y, const char *s, int scale, uint8_t ink) {
  for (; *s; s++, x += 6 * scale) {
    if (x >= g.w) return;
    if (x + 5 * scale <= 0) continue;
    uint8_t ch = (uint8_t)*s;
    uint8_t glyphInk = ch == HEART_CHAR ? (uint8_t)ACCENT : ink;
    if (ch < 32 || ch > HEART_CHAR) ch = '?';
    const uint8_t *glyph = FONT5X7[ch - 32];
    for (int cx = 0; cx < 5; cx++)
      for (int cy = 0; cy < 7; cy++)
        if (glyph[cx] >> cy & 1) rect(g, x + cx * scale, y + cy * scale, scale, scale, glyphInk);
  }
}

static uint32_t hash(uint32_t n) {
  n ^= n >> 16;
  n *= 0x45d9f3bu;
  n ^= n >> 16;
  n *= 0x45d9f3bu;
  return n ^ (n >> 16);
}

// ---------- faces ----------

static const char *const EYE_OPEN[] = {" ## ", "#oo#", "#o##", "####", "####", " ## "};
static const char *const EYE_HAPPY[] = {"  ##  ", " #  # ", "#    #"};
static const char *const EYE_CLOSED[] = {"#    #", " #### "};
static const char *const BROW_ANGRY[] = {"##    ", " ###  ", "   ###"};  // left side
static const char *const MOUTH_SMILE[] = {"#      #", "#      #", " ##  ## ", "   ##   "};
static const char *const MOUTH_OPEN[] = {"##########", "#        #", "#   oo   #", " # oooo # ", "  ######  "};
static const char *const MOUTH_CAT[] = {"#   #   #", "#   #   #", " ### ### "};
static const char *const MOUTH_O[] = {" ## ", "#  #", "#  #", " ## "};
static const char *const GRIT_A[] = {" #   #   # ", "# # # # # #", "   #   #   "};
static const char *const GRIT_B[] = {"   #   #   ", "# # # # # #", " #   #   # "};
static const char *const LETTER_Z[] = {"####", "  # ", " #  ", "####"};
static const char *const SMALL_HEART[] = {"# #", "###", " # "};

static bool blinking(uint32_t t) {
  uint32_t p = t % 3400;
  return p < 130 || (p > 280 && p < 390);  // a quick double blink
}

static void openEyes(Grid &g, int cx, int y, int gap, uint32_t t) {
  if (blinking(t)) {
    rect(g, cx - gap - 2, y + 3, 4, 1, FG);
    rect(g, cx + gap - 2, y + 3, 4, 1, FG);
  } else {
    ART(g, cx - gap - 2, y, EYE_OPEN, FG);
    ART(g, cx + gap - 2, y, EYE_OPEN, FG);
  }
}

static void cheeks(Grid &g, int cx, int y, int gap, uint8_t ink) {
  rect(g, cx - gap - 2, y, 4, 2, ink);
  rect(g, cx + gap - 2, y, 4, 2, ink);
}

// Face on top, word underneath. Designed for 27 rows and centred on taller grids.
static void mood(Grid &g, uint8_t screen, uint32_t t) {
  const int cx = g.w / 2;
  const int top = (g.h - 27) / 2;
  const char *word = "";

  if (screen == SCR_HANGRY) {
    word = "HANGRY";
    int shake = (t / 90) % 12 < 4 ? (int)((t / 90) % 2) : 0;  // short bursts of trembling
    int x = cx + shake;
    ART(g, x - 12, top + 1, BROW_ANGRY, FG);
    ART(g, x + 6, top + 1, BROW_ANGRY, FG, WHITE, true);
    openEyes(g, x, top + 4, 8, t);
    if ((t / 180) % 2)
      ART(g, x - 5, top + 12, GRIT_A, FG);
    else
      ART(g, x - 5, top + 12, GRIT_B, FG);
    // steam puffs rising on both sides
    int rise = (t / 140) % 8;
    rect(g, cx - 19, top + 9 - rise, 2, 2, ACCENT);
    rect(g, cx + 17, top + 9 - (rise + 4) % 8, 2, 2, ACCENT);
  } else if (screen == SCR_FED) {
    word = "FED";
    int bob = (t / 420) % 2;
    ART(g, cx - 11, top + 4 + bob, EYE_HAPPY, FG);
    ART(g, cx + 5, top + 4 + bob, EYE_HAPPY, FG);
    cheeks(g, cx, top + 9 + bob, 12, ACCENT);
    ART(g, cx - 4, top + 10 + bob, MOUTH_CAT, FG);
    int up = (t / 160) % 14;
    ART(g, cx - 21, top + 14 - up, SMALL_HEART, ACCENT);
    ART(g, cx + 18, top + 14 - (up + 7) % 14, SMALL_HEART, ACCENT);
  } else if (screen == SCR_SLEEPY) {
    word = "SLEEPY";
    int breathe = (t / 900) % 2;
    ART(g, cx - 11, top + 7 + breathe, EYE_CLOSED, FG);
    ART(g, cx + 5, top + 7 + breathe, EYE_CLOSED, FG);
    if (breathe)
      ART(g, cx - 2, top + 12, MOUTH_O, FG);
    else
      rect(g, cx - 2, top + 13, 4, 1, FG);
    // Z's drift up and to the right, one after another
    for (int i = 0; i < 2; i++) {
      int s = (int)((t / 170 + i * 7) % 14);
      ART(g, cx + 13 + s / 3 + i, top + 11 - s, LETTER_Z, ACCENT);
    }
  } else {
    word = "HAPPY";
    int bob = (t / 300) % 2;
    openEyes(g, cx, top + 2 + bob, 8, t);
    cheeks(g, cx, top + 9 + bob, 13, ACCENT);
    ART(g, cx - 5, top + 10 + bob, MOUTH_OPEN, FG, ACCENT);
  }

  int len = (int)strlen(word);
  drawText(g, cx - textWidth(len, 1) / 2, top + 19, word, 1, FG);
}

static void face(Grid &g, uint32_t t) {
  static const int8_t LOOK[] = {0, 0, -3, -3, 0, 3, 3, 0};
  const int cx = g.w / 2 + LOOK[(t / 850) % 8];
  const int y = (g.h - 17) / 2;
  if (blinking(t)) {
    rect(g, cx - 14, y + 5, 7, 1, FG);
    rect(g, cx + 7, y + 5, 7, 1, FG);
  } else {
    for (int s = -1; s <= 1; s += 2) {
      int x = s < 0 ? cx - 14 : cx + 7;
      rect(g, x + 1, y, 5, 10, FG);
      rect(g, x, y + 1, 7, 8, FG);
      rect(g, x + 1, y + 2, 2, 3, WHITE);
      px(g, x + 4, y + 6, WHITE);
    }
  }
  cheeks(g, cx, y + 12, 15, ACCENT);
  ART(g, cx - 4, y + 12, MOUTH_SMILE, FG);
}

// ---------- other animations ----------

static void heart(Grid &g, uint32_t t) {
  // lub-dub: two quick swells, then a rest
  float p = (t % 1100) / 1100.0f;
  float swell = expf(-powf((p - 0.12f) / 0.06f, 2)) + 0.6f * expf(-powf((p - 0.34f) / 0.07f, 2));
  float r = g.h * 0.36f * (1.0f + 0.16f * swell);
  float cx = (g.w - 1) / 2.0f, cy = (g.h - 1) / 2.0f + g.h * 0.03f;
  for (int y = 0; y < g.h; y++) {
    for (int x = 0; x < g.w; x++) {
      float u = (x - cx) / r, v = (cy - y) / r;
      float a = u * u + v * v - 1;
      if (a * a * a - u * u * v * v * v <= 0) px(g, x, y, FG);
    }
  }
  int hx = (int)(cx - r * 0.62f), hy = (int)(cy - r * 0.62f);
  rect(g, hx, hy, 3, 2, WHITE);
  rect(g, hx - 1, hy + 2, 2, 2, WHITE);
}

static void sparkles(Grid &g, uint32_t t) {
  const int count = g.w * g.h / 110;
  for (int i = 0; i < count; i++) {
    uint32_t period = 1400 + hash(i) % 1200;
    uint32_t shifted = t + hash(i + 100) % period;
    uint32_t life = shifted / period;  // each life picks a new spot
    float phase = (shifted % period) / (float)period;
    uint32_t h = hash(i * 7919u + life * 104729u);
    int x = h % g.w, y = (h >> 10) % g.h;
    int size = (int)lroundf(sinf(phase * 3.14159f) * (1 + (h >> 20) % 4));
    uint8_t ink = (h >> 24) % 3 == 0 ? ACCENT : FG;
    if (size <= 0) {
      if (phase > 0.15f && phase < 0.85f) px(g, x, y, ink);
      continue;
    }
    for (int k = -size; k <= size; k++) {
      px(g, x + k, y, ink);
      px(g, x, y + k, ink);
    }
    if (size >= 3) rect(g, x - 1, y - 1, 3, 3, ink);
    px(g, x, y, WHITE);
  }
}

static void message(Grid &g, const char *raw, uint32_t t) {
  char s[MAX_TEXT + 1];
  int n = 0;
  for (const char *p = raw; *p && n < MAX_TEXT; p++) {
    if (p[0] == '<' && p[1] == '3') {
      s[n++] = HEART_CHAR;
      p++;
    } else {
      s[n++] = *p;
    }
  }
  s[n] = 0;

  // As large as fits; if it can't fit at a readable size, scroll it.
  for (int scale = 4; scale >= 1; scale--) {
    if (textWidth(n, scale) <= g.w - 2 && 7 * scale <= g.h - 2) {
      drawText(g, (g.w - textWidth(n, scale)) / 2, (g.h - 7 * scale) / 2, s, scale, FG);
      return;
    }
  }
  int scale = g.h >= 34 ? 3 : 2;
  int span = textWidth(n, scale) + g.w;
  int x = g.w - (int)((t / 45) % span);
  drawText(g, x, (g.h - 7 * scale) / 2, s, scale, FG);
}

static const uint8_t DIGITS3X5[10][5] = {{7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7},
                                         {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 1, 1, 1},
                                         {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}};

static void clockFace(Grid &g, const SceneInput &in) {
  int hour = in.h24 ? in.hour : (in.hour + 11) % 12 + 1;
  const int d[4] = {hour / 10, hour % 10, in.minute / 10, in.minute % 10};
  static const int COL[4] = {0, 4, 10, 14};
  const int s = g.w / 17;
  const bool oneDigit = d[0] == 0 && !in.h24;
  const int width = (oneDigit ? 13 : 17) * s;
  const int left = (g.w - width) / 2, y0 = (g.h - 5 * s - 4) / 2;
  const int x0 = oneDigit ? left - 4 * s : left;
  for (int i = oneDigit ? 1 : 0; i < 4; i++) {
    for (int r = 0; r < 5; r++)
      for (int c = 0; c < 3; c++)
        if (DIGITS3X5[d[i]][r] >> (2 - c) & 1) rect(g, x0 + (COL[i] + c) * s, y0 + r * s, s, s, FG);
  }
  if (in.second % 2 == 0) {
    rect(g, x0 + 8 * s, y0 + s, s, s, ACCENT);
    rect(g, x0 + 8 * s, y0 + 3 * s, s, s, ACCENT);
  }
  rect(g, left, y0 + 5 * s + 3, width * (in.second + 1) / 60, 1, ACCENT);
}

void renderScene(Grid &g, uint8_t screen, const SceneInput &in) {
  memset(g.c, BG, sizeof(g.c));
  switch (screen) {
    case SCR_HANGRY:
    case SCR_FED:
    case SCR_SLEEPY:
    case SCR_HAPPY:    mood(g, screen, in.t); break;
    case SCR_FACE:     face(g, in.t); break;
    case SCR_HEART:    heart(g, in.t); break;
    case SCR_SPARKLES: sparkles(g, in.t); break;
    case SCR_TEXT:     message(g, in.text, in.t); break;
    case SCR_CLOCK:    clockFace(g, in); break;
    default:           break;
  }
}
