// Placeholder game: move a dot around the screen with the Wii Remote.
//   Point at the TV   the dot follows
//   A                 switch between pointing and tilting
//   B                 put the dot back in the middle
//   HOME              exit
#include <stdlib.h>
#include <gccore.h>
#include <ogc/conf.h>
#include <wiiuse/wpad.h>
#include "dot.h"

#define DOT_RADIUS 16.0f

// Flip a sign if tilting moves the dot the wrong way.
#define TILT_RIGHT_SIGN (1.0f)
#define TILT_DOWN_SIGN  (1.0f)

static GXRModeObj *rmode;
static void *xfb[2];

static void video_init(void)
{
	VIDEO_Init();
	rmode = VIDEO_GetPreferredMode(NULL);
	for (int i = 0; i < 2; i++) {
		xfb[i] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
		VIDEO_ClearFrameBuffer(rmode, xfb[i], COL_BACKGROUND);
	}
	VIDEO_Configure(rmode);
	VIDEO_SetNextFramebuffer(xfb[0]);
	VIDEO_SetBlack(false);
	VIDEO_Flush();
	VIDEO_WaitVSync();
	if (rmode->viTVMode & VI_NON_INTERLACE)
		VIDEO_WaitVSync();
}

int main(void)
{
	video_init();
	WPAD_Init();
	WPAD_SetDataFormat(WPAD_CHAN_0, WPAD_FMT_BTNS_ACC_IR);
	WPAD_SetVRes(WPAD_CHAN_0, rmode->fbWidth, rmode->xfbHeight);

	area_t area = { rmode->fbWidth, rmode->xfbHeight, 32 };
	// A widescreen TV stretches the picture sideways, so draw narrower to stay round.
	float ry = DOT_RADIUS;
	float rx = CONF_GetAspectRatio() == CONF_ASPECT_16_9 ? ry * 0.75f : ry;

	dot_t dot;
	dot_center(&dot, area);
	dot_t drawn[2] = { dot, dot }; // where the dot was last drawn in each buffer
	bool tilting = false;
	int back = 1;

	while (SYS_MainLoop()) {
		WPAD_ScanPads();
		u32 down = WPAD_ButtonsDown(WPAD_CHAN_0);
		if (down & WPAD_BUTTON_HOME)
			break;
		if (down & WPAD_BUTTON_A)
			tilting = !tilting;
		if (down & WPAD_BUTTON_B)
			dot_center(&dot, area);

		u32 type;
		if (WPAD_Probe(WPAD_CHAN_0, &type) == WPAD_ERR_NONE) {
			if (tilting) {
				orient_t tilt;
				WPAD_Orientation(WPAD_CHAN_0, &tilt);
				dot_tilt(&dot, area, tilt.roll * TILT_RIGHT_SIGN, tilt.pitch * TILT_DOWN_SIGN);
			} else {
				ir_t ir;
				WPAD_IR(WPAD_CHAN_0, &ir);
				if (ir.valid) // pointing off screen leaves the dot where it is
					dot_follow(&dot, area, ir.x, ir.y);
			}
		}

		// Draw on the hidden buffer, then show it. Only the old dot needs erasing.
		canvas_t c = { xfb[back], rmode->fbWidth, rmode->fbWidth, rmode->xfbHeight };
		dot_t old = drawn[back];
		draw_fill(c, old.x - rx - 2, old.y - ry - 2, old.x + rx + 3, old.y + ry + 3, COL_BACKGROUND);
		draw_dot(c, dot.x, dot.y, rx, ry, tilting ? COL_TILT : COL_POINTER);
		drawn[back] = dot;

		VIDEO_SetNextFramebuffer(xfb[back]);
		VIDEO_Flush();
		VIDEO_WaitVSync();
		back ^= 1;
	}

	// Returns to the Homebrew Channel if it launched us, otherwise to the Wii Menu.
	exit(0);
}
