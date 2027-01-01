#include "player.h"
#include "text.h"

#define OUTLINE 3 // pixels of light edge, so dark colors show on the background
#define GAP     4 // pixels between the dot and the name

// The name sits under the dot, or above it near the bottom of the screen.
static void name_pos(area_t a, player_t p, dot_t d, int *x, int *y)
{
	int w = text_width(p.mii->name, 1), h = TEXT_H_PX(1);
	*x = (int)d.x - w / 2;
	if (*x < a.margin) *x = a.margin;
	if (*x > a.w - a.margin - w) *x = a.w - a.margin - w;
	*x &= ~1;
	*y = (int)(d.y + p.ry) + OUTLINE + GAP;
	if (*y + h > a.h - a.margin)
		*y = (int)(d.y - p.ry) - OUTLINE - GAP - h;
}

void player_draw(canvas_t c, area_t a, player_t p, dot_t d, uint32_t plain_color)
{
	if (!p.mii) {
		draw_dot(c, d.x, d.y, p.rx, p.ry, plain_color);
		return;
	}
	int x, y;
	name_pos(a, p, d, &x, &y);
	draw_dot(c, d.x, d.y, p.rx + OUTLINE, p.ry + OUTLINE, COL_TEXT);
	draw_dot(c, d.x, d.y, p.rx, p.ry, mii_color(p.mii->color));
	draw_text(c, x, y, 1, p.mii->name, COL_TEXT);
}

void player_erase(canvas_t c, area_t a, player_t p, dot_t d)
{
	float ex = p.rx + OUTLINE + 2, ey = p.ry + OUTLINE + 2;
	draw_fill(c, d.x - ex, d.y - ey, d.x + ex + 1, d.y + ey + 1, COL_BACKGROUND);
	if (p.mii) {
		int x, y;
		name_pos(a, p, d, &x, &y);
		draw_fill(c, x, y, x + text_width(p.mii->name, 1), y + TEXT_H_PX(1), COL_BACKGROUND);
	}
}
