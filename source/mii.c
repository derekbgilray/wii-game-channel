#include "mii.h"
#include <string.h>

// File layout: "RNOD", then 100 slots. An unused slot is all zeros.
// Slot bytes 0-1: flags and birthday, with the favorite color in bits 1-4.
// Slot bytes 2-21: the name, 10 big-endian UTF-16 letters, zero padded.
// Slot bytes 22-23: height and weight. Bytes 32-53: the features, packed as bits.

uint32_t mii_color(int color)
{
	static const uint32_t words[MII_COLORS] = {
		0x5F665FCCu, // red
		0x924492B7u, // orange
		0xBF2FBF9Au, // yellow
		0x9C469C68u, // light green
		0x5474545Bu, // green
		0x52BD5266u, // blue
		0x91A8914Eu, // light blue
		0x958395B6u, // pink
		0x5FA75F95u, // purple
		0x576B5794u, // brown
		0xDC80DC80u, // white
		0x28802880u, // black
	};
	return words[color >= 0 && color < MII_COLORS ? color : 0];
}

// Our font is ASCII only, so drop accents and show anything else as '?'.
static char to_ascii(unsigned u)
{
	static const char latin[] = // U+00C0 to U+00FF
		"AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTs"
		"aaaaaaaceeeeiiiidnooooo/ouuuuyty";
	if (u >= 0xFF01 && u <= 0xFF5E) // full-width letters
		u -= 0xFEE0;
	if (u >= 0x20 && u <= 0x7E)
		return (char)u;
	if (u >= 0xC0 && u <= 0xFF)
		return latin[u - 0xC0];
	if (u == 0x2018 || u == 0x2019)
		return '\'';
	if (u == 0xA0 || u == 0x3000)
		return ' ';
	return '?';
}

// Reads count bits, where bit 0 is the top bit of the slot's first byte. Damaged
// values above max become max, so drawing never has to check.
static uint8_t bits(const uint8_t *slot, int byte, int bit, int count, int max)
{
	int v = 0;
	for (int at = byte * 8 + bit; count > 0; count--, at++)
		v = v << 1 | (slot[at / 8] >> (7 - at % 8) & 1);
	return v > max ? max : v;
}

static mii_face_t read_face(const uint8_t *m)
{
	return (mii_face_t){
		.shape = bits(m, 0x20, 0, 3, 7), .skin = bits(m, 0x20, 3, 3, 5), .feature = bits(m, 0x20, 6, 4, 11),
		.hair = bits(m, 0x22, 0, 7, 71), .hair_color = bits(m, 0x22, 7, 3, 7), .hair_flip = bits(m, 0x22, 10, 1, 1),
		.brow = bits(m, 0x24, 0, 5, 23), .brow_turn = bits(m, 0x24, 6, 4, 11),
		.brow_color = bits(m, 0x24, 16, 3, 7), .brow_size = bits(m, 0x24, 19, 4, 8),
		.brow_y = bits(m, 0x24, 23, 5, 18), .brow_x = bits(m, 0x24, 28, 4, 12),
		.eye = bits(m, 0x28, 0, 6, 47), .eye_turn = bits(m, 0x28, 8, 3, 7), .eye_y = bits(m, 0x28, 11, 5, 18),
		.eye_color = bits(m, 0x28, 16, 3, 5), .eye_size = bits(m, 0x28, 20, 3, 7), .eye_x = bits(m, 0x28, 23, 4, 12),
		.nose = bits(m, 0x2C, 0, 4, 11), .nose_size = bits(m, 0x2C, 4, 4, 8), .nose_y = bits(m, 0x2C, 8, 5, 18),
		.mouth = bits(m, 0x2E, 0, 5, 23), .mouth_color = bits(m, 0x2E, 5, 2, 2),
		.mouth_size = bits(m, 0x2E, 7, 4, 8), .mouth_y = bits(m, 0x2E, 11, 5, 18),
		.glasses = bits(m, 0x30, 0, 4, 8), .glasses_color = bits(m, 0x30, 4, 3, 5),
		.glasses_size = bits(m, 0x30, 8, 3, 7), .glasses_y = bits(m, 0x30, 11, 5, 20),
		.mustache = bits(m, 0x32, 0, 2, 3), .beard = bits(m, 0x32, 2, 2, 3), .beard_color = bits(m, 0x32, 4, 3, 7),
		.mustache_size = bits(m, 0x32, 7, 4, 8), .mustache_y = bits(m, 0x32, 11, 5, 16),
		.mole = bits(m, 0x34, 0, 1, 1), .mole_size = bits(m, 0x34, 1, 4, 8),
		.mole_y = bits(m, 0x34, 5, 5, 30), .mole_x = bits(m, 0x34, 10, 5, 16),
	};
}

int mii_parse(const uint8_t *db, size_t len, mii_t *out, int max)
{
	if (len < MII_DB_SIZE || memcmp(db, "RNOD", 4) != 0)
		return MII_BAD_DATA;

	int count = 0;
	for (int slot = 0; slot < MII_SLOTS && count < max; slot++) {
		const uint8_t *m = db + 4 + slot * MII_SLOT_SIZE;
		mii_t mii = { .color = (m[1] >> 1) & 15, .height = bits(m, 22, 1, 7, 127),
		              .weight = bits(m, 23, 1, 7, 127), .face = read_face(m) };
		for (int i = 0; i < 10; i++) {
			unsigned u = m[2 + i * 2] << 8 | m[3 + i * 2];
			if (u == 0)
				break;
			mii.name[i] = to_ascii(u);
		}
		// Skips unused slots, and damaged ones with an impossible color.
		if (mii.name[0] && mii.color < MII_COLORS)
			out[count++] = mii;
	}
	return count;
}
