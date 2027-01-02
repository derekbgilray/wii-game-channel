#include "body.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// Feel settings. Heights are parts of the person's own height, so 0.07 is 7%.
#define ROOM_FRAMES  30    // pictures used to learn the empty room
#define STAND_FRAMES 20    // pictures of standing still used to learn a person
#define DIFFERENT    28    // brightness change that counts as a person, out of 255
#define MIN_AREA     0.02f // smallest part of the picture that counts as a person
#define JUMP_RISE    0.07f
#define DUCK_DROP    0.18f
#define STEP_WIDTHS  0.5f  // side step, in body widths
#define LONGEST_JUMP 45    // longer than this is someone who moved closer
#define GONE_FRAMES  30    // missing this long means they left

#define W BODY_W
#define H BODY_H_PX

typedef struct { float x, width, top, bottom; } shape_t;

void body_start(body_t *b, int players)
{
	memset(b, 0, sizeof *b);
	b->players = players < 1 ? 1 : players > BODY_PLAYERS ? BODY_PLAYERS : players;
}

bool body_room_learned(const body_t *b)
{
	return b->learned >= ROOM_FRAMES;
}

// Marks every pixel that differs from the empty room.
static void find_people(body_t *b, const uint8_t *picture)
{
	// If the light or the camera's exposure changes, most of the room shifts
	// together. The middle difference is that shift.
	int counts[511] = { 0 }, seen = 0, shift = -255;
	for (int i = 0; i < W * H; i++)
		counts[picture[i] - b->room[i] + 255]++;
	while ((seen += counts[shift + 255]) <= W * H / 2)
		shift++;

	static uint8_t rough[W * H];
	for (int i = 0; i < W * H; i++)
		rough[i] = abs(picture[i] - b->room[i] - shift) > DIFFERENT;
	// Keep a pixel only if most of its neighbors agree. This removes speckles.
	memset(b->mask, 0, sizeof b->mask);
	for (int y = 1; y < H - 1; y++)
		for (int x = 1; x < W - 1; x++) {
			int n = 0;
			for (int dy = -1; dy <= 1; dy++)
				for (int dx = -1; dx <= 1; dx++)
					n += rough[(y + dy) * W + x + dx];
			b->mask[y * W + x] = n >= 5;
		}
}

static int longest_run(const uint8_t *row, int x0, int x1)
{
	int run = 0, best = 0;
	for (int x = x0; x < x1; x++) {
		run = row[x] ? run + 1 : 0;
		if (run > best) best = run;
	}
	return best;
}

// Measures whoever is between columns x0 and x1. Returns false if nobody is.
static bool measure(const body_t *b, int x0, int x1, int runs[H], shape_t *s)
{
	int area = 0, widths[W + 1] = { 0 }, rows = 0;
	float sum = 0;
	s->top = -1;
	for (int y = 0; y < H; y++) {
		const uint8_t *row = b->mask + y * W;
		runs[y] = longest_run(row, x0, x1);
		for (int x = x0; x < x1; x++)
			if (row[x]) {
				area++;
				sum += x;
			}
		if (runs[y] >= 3) {
			if (s->top < 0) s->top = y;
			s->bottom = y;
			widths[runs[y]]++;
			rows++;
		}
	}
	if (area < MIN_AREA * W * H || rows == 0)
		return false;
	s->x = sum / area;
	// A wide, but not extreme, row stands for the torso.
	int seen = 0, width = 0;
	while ((seen += widths[width]) <= rows * 7 / 10)
		width++;
	s->width = width;
	return true;
}

// The highest row about as wide as the torso. Unlike the top of the picture of a
// person, raising the arms hardly moves it.
static float find_shoulders(const int runs[H], float width)
{
	for (int y = 0; y < H - 1; y++)
		if (runs[y] >= width * 0.7f && runs[y + 1] >= width * 0.7f)
			return y;
	return -1;
}

static void follow(body_t *b, int player)
{
	int lane = W / b->players, x0 = player * lane, runs[H];
	body_move_t *m = &b->who[player].move;
	shape_t s;
	m->jumped = false;
	m->present = measure(b, x0, x0 + lane, runs, &s);
	if (!m->present) {
		m->jump = m->duck = false;
		if (++b->who[player].missing > GONE_FRAMES) {
			m->ready = false;
			m->step = 0;
			b->who[player].steady = 0;
		}
		return;
	}
	b->who[player].missing = 0;
	m->x = (s.x - x0) / lane * 2 - 1;

	if (!m->ready) {
		float shoulders = find_shoulders(runs, s.width);
		bool still = shoulders >= 0 && fabsf(s.x - b->who[player].last_x) < 2 &&
		             fabsf(shoulders - b->who[player].last_shoulders) < 3;
		b->who[player].last_x = s.x;
		b->who[player].last_shoulders = shoulders;
		b->who[player].steady = still ? b->who[player].steady + 1 : 0;
		if (b->who[player].steady < STAND_FRAMES)
			return;
		b->who[player].home_x = s.x;
		b->who[player].width = s.width;
		b->who[player].height = s.bottom - s.top + 1;
		b->who[player].shoulders = shoulders;
		b->who[player].airborne = 0;
		m->jump = m->duck = false;
		m->step = 0;
		m->ready = true;
		return;
	}

	// Side steps. Coming back needs a little extra, so the edge does not flicker.
	float away = (s.x - b->who[player].home_x) / b->who[player].width;
	float need = m->step ? STEP_WIDTHS * 0.7f : STEP_WIDTHS;
	m->step = away > need ? 1 : away < -need ? -1 : 0;

	float shoulders = find_shoulders(runs, b->who[player].width);
	if (shoulders < 0)
		return; // turned sideways or half hidden: keep the last answer
	float rise = (b->who[player].shoulders - shoulders) / b->who[player].height;
	bool jump = rise > (m->jump ? JUMP_RISE / 2 : JUMP_RISE);
	m->jumped = jump && !m->jump;
	m->jump = jump;
	m->duck = -rise > (m->duck ? DUCK_DROP / 2 : DUCK_DROP);

	b->who[player].airborne = jump ? b->who[player].airborne + 1 : 0;
	if (b->who[player].airborne > LONGEST_JUMP) {
		b->who[player].shoulders = shoulders;
		m->jump = false;
	} else if (fabsf(rise) < JUMP_RISE / 2) {
		// Follow small, slow changes such as shuffling closer.
		b->who[player].shoulders += (shoulders - b->who[player].shoulders) * 0.02f;
	}
}

void body_update(body_t *b, const uint8_t *picture)
{
	if (!body_room_learned(b)) {
		b->learned++;
		for (int i = 0; i < W * H; i++) {
			b->sum[i] += picture[i];
			b->room[i] = b->sum[i] / b->learned;
		}
		return;
	}
	find_people(b, picture);
	for (int i = 0; i < b->players; i++)
		follow(b, i);
}

void body_shrink(const uint8_t *yuy2, int w, int h, uint8_t *picture)
{
	for (int y = 0; y < H; y++) {
		int y0 = y * h / H, y1 = (y + 1) * h / H;
		if (y1 <= y0) y1 = y0 + 1;
		for (int x = 0; x < W; x++) {
			int x0 = x * w / W, x1 = (x + 1) * w / W, sum = 0;
			if (x1 <= x0) x1 = x0 + 1;
			for (int sy = y0; sy < y1; sy++)
				for (int sx = x0; sx < x1; sx++)
					sum += yuy2[(sy * w + sx) * 2]; // every other byte is brightness
			picture[y * W + W - 1 - x] = sum / ((y1 - y0) * (x1 - x0));
		}
	}
}
