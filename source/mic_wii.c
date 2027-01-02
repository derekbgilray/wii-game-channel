#include "mic_wii.h"
#include <string.h>
#include "usb_wii.h"
#include "usbmic.h"

// Sound arrives in packets, one each millisecond. Several requests of a few packets
// each are always waiting, so nothing is lost while a frame is drawn.
#define REQUESTS 8
#define PACKETS  8
#define MAX_PACKET 1024
#define SET_CURRENT 0x01 // "use this value", from the USB audio standard
#define RATE_SETTING 0x0100

typedef struct {
	u8 data[PACKETS * MAX_PACKET] ATTRIBUTE_ALIGN(32);
	u16 sizes[32] ATTRIBUTE_ALIGN(32); // alone in its memory block
	volatile bool waiting;
	volatile s32 result;
} request_t;

static request_t requests[REQUESTS] ATTRIBUTE_ALIGN(32);
static mic_info_t info;
static s32 device = -1;
static bool opened;
static int next; // the request that will finish first
static int failures;

// Runs as an interrupt, so it only leaves a note for mic_update.
static s32 finished(s32 result, void *which)
{
	request_t *r = which;
	r->result = result;
	r->waiting = false;
	return 0;
}

static s32 ask(request_t *r)
{
	memset(r->data, MIC_BLANK, PACKETS * info.packet);
	for (int i = 0; i < PACKETS; i++)
		r->sizes[i] = info.packet;
	r->waiting = true;
	s32 ret = USB_ReadIsoMsgAsync(device, info.address, PACKETS, r->sizes, r->data, finished, r);
	if (ret < 0)
		r->waiting = false;
	return ret;
}

static bool any_waiting(void)
{
	for (int i = 0; i < REQUESTS; i++)
		if (requests[i].waiting)
			return true;
	return false;
}

static void fail(lab_mic_t *mic, s32 error)
{
	mic_stop(mic);
	mic->state = MIC_ERROR;
	mic->error = error;
}

static s32 switch_on(void)
{
	static u8 rate[32] ATTRIBUTE_ALIGN(32);
	u8 config = 0;
	if (USB_GetConfiguration(device, &config) < 0 || config == 0) // usually done already
		USB_SetConfiguration(device, info.config);
	s32 ret = usb_switch(device, info.interface, info.alt);
	if (ret < 0)
		return ret;
	if (info.set_rate) {
		rate[0] = info.rate & 255;
		rate[1] = info.rate >> 8 & 255;
		rate[2] = info.rate >> 16;
		// Many microphones have one fixed rate and refuse this, which is fine.
		USB_WriteCtrlMsg(device, USB_REQTYPE_ENDPOINT_SET, SET_CURRENT, RATE_SETTING, info.address, 3, rate);
	}
	return 0;
}

void mic_start(lab_mic_t *mic, const usb_device_entry *list, int count)
{
	static u8 data[4096] ATTRIBUTE_ALIGN(32);
	mic_stop(mic);
	memset(mic, 0, sizeof *mic);
	if (any_waiting())
		return fail(mic, LAB_MIC_BUSY);

	for (int i = 0; i < count; i++) {
		s32 len = usb_describe(&list[i], data, sizeof data);
		if (len < 0 || !mic_parse(data, len, &info))
			continue;
		mic->vendor = list[i].vid;
		mic->product = list[i].pid;
		mic->rate = info.rate;
		s32 ret = usb_open_part(list, count, &list[i], info.interface, &device);
		if (ret < 0)
			return fail(mic, ret);
		opened = true;
		ret = switch_on();
		next = failures = 0;
		for (int k = 0; k < REQUESTS && ret >= 0; k++)
			ret = ask(&requests[k]);
		if (ret < 0)
			return fail(mic, ret);
		sound_start(&mic->sound, info.rate);
		mic->state = MIC_ON;
		return;
	}
}

void mic_update(lab_mic_t *mic)
{
	static s16 samples[MAX_PACKET / 2];
	if (mic->state != MIC_ON)
		return;
	for (int n = 0; n < REQUESTS && !requests[next].waiting; n++) {
		request_t *r = &requests[next];
		if (r->result < 0) {
			mic->lost += PACKETS;
			if (++failures > 3 * REQUESTS) // unplugged, most likely
				return fail(mic, r->result);
		} else {
			failures = 0;
			for (int i = 0; i < PACKETS; i++) {
				// Each packet has its own place, however full it is.
				const u8 *data = r->data + i * info.packet;
				int len = mic_filled(&info, data, r->sizes[i]);
				if (!len) {
					mic->lost++;
					continue;
				}
				mic->packets++;
				int got = mic_samples(&info, data, len, samples, MAX_PACKET / 2);
				sound_hear(&mic->sound, samples, got);
			}
		}
		next = (next + 1) % REQUESTS;
		s32 ret = ask(r);
		if (ret < 0)
			return fail(mic, ret);
	}
}

void mic_stop(lab_mic_t *mic)
{
	if (!opened)
		return;
	// Without new requests it runs dry by itself, in well under a tenth of a second.
	for (int i = 0; i < 12 && any_waiting(); i++)
		VIDEO_WaitVSync();
	usb_switch(device, info.interface, 0); // tells it to stop sending
	USB_CloseDevice(&device);
	opened = false;
	mic->state = MIC_NONE;
}
