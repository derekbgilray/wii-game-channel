// Turns the console's Mii file into names, colors and features. No Wii headers here.
#ifndef MII_H
#define MII_H
#include <stddef.h>
#include <stdint.h>

#define MII_SLOTS     100
#define MII_SLOT_SIZE 74
#define MII_DB_SIZE   (4 + MII_SLOTS * MII_SLOT_SIZE) // the part of the file we need
#define MII_BAD_DATA  (-1000)
#define MII_COLORS    12

// The choices made in the Mii Channel, as it numbers them. Sizes, positions and turns
// are steps: a higher y is lower on the face, and a higher x is further apart.
typedef struct {
	uint8_t shape, skin, feature; // feature is freckles, rosy cheeks and so on
	uint8_t hair, hair_color, hair_flip;
	uint8_t brow, brow_turn, brow_color, brow_size, brow_y, brow_x;
	uint8_t eye, eye_turn /* not drawn yet */, eye_y, eye_color, eye_size, eye_x;
	uint8_t nose, nose_size, nose_y;
	uint8_t mouth, mouth_color, mouth_size, mouth_y;
	uint8_t glasses, glasses_color, glasses_size, glasses_y;
	uint8_t mustache, beard, beard_color, mustache_size, mustache_y;
	uint8_t mole, mole_size, mole_y, mole_x;
} mii_face_t;

typedef struct {
	char name[11]; // plain ASCII, up to 10 letters
	uint8_t color; // favorite color, 0..11
	uint8_t height, weight; // 0..127
	mii_face_t face; // always within the range the Mii Channel allows
} mii_t;

// Fills out[] and returns how many Miis were found, or MII_BAD_DATA.
int mii_parse(const uint8_t *db, size_t len, mii_t *out, int max);
uint32_t mii_color(int color); // as a framebuffer word, see canvas_t
#endif
