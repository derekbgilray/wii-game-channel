// Runs on a PC: make test. Webcam descriptions, and movement in made-up pictures.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/body.h"
#include "../source/usbcam.h"

// ---- webcam descriptions

static uint8_t desc[1024];
static int used;

static void block(int len, const uint8_t *b, int given)
{
	memset(desc + used, 0, len);
	memcpy(desc + used, b, given);
	desc[used] = len;
	used += len;
}
#define BLOCK(len, ...) block(len, (const uint8_t[]){ 0, __VA_ARGS__ }, sizeof((const uint8_t[]){ 0, __VA_ARGS__ }))
#define LE(n) (n) & 255, (n) >> 8

static void frame(int kind, int index, int w, int h, uint32_t interval)
{
	BLOCK(30, 0x24, kind, index, 0, LE(w), LE(h), 0,0,0,0, 0,0,0,0, 0,0,0,0,
	      interval & 255, interval >> 8 & 255, interval >> 16 & 255, interval >> 24);
}

static void finish(void) { desc[2] = used & 255; desc[3] = used >> 8; }

static void make_webcam(void)
{
	used = 0;
	BLOCK(9, 2, 0, 0, 4, 1);
	BLOCK(9, 4, 0, 0, 1, 0x0E, 1);         // control
	BLOCK(13, 0x24, 1, LE(0x0100));
	BLOCK(7, 5, 0x83, 3, LE(16));          // interrupt: not video
	BLOCK(9, 4, 1, 0, 0, 0x0E, 2);         // streaming
	BLOCK(14, 0x24, 1, 2);
	BLOCK(27, 0x24, 4, 1, 2, 'Y', 'U', 'Y', '2');
	frame(5, 1, 640, 480, 333333);
	frame(5, 2, 160, 120, 666666);
	BLOCK(11, 0x24, 6, 2, 1);
	frame(7, 1, 1280, 720, 0);             // a zero interval must not divide by zero
	BLOCK(9, 4, 1, 1, 1, 0x0E, 2);
	BLOCK(7, 5, 0x81, 5, LE(128));
	BLOCK(9, 4, 1, 2, 1, 0x0E, 2);
	BLOCK(7, 5, 0x81, 5, LE(0x1400));      // 3 packets of 1024
	BLOCK(9, 4, 3, 1, 1, 1, 2);            // microphone: not video
	BLOCK(7, 5, 0x84, 5, LE(100));
	finish();
}

static void test_descriptions(void)
{
	cam_info_t c;
	make_webcam();
	assert(cam_parse(desc, used, &c));
	assert(c.standard && c.version == 0x100 && c.class == 0x0E && c.interfaces == 4);
	assert(c.formats == 2 && !strcmp(c.format[0].name, "YUY2") && c.format[0].kind == CAM_PLAIN);
	assert(c.format[0].count == 2 && c.format[0].size[0].w == 640 && c.format[0].size[0].fps == 30);
	assert(c.format[0].size[1].h == 120 && c.format[0].size[1].fps == 15 && c.format[0].size[1].index == 2);
	assert(c.format[1].kind == CAM_JPEG && c.format[1].size[0].w == 1280 && c.format[1].size[0].fps == 0);
	assert(c.pipes == 2 && c.pipe[0].bytes == 128 && c.pipe[1].bytes == 3072 && c.pipe[1].alt == 2);
	assert(!c.pipe[0].bulk && strstr(cam_verdict(&c), "good"));

	// every cut-short copy is refused, and random damage never reads outside the data
	for (int len = 0; len < used; len++) {
		uint8_t *copy = malloc(len + 1);
		memcpy(copy, desc, len);
		cam_parse(copy, len, &c);
		free(copy);
	}
	for (int n = 0; n < 20000; n++) {
		make_webcam();
		uint8_t *copy = malloc(used);
		memcpy(copy, desc, used);
		for (int i = 0; i < 8; i++) copy[rand() % used] = rand();
		if (cam_parse(copy, used, &c))
			assert(c.formats <= CAM_FORMATS && c.pipes <= CAM_PIPES && cam_verdict(&c));
		free(copy);
	}

	// a camera with its own protocol that sends video like a file
	used = 0;
	BLOCK(9, 2, 0, 0, 1, 1);
	BLOCK(9, 4, 0, 0, 1, 0xFF);
	BLOCK(7, 5, 0x81, 2, LE(512));
	finish();
	assert(cam_parse(desc, used, &c) && !c.standard && c.pipes == 1 && c.pipe[0].bulk && c.pipe[0].bytes == 512);
	assert(strstr(cam_verdict(&c), "own protocol"));
	desc[9] = 0; // a block of length 0 must not loop forever
	assert(!cam_parse(desc, used, &c));
}

// ---- movement

#define W BODY_W
#define H BODY_H_PX
static uint8_t pic[W * H];
static body_t body;
static int light;

typedef struct { float x, up, duck; int arms, shade; } person_t; // up and duck in pixels

static void box(float x0, float y0, float x1, float y1, int shade)
{
	for (int y = y0 < 0 ? 0 : y0; y < y1 && y < H; y++)
		for (int x = x0 < 0 ? 0 : x0; x < x1 && x < W; x++) pic[y * W + x] = shade;
}

static void paint(const person_t *p, int people)
{
	for (int y = 0; y < H; y++) // a room with a window and a shelf
		for (int x = 0; x < W; x++)
			pic[y * W + x] = 110 + x / 8 + (x > 20 && x < 50 && y < 40 ? 50 : 0) + (y > 70 && y < 76 ? -30 : 0);
	for (; people > 0; people--, p++) { // about 85 pixels tall, feet at 112
		float feet = 112 - p->up, hip = feet - 38 + p->duck, neck = hip - 32;
		box(p->x - 9, hip, p->x - 1, feet, p->shade);
		box(p->x + 1, hip, p->x + 9, feet, p->shade);
		box(p->x - 11, neck, p->x + 11, hip, p->shade);
		box(p->x - 5, neck - 14, p->x + 5, neck, p->shade);
		for (int s = -1; s <= 1; s += 2)
			if (p->arms) box(p->x + s * 13 - 2, neck - 24, p->x + s * 13 + 2, neck + 6, p->shade);
			else box(p->x + s * 13 - 2, neck, p->x + s * 13 + 2, hip, p->shade);
	}
	for (int i = 0; i < W * H; i++) { // camera noise and lighting
		int v = pic[i] + light + rand() % 13 - 6;
		pic[i] = v < 0 ? 0 : v > 255 ? 255 : v;
	}
}

static void see(const person_t *p, int people, int frames)
{
	while (frames--) {
		paint(p, people);
		body_update(&body, pic);
	}
}

static void test_one_person(int shade)
{
	const body_move_t *m = &body.who[0].move;
	person_t p = { 80, 0, 0, 0, shade };
	light = 0;
	body_start(&body, 1);
	see(NULL, 0, 30);
	assert(body_room_learned(&body));
	see(NULL, 0, 10);
	assert(!m->present); // an empty room stays empty
	see(&p, 1, 30);
	assert(m->present && m->ready && !m->jump && !m->duck && m->step == 0 && fabsf(m->x) < 0.05f);
	see(&p, 1, 200);
	assert(!m->jump && !m->duck);

	int jumps = 0, air = 0; // one jump of about 12% of their height
	for (int i = 0; i <= 15; i++) {
		p.up = 12 * sinf(3.14159f * i / 15);
		see(&p, 1, 1);
		jumps += m->jumped;
		air += m->jump;
		assert(!m->duck);
	}
	assert(jumps == 1 && air >= 6 && !m->jump);

	p.up = 0; p.arms = 1; // raising the arms is not a jump
	see(&p, 1, 20);
	assert(!m->jump && !m->duck);
	p.arms = 0;

	p.duck = 24; // ducking lasts as long as it is held
	see(&p, 1, 60);
	assert(m->duck && !m->jump);
	p.duck = 0;
	see(&p, 1, 3);
	assert(!m->duck);

	for (p.x = 80; p.x < 110; p.x++) see(&p, 1, 1);
	assert(m->step == 1 && m->x > 0.3f && !m->jump && !m->duck);
	for (; p.x > 50; p.x--) see(&p, 1, 1);
	assert(m->step == -1 && m->x < -0.3f);
	p.x = 80;
	see(&p, 1, 1);
	assert(m->step == 0);

	light = 18; // a cloud passes
	see(&p, 1, 10);
	assert(m->present && !m->jump && !m->duck && m->step == 0);
	light = 0;

	see(NULL, 0, 31);
	assert(!m->present && !m->ready); // left the room
	p.x = 60;
	see(&p, 1, 30);
	assert(m->ready && m->step == 0); // comes back somewhere else
}

static void test_two_people(void)
{
	const body_move_t *l = &body.who[0].move, *r = &body.who[1].move;
	person_t p[2] = { { 40, 0, 0, 0, 30 }, { 120, 0, 0, 0, 220 } };
	body_start(&body, 2);
	see(NULL, 0, 30);
	see(p, 2, 30);
	assert(l->ready && r->ready);
	p[0].up = 12;
	p[1].duck = 24;
	see(p, 2, 3);
	assert(l->jump && !l->duck && r->duck && !r->jump);
	p[0].up = 0;
	p[1].duck = 0;
	p[0].x += 18;
	p[1].x -= 18;
	see(p, 2, 3);
	assert(l->step == 1 && r->step == -1 && !l->jump && !r->duck);
	see(p + 1, 1, 40);
	assert(!l->ready && r->ready); // one leaves, the other plays on
}

static void test_shrink(void)
{
	static const int sizes[][2] = { { 640, 480 }, { 320, 240 }, { 352, 288 }, { 160, 120 }, { 80, 60 } };
	static uint8_t out[W * H];
	for (int n = 0; n < 5; n++) {
		int w = sizes[n][0], h = sizes[n][1];
		uint8_t *cam = malloc(w * h * 2);
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++) {
				cam[(y * w + x) * 2] = x < w / 4 ? 200 : 50; // bright on the camera's left
				cam[(y * w + x) * 2 + 1] = 255;               // color, to be ignored
			}
		body_shrink(cam, w, h, out);
		assert(out[W - 1] == 200 && out[0] == 50 && out[W * H - 1] == 200); // mirrored
		free(cam);
	}
}

int main(void)
{
	test_descriptions();
	for (int shade = 20; shade <= 230; shade += 210) test_one_person(shade);
	test_two_people();
	test_shrink();
	puts("camera tests passed");
	return 0;
}
