// A small original pixel font. No Wii headers here.
#ifndef TEXT_H
#define TEXT_H
#include "dot.h"

// One letter cell in screen pixels, spacing included. Scale 1 is small, 2 is large.
#define TEXT_W(scale) (12 * (scale))
#define TEXT_H_PX(scale) (16 * (scale))

int text_width(const char *s, int scale);
// x rounds down to an even pixel. Anything outside the canvas is cut off.
void draw_text(canvas_t c, int x, int y, int scale, const char *s, uint32_t color);
#endif
