// How the player looks in the game: a plain dot, or a character made from a Mii, with
// its name. No Wii headers here.
#ifndef PLAYER_H
#define PLAYER_H
#include "character.h"
#include "dot.h"
#include "mii.h"

#define PLAYER_W 96 // size of the character's picture
#define PLAYER_H_PX 128

typedef struct {
	float rx, ry;     // dot size
	const mii_t *mii; // NULL for the plain dot
	pixel_t look[PLAYER_W * PLAYER_H_PX];
} player_t;

void player_choose(player_t *p, const mii_t *mii); // NULL for the plain dot
area_t player_area(const player_t *p, area_t screen); // where its middle may go
void player_draw(canvas_t c, area_t a, const player_t *p, dot_t d, uint32_t plain_color);
void player_erase(canvas_t c, area_t a, const player_t *p, dot_t d); // undoes player_draw
#endif
