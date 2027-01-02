// Runs on a PC: make test. Microphone descriptions, and listening to made-up sounds.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/sound.h"
#include "../source/usbmic.h"

// Laid out like a typical game microphone: five rates, one channel, 16 bits.
static const uint8_t game_mic[] = {
	9,2, 101-4,0, 2,1,0,0x80,50,
	9,4, 0,0,0, 1,1,0, 0,
	9,0x24,1, 0,1, 9,0, 1,1,
	9,4, 1,0,0, 1,2,0, 0,
	9,4, 1,1,1, 1,2,0, 0,
	7,0x24,1, 10,0, 1,0,
	23,0x24,2, 1, 1,2,16, 5, 0x40,0x1F,0, 0x11,0x2B,0, 0x22,0x56,0, 0x44,0xAC,0, 0x80,0xBB,0,
	9,5, 0x84, 0x0D, 0x60,0, 1, 0,0,
	7,0x25,1, 1, 2, 1,0,
	6,0x24,9, 0,0,0, // something we do not know
};

static void test_description(void)
{
	mic_info_t m;
	uint8_t d[sizeof game_mic];
	memcpy(d, game_mic, sizeof d);
	d[2] = sizeof d;
	assert(mic_parse(d, sizeof d, &m));
	assert(m.config == 1 && m.interface == 1 && m.alt == 1 && m.address == 0x84 && m.packet == 96);
	assert(m.channels == 1 && m.bytes == 2 && m.rate == 22050 && m.set_rate);

	for (size_t len = 0; len < sizeof d; len++) { // cut short or damaged, it never reads outside
		uint8_t *copy = malloc(len + 1);
		memcpy(copy, d, len);
		mic_parse(copy, len, &m);
		free(copy);
	}
	for (int n = 0; n < 20000; n++) {
		uint8_t *copy = malloc(sizeof d);
		memcpy(copy, d, sizeof d);
		for (int i = 0; i < 6; i++) copy[rand() % sizeof d] = rand();
		if (mic_parse(copy, sizeof d, &m))
			assert(m.rate >= 8000 && m.packet <= 1023 && m.channels && m.bytes >= 2);
		free(copy);
	}

	// speakers send the other way, so they are not a microphone
	memcpy(d, game_mic, sizeof d);
	d[2] = sizeof d;
	for (size_t i = 0; i + 1 < sizeof d; i++) if (d[i] == 5 && d[i + 1] == 0x84) d[i + 1] = 0x04;
	assert(!mic_parse(d, sizeof d, &m));

	// two channels of 24 bits: keep the left one's top 16 bits
	m = (mic_info_t){ .channels = 2, .bytes = 3 };
	const uint8_t raw[] = { 9, 0x34, 0x12, 1, 2, 3, 9, 0x00, 0x80, 1, 2, 3, 7, 7 };
	int16_t out[4];
	assert(mic_samples(&m, raw, sizeof raw, out, 4) == 2 && out[0] == 0x1234 && out[1] == -32768);

	// how full a packet is, with and without an honest answer from the Wii
	uint8_t box[96];
	m = (mic_info_t){ .channels = 1, .bytes = 2, .packet = 96 };
	memset(box, MIC_BLANK, sizeof box);
	assert(mic_filled(&m, box, 96) == 0 && mic_filled(&m, box, 36960) == 0 && mic_filled(&m, box, 0) == 0);
	memset(box, 0, 44);
	assert(mic_filled(&m, box, 44) == 44 && mic_filled(&m, box, 96) == 44 && mic_filled(&m, box, 36960) == 44);
	box[43] = MIC_BLANK; // half a sample may look blank by chance
	assert(mic_filled(&m, box, 96) == 44 && mic_filled(&m, box, 21) == 20);
}

static sound_t s;
static int rate;
static double angle;
static float deep;

static float noise(void) { return rand() / (float)RAND_MAX * 2 - 1; }
static void hear(float v)
{
	v += noise() * 60; // the room is never silent
	int16_t x = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
	sound_hear(&s, &x, 1);
}
static void begin(int r) { rate = r; sound_start(&s, r); angle = deep = 0; for (int i = 0; i < r; i++) hear(0); }
static void hush(float seconds) { for (int i = 0; i < seconds * rate; i++) hear(0); }

static void clap(void)
{
	for (int i = 0; i < rate / 5; i++) {
		float t = (float)i / rate;
		hear(noise() * 20000 * fminf(t / 0.002f, 1) * expf(-t / 0.015f));
	}
}

static void hum(float hz, float seconds, float size) // a voice, with overtones
{
	for (int i = 0; i < seconds * rate; i++) {
		angle += 6.283185307 * hz / rate;
		hear(size * (0.5f * sin(angle) + 0.35f * sin(2 * angle) + 0.2f * sin(3 * angle)) * fminf(i / (0.05f * rate), 1));
	}
}

static void blow(float seconds)
{
	float k = 1 - expf(-6.2832f * 120 / rate);
	static float a;
	for (int i = 0; i < seconds * rate; i++) {
		a += (noise() - a) * k;
		deep += (a - deep) * k;
		hear(deep * 60000 * sqrtf(rate / 8000.0f) + noise() * 300);
	}
}

static void test_listening(int r)
{
	begin(r);
	assert(!s.loud && !s.claps && !s.blowing && s.pitch == 0 && s.level > 10 && s.level < 50);

	for (int i = 0; i < 5; i++) { clap(); hush(0.15f); }
	assert(s.claps == 5 && !s.blowing && s.pitch == 0);

	static const float notes[] = { 98, 147, 220, 330, 440, 659, 880 };
	for (int i = 0; i < 7; i++) {
		hush(0.2f);
		hum(notes[i], 0.5f, 8000);
		if (!(fabsf(s.pitch / notes[i] - 1) < 0.02f && s.loud && !s.blowing))
			fprintf(stderr, "%d Hz: wanted %g, heard %g, loud %d, blowing %d\n", r, notes[i], s.pitch, s.loud, s.blowing);
		assert(fabsf(s.pitch / notes[i] - 1) < 0.02f && s.loud && !s.blowing);
	}
	hush(0.3f);
	assert(s.claps == 5 && s.pitch == 0 && !s.loud); // singing is not clapping

	blow(0.8f);
	assert(s.blowing && s.claps == 5);
	hush(0.3f);
	assert(!s.blowing);

	hum(300, 1, 25000); // a shout is loud, and is not a clap
	assert(s.loud && s.claps == 5);

	for (int i = 0; i < r / 2; i++) hear(noise() * 8000); // hiss is none of these
	assert(s.loud && !s.blowing && s.pitch == 0);
}

int main(void)
{
	char note[5];
	test_description();
	sound_hear(&s, (int16_t[]){ 1, 2 }, 2); // ignored until started
	static const int rates[] = { 8000, 11025, 16000, 22050, 44100, 48000 };
	for (int i = 0; i < 6; i++) test_listening(rates[i]);
	sound_note(440, note); assert(!strcmp(note, "A4"));
	sound_note(261.6f, note); assert(!strcmp(note, "C4"));
	sound_note(0, note); assert(!note[0]);
	sound_note(NAN, note); assert(!note[0]);
	puts("sound tests passed");
	return 0;
}
