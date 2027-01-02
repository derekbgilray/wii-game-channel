#include "lab.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "text.h"

#define LINE 20 // pixels per line of small text

static const uint32_t light_color[4] = { COL_POINTER, COL_TILT, COL_TEXT, COL_DIM };

typedef struct { canvas_t c; int left, right, bottom; } view_t;

void lab_page(lab_t *l, int step)
{
	l->page = (page_t)((l->page + PAGE_COUNT + step) % PAGE_COUNT);
}

static void watch(lab_gestures_t *s, vec3_t g)
{
	gesture_t found = motion_update(&s->motion, g);
	if (found) {
		s->last = found;
		s->count++;
	}
	float size = sqrtf(g.right * g.right + g.forward * g.forward + g.up * g.up);
	if (size > s->peak)
		s->peak = size;
}

void lab_update(lab_t *l, const lab_input_t *in)
{
	for (int i = 0; i < LAB_REMOTES; i++) {
		const lab_remote_t *r = &in->remote[i];
		// Show whichever controller is being pressed.
		if (r->on && r->held && !(in->remote[l->shown].on && in->remote[l->shown].held))
			l->shown = i;
		if (r->on)
			watch(&l->remote[i], r->g);
		else
			memset(&l->remote[i], 0, sizeof l->remote[i]);

		if (r->on && r->ext == EXT_NUNCHUK)
			watch(&l->ext[i], r->ext_g);
		else
			memset(&l->ext[i], 0, sizeof l->ext[i]);

		if (r->on && r->ext == EXT_MOTIONPLUS) {
			l->turn_ready[i] = gyro_update(&l->gyro[i], r->gyro, l->turn[i]);
		} else {
			memset(&l->gyro[i], 0, sizeof l->gyro[i]);
			l->turn_ready[i] = false;
		}
	}
	for (int i = 0; i < LAB_PADS; i++)
		if (in->pad[i].on && in->pad[i].held &&
		    !(in->pad[l->shown_pad].on && in->pad[l->shown_pad].held))
			l->shown_pad = i;
	// With nothing pressed yet, show the first one connected.
	for (int i = 0; i < LAB_REMOTES && !in->remote[l->shown].on; i++)
		if (in->remote[i].on) l->shown = i;
	for (int i = 0; i < LAB_PADS && !in->pad[l->shown_pad].on; i++)
		if (in->pad[i].on) l->shown_pad = i;
}

static float clamp(float v, float lo, float hi)
{
	return !(v > lo) ? lo : v > hi ? hi : v; // also turns "not a number" into lo
}

// Text that stops at the right margin.
static void say(view_t v, int x, int y, const char *s, uint32_t color)
{
	char line[64];
	int room = (v.right - x) / TEXT_W(1);
	if (room <= 0 || y + TEXT_H_PX(1) > v.bottom) return;
	snprintf(line, sizeof line < (size_t)room + 1 ? sizeof line : (size_t)room + 1, "%s", s);
	draw_text(v.c, x, y, 1, line, color);
}

// A labeled bar. Values from -max to max grow from the middle, or from the left if one_way.
static void bar(view_t v, int y, const char *name, float value, float max, bool one_way, const char *unit)
{
	int x = v.left + 9 * TEXT_W(1), w = 280;
	float f = clamp(value / max, one_way ? 0 : -1, 1);
	int from = one_way ? x : x + w / 2, to = from + (int)(f * (one_way ? w : w / 2));
	say(v, v.left, y, name, COL_TEXT);
	draw_fill(v.c, x, y, x + w, y + 14, COL_SELECTED);
	draw_fill(v.c, from < to ? from : to, y, from < to ? to : from, y + 14, COL_POINTER);
	if (!one_way)
		draw_fill(v.c, x + w / 2, y, x + w / 2 + 2, y + 14, COL_TEXT);
	char line[32];
	snprintf(line, sizeof line, "%.*f%s", max < 10 ? 2 : 0, clamp(value, -9999, 9999), unit);
	say(v, x + w + 12, y, line, COL_TEXT);
}

static void stick(view_t v, int x, int y, const char *name, stick_t s)
{
	char line[32];
	draw_fill(v.c, x, y, x + 88, y + 88, COL_SELECTED);
	draw_fill(v.c, x + 43, y + 4, x + 45, y + 84, COL_BACKGROUND);
	draw_fill(v.c, x + 4, y + 43, x + 84, y + 45, COL_BACKGROUND);
	draw_dot(v.c, x + 44 + clamp(s.x, -1, 1) * 36, y + 44 - clamp(s.y, -1, 1) * 36, 6, 6, COL_POINTER);
	say(v, x + 100, y + 4, name, COL_TEXT);
	snprintf(line, sizeof line, "x %.2f", clamp(s.x, -9, 9));
	say(v, x + 100, y + 30, line, COL_TEXT);
	snprintf(line, sizeof line, "y %.2f", clamp(s.y, -9, 9));
	say(v, x + 100, y + 50, line, COL_TEXT);
}

// Every button on the controller, lit while held. Returns the y below them.
static int buttons(view_t v, int y, const button_t *list, uint32_t held)
{
	int x = v.left;
	for (; list && list->name; list++) {
		int w = text_width(list->name, 1) + 10;
		if (x + w > v.right) {
			x = v.left;
			y += 26;
		}
		bool lit = held & list->mask;
		draw_fill(v.c, x, y, x + w, y + 22, lit ? COL_POINTER : COL_SELECTED);
		draw_text(v.c, x + 6, y + 4, 1, list->name, lit ? COL_BACKGROUND : COL_TEXT);
		x += w + 8;
	}
	return y + 34;
}

static int motion(view_t v, int y, vec3_t g, const lab_gestures_t *s)
{
	char line[64];
	bar(v, y, "Right", g.right, 3, false, " g");
	bar(v, y + LINE, "Forward", g.forward, 3, false, " g");
	bar(v, y + 2 * LINE, "Up", g.up, 3, false, " g");
	snprintf(line, sizeof line, "Gesture: %s (%d)  Peak %.1f g", gesture_name(s->last), s->count,
	         clamp(s->peak, 0, 99));
	say(v, v.left, y + 3 * LINE + 6, line, COL_POINTER);
	return y + 4 * LINE + 16;
}

static void page_remote(view_t v, int y, const lab_t *l, const lab_remote_t *r)
{
	char line[64];
	y = buttons(v, y, r->buttons, r->held);
	y = motion(v, y, r->g, &l->remote[l->shown]);
	bar(v, y, "Roll", atan2f(-r->g.right, r->g.up) * 57.29578f, 180, false, " deg");
	bar(v, y + LINE, "Pitch", atan2f(-r->g.forward, r->g.up) * 57.29578f, 180, false, " deg");
	y += 2 * LINE + 10;
	if (r->pointing) {
		snprintf(line, sizeof line, "Pointer %.0f, %.0f   %.1f m away", clamp(r->x, 0, 9999),
		         clamp(r->y, 0, 9999), clamp(r->meters, 0, 99));
		say(v, v.left, y, line, COL_TEXT);
		int px = (int)clamp(r->x, 0, v.c.w), py = (int)clamp(r->y, 0, v.c.h);
		draw_fill(v.c, px - 12, py - 1, px + 12, py + 1, COL_TILT);
		draw_fill(v.c, px - 1, py - 12, px + 1, py + 12, COL_TILT);
	} else {
		say(v, v.left, y, "Pointer: not seeing the sensor bar", COL_DIM);
	}
	snprintf(line, sizeof line, "Battery about %d%%", r->battery);
	say(v, v.left, y + LINE, line, COL_TEXT);
	say(v, v.left, y + 2 * LINE + 10, "Hold B: rumble   2: speaker beep", COL_POINTER);
}

static void page_extension(view_t v, int y, const lab_t *l, const lab_input_t *in)
{
	const lab_remote_t *r = &in->remote[l->shown];
	if (r->on && r->ext == EXT_NUNCHUK) {
		say(v, v.left, y, "Nunchuk", COL_POINTER);
		y = buttons(v, y + LINE + 4, r->ext_buttons, r->held);
		stick(v, v.left, y, "Stick", r->left);
		y = motion(v, y + 100, r->ext_g, &l->ext[l->shown]);
	} else if (r->on && r->ext == EXT_CLASSIC) {
		say(v, v.left, y, "Classic Controller", COL_POINTER);
		y = buttons(v, y + LINE + 4, r->ext_buttons, r->held);
		stick(v, v.left, y, "Left", r->left);
		stick(v, v.left + 288, y, "Right", r->right);
		bar(v, y + 100, "L", r->trigger_l, 1, true, "");
		bar(v, y + 100 + LINE, "R", r->trigger_r, 1, true, "");
		y += 100 + 2 * LINE + 10;
	} else {
		say(v, v.left, y, r->ext == EXT_OTHER ? "Something unknown is plugged in."
		                                       : "Plug in a Nunchuk or Classic Controller.", COL_TEXT);
		y += 2 * LINE;
	}
	if (!in->board.on)
		return;
	const float *kg = in->board.kg;
	char line[64];
	float total = kg[0] + kg[1] + kg[2] + kg[3];
	snprintf(line, sizeof line, "Balance Board %.1f kg", clamp(total, 0, 999));
	say(v, v.left, y, line, COL_POINTER);
	// Leaning means little until someone is standing on it.
	bool used = total > 5;
	bar(v, y + LINE, "Lean R", used ? (kg[1] + kg[3] - kg[0] - kg[2]) / total : 0, 1, false, "");
	bar(v, y + 2 * LINE, "Lean fwd", used ? (kg[0] + kg[1] - kg[2] - kg[3]) / total : 0, 1, false, "");
}

static void page_gamecube(view_t v, int y, const lab_t *l, const lab_input_t *in)
{
	const lab_pad_t *p = &in->pad[l->shown_pad];
	if (!p->on) {
		say(v, v.left, y, "Plug in a GameCube controller.", COL_TEXT);
		say(v, v.left, y + LINE, "Newer Wiis and the Wii Mini have no ports for it.", COL_DIM);
		return;
	}
	char line[64];
	snprintf(line, sizeof line, "Controller in port %d", l->shown_pad + 1);
	say(v, v.left, y, line, COL_POINTER);
	y = buttons(v, y + LINE + 4, p->buttons, p->held);
	stick(v, v.left, y, "Stick", p->stick);
	stick(v, v.left + 288, y, "C stick", p->c);
	bar(v, y + 100, "L", p->trigger_l, 1, true, "");
	bar(v, y + 100 + LINE, "R", p->trigger_r, 1, true, "");
	say(v, v.left, y + 100 + 2 * LINE + 10, "Hold B on it: rumble", COL_POINTER);
}

static void page_lights(view_t v, int y, const lab_remote_t *r)
{
	int w = 352, h = 264, tx = v.left + w + 16;
	draw_fill(v.c, v.left, y, v.left + w, y + h, COL_SELECTED);
	for (int i = 0; i < 4; i++) {
		char line[32];
		if (r->light[i].on) {
			float x = v.left + clamp(r->light[i].x, 0, 1023) / 1024 * w;
			float ly = y + clamp(r->light[i].y, 0, 767) / 768 * h;
			float size = 4 + clamp(r->light[i].size, 0, 15) / 2;
			draw_dot(v.c, x, ly, size, size, light_color[i]);
			snprintf(line, sizeof line, "%d: %d,%d", i + 1, r->light[i].x, r->light[i].y);
		} else {
			snprintf(line, sizeof line, "%d: -", i + 1);
		}
		say(v, tx, y + i * 2 * LINE, line, light_color[i]);
	}
	say(v, v.left, y + h + 10, "What the remote's camera sees. Try the sensor", COL_TEXT);
	say(v, v.left, y + h + 10 + LINE, "bar, or infrared lights that you hold.", COL_TEXT);
}

static void page_motionplus(view_t v, int y, const lab_t *l, const lab_remote_t *r)
{
	if (r->ext != EXT_MOTIONPLUS) {
		say(v, v.left, y, "Looking for MotionPlus...", COL_TEXT);
		say(v, v.left, y + LINE, "It needs the add-on, or a Wii Remote Plus.", COL_DIM);
		say(v, v.left, y + 2 * LINE, "Unplug any Nunchuk first.", COL_DIM);
		return;
	}
	if (!l->turn_ready[l->shown]) {
		say(v, v.left, y, "Put the remote down for a second to calibrate.", COL_POINTER);
		return;
	}
	const float *t = l->turn[l->shown];
	bar(v, y, "Pitch", t[0], 500, false, " deg/s");
	bar(v, y + LINE, "Roll", t[1], 500, false, " deg/s");
	bar(v, y + 2 * LINE, "Yaw", t[2], 500, false, " deg/s");
	say(v, v.left, y + 4 * LINE, "Yaw is turning left and right.", COL_TEXT);
	say(v, v.left, y + 5 * LINE, "These should rest near 0 when it is still.", COL_TEXT);
}

static void page_everyone(view_t v, int y, const lab_input_t *in)
{
	static const char *ext[] = { "", "+ Nunchuk", "+ Classic", "+ MotionPlus", "+ unknown" };
	char line[64];
	for (int i = 0; i < LAB_REMOTES; i++, y += LINE + 6) {
		const lab_remote_t *r = &in->remote[i];
		snprintf(line, sizeof line, "Wii Remote %d: %s %s", i + 1, r->on ? "on" : "-", r->on ? ext[r->ext] : "");
		say(v, v.left, y, line, !r->on ? COL_DIM : r->held ? COL_POINTER : COL_TEXT);
	}
	say(v, v.left, y, in->board.on ? "Balance Board: on" : "Balance Board: -", in->board.on ? COL_TEXT : COL_DIM);
	y += LINE + 6;
	for (int i = 0; i < LAB_PADS; i++, y += LINE + 6) {
		const lab_pad_t *p = &in->pad[i];
		snprintf(line, sizeof line, "GameCube port %d: %s", i + 1, p->on ? "on" : "-");
		say(v, v.left, y, line, !p->on ? COL_DIM : p->held ? COL_POINTER : COL_TEXT);
	}
	say(v, v.left, y + 10, "A line turns yellow while a button is held.", COL_TEXT);
}

// Adds a word to a line, starting a new line when it is full.
static void flow(view_t v, int *x, int *y, int indent, const char *word, uint32_t color)
{
	int w = text_width(word, 1);
	if (*x + w > v.right) {
		*x = v.left + indent;
		*y += LINE;
	}
	say(v, *x, *y, word, color);
	*x += w + TEXT_W(1);
}

static void page_usb_device(view_t v, int y, const lab_input_t *in)
{
	const cam_info_t *c = &in->cam;
	char line[64];
	int n = in->usb_open - 1;
	snprintf(line, sizeof line, "Device %d: vendor %04X  product %04X", in->usb_open, in->usb[n].vendor,
	         in->usb[n].product);
	say(v, v.left, y, line, COL_POINTER);
	y += LINE;
	if (in->usb_error) {
		snprintf(line, sizeof line, "Could not read it (error %d).", in->usb_error);
		say(v, v.left, y, line, COL_TEXT);
		return;
	}
	say(v, v.left, y, cam_verdict(c), COL_TEXT);
	y += LINE;
	snprintf(line, sizeof line, "Class %02X  UVC %X.%02X  Parts %d  USB %s", c->class, c->version >> 8,
	         c->version & 255, c->interfaces, in->usb_slow ? "1 (slow)" : "2");
	say(v, v.left, y, line, COL_TEXT);
	y += LINE + 6;

	for (int i = 0; i < c->formats; i++) {
		const cam_format_t *f = &c->format[i];
		int x = v.left;
		snprintf(line, sizeof line, "%s:", f->name);
		flow(v, &x, &y, 24, line, COL_POINTER);
		for (int k = 0; k < f->count; k++) {
			snprintf(line, sizeof line, "%dx%d@%d", f->size[k].w, f->size[k].h, f->size[k].fps);
			flow(v, &x, &y, 24, line, COL_TEXT);
		}
		y += LINE;
	}
	y += 6;
	int x = v.left;
	flow(v, &x, &y, 24, c->pipes ? "Ways to send:" : "No way to send video found.", COL_POINTER);
	for (int i = 0; i < c->pipes; i++) {
		const cam_pipe_t *p = &c->pipe[i];
		snprintf(line, sizeof line, "%s%d.%d/%02X:%d", p->bulk ? "bulk" : "iso", p->interface, p->alt,
		         p->address, p->bytes);
		flow(v, &x, &y, 24, line, COL_TEXT);
	}
}

static void page_usb(view_t v, int y, const lab_input_t *in)
{
	char line[64];
	if (in->usb_count < 0) {
		snprintf(line, sizeof line, "Could not list USB devices (error %d).", in->usb_count);
		say(v, v.left, y, line, COL_TEXT);
		return;
	}
	int count = in->usb_count < LAB_USB_MAX ? in->usb_count : LAB_USB_MAX;
	if (count)
		say(v, v.left, v.bottom - TEXT_H_PX(1) - LINE, in->usb_open ? "1: next device" : "1: look closer",
		    COL_POINTER);
	if (in->usb_open > 0 && in->usb_open <= count) {
		v.bottom -= 2 * LINE; // leave room for the help lines
		page_usb_device(v, y, in);
		return;
	}
	snprintf(line, sizeof line, "USB devices found: %d", in->usb_count);
	say(v, v.left, y, line, COL_POINTER);
	y += LINE + 6;
	for (int i = 0; i < count; i++, y += LINE) {
		snprintf(line, sizeof line, "%d: vendor %04X  product %04X", i + 1, in->usb[i].vendor, in->usb[i].product);
		say(v, v.left, y, line, COL_TEXT);
	}
	y += LINE;
	say(v, v.left, y, "Plug in the webcam. If a new line appears, the", COL_TEXT);
	say(v, v.left, y + LINE, "Wii can see it. Then press 1 and take a photo.", COL_TEXT);
	say(v, v.left, y + 2 * LINE, "One device may take up several lines.", COL_DIM);
}

static void page_sound(view_t v, int y, const lab_input_t *in)
{
	const lab_mic_t *m = &in->mic;
	const sound_t *s = &m->sound;
	char line[64], note[5];
	if (m->state == MIC_NONE) {
		say(v, v.left, y, "Plug in a USB microphone.", COL_TEXT);
		say(v, v.left, y + LINE, "Rock Band and Guitar Hero ones should work.", COL_DIM);
		return;
	}
	if (m->state == MIC_ERROR) {
		snprintf(line, sizeof line, "Microphone stopped (error %d).", m->error);
		say(v, v.left, y, line, COL_TEXT);
		if (m->vendor) {
			snprintf(line, sizeof line, "Vendor %04X  product %04X", m->vendor, m->product);
			say(v, v.left, y + LINE, line, COL_TEXT);
		}
		say(v, v.left, y + 2 * LINE, "Unplug it and plug it in again.", COL_TEXT);
		return;
	}
	bar(v, y, "Loudness", s->level, 96, true, " dB");
	bar(v, y + LINE, "Room", s->quiet, 96, true, " dB");
	y += 2 * LINE + 8;

	// The last second or so, newest on the right.
	int h = 96;
	draw_fill(v.c, v.left, y, v.left + SOUND_HISTORY * 6, y + h, COL_SELECTED);
	for (int i = 0; i < SOUND_HISTORY; i++) {
		int level = s->history[(s->history_at + i) % SOUND_HISTORY];
		level = level > h ? h : level;
		draw_fill(v.c, v.left + i * 6, y + h - level, v.left + i * 6 + 4, y + h, COL_TILT);
	}
	y += h + 12;

	say(v, v.left, y, s->loud ? "Loud: yes" : "Loud: no", s->loud ? COL_POINTER : COL_DIM);
	say(v, v.left + 192, y, s->blowing ? "Blowing: yes" : "Blowing: no", s->blowing ? COL_POINTER : COL_DIM);
	snprintf(line, sizeof line, "Claps: %d", s->claps);
	say(v, v.left + 408, y, line, COL_TEXT);
	y += LINE + 8;
	sound_note(s->pitch, note);
	if (s->pitch > 0)
		snprintf(line, sizeof line, "Note: %s, %.0f Hz", note, clamp(s->pitch, 0, 9999));
	else
		snprintf(line, sizeof line, "Note: none. Try humming.");
	say(v, v.left, y, line, s->pitch > 0 ? COL_POINTER : COL_DIM);
	snprintf(line, sizeof line, "%04X:%04X  %d Hz  %d heard  %d lost", m->vendor, m->product, m->rate, m->packets, m->lost);
	say(v, v.left, y + 2 * LINE, line, COL_DIM);
}

void lab_draw(const lab_t *l, const lab_input_t *in, canvas_t c, area_t a)
{
	static const char *titles[PAGE_COUNT] = {
		"Wii Remote", "Plugged in", "GameCube", "Lights", "MotionPlus", "Everyone", "USB", "Sound",
	};
	view_t v = { c, a.margin, a.w - a.margin, a.h - a.margin };
	const lab_remote_t *r = &in->remote[l->shown];
	int y = a.margin + 46;
	char line[32];

	draw_fill(c, 0, 0, c.w, c.h, COL_BACKGROUND);
	draw_text(c, v.left, a.margin, 2, titles[l->page], COL_TEXT);
	snprintf(line, sizeof line, "%d/%d", l->page + 1, PAGE_COUNT);
	draw_text(c, v.right - text_width(line, 1), a.margin, 1, line, COL_TEXT);

	bool one_remote = l->page == PAGE_REMOTE || l->page == PAGE_LIGHTS || l->page == PAGE_MOTIONPLUS;
	if (one_remote || l->page == PAGE_EXTENSION) {
		snprintf(line, sizeof line, "Remote %d", l->shown + 1);
		draw_text(c, v.right - text_width(line, 1), a.margin + LINE, 1, line, COL_DIM);
	}
	if (one_remote && !r->on)
		say(v, v.left, y, "Press a button on a Wii Remote.", COL_TEXT);
	else switch (l->page) {
		case PAGE_REMOTE:     page_remote(v, y, l, r); break;
		case PAGE_EXTENSION:  page_extension(v, y, l, in); break;
		case PAGE_GAMECUBE:   page_gamecube(v, y, l, in); break;
		case PAGE_LIGHTS:     page_lights(v, y, r); break;
		case PAGE_MOTIONPLUS: page_motionplus(v, y, l, r); break;
		case PAGE_EVERYONE:   page_everyone(v, y, in); break;
		case PAGE_USB:        page_usb(v, y, in); break;
		default:              page_sound(v, y, in); break;
	}
	say(v, v.left, v.bottom - TEXT_H_PX(1), "-/+: change page   HOME: back to Miis", COL_DIM);
}
