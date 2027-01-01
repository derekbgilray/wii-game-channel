// Runs on a PC: make test. Every Mii here is made up.
// With a folder name as an argument, it also saves pictures of the screens there.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/mii.h"
#include "../source/picker.h"
#include "../source/player.h"
#include "../source/text.h"

#define W 640
#define H 480
static uint32_t px[W / 2 * H];
static const canvas_t c = { px, W, W, H };
static const area_t a = { W, H, 32 };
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
	static const char *names[] = { "Ada", "Bo", "Captain Q", "Jiggy pq", "WWWWWWWWWW", "Mia",
	                               "Kit", "Rue", "Sam", "Tess", "Uma", "Zed" };
	for (int i = 0; i < 12; i++) {
		strcpy(miis[i].name, names[i]);
		miis[i].color = i;
	}
	picker_t p;
	picker_init(&p, 12);
	for (int i = 0; i < 5; i++) tap(&p, false);
	picker_draw(&p, c, a, miis, 12);
	save(dir, "picker");
	picker_init(&p, -102);
	picker_draw(&p, c, a, miis, -102);
	save(dir, "error");

	// text past any edge is cut off, not written outside the canvas
	draw_fill(c, 0, 0, W, H, COL_BACKGROUND);
	draw_text(c, -30, -5, 2, "edge", COL_TEXT);
	draw_text(c, W - 20, H - 9, 2, "edge \xFF", COL_TEXT);

	// erasing removes the dot, outline and name wherever the dot can go
	draw_fill(c, 0, 0, W, H, COL_BACKGROUND);
	for (int n = 0; n < 2000; n++) {
		dot_t d = { 32 + rand() % ((W - 64) * 4) / 4.0f, 32 + rand() % ((H - 64) * 4) / 4.0f };
		player_t pl = { n & 1 ? 12 : 16, 16, n % 13 == 12 ? NULL : &miis[n % 13] };
		player_draw(c, a, pl, d, COL_POINTER);
		player_erase(c, a, pl, d);
		if (n % 20 == 0) expect_blank();
	}
	expect_blank();

	// every color, including at the corners
	draw_text(c, 32, 32, 1, "POINT", COL_TEXT);
	for (int i = 0; i < 12; i++)
		player_draw(c, a, (player_t){ 16, 16, &miis[i] },
		            (dot_t){ 32 + i % 4 * 192, 120 + i / 4 * 164 }, COL_POINTER);
	save(dir, "game");
	draw_fill(c, 0, 0, W, H, COL_BACKGROUND);
	for (int i = 0; i < 95; i++)
		draw_text(c, 40 + i % 16 * 34, 60 + i / 16 * 50, 2, (char[]){ ' ' + i, 0 }, COL_TEXT);
	save(dir, "font");
}

int main(int argc, char **argv)
{
	test_parse();
	test_picker();
	test_screens(argc > 1 ? argv[1] : NULL);
	puts("mii tests passed");
	return 0;
}
