#include "dot.h"

// Feel settings. Change these to taste.
#define FOLLOW    0.35f // 0..1, higher = snappier, lower = steadier
#define DEAD_ZONE 5.0f  // degrees of tilt ignored, so a resting remote stays still
#define MAX_TILT  45.0f // degrees where speed tops out
#define MAX_SPEED 9.0f  // pixels per frame at full tilt

static float clampf(float v, float lo, float hi)
{
	return v < lo ? lo : v > hi ? hi : v;
}

static void keep_inside(dot_t *d, area_t a)
{
	d->x = clampf(d->x, a.margin, a.w - a.margin);
	d->y = clampf(d->y, a.margin + a.extra_y, a.h - a.margin - a.extra_y);
}

void dot_center(dot_t *d, area_t a)
{
	d->x = a.w / 2.0f;
	d->y = a.h / 2.0f;
}

void dot_follow(dot_t *d, area_t a, float target_x, float target_y)
{
	d->x += (target_x - d->x) * FOLLOW;
	d->y += (target_y - d->y) * FOLLOW;
	keep_inside(d, a);
}

static float tilt_speed(float deg)
{
	float size = deg < 0 ? -deg : deg;
	if (size <= DEAD_ZONE)
		return 0;
	float speed = (clampf(size, 0, MAX_TILT) - DEAD_ZONE) / (MAX_TILT - DEAD_ZONE) * MAX_SPEED;
	return deg < 0 ? -speed : speed;
}

void dot_tilt(dot_t *d, area_t a, float right_deg, float down_deg)
{
	d->x += tilt_speed(right_deg);
	d->y += tilt_speed(down_deg);
	keep_inside(d, a);
}

void draw_fill(canvas_t c, int x0, int y0, int x1, int y1, uint32_t color)
{
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > c.w) x1 = c.w;
	if (y1 > c.h) y1 = c.h;
	// Work in whole words, so edges round outward to an even pixel.
	for (int y = y0; y < y1; y++)
		for (int i = x0 / 2; i < (x1 + 1) / 2; i++)
			c.px[y * (c.stride / 2) + i] = color;
}

void draw_dot(canvas_t c, float cx, float cy, float rx, float ry, uint32_t color)
{
	int y0 = (int)(cy - ry), y1 = (int)(cy + ry) + 1;
	for (int y = y0; y <= y1; y++) {
		float dy = (y - cy) / ry;
		if (dy * dy > 1)
			continue;
		// Widest span on this row that is still inside the ellipse.
		int half = (int)rx;
		while (half > 0 && (half / rx) * (half / rx) + dy * dy > 1)
			half--;
		draw_fill(c, (int)cx - half, y, (int)cx + half + 1, y + 1, color);
	}
}
