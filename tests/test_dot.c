// Runs on a PC: make test
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../source/dot.h"

#define W 640
#define H 480
#define GUARD 0xDEADBEEFu

int main(void)
{
	area_t a = { W, H, 32, 0 };
	dot_t d;

	// pointer mode reaches its target and never leaves the safe area
	dot_center(&d, a);
	for (int i = 0; i < 60; i++) dot_follow(&d, a, 100, 400);
	assert(abs((int)d.x - 100) <= 1 && abs((int)d.y - 400) <= 1);
	for (int i = 0; i < 60; i++) dot_follow(&d, a, -5000, 5000);
	assert(d.x == 32 && d.y == H - 32);

	// tilt mode: still when level, right and down when tilted, capped speed, stays inside
	dot_center(&d, a);
	dot_tilt(&d, a, 4, -4);
	assert(d.x == W / 2 && d.y == H / 2);
	dot_tilt(&d, a, 20, 20);
	assert(d.x > W / 2 && d.y > H / 2);
	dot_center(&d, a);
	dot_tilt(&d, a, -180, 0);
	assert(W / 2 - d.x < 9.01f);
	for (int i = 0; i < 500; i++) dot_tilt(&d, a, 90, -90);
	assert(d.x == W - 32 && d.y == 32);

	// erasing removes every pixel at any position, and drawing stays in the buffer
	uint32_t *mem = malloc((W / 2 * H + 2) * 4), *px = mem + 1;
	canvas_t c = { px, W, W, H };
	mem[0] = px[W / 2 * H] = GUARD;
	draw_fill(c, 0, 0, W, H, COL_BACKGROUND);
	for (int n = 0; n < 4000; n++) {
		float x = rand() % (W * 4) / 4.0f, y = rand() % (H * 4) / 4.0f;
		float ry = 16, rx = n & 1 ? 12 : 16;
		draw_dot(c, x, y, rx, ry, COL_POINTER);
		draw_fill(c, x - rx - 2, y - ry - 2, x + rx + 3, y + ry + 3, COL_BACKGROUND);
		if (n % 50 == 0)
			for (int i = 0; i < W / 2 * H; i++) assert(px[i] == COL_BACKGROUND);
	}
	for (int i = 0; i < W / 2 * H; i++) assert(px[i] == COL_BACKGROUND);
	assert(mem[0] == GUARD && px[W / 2 * H] == GUARD);
	free(mem);
	puts("dot tests passed");
	return 0;
}
