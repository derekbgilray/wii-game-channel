#include "lab_wii.h"
#include <math.h>
#include <string.h>
#include <ogc/usb.h>
#include <wiiuse/wpad.h>
#include "lab.h"

#define BEEP_SAMPLES 1600 // about a quarter of a second

static const button_t remote_buttons[] = {
	{ WPAD_BUTTON_A, "A" }, { WPAD_BUTTON_B, "B" }, { WPAD_BUTTON_1, "1" }, { WPAD_BUTTON_2, "2" },
	{ WPAD_BUTTON_MINUS, "-" }, { WPAD_BUTTON_PLUS, "+" }, { WPAD_BUTTON_UP, "Up" },
	{ WPAD_BUTTON_DOWN, "Down" }, { WPAD_BUTTON_LEFT, "Left" }, { WPAD_BUTTON_RIGHT, "Right" }, { 0, NULL },
};
static const button_t nunchuk_buttons[] = {
	{ WPAD_NUNCHUK_BUTTON_C, "C" }, { WPAD_NUNCHUK_BUTTON_Z, "Z" }, { 0, NULL },
};
static const button_t classic_buttons[] = {
	{ WPAD_CLASSIC_BUTTON_A, "A" }, { WPAD_CLASSIC_BUTTON_B, "B" }, { WPAD_CLASSIC_BUTTON_X, "X" },
	{ WPAD_CLASSIC_BUTTON_Y, "Y" }, { WPAD_CLASSIC_BUTTON_FULL_L, "L" }, { WPAD_CLASSIC_BUTTON_FULL_R, "R" },
	{ WPAD_CLASSIC_BUTTON_ZL, "ZL" }, { WPAD_CLASSIC_BUTTON_ZR, "ZR" }, { WPAD_CLASSIC_BUTTON_MINUS, "-" },
	{ WPAD_CLASSIC_BUTTON_HOME, "HOME" }, { WPAD_CLASSIC_BUTTON_PLUS, "+" }, { WPAD_CLASSIC_BUTTON_UP, "Up" },
	{ WPAD_CLASSIC_BUTTON_DOWN, "Down" }, { WPAD_CLASSIC_BUTTON_LEFT, "Left" },
	{ WPAD_CLASSIC_BUTTON_RIGHT, "Right" }, { 0, NULL },
};
static const button_t gamecube_buttons[] = {
	{ PAD_BUTTON_A, "A" }, { PAD_BUTTON_B, "B" }, { PAD_BUTTON_X, "X" }, { PAD_BUTTON_Y, "Y" },
	{ PAD_TRIGGER_L, "L" }, { PAD_TRIGGER_R, "R" }, { PAD_TRIGGER_Z, "Z" }, { PAD_BUTTON_START, "Start" },
	{ PAD_BUTTON_UP, "Up" }, { PAD_BUTTON_DOWN, "Down" }, { PAD_BUTTON_LEFT, "Left" },
	{ PAD_BUTTON_RIGHT, "Right" }, { 0, NULL },
};

// The sensors count left, back and up as positive.
// If a direction reads backwards on the Wii, flip its sign here.
static vec3_t to_vec(gforce_t g)
{
	return (vec3_t){ -g.x, -g.y, g.z };
}

static stick_t to_stick(const joystick_t *js)
{
	float turn = js->ang * (float)M_PI / 180.0f;
	return (stick_t){ js->mag * sinf(turn), js->mag * cosf(turn) };
}

static void read_remote(int chan, lab_remote_t *r)
{
	u32 type;
	if (WPAD_Probe(chan, &type) != WPAD_ERR_NONE)
		return;
	const WPADData *d = WPAD_Data(chan);
	r->on = true;
	r->held = d->btns_h;
	r->buttons = remote_buttons;
	r->battery = d->battery_level >= 200 ? 100 : d->battery_level / 2; // 200 is full
	r->g = to_vec(d->gforce);
	r->pointing = d->ir.valid;
	r->x = d->ir.x;
	r->y = d->ir.y;
	r->meters = d->ir.z;
	for (int i = 0; i < 4; i++) {
		r->light[i].on = d->ir.dot[i].visible;
		r->light[i].x = d->ir.dot[i].rx;
		r->light[i].y = d->ir.dot[i].ry;
		r->light[i].size = d->ir.dot[i].size;
	}

	const expansion_t *e = &d->exp;
	switch (e->type) {
	case EXP_NONE:
		break;
	case EXP_NUNCHUK:
		r->ext = EXT_NUNCHUK;
		r->ext_buttons = nunchuk_buttons;
		r->left = to_stick(&e->nunchuk.js);
		r->ext_g = to_vec(e->nunchuk.gforce);
		break;
	case EXP_CLASSIC:
		r->ext = EXT_CLASSIC;
		r->ext_buttons = classic_buttons;
		r->left = to_stick(&e->classic.ljs);
		r->right = to_stick(&e->classic.rjs);
		r->trigger_l = e->classic.l_shoulder;
		r->trigger_r = e->classic.r_shoulder;
		break;
	case EXP_MOTION_PLUS:
		r->ext = EXT_MOTIONPLUS;
		r->gyro = (gyro_raw_t){ e->mp.rx, e->mp.ry, e->mp.rz,
		                        e->mp.status & 1, e->mp.status & 4, e->mp.status & 2 };
		break;
	default:
		r->ext = EXT_OTHER;
		break;
	}
}

static void read_all(lab_input_t *in, u32 pads)
{
	for (int i = 0; i < LAB_REMOTES; i++) {
		in->remote[i] = (lab_remote_t){ 0 };
		read_remote(i, &in->remote[i]);
	}
	for (int i = 0; i < LAB_PADS; i++) {
		in->pad[i] = (lab_pad_t){ 0 };
		if (pads & (1 << i))
			in->pad[i] = (lab_pad_t){
				true, PAD_ButtonsHeld(i), gamecube_buttons,
				// A GameCube stick reaches about 100, and a trigger about 200.
				{ PAD_StickX(i) / 100.0f, PAD_StickY(i) / 100.0f },
				{ PAD_SubStickX(i) / 100.0f, PAD_SubStickY(i) / 100.0f },
				PAD_TriggerL(i) / 200.0f, PAD_TriggerR(i) / 200.0f,
			};
	}
	u32 type;
	in->board.on = WPAD_Probe(WPAD_BALANCE_BOARD, &type) == WPAD_ERR_NONE && type == WPAD_EXP_WIIBOARD;
	if (in->board.on) {
		const wii_board_t *wb = &WPAD_Data(WPAD_BALANCE_BOARD)->exp.wb;
		in->board.kg[0] = wb->tl;
		in->board.kg[1] = wb->tr;
		in->board.kg[2] = wb->bl;
		in->board.kg[3] = wb->br;
	}
}

static usb_device_entry found[LAB_USB_MAX];

static void list_usb(lab_input_t *in)
{
	usb_device_entry now[LAB_USB_MAX];
	u8 count = 0;
	memset(now, 0, sizeof now);
	s32 ret = USB_GetDeviceList(now, LAB_USB_MAX, 0, &count);
	in->usb_count = ret < 0 ? ret : count > LAB_USB_MAX ? LAB_USB_MAX : count;
	if (memcmp(now, found, sizeof now) != 0)
		in->usb_open = 0; // something was plugged in or out
	memcpy(found, now, sizeof now);
	for (int i = 0; i < in->usb_count; i++) {
		in->usb[i].vendor = found[i].vid;
		in->usb[i].product = found[i].pid;
	}
}

// Asks a device to describe itself. This only reads: no setting on it is changed.
static s32 describe_usb(const usb_device_entry *dev, cam_info_t *cam)
{
	static u8 data[4096] ATTRIBUTE_ALIGN(32);
	const u8 read = USB_CTRLTYPE_DIR_DEVICE2HOST | USB_CTRLTYPE_TYPE_STANDARD | USB_CTRLTYPE_REC_DEVICE;
	s32 fd;
	memset(cam, 0, sizeof *cam);
	memset(data, 0, sizeof data);
	s32 ret = USB_OpenDevice(dev->device_id, dev->vid, dev->pid, &fd);
	if (ret < 0)
		return ret;
	// The first 9 bytes say how long the whole description is.
	ret = USB_ReadCtrlMsg(fd, read, USB_REQ_GETDESCRIPTOR, USB_DT_CONFIG << 8, 0, USB_DT_CONFIG_SIZE, data);
	if (ret >= 0) {
		u32 len = data[2] | data[3] << 8;
		if (len > sizeof data)
			len = sizeof data;
		if (len >= USB_DT_CONFIG_SIZE)
			ret = USB_ReadCtrlMsg(fd, read, USB_REQ_GETDESCRIPTOR, USB_DT_CONFIG << 8, 0, len, data);
		if (ret >= 0)
			ret = cam_parse(data, len, cam) ? 0 : LAB_USB_DAMAGED;
	}
	USB_CloseDevice(&fd);
	return ret;
}

static void next_usb(lab_input_t *in)
{
	if (in->usb_count <= 0)
		return;
	in->usb_open = (in->usb_open + 1) % (in->usb_count + 1); // after the last, the list
	if (in->usb_open) {
		const usb_device_entry *dev = &found[in->usb_open - 1];
		in->usb_slow = dev->device_id == 0; // only the old USB driver gives no ID
		in->usb_error = describe_usb(dev, &in->cam);
	}
}

// The speaker takes a moment to switch on, so the beep waits for it.
static void beep(int chan, bool pressed)
{
	static u8 sound[BEEP_SAMPLES / 2] ATTRIBUTE_ALIGN(32);
	static bool made;
	static int waiting[LAB_REMOTES];
	if (!made) {
		static s16 wave[BEEP_SAMPLES];
		WPADEncStatus state;
		for (int i = 0; i < BEEP_SAMPLES; i++)
			wave[i] = i / 6 % 2 ? 8000 : -8000;
		memset(&state, 0, sizeof state);
		WPAD_EncodeData(&state, WPAD_ENC_FIRST, wave, BEEP_SAMPLES, sound);
		made = true;
	}
	if (pressed) {
		WPAD_ControlSpeaker(chan, 1);
		waiting[chan] = 120;
	}
	if (waiting[chan] > 0) {
		waiting[chan]--;
		if (WPAD_IsSpeakerEnabled(chan) == WPAD_ERR_NONE) {
			WPAD_SendStreamData(chan, sound, sizeof sound);
			waiting[chan] = 0;
		}
	}
}

// MotionPlus takes the Nunchuk's place, so it is only on while its page is open.
static void switch_motionplus(const lab_input_t *in, bool want)
{
	for (int i = 0; i < LAB_REMOTES; i++) {
		const lab_remote_t *r = &in->remote[i];
		if (r->on && want != (r->ext == EXT_MOTIONPLUS) && (want ? r->ext == EXT_NONE : true))
			WPAD_SetMotionPlus(i, want);
	}
}

void lab_run(GXRModeObj *rmode, void *xfb[2], int *back, area_t area)
{
	static lab_t lab;
	static lab_input_t in;
	bool remote_rumble[LAB_REMOTES] = { false }, pad_rumble[LAB_PADS] = { false };
	memset(&lab, 0, sizeof lab);
	memset(&in, 0, sizeof in);
	memset(found, 0, sizeof found);
	s32 usb = USB_Initialize();
	u32 frame = 0;

	while (SYS_MainLoop()) {
		WPAD_ScanPads();
		u32 pads = PAD_ScanPads();
		u32 down = 0;
		for (int i = 0; i < LAB_REMOTES; i++)
			down |= WPAD_ButtonsDown(i);
		if (down & WPAD_BUTTON_HOME)
			break;
		if (down & WPAD_BUTTON_PLUS)
			lab_page(&lab, 1);
		if (down & WPAD_BUTTON_MINUS)
			lab_page(&lab, -1);

		read_all(&in, pads);
		if (frame % 60 == 0) {
			if (usb < 0)
				in.usb_count = usb;
			else if (lab.page == PAGE_USB)
				list_usb(&in);
			switch_motionplus(&in, lab.page == PAGE_MOTIONPLUS);
		}
		frame++;
		if (lab.page == PAGE_USB && usb >= 0 && (down & WPAD_BUTTON_1))
			next_usb(&in);
		lab_update(&lab, &in);

		for (int i = 0; i < LAB_REMOTES; i++) {
			bool want = lab.page == PAGE_REMOTE && in.remote[i].on && (in.remote[i].held & WPAD_BUTTON_B);
			if (want != remote_rumble[i])
				WPAD_Rumble(i, want);
			remote_rumble[i] = want;
			beep(i, lab.page == PAGE_REMOTE && (WPAD_ButtonsDown(i) & WPAD_BUTTON_2));
		}
		for (int i = 0; i < LAB_PADS; i++) {
			bool want = lab.page == PAGE_GAMECUBE && in.pad[i].on && (in.pad[i].held & PAD_BUTTON_B);
			if (want != pad_rumble[i])
				PAD_ControlMotor(i, want ? PAD_MOTOR_RUMBLE : PAD_MOTOR_STOP);
			pad_rumble[i] = want;
		}

		// The whole screen changes every frame, so draw through the cache, which is
		// much faster, then push the result out to the TV's memory.
		void *px = MEM_K1_TO_K0(xfb[*back]);
		canvas_t c = { px, rmode->fbWidth, rmode->fbWidth, rmode->xfbHeight };
		lab_draw(&lab, &in, c, area);
		DCFlushRange(px, rmode->fbWidth * rmode->xfbHeight * 2);

		VIDEO_SetNextFramebuffer(xfb[*back]);
		VIDEO_Flush();
		VIDEO_WaitVSync();
		*back ^= 1;
	}

	for (int i = 0; i < LAB_REMOTES; i++) {
		WPAD_Rumble(i, 0);
		if (WPAD_IsSpeakerEnabled(i) == WPAD_ERR_NONE)
			WPAD_ControlSpeaker(i, 0);
	}
	for (int i = 0; i < LAB_PADS; i++)
		PAD_ControlMotor(i, PAD_MOTOR_STOP);
	switch_motionplus(&in, false);
}
