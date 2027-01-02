// Works out how a standard USB microphone sends sound. No Wii headers here.
#ifndef USBMIC_H
#define USBMIC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
	uint8_t config, interface, alt, address; // what to switch on, and where to listen
	uint16_t packet;  // most bytes it sends at a time
	uint8_t channels, bytes; // bytes per sample, for one channel
	int rate;         // samples per second we picked
	bool set_rate;    // it has to be told the rate
} mic_info_t;

// data is the device's full configuration descriptor. Returns false if it has no
// microphone we can use.
bool mic_parse(const uint8_t *data, size_t len, mic_info_t *out);
// Turns one packet into samples, keeping only the first channel. Returns how many.
int mic_samples(const mic_info_t *m, const uint8_t *data, int len, int16_t *out, int max);
#endif
