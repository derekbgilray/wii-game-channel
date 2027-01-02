#include "character.h"
#include <math.h>
#include <stdbool.h>
#include <string.h>

// Sizes are in units: an average character is about 100 units tall. y grows downward
// and 0 is the ground. Parts are drawn back to front.
#define TALLEST 118.0f // units that must fit in the picture, tall hair included
#define WIDEST  80.0f
#define OUTLINE 2      // pixels of light edge around the whole character

typedef struct { uint8_t y, cb, cr; } color_t;
typedef struct {
	sprite_t s;
	float scale, squeeze;
	float above, below; // only draw between these heights
} pen_t;

// ---- colors

static color_t rgb(int r, int g, int b)
{
	return (color_t){
		(uint8_t)(16.5f + 0.257f * r + 0.504f * g + 0.098f * b),
		(uint8_t)(128.5f - 0.148f * r - 0.291f * g + 0.439f * b),
		(uint8_t)(128.5f + 0.439f * r - 0.368f * g - 0.071f * b),
	};
}

static color_t from_word(uint32_t w) { return (color_t){ w >> 24, w >> 16 & 255, w & 255 }; }

static color_t mix(color_t a, color_t b, float t)
{
	return (color_t){ a.y + (b.y - a.y) * t, a.cb + (b.cb - a.cb) * t, a.cr + (b.cr - a.cr) * t };
}

static color_t pick(const uint8_t table[][3], int i) { return rgb(table[i][0], table[i][1], table[i][2]); }

static const uint8_t skin_colors[6][3] = {
	{ 255, 218, 185 }, { 250, 200, 140 }, { 222, 150, 96 }, { 255, 196, 172 }, { 165, 100, 60 }, { 98, 60, 40 },
};
static const uint8_t hair_colors[8][3] = {
	{ 38, 34, 36 }, { 72, 44, 28 }, { 110, 48, 30 }, { 140, 84, 48 },
	{ 140, 142, 150 }, { 112, 94, 50 }, { 158, 112, 58 }, { 232, 196, 104 },
};
static const uint8_t eye_colors[6][3] = {
	{ 30, 28, 32 }, { 110, 116, 124 }, { 100, 60, 34 }, { 112, 112, 52 }, { 62, 100, 180 }, { 56, 128, 84 },
};
static const uint8_t mouth_colors[3][3] = { { 206, 98, 64 }, { 202, 46, 48 }, { 226, 108, 124 } };
static const uint8_t glasses_colors[6][3] = {
	{ 32, 32, 36 }, { 104, 68, 36 }, { 190, 40, 40 }, { 50, 76, 160 }, { 224, 168, 48 }, { 205, 205, 210 },
};

// ---- shapes

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

static void paint(pen_t *p, int px, int py, float uy, float distance, color_t c, float strength)
{
	// distance is from the edge in units, negative inside. Half-covered pixels blend.
	float a = clampf(0.5f - distance * p->scale, 0, 1) * strength;
	a *= clampf((uy - p->above) * p->scale + 0.5f, 0, 1) * clampf((p->below - uy) * p->scale + 0.5f, 0, 1);
	if (a <= 0)
		return;
	pixel_t *d = &p->s.px[py * p->s.w + px];
	float under = d->alpha / 255.0f * (1 - a), total = a + under;
	d->y = (uint8_t)((c.y * a + d->y * under) / total + 0.5f);
	d->cb = (uint8_t)((c.cb * a + d->cb * under) / total + 0.5f);
	d->cr = (uint8_t)((c.cr * a + d->cr * under) / total + 0.5f);
	d->alpha = (uint8_t)(total * 255 + 0.5f);
}

typedef struct { int x0, y0, x1, y1; } box_t;

static box_t to_pixels(const pen_t *p, float x0, float y0, float x1, float y1)
{
	float sx = p->scale * p->squeeze, mid = p->s.w / 2.0f, ground = p->s.h - OUTLINE - 1;
	return (box_t){
		(int)clampf(mid + x0 * sx - 1, 0, p->s.w), (int)clampf(ground + y0 * p->scale - 1, 0, p->s.h),
		(int)clampf(mid + x1 * sx + 2, 0, p->s.w), (int)clampf(ground + y1 * p->scale + 2, 0, p->s.h),
	};
}

static float unit_x(const pen_t *p, int px) { return (px + 0.5f - p->s.w / 2.0f) / (p->scale * p->squeeze); }
static float unit_y(const pen_t *p, int py) { return (py + 0.5f - (p->s.h - OUTLINE - 1)) / p->scale; }

// An oval, turned clockwise by deg.
static void oval(pen_t *p, float cx, float cy, float rx, float ry, float deg, color_t c, float strength)
{
	float s = sinf(deg / 57.29578f), co = cosf(deg / 57.29578f), big = rx > ry ? rx : ry;
	box_t b = to_pixels(p, cx - big, cy - big, cx + big, cy + big);
	for (int py = b.y0; py < b.y1; py++)
		for (int px = b.x0; px < b.x1; px++) {
			float uy = unit_y(p, py), dx = unit_x(p, px) - cx, dy = uy - cy;
			float x = (dx * co + dy * s) / rx, y = (dy * co - dx * s) / ry;
			float k = sqrtf(x * x + y * y), g = sqrtf(x * x / (rx * rx) + y * y / (ry * ry));
			paint(p, px, py, uy, g > 0 ? k * (k - 1) / g : -big, c, strength);
		}
}

// A line with round ends that can be thicker at one end, for limbs, spikes and strands.
static void limb(pen_t *p, float x0, float y0, float r0, float x1, float y1, float r1, color_t c)
{
	float big = r0 > r1 ? r0 : r1, lx = x1 - x0, ly = y1 - y0, len2 = lx * lx + ly * ly;
	box_t b = to_pixels(p, fminf(x0, x1) - big, fminf(y0, y1) - big, fmaxf(x0, x1) + big, fmaxf(y0, y1) + big);
	for (int py = b.y0; py < b.y1; py++)
		for (int px = b.x0; px < b.x1; px++) {
			float uy = unit_y(p, py), dx = unit_x(p, px) - x0, dy = uy - y0;
			float t = len2 > 0 ? clampf((dx * lx + dy * ly) / len2, 0, 1) : 0;
			paint(p, px, py, uy, hypotf(dx - lx * t, dy - ly * t) - (r0 + (r1 - r0) * t), c, 1);
		}
}

// A curved line from left to right. bend moves its middle down, or up if negative.
static void curve(pen_t *p, float cx, float cy, float half, float bend, float deg, float r, color_t c)
{
	float s = sinf(deg / 57.29578f), co = cosf(deg / 57.29578f), lx = 0, ly = 0;
	for (int i = 0; i <= 8; i++) {
		float t = i / 4.0f - 1, x = t * half, y = bend * (0.5f - t * t);
		float wx = cx + x * co - y * s, wy = cy + x * s + y * co;
		if (i)
			limb(p, lx, ly, r, wx, wy, r, c);
		lx = wx;
		ly = wy;
	}
}

// ---- what each numbered choice looks like here. There are fewer styles than the
// console has, so similar ones share a drawing.

typedef enum {
	HAIR_NONE, HAIR_RING, HAIR_BUZZ, HAIR_SHORT, HAIR_MEDIUM, HAIR_PARTED, HAIR_SPIKY, HAIR_AFRO,
	HAIR_LOCKS, HAIR_LONG, HAIR_PONYTAIL, HAIR_PIGTAILS, HAIR_CAP, HAIR_BEANIE,
} hair_t;

static hair_t hair_style(int type)
{
	switch (type) {
	case 0x1E: return HAIR_NONE;
	case 0x29: return HAIR_RING;
	case 0x24: return HAIR_BUZZ;
	case 0x17: case 0x2D: case 0x2F: case 0x3B: case 0x41: case 0x43: return HAIR_SHORT;
	case 0x20: case 0x21: case 0x25: case 0x28: case 0x33: case 0x3A: case 0x3C: return HAIR_MEDIUM;
	case 0x1F: case 0x26: case 0x2B: case 0x31: case 0x38: case 0x3E: case 0x40: case 0x44: return HAIR_SPIKY;
	case 0x27: case 0x2C: case 0x30: case 0x32: case 0x34: case 0x37: case 0x42: case 0x46: return HAIR_PARTED;
	case 0x36: return HAIR_AFRO;
	case 0x2A: return HAIR_LOCKS;
	case 0x09: return HAIR_PONYTAIL;
	case 0x13: case 0x1C: case 0x2E: return HAIR_PIGTAILS;
	case 0x39: return HAIR_CAP;
	case 0x22: return HAIR_BEANIE;
	default:   return HAIR_LONG;
	}
}

typedef enum { EYE_OPEN, EYE_DOT, EYE_TALL, EYE_LINE, EYE_HAPPY } eye_t;

static eye_t eye_style(int type)
{
	switch (type) {
	case 0x01: case 0x05: case 0x0A: case 0x0B: case 0x12: case 0x15: case 0x1C: case 0x22: case 0x29:
	case 0x2E: return EYE_DOT;
	case 0x09: case 0x0C: case 0x0D: case 0x20: return EYE_TALL;
	case 0x0E: case 0x10: case 0x1A: return EYE_LINE;
	case 0x2F: return EYE_HAPPY;
	default:   return EYE_OPEN;
	}
}

static int has_lashes(int type)
{
	static const uint8_t list[] = { 0x00, 0x01, 0x04, 0x0A, 0x0E, 0x17, 0x18, 0x19, 0x1C, 0x1D, 0x1E, 0x23,
	                                0x28, 0x2A, 0x2D, 0x2E };
	return memchr(list, type, sizeof list) != NULL;
}

typedef enum { MOUTH_LINE, MOUTH_SMILE, MOUTH_FROWN, MOUTH_WAVE, MOUTH_TEETH, MOUTH_LIPS, MOUTH_ROUND } mouth_t;

static mouth_t mouth_style(int type)
{
	switch (type) {
	case 0x13: case 0x15: case 0x0F: case 0x12: case 0x17: return MOUTH_SMILE;
	case 0x09: return MOUTH_FROWN;
	case 0x08: case 0x0A: case 0x0C: return MOUTH_WAVE;
	case 0x06: case 0x0E: case 0x11: case 0x16: return MOUTH_TEETH;
	case 0x00: case 0x01: case 0x04: case 0x05: case 0x07: case 0x0B: case 0x0D: return MOUTH_LIPS;
	case 0x02: return MOUTH_ROUND;
	default:   return MOUTH_LINE;
	}
}

// ---- the head. cy is its center; w and h are half its width and height.

typedef struct { float cy, w, h; } head_t;

static void hair_behind(pen_t *p, head_t d, hair_t style, color_t c, float side)
{
	float top = d.cy - d.h;
	switch (style) {
	case HAIR_AFRO:
		oval(p, 0, d.cy - 5, d.w + 9, d.h + 6, 0, c, 1);
		break;
	case HAIR_LONG:
		oval(p, 0, d.cy - 1, d.w + 3.5f, d.h + 2, 0, c, 1);
		limb(p, -d.w + 2, d.cy, 5.5f, -d.w + 1, d.cy + d.h + 7, 4.5f, c);
		limb(p, d.w - 2, d.cy, 5.5f, d.w - 1, d.cy + d.h + 7, 4.5f, c);
		limb(p, 0, d.cy, 12, 0, d.cy + d.h + 3, 10, c);
		break;
	case HAIR_LOCKS:
		for (int i = -4; i <= 4; i++)
			limb(p, i * 3.6f, top + 6, 3, i * 5.2f, d.cy + d.h - 3 - (i < 0 ? -i : i), 2.4f, c);
		break;
	case HAIR_PONYTAIL:
		limb(p, side * 8, top + 4, 5, side * (d.w + 6), d.cy - 2, 5, c);
		limb(p, side * (d.w + 6), d.cy - 2, 5, side * (d.w + 5), d.cy + d.h, 2, c);
		break;
	case HAIR_PIGTAILS:
		for (int i = -1; i <= 1; i += 2) {
			limb(p, i * (d.w - 1), d.cy - 2, 3, i * (d.w + 5), d.cy + 3, 5, c);
			limb(p, i * (d.w + 5), d.cy + 3, 5, i * (d.w + 5), d.cy + d.h + 3, 2, c);
		}
		break;
	default:
		break;
	}
}

// Hair over the top of the head, down to a line that is drop below its top.
static void scalp(pen_t *p, head_t d, float grow, float drop, color_t c)
{
	p->below = d.cy - d.h + drop;
	oval(p, 0, d.cy, d.w + grow, d.h + grow, 0, c, 1);
	p->below = 1000;
}

static void sideburns(pen_t *p, head_t d, float length, color_t c)
{
	for (int i = -1; i <= 1; i += 2)
		limb(p, i * (d.w - 0.5f), d.cy - 8, 2.6f, i * (d.w - 0.5f), d.cy - 8 + length, 1.6f, c);
}

static void hair_front(pen_t *p, head_t d, hair_t style, color_t c, color_t shirt, float side)
{
	float top = d.cy - d.h;
	switch (style) {
	case HAIR_NONE:
		break;
	case HAIR_RING:
		for (int i = -1; i <= 1; i += 2)
			oval(p, i * (d.w - 0.5f), d.cy - 3, 3, 7, 0, c, 1);
		break;
	case HAIR_BUZZ:
		scalp(p, d, 0.6f, 9, c);
		sideburns(p, d, 4, c);
		break;
	case HAIR_SHORT:
	case HAIR_LOCKS:
		scalp(p, d, 2, 10, c);
		sideburns(p, d, 6, c);
		break;
	case HAIR_MEDIUM:
	case HAIR_PIGTAILS:
		scalp(p, d, 2.5f, 9, c);
		for (int i = -2; i <= 2; i++) // a fringe
			limb(p, i * 6.0f, top + 6, 4, i * 6.4f + side * 2, top + 12 - (i == 0 ? 1 : 0), 1.5f, c);
		sideburns(p, d, 10, c);
		break;
	case HAIR_PARTED:
	case HAIR_PONYTAIL:
	case HAIR_LONG:
		scalp(p, d, 2.5f, 8, c);
		limb(p, side * 6, top + 4, 5, -side * (d.w - 3), top + 14, 5, c);
		limb(p, side * 7, top + 4, 5, side * (d.w - 2), top + 12, 4, c);
		sideburns(p, d, style == HAIR_LONG ? 14 : 8, c);
		break;
	case HAIR_SPIKY:
		scalp(p, d, 1.5f, 9, c);
		for (int i = -3; i <= 3; i++) {
			limb(p, i * 5.0f, top + 5 + i * i * 0.8f, 4.5f, i * 7.0f + side * 2, top - 6 + i * i * 1.3f, 0.6f, c);
			if (i > -3 && i < 3)
				limb(p, i * 5.5f, top + 7, 3.5f, i * 6.0f + side * 2, top + 14, 0.5f, c);
		}
		sideburns(p, d, 6, c);
		break;
	case HAIR_AFRO:
		scalp(p, d, 2, 11, c);
		sideburns(p, d, 6, c);
		break;
	case HAIR_CAP:
		sideburns(p, d, 6, c);
		scalp(p, d, 2.5f, 11, shirt);
		limb(p, -d.w + 2, top + 11, 2, d.w - 2, top + 11, 2, mix(shirt, rgb(0, 0, 0), 0.25f));
		oval(p, 0, top + 13, d.w - 2, 3, 0, mix(shirt, rgb(0, 0, 0), 0.25f), 1);
		break;
	case HAIR_BEANIE:
		sideburns(p, d, 6, c);
		scalp(p, d, 3.5f, 10, shirt);
		limb(p, -d.w, top + 10, 2.8f, d.w, top + 10, 2.8f, mix(shirt, rgb(255, 255, 255), 0.35f));
		oval(p, 0, top - 4, 3.5f, 3.5f, 0, mix(shirt, rgb(255, 255, 255), 0.35f), 1);
		break;
	}
}

static void draw_eyes(pen_t *p, head_t d, const mii_face_t *f)
{
	color_t dark = rgb(34, 30, 34), iris = pick(eye_colors, f->eye_color);
	float y = d.cy + 1 + (f->eye_y - 12) * 1.25f, x = 6.2f + (f->eye_x - 2) * 0.95f;
	float r = 2.6f * (0.64f + f->eye_size * 0.09f);
	for (int i = -1; i <= 1; i += 2) {
		float ex = i * x;
		switch (eye_style(f->eye)) {
		case EYE_OPEN:
			oval(p, ex, y, r * 1.45f, r * 1.3f, 0, rgb(250, 250, 250), 1);
			oval(p, ex - i * r * 0.2f, y + r * 0.1f, r * 0.85f, r * 1.1f, 0, iris, 1);
			oval(p, ex - i * r * 0.2f, y + r * 0.1f, r * 0.4f, r * 0.55f, 0, dark, 1);
			curve(p, ex, y - r * 0.75f, r * 1.5f, -r * 0.8f, 0, 0.55f, dark);
			break;
		case EYE_DOT:
			oval(p, ex, y, r * 0.8f, r * 0.8f, 0, f->eye_color ? iris : dark, 1);
			break;
		case EYE_TALL:
			oval(p, ex, y, r * 0.8f, r * 1.4f, 0, f->eye_color ? iris : dark, 1);
			oval(p, ex - r * 0.2f, y - r * 0.5f, r * 0.25f, r * 0.35f, 0, rgb(250, 250, 250), 1);
			break;
		case EYE_LINE:
			curve(p, ex, y, r * 1.4f, r * 0.5f, 0, 0.7f, dark);
			break;
		case EYE_HAPPY:
			curve(p, ex, y, r * 1.4f, -r * 1.5f, 0, 0.7f, dark);
			break;
		}
		if (has_lashes(f->eye)) {
			limb(p, ex + i * r * 1.1f, y - r * 0.8f, 0.5f, ex + i * r * 2.1f, y - r * 1.5f, 0.25f, dark);
			limb(p, ex + i * r * 1.3f, y - r * 0.3f, 0.5f, ex + i * r * 2.3f, y - r * 0.6f, 0.25f, dark);
		}
	}
}

static void draw_brows(pen_t *p, head_t d, const mii_face_t *f)
{
	if (f->brow == 0x17)
		return;
	// Thin and thick styles, and how strongly each one arches.
	static const uint8_t thin[] = { 0x00, 0x01, 0x07, 0x0A, 0x0D, 0x0F, 0x15 };
	static const uint8_t thick[] = { 0x02, 0x04, 0x05, 0x06, 0x0C, 0x11, 0x12, 0x14, 0x16 };
	static const uint8_t flat[] = { 0x02, 0x04, 0x06, 0x0E, 0x10 };
	float r = memchr(thin, f->brow, sizeof thin) ? 0.5f : memchr(thick, f->brow, sizeof thick) ? 1.3f : 0.9f;
	float bend = memchr(flat, f->brow, sizeof flat) ? 0 : -1.6f;
	float y = d.cy - 6.5f + (f->brow_y - 10) * 1.25f, x = 6.6f + (f->brow_x - 2) * 0.95f;
	float half = 3.8f * (0.64f + f->brow_size * 0.09f);
	for (int i = -1; i <= 1; i += 2)
		curve(p, i * x, y, half, bend, i * (6 - f->brow_turn) * 6.0f, r, pick(hair_colors, f->brow_color));
}

static void draw_nose(pen_t *p, head_t d, const mii_face_t *f, color_t skin)
{
	color_t shade = mix(skin, rgb(90, 30, 10), 0.35f);
	float y = d.cy + 5.5f + (f->nose_y - 9) * 1.25f, k = 0.6f + f->nose_size * 0.1f;
	switch (f->nose) {
	case 0x02: // two nostrils
		oval(p, -1.3f * k, y, 0.7f, 0.6f, 0, shade, 1);
		oval(p, 1.3f * k, y, 0.7f, 0.6f, 0, shade, 1);
		break;
	case 0x00: case 0x03: // pointed
		limb(p, 0, y - 4 * k, 0.5f, 2.2f * k, y + k, 0.6f, shade);
		limb(p, 2.2f * k, y + k, 0.6f, -0.6f * k, y + 1.4f * k, 0.5f, shade);
		break;
	case 0x05: case 0x08: case 0x0A: { // round
		float r = (f->nose == 0x05 ? 1.8f : 2.8f) * k;
		oval(p, 0, y, r, r * 0.85f, 0, mix(skin, rgb(220, 90, 70), 0.25f), 1);
		curve(p, 0, y + r * 0.45f, r * 0.9f, r * 0.8f, 0, 0.45f, shade);
		break;
	}
	case 0x06: case 0x09: case 0x0B: // long
		limb(p, 1.2f * k, y - 5 * k, 0.5f, 2 * k, y, 0.5f, shade);
		curve(p, 0, y, 2.2f * k, 1.6f * k, 0, 0.55f, shade);
		break;
	default:
		curve(p, 0, y, 2 * k, 1.8f * k, 0, 0.6f, shade);
		break;
	}
}

static void draw_mouth(pen_t *p, head_t d, const mii_face_t *f)
{
	color_t dark = rgb(96, 34, 30), lips = pick(mouth_colors, f->mouth_color);
	float y = d.cy + 11.5f + (f->mouth_y - 13) * 1.25f, half = 5 * (0.6f + f->mouth_size * 0.1f);
	switch (mouth_style(f->mouth)) {
	case MOUTH_LINE:
		curve(p, 0, y, half, 0, 0, 0.6f, dark);
		break;
	case MOUTH_SMILE:
		curve(p, 0, y, half, half * (f->mouth == 0x17 ? 0.3f : 0.7f), 0, 0.65f, dark);
		break;
	case MOUTH_FROWN:
		curve(p, 0, y, half, -half * 0.5f, 0, 0.65f, dark);
		break;
	case MOUTH_WAVE:
		curve(p, -half * 0.5f, y, half * 0.5f, 1.2f, 0, 0.6f, dark);
		curve(p, half * 0.5f, y, half * 0.5f, -1.2f, 0, 0.6f, dark);
		break;
	case MOUTH_TEETH:
		p->above = y - 1;
		oval(p, 0, y - 1, half, half * 0.65f, 0, dark, 1);
		p->below = y + 0.6f;
		oval(p, 0, y - 1, half * 0.9f, half * 0.55f, 0, rgb(250, 250, 250), 1);
		p->above = -1000;
		p->below = 1000;
		break;
	case MOUTH_LIPS:
		oval(p, -half * 0.3f, y - 0.5f, half * 0.45f, 1.1f, 0, lips, 1);
		oval(p, half * 0.3f, y - 0.5f, half * 0.45f, 1.1f, 0, lips, 1);
		oval(p, 0, y + 0.6f, half * 0.6f, 1.3f, 0, lips, 1);
		curve(p, 0, y, half * 0.75f, 0.4f, 0, 0.3f, dark);
		break;
	case MOUTH_ROUND:
		oval(p, 0, y, half * 0.4f, half * 0.5f, 0, dark, 1);
		break;
	}
}

static void draw_facial_hair(pen_t *p, head_t d, const mii_face_t *f)
{
	color_t c = pick(hair_colors, f->beard_color);
	float bottom = d.cy + d.h, y = d.cy + 8.5f + (f->mustache_y - 10) * 1.25f;
	float k = 0.6f + f->mustache_size * 0.1f;
	if (f->beard == 3) { // all along the jaw
		for (int i = -1; i <= 1; i += 2) {
			limb(p, i * (d.w - 1), d.cy + 1, 2, i * d.w * 0.72f, d.cy + d.h * 0.72f, 2.6f, c);
			limb(p, i * d.w * 0.72f, d.cy + d.h * 0.72f, 2.6f, 0, bottom, 3, c);
		}
	} else if (f->beard) {
		limb(p, 0, bottom - 2, 3, 0, bottom + (f->beard == 2 ? 5 : 0), f->beard == 2 ? 1.5f : 2.6f, c);
	}
	for (int i = -1; i <= 1 && f->mustache; i += 2) {
		if (f->mustache == 2) { // thin
			limb(p, i * 0.8f, y, 0.6f, i * 5 * k, y + 0.8f, 0.4f, c);
		} else {
			limb(p, i * 1.4f * k, y, 1.7f * k, i * 5.5f * k, y + 1.4f, 0.8f * k, c);
			if (f->mustache == 3) // down past the mouth
				limb(p, i * 5.5f * k, y + 1.4f, 1, i * 6 * k, y + 8, 0.9f, c);
		}
	}
}

static void draw_glasses(pen_t *p, head_t d, const mii_face_t *f, color_t skin)
{
	if (!f->glasses)
		return;
	color_t c = pick(glasses_colors, f->glasses_color);
	float y = d.cy + 1 + (f->glasses_y - 10) * 1.25f, k = 0.64f + f->glasses_size * 0.09f;
	float rx = 5.4f * k, ry = (f->glasses == 2 || f->glasses == 4 || f->glasses == 7 ? 3.4f : 4.6f) * k;
	bool tinted = f->glasses >= 6, square = f->glasses <= 2 || f->glasses == 7;
	float x = rx + 1.4f;
	limb(p, -x + rx, y - 0.6f, 0.5f, x - rx, y - 0.6f, 0.5f, c);
	for (int i = -1; i <= 1; i += 2) {
		limb(p, i * (x + rx), y - 1, 0.5f, i * (d.w + 0.5f), y - 2, 0.5f, c);
		if (tinted)
			oval(p, i * x, y, rx, ry, 0, mix(c, skin, 0.1f), 0.8f);
		if (square) {
			float w = rx - 0.5f, h = ry - 0.5f;
			limb(p, i * x - w, y - h, 0.6f, i * x + w, y - h, 0.6f, c);
			limb(p, i * x - w, y + h, 0.6f, i * x + w, y + h, 0.6f, c);
			limb(p, i * x - w, y - h, 0.6f, i * x - w, y + h, 0.6f, c);
			limb(p, i * x + w, y - h, 0.6f, i * x + w, y + h, 0.6f, c);
		} else {
			curve(p, i * x, y - ry * 0.5f, rx, -ry, 0, 0.6f, c);
			curve(p, i * x, y + ry * 0.5f, rx, ry, 0, 0.6f, c);
		}
		if (f->glasses == 5 || f->glasses == 8) // upswept corners
			limb(p, i * (x + rx * 0.6f), y - ry * 0.7f, 0.9f, i * (x + rx + 1.5f), y - ry - 1, 0.4f, c);
	}
}

static void draw_marks(pen_t *p, head_t d, const mii_face_t *f, color_t skin)
{
	color_t shade = mix(skin, rgb(90, 30, 10), 0.35f);
	for (int i = -1; i <= 1; i += 2) {
		switch (f->feature) {
		case 1: case 2: case 6: // rosy cheeks
			oval(p, i * d.w * 0.6f, d.cy + 7, 3.6f, 2.6f, 0, rgb(240, 110, 100), 0.4f);
			break;
		case 3: // freckles
			for (int k = -1; k <= 1; k++)
				oval(p, i * d.w * 0.55f + k * 2, d.cy + 6 + (k ? 0 : 1.6f), 0.6f, 0.6f, 0, shade, 1);
			break;
		case 4: // tired eyes
			curve(p, i * (6.2f + (f->eye_x - 2) * 0.95f), d.cy + 5.5f + (f->eye_y - 12) * 1.25f, 2.4f, 1, 0, 0.35f, shade);
			break;
		case 5: case 10: case 11: // smile lines
			limb(p, i * 4.5f, d.cy + 6, 0.35f, i * 7.5f, d.cy + 11, 0.35f, shade);
			break;
		default:
			break;
		}
	}
	if (f->feature == 7) // chin
		curve(p, 0, d.cy + d.h - 3.5f, 2, 1, 0, 0.4f, shade);
	if (f->feature == 9) { // stubble
		p->above = d.cy + 6;
		oval(p, 0, d.cy, d.w - 0.5f, d.h - 0.5f, 0, rgb(70, 70, 80), 0.3f);
		p->above = -1000;
	}
	if (f->mole)
		oval(p, clampf(-d.w * 0.8f + f->mole_x * d.w * 0.1f, -d.w + 3, d.w - 3),
		     d.cy - 10 + f->mole_y * 0.75f, 0.4f + f->mole_size * 0.1f, 0.4f + f->mole_size * 0.1f, 0,
		     rgb(60, 34, 26), 1);
}

// ---- putting it together

static void add_outline(sprite_t s)
{
	static uint8_t solid[SPRITE_MAX_W * SPRITE_MAX_H];
	color_t edge = from_word(COL_TEXT);
	for (int i = 0; i < s.w * s.h; i++)
		solid[i] = s.px[i].alpha;
	for (int y = 0; y < s.h; y++)
		for (int x = 0; x < s.w; x++) {
			pixel_t *d = &s.px[y * s.w + x];
			if (d->alpha == 255)
				continue;
			int near = 0;
			for (int dy = -OUTLINE; dy <= OUTLINE; dy++)
				for (int dx = -OUTLINE; dx <= OUTLINE; dx++) {
					int nx = x + dx, ny = y + dy;
					if (dx * dx + dy * dy <= OUTLINE * OUTLINE + 1 && nx >= 0 && nx < s.w && ny >= 0 && ny < s.h &&
					    solid[ny * s.w + nx] > near)
						near = solid[ny * s.w + nx];
				}
			if (near <= d->alpha)
				continue;
			// Put the edge color behind what is already here.
			float a = d->alpha / 255.0f;
			color_t c = mix(edge, (color_t){ d->y, d->cb, d->cr }, a);
			*d = (pixel_t){ c.y, c.cb, c.cr, near };
		}
}

void character_draw(sprite_t s, const mii_t *mii, float squeeze)
{
	const mii_face_t *f = &mii->face;
	pen_t pen = { s, 1, squeeze, -1000, 1000 }, *p = &pen;
	float tall = (s.h - 2 * OUTLINE - 2) / TALLEST, wide = (s.w - 2 * OUTLINE - 2) / (WIDEST * squeeze);
	pen.scale = tall < wide ? tall : wide;
	memset(s.px, 0, sizeof *s.px * s.w * s.h);

	color_t skin = pick(skin_colors, f->skin), hair = pick(hair_colors, f->hair_color);
	color_t shirt = from_word(mii_color(mii->color)), pants = rgb(92, 96, 112), shoes = rgb(52, 48, 54);
	float side = f->hair_flip ? -1 : 1;

	// Height stretches the legs and body, weight widens the body. The head stays big.
	float stretch = 0.72f + mii->height / 127.0f * 0.56f, girth = 0.75f + mii->weight / 127.0f * 0.6f;
	float hip = -20 * stretch, shoulder = hip - 20 * stretch, half = 9 * girth;

	// Half the head's width and height, and how wide the jaw is, for each face shape.
	static const float shapes[8][3] = {
		{ 17.5f, 20, 0.62f }, { 18, 19, 0.82f }, { 17.5f, 19, 0.72f }, { 19.5f, 20, 0.85f },
		{ 17, 18.5f, 0.6f }, { 18.5f, 18.5f, 0.94f }, { 18, 19.5f, 0.76f }, { 19, 18.5f, 0.9f },
	};
	const float *shape = shapes[f->shape];
	head_t head = { shoulder - shape[1] + 3, shape[0], shape[1] };
	hair_t style = hair_style(f->hair);

	hair_behind(p, head, style, mix(hair, rgb(0, 0, 0), 0.15f), side);

	for (int i = -1; i <= 1; i += 2) {
		limb(p, i * half * 0.5f, hip, 4 * girth, i * half * 0.55f, -3, 3.2f * girth, pants);
		oval(p, i * (half * 0.55f + 1), -2.2f, 4.4f * girth, 2.2f, 0, shoes, 1);
		limb(p, i * (half - 1), shoulder + 5, 3.2f, i * (half + 6), hip - 1, 2.6f, mix(shirt, rgb(0, 0, 0), 0.15f));
		oval(p, i * (half + 6.5f), hip + 1.5f, 3.2f, 3.2f, 0, skin, 1);
	}
	p->below = hip + 4; // a straight hem
	limb(p, 0, shoulder + half * 0.75f, half * 0.85f, 0, hip - 1, half, shirt);
	p->below = 1000;

	if (style != HAIR_LONG && style != HAIR_LOCKS)
		for (int i = -1; i <= 1; i += 2)
			oval(p, i * (head.w + 0.5f), head.cy + 2, 3, 4, 0, mix(skin, rgb(90, 30, 10), 0.12f), 1);
	// An oval whose lower half narrows to the jaw.
	p->below = head.cy + 3; // the halves overlap, so no seam shows
	oval(p, 0, head.cy, head.w, head.h, 0, skin, 1);
	p->below = 1000;
	p->above = head.cy + 1;
	oval(p, 0, head.cy, head.w * (0.75f + shape[2] * 0.25f), head.h * 0.96f, 0, skin, 1);
	oval(p, 0, head.cy + head.h * 0.35f, head.w * shape[2], head.h * 0.65f, 0, skin, 1);
	p->above = -1000;

	draw_marks(p, head, f, skin);
	draw_facial_hair(p, head, f);
	draw_mouth(p, head, f);
	draw_nose(p, head, f, skin);
	draw_eyes(p, head, f);
	hair_front(p, head, style, hair, shirt, side);
	draw_brows(p, head, f);
	draw_glasses(p, head, f, skin);
	add_outline(s);
}

void sprite_draw(canvas_t c, sprite_t s, int x, int y)
{
	// Each screen word holds two pixels that share their color, so blend them as a pair.
	static const pixel_t clear = { 0, 0, 0, 0 };
	int first = x < 0 ? 0 : x / 2, last = (x + s.w + 1) / 2;
	if (last > c.w / 2)
		last = c.w / 2;
	for (int row = 0; row < s.h; row++) {
		if (y + row < 0 || y + row >= c.h)
			continue;
		for (int i = first; i < last; i++) {
			int at = i * 2 - x;
			pixel_t a = at >= 0 && at < s.w ? s.px[row * s.w + at] : clear;
			pixel_t b = at + 1 >= 0 && at + 1 < s.w ? s.px[row * s.w + at + 1] : clear;
			int both = a.alpha + b.alpha;
			if (!both)
				continue;
			uint32_t *out = &c.px[(y + row) * (c.stride / 2) + i];
			int cb = (a.cb * a.alpha + b.cb * b.alpha) / both, cr = (a.cr * a.alpha + b.cr * b.alpha) / both;
			int y1 = a.y, y2 = b.y;
			if (both < 510) {
				uint32_t old = *out;
				y1 = (a.y * a.alpha + (int)(old >> 24) * (255 - a.alpha)) / 255;
				y2 = (b.y * b.alpha + (int)(old >> 8 & 255) * (255 - b.alpha)) / 255;
				cb = (cb * both + (int)(old >> 16 & 255) * (510 - both)) / 510;
				cr = (cr * both + (int)(old & 255) * (510 - both)) / 510;
			}
			*out = (uint32_t)y1 << 24 | cb << 16 | y2 << 8 | cr;
		}
	}
}
