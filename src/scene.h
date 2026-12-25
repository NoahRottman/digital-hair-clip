// Pixel-art renderer. Plain C++ with no Arduino code, so tools/preview.cpp can
// run the same drawing code on a computer.
#pragma once
#include <stdint.h>

constexpr int CELL = 5;  // one "big pixel" is 5x5 real pixels
constexpr int MAX_GW = 64;
constexpr int MAX_GH = 48;
constexpr int MAX_TEXT = 64;

// The order here is the order the buttons step through.
enum Screen : uint8_t {
  SCR_HANGRY,
  SCR_FED,
  SCR_SLEEPY,
  SCR_HAPPY,
  SCR_FACE,
  SCR_HEART,
  SCR_SPARKLES,
  SCR_TEXT,
  SCR_CLOCK,
  SCR_DRAWING,  // cells come from the saved drawing
  SCR_PHOTO,    // drawn straight to the display, not through the grid
  SCR_COUNT
};
extern const char *const SCREEN_NAMES[SCR_COUNT];

// Cell values. 0-2 follow the current colours; the rest are fixed.
enum Ink : uint8_t { BG, FG, ACCENT, WHITE, BLACK, PINK, RED, ORANGE, YELLOW, GREEN, BLUE, PURPLE, INK_COUNT };

struct Colors {
  uint32_t bg, fg, accent;  // 0xRRGGBB
};

struct Grid {
  int w, h;
  uint8_t c[MAX_GW * MAX_GH];
};

struct SceneInput {
  uint32_t t;        // animation time in ms (already scaled by the speed setting)
  const char *text;  // message for SCR_TEXT
  int hour, minute, second;
  bool h24;
};

// Moods bring their own colours; every other screen uses the user's.
Colors colorsFor(uint8_t screen, const Colors &user);
uint32_t inkColor(uint8_t ink, const Colors &c);
void renderScene(Grid &g, uint8_t screen, const SceneInput &in);
