#include "usbmic.h"
#include <string.h>

// The description is a chain of blocks: length, type, then the contents.
enum { CONFIG = 0x02, INTERFACE = 0x04, ENDPOINT = 0x05, AUDIO_BLOCK = 0x24, AUDIO_ENDPOINT = 0x25 };
enum { CLASS_AUDIO = 0x01, AUDIO_STREAM = 2, FORMAT_BLOCK = 2 };
#define WANT_RATE 16000 // plenty for loudness, claps and humming

static int le24(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16; }

// The lowest rate that is still good enough, or the highest there is.
static bool better(int rate, int best)
{
	if (best == 0) return true;
	return best >= WANT_RATE ? rate >= WANT_RATE && rate < best : rate > best;
}

static int pick_rate(const uint8_t *b, int size)
{
	int count = b[7], best = 0;
	if (count == 0) { // any rate from a lowest to a highest
		if (size < 14) return 0;
		int low = le24(b + 8), high = le24(b + 11);
		return WANT_RATE < low ? low : WANT_RATE > high ? high : WANT_RATE;
	}
	for (int i = 0; i < count && 8 + i * 3 + 3 <= size; i++)
		if (better(le24(b + 8 + i * 3), best))
			best = le24(b + 8 + i * 3);
	return best;
}

static bool usable(const mic_info_t *m)
{
	return m->address && m->packet && m->packet <= 1023 && m->channels >= 1 && m->channels <= 8 &&
	       m->bytes >= 2 && m->bytes <= 4 && m->rate >= 8000 && m->rate <= 96000;
}

bool mic_parse(const uint8_t *data, size_t len, mic_info_t *out)
{
	mic_info_t now = { 0 };
	bool found = false, audio = false;
	memset(out, 0, sizeof *out);
	if (len < 9 || data[0] < 9 || data[1] != CONFIG)
		return false;
	if ((size_t)(data[2] | data[3] << 8) < len)
		len = data[2] | data[3] << 8;

	for (size_t at = 0; at <= len; at += data[at]) {
		const uint8_t *b = data + at;
		int size = at < len ? b[0] : 0;
		if (at < len && (size < 2 || (size_t)size > len - at))
			return false;
		if (at == len || b[1] == INTERFACE) {
			// The one before is complete. Fewer channels means less to carry.
			if (usable(&now) && (!found || now.channels < out->channels)) {
				*out = now;
				found = true;
			}
			if (at == len)
				break;
			memset(&now, 0, sizeof now);
			audio = size >= 9 && b[5] == CLASS_AUDIO && b[6] == AUDIO_STREAM;
			now.config = data[5];
			now.interface = b[2];
			now.alt = size >= 9 ? b[3] : 0;
		} else if (audio && b[1] == AUDIO_BLOCK && size >= 8 && b[2] == FORMAT_BLOCK && b[3] == 1) {
			now.channels = b[4];
			now.bytes = b[5];
			now.rate = pick_rate(b, size);
		} else if (audio && b[1] == ENDPOINT && size >= 7 && (b[2] & 0x80) && (b[3] & 3) == 1) {
			now.address = b[2];
			now.packet = b[4] | b[5] << 8;
		} else if (audio && b[1] == AUDIO_ENDPOINT && size >= 4 && b[2] == 1) {
			now.set_rate = b[3] & 1;
		}
	}
	return found;
}

int mic_filled(const mic_info_t *m, const uint8_t *data, int reported)
{
	int step = m->channels * m->bytes, len = m->packet;
	if (step <= 0)
		return 0;
	if (reported >= 0 && reported < len)
		len = reported;
	for (len -= len % step; len > 0; len -= step)
		for (int i = len - step; i < len; i++)
			if (data[i] != MIC_BLANK)
				return len;
	return 0;
}

int mic_samples(const mic_info_t *m, const uint8_t *data, int len, int16_t *out, int max)
{
	int step = m->channels * m->bytes, count = 0;
	for (int at = 0; step > 0 && at + step <= len && count < max; at += step) {
		const uint8_t *top = data + at + m->bytes - 2; // the top 16 bits, low byte first
		out[count++] = (int16_t)(top[0] | top[1] << 8);
	}
	return count;
}
