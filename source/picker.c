#include "picker.h"
#include <stdio.h>
#include <string.h>
#include "character.h"
#include "text.h"

#define ROWS         7  // rows on screen at once
#define ROW_H        40
#define REPEAT_DELAY 24 // frames a button is held before the list starts to run
#define REPEAT_EVERY 5  // frames between steps after that

void picker_init(picker_t *p, int miis)
{
	*p = (picker_t){ .count = 1 + (miis > 0 ? miis : 0) };
}

bool picker_move(picker_t *p, bool up, bool down)
{
	if (up == down) { // neither, or both
		p->held = 0;
		return false;
	}
	int held = p->held;
	p->held = up ? (held < 0 ? held - 1 : -1) : (held > 0 ? held + 1 : 1);
	int frames = up ? -p->held : p->held;
	bool fresh = frames == 1;
	if (!fresh && (frames < REPEAT_DELAY || (frames - REPEAT_DELAY) % REPEAT_EVERY))
		return false;

	int next = p->selected + (up ? -1 : 1);
	if (next < 0 || next >= p->count) {
		if (!fresh) // a held button stops at the end, a new press wraps around
			return false;
		next = up ? p->count - 1 : 0;
	}
	if (next == p->selected)
		return false;
	p->selected = next;
	if (p->top > next) p->top = next;
	if (p->top < next - ROWS + 1) p->top = next - ROWS + 1;
	return true;
}

const mii_t *picker_choice(const picker_t *p, const mii_t *miis)
{
	return p->selected > 0 ? &miis[p->selected - 1] : NULL;
}

void picker_draw(const picker_t *p, canvas_t c, area_t a, const mii_t *miis, int status,
                 float squeeze)
{
	int left = a.margin + 8, right = a.w - a.margin, y = a.margin + 8;
	int list_right = left + 44 + 10 * TEXT_W(2) + 4;
	draw_fill(c, 0, 0, c.w, c.h, COL_BACKGROUND);
	draw_text(c, left, y, 2, "Choose a Mii", COL_TEXT);
	y += 48;

	for (int i = p->top; i < p->count && i < p->top + ROWS; i++, y += ROW_H) {
		if (i == p->selected)
			draw_fill(c, left - 8, y, list_right, y + ROW_H - 2, COL_SELECTED);
		uint32_t color = i ? mii_color(miis[i - 1].color) : COL_POINTER;
		draw_fill(c, left, y + 5, left + 28, y + 33, COL_TEXT);
		draw_fill(c, left + 2, y + 7, left + 26, y + 31, color);
		draw_text(c, left + 44, y + 4, 2, i ? miis[i - 1].name : "No Mii", COL_TEXT);
	}

	const mii_t *mii = picker_choice(p, miis);
	if (mii) {
		// Drawing a character is slow, so keep it until the choice changes.
		static pixel_t look[SPRITE_MAX_W * SPRITE_MAX_H];
		static mii_t drawn;
		static float drawn_squeeze;
		sprite_t s = { look, SPRITE_MAX_W, SPRITE_MAX_H };
		if (memcmp(&drawn, mii, sizeof drawn) != 0 || drawn_squeeze != squeeze) {
			character_draw(s, mii, squeeze);
			drawn = *mii;
			drawn_squeeze = squeeze;
		}
		sprite_draw(c, s, (list_right + right) / 2 - s.w / 2, a.margin + 72);
	}

	char line[48];
	if (status < 0) {
		snprintf(line, sizeof line, "Could not read Miis (error %d).", status);
		draw_text(c, left, y + 16, 1, line, COL_TEXT);
		draw_text(c, left, y + 40, 1, "You can still play without one.", COL_TEXT);
	} else if (status == 0) {
		draw_text(c, left, y + 16, 1, "No Miis are saved on this Wii.", COL_TEXT);
	}
	snprintf(line, sizeof line, "%d/%d", p->selected + 1, p->count);
	draw_text(c, right - 8 - text_width(line, 1), a.margin + 8, 1, line, COL_TEXT);
	draw_text(c, left, a.h - a.margin - TEXT_H_PX(1), 1,
	          "Up/Down: move  A: choose  1: controller test", COL_TEXT);
}
