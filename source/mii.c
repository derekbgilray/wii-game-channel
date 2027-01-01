#include "mii.h"
#include <string.h>

// File layout: "RNOD", then 100 slots. An unused slot is all zeros.
// Slot bytes 0-1: flags and birthday, with the favorite color in bits 1-4.
// Slot bytes 2-21: the name, 10 big-endian UTF-16 letters, zero padded.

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

int mii_parse(const uint8_t *db, size_t len, mii_t *out, int max)
{
	if (len < MII_DB_SIZE || memcmp(db, "RNOD", 4) != 0)
		return MII_BAD_DATA;

	int count = 0;
	for (int slot = 0; slot < MII_SLOTS && count < max; slot++) {
		const uint8_t *m = db + 4 + slot * MII_SLOT_SIZE;
		mii_t mii = { .color = (m[1] >> 1) & 15 };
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
