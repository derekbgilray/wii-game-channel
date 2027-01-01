// Turns raw motion readings into gestures and turning speeds. No Wii headers here.
#ifndef MOTION_H
#define MOTION_H
#include <stdbool.h>

// What the sensor feels, in g, as seen by someone holding the controller flat and
// facing the TV. At rest that is { 0, 0, 1 }.
typedef struct { float right, forward, up; } vec3_t;

typedef enum {
	GESTURE_NONE,
	SWING_RIGHT, SWING_LEFT, SWING_FORWARD, SWING_BACK, SWING_UP, SWING_DOWN,
	SHAKE,
	TWIST_RIGHT, TWIST_LEFT,
	GESTURE_COUNT
} gesture_t;

#define TWIST_FRAMES 15

typedef struct {
	vec3_t gravity;
	bool started, moving, shaken;
	int axis, first, last; // swing axis, and its first and latest direction
	int flips, calm;
	float roll[TWIST_FRAMES];
	int roll_at, roll_count;
} motion_t; // start from all zeros

// Call once per frame. Returns a gesture on the frame it is recognized.
gesture_t motion_update(motion_t *m, vec3_t g);
const char *gesture_name(gesture_t g);

// MotionPlus. Its zero point drifts, so it is measured whenever the remote is still.
typedef struct { int pitch, roll, yaw; bool slow_pitch, slow_roll, slow_yaw; } gyro_raw_t;
typedef struct {
	float zero[3], sum[3];
	int low[3], high[3], count;
	bool ready;
} gyro_t; // start from all zeros

// Fills degrees per second (pitch, roll, yaw). Returns false until calibrated.
bool gyro_update(gyro_t *s, gyro_raw_t raw, float out[3]);
#endif
