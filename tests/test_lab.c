// Runs on a PC: make test. Gestures, MotionPlus and the controller test screens.
// With a folder name as an argument, it also saves pictures of the screens there.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/lab.h"

#define W 640
#define H 480
#define PI 3.14159265f

static motion_t m;
static int seen[GESTURE_COUNT];

static void feel(float right, float forward, float up)
{
	seen[motion_update(&m, (vec3_t){ right, forward, up })]++;
}
static void rest(int frames) { while (frames--) feel(0, 0, 1); }
static void start(void) { memset(&m, 0, sizeof m); memset(seen, 0, sizeof seen); rest(30); }
static void expect_only(gesture_t want)
{
	rest(40);
	for (int i = 1; i < GESTURE_COUNT; i++) {
		if (seen[i] != (i == (int)want))
			printf("wanted %s, saw %s %d times\n", gesture_name(want), gesture_name(i), seen[i]);
		assert(seen[i] == (i == (int)want));
	}
}

static void test_gestures(void)
{
	start(); // still, with a little sensor noise
	for (int i = 0; i < 600; i++) feel((rand() % 9 - 4) / 100.0f, (rand() % 9 - 4) / 100.0f, 1);
	expect_only(GESTURE_NONE);

	// a swing speeds up one way, then brakes the other way
	static const float dir[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
	for (int k = 0; k < 6; k++) {
		start();
		for (int i = 0; i < 20; i++) {
			float push = 3 * sinf(2 * PI * i / 20);
			feel(push * dir[k][0], push * dir[k][1], 1 + push * dir[k][2]);
		}
		expect_only(SWING_RIGHT + k);
	}

	start(); // a long shake is one shake
	for (int i = 0; i < 90; i++) feel(2.5f * sinf(2 * PI * i / 12), 0, 1);
	expect_only(SHAKE);

	for (int side = -1; side <= 1; side += 2) { // a quick quarter turn
		start();
		for (int i = 0; i <= 12; i++) feel(-side * sinf(PI / 2 * i / 12), 0, cosf(PI / 2 * i / 12));
		for (int i = 0; i < 30; i++) feel(-side, 0, 0);
		assert(seen[side > 0 ? TWIST_RIGHT : TWIST_LEFT] == 1 && seen[side > 0 ? TWIST_LEFT : TWIST_RIGHT] == 0);
		assert(!seen[SHAKE]);
	}

	start(); // turning slowly is not a gesture
	for (int i = 0; i <= 300; i++) feel(-sinf(PI * i / 300), 0, cosf(PI * i / 300));
	for (int i = 1; i < GESTURE_COUNT; i++) assert(!seen[i]);

	start(); // a swing that ends at a new angle still ends
	for (int i = 0; i < 20; i++) feel(3 * sinf(2 * PI * i / 20), 0, 1);
	for (int i = 0; i < 60; i++) feel(0, -1, 0);
	assert(seen[SWING_RIGHT] == 1 && !m.moving);

	feel(NAN, 0, INFINITY);
	assert(isfinite(m.gravity.right));
}

static void test_gyro(void)
{
	gyro_t g = { 0 };
	float out[3];
	gyro_raw_t still = { 8100, 7900, 8000, true, true, true };
	for (int i = 0; i < 59; i++) assert(!gyro_update(&g, still, out));
	assert(gyro_update(&g, still, out) && out[0] == 0 && out[2] == 0);
	gyro_raw_t turn = still;
	turn.yaw += 1377; // about 100 degrees per second
	assert(gyro_update(&g, turn, out) && fabsf(out[2] - 100) < 1 && out[0] == 0);
	turn.slow_yaw = false; // the fast range covers more per step
	gyro_update(&g, turn, out);
	assert(fabsf(out[2] - 454.6f) < 2);
	// moving never counts as still
	memset(&g, 0, sizeof g);
	for (int i = 0; i < 500; i++) {
		turn = still;
		turn.pitch += i % 2 * 200;
		assert(!gyro_update(&g, turn, out));
	}
}

static uint32_t mem[W / 2 * H + 2];
static const canvas_t c = { mem + 1, W, W, H };
static const area_t a = { W, H, 32, 0 };
static const button_t remote_b[] = { {1,"A"}, {2,"B"}, {4,"1"}, {8,"2"}, {16,"-"}, {32,"+"}, {64,"Up"},
	{128,"Down"}, {256,"Left"}, {512,"Right"}, {0,NULL} };
static const button_t classic_b[] = { {1,"A"}, {2,"B"}, {4,"X"}, {8,"Y"}, {16,"L"}, {32,"R"}, {64,"ZL"},
	{128,"ZR"}, {256,"-"}, {512,"HOME"}, {1024,"+"}, {2048,"Up"}, {4096,"Down"}, {8192,"Left"}, {16384,"Right"}, {0,NULL} };
static const button_t nunchuk_b[] = { {1,"C"}, {2,"Z"}, {0,NULL} };

static void draw(const lab_t *l, const lab_input_t *in, const char *dir, const char *name)
{
	char path[512];
	mem[0] = mem[W / 2 * H + 1] = 0xDEADBEEF;
	lab_draw(l, in, c, a);
	assert(mem[0] == 0xDEADBEEF && mem[W / 2 * H + 1] == 0xDEADBEEF);
	if (!dir) return;
	snprintf(path, sizeof path, "%s/%s.yuv", dir, name);
	FILE *f = fopen(path, "wb");
	assert(f);
	fwrite(mem + 1, W * H * 2, 1, f);
	fclose(f);
}

static void test_screens(const char *dir)
{
	static lab_t l;
	static lab_input_t in;
	lab_update(&l, &in);
	for (int p = 0; p < PAGE_COUNT; p++, lab_page(&l, 1)) draw(&l, &in, NULL, ""); // nothing connected
	assert(l.page == PAGE_REMOTE);
	lab_page(&l, -1);
	assert(l.page == PAGE_COUNT - 1);

	lab_remote_t *r = &in.remote[1];
	*r = (lab_remote_t){ .on = true, .held = 1 | 64, .buttons = remote_b, .battery = 85, .g = { 0.3f, -0.2f, 0.9f },
		.pointing = true, .x = 420, .y = 380, .meters = 2.1f, .ext = EXT_NUNCHUK, .ext_buttons = nunchuk_b,
		.left = { 0.5f, 0.7f }, .right = { -1, 0 }, .trigger_l = 0.4f, .trigger_r = 1, .ext_g = { -0.5f, 0, 0.8f } };
	r->light[0].on = r->light[2].on = true;
	r->light[0].x = 300; r->light[0].y = 400; r->light[0].size = 4;
	r->light[2].x = 1023; r->light[2].y = 767; r->light[2].size = 15;
	in.pad[2] = (lab_pad_t){ true, 1, classic_b, { -0.8f, 0.2f }, { 0, -1 }, 0.25f, 0.9f };
	in.board.on = true;
	in.board.kg[0] = 20; in.board.kg[1] = 26; in.board.kg[2] = 12; in.board.kg[3] = 14;
	in.usb_count = 2;
	in.usb[0].vendor = 0x1234; in.usb[0].product = 0xABCD;
	lab_update(&l, &in);
	assert(l.shown == 1 && l.shown_pad == 2); // finds the connected ones
	in.remote[3].on = true;
	in.remote[3].held = 1;
	lab_update(&l, &in);
	assert(l.shown == 1); // still being pressed
	r->held = 0;
	lab_update(&l, &in);
	assert(l.shown == 3); // follows the press
	in.remote[3].held = 0;
	r->held = 1 | 64;
	lab_update(&l, &in);
	assert(l.shown == 1);

	static const char *names[] = { "remote", "nunchuk", "gamecube", "lights", "mplus_wait", "everyone", "usb", "sound_none" };
	for (int p = 0; p < PAGE_COUNT; p++) { l.page = p; draw(&l, &in, dir, names[p]); }
	sound_start(&in.mic.sound, 16000);
	for (int i = 0; i < 16000; i++) {
		int16_t v = 200 * sinf(i * 0.9f) + (i > 9000 ? 9000 * sinf(2 * PI * 220 * i / 16000) : 0);
		sound_hear(&in.mic.sound, &v, 1);
	}
	in.mic.state = MIC_ON;
	in.mic.vendor = 0x46D; in.mic.product = 0xA03; in.mic.rate = 22050; in.mic.packets = 123456; in.mic.lost = 12;
	in.mic.sound.claps = 3;
	l.page = PAGE_SOUND;
	draw(&l, &in, dir, "sound");
	in.mic.sound.level = NAN;
	in.mic.sound.pitch = INFINITY;
	memset(in.mic.sound.history, 255, SOUND_HISTORY);
	draw(&l, &in, NULL, "");
	in.mic.state = MIC_ERROR;
	in.mic.error = -7005;
	draw(&l, &in, dir, "sound_error");
	in.usb_open = 1;
	in.cam = (cam_info_t){ .standard = true, .version = 0x100, .class = 14, .interfaces = 2, .formats = 2, .pipes = 7,
		.format = { { "YUY2", CAM_PLAIN, 1, 6, { {640,480,1,30}, {352,288,2,30}, {320,240,3,30}, {176,144,4,30},
			{160,120,5,30}, {1280,1024,6,8} } }, { "MJPG", CAM_JPEG, 2, 1, { {640,480,1,30} } } } };
	for (int i = 0; i < 7; i++) in.cam.pipe[i] = (cam_pipe_t){ 1, i + 1, 0x81, false, 128 << i };
	l.page = PAGE_USB;
	draw(&l, &in, dir, "usb_open");
	in.usb_error = -7;
	draw(&l, &in, dir, "usb_error");
	in.usb_error = 0;
	memset(&in.cam, 0xFF, sizeof in.cam); // the fullest and widest it can be
	in.cam.standard = true;
	in.cam.formats = CAM_FORMATS;
	in.cam.pipes = CAM_PIPES;
	for (int i = 0; i < CAM_PIPES; i++) in.cam.pipe[i].bulk = i & 1;
	for (int i = 0; i < CAM_FORMATS; i++) {
		strcpy(in.cam.format[i].name, "WIDE");
		in.cam.format[i].count = CAM_SIZES;
		in.cam.format[i].kind = CAM_OTHER_FORMAT;
	}
	draw(&l, &in, dir, "usb_full");
	r->ext = EXT_CLASSIC;
	r->ext_buttons = classic_b;
	l.page = PAGE_EXTENSION;
	draw(&l, &in, dir, "classic");
	r->ext = EXT_MOTIONPLUS;
	r->gyro = (gyro_raw_t){ 8000, 8000, 8000, true, true, true };
	for (int i = 0; i < 60; i++) lab_update(&l, &in);
	assert(l.turn_ready[1]);
	r->gyro.yaw += 2000;
	lab_update(&l, &in);
	l.page = PAGE_MOTIONPLUS;
	draw(&l, &in, dir, "mplus");

	// nonsense readings never draw outside the screen
	float bad[] = { NAN, INFINITY, -INFINITY, 1e30f, -1e30f };
	for (int n = 0; n < 5; n++) {
		float b = bad[n];
		for (int e = EXT_NONE; e <= EXT_OTHER; e++) {
			*r = (lab_remote_t){ .on = true, .held = ~0u, .buttons = remote_b, .battery = -1, .g = { b, b, b },
				.pointing = true, .x = b, .y = b, .meters = b, .ext = e, .ext_buttons = classic_b,
				.left = { b, b }, .right = { b, b }, .trigger_l = b, .trigger_r = b, .ext_g = { b, b, b } };
			for (int i = 0; i < 4; i++) { r->light[i].on = true; r->light[i].x = 30000; r->light[i].y = -30000; r->light[i].size = 255; }
			in.pad[2].stick = (stick_t){ b, b };
			for (int i = 0; i < 4; i++) in.board.kg[i] = b;
			in.usb_count = n ? 200 : -4;
			for (l.page = 0; l.page < PAGE_COUNT; l.page++) { lab_update(&l, &in); draw(&l, &in, NULL, ""); }
		}
	}
}

int main(int argc, char **argv)
{
	test_gestures();
	test_gyro();
	test_screens(argc > 1 ? argv[1] : NULL);
	puts("lab tests passed");
	return 0;
}
