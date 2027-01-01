// Turns the console's Mii file into names and colors. No Wii headers here.
#ifndef MII_H
#define MII_H
#include <stddef.h>
#include <stdint.h>

#define MII_SLOTS     100
#define MII_SLOT_SIZE 74
#define MII_DB_SIZE   (4 + MII_SLOTS * MII_SLOT_SIZE) // the part of the file we need
#define MII_BAD_DATA  (-1000)
#define MII_COLORS    12

typedef struct {
	char name[11]; // plain ASCII, up to 10 letters
	uint8_t color; // favorite color, 0..11
} mii_t;

// Fills out[] and returns how many Miis were found, or MII_BAD_DATA.
int mii_parse(const uint8_t *db, size_t len, mii_t *out, int max);
uint32_t mii_color(int color); // as a framebuffer word, see canvas_t
#endif
