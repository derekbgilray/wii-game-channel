// Runs on a PC: make test. Every Mii here is made up.
// With a folder name as an argument, it also saves pictures of the screens there.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/character.h"
#include "../source/mii.h"
#include "../source/picker.h"
#include "../source/player.h"
#include "../source/text.h"

#define W 640
#define H 480
static uint32_t px[W / 2 * H];
static const canvas_t c = { px, W, W, H };
static const area_t a = { W, H, 32, 0 };
static uint8_t db[MII_DB_SIZE];
static mii_t miis[MII_SLOTS];

static void add(int slot, int color, const uint16_t *name, int letters)
{
	uint8_t *m = db + 4 + slot * MII_SLOT_SIZE;
	memset(m, 0, MII_SLOT_SIZE);
	m[0] = 0x7F; // every other flag set, to show it does not leak into the color
	m[1] = 0xE1 | color << 1;
	for (int i = 0; i < letters; i++) {
		m[2 + i * 2] = name[i] >> 8;
		m[3 + i * 2] = name[i] & 255;
	}
	memset(m + 22, 0xFF, MII_SLOT_SIZE - 22);
}

static int parse(void) { return mii_parse(db, sizeof db, miis, MII_SLOTS); }

static void test_parse(void)
{
	assert(parse() == MII_BAD_DATA); // no "RNOD"
	memcpy(db, "RNOD", 4);
	assert(parse() == 0);
	assert(mii_parse(db, sizeof db - 1, miis, MII_SLOTS) == MII_BAD_DATA);

	add(0, 0, u"Ada", 3);
	add(5, 11, u"ABCDEFGHIJ", 10);                 // full length has no zero at the end
	add(6, 12, u"Broken", 6);                      // no such color
	add(7, 3, u"Zoë Ñ\u3042\u2019\uFF21\a", 9); // accents, kana, full-width, control
	add(99, 6, u"Last", 4);
	assert(parse() == 4);
	assert(!strcmp(miis[0].name, "Ada") && miis[0].color == 0);
	assert(!strcmp(miis[1].name, "ABCDEFGHIJ") && miis[1].color == 11);
	assert(!strcmp(miis[2].name, "Zoe N?'A?") && miis[2].color == 3);
	assert(!strcmp(miis[3].name, "Last") && miis[3].color == 6);
	assert(mii_parse(db, sizeof db, miis, 2) == 2);

	// random bytes never crash it or give an unusable Mii
	for (int n = 0; n < 2000; n++) {
		for (size_t i = 4; i < sizeof db; i++) db[i] = rand();
		int count = parse();
		for (int i = 0; i < count; i++) {
			assert(miis[i].color < MII_COLORS && strlen(miis[i].name) <= 10);
			for (char *s = miis[i].name; *s; s++) assert(*s >= ' ' && *s <= '~');
		}
	}
}

static void put_bits(uint8_t *m, int byte, int bit, int count, int v)
{
	for (int i = 0; i < count; i++) {
		int at = byte * 8 + bit + i, mask = 128 >> at % 8;
		m[at / 8] = (v >> (count - 1 - i) & 1) ? m[at / 8] | mask : m[at / 8] & ~mask;
	}
}

static void test_features(void)
{
	memset(db + 4, 0, sizeof db - 4);
	add(0, 1, u"Face", 4);
	uint8_t *m = db + 4;
	memset(m + 22, 0, MII_SLOT_SIZE - 22);
	m[22] = 64; m[23] = 127;
	// The same bytes a 16 or 32-bit reading of the layout gives: type in the top bits.
	m[0x20] = 5 << 5 | 3 << 2 | 9 >> 2;  m[0x21] = (9 & 3) << 6;              // shape 5, skin 3, feature 9
	m[0x22] = 0x39 << 1 | 6 >> 2;        m[0x23] = (6 & 3) << 6 | 1 << 5;     // hair 57, color 6, flipped
	m[0x30] = 7 << 4 | 4 << 1;           m[0x31] = 6 << 5 | 17;               // glasses
	m[0x34] = 0x80 | 5 << 3 | 22 >> 2;   m[0x35] = (22 & 3) << 6 | 13 << 1;   // mole
	put_bits(m, 0x24, 0, 5, 21); put_bits(m, 0x24, 6, 4, 11); put_bits(m, 0x24, 16, 3, 7);
	put_bits(m, 0x24, 19, 4, 8); put_bits(m, 0x24, 23, 5, 17); put_bits(m, 0x24, 28, 4, 12);
	put_bits(m, 0x28, 0, 6, 47); put_bits(m, 0x28, 11, 5, 18); put_bits(m, 0x28, 16, 3, 5);
	put_bits(m, 0x28, 20, 3, 7); put_bits(m, 0x28, 23, 4, 9);
	put_bits(m, 0x2E, 0, 5, 23); put_bits(m, 0x2E, 5, 2, 2); put_bits(m, 0x2E, 7, 4, 8); put_bits(m, 0x2E, 11, 5, 14);
	assert(parse() == 1);
	mii_face_t f = miis[0].face;
	assert(miis[0].height == 64 && miis[0].weight == 127);
	assert(f.shape == 5 && f.skin == 3 && f.feature == 9);
	assert(f.hair == 57 && f.hair_color == 6 && f.hair_flip == 1);
	assert(f.glasses == 7 && f.glasses_color == 4 && f.glasses_size == 6 && f.glasses_y == 17);
	assert(f.mole && f.mole_size == 5 && f.mole_y == 22 && f.mole_x == 13);
	assert(f.brow == 21 && f.brow_turn == 11 && f.brow_color == 7 && f.brow_size == 8 && f.brow_y == 17 && f.brow_x == 12);
	assert(f.eye == 47 && f.eye_y == 18 && f.eye_color == 5 && f.eye_size == 7 && f.eye_x == 9);
	assert(f.mouth == 23 && f.mouth_color == 2 && f.mouth_size == 8 && f.mouth_y == 14);
	memset(m + 32, 0xFF, 22); // impossible choices are brought back in range
	parse();
	f = miis[0].face;
	assert(f.skin == 5 && f.hair == 71 && f.eye_color == 5 && f.mouth_color == 2 && f.glasses == 8);
}

// A plain face, as a starting point.
static mii_t someone(const char *name, int color)
{
	mii_t m = { .color = color, .height = 64, .weight = 64, .face = {
		.shape = 1, .hair = 0x21, .brow = 6, .brow_turn = 6, .brow_size = 4, .brow_y = 10, .brow_x = 2,
		.eye = 2, .eye_turn = 4, .eye_y = 12, .eye_size = 4, .eye_x = 2, .nose = 1, .nose_size = 4, .nose_y = 9,
		.mouth = 23, .mouth_size = 4, .mouth_y = 13, .glasses_size = 4, .glasses_y = 10,
		.mustache_size = 4, .mustache_y = 10, .mole_size = 4, .mole_y = 20, .mole_x = 2 } };
	strcpy(m.name, name);
	return m;
}

static void test_characters(void)
{
	static pixel_t look[PLAYER_W * PLAYER_H_PX], again[PLAYER_W * PLAYER_H_PX];
	sprite_t s = { look, PLAYER_W, PLAYER_H_PX };
	for (int n = 0; n < 72 * 6; n++) { // every hair style on the tallest, widest and smallest bodies
		mii_t m = someone("A", n % 12);
		m.face.hair = n % 72;
		m.face.hair_flip = n & 1;
		m.face.shape = n % 8;
		m.height = n / 72 % 3 * 63.5f;
		m.weight = n / 72 / 3 ? 127 : 0;
		character_draw(s, &m, n & 1 ? 0.75f : 1);
		int solid = 0, feet = 0;
		for (int y = 0; y < s.h; y++) // nothing is cut off at the sides or top
			for (int x = 0; x < s.w; x++) {
				solid += look[y * s.w + x].alpha == 255;
				if (x == 0 || x == s.w - 1 || y == 0) assert(!look[y * s.w + x].alpha);
			}
		for (int x = 0; x < s.w; x++) feet += look[(s.h - 5) * s.w + x].alpha == 255;
		assert(solid > 1000 && feet > 3); // feet reach the ground
	}
	// each choice shows
	mii_t plain = someone("A", 0);
	character_draw(s, &plain, 1);
	memcpy(again, look, sizeof look);
	for (size_t i = 0; i < sizeof(mii_face_t); i++) {
		mii_t m = plain;
		uint8_t *v = (uint8_t *)&m.face + i;
		if (v == &m.face.eye_turn || v == &m.face.hair_flip) continue;
		if (v >= &m.face.glasses && v <= &m.face.glasses_y) m.face.glasses = 1;
		if (v >= &m.face.mustache && v <= &m.face.mustache_y) m.face.mustache = m.face.beard = 1;
		if (v >= &m.face.mole) m.face.mole = 1;
		character_draw(s, &m, 1);
		memcpy(again, look, sizeof look);
		*v = *v == 1 ? 0 : 1;
		if (v == &m.face.eye) *v = 0x12;
		character_draw(s, &m, 1);
		if (v != &m.face.mouth_color) assert(memcmp(look, again, sizeof look) != 0); // only some mouths have lips
	}
}

static void tap(picker_t *p, bool up)
{
	picker_move(p, up, !up);
	assert(p->selected >= p->top && p->selected < p->top + 7);
	picker_move(p, false, false);
}

static void test_picker(void)
{
	picker_t p;
	picker_init(&p, MII_BAD_DATA); // only "No Mii"
	assert(p.count == 1 && !picker_move(&p, false, true) && !picker_choice(&p, miis));

	picker_init(&p, 100);
	assert(!picker_choice(&p, miis));
	tap(&p, false);
	assert(picker_choice(&p, miis) == &miis[0]);
	tap(&p, true);
	tap(&p, true); // wraps to the end
	assert(p.selected == 100 && picker_choice(&p, miis) == &miis[99]);
	tap(&p, false);
	assert(p.selected == 0 && p.top == 0);

	// holding waits, then runs, then stops at the end
	for (int i = 0; i < 20; i++) picker_move(&p, false, true);
	assert(p.selected == 1);
	for (int i = 0; i < 2000; i++) picker_move(&p, false, true);
	assert(p.selected == 100);
	assert(picker_move(&p, true, false) && p.selected == 99); // reversing acts at once
	assert(!picker_move(&p, true, true));
}

static void save(const char *dir, const char *name)
{
	char path[512];
	if (!dir) return;
	snprintf(path, sizeof path, "%s/%s.yuv", dir, name);
	FILE *f = fopen(path, "wb");
	assert(f);
	fwrite(px, sizeof px, 1, f);
	fclose(f);
}

static void expect_blank(void)
{
	for (int i = 0; i < W / 2 * H; i++) assert(px[i] == COL_BACKGROUND);
}

static void test_screens(const char *dir)
{
	// Made-up people, between them using most of the styles.
	miis[0] = someone("Ada", 6);      miis[0].face.hair = 0x0C; miis[0].face.hair_color = 2; miis[0].face.eye = 4; miis[0].face.mouth = 1; miis[0].face.mouth_color = 2; miis[0].face.feature = 3; miis[0].face.brow = 0;
	miis[1] = someone("Bo", 1);       miis[1].face.hair = 0x24; miis[1].face.skin = 5; miis[1].face.eye = 0x12; miis[1].face.mouth = 0x16; miis[1].height = 120; miis[1].face.shape = 5;
	miis[2] = someone("Captain Q", 11); miis[2].face.hair = 0x39; miis[2].face.hair_color = 4; miis[2].face.beard = 3; miis[2].face.mustache = 1; miis[2].face.beard_color = 4; miis[2].weight = 127;
	miis[3] = someone("Jiggy pq", 3); miis[3].face.hair = 0x31; miis[3].face.hair_color = 7; miis[3].face.glasses = 3; miis[3].height = 10; miis[3].face.eye = 9; miis[3].face.mouth = 0x13;
	miis[4] = someone("WWWWWWWWWW", 4); miis[4].face.hair = 0x36; miis[4].face.skin = 4; miis[4].face.mouth = 0x0E; miis[4].face.nose = 8; miis[4].face.eye_color = 2;
	miis[5] = someone("Mia", 7);      miis[5].face.hair = 0x13; miis[5].face.hair_color = 3; miis[5].face.feature = 1; miis[5].face.eye = 0x17; miis[5].face.eye_color = 4; miis[5].height = 20; miis[5].weight = 30;
	miis[6] = someone("Kit", 5);      miis[6].face.hair = 0x1E; miis[6].face.glasses = 6; miis[6].face.mustache = 3; miis[6].face.beard_color = 1; miis[6].face.shape = 0;
	miis[7] = someone("Rue", 8);      miis[7].face.hair = 0x09; miis[7].face.skin = 2; miis[7].face.eye_color = 5; miis[7].face.mouth = 5; miis[7].face.mouth_color = 1;
	miis[8] = someone("Sam", 0);      miis[8].face.hair = 0x22; miis[8].face.hair_color = 1; miis[8].face.eye = 0x2F; miis[8].face.nose = 0; miis[8].face.mouth = 0x0A;
	miis[9] = someone("Tess", 9);     miis[9].face.hair = 0x2A; miis[9].face.skin = 5; miis[9].face.mole = 1; miis[9].face.mouth = 0x15; miis[9].weight = 0; miis[9].height = 127;
	miis[10] = someone("Uma", 10);    miis[10].face.hair = 0x30; miis[10].face.hair_color = 5; miis[10].face.glasses = 2; miis[10].face.glasses_color = 2; miis[10].face.eye_color = 3; miis[10].face.nose = 2;
	miis[11] = someone("Zed", 2);     miis[11].face.hair = 0x29; miis[11].face.hair_color = 4; miis[11].face.mustache = 2; miis[11].face.beard = 2; miis[11].face.beard_color = 4; miis[11].face.eye = 0x1A; miis[11].face.feature = 10;
	picker_t p;
	picker_init(&p, 12);
	for (int i = 0; i < 1; i++) tap(&p, false);
	picker_draw(&p, c, a, miis, 12, 1);
	save(dir, "picker");
	for (int i = 0; i < 3; i++) tap(&p, false);
	picker_draw(&p, c, a, miis, 12, 0.75f);
	save(dir, "picker_wide");
	picker_init(&p, -102);
	picker_draw(&p, c, a, miis, -102, 1);
	save(dir, "error");

	// text past any edge is cut off, not written outside the canvas
	draw_fill(c, 0, 0, W, H, COL_BACKGROUND);
	draw_text(c, -30, -5, 2, "edge", COL_TEXT);
	draw_text(c, W - 20, H - 9, 2, "edge \xFF", COL_TEXT);

	// erasing removes the character and its name wherever they can go
	static player_t pl;
	draw_fill(c, 0, 0, W, H, COL_BACKGROUND);
	for (int n = 0; n < 1300; n++) {
		if (n % 100 == 0) {
			pl.rx = n % 200 ? 12 : 16;
			pl.ry = 16;
			player_choose(&pl, n == 1200 ? NULL : &miis[n / 100]);
		}
		dot_t d;
		dot_center(&d, a); // dot_follow keeps it where the player may go
		for (int i = 0, x = rand() % 2000 - 680, y = rand() % 1500 - 510; i < 20; i++)
			dot_follow(&d, player_area(&pl, a), x, y);
		player_draw(c, a, &pl, d, COL_POINTER);
		if (n % 20 == 0) // the whole character stays on screen
			for (int x = 0; x < W / 2; x++)
				assert(px[x] == COL_BACKGROUND && px[(H - 1) * W / 2 + x] == COL_BACKGROUND);
		player_erase(c, a, &pl, d);
		if (n % 20 == 0) expect_blank();
	}
	expect_blank();
	// a picture that hangs off any edge is cut off
	player_choose(&pl, &miis[0]);
	for (int i = 0; i < 400; i++)
		sprite_draw(c, (sprite_t){ pl.look, PLAYER_W, PLAYER_H_PX }, rand() % 900 - 130, rand() % 760 - 140);

	draw_fill(c, 0, 0, W, H, COL_BACKGROUND);
	pl.rx = 16;
	for (int i = 0; i < 12; i++) {
		player_choose(&pl, &miis[i]);
		player_draw(c, a, &pl, (dot_t){ 60 + i % 6 * 104, 90 + i / 6 * 180 }, COL_POINTER);
	}
	save(dir, "game");
}

int main(int argc, char **argv)
{
	test_parse();
	test_features();
	test_characters();
	test_picker();
	test_screens(argc > 1 ? argv[1] : NULL);
	puts("mii tests passed");
	return 0;
}
