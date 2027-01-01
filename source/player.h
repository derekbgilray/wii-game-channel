// How the dot looks in the game: a plain dot, or a Mii's color and name.
// No Wii headers here.
#ifndef PLAYER_H
#define PLAYER_H
#include "dot.h"
#include "mii.h"

typedef struct {
	float rx, ry;     // dot size
	const mii_t *mii; // NULL for the plain dot
} player_t;

void player_draw(canvas_t c, area_t a, player_t p, dot_t d, uint32_t plain_color);
void player_erase(canvas_t c, area_t a, player_t p, dot_t d); // undoes player_draw
#endif
