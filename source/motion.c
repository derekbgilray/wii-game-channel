#include "motion.h"
#include <math.h>

// Feel settings. Change these to taste.
#define SWING_START  1.8f  // total g that counts as the start of a swing
#define MOVE_G       1.0f  // g beyond gravity that counts as moving one way
#define CALM_G       0.5f  // g beyond gravity that counts as settled
#define CALM_FRAMES  6     // frames settled before a swing is reported
#define SHAKE_FLIPS  3     // direction changes that make it a shake
#define TWIST_DEG    60.0f // turn within TWIST_FRAMES that counts as a twist

#define GYRO_FRAMES  60    // still frames needed to find the zero point
#define GYRO_STILL   80    // raw wobble allowed while still
#define GYRO_SLOW    (595.0f / 8192.0f) // degrees per second per raw step
#define GYRO_FAST    (GYRO_SLOW * 2000.0f / 440.0f)

static int watch_twist(motion_t *m, vec3_t g, float size)
{
	// Roll means nothing mid-swing, or with the controller pointing straight up or down.
	if (m->moving || size < 0.7f || size > 1.4f || hypotf(g.right, g.up) < 0.5f) {
		m->roll_count = 0;
		return 0;
	}
	float roll = atan2f(-g.right, g.up) * 57.29578f;
	if (m->roll_count == TWIST_FRAMES) {
		float turn = roll - m->roll[m->roll_at]; // the oldest one
		if (turn > 180) turn -= 360;
		if (turn < -180) turn += 360;
		if (fabsf(turn) > TWIST_DEG) {
			m->roll_count = 0; // start over, so one twist reports once
			return turn > 0 ? 1 : -1;
		}
	} else {
		m->roll_count++;
	}
	m->roll[m->roll_at] = roll;
	m->roll_at = (m->roll_at + 1) % TWIST_FRAMES;
	return 0;
}

gesture_t motion_update(motion_t *m, vec3_t g)
{
	float size = sqrtf(g.right * g.right + g.forward * g.forward + g.up * g.up);
	if (!isfinite(size))
		return GESTURE_NONE;
	if (!m->started) {
		m->gravity = g;
		m->started = true;
	}
	// Close to 1 g means the hand is not pushing much, so this is mostly gravity.
	if (fabsf(size - 1) < 0.2f) {
		m->gravity.right += (g.right - m->gravity.right) * 0.2f;
		m->gravity.forward += (g.forward - m->gravity.forward) * 0.2f;
		m->gravity.up += (g.up - m->gravity.up) * 0.2f;
	}
	float d[3] = { g.right - m->gravity.right, g.forward - m->gravity.forward, g.up - m->gravity.up };
	int big = fabsf(d[1]) > fabsf(d[0]) ? 1 : 0;
	if (fabsf(d[2]) > fabsf(d[big])) big = 2;

	int twist = watch_twist(m, g, size);
	if (twist)
		return twist > 0 ? TWIST_RIGHT : TWIST_LEFT;

	if (!m->moving) {
		if (size < SWING_START || fabsf(d[big]) < MOVE_G)
			return GESTURE_NONE;
		m->moving = true;
		m->shaken = false;
		m->axis = big;
		m->first = m->last = d[big] > 0 ? 1 : -1;
		m->flips = m->calm = 0;
		return GESTURE_NONE;
	}

	float along = d[m->axis];
	if (fabsf(along) > MOVE_G && (along > 0) != (m->last > 0)) {
		m->last = -m->last;
		if (++m->flips == SHAKE_FLIPS) {
			m->shaken = true;
			return SHAKE;
		}
	}
	m->calm = fabsf(d[big]) < CALM_G ? m->calm + 1 : 0;
	// If the controller settled at a new angle, gravity itself has moved.
	if (fabsf(size - 1) < 0.2f && m->calm == 0 && fabsf(d[big]) < MOVE_G)
		m->gravity = g;
	if (m->calm < CALM_FRAMES)
		return GESTURE_NONE;
	m->moving = false;
	if (m->shaken)
		return GESTURE_NONE; // already reported
	return (gesture_t)(SWING_RIGHT + m->axis * 2 + (m->first < 0));
}

const char *gesture_name(gesture_t g)
{
	static const char *names[GESTURE_COUNT] = {
		"none yet", "swing right", "swing left", "swing forward", "swing back",
		"swing up", "swing down", "shake", "twist right", "twist left",
	};
	return g >= 0 && g < GESTURE_COUNT ? names[g] : "?";
}

bool gyro_update(gyro_t *s, gyro_raw_t raw, float out[3])
{
	int v[3] = { raw.pitch, raw.roll, raw.yaw };
	bool slow[3] = { raw.slow_pitch, raw.slow_roll, raw.slow_yaw };

	bool still = slow[0] && slow[1] && slow[2];
	for (int i = 0; i < 3; i++) {
		if (s->count == 0) {
			s->low[i] = s->high[i] = v[i];
			s->sum[i] = 0;
		}
		if (v[i] < s->low[i]) s->low[i] = v[i];
		if (v[i] > s->high[i]) s->high[i] = v[i];
		s->sum[i] += v[i];
		if (s->high[i] - s->low[i] > GYRO_STILL)
			still = false;
	}
	s->count = still ? s->count + 1 : 0;
	if (s->count == GYRO_FRAMES) {
		for (int i = 0; i < 3; i++)
			s->zero[i] = s->sum[i] / GYRO_FRAMES;
		s->ready = true;
		s->count = 0;
	}
	for (int i = 0; i < 3; i++)
		out[i] = s->ready ? (v[i] - s->zero[i]) * (slow[i] ? GYRO_SLOW : GYRO_FAST) : 0;
	return s->ready;
}
