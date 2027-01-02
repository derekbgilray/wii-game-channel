// Placeholder game: pick a Mii, then move its character around with the Wii Remote.
//   Up, Down, A       choose in the Mii list
//   1                 controller test, from the Mii list
//   Point at the TV   the character follows
//   A                 switch between pointing and tilting
//   B                 go back in the middle
//   -                 back to the Mii list
//   HOME              exit
#include <stdlib.h>
#include <gccore.h>
#include <ogc/conf.h>
#include <wiiuse/wpad.h>
#include "dot.h"
#include "lab_wii.h"
#include "mii_wii.h"
#include "picker.h"
#include "player.h"
#include "text.h"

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

static void move_dot(dot_t *dot, area_t area, bool tilting)
{
	u32 type;
	if (WPAD_Probe(WPAD_CHAN_0, &type) != WPAD_ERR_NONE)
		return;
	if (tilting) {
		orient_t tilt;
		WPAD_Orientation(WPAD_CHAN_0, &tilt);
		dot_tilt(dot, area, tilt.roll * TILT_RIGHT_SIGN, tilt.pitch * TILT_DOWN_SIGN);
	} else {
		ir_t ir;
		WPAD_IR(WPAD_CHAN_0, &ir);
		if (ir.valid) // pointing off screen leaves the dot where it is
			dot_follow(dot, area, ir.x, ir.y);
	}
}

int main(void)
{
	video_init();
	WPAD_Init();
	PAD_Init();
	WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR);
	WPAD_SetVRes(WPAD_CHAN_ALL, rmode->fbWidth, rmode->xfbHeight);

	area_t area = { rmode->fbWidth, rmode->xfbHeight, 32, 0 };
	// A widescreen TV stretches the picture sideways, so draw narrower to stay round.
	float ry = DOT_RADIUS;
	float rx = CONF_GetAspectRatio() == CONF_ASPECT_16_9 ? ry * 0.75f : ry;

	static mii_t miis[MII_SLOTS];
	int status = mii_load(miis, MII_SLOTS); // a count, or a negative error
	picker_t picker;
	picker_init(&picker, status);
	bool picking = true;

	static player_t player;
	player.rx = rx;
	player.ry = ry;
	dot_t dot;
	dot_center(&dot, area);
	dot_t drawn[2] = { dot, dot }; // where the dot was last drawn in each buffer
	bool tilting = false;
	int redraw = 2; // buffers that still need the whole screen drawn
	int back = 1;

	while (SYS_MainLoop()) {
		WPAD_ScanPads();
		u32 down = WPAD_ButtonsDown(WPAD_CHAN_0);
		u32 held = WPAD_ButtonsHeld(WPAD_CHAN_0);
		if (down & WPAD_BUTTON_HOME)
			break;

		if (picking && (down & WPAD_BUTTON_1)) {
			lab_run(rmode, xfb, &back, area);
			redraw = 2;
			continue;
		}

		canvas_t c = { xfb[back], rmode->fbWidth, rmode->fbWidth, rmode->xfbHeight };
		if (picking) {
			if (down & WPAD_BUTTON_A) {
				player_choose(&player, picker_choice(&picker, miis));
				picking = false;
				redraw = 2;
			} else if (picker_move(&picker, held & WPAD_BUTTON_UP, held & WPAD_BUTTON_DOWN)) {
				redraw = 2;
			}
		} else {
			if (down & WPAD_BUTTON_MINUS) {
				picking = true;
				redraw = 2;
			}
			if (down & WPAD_BUTTON_A)
				tilting = !tilting;
			if (down & WPAD_BUTTON_B)
				dot_center(&dot, area);
			move_dot(&dot, player_area(&player, area), tilting);
		}

		// Draw on the hidden buffer, then show it.
		if (picking) {
			if (redraw > 0)
				picker_draw(&picker, c, area, miis, status, rx / ry);
		} else {
			// Only what moved needs erasing, unless the list was just on screen.
			if (redraw > 0)
				draw_fill(c, 0, 0, c.w, c.h, COL_BACKGROUND);
			else
				player_erase(c, area, &player, drawn[back]);
			draw_fill(c, area.margin, area.margin, area.margin + text_width("POINT", 1),
			          area.margin + TEXT_H_PX(1), COL_BACKGROUND);
			draw_text(c, area.margin, area.margin, 1, tilting ? "TILT" : "POINT", COL_TEXT);
			player_draw(c, area, &player, dot, tilting ? COL_TILT : COL_POINTER);
			drawn[back] = dot;
		}
		if (redraw > 0)
			redraw--;

		VIDEO_SetNextFramebuffer(xfb[back]);
		VIDEO_Flush();
		VIDEO_WaitVSync();
		back ^= 1;
	}

	// Returns to the Homebrew Channel if it launched us, otherwise to the Wii Menu.
	exit(0);
}
