#include "player.h"
#include "text.h"

#define GAP 2 // pixels between the character and the name

void player_choose(player_t *p, const mii_t *mii)
{
	p->mii = mii;
	if (mii)
		character_draw((sprite_t){ p->look, PLAYER_W, PLAYER_H_PX }, mii, p->rx / p->ry);
}

area_t player_area(const player_t *p, area_t screen)
{
	screen.extra_y = p->mii ? PLAYER_H_PX / 2 + GAP + TEXT_H_PX(1) - screen.margin / 2 : 0;
	return screen;
}

static void find_corners(area_t a, const player_t *p, dot_t d, int *x, int *y, int *name_x, int *name_y)
{
	int w = text_width(p->mii->name, 1);
	*x = ((int)d.x - PLAYER_W / 2) & ~1;
	*y = (int)d.y - PLAYER_H_PX / 2;
	*name_x = (int)d.x - w / 2;
	if (*name_x < a.margin) *name_x = a.margin;
	if (*name_x > a.w - a.margin - w) *name_x = a.w - a.margin - w;
	*name_x &= ~1;
	*name_y = *y + PLAYER_H_PX + GAP;
}

void player_draw(canvas_t c, area_t a, const player_t *p, dot_t d, uint32_t plain_color)
{
	if (!p->mii) {
		draw_dot(c, d.x, d.y, p->rx, p->ry, plain_color);
		return;
	}
	int x, y, name_x, name_y;
	find_corners(a, p, d, &x, &y, &name_x, &name_y);
	sprite_draw(c, (sprite_t){ (pixel_t *)p->look, PLAYER_W, PLAYER_H_PX }, x, y);
	draw_text(c, name_x, name_y, 1, p->mii->name, COL_TEXT);
}

void player_erase(canvas_t c, area_t a, const player_t *p, dot_t d)
{
	if (!p->mii) {
		draw_fill(c, d.x - p->rx - 2, d.y - p->ry - 2, d.x + p->rx + 3, d.y + p->ry + 3, COL_BACKGROUND);
		return;
	}
	int x, y, name_x, name_y;
	find_corners(a, p, d, &x, &y, &name_x, &name_y);
	draw_fill(c, x, y, x + PLAYER_W, y + PLAYER_H_PX, COL_BACKGROUND);
	draw_fill(c, name_x, name_y, name_x + text_width(p->mii->name, 1), name_y + TEXT_H_PX(1), COL_BACKGROUND);
}
