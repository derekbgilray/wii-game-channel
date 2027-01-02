// Listens to microphone sound for things a game can use. No Wii headers here.
#ifndef SOUND_H
#define SOUND_H
#include <stdbool.h>
#include <stdint.h>

#define SOUND_WINDOW 512
#define SOUND_HISTORY 96

typedef struct {
	// What it heard
	float level;  // loudness in decibels, 0 to about 96
	float quiet;  // the room's own loudness, learned as it goes
	bool loud;    // clearly louder than the room
	int claps;    // total so far
	bool blowing; // blowing into the microphone
	float pitch;  // hummed or sung note in Hz, 0 if there is none
	uint8_t history[SOUND_HISTORY]; // recent levels, oldest at history_at
	int history_at;

	// Workings
	int rate, slow; // slow is how many samples become one for pitch
	int step, step_at, slow_at, slow_sum, filled, steps;
	double energy;
	float window[SOUND_WINDOW];
	int window_at;
	float before[6]; // levels of the last few steps
	int clap_wait, clap_rest, blow_steps, pitch_steps, calm_steps;
	float clap_peak;
} sound_t;

void sound_start(sound_t *s, int rate); // samples per second
void sound_hear(sound_t *s, const int16_t *samples, int count);
// The name of the nearest musical note, such as "A4". out needs 5 bytes.
void sound_note(float pitch, char *out);
#endif
