// The Mii picker: a scrolling list. No Wii headers here.
#ifndef PICKER_H
#define PICKER_H
#include <stdbool.h>
#include "dot.h"
#include "mii.h"

typedef struct {
	int count;    // rows in the list: "No Mii" plus the Miis
	int selected; // 0 is "No Mii", n is the nth Mii
	int top;      // first row on screen
	int held;     // frames the current direction has been held
} picker_t;

void picker_init(picker_t *p, int miis);
// Call once per frame with the buttons held. Returns true if the list must be redrawn.
bool picker_move(picker_t *p, bool up, bool down);
const mii_t *picker_choice(const picker_t *p, const mii_t *miis); // NULL for "No Mii"
// Shows the chosen Mii's character beside the list.
// status is what mii_load returned: a Mii count, or a negative error code.
void picker_draw(const picker_t *p, canvas_t c, area_t a, const mii_t *miis, int status,
                 float squeeze); // see character_draw
#endif
