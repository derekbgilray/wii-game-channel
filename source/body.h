// Finds jumping, ducking and side steps for one or two people in webcam pictures.
// No Wii headers here.
//
// 1. Everyone stays out of view while it learns the empty room.
// 2. Each person stands still, arms down, while it learns their shape.
// 3. From then on it reports their moves.
// The camera must not move. With two people, each stays in their own half.
#ifndef BODY_H
#define BODY_H
#include <stdbool.h>
#include <stdint.h>

#define BODY_W 160
#define BODY_H_PX 120
#define BODY_PLAYERS 2

typedef struct {
	bool present; // someone is in this part of the picture
	bool ready;   // their shape is known, so the values below mean something
	float x;      // where they are, -1 (left) to 1 (right) of their part
	int step;     // -1 left, 0 middle, 1 right of where they started
	bool jump, duck; // true for as long as it lasts
	bool jumped;  // true only on the frame a jump starts
} body_move_t;

typedef struct {
	int players;
	int learned; // pictures of the empty room so far
	uint16_t sum[BODY_W * BODY_H_PX];
	uint8_t room[BODY_W * BODY_H_PX], mask[BODY_W * BODY_H_PX];
	struct {
		body_move_t move;
		int steady, missing, airborne;
		float home_x, width, height, shoulders; // how they look standing
		float last_x, last_shoulders;
	} who[BODY_PLAYERS];
} body_t;

void body_start(body_t *b, int players); // also forgets the room
// Call once per picture: brightness only, BODY_W x BODY_H_PX.
void body_update(body_t *b, const uint8_t *picture);
bool body_room_learned(const body_t *b);

// Shrinks a plain webcam picture (YUY2) to the size body_update needs. It also flips
// it like a mirror, so a step to the right is a step to the right on the TV.
void body_shrink(const uint8_t *yuy2, int w, int h, uint8_t *picture);
#endif
