#include "usbcam.h"
#include <string.h>

// The description is a chain of blocks: length, type, then the contents.
enum { CONFIG = 0x02, INTERFACE = 0x04, ENDPOINT = 0x05, VIDEO_BLOCK = 0x24 };
enum { CLASS_AUDIO = 0x01, CLASS_VIDEO = 0x0E, VIDEO_CONTROL = 1, VIDEO_STREAM = 2 };
// Kinds of video block inside a streaming interface.
enum {
	FORMAT_PLAIN = 0x04, FRAME_PLAIN = 0x05, FORMAT_JPEG = 0x06, FRAME_JPEG = 0x07,
	FORMAT_OTHER = 0x10, FRAME_OTHER = 0x11,
};

static uint16_t le16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | (uint32_t)le16(p + 2) << 16; }

static void add_format(cam_info_t *c, const uint8_t *b, cam_kind_t kind)
{
	if (c->formats == CAM_FORMATS)
		return;
	cam_format_t *f = &c->format[c->formats++];
	f->kind = kind;
	f->index = b[3];
	memcpy(f->name, "MJPG", 5);
	if (kind != CAM_JPEG) // a 16-byte ID, whose first 4 bytes are usually letters
		for (int i = 0; i < 4; i++)
			f->name[i] = b[5 + i] >= ' ' && b[5 + i] <= '~' ? (char)b[5 + i] : '?';
}

static void add_size(cam_info_t *c, const uint8_t *b, int interval_at)
{
	if (c->formats == 0)
		return;
	cam_format_t *f = &c->format[c->formats - 1]; // sizes follow their format
	if (f->count == CAM_SIZES)
		return;
	uint32_t interval = le32(b + interval_at); // in units of 100 ns
	uint32_t fps = interval ? (10000000 + interval / 2) / interval : 0;
	f->size[f->count].index = b[3];
	f->size[f->count].w = le16(b + 5);
	f->size[f->count].h = le16(b + 7);
	f->size[f->count].fps = fps > 255 ? 255 : fps;
	f->count++;
}

bool cam_parse(const uint8_t *data, size_t len, cam_info_t *out)
{
	memset(out, 0, sizeof *out);
	if (len < 9 || data[0] < 9 || data[1] != CONFIG)
		return false;
	if (le16(data + 2) < len)
		len = le16(data + 2);
	out->interfaces = data[4];

	uint8_t number = 0, alt = 0, class = 0, sub = 0;
	bool first = true;
	for (size_t at = 0; at < len; at += data[at]) {
		const uint8_t *b = data + at;
		if (len - at < 2 || b[0] < 2 || b[0] > len - at)
			return false;
		int size = b[0];

		if (b[1] == INTERFACE && size >= 9) {
			number = b[2];
			alt = b[3];
			class = b[5];
			sub = b[6];
			if (first)
				out->class = class;
			first = false;
			if (class == CLASS_VIDEO)
				out->standard = true;
		} else if (b[1] == ENDPOINT && size >= 7) {
			int type = b[3] & 3; // 1 is isochronous, 2 is bulk
			bool video = class == CLASS_VIDEO ? sub == VIDEO_STREAM : class != CLASS_AUDIO;
			if (video && (b[2] & 0x80) && (type == 1 || type == 2) && out->pipes < CAM_PIPES) {
				uint16_t max = le16(b + 4); // bits 11 and 12 count extra packets
				out->pipe[out->pipes++] = (cam_pipe_t){
					number, alt, b[2], type == 2, (max & 0x7FF) * (1 + (max >> 11 & 3)),
				};
			}
		} else if (b[1] == VIDEO_BLOCK && class == CLASS_VIDEO && size >= 3) {
			if (sub == VIDEO_CONTROL && b[2] == 1 && size >= 5)
				out->version = le16(b + 3);
			if (sub != VIDEO_STREAM)
				continue;
			if (b[2] == FORMAT_PLAIN && size >= 21) add_format(out, b, CAM_PLAIN);
			if (b[2] == FORMAT_JPEG && size >= 4)   add_format(out, b, CAM_JPEG);
			if (b[2] == FORMAT_OTHER && size >= 21) add_format(out, b, CAM_OTHER_FORMAT);
			if ((b[2] == FRAME_PLAIN || b[2] == FRAME_JPEG) && size >= 25) add_size(out, b, 21);
			if (b[2] == FRAME_OTHER && size >= 21) add_size(out, b, 17);
		}
	}
	return true;
}

const char *cam_verdict(const cam_info_t *c)
{
	if (!c->standard)
		return c->class == 0xFF ? "Uses its own protocol: needs a special driver."
		                        : "This does not look like a webcam.";
	for (int i = 0; i < c->formats; i++)
		if (c->format[i].kind == CAM_PLAIN)
			return "Standard webcam with plain video: good.";
	for (int i = 0; i < c->formats; i++)
		if (c->format[i].kind == CAM_JPEG)
			return "Standard webcam, compressed video: harder.";
	return "Standard webcam, but no format we know.";
}
