// Runs the clip's real drawing code on a computer and writes raw RGB frames.
// Use tools/preview.sh, which turns the frames into GIFs.
#include <stdio.h>
#include <stdlib.h>

#include "../src/scene.h"

int main(int argc, char **argv) {
  if (argc < 6) {
    fprintf(stderr, "usage: preview <pixel width> <pixel height> <screen> <frames> <out.rgb> [text]\n");
    return 2;
  }
  static Grid g;
  g.w = atoi(argv[1]) / CELL;
  g.h = atoi(argv[2]) / CELL;
  int screen = atoi(argv[3]), frames = atoi(argv[4]);
  const char *text = argc > 6 ? argv[6] : "HI <3";
  FILE *f = fopen(argv[5], "wb");
  if (!f || g.w > MAX_GW || g.h > MAX_GH) return 1;

  const Colors user = {0x1B1035, 0xFF7AB6, 0x7DE2D1};
  const Colors c = colorsFor((uint8_t)screen, user);
  for (int i = 0; i < frames; i++) {
    SceneInput in = {(uint32_t)i * 80, text, 16, 28, (i * 80 / 1000) % 60, false};
    renderScene(g, (uint8_t)screen, in);
    for (int k = 0; k < g.w * g.h; k++) {
      uint32_t rgb = inkColor(g.c[k], c);
      fputc(rgb >> 16 & 255, f);
      fputc(rgb >> 8 & 255, f);
      fputc(rgb & 255, f);
    }
  }
  fclose(f);
}
