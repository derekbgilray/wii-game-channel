// Draws an original cartoon character from a Mii's saved features. All of the art is
// shapes in character.c. No Wii headers here.
#ifndef CHARACTER_H
#define CHARACTER_H
#include "dot.h"
#include "mii.h"

// A picture with see-through parts, in the TV's color format.
typedef struct { uint8_t y, cb, cr, alpha; } pixel_t;
typedef struct { pixel_t *px; int w, h; } sprite_t;

#define SPRITE_MAX_W 176
#define SPRITE_MAX_H 256

// Draws the character as large as fits, with its feet at the bottom of the picture.
// squeeze is how much narrower to draw it: 1, or 0.75 when a widescreen TV stretches it.
// This is slow, so do it once and keep the result.
void character_draw(sprite_t s, const mii_t *mii, float squeeze);
// Puts the picture on screen with its top left corner at x, y. Cut off at the edges.
void sprite_draw(canvas_t c, sprite_t s, int x, int y);
#endif
