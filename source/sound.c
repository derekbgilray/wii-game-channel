#include "sound.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Feel settings. Levels are in decibels: 10 more sounds about twice as loud.
#define STEPS_PER_SECOND 100
#define LOUD_OVER   20.0f // above the room's level
#define CLAP_JUMP   18.0f // how suddenly a clap starts
#define CLAP_OVER   25.0f // above the room's level
#define CLAP_FALL   12.0f // how far it must drop...
#define CLAP_STEPS  14    // ...by this many steps later. Shouts do not
#define CLAP_REST   12    // steps before another clap can count
#define BLOW_STEPS  25    // steps of steady rumble that count as blowing
#define PUFF_STEPS  4     // steps of rumble that rule out a clap
#define BLOW_LOW    0.6f  // part of the sound that must be deep rumble
#define PITCH_CLEAR 0.85f // how regular a note must be, up to 1
#define PITCH_LOW   80
#define PITCH_HIGH  1000
#define QUIET_RISE  0.02f // decibels per step that the room's level can creep up

void sound_start(sound_t *s, int rate)
{
	memset(s, 0, sizeof *s);
	s->rate = rate < 8000 ? 8000 : rate;
	s->step = s->rate / STEPS_PER_SECOND;
	s->slow = s->rate / 8000;
}

// The height of a peak at m, and how far to its side the real top is. 0 if it is not one.
static float peak(const float *m, float *shift)
{
	float bend = m[-1] - 2 * m[0] + m[1];
	*shift = 0;
	if (!(m[0] > m[-1] && m[0] >= m[1]))
		return 0;
	if (bend < 0)
		*shift = 0.5f * (m[-1] - m[1]) / bend;
	return m[0] - 0.25f * (m[-1] - m[1]) * *shift;
}

// Finds a repeating pattern, by comparing the sound with itself a little later.
static float find_pitch(const float *x, float rate)
{
	int first = (int)(rate / PITCH_HIGH) - 1, last = (int)(rate / PITCH_LOW) + 1;
	float match[SOUND_WINDOW / 2], best = 0;
	if (first < 2) first = 2;
	if (last > SOUND_WINDOW / 2 - 1) last = SOUND_WINDOW / 2 - 1;
	int n = SOUND_WINDOW - last;
	for (int lag = first; lag <= last; lag++) {
		float same = 0, a = 1e-9f, b = 1e-9f;
		for (int i = 0; i < n; i++) {
			same += x[i] * x[i + lag];
			a += x[i] * x[i];
			b += x[i + lag] * x[i + lag];
		}
		match[lag] = same / sqrtf(a * b);
	}
	// Only count real peaks. Rumble fades away steadily and has none. The true peak is
	// usually between two lags, so its place and height are estimated.
	float shift;
	for (int lag = first + 1; lag < last; lag++)
		best = fmaxf(best, peak(match + lag, &shift));
	if (best < PITCH_CLEAR)
		return 0;
	for (int lag = first + 1; lag < last; lag++)
		if (peak(match + lag, &shift) > best * 0.93f) // the first good one is the true note
			return rate / (lag + shift);
	return 0;
}

// How much of the sound is deep rumble, 0 to 1.
static float find_rumble(const float *x, float rate)
{
	float k = 1 - expf(-6.2832f * 250 / rate), low = 0, lower = 0, deep = 0, all = 1e-9f;
	for (int i = 0; i < SOUND_WINDOW; i++) {
		low += (x[i] - low) * k;
		lower += (low - lower) * k;
		deep += lower * lower;
		all += x[i] * x[i];
	}
	return deep / all;
}

static void find_claps(sound_t *s)
{
	float earlier = 0;
	for (int i = 2; i < 6; i++) // skip the newest two, as a clap can start mid-step
		earlier += s->before[i] / 4;
	if (s->clap_rest > 0)
		s->clap_rest--;
	if (s->clap_wait > 0) {
		if (s->level > s->clap_peak)
			s->clap_peak = s->level;
		if (--s->clap_wait == 0) {
			// The start of a puff is sudden too, but it is a deep rumble.
			if (s->level < s->clap_peak - CLAP_FALL && s->blow_steps < PUFF_STEPS)
				s->claps++;
			s->clap_rest = CLAP_REST;
		}
	} else if (s->clap_rest == 0 && s->steps > 10 && s->level > earlier + CLAP_JUMP &&
	           s->level > s->quiet + CLAP_OVER) {
		s->clap_wait = CLAP_STEPS;
		s->clap_peak = s->level;
	}
}

static void finish_step(sound_t *s)
{
	s->level = (float)(10 * log10(s->energy / s->step + 1e-3) + 6); // 0 is silence, 96 the most
	if (s->level < 0) s->level = 0;
	if (s->steps == 0 || s->level < s->quiet)
		s->quiet = s->level;
	else
		s->quiet += fminf(QUIET_RISE, s->level - s->quiet);
	s->steps++;
	s->loud = s->level > s->quiet + LOUD_OVER;
	find_claps(s);
	memmove(s->before + 1, s->before, sizeof s->before - sizeof *s->before);
	s->before[0] = s->level;
	s->history[s->history_at] = (uint8_t)fminf(s->level, 96);
	s->history_at = (s->history_at + 1) % SOUND_HISTORY;

	float pitch = 0, rumble = 0;
	if (s->loud && s->filled >= SOUND_WINDOW) {
		float x[SOUND_WINDOW], middle = 0, rate = (float)s->rate / s->slow;
		for (int i = 0; i < SOUND_WINDOW; i++) {
			x[i] = s->window[(s->window_at + i) % SOUND_WINDOW];
			middle += x[i] / SOUND_WINDOW;
		}
		for (int i = 0; i < SOUND_WINDOW; i++)
			x[i] -= middle;
		pitch = find_pitch(x, rate);
		rumble = find_rumble(x, rate);
	}
	// A note has to last a few steps, so clicks and claps do not count.
	s->pitch_steps = pitch > 0 ? s->pitch_steps + 1 : 0;
	s->pitch = s->pitch_steps >= 4 ? pitch : 0;
	// Blowing is uneven, so forgive a few odd steps before giving up on it.
	if (rumble > BLOW_LOW && pitch == 0) {
		s->blow_steps++;
		s->calm_steps = 0;
	} else if (++s->calm_steps > 8) {
		s->blow_steps = 0;
	}
	s->blowing = s->blow_steps >= BLOW_STEPS;
}

void sound_hear(sound_t *s, const int16_t *samples, int count)
{
	if (!s->step)
		return; // not started
	for (int i = 0; i < count; i++) {
		s->energy += (double)samples[i] * samples[i];
		s->slow_sum += samples[i];
		if (++s->slow_at == s->slow) {
			s->window[s->window_at] = (float)s->slow_sum / s->slow;
			s->window_at = (s->window_at + 1) % SOUND_WINDOW;
			if (s->filled < SOUND_WINDOW) s->filled++;
			s->slow_at = s->slow_sum = 0;
		}
		if (++s->step_at == s->step) {
			finish_step(s);
			s->step_at = 0;
			s->energy = 0;
		}
	}
}

void sound_note(float pitch, char *out)
{
	static const char *names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
	out[0] = 0;
	if (!(pitch > 20 && pitch < 8000))
		return;
	int n = (int)floorf(12 * log2f(pitch / 440) + 69.5f);
	snprintf(out, 5, "%s%d", names[n % 12], (n / 12 - 1) % 10);
}
