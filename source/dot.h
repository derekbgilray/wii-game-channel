// The dot: movement and drawing rules. No Wii headers here, so it runs on a PC too.
#ifndef DOT_H
#define DOT_H
#include <stdint.h>

typedef struct { float x, y; } dot_t;
// margin keeps things off the TV's cropped edge. extra_y keeps tall things further from
// the top and bottom.
typedef struct { int w, h, margin, extra_y; } area_t;

// The Wii framebuffer stores two pixels per word: Y1 Cb Y2 Cr.
typedef struct { uint32_t *px; int stride; int w, h; } canvas_t; // stride in pixels
#define COL_BACKGROUND 0x28A0286Cu // dark blue
#define COL_POINTER    0xD210D292u // yellow
#define COL_TILT       0x90369022u // green
#define COL_TEXT       0xC485C47Du // light gray
#define COL_DIM        0x918C917Au // gray
#define COL_SELECTED   0x50A05070u // lighter blue, behind the chosen row

void dot_center(dot_t *d, area_t a);
void dot_follow(dot_t *d, area_t a, float target_x, float target_y); // pointer mode
void dot_tilt(dot_t *d, area_t a, float right_deg, float down_deg);  // tilt mode

void draw_fill(canvas_t c, int x0, int y0, int x1, int y1, uint32_t color); // x1,y1 exclusive
void draw_dot(canvas_t c, float cx, float cy, float rx, float ry, uint32_t color);
#endif
