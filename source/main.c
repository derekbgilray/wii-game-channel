// Milestone 1: boot, read a Wii Remote, exit cleanly.
// Deliberately has no game logic yet. See docs/PLAN.md.
#include <stdio.h>
#include <stdlib.h>
#include <gccore.h>
#include <wiiuse/wpad.h>

static void *xfb;
static GXRModeObj *rmode;

static void video_init(void)
{
	VIDEO_Init();
	rmode = VIDEO_GetPreferredMode(NULL);
	xfb = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
	CON_Init(xfb, 20, 20, rmode->fbWidth, rmode->xfbHeight,
		rmode->fbWidth * VI_DISPLAY_PIX_SZ);
	VIDEO_Configure(rmode);
	VIDEO_SetNextFramebuffer(xfb);
	VIDEO_ClearFrameBuffer(rmode, xfb, COLOR_BLACK);
	VIDEO_SetBlack(false);
	VIDEO_Flush();
	VIDEO_WaitVSync();
	if (rmode->viTVMode & VI_NON_INTERLACE)
		VIDEO_WaitVSync();
}

int main(int argc, char **argv)
{
	video_init();

	WPAD_Init();
	WPAD_SetDataFormat(WPAD_CHAN_0, WPAD_FMT_BTNS_ACC_IR);
	WPAD_SetVRes(WPAD_CHAN_0, rmode->fbWidth, rmode->xfbHeight);

	printf("\x1b[2;0H  Wii Game Channel: milestone 1\n");
	printf("  Point at the screen. Hold A to rumble. HOME exits.\n");

	while (SYS_MainLoop()) {
		WPAD_ScanPads();
		u32 down = WPAD_ButtonsDown(WPAD_CHAN_0);
		u32 held = WPAD_ButtonsHeld(WPAD_CHAN_0);

		if (down & WPAD_BUTTON_HOME)
			break;

		WPAD_Rumble(WPAD_CHAN_0, (held & WPAD_BUTTON_A) ? 1 : 0);

		ir_t ir;
		WPAD_IR(WPAD_CHAN_0, &ir);
		if (ir.valid)
			printf("\x1b[6;0H  pointer x=%4d y=%4d   ", (int)ir.x, (int)ir.y);
		else
			printf("\x1b[6;0H  pointer off screen      ");

		VIDEO_WaitVSync();
	}

	WPAD_Rumble(WPAD_CHAN_0, 0);
	// Returns to the Homebrew Channel if it launched us, otherwise to the Wii Menu.
	exit(0);
}
